/* v3d.c - 3D wireframe pipeline with solid-face hidden-line occlusion.
 *
 * Lines submitted between v3d_begin() and v3d_flush() are buffered with their
 * screen coordinates and exact inverse depth w = 1/z (which is linear in screen
 * space). Opaque convex faces registered via v3d_occlude_* compute their exact
 * inverse-depth plane w(x,y) = a*x + b*y + c. At v3d_flush(), every line is
 * clipped against all closer faces so solid ships, AT-STs, turrets, trees, and
 * cockpit mandibles cleanly hide everything behind them (including their own
 * hidden back faces).
 */
#include "v3d.h"

#include <stdlib.h>
#include <string.h>

static vp_dvg       *D;
static const camera *C;
static int   base_r = 255, base_g = 255, base_b = 255;
static float dimk = 1.0f;
static float fadek = 1.0f;
static int   last_r = -1, last_g = -1, last_b = -1;

/* ---- occlusion buffers ---------------------------------------------------- */

#define MAX_BLINES 8192
#define MAX_BPOLYS 1536
#define MAX_POLY_V 8
#define MAX_CUTS   256  /* hidden pieces of one line: the forest horizon crosses
                         * dozens of trunks and crowns; at 64 the rest let it through */

typedef struct {
    float x0, y0, w0;
    float x1, y1, w1;
    uint8_t r, g, b;
    int obj;
} bline;

typedef struct {
    int   n;
    float x[MAX_POLY_V], y[MAX_POLY_V];
    float x0, y0, x1, y1;       /* 2D AABB */
    float wmax;                 /* nearest 1/z on this face */
    float a, b, c;              /* w(x,y) = a*x + b*y + c */
    int   obj;
} bpoly;

static bline BL[MAX_BLINES];
static int   nBL = 0;
static bpoly BP[MAX_BPOLYS];
static int   nBP = 0;
static int   cur_obj = 0;
static int   next_obj = 1;
static int   in_frame = 0;

void rot_matrix(float m[9], float yaw, float pitch, float roll)
{
    float cy = cosf(yaw), sy = sinf(yaw);
    float cp = cosf(pitch), sp = sinf(pitch);
    float cr = cosf(roll), sr = sinf(roll);
    float rz[9] = { cr, sr, 0, -sr, cr, 0, 0, 0, 1 };
    float rx[9] = { 1, 0, 0, 0, cp, sp, 0, -sp, cp };
    float ry[9] = { cy, 0, sy, 0, 1, 0, -sy, 0, cy };
    float t[9];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            t[i * 3 + j] = rx[i * 3 + 0] * rz[0 * 3 + j] + rx[i * 3 + 1] * rz[1 * 3 + j] + rx[i * 3 + 2] * rz[2 * 3 + j];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            m[i * 3 + j] = ry[i * 3 + 0] * t[0 * 3 + j] + ry[i * 3 + 1] * t[1 * 3 + j] + ry[i * 3 + 2] * t[2 * 3 + j];
}

vec3 rot_apply(const float m[9], vec3 v)
{
    return v3(m[0] * v.x + m[1] * v.y + m[2] * v.z,
              m[3] * v.x + m[4] * v.y + m[5] * v.z,
              m[6] * v.x + m[7] * v.y + m[8] * v.z);
}

void cam_set(camera *c, vec3 pos, float yaw, float pitch, float roll)
{
    float m[9];
    rot_matrix(m, yaw, pitch, roll);
    c->pos = pos;
    c->r = v3(m[0], m[3], m[6]);
    c->u = v3(m[1], m[4], m[7]);
    c->f = v3(m[2], m[5], m[8]);
    if (c->focal <= 0) c->focal = 2300.0f;
    if (c->near_z <= 0) c->near_z = 0.4f;
    if (c->fog_far <= 0) { c->fog_near = 150.0f; c->fog_far = 400.0f; }
}

vec3 cam_view(const camera *c, vec3 w)
{
    vec3 d = vsub(w, c->pos);
    return v3(vdot(d, c->r), vdot(d, c->u), vdot(d, c->f));
}

