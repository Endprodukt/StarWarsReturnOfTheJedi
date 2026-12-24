/* v3d.h - 3D wireframe pipeline with solid-face hidden-line occlusion,
 * Atari QuadraScan color-vector style.
 *
 * World axes: x right, y up, z ahead. A camera has a position and three
 * axes (right, up, forward); points are taken into view space, clipped at
 * the near plane, projected (focal length in board units) and clipped to
 * the board's 0..4095 square. Lines dim with distance (fog_near..fog_far),
 * and when v3d_flush() runs, every buffered 3D line is clipped against all
 * closer opaque solid faces (both self-occlusion and inter-object occlusion).
 */
#ifndef RTJ_V3D_H
#define RTJ_V3D_H

#include <vectorpie/vp.h>
#include <math.h>

#define SCR_MAX 4095.0f
#define SCR_CX  2048.0f
#define SCR_CY  2048.0f
/* The board's square 0..4095 space fills a 4:3 tube: a board unit across
 * is a third wider than one up. 3D is squeezed across by this so circles
 * stay round on the monitor. */
#define ASPECT  0.75f

typedef struct { float x, y, z; } vec3;

static inline vec3  v3(float x, float y, float z) { vec3 r = { x, y, z }; return r; }
static inline vec3  vadd(vec3 a, vec3 b)    { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline vec3  vsub(vec3 a, vec3 b)    { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline vec3  vscale(vec3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float vdot(vec3 a, vec3 b)    { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float vlen(vec3 a)            { return sqrtf(vdot(a, a)); }
static inline vec3  vnorm(vec3 a)           { float l = vlen(a); return l > 1e-6f ? vscale(a, 1.0f / l) : a; }

typedef struct camera {
    vec3  pos, r, u, f;         /* position, right, up, forward */
    float focal;                /* board units at distance 1 */
    float near_z;
    float fog_near, fog_far;
    int   fog_fade;             /* 1: lines fade to nothing at fog_far (else they end at 20 %) */
} camera;

/* yaw: positive turns right; pitch: positive looks up; roll: positive banks
 * the picture clockwise (right wing down). Radians. */
void cam_set(camera *c, vec3 pos, float yaw, float pitch, float roll);
vec3 cam_view(const camera *c, vec3 world);             /* into view space */
/* Project a world point: 1 and the screen position (and view z) if it is in
 * front of the near plane, else 0. */
int  cam_project(const camera *c, vec3 world, float *sx, float *sy, float *z);
/* Screen radius of a sphere of world radius r at p, or -1 behind. */
float cam_radius(const camera *c, vec3 p, float r, float *sx, float *sy);

/* Rotation matrix (row major, 3x3) for yaw, pitch, roll as cam_set uses. */
void rot_matrix(float m[9], float yaw, float pitch, float roll);
vec3 rot_apply(const float m[9], vec3 v);

/* ---- drawing & 3D solid-face occlusion ------------------------------------ */

void v3d_begin(vp_dvg *d, const camera *c);
void v3d_camera(const camera *c);
/* Capture: while a buffer is given (2 points a segment), 3D lines are recorded
 * there in world space instead of drawn, and faces are ignored; NULL ends it.
 * For a thing that falls apart into its own lines (shatter_begin). */
void v3d_capture(vec3 *buf, int max_segs);
int  v3d_captured(void);                       /* another camera for what follows, the buffer kept */
float v3d_size(vec3 p, float r);                        /* a ball's radius on the screen now (-1: behind) */
void v3d_flush(void);                                   /* clip buffered lines against solid faces & emit */
void v3d_set_fade(float k);                             /* global 0..1 brightness fade for smooth transitions */
int  v3d_new_obj(void);                                 /* start a new solid object ID for self-occlusion */
void v3d_no_obj(void);                                  /* reset current object ID to 0 */

void v3d_color(int r, int g, int b);                    /* base color of what follows */
void v3d_line(vec3 a, vec3 b);                          /* world space */
void v3d_line_view(vec3 a, vec3 b);                     /* view space */
void v3d_dim(float k);                                  /* extra brightness factor (1 = none) */
float v3d_depth(vec3 w);                                /* view depth of a world point */

/* Register opaque convex faces that occlude lines behind them */
void v3d_occlude_face_view(const vec3 *pts, int n);
void v3d_occlude_face(const vec3 *world_pts, int n);
void v3d_occlude_tri(vec3 a, vec3 b, vec3 c);
void v3d_occlude_quad(vec3 a, vec3 b, vec3 c, vec3 d);
void v3d_occlude_box_m(vec3 pos, const float rot[9], float scale,
                       float x0, float y0, float z0, float x1, float y1, float z1);
/* 2D screen-space line & occluder with explicit inverse depth w (= 1/z;
 * use w = 500.0f for cockpit/mandibles foreground, w = 0.0005f for backdrop). */
void v3d_line_screen(float x0, float y0, float x1, float y1, float w, int r, int g, int b, float k);
void v3d_occlude_screen(const float *xs, const float *ys, int n, float w);

/* 2D: clipped to the board, current color as given (no fog, bypasses occlusion). */
void line2(vp_dvg *d, float x0, float y0, float x1, float y1);
extern int v3d_segs;                /* lines drawn (line2 and v3d) since the test last reset it */
void color2(vp_dvg *d, int r, int g, int b, float k);
/* Scales every later color2 brightness (attract page fades); 1 = off. */
void color2_scale(float k);
/* Lines above y are cut off (the HUD band stays clear of the playfield);
 * SCR_MAX for the whole board. */
void v3d_clip_top(float y);

typedef struct model {
    int nv, ne;
    const float *v;             /* nv * 3 */
    const unsigned short *e;    /* ne * 2 */
    float radius;               /* bounding radius (model units) */
} model;

void v3d_model(const model *m, vec3 pos, float yaw, float pitch, float roll, float scale);
void v3d_model_m(const model *m, vec3 pos, const float rot[9], float scale);

#endif