int cam_project(const camera *c, vec3 w, float *sx, float *sy, float *z)
{
    vec3 v = cam_view(c, w);
    if (z) *z = v.z;
    if (v.z < c->near_z) return 0;
    *sx = SCR_CX + c->focal * ASPECT * v.x / v.z;
    *sy = SCR_CY + c->focal * v.y / v.z;
    return 1;
}

float cam_radius(const camera *c, vec3 p, float r, float *sx, float *sy)
{
    float z;
    if (!cam_project(c, p, sx, sy, &z)) return -1;
    return c->focal * r / z;
}

/* ---- 2D direct drawing ---------------------------------------------------- */

static float clip_top = SCR_MAX;
void v3d_clip_top(float y) { clip_top = y; }

static int outcode(float x, float y)
{
    int c = 0;
    if (x < 0) c |= 1; else if (x > SCR_MAX) c |= 2;
    if (y < 0) c |= 4; else if (y > clip_top) c |= 8;
    return c;
}

static int clip2_w(float *x0, float *y0, float *w0, float *x1, float *y1, float *w1)
{
    int c0 = outcode(*x0, *y0), c1 = outcode(*x1, *y1);
    for (int guard = 0; guard < 8; guard++) {
        if (!(c0 | c1)) return 1;
        if (c0 & c1) return 0;
        int c = c0 ? c0 : c1;
        float x = 0, y = 0, t = 0;
        if (c & 8)      { t = (clip_top - *y0) / (*y1 - *y0); x = *x0 + (*x1 - *x0) * t; y = clip_top; }
        else if (c & 4) { t = (0 - *y0) / (*y1 - *y0);        x = *x0 + (*x1 - *x0) * t; y = 0; }
        else if (c & 2) { t = (SCR_MAX - *x0) / (*x1 - *x0);  y = *y0 + (*y1 - *y0) * t; x = SCR_MAX; }
        else            { t = (0 - *x0) / (*x1 - *x0);        y = *y0 + (*y1 - *y0) * t; x = 0; }
        float w = *w0 + (*w1 - *w0) * t;
        if (c == c0) { *x0 = x; *y0 = y; *w0 = w; c0 = outcode(x, y); }
        else         { *x1 = x; *y1 = y; *w1 = w; c1 = outcode(x, y); }
    }
    return 0;
}

int v3d_segs;

void line2(vp_dvg *d, float x0, float y0, float x1, float y1)
{
    float w0 = 0, w1 = 0;
    if (!clip2_w(&x0, &y0, &w0, &x1, &y1, &w1)) return;
    v3d_segs++;
    vp_moveto(d, (int)x0, (int)y0);
    vp_lineto(d, (int)x1, (int)y1);
}

/* Every colour of the game goes to the board through here (the service menu's
 * test pattern does not: it shows the tube raw). Owner 2026-12-11: the game is
 * dark on the tube; what is brightest now to full, everything else clearly
 * brighter, fewer steps apart. The colour's strongest channel m (0..1) becomes
 * m ^ LIFT_GAMMA and the others go with it, so the hue stays: full stays full,
 * 1/2 -> 0.76, 1/4 -> 0.57, 1/8 -> 0.44; black stays black (fades still end).
 * (2026-12-12, owner: the low end a little higher still: 0.5 -> 0.4) */
#define LIFT_GAMMA 0.4f
static void lift_color(vp_dvg *d, int r, int g, int b)
{
    static unsigned short gain[256];        /* 8.8 fixed point by the strongest channel */
    if (!gain[255])
        for (int i = 1; i < 256; i++)
            gain[i] = (unsigned short)(256.0f * 255.0f * powf(i / 255.0f, LIFT_GAMMA) / (float)i + 0.5f);
    int m = r > g ? r : g;
    if (b > m) m = b;
    if (m > 255) m = 255;
    if (m > 0) {
        int k = gain[m];
        r = (r * k) >> 8; g = (g * k) >> 8; b = (b * k) >> 8;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
    }
    vp_color(d, (uint8_t)r, (uint8_t)g, (uint8_t)b);
}

static float c2_scale = 1.0f;
void color2_scale(float k) { c2_scale = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k); }

void color2(vp_dvg *d, int r, int g, int b, float k)
{
    k *= c2_scale;
    if (k < 0) k = 0;
    if (k > 1) k = 1;
    lift_color(d, (int)(r * k), (int)(g * k), (int)(b * k));
    last_r = -1;
}

/* ---- 3D buffered drawing + solid occlusion -------------------------------- */

void v3d_begin(vp_dvg *d, const camera *c)
{
    D = d;
    C = c;
    dimk = 1.0f;
    last_r = last_g = last_b = -1;
    nBL = 0;
    nBP = 0;
    cur_obj = 0;
    next_obj = 1;
    in_frame = 1;
}

void v3d_camera(const camera *c) { C = c; }
/* how big a ball of radius r at p comes out on the screen now (-1: behind us) */
float v3d_size(vec3 p, float r) { float sx, sy; return C ? cam_radius(C, p, r, &sx, &sy) : -1.0f; }

int v3d_new_obj(void)
{
    cur_obj = next_obj++;
    if (next_obj > 1000000) next_obj = 1;
    return cur_obj;
}

void v3d_no_obj(void) { cur_obj = 0; }

void v3d_color(int r, int g, int b) { base_r = r; base_g = g; base_b = b; }
void v3d_dim(float k) { dimk = k; }
void v3d_set_fade(float k) { fadek = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k); }
float v3d_depth(vec3 w) { return cam_view(C, w).z; }

static int fog_rgb(float z, uint8_t *ro, uint8_t *go, uint8_t *bo)
{
    float k = 1.0f;
    if (z > C->fog_far) return 0;
    if (z > C->fog_near) k = 1.0f - (C->fog_fade ? 1.0f : 0.8f) * (z - C->fog_near) / (C->fog_far - C->fog_near);
    k *= dimk;
    if (C->fog_fade) {          /* out of the dark in 32 steps: nothing pops in */
        int q32 = (int)(k * 32.0f + 0.5f);
        if (q32 < 1) return 0;
        if (q32 > 32) q32 = 32;
        *ro = (uint8_t)(base_r * q32 / 32);
        *go = (uint8_t)(base_g * q32 / 32);
        *bo = (uint8_t)(base_b * q32 / 32);
        return 1;
    }
    int q = (int)(k * 8.0f + 0.5f);
    if (q < 1) q = 1;
    if (q > 8) q = 8;
    *ro = (uint8_t)(base_r * q / 8);
    *go = (uint8_t)(base_g * q / 8);
    *bo = (uint8_t)(base_b * q / 8);
    return 1;
}

/* capture (v3d_capture): lines are recorded in world space, nothing is drawn */
static vec3 *cap_buf;
static int   cap_max, cap_n;

void v3d_capture(vec3 *buf, int max_segs) { cap_buf = buf; cap_max = max_segs; cap_n = 0; }
int  v3d_captured(void) { return cap_n; }

static void push_bline(float x0, float y0, float w0, float x1, float y1, float w1,
                       uint8_t r, uint8_t g, uint8_t b, int obj)
{
    if (cap_buf) return;
    if (!clip2_w(&x0, &y0, &w0, &x1, &y1, &w1)) return;
    if (!in_frame || nBL >= MAX_BLINES) {
        if (r != last_r || g != last_g || b != last_b) {
            lift_color(D, r, g, b);
            last_r = r; last_g = g; last_b = b;
        }
        vp_moveto(D, (int)x0, (int)y0);
        vp_lineto(D, (int)x1, (int)y1);
        return;
    }
    bline *l = &BL[nBL++];
    l->x0 = x0; l->y0 = y0; l->w0 = w0;
    l->x1 = x1; l->y1 = y1; l->w1 = w1;
    l->r = r; l->g = g; l->b = b;
    l->obj = obj;
}

void v3d_line_screen(float x0, float y0, float x1, float y1, float w, int r, int g, int b, float k)
{
    if (k <= 0.0f) return;
    if (k > 1.0f) k = 1.0f;
    push_bline(x0, y0, w, x1, y1, w,
               (uint8_t)(r * k), (uint8_t)(g * k), (uint8_t)(b * k), cur_obj);
}

void v3d_line_view(vec3 a, vec3 b)
{
    if (cap_buf) {                      /* back into the world: pos + r x + u y + f z */
        if (cap_n < cap_max) {
            cap_buf[cap_n * 2]     = vadd(C->pos, vadd(vadd(vscale(C->r, a.x), vscale(C->u, a.y)), vscale(C->f, a.z)));
            cap_buf[cap_n * 2 + 1] = vadd(C->pos, vadd(vadd(vscale(C->r, b.x), vscale(C->u, b.y)), vscale(C->f, b.z)));
            cap_n++;
        }
        return;
    }
    float n = C->near_z;
    if (a.z < n && b.z < n) return;
    if (a.z < n) { float t = (n - a.z) / (b.z - a.z); a = vadd(a, vscale(vsub(b, a), t)); a.z = n; }
    if (b.z < n) { float t = (n - b.z) / (a.z - b.z); b = vadd(b, vscale(vsub(a, b), t)); b.z = n; }
    uint8_t r, g, bl;
    if (!fog_rgb(0.5f * (a.z + b.z), &r, &g, &bl)) return;
    float f = C->focal;
    float x0 = SCR_CX + f * ASPECT * a.x / a.z, y0 = SCR_CY + f * a.y / a.z;
    float x1 = SCR_CX + f * ASPECT * b.x / b.z, y1 = SCR_CY + f * b.y / b.z;
    push_bline(x0, y0, 1.0f / a.z, x1, y1, 1.0f / b.z, r, g, bl, cur_obj);
}

void v3d_line(vec3 a, vec3 b)
{
    v3d_line_view(cam_view(C, a), cam_view(C, b));
}

/* Fit screen-space inverse-depth plane w(x,y) = a*x + b*y + c and store face;
 * abc, when given, is that plane already exact (from the face in 3D) */
static void add_poly_screen(const float *xs, const float *ys, const float *ws, int n, int obj,
                            const double *abc)
{
    if (cap_buf) return;
    if (!in_frame || n < 3 || n > MAX_POLY_V || nBP >= MAX_BPOLYS) return;
    float area = 0, cx = 0, cy = 0, cw = 0;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, wmax = 0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += xs[i] * ys[j] - xs[j] * ys[i];
        cx += xs[i]; cy += ys[i]; cw += ws[i];
        if (xs[i] < x0) x0 = xs[i];
        if (xs[i] > x1) x1 = xs[i];
        if (ys[i] < y0) y0 = ys[i];
        if (ys[i] > y1) y1 = ys[i];
        if (ws[i] > wmax) wmax = ws[i];
    }
    if (fabsf(area) * 0.5f < 36.0f) return;    /* edge-on face covers nothing */
    if (x1 < 0 || x0 > SCR_MAX || y1 < 0 || y0 > clip_top) return;

    cx /= (float)n; cy /= (float)n; cw /= (float)n;
    float sxx = 0, sxy = 0, syy = 0, sxw = 0, syw = 0;
    for (int i = 0; i < n; i++) {
        float dx = xs[i] - cx, dy = ys[i] - cy, dw = ws[i] - cw;
        sxx += dx * dx; sxy += dx * dy; syy += dy * dy;
        sxw += dx * dw; syw += dy * dw;
    }
    bpoly *p = &BP[nBP++];
    p->n = n;
    for (int i = 0; i < n; i++) { p->x[i] = xs[i]; p->y[i] = ys[i]; }
    p->x0 = x0; p->y0 = y0; p->x1 = x1; p->y1 = y1;
    p->wmax = wmax;
    p->obj = obj;
    if (abc) {
        p->a = (float)abc[0]; p->b = (float)abc[1]; p->c = (float)abc[2];
        return;
    }
    float det = sxx * syy - sxy * sxy;
    if (fabsf(det) > 1e-2f) {
        p->a = (sxw * syy - syw * sxy) / det;
        p->b = (syw * sxx - sxw * sxy) / det;
    } else {
        p->a = p->b = 0.0f;
    }
    p->c = cw - p->a * cx - p->b * cy;
    p->obj = obj;
}

void v3d_occlude_screen(const float *xs, const float *ys, int n, float w)
{
    if (n < 3 || n > MAX_POLY_V) return;
    float ws[MAX_POLY_V];
    for (int i = 0; i < n; i++) ws[i] = w;
    add_poly_screen(xs, ys, ws, n, cur_obj, NULL);
}

void v3d_occlude_face_view(const vec3 *pts, int n)
{
    if (cap_buf) return;
    if (!in_frame || n < 3 || n > 6 || nBP >= MAX_BPOLYS) return;
    /* Clip convex polygon against near plane z = C->near_z */
    float nz = C->near_z;
    vec3 cl[MAX_POLY_V];
    int nc = 0;
    for (int i = 0; i < n && nc < MAX_POLY_V; i++) {
        vec3 a = pts[i], b = pts[(i + 1) % n];
        int ina = a.z >= nz, inb = b.z >= nz;
        if (ina) cl[nc++] = a;
        if (ina != inb && nc < MAX_POLY_V) {
            float t = (nz - a.z) / (b.z - a.z);
            vec3 m = vadd(a, vscale(vsub(b, a), t));
            m.z = nz;
            cl[nc++] = m;
        }
    }
    if (nc < 3) return;
    /* Skip faces entirely past fog_far */
    float zmin = 1e9f;
    for (int i = 0; i < nc; i++) if (cl[i].z < zmin) zmin = cl[i].z;
    if (zmin > C->fog_far) return;

    float xs[MAX_POLY_V], ys[MAX_POLY_V], ws[MAX_POLY_V];
    float f = C->focal;
    for (int i = 0; i < nc; i++) {
        float invz = 1.0f / cl[i].z;
        xs[i] = SCR_CX + f * ASPECT * cl[i].x * invz;
        ys[i] = SCR_CY + f * cl[i].y * invz;
        ws[i] = invz;
    }
    /* The face's own plane n.p = d gives w = 1/z exactly: on the ray z (X, Y, 1)
     * w = (nx X + ny Y + nz) / d. Fitted from the screen points instead it went
     * wrong by up to 40x when a big face reached behind us (the near plane puts
     * its points millions of units off screen; float lost the plane), and the
     * destroyer's deck lines came and went frame by frame (owner 2026-12-13) */
    double nx = 0, ny = 0, nzn = 0, px = 0, py = 0, pz = 0;
    for (int i = 0; i < nc; i++) {
        const vec3 *a = &cl[i], *b = &cl[(i + 1) % nc];
        nx  += ((double)a->y - b->y) * ((double)a->z + b->z);
        ny  += ((double)a->z - b->z) * ((double)a->x + b->x);
        nzn += ((double)a->x - b->x) * ((double)a->y + b->y);
        px += a->x; py += a->y; pz += a->z;
    }
    double d = (nx * px + ny * py + nzn * pz) / nc;
    double nl = sqrt(nx * nx + ny * ny + nzn * nzn);
    if (nl > 0.0 && fabs(d) > 1e-6 * nl * (pz / nc)) {
        double fa = (double)f * ASPECT, fy = f;
        double abc[3] = { nx / (d * fa), ny / (d * fy),
                          (nzn - nx * SCR_CX / fa - ny * SCR_CY / fy) / d };
        add_poly_screen(xs, ys, ws, nc, cur_obj, abc);
    } else {
        add_poly_screen(xs, ys, ws, nc, cur_obj, NULL);
    }
}

void v3d_occlude_face(const vec3 *world_pts, int n)
{
    if (n < 3 || n > 6) return;
    vec3 v[6];
    for (int i = 0; i < n; i++) v[i] = cam_view(C, world_pts[i]);
    v3d_occlude_face_view(v, n);
}

void v3d_occlude_tri(vec3 a, vec3 b, vec3 c)
{
    vec3 v[3] = { cam_view(C, a), cam_view(C, b), cam_view(C, c) };
    v3d_occlude_face_view(v, 3);
}

void v3d_occlude_quad(vec3 a, vec3 b, vec3 c, vec3 d)
{
    vec3 v[4] = { cam_view(C, a), cam_view(C, b), cam_view(C, c), cam_view(C, d) };
    v3d_occlude_face_view(v, 4);
}

void v3d_occlude_box_m(vec3 pos, const float rot[9], float scale,
                       float x0, float y0, float z0, float x1, float y1, float z1)
{
    vec3 p[8];
    for (int i = 0; i < 8; i++) {
        vec3 loc = v3((i & 1 ? x1 : x0) * scale, (i & 2 ? y1 : y0) * scale, (i & 4 ? z1 : z0) * scale);
        p[i] = cam_view(C, vadd(pos, rot_apply(rot, loc)));
    }
    static const int F[6][4] = {
        { 0, 1, 3, 2 }, { 4, 5, 7, 6 },
        { 0, 1, 5, 4 }, { 2, 3, 7, 6 },
        { 0, 2, 6, 4 }, { 1, 3, 7, 5 }
    };
    for (int f = 0; f < 6; f++) {
        vec3 q[4] = { p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]] };
        v3d_occlude_face_view(q, 4);
    }
}

/* ---- occlusion clipping pass (modeled after SW solid.c!) ------------------ */

static int poly_inside(const bpoly *p, float x, float y)
{
    int in = 0;
    for (int i = 0, j = p->n - 1; i < p->n; j = i++) {
        float yi = p->y[i], yj = p->y[j];
        if ((yi > y) != (yj > y) &&
            x < p->x[i] + (y - yi) * (p->x[j] - p->x[i]) / (yj - yi))
            in ^= 1;
    }
    return in;
}

static void sort_floats(float *a, int n)
{
    for (int i = 1; i < n; i++) {
        float v = a[i];
        int j = i - 1;
        while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; }
        a[j + 1] = v;
    }
}

static void emit_seg(const bline *l, float t0, float t1)
{
    if (fadek <= 0.01f) return;
    float dx = l->x1 - l->x0, dy = l->y1 - l->y0;
    if ((t0 > 0.0f || t1 < 1.0f) && (t1 - t0) * sqrtf(dx * dx + dy * dy) < 2.0f) return;
    int r = (int)(l->r * fadek), g = (int)(l->g * fadek), b = (int)(l->b * fadek);
    if (r != last_r || g != last_g || b != last_b) {
        lift_color(D, r, g, b);
        last_r = r; last_g = g; last_b = b;
    }
    v3d_segs++;
    vp_moveto(D, (int)(l->x0 + dx * t0), (int)(l->y0 + dy * t0));
    vp_lineto(D, (int)(l->x0 + dx * t1), (int)(l->y0 + dy * t1));
}

void v3d_flush(void)
{
    if (!in_frame) return;
    in_frame = 0;

    for (int li = 0; li < nBL; li++) {
        const bline *l = &BL[li];
        if (nBP == 0) { emit_seg(l, 0.0f, 1.0f); continue; }

        float lx0 = l->x0 < l->x1 ? l->x0 : l->x1;
        float lx1 = l->x0 < l->x1 ? l->x1 : l->x0;
        float ly0 = l->y0 < l->y1 ? l->y0 : l->y1;
        float ly1 = l->y0 < l->y1 ? l->y1 : l->y0;
        float wmin = l->w0 < l->w1 ? l->w0 : l->w1;
        float dx = l->x1 - l->x0, dy = l->y1 - l->y0;

        float h0[MAX_CUTS], h1[MAX_CUTS];
        int nh = 0;

        for (int pi = 0; pi < nBP && nh < MAX_CUTS; pi++) {
            const bpoly *p = &BP[pi];
            if (lx1 < p->x0 || lx0 > p->x1 || ly1 < p->y0 || ly0 > p->y1) continue;
            if (wmin >= p->wmax) continue;

            float ts[MAX_POLY_V + 2];
            int nt = 0;
            ts[nt++] = 0.0f;
            for (int i = 0, j = p->n - 1; i < p->n; j = i++) {
                float ex = p->x[i] - p->x[j], ey = p->y[i] - p->y[j];
                float den = dx * ey - dy * ex;
                if (fabsf(den) < 1e-6f) continue;
                float qx = p->x[j] - l->x0, qy = p->y[j] - l->y0;
                float tl = (qx * ey - qy * ex) / den;
                float te = (qx * dy - qy * dx) / den;
                if (tl > 0.0f && tl < 1.0f && te >= 0.0f && te <= 1.0f)
                    ts[nt++] = tl;
            }
            ts[nt++] = 1.0f;
            if (nt > 3) sort_floats(ts, nt);

            /* Relative depth margin: slightly wider on same object so face's own
             * silhouette edges stay sharp while back edges are hidden! */
            float bias = (p->obj && p->obj == l->obj) ? 0.962f : 0.988f;

            for (int i = 0; i + 1 < nt && nh < MAX_CUTS; i++) {
                if (ts[i + 1] - ts[i] < 1e-4f) continue;
                float tm = 0.5f * (ts[i] + ts[i + 1]);
                float mx = l->x0 + dx * tm, my = l->y0 + dy * tm;
                float wl = l->w0 + (l->w1 - l->w0) * tm;
                float wp = p->a * mx + p->b * my + p->c;
                if (wl >= wp * bias) continue;
                if (!poly_inside(p, mx, my)) continue;
                h0[nh] = ts[i];
                h1[nh] = ts[i + 1];
                nh++;
            }
        }

        if (nh == 0) {
            emit_seg(l, 0.0f, 1.0f);
            continue;
        }
        /* Sort hidden intervals by start and merge */
        for (int i = 1; i < nh; i++) {
            float a0 = h0[i], a1 = h1[i];
            int j = i - 1;
            while (j >= 0 && h0[j] > a0) { h0[j + 1] = h0[j]; h1[j + 1] = h1[j]; j--; }
            h0[j + 1] = a0; h1[j + 1] = a1;
        }
        float at = 0.0f;
        for (int i = 0; i < nh; i++) {
            if (h0[i] > at + 1e-4f) emit_seg(l, at, h0[i]);
            if (h1[i] > at) at = h1[i];
        }
        if (at < 1.0f - 1e-4f) emit_seg(l, at, 1.0f);
    }

    nBL = 0;
    nBP = 0;
    cur_obj = 0;
}

#define MAXV 1024

void v3d_model_m(const model *m, vec3 pos, const float rot[9], float scale)
{
    vec3 vv[MAXV];
    vec3 cv = cam_view(C, pos);
    float rad = m->radius * scale;
    if (cv.z + rad < C->near_z || cv.z - rad > C->fog_far) return;
    if (cv.z > rad) {
        float lim = (SCR_CX + 200.0f) / C->focal;
        if (fabsf(cv.x) - rad > lim * cv.z * 1.05f + rad) return;
        if (fabsf(cv.y) - rad > lim * cv.z * 1.05f + rad) return;
    }
    int nv = m->nv < MAXV ? m->nv : MAXV;
    for (int i = 0; i < nv; i++) {
        vec3 p = v3(m->v[i * 3] * scale, m->v[i * 3 + 1] * scale, m->v[i * 3 + 2] * scale);
        vv[i] = cam_view(C, vadd(pos, rot_apply(rot, p)));
    }
    for (int i = 0; i < m->ne; i++) {
        int a = m->e[i * 2], b = m->e[i * 2 + 1];
        if (a < nv && b < nv) v3d_line_view(vv[a], vv[b]);
    }
}

void v3d_model(const model *m, vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    v3d_model_m(m, pos, rot, scale);
}
