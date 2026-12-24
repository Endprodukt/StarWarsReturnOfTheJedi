/* models.c - authentic Atari-style Star Wars wireframe models, 2D logos,
 * cockpits, and 3D Atari flight yoke, modeled after Atari's 1983 Star Wars
 * and 1985 The Empire Strikes Back QuadraScan color-vector arcade cabinets.
 */
#include "models.h"
#include "esb_rom.h"
#include "atst_walk.h"    /* the AT-ST walk cycle (tools/extract_atst_walk.py) */
#include <string.h>

#define POOL_V 18000
#define POOL_E 28000

static float          vpool[POOL_V * 3];
static unsigned short epool[POOL_E * 2];
static int nvp, nep;

model M_BIKE, M_RIDER, M_WALKER_HEAD, M_WALKER_PORT,
      M_TIE_BODY, M_TIE_WINGS, M_INT_BODY, M_INT_WINGS,
      M_XWING_HULL, M_XWING_RED, M_XWING_ENG,
      M_FALCON_HULL, M_FALCON_TRIM, M_FALCON_ENG,
      M_CRUISER, M_CRUISER_ENG, M_MONCAL, M_MONCAL_ENG,
      M_TURRET, M_REACTOR, M_GENERATOR, M_BOLT_DEBRIS;
static model M_SCOUT_WHITE, M_SCOUT_DARK;
static model M_TIE_LO, M_INT_LO;     /* far TIEs: outline only (owner, 2026-12-08: beam budget) */
static model M_TIE_ENG, M_INT_ENG, M_CRUISER_DETAIL, M_CRUISER_LO, M_WALKER_DETAIL;
static model M_SHUTTLE, M_SHUTTLE_ENG, M_EXECUTOR, M_EXECUTOR_ENG;
static model M_MONCAL_LO, M_NEBULON_LO, M_CORVETTE_LO;   /* afar: the long edges only */
static model M_NEBULON, M_NEBULON_ENG,
             M_CORVETTE, M_CORVETTE_ENG,
             M_TRANSPORT, M_TRANSPORT_ENG,
             M_YWING_HULL, M_YWING_TRIM, M_YWING_ENG,
             M_AWING_HULL, M_AWING_TRIM, M_AWING_ENG,
             M_BWING_HULL, M_BWING_TRIM, M_BWING_ENG;

/* ---- builder -------------------------------------------------------------- */

static model *cur;
static int    vbase;

static void begin(model *m)
{
    cur = m;
    vbase = nvp;
    m->v = &vpool[nvp * 3];
    m->e = &epool[nep * 2];
    m->nv = m->ne = 0;
}

static int V(float x, float y, float z)
{
    if (nvp >= POOL_V) return 0;
    vpool[nvp * 3] = x; vpool[nvp * 3 + 1] = y; vpool[nvp * 3 + 2] = z;
    nvp++;
    return cur->nv++;
}

static void E(int a, int b)
{
    if (nep >= POOL_E) return;
    epool[nep * 2] = (unsigned short)a;
    epool[nep * 2 + 1] = (unsigned short)b;
    nep++;
    cur->ne++;
}

static void loop(const int *i, int n)
{
    for (int k = 0; k < n; k++) E(i[k], i[(k + 1) % n]);
}

static void box(float x0, float y0, float z0, float x1, float y1, float z1)
{
    int a = V(x0, y0, z0), b = V(x1, y0, z0), c = V(x1, y1, z0), d = V(x0, y1, z0);
    int e = V(x0, y0, z1), f = V(x1, y0, z1), g = V(x1, y1, z1), h = V(x0, y1, z1);
    int q0[4] = { a, b, c, d }, q1[4] = { e, f, g, h };
    loop(q0, 4); loop(q1, 4);
    E(a, e); E(b, f); E(c, g); E(d, h);
}

static int ring(float cx, float cy, float cz, float r, int n, int axis, float phase)
{
    int first = cur->nv;
    for (int k = 0; k < n; k++) {
        float a = phase + 6.2831853f * k / n;
        float s = r * sinf(a), c = r * cosf(a);
        if (axis == 0)      V(cx, cy + c, cz + s);
        else if (axis == 1) V(cx + c, cy, cz + s);
        else                V(cx + c, cy + s, cz);
    }
    for (int k = 0; k < n; k++) E(first + k, first + (k + 1) % n);
    return first;
}

static void finish(void)
{
    float r = 0;
    for (int i = 0; i < cur->nv; i++) {
        const float *p = &cur->v[i * 3];
        float d = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        if (d > r) r = d;
    }
    cur->radius = r;
    (void)vbase;
}

/* A model for afar (vertex clustering): the points snapped to a grid of
 * frac of its radius, each cell's points merged into one (their mean), the
 * edges that fall within a cell and the doubled ones dropped. The hull keeps
 * its outline and stays one connected drawing; the small details collapse.
 * (Keeping only the long edges left loose strokes; owner, 2026-12-06.) */
static void make_lo(const model *src, model *dst, float frac)
{
    enum { MAXV = 1024 };
    static int key[MAXV], map[MAXV], cnt[MAXV];
    static float sum[MAXV * 3];
    float g = frac * src->radius;
    int nc = 0;
    for (int i = 0; i < src->nv && i < MAXV; i++) {
        const float *a = &src->v[i * 3];
        int kx = (int)floorf(a[0] / g), ky = (int)floorf(a[1] / g), kz = (int)floorf(a[2] / g);
        int k = (kx & 1023) | ((ky & 1023) << 10) | ((kz & 1023) << 20), c = 0;
        while (c < nc && key[c] != k) c++;
        if (c == nc) { key[nc] = k; cnt[nc] = 0; sum[nc * 3] = sum[nc * 3 + 1] = sum[nc * 3 + 2] = 0; nc++; }
        map[i] = c;
        cnt[c]++;
        sum[c * 3] += a[0]; sum[c * 3 + 1] += a[1]; sum[c * 3 + 2] += a[2];
    }
    if (src->nv > MAXV || nvp + nc > POOL_V) { *dst = *src; return; }
    dst->v = &vpool[nvp * 3];
    dst->nv = nc;
    dst->radius = src->radius;
    for (int c = 0; c < nc; c++) {
        vpool[nvp * 3] = sum[c * 3] / cnt[c];
        vpool[nvp * 3 + 1] = sum[c * 3 + 1] / cnt[c];
        vpool[nvp * 3 + 2] = sum[c * 3 + 2] / cnt[c];
        nvp++;
    }
    dst->e = &epool[nep * 2];
    dst->ne = 0;
    for (int k = 0; k < src->ne && nep < POOL_E; k++) {
        int a = map[src->e[k * 2]], b = map[src->e[k * 2 + 1]];
        if (a == b) continue;
        if (a > b) { int t = a; a = b; b = t; }
        int dup = 0;
        for (int q = 0; q < dst->ne && !dup; q++)
            dup = dst->e[q * 2] == a && dst->e[q * 2 + 1] == b;
        if (dup) continue;
        epool[nep * 2] = (unsigned short)a;
        epool[nep * 2 + 1] = (unsigned short)b;
        nep++;
        dst->ne++;
    }
}

/* ---- 74-Z Imperial Speeder Bike & Scout Trooper --------------------------- */

static void build_bike(void)
{
    begin(&M_BIKE);
    int r0 = V(-0.32f, 0.02f, -1.75f), r1 = V(0.32f, 0.02f, -1.75f),
        r2 = V(0.42f, 0.36f, -1.45f), r3 = V(0.0f, 0.56f, -1.55f),
        r4 = V(-0.42f, 0.36f, -1.45f);
    int f0 = V(-0.18f, 0.06f, 0.95f), f1 = V(0.18f, 0.06f, 0.95f),
        f2 = V(0.24f, 0.32f, 0.85f), f3 = V(0.0f, 0.44f, 0.72f),
        f4 = V(-0.24f, 0.32f, 0.85f);
    int rr[5] = { r0, r1, r2, r3, r4 }, ff[5] = { f0, f1, f2, f3, f4 };
    loop(rr, 5); loop(ff, 5);
    for (int k = 0; k < 5; k++) E(rr[k], ff[k]);
    E(V(-0.24f, 0.18f, -1.76f), V(0.24f, 0.18f, -1.76f));
    for (int s = -1; s <= 1; s += 2) {
        E(V(0.20f * s, 0.16f, 0.65f), V(0.40f * s, 0.14f, 3.10f));
        int v0 = V(0.40f * s, -0.24f, 2.75f), v1 = V(0.40f * s, -0.24f, 3.35f),
            v2 = V(0.48f * s, 0.46f, 3.20f), v3_ = V(0.48f * s, 0.46f, 2.85f);
        int vv[4] = { v0, v1, v2, v3_ };
        loop(vv, 4);
    }
    E(V(-0.40f, 0.14f, 2.95f), V(0.40f, 0.14f, 2.95f));
    E(V(0.0f, -0.08f, 0.7f), V(0.0f, -0.08f, 1.85f));
    for (int s = -1; s <= 1; s += 2) {
        int a = V(0.32f * s, 0.36f, -1.25f), b = V(0.68f * s, 0.78f, -1.85f),
            c = V(0.45f * s, 0.42f, -1.72f);
        E(a, b); E(b, c);
        E(V(0.35f * s, 0.12f, -1.2f), V(0.65f * s, 0.04f, -1.7f));
    }
    for (int s = -1; s <= 1; s += 2)
        E(V(0.08f * s, 0.50f, 0.15f), V(0.32f * s, 0.62f, 0.22f));
    finish();
}

/* Film-accurate ROTJ Imperial Scout Trooper (Biker Scout) crouched forward on
 * the 74-Z speeder bike: white armor plates + iconic hooded-visor snout helmet
 * + compact square backpack (M_SCOUT_WHITE), over dark charcoal body-glove
 * limbs, midriff and recessed T-visor/vocoder (M_SCOUT_DARK). */
static void build_scout_rider(void)
{
    /* Pared down (owner, 2026-12-05: ~310 strokes a rider, up to five bikes
     * at once): ~70, the shape kept: chest plate, backpack, shoulder bells,
     * limbs as single strokes, the helmet's dome, hood, snout and visor. */
    /* ---- White Scout Trooper armor & helmet ---- */
    begin(&M_SCOUT_WHITE);
    /* Sleek forward-leaning chestplate & upper backplate */
    int w0 = V(-0.19f, 0.78f, -0.82f), w1 = V( 0.19f, 0.78f, -0.82f),
        w2 = V( 0.18f, 0.80f, -0.50f), w3 = V(-0.18f, 0.80f, -0.50f);
    int c0 = V(-0.25f, 1.18f, -0.66f), c1 = V( 0.25f, 1.18f, -0.66f),
        c2 = V( 0.24f, 1.14f, -0.34f), c3 = V(-0.24f, 1.14f, -0.34f);
    int ww[4] = { w0, w1, w2, w3 }, cc[4] = { c0, c1, c2, c3 };
    loop(ww, 4); loop(cc, 4);
    for (int k = 0; k < 4; k++) E(ww[k], cc[k]);
    E(V( 0.00f, 1.14f, -0.34f), V(0.00f, 0.84f, -0.46f));      /* the chest's middle */
    /* the square backpack hugging his leaning back */
    box(-0.16f, 0.82f, -1.03f, 0.16f, 1.16f, -0.78f);
    for (int s = -1; s <= 1; s += 2) {
        /* the shoulder bell */
        int p0 = V(0.22f * s, 1.22f, -0.62f), p1 = V(0.36f * s, 1.12f, -0.58f),
            p2 = V(0.36f * s, 1.08f, -0.36f), p3 = V(0.22f * s, 1.18f, -0.34f);
        int pp[4] = { p0, p1, p2, p3 };
        loop(pp, 4);
        /* forearm to the handlebar, shin down to the stirrup, the boot */
        E(V(0.32f * s, 0.80f, -0.14f), V(0.30f * s, 0.65f, 0.16f));
        int kn = V(0.23f * s, 0.60f, -0.24f), an = V(0.26f * s, 0.24f, -0.40f);
        E(kn, an);
        E(an, V(0.26f * s, 0.22f, -0.12f));
    }
    /* the helmet: dome, the hood over the eyes, the snout */
    {
        float hy = 1.37f, hz = -0.34f;
        int r0 = ring(0.0f, hy + 0.03f, hz - 0.04f, 0.155f, 6, 1, 0.5236f);
        int top = V(0.0f, hy + 0.17f, hz - 0.05f);
        for (int k = 0; k < 6; k++) E(r0 + k, r0 + (k + 1) % 6);
        for (int k = 0; k < 6; k += 2) E(r0 + k, top);
        int b0 = V(-0.155f, hy + 0.07f, hz + 0.02f), b1 = V( 0.155f, hy + 0.07f, hz + 0.02f),
            b2 = V( 0.135f, hy + 0.05f, hz + 0.24f), b3 = V(-0.135f, hy + 0.05f, hz + 0.24f);
        int bb[4] = { b0, b1, b2, b3 };
        loop(bb, 4);
        int j0 = V(-0.150f, hy - 0.07f, hz - 0.02f), j1 = V( 0.150f, hy - 0.07f, hz - 0.02f),
            j2 = V( 0.090f, hy - 0.09f, hz + 0.23f), j3 = V(-0.090f, hy - 0.09f, hz + 0.23f);
        int jj[4] = { j0, j1, j2, j3 };
        loop(jj, 4);
        E(b0, j0); E(b1, j1);
    }
    finish();

    /* ---- Dark Charcoal Body-Glove, Visor ---- */
    begin(&M_SCOUT_DARK);
    {   /* the midriff under the armour, the neck */
        int m0 = V(-0.16f, 0.74f, -0.82f), m1 = V(0.16f, 0.74f, -0.82f),
            m2 = V(0.16f, 0.76f, -0.54f), m3 = V(-0.16f, 0.76f, -0.54f);
        int mm[4] = { m0, m1, m2, m3 };
        loop(mm, 4);
        E(V(0.0f, 1.18f, -0.44f), V(0.0f, 1.30f, -0.40f));
    }
    for (int s = -1; s <= 1; s += 2) {
        E(V(0.30f * s, 1.02f, -0.46f), V(0.32f * s, 0.80f, -0.14f));   /* upper arm */
        E(V(0.16f * s, 0.66f, -0.74f), V(0.23f * s, 0.60f, -0.24f));   /* thigh */
    }
    {   /* the T-visor under the hood, the nose bridge */
        float hy = 1.37f, hz = -0.34f;
        int v0 = V(-0.125f, hy + 0.042f, hz + 0.21f), v1 = V( 0.125f, hy + 0.042f, hz + 0.21f),
            v2 = V( 0.110f, hy - 0.015f, hz + 0.22f), v3_ = V(-0.110f, hy - 0.015f, hz + 0.22f);
        int vv[4] = { v0, v1, v2, v3_ };
        loop(vv, 4);
        E(V(0.0f, hy - 0.015f, hz + 0.23f), V(0.0f, hy - 0.075f, hz + 0.24f));
    }
    finish();
}

static void build_rider(void)
{
    begin(&M_RIDER);
    int w0 = V(-0.17f, 0.62f, -0.90f), w1 = V(0.17f, 0.62f, -0.90f),
        w2 = V(0.17f, 0.62f, -0.66f), w3 = V(-0.17f, 0.62f, -0.66f);
    int c0 = V(-0.24f, 1.12f, -0.70f), c1 = V(0.24f, 1.12f, -0.70f),
        c2 = V(0.24f, 1.08f, -0.42f), c3 = V(-0.24f, 1.08f, -0.42f);
    int ww[4] = { w0, w1, w2, w3 }, cc[4] = { c0, c1, c2, c3 };
    loop(ww, 4); loop(cc, 4);
    for (int k = 0; k < 4; k++) E(ww[k], cc[k]);
    E(V(-0.18f, 0.70f, -0.64f), V(0.18f, 0.70f, -0.64f));
    box(-0.14f, 0.76f, -0.98f, 0.14f, 1.08f, -0.74f);
    for (int s = -1; s <= 1; s += 2) {
        int p0 = V(0.20f * s, 1.16f, -0.70f), p1 = V(0.34f * s, 1.08f, -0.62f),
            p2 = V(0.34f * s, 1.04f, -0.44f), p3 = V(0.20f * s, 1.12f, -0.40f);
        int pp[4] = { p0, p1, p2, p3 };
        loop(pp, 4);
        int a0 = V(0.28f * s, 1.04f, -0.52f), a1 = V(0.32f * s, 0.82f, -0.22f),
            a2 = V(0.29f * s, 0.64f, 0.20f);
        E(a0, a1); E(a1, a2);
        int l0 = V(0.13f * s, 0.62f, -0.76f), l1 = V(0.22f * s, 0.66f, -0.22f),
            l2 = V(0.26f * s, 0.24f, -0.36f), l3 = V(0.26f * s, 0.24f, -0.10f);
        E(l0, l1); E(l1, l2); E(l2, l3);
    }
    float hy = 1.35f, hz = -0.50f;
    E(V(0.0f, 1.12f, -0.56f), V(0.0f, 1.22f, -0.52f));
    ring(0.0f, hy, hz - 0.02f, 0.16f, 8, 1, 0.3927f);
    int s0 = V(-0.14f, hy + 0.09f, hz + 0.02f), s1 = V(0.14f, hy + 0.09f, hz + 0.02f),
        s2 = V(0.12f, hy + 0.06f, hz + 0.24f), s3 = V(-0.12f, hy + 0.06f, hz + 0.24f);
    int sn0[4] = { s0, s1, s2, s3 };
    loop(sn0, 4);
    int m0 = V(-0.11f, hy - 0.10f, hz + 0.02f), m1 = V(0.11f, hy - 0.10f, hz + 0.02f),
        m2 = V(0.09f, hy - 0.08f, hz + 0.22f), m3 = V(-0.09f, hy - 0.08f, hz + 0.22f);
    int sn1[4] = { m0, m1, m2, m3 };
    loop(sn1, 4);
    E(s0, m0); E(s1, m1); E(s2, m2); E(s3, m3);
    E(V(-0.11f, hy - 0.01f, hz + 0.23f), V(0.11f, hy - 0.01f, hz + 0.23f));
    finish();
}

/* ---- Film-Accurate ROTJ Imperial AT-ST Scout Walker ----------------------- */
/* Multi-faceted armored wedge cab with overhanging twin eye-brow visors,
 * top commander hatch, rear radiator engine bustle, triple weapon pods
 * (twin chin blasters, port twin light blasters, starboard concussion grenade
 * launcher), rotary hip drums, hydraulic reverse-knee legs & 2-claw feet. */

static void build_walker_head(void)
{
    begin(&M_WALKER_HEAD);
    /* Multi-station sculpted armored cab: narrow beveled nose -> wide mid-cheeks -> rear */
    /* Front lower chin bevel (y = 0.22..0.72) */
    int c0 = V(-0.62f, 0.22f,  1.12f), c1 = V( 0.62f, 0.22f,  1.12f);
    /* Front armored glacis face (sloped slightly backward from jaw to brow) */
    int f0 = V(-0.76f, 0.72f,  1.34f), f1 = V( 0.76f, 0.72f,  1.34f),
        f2 = V( 0.66f, 2.74f,  1.06f), f3 = V(-0.66f, 2.74f,  1.06f);
    /* Wide mid-cheek armor shoulders (z = +0.18) */
    int m0 = V(-0.96f, 0.36f,  0.18f), m1 = V( 0.96f, 0.36f,  0.18f),
        m2 = V( 0.92f, 2.98f,  0.12f), m3 = V(-0.92f, 2.98f,  0.12f);
    /* Rear armor bulkhead (z = -0.96) */
    int b0 = V(-0.94f, 0.34f, -0.96f), b1 = V( 0.94f, 0.34f, -0.96f),
        b2 = V( 0.88f, 2.92f, -0.96f), b3 = V(-0.88f, 2.92f, -0.96f);

    int ff[4] = { f0, f1, f2, f3 };
    int mm[4] = { m0, m1, m2, m3 };
    int bb[4] = { b0, b1, b2, b3 };
    loop(ff, 4); loop(mm, 4); loop(bb, 4);
    for (int k = 0; k < 4; k++) { E(ff[k], mm[k]); E(mm[k], bb[k]); }
    /* Lower chin bevel edges */
    E(c0, c1); E(c0, f0); E(c1, f1); E(c0, m0); E(c1, m1);
    /* Front nose horizontal crease below eye viewports */
    E(V(-0.72f, 1.56f, 1.22f), V(0.72f, 1.56f, 1.22f));

    /* Iconic twin overhanging armored eyebrow visor hoods ("angry AT-ST eyes") */
    for (int s = -1; s <= 1; s += 2) {
        float x0 = 0.08f * s, x1 = 0.62f * s;
        int e0 = V(x0, 2.48f, 1.11f), e1 = V(x1, 2.44f, 1.11f),
            e2 = V(x1, 2.38f, 1.40f), e3 = V(x0, 2.42f, 1.40f);
        int ee[4] = { e0, e1, e2, e3 };
        loop(ee, 4);
        /* Side visor flaps framing each eye */
        E(e2, V(x1, 1.88f, 1.32f));
        E(e3, V(x0, 1.92f, 1.32f));
    }

    /* Sloped roof Commander's Top Hatch cupola & hinge */
    int h0 = ring(0.0f, 2.98f, -0.26f, 0.44f, 8, 1, 0.3927f);
    int h1 = ring(0.0f, 3.16f, -0.26f, 0.36f, 8, 1, 0.3927f);
    for (int k = 0; k < 8; k += 2) E(h0 + k, h1 + k);
    E(V(-0.24f, 3.16f, -0.62f), V(0.24f, 3.16f, -0.62f));

    /* Stepped rear engine & cooling bustle (prominent from behind in External View) */
    box(-0.74f, 0.56f, -1.32f, 0.74f, 2.42f, -0.96f);
    /* Upper rear armored overhang lip */
    E(V(-0.74f, 2.42f, -1.32f), V(-0.88f, 2.92f, -0.96f));
    E(V( 0.74f, 2.42f, -1.32f), V( 0.88f, 2.92f, -0.96f));

    /* Cylindrical armored turret swivel neck ring + pelvis chassis + hip rotary drums */
    int nk0 = ring(0.0f, 0.06f, -0.15f, 0.62f, 8, 1, 0.3927f);
    int nk1 = ring(0.0f, 0.34f, -0.15f, 0.62f, 8, 1, 0.3927f);
    for (int k = 0; k < 8; k += 2) E(nk0 + k, nk1 + k);
    /* Lower pelvis chassis & aft counterweight power pack */
    box(-0.60f, -0.36f, -1.08f, 0.60f, 0.18f, 0.52f);
    box(-0.46f, -0.28f, -1.34f, 0.46f, 0.34f, -1.08f);
    /* Cylindrical dual-ring hip actuator drums on port & starboard */
    for (int s = -1; s <= 1; s += 2) {
        int d0 = ring(0.62f * s, 0.12f, -0.35f, 0.44f, 8, 0, 0.3927f);
        int d1 = ring(1.16f * s, 0.12f, -0.35f, 0.42f, 8, 0, 0.3927f);
        for (int k = 0; k < 8; k += 2) E(d0 + k, d1 + k);
        /* Rear hip stabilizer cowling */
        box(0.62f * s, -0.24f, -1.16f, 1.06f * s, 0.42f, -0.76f);
    }
    finish();

    /* Metallic steel-cyan weapon pods, barrels, cheek viewports & rear radiator louvers */
    begin(&M_WALKER_DETAIL);
    /* 1. Twin Heavy Chin Blaster Cannons under the front nose bevel */
    box(-0.34f, 0.14f, 1.12f, 0.34f, 0.56f, 1.56f);
    for (int s = -1; s <= 1; s += 2) {
        float bx = 0.21f * s;
        E(V(bx, 0.38f, 1.56f), V(bx, 0.34f, 2.42f));
        E(V(bx, 0.28f, 1.56f), V(bx, 0.24f, 2.42f));
        E(V(bx - 0.05f, 0.29f, 2.26f), V(bx + 0.05f, 0.29f, 2.26f));
        /* Recoil jacket collar */
        box(bx - 0.07f, 0.24f, 1.56f, bx + 0.07f, 0.42f, 1.88f);
    }
    /* 2. Port (left cheek) Twin Light Blaster Cannon Pod */
    box(-1.26f, 0.92f, -0.18f, -0.92f, 1.50f, 0.86f);
    for (int k = 0; k < 2; k++) {
        float by = k == 0 ? 1.08f : 1.34f;
        E(V(-1.12f, by + 0.03f, 0.86f), V(-1.12f, by + 0.03f, 2.08f));
        E(V(-1.12f, by - 0.03f, 0.86f), V(-1.12f, by - 0.03f, 2.08f));
        E(V(-1.18f, by, 1.94f), V(-1.06f, by, 1.94f));
    }
    /* 3. Starboard (right cheek) Concussion Grenade Launcher Pod */
    box(0.92f, 0.92f, -0.12f, 1.28f, 1.50f, 0.96f);
    ring(1.10f, 1.21f, 1.00f, 0.22f, 6, 2, 0.0f);
    ring(1.10f, 1.21f, 1.02f, 0.09f, 6, 2, 0.0f);
    /* Side armored cheek viewport slits & rear cooling radiator louver slats */
    for (int s = -1; s <= 1; s += 2) {
        int sv[4] = {
            V(0.95f * s, 1.96f,  0.04f), V(0.94f * s, 1.96f, -0.46f),
            V(0.92f * s, 2.26f, -0.46f), V(0.93f * s, 2.26f,  0.04f)
        };
        loop(sv, 4);
    }
    for (int k = 0; k < 4; k++) {
        float ry = 0.88f + k * 0.40f;
        E(V(-0.62f, ry, -1.33f), V(0.62f, ry, -1.33f));
    }
    /* Rear twin circular engine exhaust ports */
    ring(-0.34f, 0.72f, -1.33f, 0.14f, 6, 2, 0.0f);
    ring( 0.34f, 0.72f, -1.33f, 0.14f, 6, 2, 0.0f);
    /* Roof periscope / sensor mast */
    E(V(-0.28f, 2.98f, 0.38f), V(-0.28f, 3.38f, 0.38f));
    E(V(-0.28f, 3.38f, 0.38f), V(-0.28f, 3.38f, 0.54f));
    finish();

    /* Flashing red / yellow front twin viewport gun-port weakspot (centered at 0, 2.2, 1.24) */
    begin(&M_WALKER_PORT);
    for (int s = -1; s <= 1; s += 2) {
        float x0 = 0.10f * s, x1 = 0.56f * s;
        int p0 = V(x0, 1.92f, 1.26f), p1 = V(x1, 1.90f, 1.26f),
            p2 = V(x1, 2.38f, 1.20f), p3 = V(x0, 2.40f, 1.20f);
        int pp[4] = { p0, p1, p2, p3 };
        loop(pp, 4);
        /* Glowing horizontal viewport slit inside each armored eye */
        E(V(x0, 2.16f, 1.25f), V(x1, 2.14f, 1.25f));
    }
    /* Central targeting sensor strip between the two eyes */
    E(V(-0.08f, 2.16f, 1.24f), V(0.08f, 2.16f, 1.24f));
    finish();
}

/* ---- TIE Fighter & TIE Interceptor ---------------------------------------- */

static void build_tie_cockpit(model *dst, model *eng, float pylon_x)
{
    begin(dst);
    /* Geodesic spherical cockpit ball (5 latitude rings + 8 meridian ribs) */
    int r_bk  = ring(0, 0, -0.78f, 0.42f, 8, 2, 0.3927f);
    int r_rm  = ring(0, 0, -0.46f, 0.76f, 8, 2, 0.3927f);
    int r_eq  = ring(0, 0,  0.00f, 0.88f, 8, 2, 0.3927f);
    int r_fm  = ring(0, 0,  0.46f, 0.76f, 8, 2, 0.3927f);
    int r_v0  = ring(0, 0,  0.76f, 0.54f, 8, 2, 0.3927f);
    int r_v1  = ring(0, 0,  0.89f, 0.46f, 8, 2, 0.3927f);
    int r_vi  = ring(0, 0,  0.92f, 0.16f, 8, 2, 0.3927f);
    for (int k = 0; k < 8; k++) {
        E(r_bk + k, r_rm + k);
        E(r_rm + k, r_eq + k);
        E(r_eq + k, r_fm + k);
        E(r_fm + k, r_v0 + k);
        E(r_v0 + k, r_v1 + k);
        E(r_v1 + k, r_vi + k);
    }
    /* Dorsal circular access hatch & aft hinge spine */
    ring(0, 0.88f,  0.00f, 0.36f, 6, 1, 0.0f);
    ring(0, 0.91f,  0.00f, 0.21f, 6, 1, 0.0f);
    E(V(0, 0.89f, -0.36f), V(0, 0.78f, -0.68f));
    /* Tapered octagonal wing pylons with mid-span structural collars */
    for (int s = -1; s <= 1; s += 2) {
        int p0 = ring(0.76f * s, 0, 0, 0.36f, 8, 0, 0.3927f);
        int p1 = ring((0.76f + (pylon_x - 0.76f) * 0.48f) * s, 0, 0, 0.26f, 8, 0, 0.3927f);
        int p2 = ring(pylon_x * s, 0, 0, 0.22f, 8, 0, 0.3927f);
        for (int k = 0; k < 8; k += 2) {
            E(p0 + k, p1 + k);
            E(p1 + k, p2 + k);
        }
        /* Upper & lower pylon root gusset braces */
        E(V(0.76f * s,  0.52f, 0.0f), V(1.38f * s,  0.26f, 0.0f));
        E(V(0.76f * s, -0.52f, 0.0f), V(1.38f * s, -0.26f, 0.0f));
    }
    /* Armored under-chin laser cannon block & twin barrels with muzzle collars */
    box(-0.34f, -0.76f, 0.32f, 0.34f, -0.50f, 0.86f);
    for (int s = -1; s <= 1; s += 2) {
        float cx = 0.24f * s;
        E(V(cx, -0.60f, 0.86f), V(cx, -0.60f, 1.48f));
        E(V(cx, -0.66f, 0.86f), V(cx, -0.66f, 1.48f));
        E(V(cx - 0.04f, -0.63f, 1.38f), V(cx + 0.04f, -0.63f, 1.38f));
    }
    finish();

    /* Twin Ion Engine glowing rear thruster ports */
    begin(eng);
    for (int s = -1; s <= 1; s += 2) {
        ring(0.20f * s, 0.0f, -0.88f, 0.13f, 6, 2, 0.0f);
        E(V(0.20f * s - 0.08f, 0.0f, -0.89f), V(0.20f * s + 0.08f, 0.0f, -0.89f));
        E(V(0.20f * s, -0.08f, -0.89f), V(0.20f * s, 0.08f, -0.89f));
    }
    finish();
}

static void build_tie_fighter(void)
{
    build_tie_cockpit(&M_TIE_BODY, &M_TIE_ENG, 2.45f);
    begin(&M_TIE_WINGS);
    static const float hy[6] = {  0.00f,  2.60f,  2.60f,  0.00f, -2.60f, -2.60f };
    static const float hz[6] = {  2.35f,  1.25f, -1.25f, -2.35f, -1.25f,  1.25f };
    for (int s = -1; s <= 1; s += 2) {
        float x = 2.45f * s;
        float xo = 2.62f * s;
        int h[6], hi[6], c[6], co[6];
        for (int k = 0; k < 6; k++) {
            h[k]  = V(x,  hy[k],         hz[k]);
            hi[k] = V(x,  hy[k] * 0.90f, hz[k] * 0.90f);
            c[k]  = V(x,  hy[k] * 0.22f, hz[k] * 0.23f);
            co[k] = V(xo, hy[k] * 0.15f, hz[k] * 0.16f);
        }
        /* Outer perimeter frame, inset solar-panel bezel & 3D raised hub boss */
        loop(h, 6);
        loop(hi, 6);
        loop(c, 6);
        loop(co, 6);
        for (int k = 0; k < 6; k++) {
            E(c[k], h[k]);
            E(c[k], co[k]);
        }
        /* Twin horizontal structural spine ribs (fore & aft) */
        for (int sy = -1; sy <= 1; sy += 2) {
            E(V(x, 0.14f * sy,  0.54f), V(x, 0.14f * sy,  2.22f));
            E(V(x, 0.14f * sy, -0.54f), V(x, 0.14f * sy, -2.22f));
        }
        /* Iconic vertical solar collector panel louver ribs */
        static const float lz[4] = { -1.55f, -0.78f, 0.78f, 1.55f };
        for (int k = 0; k < 4; k++) {
            float z = lz[k];
            float az = fabsf(z);
            float ymax = az <= 1.25f ? 2.34f : 2.34f * (2.18f - az) / (2.18f - 1.12f);
            if (ymax < 0.35f) continue;
            E(V(x,  0.16f, z), V(x,  ymax, z));
            E(V(x, -0.16f, z), V(x, -ymax, z));
        }
        /* Upper & lower center vertical ribs above/below hub */
        E(V(x,  0.58f, 0.0f), V(x,  2.34f, 0.0f));
        E(V(x, -0.58f, 0.0f), V(x, -2.34f, 0.0f));
    }
    finish();
}

/* the far TIE: the ball as two rings, the pylons as lines, the wings' outline
 * (fighter: hexagon, hub, spokes; interceptor: the dagger blades) - about a
 * fifth of the lines of the near one, which are a blur at that size anyway */
static void build_tie_lo(model *dst, int inter)
{
    begin(dst);
    ring(0, 0, 0, 0.88f, 8, 2, 0.3927f);
    ring(0, 0, 0, 0.88f, 8, 0, 0.3927f);
    for (int s = -1; s <= 1; s += 2) {
        if (!inter) {
            float x = 2.45f * s;
            static const float hy[6] = {  0.00f,  2.60f,  2.60f,  0.00f, -2.60f, -2.60f };
            static const float hz[6] = {  2.35f,  1.25f, -1.25f, -2.35f, -1.25f,  1.25f };
            int h[6], c[6];
            for (int k = 0; k < 6; k++) {
                h[k] = V(x, hy[k], hz[k]);
                c[k] = V(x, hy[k] * 0.22f, hz[k] * 0.23f);
            }
            loop(h, 6);
            loop(c, 6);
            for (int k = 0; k < 6; k++) E(c[k], h[k]);
            E(V(0.88f * s, 0, 0), V(x, 0, 0));
        } else {
            float xo = 2.35f * s, xi = 1.38f * s;
            int m_f  = V(xo,  0.00f,  0.55f), m_b  = V(xo,  0.00f, -2.25f);
            int u_f  = V(xo,  0.88f,  1.25f), u_b  = V(xo,  0.88f, -2.05f);
            int d_f  = V(xo, -0.88f,  1.25f), d_b  = V(xo, -0.88f, -2.05f);
            int ut_f = V(xi,  2.35f,  3.55f), ut_b = V(xi,  2.35f, -1.55f);
            int dt_f = V(xi, -2.35f,  3.55f), dt_b = V(xi, -2.35f, -1.55f);
            E(m_f, u_f); E(u_f, u_b); E(u_b, m_b);
            E(m_f, d_f); E(d_f, d_b); E(d_b, m_b);
            E(u_f, ut_f); E(ut_f, ut_b); E(ut_b, u_b);
            E(d_f, dt_f); E(dt_f, dt_b); E(dt_b, d_b);
            E(V(0.88f * s, 0, 0), V(xo, 0, -0.35f));
        }
    }
    finish();
}

static void build_tie_interceptor(void)
{
    build_tie_cockpit(&M_INT_BODY, &M_INT_ENG, 2.35f);
    begin(&M_INT_WINGS);
    for (int s = -1; s <= 1; s += 2) {
        float xo = 2.35f * s, xi = 1.38f * s, xh = 2.54f * s;
        /* Sharp V-notched forward dagger wings (upper & lower bent panels) */
        int m_f  = V(xo,  0.00f,  0.55f), m_b  = V(xo,  0.00f, -2.25f);
        int u_f  = V(xo,  0.88f,  1.25f), u_b  = V(xo,  0.88f, -2.05f);
        int d_f  = V(xo, -0.88f,  1.25f), d_b  = V(xo, -0.88f, -2.05f);
        int ut_f = V(xi,  2.35f,  3.55f), ut_b = V(xi,  2.35f, -1.55f);
        int dt_f = V(xi, -2.35f,  3.55f), dt_b = V(xi, -2.35f, -1.55f);
        E(m_f, u_f); E(u_f, u_b); E(u_b, m_b);
        E(m_f, d_f); E(d_f, d_b); E(d_b, m_b);
        E(u_f, ut_f); E(ut_f, ut_b); E(ut_b, u_b);
        E(d_f, dt_f); E(dt_f, dt_b); E(dt_b, d_b);

        /* 3D raised hexagonal wing hub boss & radiating structural struts */
        int h_in[6], h_out[6];
        static const float hy[6] = { 0.0f, 0.42f, 0.42f, 0.0f, -0.42f, -0.42f };
        static const float hz[6] = { 0.45f, 0.22f, -0.22f, -0.45f, -0.22f, 0.22f };
        for (int k = 0; k < 6; k++) {
            h_in[k]  = V(xo, hy[k],         -0.35f + hz[k]);
            h_out[k] = V(xh, hy[k] * 0.68f, -0.35f + hz[k] * 0.68f);
        }
        loop(h_in, 6);
        loop(h_out, 6);
        for (int k = 0; k < 6; k++) E(h_in[k], h_out[k]);
        E(h_in[0], m_f); E(h_in[3], m_b);
        E(h_in[1], u_f); E(h_in[2], u_b);
        E(h_in[5], d_f); E(h_in[4], d_b);

        /* Inset solar-collector panel ribs on canted upper & lower dagger blades */
        for (int sy = -1; sy <= 1; sy += 2) {
            float y_bend = 0.88f * sy, y_tip = 2.35f * sy;
            /* Mid-crease structural rib along bent elbow */
            E(V(xo, y_bend, -0.35f), V(xi, y_tip, 0.85f));
            /* Longitudinal solar panel divider mid-way up each canted blade */
            float xm = 0.5f * (xo + xi), ym = 0.5f * (y_bend + y_tip);
            E(V(xm, ym, -1.80f), V(xm, ym, 2.40f));
            /* Forward & aft transverse solar cell ribs across canted blade */
            E(V(xo, y_bend,  0.40f), V(xi, y_tip,  2.10f));
            E(V(xo, y_bend, -1.15f), V(xi, y_tip, -0.35f));
            /* Inner bevel frame along outer dagger leading edge */
            E(V(xo + (xi - xo) * 0.14f, y_bend + (y_tip - y_bend) * 0.14f,  0.95f),
              V(xo + (xi - xo) * 0.86f, y_bend + (y_tip - y_bend) * 0.86f,  2.95f));

            /* Heavy wingtip laser cannon housing pod + twin-line barrel + muzzle collar */
            float cw = 0.14f;
            box(xi - cw, y_tip - cw, 2.75f, xi + cw, y_tip + cw, 3.72f);
            E(V(xi, y_tip + 0.05f, 3.72f), V(xi, y_tip + 0.05f, 4.48f));
            E(V(xi, y_tip - 0.05f, 3.72f), V(xi, y_tip - 0.05f, 4.48f));
            E(V(xi - 0.09f, y_tip, 4.32f), V(xi + 0.09f, y_tip, 4.32f));
        }
    }
    finish();
}

/* ---- Friendly Rebel X-Wing Fighter (for Battle of Endor space action) ----- */

static void build_xwing(void)
{
    begin(&M_XWING_HULL);
    /* Multi-station T-65 hexagonal fuselage & sleek tapered nose (+z forward) */
    static const float fz[5] = { -2.50f, -0.35f,  1.10f,  2.65f,  4.05f };
    static const float fw[5] = {  0.46f,  0.46f,  0.42f,  0.26f,  0.11f };
    static const float fh[5] = {  0.40f,  0.40f,  0.34f,  0.22f,  0.10f };
    int st[5];
    for (int k = 0; k < 5; k++) {
        int f = cur->nv;
        float w = fw[k], h = fh[k], z = fz[k];
        V(-w * 0.65f, -h,        z);
        V( w * 0.65f, -h,        z);
        V( w,          0.0f,     z);
        V( w * 0.65f,  h,        z);
        V(-w * 0.65f,  h,        z);
        V(-w,          0.0f,     z);
        for (int j = 0; j < 6; j++) E(f + j, f + (j + 1) % 6);
        st[k] = f;
    }
    for (int k = 0; k < 4; k++)
        for (int j = 0; j < 6; j++) E(st[k] + j, st[k + 1] + j);
    /* Blunt nose sensor tip */
    int nose = V(0.0f, 0.0f, 4.25f);
    for (int j = 0; j < 6; j += 2) E(st[4] + j, nose);

    /* Raised faceted cockpit canopy frame (z = -0.55 .. +1.25) */
    int cb0 = V(-0.30f, 0.36f, -0.55f), cb1 = V( 0.30f, 0.36f, -0.55f),
        cb2 = V( 0.28f, 0.32f,  1.20f), cb3 = V(-0.28f, 0.32f,  1.20f);
    int ct0 = V(-0.22f, 0.78f, -0.35f), ct1 = V( 0.22f, 0.78f, -0.35f),
        ct2 = V( 0.16f, 0.66f,  0.72f), ct3 = V(-0.16f, 0.66f,  0.72f);
    int cb[4] = { cb0, cb1, cb2, cb3 }, ct[4] = { ct0, ct1, ct2, ct3 };
    loop(cb, 4); loop(ct, 4);
    for (int k = 0; k < 4; k++) E(cb[k], ct[k]);
    /* Windscreen & mid-canopy mullion struts */
    E(V(-0.23f, 0.56f, 0.22f), V( 0.23f, 0.56f, 0.22f));
    E(V(-0.29f, 0.34f, 0.22f), V(-0.19f, 0.72f, 0.22f));
    E(V( 0.29f, 0.34f, 0.22f), V( 0.19f, 0.72f, 0.22f));

    /* Iconic R2 Astromech Droid socket & dome behind cockpit */
    int r2b = ring(0.0f, 0.42f, -1.00f, 0.22f, 6, 1, 0.0f);
    int r2t = ring(0.0f, 0.64f, -1.00f, 0.15f, 6, 1, 0.0f);
    int r2c = V(0.0f, 0.70f, -1.00f);
    for (int k = 0; k < 6; k++) {
        E(r2b + k, r2t + k);
        if (!(k & 1)) E(r2t + k, r2c);
    }
    /* Lower cheek proton torpedo launcher vents */
    for (int s = -1; s <= 1; s += 2)
        box(0.32f * s, -0.30f, 0.45f, 0.48f * s, -0.06f, 1.08f);

    /* Four sculpted S-foils in attack position + 4 cylindrical engine nacelles + KX9 wingtip cannons */
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            /* Cylindrical wing-root engine nacelle (intake -> mid -> exhaust nozzle) */
            float ex = 0.74f * sx, ey = 0.42f * sy;
            int e0 = ring(ex, ey, -0.25f, 0.30f, 6, 2, 0.0f);
            int e1 = ring(ex, ey, -1.65f, 0.28f, 6, 2, 0.0f);
            int e2 = ring(ex, ey, -2.62f, 0.24f, 6, 2, 0.0f);
            for (int k = 0; k < 6; k += 2) {
                E(e0 + k, e1 + k);
                E(e1 + k, e2 + k);
            }
            /* Wing planform with thickness at root & mid-chord spar ribs */
            int r0 = V(0.45f * sx, 0.14f * sy, -2.25f), r1 = V(0.45f * sx, 0.14f * sy, -0.20f);
            int r2 = V(0.45f * sx, 0.26f * sy, -2.25f), r3 = V(0.45f * sx, 0.26f * sy, -0.20f);
            int t0 = V(3.65f * sx, 1.12f * sy, -2.05f), t1 = V(3.65f * sx, 1.12f * sy, -1.10f);
            E(r0, t0); E(r1, t1); E(t0, t1);
            E(r2, t0); E(r3, t1);
            /* Mid-span wing structural panel ribs */
            E(V(1.55f * sx, 0.49f * sy, -2.18f), V(1.55f * sx, 0.49f * sy, -0.52f));
            E(V(2.60f * sx, 0.81f * sy, -2.12f), V(2.60f * sx, 0.81f * sy, -0.82f));
            /* Iconic KX9 wingtip laser cannon pod + barrel + split flash-suppressor fork */
            float cx = 3.65f * sx, cy = 1.12f * sy;
            box(cx - 0.12f, cy - 0.10f, -2.20f, cx + 0.12f, cy + 0.10f, -0.82f);
            E(V(cx, cy + 0.04f, -0.82f), V(cx, cy + 0.04f, 2.95f));
            E(V(cx, cy - 0.04f, -0.82f), V(cx, cy - 0.04f, 2.95f));
            /* Mid-barrel cooling sleeve & iconic split muzzle prongs */
            box(cx - 0.09f, cy - 0.08f, 0.15f, cx + 0.09f, cy + 0.08f, 0.72f);
            E(V(cx, cy + 0.12f, 2.55f), V(cx, cy + 0.12f, 3.35f));
            E(V(cx, cy - 0.12f, 2.55f), V(cx, cy - 0.12f, 3.35f));
            E(V(cx, cy - 0.12f, 2.55f), V(cx, cy + 0.12f, 2.55f));
        }
    }
    finish();

    begin(&M_XWING_RED);
    /* Red Squadron nose bands, cockpit stripe, multi-bar wing stripes & cannon tips */
    for (int k = 0; k < 2; k++) {
        float z = k == 0 ? 2.25f : 2.60f;
        float w = k == 0 ? 0.30f : 0.26f;
        float h = k == 0 ? 0.25f : 0.22f;
        int b[4] = { V(-w, -h, z), V(w, -h, z), V(w, h, z), V(-w, h, z) };
        loop(b, 4);
    }
    for (int sx = -1; sx <= 1; sx += 2) {
        E(V(0.32f * sx, 0.36f, -0.30f), V(0.24f * sx, 0.28f, 2.25f));
        for (int sy = -1; sy <= 1; sy += 2) {
            E(V(1.25f * sx, 0.40f * sy, -1.55f), V(2.45f * sx, 0.76f * sy, -1.45f));
            E(V(1.25f * sx, 0.40f * sy, -1.15f), V(2.45f * sx, 0.76f * sy, -1.18f));
            E(V(2.85f * sx, 0.88f * sy, -1.92f), V(3.40f * sx, 1.05f * sy, -1.92f));
            /* Red laser muzzle accent */
            E(V(3.65f * sx - 0.08f, 1.12f * sy, 2.95f), V(3.65f * sx + 0.08f, 1.12f * sy, 2.95f));
        }
    }
    finish();

    begin(&M_XWING_ENG);
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            float ex = 0.74f * sx, ey = 0.42f * sy;
            ring(ex, ey, -2.66f, 0.24f, 6, 2, 0.0f);
            E(V(ex - 0.14f, ey, -2.67f), V(ex + 0.14f, ey, -2.67f));
            E(V(ex, ey - 0.14f, -2.67f), V(ex, ey + 0.14f, -2.67f));
        }
    }
    finish();
}

/* ---- Full 3D Corellian YT-1300 Millennium Falcon (for External Chase Cam) -- */

static void build_falcon(void)
{
    const int N = 16;
    const float R = 5.4f;
    begin(&M_FALCON_HULL);
    int top_r = cur->nv;
    for (int i = 0; i < N; i++) {
        float a = 6.2831853f * i / N;
        V(R * sinf(a),  0.52f, R * cosf(a));
    }
    int bot_r = cur->nv;
    for (int i = 0; i < N; i++) {
        float a = 6.2831853f * i / N;
        V(R * sinf(a), -0.52f, R * cosf(a));
    }
    /* Intermediate concentric armor plating deck ring (R = 3.95) */
    int dec_t = cur->nv;
    for (int i = 0; i < N; i++) {
        float a = 6.2831853f * i / N;
        V(3.95f * sinf(a),  0.94f, 3.95f * cosf(a));
    }
    int dec_b = cur->nv;
    for (int i = 0; i < N; i++) {
        float a = 6.2831853f * i / N;
        V(3.95f * sinf(a), -0.82f, 3.95f * cosf(a));
    }
    int mid_t = cur->nv;
    for (int i = 0; i < N; i++) {
        float a = 6.2831853f * i / N;
        V(2.55f * sinf(a),  1.32f, 2.55f * cosf(a));
    }
    int mid_b = cur->nv;
    for (int i = 0; i < N; i++) {
        float a = 6.2831853f * i / N;
        V(2.55f * sinf(a), -1.08f, 2.55f * cosf(a));
    }
    for (int i = 0; i < N; i++) {
        int j = (i + 1) % N;
        E(top_r + i, top_r + j);
        E(bot_r + i, bot_r + j);
        E(top_r + i, bot_r + i);
        E(dec_t + i, dec_t + j);
        E(dec_b + i, dec_b + j);
        E(mid_t + i, mid_t + j);
        E(mid_b + i, mid_b + j);
        if ((i & 1) == 0) {
            E(top_r + i, dec_t + i);
            E(dec_t + i, mid_t + i);
            E(bot_r + i, dec_b + i);
            E(dec_b + i, mid_b + i);
        }
    }
    /* Central dorsal quad-laser turret well, armored cupola & 4 AG-2G barrels */
    int tur0 = ring(0.0f, 1.48f, 0.0f, 1.24f, 8, 1, 0.2f);
    int tur1 = ring(0.0f, 1.82f, 0.0f, 0.88f, 8, 1, 0.2f);
    for (int i = 0; i < 8; i++) {
        E(tur0 + i, tur1 + i);
        if (!(i & 1)) E(tur0 + i, mid_t + i * 2);
    }
    /* Quad laser cannon mount & 4 twin-line barrels */
    box(-0.68f, 1.56f, 0.15f, 0.68f, 1.92f, 0.82f);
    for (int s = -1; s <= 1; s += 2) {
        E(V(0.24f * s, 1.84f, 0.82f), V(0.24f * s, 1.86f, 2.75f));
        E(V(0.24f * s, 1.76f, 0.82f), V(0.24f * s, 1.78f, 2.75f));
        E(V(0.54f * s, 1.74f, 0.82f), V(0.54f * s, 1.76f, 2.55f));
        E(V(0.54f * s, 1.66f, 0.82f), V(0.54f * s, 1.68f, 2.55f));
    }
    /* Port & Starboard side airlock docking collars (double concentric rings + truss collars) */
    for (int s = -1; s <= 1; s += 2) {
        int d0 = ring(s * 5.25f, 0.0f, -0.25f, 1.02f, 8, 0, 0.3927f);
        int d1 = ring(s * 5.95f, 0.0f, -0.25f, 0.92f, 8, 0, 0.3927f);
        ring(s * 6.02f, 0.0f, -0.25f, 0.56f, 8, 0, 0.3927f);
        for (int k = 0; k < 8; k += 2) E(d0 + k, d1 + k);
    }
    /* Twin tapered forward mandibles with central docking notch, service pits & floodlights */
    box(-0.82f, -0.34f, 4.65f, 0.82f, 0.34f, 5.45f); /* central forward docking sensor recess */
    for (int s = -1; s <= 1; s += 2) {
        int ob0 = V(s * 3.15f, -0.46f, 4.30f), ot0 = V(s * 3.15f,  0.50f, 4.30f);
        int ob1 = V(s * 1.48f, -0.35f, 8.35f), ot1 = V(s * 1.48f,  0.38f, 8.35f);
        int ib0 = V(s * 0.86f, -0.46f, 4.65f), it0 = V(s * 0.86f,  0.50f, 4.65f);
        int ib1 = V(s * 0.52f, -0.35f, 8.35f), it1 = V(s * 0.52f,  0.38f, 8.35f);
        E(ob0, ob1); E(ot0, ot1); E(ib0, ib1); E(it0, it1);
        E(ob1, ib1); E(ot1, it1); E(ob1, ot1); E(ib1, it1);
        E(ob0, ot0); E(ib0, it0);
        /* Cross panel seams, recessed service pit & forward docking jaw floodlight recess */
        E(V(s * 2.55f, 0.46f, 5.65f), V(s * 0.74f, 0.46f, 5.65f));
        E(V(s * 2.15f, 0.42f, 6.75f), V(s * 0.65f, 0.42f, 6.75f));
        /* Recessed circular dorsal mandible pit */
        ring(s * 1.62f, 0.48f, 5.45f, 0.34f, 6, 1, 0.0f);
        /* Inner mandible docking clamp ribs */
        E(V(s * 0.74f, -0.40f, 6.05f), V(s * 0.74f, 0.42f, 6.05f));
        E(V(s * 0.62f, -0.37f, 7.25f), V(s * 0.62f, 0.40f, 7.25f));
        /* Forward tip floodlight notch */
        E(V(s * 1.24f, -0.22f, 8.36f), V(s * 0.74f, -0.22f, 8.36f));
        E(V(s * 1.24f,  0.22f, 8.36f), V(s * 0.74f,  0.22f, 8.36f));
    }
    /* Iconic starboard-offset cylindrical cockpit corridor & spiderweb conical canopy */
    {
        int c0 = cur->nv;
        for (int i = 0; i < 8; i++) {
            float a = 6.2831853f * i / 8;
            V(3.85f + 0.86f * cosf(a), 0.15f + 0.86f * sinf(a), 2.15f);
        }
        int cm = cur->nv;
        for (int i = 0; i < 8; i++) {
            float a = 6.2831853f * i / 8;
            V(4.62f + 0.85f * cosf(a), 0.20f + 0.85f * sinf(a), 3.78f);
        }
        int c1 = cur->nv;
        for (int i = 0; i < 8; i++) {
            float a = 6.2831853f * i / 8;
            V(5.35f + 0.84f * cosf(a), 0.25f + 0.84f * sinf(a), 5.35f);
        }
        int c2 = cur->nv;
        for (int i = 0; i < 8; i++) {
            float a = 6.2831853f * i / 8;
            V(5.55f + 0.44f * cosf(a), 0.25f + 0.44f * sinf(a), 6.85f);
        }
        int c3 = cur->nv;
        for (int i = 0; i < 8; i++) {
            float a = 6.2831853f * i / 8;
            V(5.60f + 0.16f * cosf(a), 0.25f + 0.16f * sinf(a), 7.18f);
        }
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            E(c0 + i, c0 + j); E(cm + i, cm + j); E(c1 + i, c1 + j);
            E(c2 + i, c2 + j); E(c3 + i, c3 + j);
            E(c0 + i, cm + i); E(cm + i, c1 + i);
            E(c1 + i, c2 + i); E(c2 + i, c3 + i);
        }
    }
    finish();

    /* Red Atari trim markings + rectangular ROTJ sensor dish on port bow + radiator vents */
    begin(&M_FALCON_TRIM);
    for (int s = -1; s <= 1; s += 2) {
        E(V(s * 2.65f, 0.51f, 4.55f), V(s * 1.25f, 0.40f, 8.15f));
        E(V(s * 1.25f, 0.40f, 8.15f), V(s * 0.72f, 0.40f, 8.15f));
        E(V(s * 0.72f, 0.40f, 8.15f), V(s * 1.10f, 0.51f, 4.75f));
    }
    /* Port-bow iconic ROTJ rectangular sensor dish, receiver arm & mast */
    E(V(-2.15f, 1.32f, 2.35f), V(-2.15f, 2.15f, 2.35f));
    box(-2.98f, 2.02f, 2.18f, -1.32f, 2.68f, 2.46f);
    E(V(-2.98f, 2.35f, 2.32f), V(-1.32f, 2.35f, 2.32f));
    E(V(-2.15f, 2.35f, 2.46f), V(-2.15f, 2.35f, 2.95f));
    /* Aft dorsal engine exhaust vents (6 circular radiator grates with cross-bars!) */
    for (int k = 0; k < 6; k++) {
        float ang = 3.14159f + (k - 2.5f) * 0.24f;
        float vx = 3.55f * sinf(ang), vz = 3.55f * cosf(ang);
        ring(vx, 1.00f, vz, 0.42f, 6, 1, 0.0f);
        E(V(vx - 0.36f, 1.01f, vz), V(vx + 0.36f, 1.01f, vz));
        E(V(vx, 1.01f, vz - 0.36f), V(vx, 1.01f, vz + 0.36f));
    }
    finish();

    /* Iconic wide curved cyan-blue sublight engine drive strip across entire stern! */
    begin(&M_FALCON_ENG);
    for (int row = 0; row < 3; row++) {
        float y = row == 0 ? -0.30f : row == 1 ? 0.0f : 0.30f;
        int first = cur->nv;
        for (int k = 0; k <= 14; k++) {
            float a = 2.12f + (4.16f - 2.12f) * k / 14.0f;
            V(5.54f * sinf(a), y, 5.54f * cosf(a));
        }
        for (int k = 0; k < 14; k++) E(first + k, first + k + 1);
    }
    for (int k = 0; k <= 14; k++) {
        float a = 2.12f + (4.16f - 2.12f) * k / 14.0f;
        E(V(5.54f * sinf(a), -0.30f, 5.54f * cosf(a)),
          V(5.54f * sinf(a),  0.30f, 5.54f * cosf(a)));
    }
    finish();
}

/* ---- Imperial-II Star Destroyer & Rebel Mon Calamari Cruiser -------------- */

static void build_cruiser(void)
{
    /* Matches lvl_space.c deck_y(x,z) & hull_hw(z) exactly so turbolasers sit flush */
#define SD_DECK(x, z) (-0.1442f * fabsf(x) - 0.05714f * (z) + 4.82f)
#define SD_HW(z)      (2.4f + 41.6f * ((84.0f - (z)) / 146.0f))
#define SD_BOT(x, z)  (0.115f * fabsf(x) + 0.055f * (z) - 6.0f)

    /* twice: the full hull, then M_CRUISER_LO for afar (lo: the silhouette,
     * tiers, bridge and domes only; trench, seams, hangar, sponsons, ribs,
     * tower and stern frame are left out) */
    for (int lo = 0; lo < 2; lo++) {
    begin(lo ? &M_CRUISER_LO : &M_CRUISER);
    /* Squared-off ISD-II bow tip (z = 84) & broad dagger hull to stern (z = -62) */
    int nlu = V(-2.4f,  0.0f, 84.0f), nru = V( 2.4f,  0.0f, 84.0f);
    int nld = V(-2.4f, -0.9f, 84.0f), nrd = V( 2.4f, -0.9f, 84.0f);
    int slu = V(-44.0f, 2.0f, -62.0f), sru = V(44.0f, 2.0f, -62.0f);
    int sld = V(-44.0f,-3.0f, -62.0f), srd = V(44.0f,-3.0f, -62.0f);
    int top = V(0.0f,   8.0f, -56.0f), bot = V(0.0f, -9.0f, -50.0f);
    int nc  = V(0.0f,   0.0f,  84.0f);

    /* Main upper & lower armored wedge hull plates */
    E(nlu, nru); E(nld, nrd); E(nlu, nld); E(nru, nrd);
    E(nlu, slu); E(nru, sru); E(slu, sru);
    E(nc, top);  E(slu, top); E(sru, top);
    E(nld, sld); E(nrd, srd); E(sld, srd);
    E(nld, bot); E(nrd, bot); E(sld, bot); E(srd, bot);
    E(slu, sld); E(sru, srd);

    /* Iconic recessed equatorial side brim trench along both port & starboard flanks */
    if (!lo) for (int s = -1; s <= 1; s += 2) {
        int ti_f = V(s * 1.4f,  -0.45f,  83.0f), ti_b = V(s * 41.2f, -0.45f, -62.0f);
        E(ti_f, ti_b);
        static const float tz[7] = { 68.0f, 48.0f, 28.0f, 8.0f, -12.0f, -32.0f, -50.0f };
        for (int k = 0; k < 7; k++) {
            float z = tz[k], hw = SD_HW(z);
            float yu = SD_DECK(hw, z);
            float yd = -0.9f - 2.1f * ((84.0f - z) / 146.0f);
            float ym = 0.5f * (yu + yd);
            int u = V(s * hw, yu, z);
            int d = V(s * hw, yd, z);
            int m = V(s * (hw - 2.6f), ym, z);
            E(u, m); E(m, d);
        }
    }

    /* Dorsal deck armor plating panel seams (longitudinal & transverse) */
    if (!lo) for (int s = -1; s <= 1; s += 2) {
        static const float frac[2] = { 0.42f, 0.74f };
        for (int k = 0; k < 2; k++) {
            float x0 = s * 2.4f * frac[k], x1 = s * 44.0f * frac[k];
            E(V(x0, SD_DECK(x0, 84.0f), 84.0f), V(x1, SD_DECK(x1, -62.0f), -62.0f));
        }
    }
    static const float pz[6] = { 66.0f, 48.0f, 26.0f, 4.0f, -18.0f, -40.0f };
    if (!lo) for (int k = 0; k < 6; k++) {
        float z = pz[k], hw = SD_HW(z);
        /* Stop inner end outside Tier 1 / Tier 2 superstructure footprint */
        float xin = z > 36.0f ? 0.0f : (2.4f + 21.6f * ((36.0f - z) / 90.0f));
        for (int s = -1; s <= 1; s += 2)
            E(V(s * xin, SD_DECK(xin, z), z), V(s * hw, SD_DECK(hw, z), z));
    }

    /* Ventral main docking hangar recess & hemispherical solar ionization reactor dome */
    if (!lo) {
        int h0 = V(-7.2f, -4.6f, 30.0f), h1 = V(7.2f, -4.6f, 30.0f),
            h2 = V( 8.4f, -6.2f, 10.0f), h3 = V(-8.4f, -6.2f, 10.0f);
        int hh[4] = { h0, h1, h2, h3 };
        loop(hh, 4);
        int rb0 = ring(0.0f, -8.8f, -18.0f, 9.5f, 8, 1, 0.3927f);
        int rb1 = ring(0.0f, -11.6f, -18.0f, 6.2f, 8, 1, 0.3927f);
        int rbc = V(0.0f, -12.8f, -18.0f);
        for (int j = 0; j < 8; j++) {
            E(rb0 + j, rb1 + j);
            if (!(j & 1)) E(rb1 + j, rbc);
        }
    }

    /* Superstructure Tier 1: broad lower armored terrace with 3D walls down to deck */
    {
        int t1nl = V(-2.2f, 5.5f, 36.0f),  t1nr = V( 2.2f, 5.5f, 36.0f);
        int t1l  = V(-24.0f, 6.6f, -54.0f), t1r = V(24.0f, 6.6f, -54.0f);
        int b1nl = V(-2.2f, SD_DECK(2.2f, 36.0f), 36.0f),  b1nr = V(2.2f, SD_DECK(2.2f, 36.0f), 36.0f);
        int b1l  = V(-24.0f, SD_DECK(24.0f, -54.0f), -54.0f), b1r = V(24.0f, SD_DECK(24.0f, -54.0f), -54.0f);
        E(t1nl, t1nr); E(t1nl, t1l); E(t1nr, t1r); E(t1l, t1r);
        E(t1nl, b1nl); E(t1nr, b1nr); E(t1l, b1l); E(t1r, b1r);
        E(b1nl, b1l);  E(b1nr, b1r);  E(b1l, b1r);
        /* Transverse deck ribs across Tier 1 */
        if (!lo) for (int k = 0; k < 2; k++) {
            float z = k == 0 ? 18.0f : -18.0f;
            float w = 2.2f + 21.8f * ((36.0f - z) / 90.0f);
            float y = 5.5f + 1.1f * ((36.0f - z) / 90.0f);
            E(V(-w, y, z), V(w, y, z));
        }
    }

    /* Superstructure Tier 2: upper armored citadel + flanking octuple turbolaser sponsons */
    {
        int t2nl = V(-2.8f, 9.6f,  10.0f),  t2nr = V( 2.8f, 9.6f,  10.0f);
        int t2l  = V(-15.5f, 10.6f, -52.0f), t2r = V(15.5f, 10.6f, -52.0f);
        int b2nl = V(-2.8f, 6.0f,  10.0f),  b2nr = V( 2.8f, 6.0f,  10.0f);
        int b2l  = V(-16.5f, 6.6f, -52.0f), b2r  = V(16.5f, 6.6f, -52.0f);
        E(t2nl, t2nr); E(t2nl, t2l); E(t2nr, t2r); E(t2l, t2r);
        E(t2nl, b2nl); E(t2nr, b2nr); E(t2l, b2l); E(t2r, b2r);
        E(b2nl, b2l);  E(b2nr, b2r);
        /* Iconic flanking heavy turbolaser battery sponsons along both citadel walls */
        if (!lo) for (int s = -1; s <= 1; s += 2) {
            for (int k = 0; k < 4; k++) {
                float z = -4.0f - k * 10.5f;
                float xw = 2.8f + 12.7f * ((10.0f - z) / 62.0f);
                box(s * (xw - 0.5f), 7.4f, z - 2.4f, s * (xw + 2.4f), 9.6f, z + 2.4f);
            }
        }
    }

    /* Superstructure Tier 3 command plinth + tapered armored Bridge Neck Tower */
    box(-12.5f, 10.5f, -53.5f, 12.5f, 13.0f, -24.0f);
    {
        int n0[4] = { V(-11.4f, 13.0f, -53.5f), V(11.4f, 13.0f, -53.5f), V(11.4f, 13.0f, -43.5f), V(-11.4f, 13.0f, -43.5f) };
        int nm[4] = { V(-10.4f, 16.2f, -54.5f), V(10.4f, 16.2f, -54.5f), V(10.4f, 16.2f, -45.2f), V(-10.4f, 16.2f, -45.2f) };
        int n1[4] = { V( -9.4f, 19.5f, -55.5f), V( 9.4f, 19.5f, -55.5f), V( 9.4f, 19.5f, -47.0f), V( -9.4f, 19.5f, -47.0f) };
        loop(n0, 4); loop(nm, 4); loop(n1, 4);
        for (int k = 0; k < 4; k++) { E(n0[k], nm[k]); E(nm[k], n1[k]); }
        /* Aft reactor / sensor bustle protruding behind the bridge neck */
        if (!lo) box(-6.2f, 13.0f, -58.5f, 6.2f, 18.8f, -53.5f);
    }

    /* Iconic wide overhanging T-shaped Command Bridge with chamfered wingtips */
    {
        int fl[4] = { V(-16.2f, 19.5f, -46.8f), V( 16.2f, 19.5f, -46.8f), V( 18.0f, 22.0f, -46.8f), V( 16.2f, 24.8f, -46.8f) };
        int fr[2] = { V(-16.2f, 24.8f, -46.8f), V(-18.0f, 22.0f, -46.8f) };
        int fb[6] = { fl[0], fl[1], fl[2], fl[3], fr[0], fr[1] };
        int bl[6] = {
            V(-16.2f, 19.5f, -55.5f), V( 16.2f, 19.5f, -55.5f), V( 18.0f, 22.0f, -55.5f),
            V( 16.2f, 24.8f, -55.5f), V(-16.2f, 24.8f, -55.5f), V(-18.0f, 22.0f, -55.5f)
        };
        loop(fb, 6); loop(bl, 6);
        for (int k = 0; k < 6; k++) E(fb[k], bl[k]);
        /* Vertical bridge armor framing ribs */
        if (!lo) for (int s = -1; s <= 1; s += 2) {
            E(V(10.5f * s, 19.5f, -46.8f), V(10.5f * s, 24.8f, -46.8f));
            E(V(10.5f * s, 24.8f, -46.8f), V(10.5f * s, 24.8f, -55.5f));
        }
    }

    /* Two geodesic ISD-II Deflector Shield Generator Domes on armored necks */
    for (int s = -1; s <= 1; s += 2) {
        float dx = 10.2f * s, dy = 27.6f, dz = -51.0f;
        ring(dx, dy, dz, 2.55f, 8, 1, 0.3927f);
        if (lo) continue;
        ring(dx, dy, dz, 2.55f, 8, 2, 0.3927f);
        ring(dx, dy, dz, 2.55f, 8, 0, 0.3927f);
        box(dx - 1.1f, 24.8f, dz - 1.1f, dx + 1.1f, dy - 2.1f, dz + 1.1f);
    }
    /* Central vertical T-shaped Tractor / Communications Array Tower between domes */
    if (!lo) {
    box(-1.2f, 24.8f, -52.2f, 1.2f, 29.8f, -49.8f);
    E(V(0.0f, 29.8f, -51.0f), V(0.0f, 32.0f, -51.0f));
    E(V(-4.2f, 29.2f, -51.0f), V(4.2f, 29.2f, -51.0f));
    E(V(-2.8f, 30.8f, -51.0f), V(2.8f, 30.8f, -51.0f));

    /* Stern recessed engine bay armor overhang frame */
    box(-38.0f, -2.5f, -62.5f, 38.0f, 1.8f, -60.5f);
    }
    finish();
    }

    /* Bright accent details: Command Bridge panoramic viewport slit & ventral hangar glow */
    begin(&M_CRUISER_DETAIL);
    {
        int w0 = V(-10.2f, 21.8f, -46.6f), w1 = V(10.2f, 21.8f, -46.6f),
            w2 = V( 10.2f, 22.8f, -46.6f), w3 = V(-10.2f, 22.8f, -46.6f);
        int ww[4] = { w0, w1, w2, w3 };
        loop(ww, 4);
        for (int k = -2; k <= 2; k++)
            E(V(k * 3.4f, 21.8f, -46.6f), V(k * 3.4f, 22.8f, -46.6f));
        /* Upper deck forward sensor viewport slit on Tier 2 */
        E(V(-3.6f, 8.8f, 9.8f), V(3.6f, 8.8f, 9.8f));
        /* Ventral hangar bay rim lighting */
        E(V(-6.2f, -4.9f, 28.0f), V(6.2f, -4.9f, 28.0f));
        E(V(-7.2f, -6.1f, 12.0f), V(7.2f, -6.1f, 12.0f));
    }
    finish();

    /* 3 massive conical primary ion thrusters + 4 secondary auxiliary thrusters */
    begin(&M_CRUISER_ENG);
    for (int k = -1; k <= 1; k++) {
        float ex = k * 15.0f;
        int ro = ring(ex, -0.4f, -62.8f, 5.1f, 8, 2, 0.3927f);
        int ri = ring(ex, -0.4f, -64.6f, 3.3f, 8, 2, 0.3927f);
        for (int j = 0; j < 8; j += 2) E(ro + j, ri + j);
    }
    for (int s = -1; s <= 1; s += 2) {
        int a0 = ring(27.5f * s, -0.4f, -62.8f, 2.7f, 6, 2, 0.0f);
        int a1 = ring(27.5f * s, -0.4f, -64.0f, 1.7f, 6, 2, 0.0f);
        for (int j = 0; j < 6; j += 2) E(a0 + j, a1 + j);
        ring(7.8f * s,  2.5f, -62.6f, 1.8f, 6, 2, 0.0f);
    }
    finish();
#undef SD_DECK
#undef SD_HW
#undef SD_BOT
}

/* Upgraded film-accurate MC80 Mon Calamari Star Cruiser ("Home One"):
 * elongated organic blistered ellipsoid hull, sculpted lateral wing-pods,
 * rounded dorsal command bridge dome, ventral sensor keel & 7-engine stern cluster! */
static void build_moncal(void)
{
    begin(&M_MONCAL);
    static const float zs[7] = { -60.0f, -44.0f, -20.0f,  6.0f, 30.0f, 50.0f, 64.0f };
    static const float rx[7] = {  11.5f,  18.5f,  23.5f, 24.0f, 19.5f, 12.0f,  4.0f };
    static const float ry[7] = {   6.8f,  10.5f,  13.2f, 13.5f, 10.5f,  6.8f,  2.4f };
    const int N = 10;
    int r0[7];
    for (int k = 0; k < 7; k++) {
        int first = cur->nv;
        for (int j = 0; j < N; j++) {
            float a = 6.2831853f * j / (float)N;
            V(rx[k] * cosf(a), ry[k] * sinf(a), zs[k]);
        }
        for (int j = 0; j < N; j++) E(first + j, first + (j + 1) % N);
        r0[k] = first;
    }
    for (int k = 0; k < 6; k++)
        for (int j = 0; j < N; j++)
            E(r0[k] + j, r0[k + 1] + j);
    /* Organic tapered lateral hull blisters / wing-pods (port & starboard) */
    for (int s = -1; s <= 1; s += 2) {
        static const float pzs[4] = { -36.0f, -14.0f, 12.0f, 30.0f };
        static const float pxo[4] = {  24.0f,  31.5f, 30.5f, 22.0f };
        static const float pyh[4] = {   3.2f,   5.4f,  5.0f,  2.6f };
        int p0[4];
        for (int k = 0; k < 4; k++) {
            int f = cur->nv;
            float xi = rx[k + 1] * 0.88f * s;
            V(xi,        pyh[k], pzs[k]);
            V(pxo[k]*s,  pyh[k]*0.45f, pzs[k]);
            V(pxo[k]*s, -pyh[k]*0.45f, pzs[k]);
            V(xi,       -pyh[k], pzs[k]);
            E(f, f + 1); E(f + 1, f + 2); E(f + 2, f + 3);
            p0[k] = f;
        }
        for (int k = 0; k < 3; k++)
            for (int j = 0; j < 4; j++) E(p0[k] + j, p0[k + 1] + j);
    }
    /* Rounded dorsal Home One command bridge dome & forward sensor blister */
    {
        static const float bzs[4] = { -28.0f, -14.0f,  2.0f, 14.0f };
        static const float bwx[4] = {   6.0f,   9.5f,  8.5f,  4.0f };
        static const float by1[4] = {  14.8f,  19.2f, 18.4f, 14.0f };
        int b0[4];
        for (int k = 0; k < 4; k++) {
            int f = cur->nv;
            V(-bwx[k], 11.8f, bzs[k]);
            V(-bwx[k] * 0.65f, by1[k], bzs[k]);
            V( bwx[k] * 0.65f, by1[k], bzs[k]);
            V( bwx[k], 11.8f, bzs[k]);
            E(f, f + 1); E(f + 1, f + 2); E(f + 2, f + 3);
            b0[k] = f;
        }
        for (int k = 0; k < 3; k++)
            for (int j = 0; j < 4; j++) E(b0[k] + j, b0[k + 1] + j);
    }
    /* Ventral Hangar / Sensor Keel Pod */
    box(-7.5f, -15.8f, -20.0f, 7.5f, -11.5f, 18.0f);
    finish();

    begin(&M_MONCAL_ENG);
    ring(  0.0f,  0.0f, -61.5f, 4.8f, 8, 2, 0.0f);
    ring( -8.5f,  2.2f, -61.0f, 2.8f, 6, 2, 0.0f);
    ring(  8.5f,  2.2f, -61.0f, 2.8f, 6, 2, 0.0f);
    ring( -8.5f, -2.2f, -61.0f, 2.8f, 6, 2, 0.0f);
    ring(  8.5f, -2.2f, -61.0f, 2.8f, 6, 2, 0.0f);
    ring(-23.0f,  0.0f, -37.0f, 2.5f, 6, 2, 0.0f);
    ring( 23.0f,  0.0f, -37.0f, 2.5f, 6, 2, 0.0f);
    finish();
}

/* ---- Film-Accurate ROTJ Rebel Fleet Capital Ships & Starfighters ---------- */

/* EF76 Nebulon-B Escort / Medical Frigate: tall layered axe-head prow,
 * slender exposed central truss spine with ventral docking fin, flared
 * aft engineering block & 7-thruster cluster. Length 70 m (+z forward). */
static void build_nebulon_b(void)
{
    begin(&M_NEBULON);
    /* Forward upper axe-head deck (z = +5 .. +36, y = +0.5 .. +10.2) */
    int u0 = V(-4.2f, 0.5f,  5.0f), u1 = V( 4.2f, 0.5f,  5.0f),
        u2 = V( 3.6f, 9.6f,  7.0f), u3 = V(-3.6f, 9.6f,  7.0f);
    int f0 = V(-2.2f, 1.5f, 35.5f), f1 = V( 2.2f, 1.5f, 35.5f),
        f2 = V( 1.6f, 7.6f, 34.0f), f3 = V(-1.6f, 7.6f, 34.0f);
    int uu[4] = { u0, u1, u2, u3 }, ff[4] = { f0, f1, f2, f3 };
    loop(uu, 4); loop(ff, 4);
    for (int k = 0; k < 4; k++) E(uu[k], ff[k]);
    /* Layered deck seam ribs along the forward axe-head */
    for (int k = 1; k <= 3; k++) {
        float t = k / 4.0f;
        float z = 5.0f + 30.0f * t;
        float w = 4.2f - 2.0f * t, y0 = 0.5f + 1.0f * t, y1 = 9.6f - 2.0f * t;
        int a = V(-w, y0, z), b = V(w, y0, z), c = V(w * 0.85f, y1, z), d = V(-w * 0.85f, y1, z);
        int q[4] = { a, b, c, d };
        loop(q, 4);
    }
    /* Dorsal command bridge tower & sensor mast atop forward hull */
    box(-2.4f, 9.4f, 12.0f, 2.4f, 13.0f, 22.5f);
    E(V(0.0f, 13.0f, 17.5f), V(0.0f, 16.5f, 17.5f));
    /* Tall vertical ventral axe-blade keel (medical bay & sensor tower, y = -13.5 .. +0.5) */
    int k0 = V(-3.4f,  0.5f,  7.5f), k1 = V( 3.4f,  0.5f,  7.5f),
        k2 = V( 3.0f,  0.5f, 24.5f), k3 = V(-3.0f,  0.5f, 24.5f);
    int b0 = V(-1.8f,-13.2f, 11.5f), b1 = V( 1.8f,-13.2f, 11.5f),
        b2 = V( 1.4f,-11.5f, 25.5f), b3 = V(-1.4f,-11.5f, 25.5f);
    int kk[4] = { k0, k1, k2, k3 }, bb[4] = { b0, b1, b2, b3 };
    loop(kk, 4); loop(bb, 4);
    for (int k = 0; k < 4; k++) E(kk[k], bb[k]);
    /* Horizontal deck bands across the tall ventral blade */
    for (int m = 1; m <= 2; m++) {
        float y = 0.5f - m * 4.6f;
        float w = 3.4f - m * 0.55f;
        int a = V(-w, y, 8.8f + m * 0.8f), b = V(w, y, 8.8f + m * 0.8f),
            c = V(w * 0.85f, y, 24.8f),    d = V(-w * 0.85f, y, 24.8f);
        int q[4] = { a, b, c, d };
        loop(q, 4);
    }
    /* Slender exposed central connecting truss spine (z = -18 .. +6) */
    box(-1.6f, -1.6f, -18.5f, 1.6f, 2.2f, 5.5f);
    for (float z = -14.0f; z <= 2.0f; z += 4.0f) {
        int a = V(-1.6f, -1.6f, z), b = V(1.6f, -1.6f, z),
            c = V( 1.6f,  2.2f, z), d = V(-1.6f, 2.2f, z);
        int q[4] = { a, b, c, d };
        loop(q, 4);
    }
    /* Iconic ventral docking/communications pylon hanging under mid-spine */
    int d0 = V(-1.2f, -1.6f, -6.5f), d1 = V( 1.2f, -1.6f, -6.5f),
        d2 = V( 1.2f, -1.6f, -1.5f), d3 = V(-1.2f, -1.6f, -1.5f);
    int d4 = V(-0.7f, -9.8f, -5.0f), d5 = V( 0.7f, -9.8f, -5.0f),
        d6 = V( 0.7f, -9.2f, -2.2f), d7 = V(-0.7f, -9.2f, -2.2f);
    int dd0[4] = { d0, d1, d2, d3 }, dd1[4] = { d4, d5, d6, d7 };
    loop(dd0, 4); loop(dd1, 4);
    for (int k = 0; k < 4; k++) E(dd0[k], dd1[k]);
    /* Aft engineering & engine housing block (z = -34 .. -18) */
    int a0 = V(-3.8f, -4.6f, -18.5f), a1 = V( 3.8f, -4.6f, -18.5f),
        a2 = V( 3.8f,  4.8f, -18.5f), a3 = V(-3.8f,  4.8f, -18.5f);
    int e0 = V(-5.6f, -6.4f, -33.5f), e1 = V( 5.6f, -6.4f, -33.5f),
        e2 = V( 5.6f,  6.2f, -33.5f), e3 = V(-5.6f,  6.2f, -33.5f);
    int aa[4] = { a0, a1, a2, a3 }, ee[4] = { e0, e1, e2, e3 };
    loop(aa, 4); loop(ee, 4);
    for (int k = 0; k < 4; k++) E(aa[k], ee[k]);
    /* Dorsal aft fin on engine block */
    box(-1.2f, 5.2f, -31.0f, 1.2f, 9.2f, -22.0f);
    finish();

    /* 7 iconic glowing cyan-blue thrusters (2 top, 3 mid, 2 bottom) */
    begin(&M_NEBULON_ENG);
    ring(-2.6f,  3.2f, -34.0f, 1.65f, 6, 2, 0.0f);
    ring( 2.6f,  3.2f, -34.0f, 1.65f, 6, 2, 0.0f);
    ring(-3.4f,  0.0f, -34.0f, 1.65f, 6, 2, 0.0f);
    ring( 0.0f,  0.0f, -34.0f, 1.85f, 6, 2, 0.0f);
    ring( 3.4f,  0.0f, -34.0f, 1.65f, 6, 2, 0.0f);
    ring(-2.6f, -3.2f, -34.0f, 1.65f, 6, 2, 0.0f);
    ring( 2.6f, -3.2f, -34.0f, 1.65f, 6, 2, 0.0f);
    finish();
}

/* Corellian CR90 Corvette (Rebel Blockade Runner): cylindrical hammerhead nose,
 * slender neck, mid-hull turret & docking rings, massive 11-engine stern block. */
static void build_corvette(void)
{
    begin(&M_CORVETTE);
    /* Iconic transverse hammerhead prow cylinder (x = -7.2 .. +7.2, z = +14 .. +21.5) */
    int hl = ring(-7.2f, 0.2f, 17.5f, 3.1f, 8, 0, 0.3927f);
    int hr = ring( 7.2f, 0.2f, 17.5f, 3.1f, 8, 0, 0.3927f);
    for (int k = 0; k < 8; k++) E(hl + k, hr + k);
    /* Front bridge viewport notch along the hammerhead bow */
    E(V(-4.8f,  1.2f, 20.6f), V(4.8f,  1.2f, 20.6f));
    E(V(-4.8f, -0.4f, 20.6f), V(4.8f, -0.4f, 20.6f));
    /* Slender cylindrical neck & widening mid-hull (z = -9 .. +14.5) */
    int n0 = ring(0.0f, 0.0f, 14.5f, 3.0f, 8, 2, 0.3927f);
    int n1 = ring(0.0f, 0.0f,  6.0f, 3.2f, 8, 2, 0.3927f);
    int m0 = ring(0.0f, 0.0f,  1.5f, 4.9f, 8, 2, 0.3927f);
    int m1 = ring(0.0f, 0.0f, -8.5f, 4.6f, 8, 2, 0.3927f);
    for (int k = 0; k < 8; k++) {
        E(n0 + k, n1 + k); E(n1 + k, m0 + k); E(m0 + k, m1 + k);
    }
    /* Dorsal & ventral turbolaser turret domes + radar dish */
    box(-1.6f,  4.4f, -3.5f, 1.6f,  6.5f, 1.5f);
    box(-1.6f, -6.5f, -3.5f, 1.6f, -4.4f, 1.5f);
    E(V(0.0f, 6.5f, -1.0f), V(0.0f, 8.2f, -1.0f));
    E(V(-1.6f, 8.2f, -1.0f), V(1.6f, 8.2f, -1.0f));
    /* Massive flared rectangular 11-engine stern block (z = -21 .. -8.5) */
    int s0 = V(-5.2f, -3.4f, -8.5f), s1 = V( 5.2f, -3.4f, -8.5f),
        s2 = V( 5.2f,  3.4f, -8.5f), s3 = V(-5.2f,  3.4f, -8.5f);
    int s4 = V(-7.6f, -4.4f,-20.8f), s5 = V( 7.6f, -4.4f,-20.8f),
        s6 = V( 7.6f,  4.4f,-20.8f), s7 = V(-7.6f,  4.4f,-20.8f);
    int ss0[4] = { s0, s1, s2, s3 }, ss1[4] = { s4, s5, s6, s7 };
    loop(ss0, 4); loop(ss1, 4);
    for (int k = 0; k < 4; k++) E(ss0[k], ss1[k]);
    finish();

    /* Iconic 11-engine cluster (3 top, 5 mid, 3 bottom) */
    begin(&M_CORVETTE_ENG);
    for (int k = -1; k <= 1; k++) {
        ring(k * 3.8f,  2.5f, -21.2f, 1.15f, 6, 2, 0.0f);
        ring(k * 3.8f, -2.5f, -21.2f, 1.15f, 6, 2, 0.0f);
    }
    for (int k = -2; k <= 2; k++)
        ring(k * 2.9f,  0.0f, -21.2f, 1.15f, 6, 2, 0.0f);
    finish();
}

/* GR-75 Rebel Medium Transport: iconic segmented clamshell armored carapace,
 * recessed underside cargo pods, aft-dorsal bridge tower & rear engine bank. */
/* ---- Lambda-class shuttle (the Tydirium) and Vader's Super Star Destroyer --
 * Shuttle in meters, nose +z: the boxy body and slanted nose, the tall dorsal
 * fin and the two wings lowered for flight. Executor in its own units (300
 * long, nose +z): a long flat dagger, the city spine along its back, the
 * bridge tower with its domes at the stern and the row of engines. */
static void build_shuttle(void)
{
    begin(&M_SHUTTLE);
    int r[4] = { V(-2.4f, 0.0f, -5.0f), V(2.4f, 0.0f, -5.0f), V(2.4f, 3.0f, -5.0f), V(-2.4f, 3.0f, -5.0f) };
    int m[4] = { V(-2.4f, 0.2f, 2.5f),  V(2.4f, 0.2f, 2.5f),  V(2.4f, 2.6f, 2.5f),  V(-2.4f, 2.6f, 2.5f) };
    int n[4] = { V(-1.2f, 0.6f, 7.5f),  V(1.2f, 0.6f, 7.5f),  V(1.1f, 1.9f, 7.2f),  V(-1.1f, 1.9f, 7.2f) };
    loop(r, 4); loop(m, 4); loop(n, 4);
    for (int k = 0; k < 4; k++) { E(r[k], m[k]); E(m[k], n[k]); }
    /* the cockpit's windows */
    int w[4] = { V(-0.9f, 1.15f, 7.45f), V(0.9f, 1.15f, 7.45f), V(0.85f, 1.7f, 7.3f), V(-0.85f, 1.7f, 7.3f) };
    loop(w, 4);
    E(V(0.0f, 1.15f, 7.45f), V(0.0f, 1.7f, 7.3f));
    /* the dorsal fin, swept back */
    int f0 = V(0.0f, 2.6f, 1.5f), f1 = V(0.0f, 13.0f, -2.2f), f2 = V(0.0f, 13.0f, -6.6f), f3 = V(0.0f, 3.0f, -5.0f);
    E(f0, f1); E(f1, f2); E(f2, f3);
    E(V(0.0f, 4.5f, 0.6f), V(0.0f, 4.5f, -5.3f));
    /* the wings, lowered and spread for flight */
    for (int s = -1; s <= 1; s += 2) {
        int a = V(s * 2.4f, 2.4f, 1.0f), b = V(s * 7.8f, -4.8f, -2.6f);
        int c = V(s * 7.8f, -4.6f, -6.6f), d = V(s * 2.4f, 2.6f, -5.0f);
        E(a, b); E(b, c); E(c, d);
        E(V(s * 4.4f, -0.2f, -0.6f), V(s * 4.4f, 0.0f, -5.6f));
    }
    finish();
    begin(&M_SHUTTLE_ENG);
    for (int s = -1; s <= 1; s += 2) {
        int e[4] = { V(s * 0.3f, 0.7f, -5.05f), V(s * 1.9f, 0.7f, -5.05f), V(s * 1.9f, 2.0f, -5.05f), V(s * 0.3f, 2.0f, -5.05f) };
        loop(e, 4);
    }
    finish();
}

static void build_executor(void)
{
    begin(&M_EXECUTOR);
    int nc = V(0.0f, 0.0f, 150.0f);
    int slu = V(-30.0f, 1.5f, -150.0f), sru = V(30.0f, 1.5f, -150.0f);
    int sld = V(-30.0f, -1.5f, -150.0f), srd = V(30.0f, -1.5f, -150.0f);
    int top = V(0.0f, 3.5f, -150.0f), bot = V(0.0f, -3.5f, -150.0f);
    E(nc, slu); E(nc, sru); E(nc, sld); E(nc, srd); E(nc, top); E(nc, bot);
    E(slu, sld); E(sru, srd); E(slu, top); E(sru, top); E(sld, bot); E(srd, bot);
    /* the city spine: a long plateau, its top and its sides down to the hull */
    int pf[2] = { V(-2.0f, 4.5f, 80.0f), V(2.0f, 4.5f, 80.0f) };
    int pr[2] = { V(-14.0f, 4.5f, -140.0f), V(14.0f, 4.5f, -140.0f) };
    E(pf[0], pf[1]); E(pf[0], pr[0]); E(pf[1], pr[1]); E(pr[0], pr[1]);
    E(pf[0], V(-2.0f, 1.2f, 80.0f)); E(pf[1], V(2.0f, 1.2f, 80.0f));
    E(V(-14.0f, 1.8f, -140.0f), pr[0]); E(V(14.0f, 1.8f, -140.0f), pr[1]);
    for (int k = 0; k < 10; k++) {                  /* the city's blocks across the spine */
        float z = 70.0f - 20.0f * k, hw = 2.0f + 12.0f * (80.0f - z) / 220.0f;
        E(V(-hw, 4.5f, z), V(hw, 4.5f, z));
        if (k & 1) E(V(-hw * 0.5f, 4.5f, z), V(-hw * 0.5f, 5.6f, z - 6.0f));
    }
    /* the bridge tower at the stern, the command bridge, its two domes */
    box(-7.0f, 4.5f, -140.0f, 7.0f, 13.0f, -130.0f);
    box(-12.0f, 13.0f, -141.0f, 12.0f, 16.0f, -131.0f);
    ring(-8.0f, 17.0f, -136.0f, 1.6f, 8, 1, 0.3927f);
    ring(8.0f, 17.0f, -136.0f, 1.6f, 8, 1, 0.3927f);
    finish();
    begin(&M_EXECUTOR_ENG);                         /* the row of engines at the stern */
    for (int k = -6; k <= 6; k++) {
        float x = k * 3.8f, y = (k & 1) ? 0.6f : -0.6f;
        int e[4] = { V(x - 1.2f, y - 1.0f, -150.5f), V(x + 1.2f, y - 1.0f, -150.5f), V(x + 1.2f, y + 1.0f, -150.5f), V(x - 1.2f, y + 1.0f, -150.5f) };
        loop(e, 4);
    }
    finish();
}

static void build_transport(void)
{
    begin(&M_TRANSPORT);
    static const float zs[6] = { -15.5f, -9.5f, -3.0f, 3.5f, 10.0f, 15.8f };
    static const float ws[6] = {   4.8f,  6.2f,  6.6f, 6.2f,  4.8f,  2.2f };
    static const float hs[6] = {   3.6f,  5.0f,  5.4f, 5.0f,  3.8f,  1.6f };
    int arch[6];
    for (int k = 0; k < 6; k++) {
        int f = cur->nv;
        for (int j = 0; j < 7; j++) {
            float a = 3.14159265f * j / 6.0f;
            V(ws[k] * cosf(a), hs[k] * sinf(a), zs[k]);
        }
        for (int j = 0; j < 6; j++) E(f + j, f + j + 1);
        E(f, f + 6);
        arch[k] = f;
    }
    for (int k = 0; k < 5; k++)
        for (int j = 0; j < 7; j++) E(arch[k] + j, arch[k + 1] + j);
    /* Underside recessed cargo container pods */
    box(-3.6f, -2.1f, -9.0f, 3.6f, 0.0f, 8.5f);
    E(V(-3.6f, -2.1f, -3.0f), V(3.6f, -2.1f, -3.0f));
    E(V(-3.6f, -2.1f,  3.0f), V(3.6f, -2.1f,  3.0f));
    /* Aft-dorsal command bridge tower */
    box(-1.6f, 4.4f, -12.5f, 1.6f, 7.2f, -8.5f);
    finish();

    begin(&M_TRANSPORT_ENG);
    for (int k = -2; k <= 2; k++)
        ring(k * 1.75f, 1.2f, -15.9f, 0.72f, 6, 2, 0.0f);
    finish();
}

/* BTL-A4 Rebel Y-Wing Starfighter: tapered cockpit nose, dorsal ion turret,
 * wide cross-spar & two massive long cylindrical ion engine nacelles! */
static void build_ywing(void)
{
    begin(&M_YWING_HULL);
    /* Forward tapered cockpit nose (z = +0.8 .. +5.4) */
    box(-0.78f, -0.45f, 0.6f, 0.78f, 0.55f, 2.8f);
    int n0 = V(-0.78f,-0.45f, 2.8f), n1 = V( 0.78f,-0.45f, 2.8f),
        n2 = V( 0.72f, 0.52f, 2.8f), n3 = V(-0.72f, 0.52f, 2.8f);
    int t0 = V(-0.32f,-0.22f, 5.5f), t1 = V( 0.32f,-0.22f, 5.5f),
        t2 = V( 0.28f, 0.22f, 5.5f), t3 = V(-0.28f, 0.22f, 5.5f);
    int tt[4] = { t0, t1, t2, t3 };
    loop(tt, 4);
    E(n0, t0); E(n1, t1); E(n2, t2); E(n3, t3);
    /* Twin forward chin blaster barrels & dorsal ion turret */
    E(V(-0.22f, -0.25f, 5.4f), V(-0.22f, -0.25f, 6.4f));
    E(V( 0.22f, -0.25f, 5.4f), V( 0.22f, -0.25f, 6.4f));
    ring(0.0f, 0.72f, 1.9f, 0.35f, 6, 1, 0.0f);
    E(V(0.0f, 0.78f, 1.9f), V(0.0f, 0.92f, 3.2f));
    /* Wide central cross-wing spar & narrow central tail spine */
    box(-2.95f, -0.22f, -0.75f, 2.95f, 0.26f, 1.05f);
    box(-0.42f, -0.28f, -2.40f, 0.42f, 0.32f, 0.65f);
    /* Two iconic long cylindrical twin ion engine nacelles + rear strut cages */
    for (int s = -1; s <= 1; s += 2) {
        float ex = 2.95f * s;
        int c0 = ring(ex, 0.0f,  1.55f, 0.62f, 8, 2, 0.3927f);
        int c1 = ring(ex, 0.0f, -2.90f, 0.56f, 8, 2, 0.3927f);
        int c2 = ring(ex, 0.0f, -5.65f, 0.42f, 6, 2, 0.0f);
        for (int k = 0; k < 8; k++) E(c0 + k, c1 + k);
        /* Twin rear horizontal stabilizing booms on each engine */
        E(V(ex,  0.56f, -2.90f), V(ex,  0.42f, -5.65f));
        E(V(ex, -0.56f, -2.90f), V(ex, -0.42f, -5.65f));
        E(V(ex - 0.56f, 0.0f, -2.90f), V(ex - 0.42f, 0.0f, -5.65f));
        E(V(ex + 0.56f, 0.0f, -2.90f), V(ex + 0.42f, 0.0f, -5.65f));
        (void)c2;
    }
    finish();

    begin(&M_YWING_TRIM);
    /* Gold Squadron nose stripes & engine dome bands */
    E(V(-0.55f, 0.40f, 2.9f), V(-0.30f, 0.23f, 5.2f));
    E(V( 0.55f, 0.40f, 2.9f), V( 0.30f, 0.23f, 5.2f));
    for (int s = -1; s <= 1; s += 2)
        ring(2.95f * s, 0.0f, 0.35f, 0.64f, 8, 2, 0.3927f);
    finish();

    begin(&M_YWING_ENG);
    for (int s = -1; s <= 1; s += 2) {
        ring(2.95f * s, 0.0f, -3.1f, 0.42f, 6, 2, 0.0f);
        ring(2.95f * s, 0.0f, -5.7f, 0.34f, 6, 2, 0.0f);
    }
    finish();
}

/* RZ-1 Rebel A-Wing Interceptor: sleek arrowhead wedge hull, raised canopy,
 * twin angled vertical rear stabilizer fins & twin side blaster cannons! */
static void build_awing(void)
{
    begin(&M_AWING_HULL);
    int b0 = V(-1.85f,-0.32f,-2.35f), b1 = V( 1.85f,-0.32f,-2.35f),
        b2 = V( 1.65f, 0.34f,-2.35f), b3 = V(-1.65f, 0.34f,-2.35f);
    int n0 = V(-0.52f,-0.16f, 3.35f), n1 = V( 0.52f,-0.16f, 3.35f),
        n2 = V( 0.44f, 0.14f, 3.35f), n3 = V(-0.44f, 0.14f, 3.35f);
    int bb[4] = { b0, b1, b2, b3 }, nn[4] = { n0, n1, n2, n3 };
    loop(bb, 4); loop(nn, 4);
    for (int k = 0; k < 4; k++) E(bb[k], nn[k]);
    /* Raised teardrop cockpit canopy */
    int c0 = V(-0.46f, 0.32f, -0.95f), c1 = V( 0.46f, 0.32f, -0.95f),
        c2 = V( 0.34f, 0.84f, -0.25f), c3 = V(-0.34f, 0.84f, -0.25f),
        c4 = V( 0.00f, 0.24f,  1.65f);
    E(c0, c1); E(c1, c2); E(c2, c3); E(c3, c0);
    E(c3, c4); E(c2, c4); E(c0, c4); E(c1, c4);
    /* Twin canted vertical rear stabilizer fins + side pivoting laser cannons */
    for (int s = -1; s <= 1; s += 2) {
        int f0 = V(1.65f * s, 0.30f, -2.35f), f1 = V(1.30f * s, 0.28f, -0.35f),
            f2 = V(2.05f * s, 1.38f, -2.75f), f3 = V(1.80f * s, 1.25f, -1.55f);
        int ff[4] = { f0, f1, f2, f3 };
        loop(ff, 4);
        E(V(1.88f * s, 0.0f, -1.2f), V(1.55f * s, 0.0f, 1.45f));
    }
    finish();

    begin(&M_AWING_TRIM);
    for (int s = -1; s <= 1; s += 2) {
        E(V(1.35f * s, 0.35f, -2.25f), V(0.45f * s, 0.16f, 3.15f));
        E(V(1.80f * s, 1.25f, -1.55f), V(2.05f * s, 1.38f, -2.75f));
    }
    finish();

    begin(&M_AWING_ENG);
    ring(-0.82f, 0.0f, -2.50f, 0.46f, 6, 2, 0.0f);
    ring( 0.82f, 0.0f, -2.50f, 0.46f, 6, 2, 0.0f);
    finish();
}

/* A/SF-01 Rebel B-Wing Heavy Assault Starfighter (iconic ROTJ cross-blade!):
 * rotating cylindrical cockpit pod at top, long vertical knife-blade wing with
 * heavy weapon pod at bottom, twin S-foil cross-wings & central engine block. */
static void build_bwing(void)
{
    begin(&M_BWING_HULL);
    /* Rotating cylindrical cockpit pod at upper wingtip (y = +3.3) */
    int p0 = ring(0.0f, 3.3f,  1.8f, 0.68f, 8, 2, 0.3927f);
    int p1 = ring(0.0f, 3.3f, -1.1f, 0.68f, 8, 2, 0.3927f);
    for (int k = 0; k < 8; k++) E(p0 + k, p1 + k);
    /* Long vertical main blade wing (y = -5.2 .. +2.7) */
    int w0 = V(-0.30f,  2.70f, -1.30f), w1 = V( 0.30f,  2.70f, -1.30f),
        w2 = V( 0.30f,  2.70f,  0.90f), w3 = V(-0.30f,  2.70f,  0.90f);
    int b0 = V(-0.24f, -5.20f, -1.10f), b1 = V( 0.24f, -5.20f, -1.10f),
        b2 = V( 0.24f, -5.20f,  0.65f), b3 = V(-0.24f, -5.20f,  0.65f);
    int ww[4] = { w0, w1, w2, w3 }, bb[4] = { b0, b1, b2, b3 };
    loop(ww, 4); loop(bb, 4);
    for (int k = 0; k < 4; k++) E(ww[k], bb[k]);
    /* Heavy bottom weapon pod & triple barrels */
    box(-0.48f, -5.55f, -1.2f, 0.48f, -4.65f, 1.35f);
    E(V(-0.28f, -5.15f, 1.35f), V(-0.28f, -5.15f, 2.85f));
    E(V( 0.28f, -5.15f, 1.35f), V( 0.28f, -5.15f, 2.85f));
    E(V( 0.00f, -4.85f, 1.35f), V( 0.00f, -4.85f, 3.15f));
    /* Central engine housing & twin horizontal S-foil cross-wings (y = +0.55) */
    box(-0.95f, -0.35f, -1.65f, 0.95f, 1.45f, 0.95f);
    for (int s = -1; s <= 1; s += 2) {
        int s0 = V(0.95f * s, 0.35f, -1.35f), s1 = V(0.95f * s, 0.75f,  0.75f),
            s2 = V(3.45f * s, 0.60f,  0.25f), s3 = V(3.45f * s, 0.40f, -1.15f);
        int sf[4] = { s0, s1, s2, s3 };
        loop(sf, 4);
        E(V(3.45f * s, 0.50f, -1.15f), V(3.45f * s, 0.50f, 1.85f)); /* wingtip cannon */
    }
    finish();

    begin(&M_BWING_TRIM);
    E(V(0.0f, 2.5f, 0.92f), V(0.0f, -4.6f, 0.68f));
    for (int s = -1; s <= 1; s += 2)
        E(V(1.4f * s, 0.55f, 0.55f), V(3.1f * s, 0.55f, 0.25f));
    finish();

    begin(&M_BWING_ENG);
    for (int k = 0; k < 4; k++)
        ring((k & 1) ? 0.45f : -0.45f, (k >= 2) ? 0.95f : 0.15f, -1.75f, 0.30f, 6, 2, 0.0f);
    finish();
}

/* ---- Turret, Reactor Core & Endor Shield Generator ------------------------ */

static void build_turret(void)
{
    begin(&M_TURRET);
    box(-1.3f, -1.3f, -0.4f, 1.3f, 1.3f, 0.4f);
    ring(0, 0, 0.65f, 0.95f, 8, 2, 0.0f);
    E(V(-0.32f, 0.0f, 0.65f), V(-0.32f, 0.0f, 2.85f));
    E(V(0.32f, 0.0f, 0.65f),  V(0.32f, 0.0f, 2.85f));
    E(V(-0.32f, 0.18f, 0.65f), V(0.32f, 0.18f, 0.65f));
    finish();
}

static void build_reactor(void)
{
    begin(&M_REACTOR);
    static const float ys[7] = { -13.0f, -9.5f, -5.0f, 0.0f, 5.0f, 9.5f, 13.0f };
    static const float rs[7] = {   8.5f,  4.8f,  6.2f, 7.6f, 6.2f, 4.8f,  8.5f };
    int prev = -1;
    for (int k = 0; k < 7; k++) {
        int f = ring(0, ys[k], 0, rs[k], 12, 1, 0.0f);
        if (prev >= 0) for (int j = 0; j < 12; j += 2) E(prev + j, f + j);
        prev = f;
    }
    for (int k = 0; k < 6; k++) {
        float a = 6.2831853f * k / 6 + 0.26f;
        float x = 10.5f * cosf(a), z = 10.5f * sinf(a);
        E(V(x, -14.0f, z), V(x, 14.0f, z));
        E(V(7.6f * cosf(a), 0, 7.6f * sinf(a)), V(x, 0, z));
    }
    finish();
}

static void build_generator(void)
{
    begin(&M_GENERATOR);
    int b0 = V(-16, 0, -7), b1 = V(16, 0, -7), b2 = V(16, 0, 7), b3 = V(-16, 0, 7);
    int t0 = V(-13, 7, -5), t1 = V(13, 7, -5), t2 = V(13, 7, 5), t3 = V(-13, 7, 5);
    int bb[4] = { b0, b1, b2, b3 }, tt[4] = { t0, t1, t2, t3 };
    loop(bb, 4); loop(tt, 4);
    for (int k = 0; k < 4; k++) E(bb[k], tt[k]);
    int d0 = V(-3.5f, 0, -7.05f), d1 = V(-2.8f, 4.6f, -6.3f),
        d2 = V(2.8f, 4.6f, -6.3f), d3 = V(3.5f, 0, -7.05f);
    E(d0, d1); E(d1, d2); E(d2, d3);
    box(-2.2f, 7, -2.2f, 2.2f, 17, 2.2f);
    float tilt = 0.42f, ct = cosf(tilt), st = sinf(tilt), dy = 20.5f;
    int rr[3];
    static const float dr[3] = { 4.2f, 9.2f, 13.8f };
    static const float dh[3] = { -0.8f, 1.4f, 4.2f };
    for (int l = 0; l < 3; l++) {
        int first = cur->nv;
        for (int j = 0; j < 12; j++) {
            float a = 6.2831853f * j / 12;
            float lx = dr[l] * cosf(a), lz = dr[l] * sinf(a), ly = dh[l];
            V(lx, dy + ly * ct - lz * st, ly * st + lz * ct);
        }
        for (int j = 0; j < 12; j++) E(first + j, first + (j + 1) % 12);
        rr[l] = first;
    }
    for (int j = 0; j < 12; j += 2) {
        E(rr[0] + j, rr[1] + j);
        E(rr[1] + j, rr[2] + j);
    }
    E(V(0, dy - 1.0f, 0), V(0, dy + 8.0f * ct, 8.0f * st));
    finish();
}

void models_init(void)
{
    nvp = nep = 0;
    build_bike();
    build_rider();
    build_scout_rider();
    build_walker_head();
    build_tie_fighter();
    build_tie_interceptor();
    build_tie_lo(&M_TIE_LO, 0);
    build_tie_lo(&M_INT_LO, 1);
    build_xwing();
    build_falcon();
    build_cruiser();
    build_moncal();
    build_nebulon_b();
    build_corvette();
    make_lo(&M_MONCAL, &M_MONCAL_LO, 0.24f);
    make_lo(&M_NEBULON, &M_NEBULON_LO, 0.2f);
    make_lo(&M_CORVETTE, &M_CORVETTE_LO, 0.2f);
    build_transport();
    build_shuttle();
    build_executor();
    build_ywing();
    build_awing();
    build_bwing();
    build_turret();
    build_reactor();
    build_generator();
    begin(&M_BOLT_DEBRIS);
    { int a = V(-0.5f, 0, 0), b = V(0.5f, 0, 0); E(a, b); }
    finish();
}

/* ---- multi-color Star Wars craft drawers (with 3D solid-face occlusion!) -- */

static vec3 xf(vec3 pos, const float rot[9], float sc, float x, float y, float z)
{
    return vadd(pos, rot_apply(rot, v3(x * sc, y * sc, z * sc)));
}

/* a TIE whose wing reaches less than this far on the screen (of 4096) is drawn
 * as its outline (M_TIE_LO / M_INT_LO): about 40 of 1024 pixels high (owner
 * 2026-12-09: the outline only farther away; was 140, ~70 pixels) */
#define TIE_LOD_PX 80.0f

void draw_tie_fighter_m(vec3 pos, const float rot[9], float scale, int hit)
{
    v3d_new_obj();
    if (hit) v3d_color(255, 255, 255);
    else     v3d_color(60, 255, 85);      /* all green, as the 1983 TIEs */
    float sz = v3d_size(pos, 2.6f * scale);
    if (sz >= 0 && sz < TIE_LOD_PX) v3d_model_m(&M_TIE_LO, pos, rot, scale);
    else {
        v3d_model_m(&M_TIE_WINGS, pos, rot, scale);
        v3d_model_m(&M_TIE_BODY, pos, rot, scale);
        v3d_model_m(&M_TIE_ENG, pos, rot, scale);
    }

    /* Solid occlusion: both hexagonal solar wing panels + central cockpit sphere-core */
    for (int s = -1; s <= 1; s += 2) {
        float x = 2.45f * s;
        vec3 w[6] = {
            xf(pos, rot, scale, x,  0.00f,  2.35f),
            xf(pos, rot, scale, x,  2.60f,  1.25f),
            xf(pos, rot, scale, x,  2.60f, -1.25f),
            xf(pos, rot, scale, x,  0.00f, -2.35f),
            xf(pos, rot, scale, x, -2.60f, -1.25f),
            xf(pos, rot, scale, x, -2.60f,  1.25f)
        };
        v3d_occlude_face(w, 6);
    }
    v3d_occlude_box_m(pos, rot, scale, -0.72f, -0.72f, -0.72f, 0.72f, 0.72f, 0.72f);
    v3d_no_obj();
}

void draw_tie_fighter(vec3 pos, float yaw, float pitch, float roll, float scale, int hit)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    draw_tie_fighter_m(pos, rot, scale, hit);
}

void draw_tie_interceptor_m(vec3 pos, const float rot[9], float scale, int hit)
{
    v3d_new_obj();
    if (hit) v3d_color(255, 255, 255);
    else     v3d_color(255, 60, 255);     /* all magenta: the one hunter, as 1983's Vader in his own color
                                           * (owner 2026-12-14: was red, too close to the warnings) */
    float sz = v3d_size(pos, 2.6f * scale);
    if (sz >= 0 && sz < TIE_LOD_PX) v3d_model_m(&M_INT_LO, pos, rot, scale);
    else {
        v3d_model_m(&M_INT_WINGS, pos, rot, scale);
        v3d_model_m(&M_INT_BODY, pos, rot, scale);
        v3d_model_m(&M_INT_ENG, pos, rot, scale);
    }

    /* Solid occlusion: bent dagger solar panels (4 quads per wing) + cockpit core */
    for (int s = -1; s <= 1; s += 2) {
        float xo = 2.35f * s, xi = 1.38f * s;
        vec3 mf = xf(pos, rot, scale, xo,  0.00f,  0.55f);
        vec3 mb = xf(pos, rot, scale, xo,  0.00f, -2.25f);
        vec3 uf = xf(pos, rot, scale, xo,  0.88f,  1.25f);
        vec3 ub = xf(pos, rot, scale, xo,  0.88f, -2.05f);
        vec3 df = xf(pos, rot, scale, xo, -0.88f,  1.25f);
        vec3 db = xf(pos, rot, scale, xo, -0.88f, -2.05f);
        vec3 utf = xf(pos, rot, scale, xi,  2.35f,  3.55f);
        vec3 utb = xf(pos, rot, scale, xi,  2.35f, -1.55f);
        vec3 dtf = xf(pos, rot, scale, xi, -2.35f,  3.55f);
        vec3 dtb = xf(pos, rot, scale, xi, -2.35f, -1.55f);
        v3d_occlude_quad(mf, uf, ub, mb);
        v3d_occlude_quad(mf, mb, db, df);
        v3d_occlude_quad(uf, utf, utb, ub);
        v3d_occlude_quad(df, db, dtb, dtf);
    }
    v3d_occlude_box_m(pos, rot, scale, -0.72f, -0.72f, -0.72f, 0.72f, 0.72f, 0.72f);
    v3d_no_obj();
}

void draw_tie_interceptor(vec3 pos, float yaw, float pitch, float roll, float scale, int hit)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    draw_tie_interceptor_m(pos, rot, scale, hit);
}

void draw_xwing_m(vec3 pos, const float rot[9], float scale)
{
    v3d_new_obj();
    v3d_color(220, 230, 240);
    v3d_model_m(&M_XWING_HULL, pos, rot, scale);
    v3d_color(255, 55, 45);
    v3d_model_m(&M_XWING_RED, pos, rot, scale);
    v3d_color(70, 165, 255);
    v3d_model_m(&M_XWING_ENG, pos, rot, scale);

    /* Solid fuselage & S-foil occlusion */
    v3d_occlude_box_m(pos, rot, scale, -0.42f, -0.38f, -2.4f, 0.42f, 0.38f, 1.1f);
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            v3d_occlude_quad(
                xf(pos, rot, scale, 0.42f * sx, 0.15f * sy, -2.2f),
                xf(pos, rot, scale, 0.42f * sx, 0.15f * sy, -0.2f),
                xf(pos, rot, scale, 3.60f * sx, 1.10f * sy, -1.1f),
                xf(pos, rot, scale, 3.60f * sx, 1.10f * sy, -2.0f));
        }
    }
    v3d_no_obj();
}

void draw_millennium_falcon_3d(vec3 pos, const float rot[9], float scale, float t)
{
    v3d_new_obj();
    v3d_color(205, 222, 240);
    v3d_model_m(&M_FALCON_HULL, pos, rot, scale);
    v3d_color(255, 70, 48);
    v3d_model_m(&M_FALCON_TRIM, pos, rot, scale);
    int flick = ((int)(t * 18.0f)) & 1;
    v3d_color(flick ? 115 : 65, flick ? 245 : 205, 255);
    v3d_model_m(&M_FALCON_ENG, pos, rot, scale);

    /* Solid 3D occlusion for YT-1300 saucer hull, twin mandibles & starboard cockpit */
    vec3 top_oct[8], bot_oct[8];
    for (int i = 0; i < 8; i++) {
        float a = 6.2831853f * i / 8.0f;
        top_oct[i] = xf(pos, rot, scale, 5.15f * sinf(a),  0.52f, 5.15f * cosf(a));
        bot_oct[i] = xf(pos, rot, scale, 5.15f * sinf(a), -0.52f, 5.15f * cosf(a));
    }
    v3d_occlude_face(top_oct, 8);
    v3d_occlude_face(bot_oct, 8);
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) % 8;
        v3d_occlude_quad(top_oct[i], top_oct[j], bot_oct[j], bot_oct[i]);
    }
    v3d_occlude_box_m(pos, rot, scale, -2.85f, -0.42f, 4.35f, -0.75f, 0.45f, 8.20f);
    v3d_occlude_box_m(pos, rot, scale,  0.75f, -0.42f, 4.35f,  2.85f, 0.45f, 8.20f);
    v3d_occlude_box_m(pos, rot, scale,  4.10f, -0.60f, 2.20f,  6.00f, 1.00f, 6.75f);
    v3d_no_obj();
}

void draw_player_bike_3d(vec3 pos, float yaw, float pitch, float bank, float scale, float t)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, bank);
    v3d_new_obj();
    v3d_color(225, 165, 85);
    v3d_model_m(&M_BIKE, pos, rot, scale);
    /* Rebel Endor poncho / helmet rider silhouette */
    v3d_color(95, 240, 105);
    v3d_model_m(&M_RIDER, pos, rot, scale);
    /* Glowing rear repulsor/thruster flame jets */
    int flick = ((int)(t * 20.0f)) & 1;
    v3d_color(flick ? 130 : 75, flick ? 245 : 210, 255);
    for (int s = -1; s <= 1; s += 2) {
        vec3 e0 = xf(pos, rot, scale, 0.24f * s, 0.20f, -1.75f);
        vec3 e1 = xf(pos, rot, scale, 0.20f * s, 0.18f, flick ? -2.75f : -2.35f);
        v3d_line(e0, e1);
    }
    v3d_occlude_box_m(pos, rot, scale, -0.34f, -0.05f, -1.70f, 0.34f, 0.56f, 0.90f);
    v3d_occlude_box_m(pos, rot, scale, -0.22f, 0.62f, -0.92f, 0.22f, 1.38f, -0.40f);
    v3d_no_obj();
}

void draw_star_destroyer(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    /* LOD: the fine plating only when it is near (under ~4.4 lengths away);
     * afar its silhouette, tiers, bridge and domes (the background fleet and the
     * destroyer coming on cost the frame too many lines and dimmed it) */
    int near = v3d_depth(pos) < 440.0f * scale;
    v3d_new_obj();
    v3d_color(178, 196, 218);
    v3d_model_m(near ? &M_CRUISER : &M_CRUISER_LO, pos, rot, scale);
    if (near) {
        v3d_color(245, 250, 255);
        v3d_model_m(&M_CRUISER_DETAIL, pos, rot, scale);
    }
    v3d_color(85, 205, 255);
    v3d_model_m(&M_CRUISER_ENG, pos, rot, scale);

    /* Solid wedge hull + stern + tiered superstructure + bridge tower occluders */
    vec3 n   = xf(pos, rot, scale, 0,   0,  84);
    vec3 slu = xf(pos, rot, scale, -44, 2, -62);
    vec3 sru = xf(pos, rot, scale,  44, 2, -62);
    vec3 sld = xf(pos, rot, scale, -44,-3, -62);
    vec3 srd = xf(pos, rot, scale,  44,-3, -62);
    vec3 top = xf(pos, rot, scale, 0,   8, -56);
    vec3 bot = xf(pos, rot, scale, 0,  -9, -50);
    v3d_occlude_tri(n, slu, top);
    v3d_occlude_tri(n, top, sru);
    v3d_occlude_tri(n, sld, bot);
    v3d_occlude_tri(n, bot, srd);
    v3d_occlude_quad(slu, sru, srd, sld);
    /* Stepped deck tiers under the tower (M_CRUISER Tier 1 & Tier 2) */
    {
        static const float T[2][5] = {          /* nose y, z; back x, y, z; base y */
            { 5.5f, 36.0f, 24.0f,  6.6f, -54.0f },
            { 9.6f, 10.0f, 15.5f, 10.6f, -52.0f },
        };
        static const float BASE[2] = { 1.5f, 5.8f };
        for (int k = 0; k < 2; k++) {
            vec3 tn = xf(pos, rot, scale, 0, T[k][0], T[k][1]);
            vec3 tl = xf(pos, rot, scale, -T[k][2], T[k][3], T[k][4]);
            vec3 tr = xf(pos, rot, scale,  T[k][2], T[k][3], T[k][4]);
            vec3 bn = xf(pos, rot, scale, 0, BASE[k], T[k][1]);
            vec3 bl = xf(pos, rot, scale, -T[k][2], BASE[k], T[k][4]);
            vec3 br = xf(pos, rot, scale,  T[k][2], BASE[k], T[k][4]);
            v3d_occlude_tri(tn, tl, tr);
            v3d_occlude_quad(tn, tl, bl, bn);
            v3d_occlude_quad(tn, tr, br, bn);
            v3d_occlude_quad(tl, tr, br, bl);
        }
    }
    /* Tier 3 plinth + tapered bridge neck + overhanging bridge box */
    v3d_occlude_box_m(pos, rot, scale, -12.3f, 10.5f, -53.2f, 12.3f, 12.9f, -24.2f);
    {
        vec3 b0 = xf(pos, rot, scale, -11.2f, 13.0f, -53.3f), b1 = xf(pos, rot, scale, 11.2f, 13.0f, -53.3f);
        vec3 b2 = xf(pos, rot, scale,  11.2f, 13.0f, -43.7f), b3 = xf(pos, rot, scale, -11.2f, 13.0f, -43.7f);
        vec3 u0 = xf(pos, rot, scale,  -9.3f, 19.5f, -55.3f), u1 = xf(pos, rot, scale,  9.3f, 19.5f, -55.3f);
        vec3 u2 = xf(pos, rot, scale,   9.3f, 19.5f, -47.2f), u3 = xf(pos, rot, scale,  -9.3f, 19.5f, -47.2f);
        v3d_occlude_quad(b0, b1, u1, u0);
        v3d_occlude_quad(b1, b2, u2, u1);
        v3d_occlude_quad(b2, b3, u3, u2);
        v3d_occlude_quad(b3, b0, u0, u3);
        v3d_occlude_quad(u0, u1, u2, u3);
    }
    v3d_occlude_box_m(pos, rot, scale, -16.2f, 19.5f, -55.3f, 16.2f, 24.6f, -46.9f);
    v3d_no_obj();
}

/* Imperial-II Star Destroyer heavy turbolaser turret: armored octagonal barbette
 * base on the deck, beveled gun-house with rear bustle & sighting dome, and
 * twin heavy double-jacketed barrel pairs that turn (yaw) and elevate (pitch). */
static vec3 turret_pt(vec3 pos, const float sd_rot[9], float sc, float cy, float sy,
                      float cp, float sp, float x, float y, float z, int barrel)
{
    /* turret frame -> ship frame: barrels pitch about the gun-house x axis */
    float yy = y, zz = z;
    if (barrel) { yy = y * cp + z * sp; zz = z * cp - y * sp; }
    float lx = x * cy + zz * sy, lz = -x * sy + zz * cy;
    return xf(pos, sd_rot, sc, lx, yy, lz);
}

vec3 sd_turret_muzzle(vec3 pos, const float sd_rot[9], float sc, float yaw, float pitch)
{
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    vec3 pivot = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, 0, 2.0f, 1.3f, 0);
    vec3 tip = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, 0, 0.0f, 5.8f, 1);
    return vadd(pivot, vsub(tip, pos));
}

void draw_sd_turret(vec3 pos, const float sd_rot[9], float sc, float yaw, float pitch, int hit, int flash)
{
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    v3d_new_obj();
    if (hit)        v3d_color(255, 255, 255);
    else if (flash) v3d_color(255, 235, 55);
    else            v3d_color(255, 80, 48);

    /* Fixed octagonal armored barbette ring on the deck */
    vec3 b[8], bt[8];
    for (int k = 0; k < 8; k++) {
        float a = 0.3927f + 6.2831853f * k / 8.0f;
        b[k]  = xf(pos, sd_rot, sc, 2.45f * cosf(a), 0.0f, 2.45f * sinf(a));
        bt[k] = xf(pos, sd_rot, sc, 2.10f * cosf(a), 0.72f, 2.10f * sinf(a));
    }
    for (int k = 0; k < 8; k++) {
        int j = (k + 1) & 7;
        v3d_line(b[k], b[j]);
        v3d_line(bt[k], bt[j]);
        if (!(k & 1)) v3d_line(b[k], bt[k]);
    }

    /* Turning armored gun-house: sloped glacis, rear counterweight bustle & top rangefinder */
    static const float gx[4] = { -1.85f, 1.85f, 1.65f, -1.65f }, gz[4] = { -2.25f, -2.25f, 1.75f, 1.75f };
    static const float hx[4] = { -1.45f, 1.45f, 1.30f, -1.30f }, hz[4] = { -1.95f, -1.95f, 1.25f, 1.25f };
    vec3 lo[4], hi[4];
    for (int k = 0; k < 4; k++) {
        lo[k] = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, gx[k], 0.72f, gz[k], 0);
        hi[k] = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, hx[k], 2.70f, hz[k], 0);
    }
    for (int k = 0; k < 4; k++) {
        int j = (k + 1) & 3;
        v3d_line(lo[k], lo[j]);
        v3d_line(hi[k], hi[j]);
        v3d_line(lo[k], hi[k]);
    }
    /* Top sighting cupola & side armored recoil sponsons */
    vec3 c0 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, -0.65f, 3.15f, -0.95f, 0);
    vec3 c1 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp,  0.65f, 3.15f, -0.95f, 0);
    vec3 c2 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp,  0.65f, 3.15f,  0.35f, 0);
    vec3 c3 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, -0.65f, 3.15f,  0.35f, 0);
    v3d_line(c0, c1); v3d_line(c1, c2); v3d_line(c2, c3); v3d_line(c3, c0);
    v3d_line(c0, hi[0]); v3d_line(c1, hi[1]); v3d_line(c2, hi[2]); v3d_line(c3, hi[3]);
    v3d_occlude_box_m(pos, sd_rot, sc, -1.85f, 0.0f, -1.95f, 1.85f, 2.65f, 1.75f);

    /* Quad heavy stepped turbolaser barrels (thick armored breech sleeves + long barrels) */
    if (hit)        v3d_color(255, 255, 255);
    else if (flash) v3d_color(255, 255, 170);
    else            v3d_color(185, 230, 255);
    vec3 pivot = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, 0, 2.0f, 1.3f, 0);
    static const float bx[4] = { -1.12f, -0.52f, 0.52f, 1.12f };
    for (int k = 0; k < 4; k++) {
        float by = (k == 0 || k == 3) ? -0.24f : 0.24f;
        /* Thick armored breech jacket (z = 0..2.2) */
        vec3 s0 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, bx[k], by + 0.14f, 0.0f, 1);
        vec3 s1 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, bx[k], by + 0.14f, 2.2f, 1);
        vec3 s2 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, bx[k], by - 0.14f, 0.0f, 1);
        vec3 s3 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, bx[k], by - 0.14f, 2.2f, 1);
        v3d_line(vadd(pivot, vsub(s0, pos)), vadd(pivot, vsub(s1, pos)));
        v3d_line(vadd(pivot, vsub(s2, pos)), vadd(pivot, vsub(s3, pos)));
        v3d_line(vadd(pivot, vsub(s1, pos)), vadd(pivot, vsub(s3, pos)));
        /* Long tapered turbolaser barrel (z = 2.2..5.8) */
        vec3 g0 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, bx[k], by, 2.2f, 1);
        vec3 g1 = turret_pt(pos, sd_rot, sc, cy, sy, cp, sp, bx[k], by, 5.8f, 1);
        v3d_line(vadd(pivot, vsub(g0, pos)), vadd(pivot, vsub(g1, pos)));
    }
    if (flash) {
        /* charging glow at the muzzles */
        vec3 c = sd_turret_muzzle(pos, sd_rot, sc, yaw, pitch);
        vec3 dx = rot_apply(sd_rot, v3(1.25f * sc, 0, 0));
        vec3 dy = rot_apply(sd_rot, v3(0, 1.25f * sc, 0));
        v3d_line(vsub(c, dx), vadd(c, dx));
        v3d_line(vsub(c, dy), vadd(c, dy));
    }
    v3d_no_obj();
}

void draw_moncal(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    int far = v3d_depth(pos) > 4.0f * M_MONCAL.radius * scale;   /* afar the long edges only (the cabinet's frame budget) */
    v3d_new_obj();
    v3d_color(175, 212, 240);
    v3d_model_m(far ? &M_MONCAL_LO : &M_MONCAL, pos, rot, scale);
    v3d_color(95, 235, 255);
    if (!far) v3d_model_m(&M_MONCAL_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -21.0f, -11.0f, -54.0f, 21.0f, 11.0f, 50.0f);
    v3d_occlude_box_m(pos, rot, scale, -7.5f, 11.5f, -24.0f, 7.5f, 18.5f, 10.0f);
    v3d_no_obj();
}

void draw_nebulon_b(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    int far = v3d_depth(pos) > 4.0f * M_NEBULON.radius * scale;   /* afar the long edges only (the cabinet's frame budget) */
    v3d_new_obj();
    v3d_color(205, 220, 238);
    v3d_model_m(far ? &M_NEBULON_LO : &M_NEBULON, pos, rot, scale);
    v3d_color(95, 235, 255);
    if (!far) v3d_model_m(&M_NEBULON_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -3.5f,  0.5f,   6.0f,  3.5f,  9.2f,  34.0f);
    v3d_occlude_box_m(pos, rot, scale, -2.6f,-12.5f,   9.0f,  2.6f,  0.5f,  24.5f);
    v3d_occlude_box_m(pos, rot, scale, -1.5f, -1.5f, -18.0f,  1.5f,  2.0f,   5.5f);
    v3d_occlude_box_m(pos, rot, scale, -4.8f, -5.8f, -33.0f,  4.8f,  5.6f, -18.5f);
    v3d_no_obj();
}

void draw_corvette(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    int far = v3d_depth(pos) > 4.0f * M_CORVETTE.radius * scale;   /* afar the long edges only (the cabinet's frame budget) */
    v3d_new_obj();
    v3d_color(220, 226, 238);
    v3d_model_m(far ? &M_CORVETTE_LO : &M_CORVETTE, pos, rot, scale);
    v3d_color(95, 235, 255);
    if (!far) v3d_model_m(&M_CORVETTE_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -6.8f, -2.8f,  14.8f,  6.8f,  3.0f,  20.2f);
    v3d_occlude_box_m(pos, rot, scale, -4.2f, -3.5f,  -8.5f,  4.2f,  3.5f,  14.5f);
    v3d_occlude_box_m(pos, rot, scale, -7.2f, -4.2f, -20.5f,  7.2f,  4.2f,  -8.5f);
    v3d_no_obj();
}

void draw_transport(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    v3d_new_obj();
    v3d_color(185, 200, 215);
    v3d_model_m(&M_TRANSPORT, pos, rot, scale);
    v3d_color(95, 235, 255);
    v3d_model_m(&M_TRANSPORT_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -5.6f, -1.8f, -14.5f,  5.6f,  4.6f,  13.5f);
    v3d_no_obj();
}

void draw_shuttle(vec3 pos, const float rot[9], float scale, float t)
{
    v3d_new_obj();
    v3d_color(215, 225, 235);
    v3d_model_m(&M_SHUTTLE, pos, rot, scale);
    float fl = 0.75f + 0.25f * sinf(t * 31.0f);
    v3d_color((int)(90 * fl), (int)(200 * fl), (int)(255 * fl));
    v3d_model_m(&M_SHUTTLE_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -2.4f, 0.0f, -5.0f, 2.4f, 2.7f, 2.5f);
    v3d_occlude_box_m(pos, rot, scale, -1.2f, 0.6f, 2.5f, 1.2f, 1.9f, 7.3f);
    v3d_occlude_quad(xf(pos, rot, scale, 0.0f, 2.6f, 1.5f), xf(pos, rot, scale, 0.0f, 13.0f, -2.2f),
                     xf(pos, rot, scale, 0.0f, 13.0f, -6.6f), xf(pos, rot, scale, 0.0f, 3.0f, -5.0f));
    for (int s = -1; s <= 1; s += 2)
        v3d_occlude_quad(xf(pos, rot, scale, s * 2.4f, 2.4f, 1.0f), xf(pos, rot, scale, s * 7.8f, -4.8f, -2.6f),
                         xf(pos, rot, scale, s * 7.8f, -4.6f, -6.6f), xf(pos, rot, scale, s * 2.4f, 2.6f, -5.0f));
    v3d_no_obj();
}

void draw_executor(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    v3d_new_obj();
    v3d_color(170, 185, 205);
    v3d_model_m(&M_EXECUTOR, pos, rot, scale);
    v3d_color(85, 205, 255);
    v3d_model_m(&M_EXECUTOR_ENG, pos, rot, scale);
    vec3 n = xf(pos, rot, scale, 0, 0, 150);
    vec3 slu = xf(pos, rot, scale, -30, 1.5f, -150), sru = xf(pos, rot, scale, 30, 1.5f, -150);
    vec3 sld = xf(pos, rot, scale, -30, -1.5f, -150), srd = xf(pos, rot, scale, 30, -1.5f, -150);
    vec3 top = xf(pos, rot, scale, 0, 3.5f, -150), bot = xf(pos, rot, scale, 0, -3.5f, -150);
    v3d_occlude_tri(n, slu, top); v3d_occlude_tri(n, top, sru);
    v3d_occlude_tri(n, sld, bot); v3d_occlude_tri(n, bot, srd);
    v3d_occlude_quad(slu, sru, srd, sld);
    vec3 a = xf(pos, rot, scale, -2, 4.5f, 80), b = xf(pos, rot, scale, 2, 4.5f, 80);
    vec3 c = xf(pos, rot, scale, 14, 4.5f, -140), e = xf(pos, rot, scale, -14, 4.5f, -140);
    vec3 a0 = xf(pos, rot, scale, -2, 1.2f, 80), b0 = xf(pos, rot, scale, 2, 1.2f, 80);
    vec3 c0 = xf(pos, rot, scale, 14, 1.8f, -140), e0 = xf(pos, rot, scale, -14, 1.8f, -140);
    v3d_occlude_quad(a, b, c, e);
    v3d_occlude_quad(a, e, e0, a0);
    v3d_occlude_quad(b, c, c0, b0);
    v3d_occlude_box_m(pos, rot, scale, -7.0f, 4.5f, -140.0f, 7.0f, 13.0f, -130.0f);
    v3d_occlude_box_m(pos, rot, scale, -12.0f, 13.0f, -141.0f, 12.0f, 16.0f, -131.0f);
    v3d_no_obj();
}

void draw_ywing_m(vec3 pos, const float rot[9], float scale)
{
    v3d_new_obj();
    v3d_color(220, 228, 238);
    v3d_model_m(&M_YWING_HULL, pos, rot, scale);
    v3d_color(255, 215, 55);
    v3d_model_m(&M_YWING_TRIM, pos, rot, scale);
    v3d_color(85, 215, 255);
    v3d_model_m(&M_YWING_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -0.75f, -0.40f, -1.8f, 0.75f, 0.50f, 4.6f);
    v3d_no_obj();
}

void draw_awing_m(vec3 pos, const float rot[9], float scale)
{
    v3d_new_obj();
    v3d_color(225, 232, 242);
    v3d_model_m(&M_AWING_HULL, pos, rot, scale);
    v3d_color(255, 65, 45);
    v3d_model_m(&M_AWING_TRIM, pos, rot, scale);
    v3d_color(95, 235, 255);
    v3d_model_m(&M_AWING_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -1.35f, -0.28f, -2.2f, 1.35f, 0.34f, 2.2f);
    v3d_no_obj();
}

void draw_bwing_m(vec3 pos, const float rot[9], float scale)
{
    v3d_new_obj();
    v3d_color(218, 226, 238);
    v3d_model_m(&M_BWING_HULL, pos, rot, scale);
    v3d_color(255, 65, 45);
    v3d_model_m(&M_BWING_TRIM, pos, rot, scale);
    v3d_color(95, 225, 255);
    v3d_model_m(&M_BWING_ENG, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -0.26f, -4.8f, -1.0f, 0.26f, 2.8f, 0.8f);
    v3d_no_obj();
}

void draw_enemy_bike(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    v3d_new_obj();
    v3d_color(215, 145, 70);
    v3d_model_m(&M_BIKE, pos, rot, scale);
    /* Imperial Endor Scout Trooper (Biker Scout): dark body-glove & T-visor + bright white armor */
    v3d_color(85, 118, 175);
    v3d_model_m(&M_SCOUT_DARK, pos, rot, scale);
    v3d_color(242, 246, 255);
    v3d_model_m(&M_SCOUT_WHITE, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -0.34f, -0.05f, -1.70f, 0.34f, 0.56f, 0.90f);
    v3d_occlude_box_m(pos, rot, scale, -0.22f, 0.72f, -1.00f, 0.22f, 1.18f, -0.38f);
    v3d_occlude_box_m(pos, rot, scale, -0.13f, 1.28f, -0.48f, 0.13f, 1.50f, -0.16f);
    v3d_no_obj();
}

/* Helper: draw a 3D hollow rectangular leg beam from a to b in AT-ST local space
 * and register its 4 solid side faces for crisp hidden-line occlusion! */
static void leg_prism(vec3 hip, const float rot[9], float sc,
                      vec3 a, vec3 b, float wa, float da, float wb, float db)
{
    vec3 dir = vsub(b, a);
    float len_yz = sqrtf(dir.y * dir.y + dir.z * dir.z);
    vec3 nyz = len_yz > 1e-4f ? v3(0.0f, -dir.z / len_yz, dir.y / len_yz) : v3(0.0f, 0.0f, 1.0f);
    vec3 pa[4], pb[4];
    static const float sx[4] = { -1, 1, 1, -1 };
    static const float sy[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) {
        vec3 la = vadd(a, vadd(v3(sx[i] * wa, 0, 0), vscale(nyz, sy[i] * da)));
        vec3 lb = vadd(b, vadd(v3(sx[i] * wb, 0, 0), vscale(nyz, sy[i] * db)));
        pa[i] = vadd(hip, rot_apply(rot, vscale(la, sc)));
        pb[i] = vadd(hip, rot_apply(rot, vscale(lb, sc)));
    }
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        v3d_line(pa[i], pa[j]);
        v3d_line(pb[i], pb[j]);
        v3d_line(pa[i], pb[i]);
        v3d_occlude_quad(pa[i], pa[j], pb[j], pb[i]);
    }
}

/* Helper: draw a cylindrical mechanical joint drum oriented along local X */
static void joint_drum(vec3 hip, const float rot[9], float sc, vec3 c, float half_w, float rad)
{
    vec3 l[6], r[6];
    for (int i = 0; i < 6; i++) {
        float ang = 6.2831853f * i / 6.0f;
        float dy = rad * cosf(ang), dz = rad * sinf(ang);
        l[i] = xf(hip, rot, sc, c.x - half_w, c.y + dy, c.z + dz);
        r[i] = xf(hip, rot, sc, c.x + half_w, c.y + dy, c.z + dz);
    }
    for (int i = 0; i < 6; i++) {
        int j = (i + 1) % 6;
        v3d_line(l[i], l[j]);
        v3d_line(r[i], r[j]);
        if (!(i & 1)) v3d_line(l[i], r[i]);
    }
}

/* Film-accurate ROTJ Imperial AT-ST Scout Walker with full 3D solid-face occlusion */
void draw_walker(vec3 pos, float yaw, float ph, float sc, int hit, int flash)
{
    float rot[9];
    /* the walk cycle (atst_walk.h, from a rigged walk): ph 0..2pi is one cycle,
     * the left foot lands at 0, the right at pi (the levels' footfall sounds) */
    float cyc = ph * 0.15915494f;
    cyc = (cyc - floorf(cyc)) * 60.0f;
    int i0 = (int)cyc % 60, i1 = (i0 + 1) % 60;
    float wq = cyc - floorf(cyc);
#define AW(f) (ATST_WALK[i0].f + (ATST_WALK[i1].f - ATST_WALK[i0].f) * wq)
    float bob = AW(bob), sway = AW(sway);
    rot_matrix(rot, yaw, 0.6f * AW(pitch), 0.6f * AW(roll));   /* a little stiffer than the rig */
    vec3 hip = vadd(pos, v3(0, (5.15f + bob) * sc, 0));
    {   /* the body sways over the foot it stands on; the feet stay where they are */
        float yrot[9];
        rot_matrix(yrot, yaw, 0.0f, 0.0f);
        hip = vadd(hip, rot_apply(yrot, v3(sway * sc, 0.0f, 0.0f)));
    }
    /* far off (the cabinet's frame budget): body, legs and the foot blocks only;
     * detail pods, joint drums, pistons, claws and spurs would be a few pixels.
     * They fade out between DET_NEAR and DET_FAR, dimmer with the distance,
     * not switched off at once (they popped in; owner 2026-12-05) */
#define DET_NEAR 22.0f
#define DET_FAR  40.0f
    float det = (DET_FAR * sc - v3d_depth(pos)) / ((DET_FAR - DET_NEAR) * sc);
    det = det < 0.0f ? 0.0f : det > 1.0f ? 1.0f : det;
    int far = det < 0.03f;
#define DET_COLOR() (hit ? v3d_color((int)(255 * det), (int)(255 * det), (int)(255 * det))                          : v3d_color((int)(55 * det), (int)(255 * det), (int)(65 * det)))

    v3d_new_obj();

    /* Classic Atari ESB/ROTJ bright green armored cab & hull */
    if (hit) v3d_color(255, 255, 255);
    else     v3d_color(55, 255, 65);
    v3d_model_m(&M_WALKER_HEAD, hip, rot, sc);

    /* Metallic steel-cyan weapon pods, chin/cheek barrels & rear radiator louvers */
    DET_COLOR();
    if (!far) v3d_model_m(&M_WALKER_DETAIL, hip, rot, sc);

    /* Solid occlusion for multi-faceted AT-ST head cab, rear bustle, side pods & pelvis */
    {
        vec3 f0 = xf(hip, rot, sc, -0.74f, 0.72f,  1.32f);
        vec3 f1 = xf(hip, rot, sc,  0.74f, 0.72f,  1.32f);
        vec3 f2 = xf(hip, rot, sc,  0.66f, 2.72f,  1.05f);
        vec3 f3 = xf(hip, rot, sc, -0.66f, 2.72f,  1.05f);
        vec3 m0 = xf(hip, rot, sc, -0.94f, 0.36f,  0.18f);
        vec3 m1 = xf(hip, rot, sc,  0.94f, 0.36f,  0.18f);
        vec3 m2 = xf(hip, rot, sc,  0.90f, 2.96f,  0.12f);
        vec3 m3 = xf(hip, rot, sc, -0.90f, 2.96f,  0.12f);
        vec3 b0 = xf(hip, rot, sc, -0.92f, 0.34f, -0.95f);
        vec3 b1 = xf(hip, rot, sc,  0.92f, 0.34f, -0.95f);
        vec3 b2 = xf(hip, rot, sc,  0.86f, 2.90f, -0.95f);
        vec3 b3 = xf(hip, rot, sc, -0.86f, 2.90f, -0.95f);
        v3d_occlude_quad(f0, f1, f2, f3);
        v3d_occlude_quad(b0, b1, b2, b3);
        v3d_occlude_quad(f0, m0, m3, f3);
        v3d_occlude_quad(m0, b0, b3, m3);
        v3d_occlude_quad(f1, m1, m2, f2);
        v3d_occlude_quad(m1, b1, b2, m2);
        v3d_occlude_quad(f3, f2, m2, m3);
        v3d_occlude_quad(m3, m2, b2, b3);
        v3d_occlude_quad(f0, f1, m1, m0);
        v3d_occlude_quad(m0, m1, b1, b0);
    }
    v3d_occlude_box_m(hip, rot, sc, -0.72f, 0.56f, -1.30f, 0.72f, 2.40f, -0.95f);
    v3d_occlude_box_m(hip, rot, sc, -0.58f, -0.35f, -1.06f, 0.58f, 0.18f, 0.50f);
    v3d_occlude_box_m(hip, rot, sc, -1.14f, -0.28f, -0.80f, -0.60f, 0.48f, 0.08f);
    v3d_occlude_box_m(hip, rot, sc,  0.60f, -0.28f, -0.80f,  1.14f, 0.48f, 0.08f);

    /* Flashing red / yellow twin eye viewport weakspot */
    if (hit)            v3d_color(255, 255, 255);
    else if (flash > 1) v3d_color(255, 235, 55);
    else                v3d_color(255, 45, 35);
    v3d_model_m(&M_WALKER_PORT, hip, rot, sc);

    for (int s = -1; s <= 1; s += 2) {
        /* s = 1 the left foot of the table, s = -1 the right */
        float stride = s > 0 ? AW(lz) : AW(rz);
        float lift = s > 0 ? AW(ly) : AW(ry);
        float toe = s > 0 ? AW(lt) : AW(rt);
        vec3 h = v3(0.92f * s,  0.12f, -0.35f);
        vec3 k = v3(1.00f * s, -0.05f, -1.50f + stride * 0.15f);
        vec3 a = v3(0.96f * s - sway * 0.5f, -3.75f - bob * 0.45f + lift * 0.35f, -0.82f + stride * 0.55f);
        vec3 f = v3(0.96f * s - sway, -4.90f - bob + lift, 0.72f + stride);
        float tc = cosf(toe * 0.7f), ts = sinf(toe * 0.7f);         /* the toe dips as it swings */
#define TOE(x, y, z) v3((x), (y) * tc - (z) * ts, (y) * ts + (z) * tc)

        /* Main armored reverse-knee leg struts (classic Atari green) */
        if (hit) v3d_color(255, 255, 255);
        else     v3d_color(55, 255, 65);
        leg_prism(hip, rot, sc, h, k, 0.24f, 0.24f, 0.21f, 0.21f);
        leg_prism(hip, rot, sc, k, a, 0.21f, 0.25f, 0.15f, 0.17f);
        leg_prism(hip, rot, sc, a, f, 0.15f, 0.16f, 0.19f, 0.15f);

        /* Iconic ROTJ 2-front-claw + rear-spur armored foot */
        {
            /* Central ankle armored collar block */
            vec3 c0 = xf(hip, rot, sc, f.x - 0.30f, f.y + TOE(0, -0.25f, -0.22f).y, f.z + TOE(0, -0.25f, -0.22f).z);
            vec3 c1 = xf(hip, rot, sc, f.x + 0.30f, f.y + TOE(0, -0.25f, -0.22f).y, f.z + TOE(0, -0.25f, -0.22f).z);
            vec3 c2 = xf(hip, rot, sc, f.x + 0.32f, f.y + TOE(0, -0.25f,  0.34f).y, f.z + TOE(0, -0.25f,  0.34f).z);
            vec3 c3 = xf(hip, rot, sc, f.x - 0.32f, f.y + TOE(0, -0.25f,  0.34f).y, f.z + TOE(0, -0.25f,  0.34f).z);
            vec3 t0 = xf(hip, rot, sc, f.x - 0.24f, f.y + TOE(0,  0.18f, -0.14f).y, f.z + TOE(0,  0.18f, -0.14f).z);
            vec3 t1 = xf(hip, rot, sc, f.x + 0.24f, f.y + TOE(0,  0.18f, -0.14f).y, f.z + TOE(0,  0.18f, -0.14f).z);
            vec3 t2 = xf(hip, rot, sc, f.x + 0.24f, f.y + TOE(0,  0.18f,  0.28f).y, f.z + TOE(0,  0.18f,  0.28f).z);
            vec3 t3 = xf(hip, rot, sc, f.x - 0.24f, f.y + TOE(0,  0.18f,  0.28f).y, f.z + TOE(0,  0.18f,  0.28f).z);
            v3d_line(c0, c1); v3d_line(c1, c2); v3d_line(c2, c3); v3d_line(c3, c0);
            v3d_line(t0, t1); v3d_line(t1, t2); v3d_line(t2, t3); v3d_line(t3, t0);
            v3d_line(c0, t0); v3d_line(c1, t1); v3d_line(c2, t2); v3d_line(c3, t3);
            v3d_occlude_quad(c0, c1, t1, t0);
            v3d_occlude_quad(c1, c2, t2, t1);
            v3d_occlude_quad(c2, c3, t3, t2);
            v3d_occlude_quad(c3, c0, t0, t3);
            v3d_occlude_quad(t0, t1, t2, t3);

            /* Two splayed forward armored toe claws */
            DET_COLOR();
            for (int st = -1; st <= 1 && !far; st += 2) {
                vec3 r_in  = vadd(f, TOE(0.06f * st, -0.25f, 0.34f));
                vec3 r_out = vadd(f, TOE(0.32f * st, -0.25f, 0.34f));
                vec3 tip_i = vadd(f, TOE(0.24f * st, -0.25f, 1.08f));
                vec3 tip_o = vadd(f, TOE(0.52f * st, -0.25f, 1.04f));
                vec3 top_r = vadd(f, TOE(0.18f * st,  0.04f, 0.34f));
                vec3 top_t = vadd(f, TOE(0.38f * st, -0.10f, 0.98f));
                vec3 w_ri  = xf(hip, rot, sc, r_in.x,  r_in.y,  r_in.z);
                vec3 w_ro  = xf(hip, rot, sc, r_out.x, r_out.y, r_out.z);
                vec3 w_ti  = xf(hip, rot, sc, tip_i.x, tip_i.y, tip_i.z);
                vec3 w_to  = xf(hip, rot, sc, tip_o.x, tip_o.y, tip_o.z);
                vec3 w_tr  = xf(hip, rot, sc, top_r.x, top_r.y, top_r.z);
                vec3 w_tt  = xf(hip, rot, sc, top_t.x, top_t.y, top_t.z);
                v3d_line(w_ri, w_ti); v3d_line(w_ro, w_to); v3d_line(w_ti, w_to);
                v3d_line(w_tr, w_tt); v3d_line(w_tt, w_ti); v3d_line(w_tt, w_to);
                v3d_line(w_tr, w_ri); v3d_line(w_tr, w_ro);
            }
            /* Rear stabilizing heel spur */
            vec3 hs0 = vadd(f, TOE(-0.18f, -0.25f, -0.22f));
            vec3 hs1 = vadd(f, TOE( 0.18f, -0.25f, -0.22f));
            vec3 hst = vadd(f, TOE( 0.00f, -0.25f, -0.78f));
            vec3 htop = vadd(f, TOE(0.00f,  0.02f, -0.22f));
            vec3 w0 = xf(hip, rot, sc, hs0.x, hs0.y, hs0.z);
            vec3 w1 = xf(hip, rot, sc, hs1.x, hs1.y, hs1.z);
            vec3 wt = xf(hip, rot, sc, hst.x, hst.y, hst.z);
            vec3 wu = xf(hip, rot, sc, htop.x, htop.y, htop.z);
            if (!far) { v3d_line(w0, wt); v3d_line(w1, wt); v3d_line(wu, wt); }
        }
        if (far) continue;

        /* Metallic mechanical joint drums (knee & ankle) + hydraulic actuator pistons */
        DET_COLOR();
        joint_drum(hip, rot, sc, k, 0.27f, 0.28f);
        joint_drum(hip, rot, sc, a, 0.22f, 0.22f);
        /* Upper & lower hydraulic shock piston rods behind each leg segment */
        v3d_line(xf(hip, rot, sc, h.x, h.y + 0.28f, h.z - 0.18f),
                 xf(hip, rot, sc, k.x, k.y + 0.28f, k.z - 0.12f));
        v3d_line(xf(hip, rot, sc, k.x, k.y - 0.28f, k.z - 0.26f),
                 xf(hip, rot, sc, a.x, a.y + 0.12f, a.z - 0.28f));
        /* Front armored shin plate brace */
        v3d_line(xf(hip, rot, sc, k.x, k.y - 0.35f, k.z + 0.28f),
                 xf(hip, rot, sc, a.x, a.y + 0.25f, a.z + 0.24f));
#undef TOE
    }
#undef AW
#undef DET_COLOR
#undef DET_NEAR
#undef DET_FAR
    v3d_no_obj();
}

void draw_ground_turret(vec3 pos, float yaw, int hit, int flash)
{
    float rot[9];
    rot_matrix(rot, yaw, 0.0f, 0.0f);
    v3d_new_obj();

    /* Armored Imperial ground bunker pedestal (trapezoidal solid block) */
    if (hit) v3d_color(255, 255, 255);
    else     v3d_color(170, 200, 235);
    vec3 b0 = vadd(pos, v3(-1.9f, 0.0f, -1.9f)), b1 = vadd(pos, v3( 1.9f, 0.0f, -1.9f));
    vec3 b2 = vadd(pos, v3( 1.9f, 0.0f,  1.9f)), b3 = vadd(pos, v3(-1.9f, 0.0f,  1.9f));
    vec3 t0 = vadd(pos, v3(-1.35f, 1.85f, -1.35f)), t1 = vadd(pos, v3( 1.35f, 1.85f, -1.35f));
    vec3 t2 = vadd(pos, v3( 1.35f, 1.85f,  1.35f)), t3 = vadd(pos, v3(-1.35f, 1.85f,  1.35f));
    v3d_line(b0, b1); v3d_line(b1, b2); v3d_line(b2, b3); v3d_line(b3, b0);
    v3d_line(t0, t1); v3d_line(t1, t2); v3d_line(t2, t3); v3d_line(t3, t0);
    v3d_line(b0, t0); v3d_line(b1, t1); v3d_line(b2, t2); v3d_line(b3, t3);
    v3d_occlude_quad(b0, b1, t1, t0);
    v3d_occlude_quad(b1, b2, t2, t1);
    v3d_occlude_quad(b2, b3, t3, t2);
    v3d_occlude_quad(b3, b0, t0, t3);
    v3d_occlude_quad(t0, t1, t2, t3);

    /* Rotating twin laser turret dome + barrels on top */
    vec3 head = vadd(pos, v3(0.0f, 2.45f, 0.0f));
    if (hit)            v3d_color(255, 255, 255);
    else if (flash > 1) v3d_color(255, 235, 55);
    else                v3d_color(255, 70, 45);
    vec3 h0 = xf(head, rot, 1.0f, -0.95f, -0.55f, -1.05f);
    vec3 h1 = xf(head, rot, 1.0f,  0.95f, -0.55f, -1.05f);
    vec3 h2 = xf(head, rot, 1.0f,  0.95f, -0.55f,  1.05f);
    vec3 h3 = xf(head, rot, 1.0f, -0.95f, -0.55f,  1.05f);
    vec3 u0 = xf(head, rot, 1.0f, -0.75f,  0.65f, -0.85f);
    vec3 u1 = xf(head, rot, 1.0f,  0.75f,  0.65f, -0.85f);
    vec3 u2 = xf(head, rot, 1.0f,  0.75f,  0.65f,  0.85f);
    vec3 u3 = xf(head, rot, 1.0f, -0.75f,  0.65f,  0.85f);
    v3d_line(h0, h1); v3d_line(h1, h2); v3d_line(h2, h3); v3d_line(h3, h0);
    v3d_line(u0, u1); v3d_line(u1, u2); v3d_line(u2, u3); v3d_line(u3, u0);
    v3d_line(h0, u0); v3d_line(h1, u1); v3d_line(h2, u2); v3d_line(h3, u3);
    v3d_occlude_box_m(head, rot, 1.0f, -0.88f, -0.55f, -0.95f, 0.88f, 0.62f, 0.95f);

    /* Twin extended turbolaser barrels */
    for (int s = -1; s <= 1; s += 2) {
        vec3 g0 = xf(head, rot, 1.0f, 0.38f * s, 0.12f, 0.95f);
        vec3 g1 = xf(head, rot, 1.0f, 0.38f * s, 0.28f, 3.15f);
        v3d_line(g0, g1);
    }
    if (flash > 1) {
        v3d_color(255, 255, 160);
        vec3 c = vadd(head, v3(0, 1.05f, 0));
        v3d_line(vadd(c, v3(-0.45f, 0, 0)), vadd(c, v3(0, 0.45f, 0)));
        v3d_line(vadd(c, v3(0, 0.45f, 0)),  vadd(c, v3(0.45f, 0, 0)));
        v3d_line(vadd(c, v3(0.45f, 0, 0)),  vadd(c, v3(0, -0.45f, 0)));
        v3d_line(vadd(c, v3(0, -0.45f, 0)), vadd(c, v3(-0.45f, 0, 0)));
    }
    v3d_no_obj();
}

void draw_wall_turret(vec3 pos, float yaw, float pitch, float roll, float scale)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    v3d_new_obj();
    v3d_model_m(&M_TURRET, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -1.3f, -1.3f, -0.4f, 1.3f, 1.3f, 0.55f);
    v3d_no_obj();
}

void draw_reactor(vec3 pos, float yaw, float scale, int r, int g, int b)
{
    float rot[9];
    rot_matrix(rot, yaw, 0.0f, 0.0f);
    v3d_new_obj();
    v3d_color(r, g, b);
    v3d_model_m(&M_REACTOR, pos, rot, scale);
    v3d_occlude_box_m(pos, rot, scale, -5.8f, -12.5f, -5.8f, 5.8f, 12.5f, 5.8f);
    v3d_no_obj();
}

void draw_generator(vec3 pos, int hit, float t)
{
    float rot[9];
    rot_matrix(rot, 0.0f, 0.0f, 0.0f);
    v3d_new_obj();
    if (hit) v3d_color(255, 255, 255);
    else     v3d_color(165, 210, 255);
    v3d_model_m(&M_GENERATOR, pos, rot, 1.0f);
    /* Solid bunker & dish pedestal occlusion */
    v3d_occlude_box_m(pos, rot, 1.0f, -14.5f, 0.0f, -6.2f, 14.5f, 7.0f, 6.2f);
    v3d_occlude_box_m(pos, rot, 1.0f, -2.2f, 7.0f, -2.2f, 2.2f, 17.0f, 2.2f);
    v3d_no_obj();
    float tilt = 0.42f;
    vec3 base = vadd(pos, v3(0.0f, 20.5f + 7.5f * cosf(tilt), 7.5f * sinf(tilt)));
    vec3 dir  = v3(0.0f, cosf(tilt), sinf(tilt));
    vec3 top  = vadd(base, vscale(dir, 140.0f));
    int flick = ((int)(t * 14.0f)) & 1;
    v3d_color(flick ? 110 : 60, flick ? 245 : 200, 255);
    v3d_line(base, top);
    v3d_line(vadd(base, v3(-1.4f, 0, 0)), vadd(top, v3(-3.2f, 0, 0)));
    v3d_line(vadd(base, v3( 1.4f, 0, 0)), vadd(top, v3( 3.2f, 0, 0)));
    for (int r = 0; r < 3; r++) {
        float u = fmodf(t * 0.7f + r * 0.333f, 1.0f);
        vec3 c = vadd(base, vscale(dir, 8.0f + u * 85.0f));
        float rad = 2.0f + u * 2.5f;
        v3d_line(vadd(c, v3(-rad, 0, 0)), vadd(c, v3(0, 0, rad)));
        v3d_line(vadd(c, v3(0, 0, rad)),  vadd(c, v3(rad, 0, 0)));
        v3d_line(vadd(c, v3(rad, 0, 0)),  vadd(c, v3(0, 0, -rad)));
        v3d_line(vadd(c, v3(0, 0, -rad)), vadd(c, v3(-rad, 0, 0)));
    }
}

/* ---- Endor Giant Redwood Tree (with solid trunk & canopy occlusion!) ------ */

static float tree_jit(float x, float z, int k)
{
    float s = sinf(x * 12.9898f + z * 78.233f + k * 37.719f) * 43758.547f;
    return s - floorf(s);
}

#define TREE_DETAIL 110.0f
#define CROWN_DETAIL 160.0f
void draw_tree(float x, float z, float r, float h, int hit)
{
    float dep = v3d_depth(v3(x, h * 0.5f, z));
    /* the detail fades in and out over 30 m round TREE_DETAIL instead of
     * popping (owner 2026-12-15): the trunk's sides close to one line up its
     * middle, the branches and its foot shrink into the trunk */
    float kd = fminf(1.0f, fmaxf(0.0f, (TREE_DETAIL + 15.0f - dep) / 30.0f));
    int detail = kd > 0.0f;
    /* and far off (the AT-ST level sees to 260 m) the crown loses every
     * other point, over 40 m round CROWN_DETAIL: 4 lines of its 7 */
    float kc = fminf(1.0f, fmaxf(0.0f, (CROWN_DETAIL + 20.0f - dep) / 40.0f));
    v3d_new_obj();
    /* no square at its foot any more: the trunk is its two sides (owner,
     * 2026-12-08: the tree needs no "root"; beam budget) and, since
     * 2026-12-13, one line across its foot (see the end) */
    /* one way round the tree, fixed (nothing sorted between frames): up the
     * trunk's left side, the crown, the branches from their tips in, down the
     * right side - the beam no longer jumps the trunk's whole height between
     * its parts (owner, 2026-12-08: beam budget) */
    if (hit) v3d_color(255, 120, 60); else v3d_color(150, 85, 35);
    /* far off (past TREE_DETAIL, ~55 of the ~77 trees in view) the trunk's two
     * sides are a few pixels apart: one line up its middle (owner, 2026-12-08) */
    v3d_line(v3(x - r * kd, 0, z), v3(x - r * 0.8f * kd, h, z));
    /* Solid trunk occlusion quad so distant trees, bikes, turrets & AT-STs
     * disappear cleanly behind every redwood trunk! */
    if (dep < 300.0f) {
        v3d_occlude_quad(v3(x - r, 0, z), v3(x + r, 0, z),
                         v3(x + r * 0.8f, h, z), v3(x - r * 0.8f, h, z));
    }
    /* the crown on every tree, near or far (it popped in at 110 m before) */
    if (hit) v3d_color(255, 160, 80); else v3d_color(70, 200, 50);
    float w = r * 3.5f + 3.0f, hh = 5.5f, cy = h + 3.5f;
    vec3 cp[7], cpoly[6];
    for (int k = 0; k < 7; k++) {
        float a = -0.4f + (3.14159f + 0.8f) * k / 6.0f;
        float j = 0.75f + 0.4f * tree_jit(x, z, k);
        cp[k] = v3(x + cosf(a) * w * j, cy + sinf(a) * hh * j, z);
        if (k < 6) cpoly[k] = cp[k];
    }
    for (int k = 1; k < 7; k += 2) {        /* the odd points into the line between their neighbours */
        vec3 m = vscale(vadd(cp[k - 1], cp[k + 1 < 7 ? k + 1 : 0]), 0.5f);
        cp[k] = vadd(m, vscale(vsub(cp[k], m), kc));
    }
    vec3 prev = cp[0];
    for (int k = 1; k < 7; k++) {
        if ((k & 1) && kc <= 0.0f) continue;
        v3d_line(prev, cp[k]);
        prev = cp[k];
    }
    v3d_line(prev, cp[0]);
    if (hit) v3d_color(255, 120, 60); else v3d_color(150, 85, 35);
    /* the two branches only close by, where they show */
    if (detail) {
        float y = h * 0.78f, xb = x - r * 0.82f * kd;
        v3d_line(v3(xb - (r * 3.0f - r * 0.82f) * kd, y + 3.5f * kd, z), v3(xb, y, z));
        y = h * 0.62f; xb = x + r * 0.85f * kd;
        v3d_line(v3(xb + (r * 3.5f - r * 0.85f) * kd, y + 4.0f * kd, z), v3(xb, y, z));
    }
    if (detail) v3d_line(v3(x + r * 0.8f * kd, h, z), v3(x + r * kd, 0, z));
    /* and across its foot back to where the way began: the trunk closed at the
     * bottom (owner 2026-12-13: open, the trunks were hard to make out; one
     * short line on, no jump - the square of before had four) */
    if (detail) v3d_line(v3(x + r * kd, 0, z), v3(x - r * kd, 0, z));
    if (dep < 300.0f) v3d_occlude_face(cpoly, 6);
    v3d_no_obj();
}

/* ---- undergrowth: a bush, a lumpy mound and two twigs, turned to face the
 * view from (vx, vz); solid: it hides what is behind it (a hedge closing off
 * the forest) ---------------------------------------------------------------- */
void draw_bush(float x, float z, float r, float vx, float vz, int solid)
{
    float dx = vx - x, dz = vz - z, d = sqrtf(dx * dx + dz * dz);
    float ux = d > 0.01f ? dz / d : 1.0f, uz = d > 0.01f ? -dx / d : 0.0f;   /* across the view */
    int seed = (int)(x * 3.0f) + (int)(z * 5.0f);
    vec3 pts[7];
    pts[0] = v3(x - 1.4f * r * ux, 0, z - 1.4f * r * uz);
    for (int k = 1; k <= 6; k++) {
        float a = 3.14159f * (1.0f - k / 6.0f);
        float j = k < 6 ? 0.8f + 0.35f * (((k * 7 + seed) & 3) / 3.0f) : 1.0f;
        float u = 1.4f * r * cosf(a) * j;
        pts[k] = v3(x + u * ux, r * sinf(a) * j, z + u * uz);
    }
    if (solid) v3d_new_obj();
    v3d_color(35, 150, 50);
    for (int k = 1; k <= 6; k++) v3d_line(pts[k - 1], pts[k]);
    /* its two twigs shrink into the mound from 60 to 80 m and are gone
     * beyond (owner 2026-12-15: the AT-ST level's far hedge, the beam) */
    float tw = fminf(1.0f, fmaxf(0.0f, (80.0f - v3d_depth(v3(x, r, z))) / 20.0f));
    if (tw > 0.0f) {
        v3d_line(v3(x - 0.3f * r * ux, 0, z - 0.3f * r * uz), v3(x - (0.3f + 0.3f * tw) * r * ux, 0.75f * r * tw, z - (0.3f + 0.3f * tw) * r * uz));
        v3d_line(v3(x + 0.2f * r * ux, 0, z + 0.2f * r * uz), v3(x + (0.2f + 0.3f * tw) * r * ux, 0.85f * r * tw, z + (0.2f + 0.3f * tw) * r * uz));
    }
    if (solid) {
        vec3 f[6] = { pts[0], pts[1], pts[2], pts[4], pts[5], pts[6] };   /* the mound, convex enough */
        v3d_occlude_face(f, 6);
        v3d_no_obj();
    }
}

/* ---- Death Star II (2D Atari color-vector backdrop, participates in 3D occlusion!) */

static int ds_r = 255, ds_g = 255, ds_b = 255;
static float ds_k = 1.0f;
/* depths (1/z) of the sky bodies, all behind every ship: the station's lines, the
 * disc that hides what is behind it, and the moon behind that */
#define W_STATION 0.0000020f
#define W_STATION_DISC 0.0000015f
#define W_MOON 0.0000010f
static float ds_w = W_STATION;
static void ds_col(int r, int g, int b, float k) { ds_r = r; ds_g = g; ds_b = b; ds_k = k; }
static void seg(vp_dvg *d, float x0, float y0, float x1, float y1)
{
    (void)d;
    /* far behind every ship (at 0.0004 = 2.5 km the far destroyers' hulls did not
     * hide them, they showed through) */
    v3d_line_screen(x0, y0, x1, y1, ds_w, ds_r, ds_g, ds_b, ds_k);
}

static float plate_edge(float yn)
{
    return 0.05f + 0.28f * sinf(yn * 9.3f + 0.7f) + 0.12f * sinf(yn * 23.0f);
}

static float st_jit(int j, int i)
{
    float s = sinf(j * 12.9898f + i * 78.233f) * 43758.547f;
    return s - floorf(s);
}

/* a piece of the moon, unless the station hides it */
static void endor_seg(vp_dvg *d, float x0, float y0, float x1, float y1, float hx, float hy, float hr)
{
    if (hr > 0.0f) {
        float mx = (0.5f * (x0 + x1) - hx) / ASPECT, my = 0.5f * (y0 + y1) - hy;
        if (mx * mx + my * my < hr * hr * 1.06f) return;
    }
    if ((x0 < 0 && x1 < 0) || (x0 > SCR_MAX && x1 > SCR_MAX) || (y0 < 0 && y1 < 0) || (y0 > SCR_MAX && y1 > SCR_MAX)) return;
    seg(d, x0, y0, x1, y1);
}

/* a point of the globe (latitude, longitude; the axis tipped toward us and
 * rolled) onto the unit disc; 0 if it is on the far side. *lit: toward the sun. */
static int endor_pt(float lat, float lon, float *u, float *v, int *lit)
{
    const float TIP = 0.42f, ROLL = -0.35f;
    float x = cosf(lat) * sinf(lon), y = sinf(lat), z = cosf(lat) * cosf(lon);
    float y1 = y * cosf(TIP) - z * sinf(TIP), z1 = y * sinf(TIP) + z * cosf(TIP);
    *u = x * cosf(ROLL) - y1 * sinf(ROLL);
    *v = x * sinf(ROLL) + y1 * cosf(ROLL);
    *lit = *u * 0.80f + *v * 0.25f + z1 * 0.55f > -0.05f;      /* the sun: from the right, a little before the disc */
    return z1 > 0.02f;
}

void draw_endor2d(vp_dvg *d, float cx, float cy, float r, float k, float hx, float hy, float hr)
{
    if (r < 20.0f) return;
    float rx = r * ASPECT;
    ds_w = W_MOON;
#define EX(u) (cx + rx * (u))
#define EY(v) (cy + r * (v))
    /* the limb, a full round circle: bright where the sun is, dim round the night */
    const int N = 120;
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * i / N, a1 = 6.2831853f * (i + 1) / N, am = 0.5f * (a0 + a1);
        int lit = cosf(am) * 0.80f + sinf(am) * 0.25f > -0.05f;
        if (lit) ds_col(120, 220, 255, k); else ds_col(45, 85, 120, k * 0.55f);
        endor_seg(d, EX(cosf(a0)), EY(sinf(a0)), EX(cosf(a1)), EY(sinf(a1)), hx, hy, hr);
    }
    /* continents: green coasts drawn on the globe, so they foreshorten toward
     * the limb as on a sphere; a ridge or river inside each; dim on the night side */
    static const float LAND[][2] = {        /* latitude, longitude; a row of -9 ends a line */
        { 0.55f, -0.90f }, { 0.62f, -0.60f }, { 0.50f, -0.35f }, { 0.56f, -0.10f }, { 0.40f, 0.05f },
        { 0.22f, -0.02f }, { 0.10f, -0.20f }, { -0.08f, -0.28f }, { -0.20f, -0.50f }, { -0.10f, -0.75f },
        { 0.12f, -0.85f }, { 0.30f, -1.00f }, { 0.55f, -0.90f }, { -9, 0 },
        { 0.70f, 0.35f }, { 0.62f, 0.70f }, { 0.45f, 0.90f }, { 0.25f, 0.85f }, { 0.12f, 0.62f },
        { 0.20f, 0.40f }, { 0.38f, 0.30f }, { 0.55f, 0.22f }, { 0.70f, 0.35f }, { -9, 0 },
        { -0.30f, 0.00f }, { -0.25f, 0.30f }, { -0.40f, 0.55f }, { -0.62f, 0.50f }, { -0.78f, 0.25f },
        { -0.70f, -0.05f }, { -0.50f, -0.15f }, { -0.30f, 0.00f }, { -9, 0 },
        { -0.45f, -0.75f }, { -0.38f, -0.55f }, { -0.55f, -0.42f }, { -0.70f, -0.60f }, { -0.60f, -0.82f },
        { -0.45f, -0.75f }, { -9, 0 },
        { -0.10f, 0.95f }, { -0.02f, 1.12f }, { -0.18f, 1.20f }, { -0.28f, 1.05f }, { -0.10f, 0.95f }, { -9, 0 },
        /* inside: ridges and rivers (dimmer) */
        { -8, 0 },
        { 0.42f, -0.70f }, { 0.30f, -0.50f }, { 0.34f, -0.30f }, { 0.20f, -0.22f }, { -9, 0 },
        { 0.05f, -0.60f }, { 0.16f, -0.45f }, { -9, 0 },
        { 0.58f, 0.48f }, { 0.44f, 0.58f }, { 0.30f, 0.66f }, { -9, 0 },
        { -0.42f, 0.10f }, { -0.55f, 0.28f }, { -0.66f, 0.22f }, { -9, 0 },
    };
#define LAND_LAT 1.22f      /* the continents drawn this much larger than the table */
#define LAND_LON 1.45f
    {
        int inner = 0, have = 0;
        float pl = 0, po = 0;
        for (unsigned i = 0; i < sizeof LAND / sizeof LAND[0]; i++) {
            if (LAND[i][0] < -8.5f) { have = 0; continue; }
            if (LAND[i][0] < -7.5f) { inner = 1; have = 0; continue; }
            if (have) {
                for (int q = 0; q < 3; q++) {       /* in three pieces: the coast bends with the globe */
                    float u0, v0, u1, v1; int l0, l1;
                    float f0 = q / 3.0f, f1 = (q + 1) / 3.0f;
                    if (!endor_pt(LAND_LAT * (pl + (LAND[i][0] - pl) * f0), LAND_LON * (po + (LAND[i][1] - po) * f0), &u0, &v0, &l0) ||
                        !endor_pt(LAND_LAT * (pl + (LAND[i][0] - pl) * f1), LAND_LON * (po + (LAND[i][1] - po) * f1), &u1, &v1, &l1)) continue;
                    float lk = l0 && l1 ? 1.0f : 0.30f;
                    if (inner) ds_col(40, 150, 75, k * 0.8f * lk); else ds_col(70, 235, 110, k * lk);
                    endor_seg(d, EX(u0), EY(v0), EX(u1), EY(v1), hx, hy, hr);
                }
            }
            pl = LAND[i][0]; po = LAND[i][1]; have = 1;
        }
    }
    /* clouds: calm banks, a few short level strokes one over the other (no swirls) */
    static const float CLOUD[][3] = {       /* latitude, longitude, length */
        { 0.78f, -0.30f, 0.34f }, { 0.52f, 0.70f, 0.30f }, { 0.30f, -1.15f, 0.26f }, { 0.08f, 0.30f, 0.36f },
        { -0.14f, -0.62f, 0.30f }, { -0.22f, 0.95f, 0.24f }, { -0.48f, -0.20f, 0.34f }, { -0.66f, 0.62f, 0.28f },
        { -0.86f, -0.55f, 0.30f }, { 0.60f, -0.95f, 0.22f }, { -0.95f, 0.10f, 0.30f }, { 0.34f, 1.15f, 0.20f },
    };
    for (unsigned c = 0; c < sizeof CLOUD / sizeof CLOUD[0]; c++)
        for (int q = 0; q < 3; q++) {
            float lat = CLOUD[c][0] + (q - 1) * 0.045f, len = CLOUD[c][2] * (q == 1 ? 1.0f : 0.6f);
            float lo = CLOUD[c][1] + (q == 0 ? 0.08f : q == 2 ? -0.03f : 0.0f);
            for (int e = 0; e < 3; e++) {
                float u0, v0, u1, v1; int l0, l1;
                if (!endor_pt(lat, lo + len * e / 3.0f, &u0, &v0, &l0) || !endor_pt(lat, lo + len * (e + 1) / 3.0f, &u1, &v1, &l1)) continue;
                ds_col(235, 240, 250, k * (l0 && l1 ? 0.85f : 0.25f));
                endor_seg(d, EX(u0), EY(v0), EX(u1), EY(v1), hx, hy, hr);
            }
        }
    /* the polar cap: a white ring round the pole */
    for (int i = 0; i < 24; i++) {
        float u0, v0, u1, v1; int l0, l1;
        if (!endor_pt(1.24f, 6.2831853f * i / 24, &u0, &v0, &l0) || !endor_pt(1.24f, 6.2831853f * (i + 1) / 24, &u1, &v1, &l1)) continue;
        ds_col(225, 235, 245, k * (l0 && l1 ? 0.9f : 0.3f));
        endor_seg(d, EX(u0), EY(v0), EX(u1), EY(v1), hx, hy, hr);
    }
    ds_w = W_STATION;
#undef EX
#undef EY
}

void draw_station2d(vp_dvg *d, float cx, float cy, float r, float k, float t)
{
    if (r < 6.0f) return;
    float rx = r * ASPECT;
    const int N = 40;
#define SX(u) (cx + rx * (u))
#define SY(v) (cy + r * (v))
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * i / N, a1 = 6.2831853f * (i + 1) / N;
        float am = 0.5f * (a0 + a1);
        float x0 = SX(cosf(a0)), y0 = SY(sinf(a0)), x1 = SX(cosf(a1)), y1 = SY(sinf(a1));
        if (cosf(am) < plate_edge(sinf(am))) { ds_col(215, 220, 230, k); seg(d, x0, y0, x1, y1); }
        else if (i % 2 == 0) { ds_col(125, 130, 145, k); seg(d, x0, y0, x1, y1); }
    }
    {
        const int NS = 16;
        float pu = 0, pv = 0;
        ds_col(215, 220, 230, k);
        for (int i = 0; i <= NS; i++) {
            float v = -0.94f + 1.88f * i / NS;
            float w = sqrtf(1.0f - v * v);
            float u = plate_edge(v);
            if (u > w) u = w;
            if (i > 0) {
                seg(d, SX(pu), SY(pv), SX(pu), SY(v));
                seg(d, SX(pu), SY(v), SX(u), SY(v));
            }
            pu = u; pv = v;
        }
    }
    ds_col(120, 125, 140, k);
    for (int j = -5; j <= 5; j += 2) {
        float v = j / 6.0f, w = sqrtf(1.0f - v * v), e = plate_edge(v);
        if (e >= w) continue;
        for (int sgm = 0; sgm < 5; sgm += 2)
            seg(d, SX(e + (w - e) * sgm / 5), SY(v), SX(e + (w - e) * (sgm + 1) / 5), SY(v));
    }
    static const float ribs[4] = { 0.42f, 0.58f, 0.74f, 0.89f };
    for (int i = 0; i < 4; i++) {
        float u = ribs[i], h = sqrtf(1.0f - u * u), gap = 0.14f + 0.09f * i;
        seg(d, SX(u), SY(h), SX(u), SY(gap));
        seg(d, SX(u), SY(-h), SX(u), SY(-gap - 0.18f));
    }
    ds_col(255, 155, 45, k * (0.65f + 0.25f * sinf(t * 4.5f)));
    seg(d, SX(0.32f), SY(0.05f), SX(0.56f), SY(0.05f));
    seg(d, SX(0.35f), SY(-0.08f), SX(0.64f), SY(-0.08f));
    seg(d, SX(0.45f), SY(0.18f), SX(0.45f), SY(-0.20f));
    if (r > 240.0f) {
        ds_col(185, 195, 185, k);
        for (int j = -6; j <= 6; j++) {
            if (j >= -1 && j <= 1) continue;
            float v = j / 8.0f + 0.03f, w = sqrtf(1.0f - v * v);
            float u1 = plate_edge(v) - 0.08f;
            if (u1 > w - 0.1f) u1 = w - 0.1f;
            float u = -w + 0.18f + 0.25f * st_jit(j, 0);
            for (int i = 1; u < u1; i++) {
                if (st_jit(j, i) < 0.55f) {
                    int n = 3 + (int)(st_jit(j, i + 50) * 3);
                    for (int q = 0; q < n && u < u1; q++, u += 0.045f)
                        seg(d, SX(u), SY(v), SX(u + 0.025f), SY(v));
                }
                u += 0.12f + 0.15f * st_jit(j, i + 100);
            }
        }
    }
    {
        const float tilt = 0.12f, half = 0.022f;
        ds_col(235, 235, 235, k);
        for (int sd = -1; sd <= 1; sd += 2) {
            float u0 = -0.985f, u1 = plate_edge(0.0f);
            seg(d, SX(u0), SY(u0 * tilt + sd * half), SX(u1), SY(u1 * tilt + sd * half));
        }
    }
    {
        float du = -0.40f, dv = 0.42f, dr = 0.21f;
        ds_col(255, 55, 45, k);
        for (int i = 0; i < 16; i++) {
            float a0 = 6.2831853f * i / 16, a1 = 6.2831853f * (i + 1) / 16;
            seg(d, SX(du + dr * cosf(a0)), SY(dv + dr * sinf(a0)),
                   SX(du + dr * cosf(a1)), SY(dv + dr * sinf(a1)));
            if (i % 2 == 0)
                seg(d, SX(du + dr * 0.48f * cosf(a0)), SY(dv + dr * 0.48f * sinf(a0)),
                       SX(du + dr * 0.48f * cosf(a1)), SY(dv + dr * 0.48f * sinf(a1)));
        }
        for (int i = 0; i < 12; i++) {
            float a = 6.2831853f * i / 12;
            seg(d, SX(du), SY(dv), SX(du + dr * cosf(a)), SY(dv + dr * sinf(a)));
        }
        float fr = dr * (0.14f + 0.05f * sinf(t * 7.0f));
        ds_col(80, 255, 90, k);
        seg(d, SX(du - fr), SY(dv), SX(du + fr), SY(dv));
        seg(d, SX(du), SY(dv - fr), SX(du), SY(dv + fr));
    }
    if (r > 180.0f) {
        float sk = k * (0.28f + 0.16f * sinf(t * 5.0f));
        ds_col(70, 210, 255, sk);
        for (int i = 0; i < 24; i += 2) {
            float a0 = 6.2831853f * i / 24 + t * 0.08f;
            float a1 = 6.2831853f * (i + 1) / 24 + t * 0.08f;
            seg(d, SX(1.07f * cosf(a0)), SY(1.07f * sinf(a0)),
                   SX(1.07f * cosf(a1)), SY(1.07f * sinf(a1)));
        }
    }
    /* Solid backdrop occlusion: hides stars behind the Death Star II sphere */
    float ox[8], oy[8];
    for (int i = 0; i < 8; i++) {
        float a = 6.2831853f * i / 8.0f;
        ox[i] = SX(0.95f * cosf(a));
        oy[i] = SY(0.95f * sinf(a));
    }
    v3d_occlude_screen(ox, oy, 8, W_STATION_DISC);
#undef SX
#undef SY
}

/* ---- Player Cockpit Views (foreground solid occlusion!) ------------------- */

/* The speeder as its rider sees it (the ORIGINAL view): the outlines of the
 * owner's picture of a 74-Z model seen from the saddle (2026-12-11), taken
 * over point by point, not built from solids (two tries at that: "flat", then
 * "looks terrible"). The picture's own perspective is in the lines: the hood's
 * end at the bottom, the two outriggers running forward and narrowing, the
 * cross bar between their ends with the cannon's ball over its middle, and
 * outside each end the steering vane, a second small one inside it. The
 * handlebar in the middle is left out and the vanes are small wings with
 * their face to us, not edge on as in the picture (owner, same day). Points are the picture's pixels (its
 * middle at x 450); the left half is drawn again mirrored. */
#define BK_TOP 888.0f           /* the picture's row that is the drawing's top */
#define BK_H   1660.0f          /* the drawing's top over `bob` on the screen */
#define BK_SY  2.4f             /* screen units a pixel, up */
#define BK_SX  (BK_SY * ASPECT) /* and across (the screen's units are wider) */
static const float BK_BALL[2] = { 450.0f, 1022.0f };    /* the cannon */

static void bk_pt(float cx, float by, float steer, float px, float py, float *x, float *y)
{
    float up = (1700.0f - py) / (1700.0f - BK_TOP);     /* 0 at the hood, 1 at the vanes' tips */
    *x = cx + (px - 450.0f) * BK_SX + steer * 45.0f * up;   /* the front swings with the steering */
    *y = by + BK_H - (py - BK_TOP) * BK_SY;
}

void bike_view_muzzle(float sway, float bob, float steer, float *x, float *y)
{
    bk_pt(SCR_CX + sway, bob, steer, BK_BALL[0], BK_BALL[1], x, y);
}

void draw_bike_view(vp_dvg *d, float sway, float bob, float steer)
{
    (void)d;
    float cx = SCR_CX + sway, by = bob;
    const float FW = 600.0f;
    /* lines of the left half (mirrored too) and of the middle: -1 ends a line, -2 the list */
    static const short SIDE_RED[] = {
        352, 888, 160, 1180, 205, 1196, 292, 1050, 352, 888, -1,    /* the vane: a thin plate, a small wing with its
                                                                     * face to us, the tip up, broad below (owner's
                                                                     * picture of the vane) */
        352, 888, 361, 893, 301, 1056, 214, 1202, 205, 1196, -1,    /* its edge: the plate's thickness */
        325, 1070, 272, 1205, 282, 1208, 334, 1075, 325, 1070, -1,  /* the small vane inside it */
        345, 1078, 240, 1290, 215, 1310, 20, 1600, -1,              /* the outrigger's outside */
        375, 1090, 325, 1320, 300, 1490, -1,                        /* its inside */
        300, 1490, 385, 1480, 450, 1472, -1,                        /* the hood's end */
        300, 1490, 205, 1560, 70, 1690, -1,                         /* the hood's side */
        -2 };
    static const short SIDE_BLUE[] = {
        290, 1040, 350, 1068, -1,                                   /* the vane's arm */
        300, 1125, 390, 1098, 450, 1098, -1,                        /* the cross bar */
        375, 1082, 450, 1082, -1,
        215, 1310, 325, 1320, -1,                                   /* where the outrigger broadens */
        385, 1480, 250, 1690, -1,                                   /* the hood's fold */
        -2 };
    static const short MID_RED[] = {
        436, 1050, 440, 1082, -1, 464, 1050, 460, 1082, -1,         /* the cannon's neck */
        -2 };
    static const short MID_BLUE[] = {
        450, 1472, 450, 1690, -1,                                   /* the hood's ridge */
        -2 };
    /* what hides the wood (the picture's pixels, four corners each; left ones mirrored too) */
    static const short HIDE_SIDE[][8] = {
        { 345, 1078, 375, 1090, 325, 1320, 232, 1300 },             /* the outrigger */
        { 215, 1310, 325, 1320, 300, 1490, 70, 1690 },
        { 352, 888, 160, 1180, 205, 1196, 292, 1050 },              /* the vane */
    };
    static const short HIDE_MID[][8] = {
        { 300, 1490, 600, 1490, 830, 1690, 70, 1690 },              /* the hood */
        { 375, 1082, 525, 1082, 600, 1125, 300, 1125 },             /* the cross bar */
    };
    v3d_new_obj();
    for (int m = 0; m < 2; m++) {           /* as drawn, and mirrored */
        for (int k = 0; k < 3; k++) {
            float qx[4], qy[4];
            for (int q = 0; q < 4; q++) {
                float px = HIDE_SIDE[k][q * 2];
                bk_pt(cx, by, steer, m ? 900.0f - px : px, HIDE_SIDE[k][q * 2 + 1], &qx[q], &qy[q]);
            }
            v3d_occlude_screen(qx, qy, 4, 500.0f);
        }
    }
    for (int k = 0; k < 2; k++) {
        float qx[4], qy[4];
        for (int q = 0; q < 4; q++) bk_pt(cx, by, steer, HIDE_MID[k][q * 2], HIDE_MID[k][q * 2 + 1], &qx[q], &qy[q]);
        v3d_occlude_screen(qx, qy, 4, 500.0f);
    }
    const short *const LIST[4] = { SIDE_RED, SIDE_BLUE, MID_RED, MID_BLUE };
    for (int li = 0; li < 4; li++) {
        int red = !(li & 1), mirrors = li < 2 ? 2 : 1;
        for (int m = 0; m < mirrors; m++) {
            const short *q = LIST[li];
            float lx = 0, ly = 0;
            int first = 1;
            for (; *q != -2; q++) {
                if (*q == -1) { first = 1; continue; }
                float x, y;
                bk_pt(cx, by, steer, m ? 900.0f - q[0] : q[0], q[1], &x, &y);
                q++;
                if (!first) v3d_line_screen(lx, ly, x, y, FW, red ? 255 : 65, red ? 45 : 90, red ? 45 : 255, 1.0f);
                lx = x; ly = y; first = 0;
            }
        }
    }
    /* the cannon's ball */
    for (int i = 0; i < 8; i++) {
        float a0 = 0.7854f * i, a1 = 0.7854f * (i + 1), x0, y0, x1, y1;
        bk_pt(cx, by, steer, BK_BALL[0] + 30.0f * cosf(a0), BK_BALL[1] + 30.0f * sinf(a0), &x0, &y0);
        bk_pt(cx, by, steer, BK_BALL[0] + 30.0f * cosf(a1), BK_BALL[1] + 30.0f * sinf(a1), &x1, &y1);
        v3d_line_screen(x0, y0, x1, y1, FW, 255, 45, 45, 1.0f);
    }
    v3d_no_obj();
}

/* Movie-referenced ROTJ 74-Z Speeder Bike Rider Cockpit POV:
 * Scout Trooper visor brow HUD + forward-mounted industrial handlebars &
 * hand-guards + central turbine/coolant/sensor instrument console + steering vanes! */
void draw_bike_cockpit(vp_dvg *d, float sway, float bob, float steer, float t)
{
    (void)d;
    float cx = SCR_CX + sway * 0.85f, by = bob;
    const float FW = 600.0f;
    v3d_new_obj();

    /* Solid occluders: lower console, twin handlebar pods, forward nose & upper visor brow */
    float low_x[6] = { cx - 1080, cx + 1080, cx + 820, cx + 440, cx - 440, cx - 820 };
    float low_y[6] = { by - 40, by - 40, by + 560, by + 760, by + 760, by + 560 };
    v3d_occlude_screen(low_x, low_y, 6, 500.0f);
    float n_x[4] = { cx - 230, cx + 230, cx + 115 + steer * 45, cx - 115 + steer * 45 };
    float n_y[4] = { by + 760, by + 760, by + 1420, by + 1420 };
    v3d_occlude_screen(n_x, n_y, 4, 500.0f);
    /* Upper Scout Trooper helmet visor brow occluder */
    float br_x[6] = { 0, 4095, 4095, 3420, 675, 0 };
    float br_y[6] = { 3545, 3545, 3140, 3360, 3360, 3140 };
    v3d_occlude_screen(br_x, br_y, 6, 500.0f);

    /* Scout Trooper helmet visor rim & green terrain-following HUD ticks */
    v3d_line_screen(0, 3140, 675, 3360, FW, 155, 175, 195, 0.95f);
    v3d_line_screen(675, 3360, 3420, 3360, FW, 155, 175, 195, 0.95f);
    v3d_line_screen(3420, 3360, 4095, 3140, FW, 155, 175, 195, 0.95f);
    for (int k = -4; k <= 4; k++) {
        float tx = SCR_CX + k * 240.0f - steer * 110.0f;
        float th = (k == 0) ? 70.0f : 38.0f;
        v3d_line_screen(tx, 3320, tx, 3320 - th, FW, 60, 240, 120, 0.85f);
    }
    /* Side visor altitude / speed bracket ticks */
    for (int s = -1; s <= 1; s += 2) {
        float vx = SCR_CX + s * 1760.0f;
        v3d_line_screen(vx, 1450, vx, 2750, FW, 60, 215, 255, 0.45f);
        for (int k = 0; k < 5; k++) {
            float ty = 1580.0f + k * 260.0f + fmodf(t * 180.0f, 260.0f) * 0.35f;
            v3d_line_screen(vx, ty, vx - s * 75.0f, ty, FW, 60, 240, 120, 0.70f);
        }
    }

    /* Forward steering outrigger arms & angled twin steering vanes */
    for (int s = -1; s <= 1; s += 2) {
        float lean = steer * 70.0f * s;
        float x0 = cx + s * 220.0f, y0 = by + 760.0f;
        float x1 = cx + s * 120.0f + steer * 45.0f, y1 = by + 1410.0f;
        v3d_line_screen(x0, y0, x1, y1, FW, 235, 155, 70, 1.0f);
        v3d_line_screen(x0 - s * 45, y0, x1 - s * 18, y1, FW, 165, 180, 200, 0.9f);
        /* Forward steering vanes */
        v3d_line_screen(x1, y1, x1 + s * 145, y1 + 145 + lean, FW, 255, 65, 45, 1.0f);
        v3d_line_screen(x1 + s * 145, y1 + 145 + lean, x1 + s * 175, y1 + 50 + lean, FW, 255, 65, 45, 1.0f);
        v3d_line_screen(x1 + s * 175, y1 + 50 + lean, x1 + s * 35, y1 - 55, FW, 255, 65, 45, 1.0f);
        v3d_line_screen(x1 + s * 35, y1 - 55, x1, y1, FW, 255, 65, 45, 1.0f);
    }
    v3d_line_screen(cx - 125 + steer * 45, by + 1410, cx + 125 + steer * 45, by + 1410, FW, 165, 180, 200, 0.9f);

    /* Central 74-Z Tactical Instrument Console (turbine heat, boost, comlink jammer) */
    v3d_line_screen(cx - 440, by + 760, cx + 440, by + 760, FW, 235, 155, 70, 1.0f);
    v3d_line_screen(cx - 440, by + 760, cx - 560, by + 260, FW, 235, 155, 70, 1.0f);
    v3d_line_screen(cx + 440, by + 760, cx + 560, by + 260, FW, 235, 155, 70, 1.0f);
    v3d_line_screen(cx - 560, by + 260, cx + 560, by + 260, FW, 235, 155, 70, 1.0f);
    /* Console inner telemetry display + live turbine bar */
    v3d_line_screen(cx - 320, by + 660, cx + 320, by + 660, FW, 65, 140, 255, 1.0f);
    v3d_line_screen(cx + 320, by + 660, cx + 360, by + 360, FW, 65, 140, 255, 1.0f);
    v3d_line_screen(cx + 360, by + 360, cx - 360, by + 360, FW, 65, 140, 255, 1.0f);
    v3d_line_screen(cx - 360, by + 360, cx - 320, by + 660, FW, 65, 140, 255, 1.0f);
    for (int k = 0; k < 6; k++) {
        float bx = cx - 250.0f + k * 100.0f;
        int lit = ((int)(t * 8.0f) + k) % 4 != 0;
        v3d_line_screen(bx, by + 430, bx, by + 585, FW,
                        k >= 4 ? 255 : (lit ? 65 : 40),
                        k >= 4 ? (lit ? 220 : 60) : (lit ? 245 : 100),
                        k >= 4 ? 45 : 90, 1.0f);
    }

    /* Angular Twin Industrial Handlebar Grips & Knuckle Hand-Guards (shift with steer!) */
    for (int s = -1; s <= 1; s += 2) {
        float sy_t = by + 520.0f - steer * 85.0f * s;
        float gx0 = cx + s * 465.0f, gx1 = cx + s * 1080.0f;
        /* Handlebar grip tube */
        v3d_line_screen(gx0, by + 540, gx1, sy_t, FW, 180, 195, 215, 1.0f);
        v3d_line_screen(gx0, by + 440, gx1, sy_t - 95, FW, 180, 195, 215, 1.0f);
        v3d_line_screen(gx1, sy_t, gx1, sy_t - 95, FW, 255, 65, 45, 1.0f);
        /* Armored wrist/knuckle hand-guard cowling */
        v3d_line_screen(gx0 + s * 40, by + 625, gx1 - s * 30, sy_t + 95, FW, 255, 65, 45, 1.0f);
        v3d_line_screen(gx1 - s * 30, sy_t + 95, gx1 + s * 55, sy_t - 10, FW, 255, 65, 45, 1.0f);
        v3d_line_screen(gx1 + s * 55, sy_t - 10, gx0 + s * 40, by + 350, FW, 65, 115, 255, 0.95f);
        /* Grip knurl rings */
        for (int k = 1; k <= 3; k++) {
            float u = k / 4.0f;
            float rx = gx0 + (gx1 - gx0) * u;
            float ry = (by + 540) + (sy_t - (by + 540)) * u;
            v3d_line_screen(rx, ry, rx, ry - 95, FW, 75, 225, 255, 0.85f);
        }
    }
    v3d_no_obj();
}

/* 2D helpers for the ship views: lines and solid polygons in screen space,
 * swayed and banked about (cx, cy). */
static void fline(float cx, float cy, float cr, float sr,
                  float x0, float y0, float x1, float y1, int r, int g, int b)
{
    float ax = cx + (x0 * cr - y0 * sr);
    float ay = cy + (x0 * sr + y0 * cr);
    float bx = cx + (x1 * cr - y1 * sr);
    float by = cy + (x1 * sr + y1 * cr);
    v3d_line_screen(ax, ay, bx, by, 600.0f, r, g, b, 1.0f);
}

static void fpoly(float cx, float cy, float cr, float sr, const float (*pts)[2], int n)
{
    float xs[8], ys[8];
    for (int i = 0; i < n; i++) {
        xs[i] = cx + (pts[i][0] * cr - pts[i][1] * sr);
        ys[i] = cy + (pts[i][0] * sr + pts[i][1] * cr);
    }
    v3d_occlude_screen(xs, ys, n, 500.0f);
}

/* The Millennium Falcon's mandibles ahead, as in Atari's The Empire Strikes
 * Back (1985): its own two vector ROM pictures (esb_rom.h, 34A4 and 34FA,
 * blue and red), placed as the game places them (a move down 608 at its
 * normal scale, a quarter), on its screen of 255 x 303 units; plus some
 * detail of our own in the same lines and colors: ribs across the blue
 * panel, a plating seam along the red hull, the tips' front faces, a raised
 * box on each panel, vents and a second edge on the bow deck. Solid against
 * what lies behind; it sways with the sight. */
#define FV_KX (4096.0f / 255.0f)
#define FV_KY (4096.0f / 303.0f)
#define FV_SC (255.0f / 256.0f / 4.0f)      /* VGSCAL */

static void fv_seg(float cx, float cy, float cr, float sr, float x0, float y0, float x1, float y1, int c, float k)
{
    int r = c == 4 ? 255 : 60, g = c == 4 ? 45 : 100, b = c == 4 ? 45 : 255;
    float ox = 0.0f, oy = -608.0f - 15.0f;   /* the entry's move down, and the caller's */
    float ax = (x0 + ox) * FV_SC * FV_KX, ay = ((y0 + oy) * FV_SC + 153.0f) * FV_KY;
    float bx = (x1 + ox) * FV_SC * FV_KX, by = ((y1 + oy) * FV_SC + 153.0f) * FV_KY;
    fline(cx, cy, cr, sr, ax, ay, bx, by, (int)(r * k), (int)(g * k), (int)(b * k));
}

static void fv_solid(float cx, float cy, float cr, float sr, const float (*w)[2], int n)
{
    float q[8][2];
    for (int i = 0; i < n; i++) {
        q[i][0] = w[i][0] * FV_SC * FV_KX;
        q[i][1] = ((w[i][1] - 623.0f) * FV_SC + 153.0f) * FV_KY;
    }
    fpoly(cx, cy, cr, sr, (const float (*)[2])q, n);
}

void draw_falcon_view(vp_dvg *d, float sway_x, float sway_y, float bank_rad)
{
    (void)d;
    float cx = SCR_CX + sway_x, cy = sway_y;
    float cr = cosf(bank_rad), sr = sinf(bank_rad);
    v3d_new_obj();

    /* solid: both mandibles and the deck between them (VG units, before the move) */
    for (int s = -1; s <= 1; s += 2) {
        /* along the ROM's inner edge (125,0)-(100,75)-(100,150): a straight
         * (150,0)-(100,150) left a sliver open at both tips (owner, 2026-12-07) */
        const float m[6][2] = { { s * 125.0f, 0.0f }, { s * 100.0f, 75.0f }, { s * 100.0f, 150.0f },
                                { s * 125.0f, 187.0f }, { s * 250.0f, 187.0f }, { s * 650.0f, -262.0f } };
        fv_solid(cx, cy, cr, sr, m, 6);
        const float m2[4][2] = { { s * 150.0f, 0.0f }, { s * 650.0f, -262.0f }, { s * 300.0f, -400.0f },
                                 { s * 150.0f, -400.0f } };
        fv_solid(cx, cy, cr, sr, m2, 4);
    }
    const float deck[4][2] = { { -150.0f, 0.0f }, { 150.0f, 0.0f }, { 150.0f, -400.0f }, { -150.0f, -400.0f } };
    fv_solid(cx, cy, cr, sr, deck, 4);

    /* the ROM's own lines */
    for (int i = 0; i < ESB_MAND_LEFT_N; i++) {
        const short *q = esb_mand_left[i];
        fv_seg(cx, cy, cr, sr, q[0], q[1], q[2], q[3], q[4], 1.0f);
    }
    for (int i = 0; i < ESB_MAND_RIGHT_N; i++) {
        const short *q = esb_mand_right[i];
        fv_seg(cx, cy, cr, sr, q[0], q[1], q[2], q[3], q[4], 1.0f);
    }

    /* more detail, mirrored for both sides */
    for (int s = -1; s <= 1; s += 2) {
        /* ribs across the blue panel, between its two long lines */
        for (int k = 1; k <= 4; k++) {
            float u = k / 5.0f;
            float ax = -175.0f + (-450.0f + 175.0f) * u, ay = 150.0f + (-262.0f - 150.0f) * u;
            float bx = -225.0f + (-475.0f + 225.0f) * u, by = 150.0f + (-112.0f - 150.0f) * u;
            fv_seg(cx, cy, cr, sr, s * ax, ay, s * bx, by, 1, 0.75f);
        }
        /* a plating seam along the red outer hull */
        fv_seg(cx, cy, cr, sr, s * -268.0f, 168.0f, s * -620.0f, -224.0f, 4, 0.6f);
        /* the tip's front face */
        fv_seg(cx, cy, cr, sr, s * -132.0f, 172.0f, s * -240.0f, 172.0f, 4, 0.75f);
        fv_seg(cx, cy, cr, sr, s * -240.0f, 172.0f, s * -250.0f, 187.0f, 4, 0.75f);
        /* a raised box on the panel */
        fv_seg(cx, cy, cr, sr, s * -330.0f, -20.0f, s * -380.0f, -20.0f, 1, 0.9f);
        fv_seg(cx, cy, cr, sr, s * -380.0f, -20.0f, s * -410.0f, -60.0f, 1, 0.9f);
        fv_seg(cx, cy, cr, sr, s * -410.0f, -60.0f, s * -360.0f, -60.0f, 1, 0.9f);
        fv_seg(cx, cy, cr, sr, s * -360.0f, -60.0f, s * -330.0f, -20.0f, 1, 0.9f);
        /* the conduit inside the red inner edge */
        fv_seg(cx, cy, cr, sr, s * -112.0f, 140.0f, s * -165.0f, -10.0f, 4, 0.55f);
    }
    /* the bow deck: a second edge and vents */
    fv_seg(cx, cy, cr, sr, -135.0f, -40.0f, 135.0f, -40.0f, 1, 0.7f);
    for (int k = -3; k <= 3; k++) {
        float x = k * 18.0f;
        fv_seg(cx, cy, cr, sr, x - 4.0f, -55.0f, x - 8.0f, -90.0f, 1, 0.6f);
    }
    v3d_no_obj();
}

/* Movie-referenced ROTJ Millennium Falcon Interior Cockpit:
 * Iconic B-29-inspired conical spiderweb canopy struts radiating from an
 * upper canopy hub, cylindrical hull walls, T-shaped central flight console
 * with Atari vector status banks, and forward mandible tips peeking below! */
void draw_falcon_cockpit(vp_dvg *d, float sway_x, float sway_y, float bank_rad, float t)
{
    (void)d;
    float cx = SCR_CX + sway_x * 0.55f, cy = sway_y * 0.55f;
    float cr = cosf(bank_rad * 0.35f), sr = sinf(bank_rad * 0.35f);
    v3d_new_obj();

    /* Solid foreground occluders: lower curved flight console + outer tube corners */
    static const float cons_poly[6][2] = {
        { -2250, -350 }, { 2250, -350 }, { 2250, 520 },
        {  1250,  760 }, { -1250, 760 }, { -2250, 520 }
    };
    fpoly(cx, cy, cr, sr, cons_poly, 6);
    static const float tl_poly[4][2] = { { -2250, 2650 }, { -1450, 3580 }, { -2250, 3580 }, { -2250, 2650 } };
    static const float tr_poly[4][2] = { {  2250, 2650 }, {  2250, 3580 }, {  1450, 3580 }, {  2250, 2650 } };
    fpoly(cx, cy, cr, sr, tl_poly, 3);
    fpoly(cx, cy, cr, sr, tr_poly, 3);

    /* Forward mandible tips peeking subtly beyond lower side glass panes */
    for (int s = -1; s <= 1; s += 2) {
        fline(cx, cy, cr, sr, s * 1180, 740, s * 860, 1020, 200, 205, 215);   /* hull grey, as the film */
        fline(cx, cy, cr, sr, s * 860, 1020, s * 560, 1020, 200, 205, 215);
        fline(cx, cy, cr, sr, s * 560, 1020, s * 490,  755, 200, 205, 215);
        fline(cx, cy, cr, sr, s * 1020, 750, s * 810,  940, 120, 130, 145);
        fline(cx, cy, cr, sr, s * 810,  940, s * 620,  940, 120, 130, 145);
    }

    /* Iconic Conical Spiderweb Canopy Window Frame!
     * Upper hub sits high (y = 2940) so central aiming zone (y = 1150..2550) stays wide open! */
    const float hx = 0.0f, hy = 2940.0f, hr_x = 460.0f, hr_y = 260.0f;
    const int NS = 10;
    /* Inner upper canopy ring (thick double Atari grey-blue frame) */
    for (int i = 0; i < NS; i++) {
        float a0 = 6.2831853f * i / NS, a1 = 6.2831853f * (i + 1) / NS;
        fline(cx, cy, cr, sr, hx + hr_x * cosf(a0), hy + hr_y * sinf(a0),
                              hx + hr_x * cosf(a1), hy + hr_y * sinf(a1), 175, 195, 220);
        fline(cx, cy, cr, sr, hx + (hr_x - 35) * cosf(a0), hy + (hr_y - 24) * sinf(a0),
                              hx + (hr_x - 35) * cosf(a1), hy + (hr_y - 24) * sinf(a1), 85, 130, 215);
    }
    /* Outer cylindrical cockpit arch + radial bomber struts (all meet arch or dash cleanly!) */
    static const float strut_end[8][4] = {
        { -445, 2860, -1935, 2220 }, /* upper-left flank -> arch */
        { -390, 2750, -1985, 1650 }, /* mid-left flank -> arch */
        { -360, 2710, -1240,  755 }, /* center-left main framing strut -> dash */
        {  360, 2710,  1240,  755 }, /* center-right main framing strut -> dash */
        {  390, 2750,  1985, 1650 }, /* mid-right flank -> arch */
        {  445, 2860,  1935, 2220 }, /* upper-right flank -> arch */
        {  410, 3085,  1540, 3090 }, /* upper-right skylight -> arch */
        { -410, 3085, -1540, 3090 }  /* upper-left skylight -> arch */
    };
    for (int i = 0; i < 8; i++) {
        float ix = strut_end[i][0], iy = strut_end[i][1];
        float ox = strut_end[i][2], oy = strut_end[i][3];
        fline(cx, cy, cr, sr, ix, iy, ox, oy, 175, 195, 220);
        fline(cx, cy, cr, sr, ix + 18, iy, ox + 22, oy, 75, 120, 200);
    }
    /* Outer tubular cockpit arch across upper corners & side bulkheads */
    fline(cx, cy, cr, sr, -2060, 1480, -1840, 2650, 175, 195, 220);
    fline(cx, cy, cr, sr, -1840, 2650, -1240, 3490, 175, 195, 220);
    fline(cx, cy, cr, sr,  2060, 1480,  1840, 2650, 175, 195, 220);
    fline(cx, cy, cr, sr,  1840, 2650,  1240, 3490, 175, 195, 220);

    /* Lower Curved Dash & Iconic T-Shaped Central Flight Console */
    fline(cx, cy, cr, sr, -2100, 520, -1250, 760, 175, 195, 220);
    fline(cx, cy, cr, sr, -1250, 760,  1250, 760, 175, 195, 220);
    fline(cx, cy, cr, sr,  1250, 760,  2100, 520, 175, 195, 220);
    /* Pinstriped inner console bays (pilot left, central T-console, co-pilot right) */
    fline(cx, cy, cr, sr, -1250, 760, -1480, -80, 65, 120, 255);
    fline(cx, cy, cr, sr,  1250, 760,  1480, -80, 65, 120, 255);
    fline(cx, cy, cr, sr,  -460, 760,  -560, -80, 65, 120, 255);
    fline(cx, cy, cr, sr,   460, 760,   560, -80, 65, 120, 255);
    fline(cx, cy, cr, sr, -1350, 420,  1350, 420, 65, 120, 255);
    /* Central T-console glowing nav/shield screen + blinking indicator pips */
    fline(cx, cy, cr, sr, -340, 680,  340, 680, 70, 230, 255);
    fline(cx, cy, cr, sr,  340, 680,  390, 465, 70, 230, 255);
    fline(cx, cy, cr, sr,  390, 465, -390, 465, 70, 230, 255);
    fline(cx, cy, cr, sr, -390, 465, -340, 680, 70, 230, 255);
    /* Twin hyperdrive / sublight throttle levers on central T-console */
    for (int k = -1; k <= 1; k += 2) {
        fline(cx, cy, cr, sr, k * 140, 240, k * 125, 420, 255, 225, 65);
        fline(cx, cy, cr, sr, k * 165, 420, k *  85, 420, 255, 75, 45);
    }
    /* Blinking backlit acrylic cockpit status buttons (ROTJ/ESB style) */
    for (int k = 0; k < 5; k++) {
        int on = ((int)(t * 5.0f) + k * 2) % 3 != 0;
        float bx = -1080.0f + k * 135.0f;
        fline(cx, cy, cr, sr, bx, 550, bx + 75, 550, on ? 255 : 90, on ? 75 : 35, 45);
        fline(cx, cy, cr, sr, -bx - 75, 550, -bx, 550, 60, on ? 250 : 100, on ? 95 : 50);
    }
    v3d_no_obj();
}

/* Movie-referenced ROTJ AT-ST Walker Interior Cockpit (Chewbacca hijacked AT-ST!):
 * Iconic cramped armored cab with twin angled tank-slot viewport brows,
 * circular overhead escape hatch rim, side armor cheeks, central Imperial
 * gunnery targeting display, and twin articulated control yokes! */
void draw_walker_cockpit_interior(vp_dvg *d, float sway, float bob, float aimx, float aimy, float t)
{
    (void)d;
    float s = sway, by = bob;
    const float FW = 600.0f;
    v3d_new_obj();

    /* Solid foreground occluders: armored brow visor, side armor cheeks & lower gun console */
    float top_x[8] = { 0, 4095, 4095, 3650 + s, 2170 + s, 2048 + s, 1926 + s, 445 + s };
    float top_y[8] = { 3545, 3545, 2750, 3150 + by, 3120 + by, 2740 + by, 3120 + by, 3150 + by };
    v3d_occlude_screen(top_x, top_y, 8, 500.0f);
    /* (from the top edge: the brow's slanted end left a gap over the left
     * cheek, the forest showed through it, owner 2026-12-15) */
    float lf_x[4] = { 0, 445 + s, 580 + s, 0 }, lf_y[4] = { 3545, 3150 + by, 860 + by, 860 };
    float rf_x[4] = { 3650 + s, 4095, 4095, 3515 + s }, rf_y[4] = { 3150 + by, 3150, 860, 860 + by };
    v3d_occlude_screen(lf_x, lf_y, 4, 500.0f);
    v3d_occlude_screen(rf_x, rf_y, 4, 500.0f);
    float bt_x[4] = { 0, 4095, 3515 + s, 580 + s }, bt_y[4] = { 0, 0, 860 + by, 860 + by };
    v3d_occlude_screen(bt_x, bt_y, 4, 500.0f);
    /* the corners between the console's slanted sides and the cheeks' bottom
     * edge (y 860): open before, the scene showed through them (owner, 2026-12-13) */
    float cl_x[3] = { 0, 580 + s, 0 }, cl_y[3] = { 0, 860 + by, 860 };
    float cr_x[3] = { 4095, 4095, 3515 + s }, cr_y[3] = { 0, 860, 860 + by };
    v3d_occlude_screen(cl_x, cl_y, 3, 500.0f);
    v3d_occlude_screen(cr_x, cr_y, 3, 500.0f);

    /* Iconic AT-ST Twin Angled Armored Tank-Slot Viewport Frame */
    v3d_line_screen(445 + s, 3150 + by, 1926 + s, 3120 + by, FW, 185, 195, 210, 1.0f);
    v3d_line_screen(1926 + s, 3120 + by, 2048 + s, 2740 + by, FW, 185, 195, 210, 1.0f);
    v3d_line_screen(2048 + s, 2740 + by, 2170 + s, 3120 + by, FW, 185, 195, 210, 1.0f);
    v3d_line_screen(2170 + s, 3120 + by, 3650 + s, 3150 + by, FW, 185, 195, 210, 1.0f);
    /* Thick double-bevel shutter lips */
    v3d_line_screen(540 + s, 3040 + by, 1855 + s, 3015 + by, FW, 90, 120, 165, 0.9f);
    v3d_line_screen(2240 + s, 3015 + by, 3555 + s, 3040 + by, FW, 90, 120, 165, 0.9f);
    /* Side armored bulkhead pillars & window sills */
    v3d_line_screen(445 + s, 3150 + by, 580 + s, 860 + by, FW, 185, 195, 210, 1.0f);
    v3d_line_screen(3650 + s, 3150 + by, 3515 + s, 860 + by, FW, 185, 195, 210, 1.0f);
    v3d_line_screen(580 + s, 860 + by, 3515 + s, 860 + by, FW, 185, 195, 210, 1.0f);
    /* Side steel bulkhead rib greebles */
    for (int k = 0; k < 3; k++) {
        float y = 1320 + k * 560 + by;
        v3d_line_screen(0, y, 540 + s - k * 35, y, FW, 75, 110, 175, 0.75f);
        v3d_line_screen(4095, y, 3555 + s + k * 35, y, FW, 75, 110, 175, 0.75f);
    }
    /* Overhead circular Chewbacca Crew Hatch rim peeking across upper brow */
    for (int i = 0; i < 8; i++) {
        float a0 = 3.14159f + 3.14159f * i / 8.0f;
        float a1 = 3.14159f + 3.14159f * (i + 1) / 8.0f;
        v3d_line_screen(2048 + s + 520 * cosf(a0), 3520 + by + 230 * sinf(a0),
                        2048 + s + 520 * cosf(a1), 3520 + by + 230 * sinf(a1), FW, 110, 140, 185, 0.85f);
    }

    /* Lower Imperial Gunnery Console + Central Red/Green Targeting Scope */
    v3d_line_screen(580 + s, 860 + by, 760 + s, 0, FW, 75, 115, 255, 0.95f);
    v3d_line_screen(3515 + s, 860 + by, 3335 + s, 0, FW, 75, 115, 255, 0.95f);
    v3d_line_screen(1480 + s, 820 + by, 2615 + s, 820 + by, FW, 75, 225, 255, 0.95f);
    v3d_line_screen(2615 + s, 820 + by, 2710 + s, 260 + by, FW, 75, 225, 255, 0.95f);
    v3d_line_screen(2710 + s, 260 + by, 1385 + s, 260 + by, FW, 75, 225, 255, 0.95f);
    v3d_line_screen(1385 + s, 260 + by, 1480 + s, 820 + by, FW, 75, 225, 255, 0.95f);
    /* Glowing red/green Imperial gunnery rangefinder reticle inside lower scope */
    float tx = 2048 + s + aimx * 260.0f, ty = 540 + by + aimy * 140.0f;
    v3d_line_screen(1540 + s, ty, 2555 + s, ty, FW, 255, 65, 45, 0.8f);
    v3d_line_screen(tx, 310 + by, tx, 770 + by, FW, 255, 65, 45, 0.8f);
    v3d_line_screen(tx - 65, ty - 55, tx + 65, ty + 55, FW, 75, 255, 95, 0.95f);
    v3d_line_screen(tx - 65, ty + 55, tx + 65, ty - 55, FW, 75, 255, 95, 0.95f);

    /* Twin Articulated AT-ST Gunner Control Yoke Handles (left & right!) */
    for (int side = -1; side <= 1; side += 2) {
        float bx = 2048 + s + side * 980.0f;
        float hx = bx + aimx * 95.0f, hy = 580 + by + aimy * 75.0f;
        v3d_line_screen(bx, 180 + by, hx, hy, FW, 185, 200, 220, 1.0f);
        v3d_line_screen(hx - 45, hy + 160, hx + 45, hy + 160, FW, 255, 70, 45, 1.0f);
        v3d_line_screen(hx + 45, hy + 160, hx + 45, hy - 70, FW, 255, 70, 45, 1.0f);
        v3d_line_screen(hx + 45, hy - 70, hx - 45, hy - 70, FW, 255, 70, 45, 1.0f);
        v3d_line_screen(hx - 45, hy - 70, hx - 45, hy + 160, FW, 255, 70, 45, 1.0f);
        /* Blinking weapon-ready pip on console flank */
        int on = ((int)(t * 6.0f) + (side > 0)) & 1;
        v3d_line_screen(bx - side * 190, 690 + by, bx - side * 120, 690 + by, FW,
                        255, on ? 235 : 70, 45, 1.0f);
    }
    v3d_no_obj();
}

/* ---- 2D Vector Polygon Helper --------------------------------------------- */

static void draw_poly2(vp_dvg *d, float cx, float cy, float sx, float sy,
                       const float (*pts)[2], int n)
{
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        line2(d, cx + pts[i][0] * sx, cy + pts[i][1] * sy,
                 cx + pts[j][0] * sx, cy + pts[j][1] * sy);
    }
}

/* ---- Authentic 1983 RETURN OF THE JEDI Vector Logo ------------------------
 * Classic high-contrast Roman serif stacked lockup from the original 1983
 * Return of the Jedi theatrical poster / Atari marquee (Return_of_the_jedi_logo.png):
 *   - Top row:    RETURN  (wide tracked bold Roman serif capitals, curved R leg)
 *   - Middle row: OF THE  (smaller centered Roman serif capitals, no fake bars)
 *   - Bottom row: J E D I (monumental bold Roman serif capitals with the
 *                          signature plunging curved J descender & ball terminal,
 *                          flared beak serifs on E, smooth sweeping D bowl,
 *                          concave-bracketed I serifs; no outer cyan box).
 * Path commands use smooth cubic Beziers for crisp serif brackets & bowls. */

typedef struct {
    vp_dvg *d;
    float cx, cy, sx, sy;
    float px, py, mx, my;
    int   open;
} rj_pen;

static void rj_move(rj_pen *p, float x, float y)
{
    p->px = p->mx = x;
    p->py = p->my = y;
    p->open = 1;
}

static void rj_line(rj_pen *p, float x, float y)
{
    line2(p->d, p->cx + p->px * p->sx, p->cy + p->py * p->sy,
                p->cx + x * p->sx,     p->cy + y * p->sy);
    p->px = x;
    p->py = y;
}

static void rj_cubic(rj_pen *p, float x1, float y1, float x2, float y2,
                     float x3, float y3, int segs)
{
    float x0 = p->px, y0 = p->py;
    for (int i = 1; i <= segs; i++) {
        float t = (float)i / (float)segs;
        float u = 1.0f - t;
        float x = u*u*u*x0 + 3.0f*u*u*t*x1 + 3.0f*u*t*t*x2 + t*t*t*x3;
        float y = u*u*u*y0 + 3.0f*u*u*t*y1 + 3.0f*u*t*t*y2 + t*t*t*y3;
        rj_line(p, x, y);
    }
}

static void rj_close(rj_pen *p)
{
    if (p->open) rj_line(p, p->mx, p->my);
    p->open = 0;
}

/* Helper: draw a classic Roman serif uppercase letter inside box [x0..x0+w, y0..y0+h]
 * with thick vertical stems (sw = stem width) and thin horizontals (tw = thin width). */
static void rj_serif_E(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.52f; /* left serif overhang */
    float bx = x + s;     /* main stem left */
    float rx = x + w;     /* right arm extent */
    float my = y + h * 0.50f;
    float mx = x + w * 0.80f;
    /* Outer silhouette counter-clockwise starting bottom-left serif */
    rj_move(p, x, y);
    rj_line(p, rx, y);
    /* Bottom-right flared angled Roman beak serif */
    rj_line(p, rx + sw * 0.14f, y + h * 0.25f);
    rj_line(p, rx - sw * 0.08f, y + h * 0.25f);
    rj_cubic(p, rx - sw * 0.26f, y + tw * 1.35f, rx - sw * 0.48f, y + tw, bx + sw + sw * 0.35f, y + tw, 5);
    rj_line(p, bx + sw, y + tw);
    /* Up to middle bar bottom */
    rj_line(p, bx + sw, my - tw * 0.55f);
    rj_line(p, mx - sw * 0.30f, my - tw * 0.55f);
    /* Middle bar flared double-sided vertical serif */
    rj_cubic(p, mx - sw * 0.06f, my - tw * 0.65f, mx, my - tw * 1.15f, mx + sw * 0.06f, my - h * 0.11f, 3);
    rj_line(p, mx + sw * 0.20f, my - h * 0.11f);
    rj_line(p, mx + sw * 0.20f, my + h * 0.12f);
    rj_line(p, mx + sw * 0.06f, my + h * 0.12f);
    rj_cubic(p, mx, my + tw * 1.15f, mx - sw * 0.06f, my + tw * 0.65f, mx - sw * 0.30f, my + tw * 0.55f, 3);
    rj_line(p, bx + sw, my + tw * 0.55f);
    /* Up to top bar underside */
    rj_line(p, bx + sw, y + h - tw);
    rj_line(p, rx - sw * 0.42f, y + h - tw);
    /* Top-right flared angled Roman beak serif */
    rj_cubic(p, rx - sw * 0.18f, y + h - tw, rx - sw * 0.10f, y + h - tw * 1.6f, rx - sw * 0.06f, y + h - h * 0.23f, 4);
    rj_line(p, rx + sw * 0.08f, y + h - h * 0.23f);
    rj_line(p, rx - sw * 0.04f, y + h);
    /* Top-left bracketed serif */
    rj_line(p, x, y + h);
    rj_line(p, x, y + h - tw * 0.72f);
    rj_cubic(p, bx - s * 0.20f, y + h - tw * 0.76f, bx, y + h - tw * 1.15f, bx, y + h - tw * 1.75f, 3);
    /* Down left stem to bottom-left bracketed serif */
    rj_line(p, bx, y + tw * 1.75f);
    rj_cubic(p, bx, y + tw * 1.15f, bx - s * 0.20f, y + tw * 0.76f, x, y + tw * 0.72f, 3);
    rj_close(p);
}

static void rj_serif_F(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.52f, bx = x + s, rx = x + w;
    float my = y + h * 0.50f, mx = x + w * 0.80f;
    rj_move(p, x, y);
    rj_line(p, bx + sw + s, y);
    rj_line(p, bx + sw + s, y + tw * 0.72f);
    rj_cubic(p, bx + sw + s * 0.20f, y + tw * 0.78f, bx + sw, y + tw * 1.15f, bx + sw, y + tw * 1.75f, 3);
    rj_line(p, bx + sw, my - tw * 0.55f);
    rj_line(p, mx - sw * 0.30f, my - tw * 0.55f);
    rj_cubic(p, mx - sw * 0.06f, my - tw * 0.65f, mx, my - tw * 1.10f, mx + sw * 0.06f, my - h * 0.11f, 3);
    rj_line(p, mx + sw * 0.20f, my - h * 0.11f);
    rj_line(p, mx + sw * 0.20f, my + h * 0.12f);
    rj_line(p, mx + sw * 0.06f, my + h * 0.12f);
    rj_cubic(p, mx, my + tw * 1.10f, mx - sw * 0.06f, my + tw * 0.65f, mx - sw * 0.30f, my + tw * 0.55f, 3);
    rj_line(p, bx + sw, my + tw * 0.55f);
    rj_line(p, bx + sw, y + h - tw);
    rj_line(p, rx - sw * 0.42f, y + h - tw);
    rj_cubic(p, rx - sw * 0.18f, y + h - tw, rx - sw * 0.10f, y + h - tw * 1.6f, rx - sw * 0.06f, y + h - h * 0.24f, 4);
    rj_line(p, rx + sw * 0.08f, y + h - h * 0.24f);
    rj_line(p, rx - sw * 0.04f, y + h);
    rj_line(p, x, y + h);
    rj_line(p, x, y + h - tw * 0.72f);
    rj_cubic(p, bx - s * 0.20f, y + h - tw * 0.78f, bx, y + h - tw * 1.15f, bx, y + h - tw * 1.75f, 3);
    rj_line(p, bx, y + tw * 1.75f);
    rj_cubic(p, bx, y + tw * 1.15f, bx - s * 0.20f, y + tw * 0.78f, x, y + tw * 0.72f, 3);
    rj_close(p);
}

static void rj_serif_T(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float cx = x + w * 0.5f, hs = sw * 0.5f, fs = sw * 0.62f;
    rj_move(p, cx - hs - fs, y);
    rj_line(p, cx + hs + fs, y);
    rj_line(p, cx + hs + fs, y + tw * 0.72f);
    rj_cubic(p, cx + hs + fs * 0.20f, y + tw * 0.80f, cx + hs, y + tw * 1.25f, cx + hs, y + tw * 1.85f, 3);
    rj_line(p, cx + hs, y + h - tw);
    rj_line(p, x + w - sw * 0.42f, y + h - tw);
    rj_cubic(p, x + w - sw * 0.16f, y + h - tw, x + w - sw * 0.08f, y + h - tw * 1.65f, x + w - sw * 0.04f, y + h - h * 0.24f, 4);
    rj_line(p, x + w + sw * 0.10f, y + h - h * 0.24f);
    rj_line(p, x + w, y + h);
    rj_line(p, x, y + h);
    rj_line(p, x - sw * 0.10f, y + h - h * 0.24f);
    rj_line(p, x + sw * 0.04f, y + h - h * 0.24f);
    rj_cubic(p, x + sw * 0.08f, y + h - tw * 1.65f, x + sw * 0.16f, y + h - tw, x + sw * 0.42f, y + h - tw, 4);
    rj_line(p, cx - hs, y + h - tw);
    rj_line(p, cx - hs, y + tw * 1.85f);
    rj_cubic(p, cx - hs, y + tw * 1.25f, cx - hs - fs * 0.20f, y + tw * 0.80f, cx - hs - fs, y + tw * 0.72f, 3);
    rj_close(p);
}

static void rj_serif_R(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.50f, bx = x + s;
    float midy = y + h * 0.48f;
    float bowl_r = x + w * 0.86f;
    /* Outer contour */
    rj_move(p, x, y);
    rj_line(p, bx + sw + s, y);
    rj_line(p, bx + sw + s, y + tw * 0.72f);
    rj_cubic(p, bx + sw + s * 0.18f, y + tw * 0.78f, bx + sw, y + tw * 1.15f, bx + sw, y + tw * 1.75f, 3);
    rj_line(p, bx + sw, midy - tw * 0.20f);
    rj_line(p, bx + sw + sw * 0.25f, midy - tw * 0.20f);
    /* Sweeping curved Roman R tail leg flaring gracefully into a sharp serif toe! */
    rj_cubic(p, x + w * 0.66f, y + h * 0.28f, x + w * 0.72f, y + h * 0.07f, x + w * 0.82f, y, 6);
    rj_line(p, x + w * 1.04f, y);
    rj_line(p, x + w * 1.04f, y + tw * 0.68f);
    rj_cubic(p, x + w * 0.94f, y + tw * 0.85f, x + w * 0.86f, y + h * 0.24f, x + w * 0.70f, midy + tw * 0.12f, 6);
    /* Upper curved Roman bowl */
    rj_cubic(p, bowl_r + sw * 0.22f, midy + h * 0.06f, bowl_r + sw * 0.22f, y + h - h * 0.06f, bx + sw + (bowl_r - bx - sw) * 0.52f, y + h, 8);
    rj_line(p, x, y + h);
    rj_line(p, x, y + h - tw * 0.72f);
    rj_cubic(p, bx - s * 0.20f, y + h - tw * 0.78f, bx, y + h - tw * 1.15f, bx, y + h - tw * 1.75f, 3);
    rj_line(p, bx, y + tw * 1.75f);
    rj_cubic(p, bx, y + tw * 1.15f, bx - s * 0.20f, y + tw * 0.78f, x, y + tw * 0.72f, 3);
    rj_close(p);
    /* Inner counter of R bowl */
    float ix = bx + sw, iy0 = midy + tw * 0.55f, iy1 = y + h - tw * 0.95f;
    float ir = bowl_r - sw * 0.80f;
    rj_move(p, ix, iy0);
    rj_line(p, ix + (ir - ix) * 0.45f, iy0);
    rj_cubic(p, ir + sw * 0.14f, iy0, ir + sw * 0.14f, iy1, ix + (ir - ix) * 0.45f, iy1, 8);
    rj_line(p, ix, iy1);
    rj_close(p);
}

static void rj_serif_U(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.46f, lx = x + s, rx = x + w - s;
    float rsw = sw * 0.62f; /* slightly lighter right stroke, classic Roman contrast */
    rj_move(p, x, y + h);
    rj_line(p, lx + sw + s, y + h);
    rj_line(p, lx + sw + s, y + h - tw * 0.72f);
    rj_cubic(p, lx + sw + s * 0.18f, y + h - tw * 0.78f, lx + sw, y + h - tw * 1.15f, lx + sw, y + h - tw * 1.75f, 3);
    rj_line(p, lx + sw, y + h * 0.34f);
    /* Smooth Roman curved inner U bowl */
    rj_cubic(p, lx + sw, y + tw * 0.95f, rx - rsw, y + tw * 0.95f, rx - rsw, y + h * 0.34f, 8);
    rj_line(p, rx - rsw, y + h - tw * 1.75f);
    rj_cubic(p, rx - rsw, y + h - tw * 1.15f, rx - rsw - s * 0.18f, y + h - tw * 0.78f, rx - rsw - s, y + h - tw * 0.72f, 3);
    rj_line(p, rx - rsw - s, y + h);
    rj_line(p, x + w, y + h);
    rj_line(p, x + w, y + h - tw * 0.72f);
    rj_cubic(p, rx + s * 0.18f, y + h - tw * 0.78f, rx, y + h - tw * 1.15f, rx, y + h - tw * 1.75f, 3);
    rj_line(p, rx, y + h * 0.36f);
    /* Smooth outer U bowl */
    rj_cubic(p, rx, y - tw * 0.35f, lx, y - tw * 0.35f, lx, y + h * 0.36f, 10);
    rj_line(p, lx, y + h - tw * 1.75f);
    rj_cubic(p, lx, y + h - tw * 1.15f, lx - s * 0.18f, y + h - tw * 0.78f, x, y + h - tw * 0.72f, 3);
    rj_close(p);
}

static void rj_serif_N(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.46f, lx = x + s, rx = x + w - s;
    float lsw = sw * 0.56f, rsw = sw * 0.56f;
    rj_move(p, x, y);
    rj_line(p, lx + lsw + s, y);
    rj_line(p, lx + lsw + s, y + tw * 0.72f);
    rj_cubic(p, lx + lsw + s * 0.18f, y + tw * 0.78f, lx + lsw, y + tw * 1.15f, lx + lsw, y + tw * 1.75f, 3);
    rj_line(p, lx + lsw, y + h - sw * 1.05f);
    rj_line(p, rx - rsw * 0.25f, y - tw * 0.05f);
    rj_line(p, rx, y - tw * 0.05f);
    rj_line(p, rx, y + h - tw * 1.75f);
    rj_cubic(p, rx, y + h - tw * 1.15f, rx + s * 0.18f, y + h - tw * 0.78f, x + w, y + h - tw * 0.72f, 3);
    rj_line(p, x + w, y + h);
    rj_line(p, rx - rsw - s, y + h);
    rj_line(p, rx - rsw - s, y + h - tw * 0.72f);
    rj_cubic(p, rx - rsw - s * 0.18f, y + h - tw * 0.78f, rx - rsw, y + h - tw * 1.15f, rx - rsw, y + h - tw * 1.75f, 3);
    rj_line(p, rx - rsw, y + sw * 1.15f);
    rj_line(p, lx + sw * 0.70f, y + h);
    rj_line(p, x, y + h);
    rj_line(p, x, y + h - tw * 0.72f);
    rj_cubic(p, lx - s * 0.18f, y + h - tw * 0.78f, lx, y + h - tw * 1.15f, lx, y + h - tw * 1.75f, 3);
    rj_line(p, lx, y + tw * 1.75f);
    rj_cubic(p, lx, y + tw * 1.15f, lx - s * 0.18f, y + tw * 0.78f, x, y + tw * 0.72f, 3);
    rj_close(p);
}

static void rj_serif_O(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float cx = x + w * 0.5f, cy = y + h * 0.5f, rx = w * 0.5f, ry = h * 0.5f;
    float irx = rx - sw * 0.85f, iry = ry - tw * 1.15f;
    const int N = 20;
    for (int i = 0; i <= N; i++) {
        float a = 6.2831853f * i / (float)N;
        if (i == 0) rj_move(p, cx + rx * cosf(a), cy + ry * sinf(a));
        else        rj_line(p, cx + rx * cosf(a), cy + ry * sinf(a));
    }
    for (int i = 0; i <= N; i++) {
        float a = 6.2831853f * i / (float)N;
        if (i == 0) rj_move(p, cx + irx * cosf(a), cy + iry * sinf(a));
        else        rj_line(p, cx + irx * cosf(a), cy + iry * sinf(a));
    }
}

static void rj_serif_H(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.44f, lx = x + s, rx = x + w - s;
    float my = y + h * 0.50f;
    rj_move(p, x, y);
    rj_line(p, lx + sw + s, y);
    rj_line(p, lx + sw + s, y + tw * 0.72f);
    rj_line(p, lx + sw, y + tw * 1.30f);
    rj_line(p, lx + sw, my - tw * 0.50f);
    rj_line(p, rx - sw, my - tw * 0.50f);
    rj_line(p, rx - sw, y + tw * 1.30f);
    rj_line(p, rx - sw - s, y + tw * 0.72f);
    rj_line(p, rx - sw - s, y);
    rj_line(p, x + w, y);
    rj_line(p, x + w, y + tw * 0.72f);
    rj_line(p, rx, y + tw * 1.30f);
    rj_line(p, rx, y + h - tw * 1.30f);
    rj_line(p, x + w, y + h - tw * 0.72f);
    rj_line(p, x + w, y + h);
    rj_line(p, rx - sw - s, y + h);
    rj_line(p, rx - sw - s, y + h - tw * 0.72f);
    rj_line(p, rx - sw, y + h - tw * 1.30f);
    rj_line(p, rx - sw, my + tw * 0.50f);
    rj_line(p, lx + sw, my + tw * 0.50f);
    rj_line(p, lx + sw, y + h - tw * 1.30f);
    rj_line(p, lx + sw + s, y + h - tw * 0.72f);
    rj_line(p, lx + sw + s, y + h);
    rj_line(p, x, y + h);
    rj_line(p, x, y + h - tw * 0.72f);
    rj_line(p, lx, y + h - tw * 1.30f);
    rj_line(p, lx, y + tw * 1.30f);
    rj_line(p, x, y + tw * 0.72f);
    rj_close(p);
}

/* Monumental 1983 JEDI serif D (smooth sweeping Roman curve, thick right belly!) */
static void rj_serif_D(rj_pen *p, float x, float y, float w, float h, float sw, float tw)
{
    float s = sw * 0.52f, bx = x + s, rx = x + w;
    rj_move(p, x, y);
    rj_line(p, bx + w * 0.42f, y);
    /* Smooth sweeping Roman semicircular right belly */
    rj_cubic(p, rx + sw * 0.25f, y, rx + sw * 0.25f, y + h, bx + w * 0.42f, y + h, 14);
    rj_line(p, x, y + h);
    rj_line(p, x, y + h - tw * 0.72f);
    rj_cubic(p, bx - s * 0.20f, y + h - tw * 0.78f, bx, y + h - tw * 1.15f, bx, y + h - tw * 1.75f, 3);
    rj_line(p, bx, y + tw * 1.75f);
    rj_cubic(p, bx, y + tw * 1.15f, bx - s * 0.20f, y + tw * 0.78f, x, y + tw * 0.72f, 3);
    rj_close(p);
    /* Smooth inner Roman D counter (thin top/bottom joins, thick right side!) */
    float ix = bx + sw, iy0 = y + tw * 0.95f, iy1 = y + h - tw * 0.95f;
    float ir = rx - sw * 1.05f;
    rj_move(p, ix, iy0);
    rj_line(p, ix + (ir - ix) * 0.34f, iy0);
    rj_cubic(p, ir + sw * 0.26f, iy0, ir + sw * 0.26f, iy1, ix + (ir - ix) * 0.34f, iy1, 14);
    rj_line(p, ix, iy1);
    rj_close(p);
}

/* Monumental 1983 JEDI serif I (bold Roman column with graceful concave-bracketed serifs) */
static void rj_serif_I(rj_pen *p, float cx, float y, float h, float sw, float tw)
{
    float hs = sw * 0.5f, s = sw * 0.72f;
    rj_move(p, cx - hs - s, y);
    rj_line(p, cx + hs + s, y);
    rj_line(p, cx + hs + s, y + tw * 0.72f);
    rj_cubic(p, cx + hs + s * 0.22f, y + tw * 0.80f, cx + hs, y + tw * 1.35f, cx + hs, y + tw * 2.10f, 4);
    rj_line(p, cx + hs, y + h - tw * 2.10f);
    rj_cubic(p, cx + hs, y + h - tw * 1.35f, cx + hs + s * 0.22f, y + h - tw * 0.80f, cx + hs + s, y + h - tw * 0.72f, 4);
    rj_line(p, cx + hs + s, y + h);
    rj_line(p, cx - hs - s, y + h);
    rj_line(p, cx - hs - s, y + h - tw * 0.72f);
    rj_cubic(p, cx - hs - s * 0.22f, y + h - tw * 0.80f, cx - hs, y + h - tw * 1.35f, cx - hs, y + h - tw * 2.10f, 4);
    rj_line(p, cx - hs, y + tw * 2.10f);
    rj_cubic(p, cx - hs, y + tw * 1.35f, cx - hs - s * 0.22f, y + tw * 0.80f, cx - hs - s, y + tw * 0.72f, 4);
    rj_close(p);
}

/* Signature 1983 RETURN OF THE JEDI monumental plunging curved Roman serif J!
 * Top aligns with E D I at (y + h); bold shaft plunges gracefully below y (to y - drop)
 * and sweeps left into a classic Roman curved hook & bulbous teardrop terminal! */
static void rj_serif_J(rj_pen *p, float sx_mid, float y, float h, float drop, float sw, float tw)
{
    float hs = sw * 0.5f, s = sw * 0.72f;
    float lx = sx_mid - hs, rx = sx_mid + hs;
    float bot = y - drop;
    /* Start at top-left serif tip, trace clockwise */
    rj_move(p, lx - s, y + h);
    rj_line(p, rx + s, y + h);
    rj_line(p, rx + s, y + h - tw * 0.72f);
    rj_cubic(p, rx + s * 0.22f, y + h - tw * 0.80f, rx, y + h - tw * 1.35f, rx, y + h - tw * 2.10f, 4);
    /* the shaft runs straight down through the lower bar, then a tight hook
     * curls left into a ball that hangs below the bar (the user's logo) */
    float hx = lx - sw * 1.20f, hy = bot + drop * 0.30f, br = sw * 0.60f;
    rj_line(p, rx, bot + drop * 0.50f);
    rj_cubic(p, rx, bot + drop * 0.18f, rx - (rx - hx) * 0.22f, bot, hx + (rx - hx) * 0.45f, bot, 6);
    rj_cubic(p, hx - br * 0.30f, bot, hx - br, bot + drop * 0.10f, hx - br, hy, 5);
    rj_cubic(p, hx - br, hy + br * 0.60f, hx - br * 0.55f, hy + br, hx, hy + br, 4);
    rj_cubic(p, hx + br * 0.60f, hy + br, hx + br, hy + br * 0.45f, hx + br, hy - br * 0.10f, 4);
    rj_cubic(p, hx + br * 1.10f, bot + drop * 0.12f, lx, bot + drop * 0.14f, lx, bot + drop * 0.50f, 5);
    rj_line(p, lx, y + h - tw * 2.10f);
    rj_cubic(p, lx, y + h - tw * 1.35f, lx - s * 0.22f, y + h - tw * 0.80f, lx - s, y + h - tw * 0.72f, 4);
    rj_close(p);
}

static void sw_letters(vp_dvg *d, float cx, float cy, float sx, float sy, float bx, float by);

void draw_rotj_logo(vp_dvg *d, float cx, float cy, float scale, float k)
{
    if (scale < 2.0f || k <= 0.02f) return;
    rj_pen p = { d, cx, cy, scale * ASPECT, scale, 0, 0, 0, 0, 0 };

    /* Exact layout from the original 1983 Return of the Jedi logo reference:
     * crisp WHITE/SILVER Roman-serif RETURN [OF over THE] JEDI framed tightly
     * between two bold RED horizontal bars, with RED STAR WARS integrated right
     * into a clean break in the upper red bar (left bar joins S, right bar
     * resumes after WARS) and the plunging J breaking cleanly through the lower bar! */
    const float L = -10.50f, Rr = 10.45f;
    color2(d, 244, 247, 255, k);
    {
        float y = -0.96f, h = 2.16f, sw = 0.36f, tw = 0.12f;
        rj_serif_R(&p, -10.50f, y, 1.80f, h, sw, tw);
        rj_serif_E(&p,  -8.58f, y, 1.50f, h, sw, tw);
        rj_serif_T(&p,  -6.98f, y, 1.74f, h, sw, tw);
        rj_serif_U(&p,  -5.12f, y, 1.96f, h, sw, tw);
        rj_serif_R(&p,  -3.04f, y, 1.80f, h, sw, tw);
        rj_serif_N(&p,  -1.12f, y, 2.06f, h, sw, tw);
    }
    /* OF stacked neatly over THE (broad classic Roman proportions, left-aligned!) */
    {
        float h = 0.98f, sw = 0.17f, tw = 0.06f;
        rj_serif_O(&p,  1.42f,  0.22f, 0.92f, h, sw, tw);    /* OF  */
        rj_serif_F(&p,  2.48f,  0.22f, 0.72f, h, sw, tw);
        rj_serif_T(&p,  1.40f, -0.96f, 0.82f, h, sw, tw);    /* THE */
        rj_serif_H(&p,  2.32f, -0.96f, 0.88f, h, sw, tw);
        rj_serif_E(&p,  3.32f, -0.96f, 0.74f, h, sw, tw);
    }
    float jx = 4.72f, jsw = 0.37f;
    {
        float y = -0.96f, h = 2.16f, sw = 0.36f, tw = 0.12f;
        rj_serif_J(&p, jx, y, h, 1.38f, jsw, tw);
        rj_serif_E(&p,  5.38f, y, 1.60f, h, sw, tw);
        rj_serif_D(&p,  7.16f, y, 2.12f, h, sw, tw);
        rj_serif_I(&p,  9.92f, y, h, sw, tw);
    }

    /* Bold crimson RED top & bottom bars + integrated RED STAR WARS wordmark */
    color2(d, 255, 45, 38, k);
    {
        float t0 = 1.48f, t1 = 1.68f, tm = 0.5f * (t0 + t1);
        float b0 = -1.48f, b1 = -1.28f, bm = 0.5f * (b0 + b1);
        /* Top bar parts cleanly for STAR WARS (left bar joins S, right bar resumes after S) */
        float sw_l = -7.32f, sw_r = -1.06f;
        rj_move(&p, L, t0);    rj_line(&p, sw_l, t0); rj_line(&p, sw_l, t1); rj_line(&p, L, t1);    rj_close(&p);
        rj_move(&p, L, tm);    rj_line(&p, sw_l, tm);
        rj_move(&p, sw_r, t0); rj_line(&p, Rr, t0);   rj_line(&p, Rr, t1);   rj_line(&p, sw_r, t1); rj_close(&p);
        rj_move(&p, sw_r, tm); rj_line(&p, Rr, tm);
        /* Bottom bar parts cleanly around the descending shaft of J */
        float g0 = jx - jsw * 0.5f - 0.14f, g1 = jx + jsw * 0.5f + 0.14f;
        rj_move(&p, L, b0);  rj_line(&p, g0, b0); rj_line(&p, g0, b1); rj_line(&p, L, b1);  rj_close(&p);
        rj_move(&p, L, bm);  rj_line(&p, g0, bm);
        rj_move(&p, g1, b0); rj_line(&p, Rr, b0); rj_line(&p, Rr, b1); rj_line(&p, g1, b1); rj_close(&p);
        rj_move(&p, g1, bm); rj_line(&p, Rr, bm);
    }
    /* STAR WARS standing flush on the upper red bar baseline t0, in bold red */
    if (scale >= 8.0f) {
        float sw_u = 0.142f;
        float s = sw_u * scale;
        /* sw_letters STAR starts at x = -10.40, WARS ends at x = +32.70; bottom y = +0.45 */
        float ox = -7.30f + 10.40f * sw_u;
        float oy =  1.48f -  0.45f * sw_u;
        sw_letters(d, cx + ox * scale * ASPECT, cy + oy * scale, s * ASPECT, s, 22.3f, 4.9f);
    }
}

/* ---- Hollow Double-Line STAR WARS Vector Logo ----------------------------- */

/* bx, by: where the WARS row goes, in letter units (0, 0: under STAR) */
static void sw_letters(vp_dvg *d, float cx, float cy, float sx, float sy, float bx, float by)
{
    float wx = cx + bx * sx, wy = cy + by * sy;
    static const float st_poly[][2] = {
        { -10.40f, 0.45f }, { -6.30f, 0.45f }, { -5.60f, 1.15f }, { -5.60f, 2.25f },
        {  -6.30f, 2.90f }, { -9.00f, 2.90f }, { -9.00f, 3.50f }, { -3.90f, 3.50f },
        {  -3.90f, 0.45f }, { -2.80f, 0.45f }, { -2.80f, 3.50f }, { -0.95f, 3.50f },
        {  -0.95f, 4.45f }, { -9.50f, 4.45f }, { -10.20f, 3.75f }, { -10.20f, 2.65f },
        {  -9.50f, 2.00f }, { -6.80f, 2.00f }, { -6.80f, 1.40f }, { -10.40f, 1.40f }
    };
    draw_poly2(d, cx, cy, sx, sy, st_poly, (int)(sizeof st_poly / sizeof st_poly[0]));
    static const float a1_out[][2] = {
        { -1.60f, 0.45f }, { -0.40f, 0.45f }, { 0.10f, 1.40f }, { 2.50f, 1.40f },
        {  3.00f, 0.45f }, {  4.20f, 0.45f }, { 1.85f, 4.45f }, { 0.75f, 4.45f }
    };
    static const float a1_in[][2] = { { 0.65f, 2.30f }, { 1.95f, 2.30f }, { 1.30f, 3.45f } };
    draw_poly2(d, cx, cy, sx, sy, a1_out, 8);
    draw_poly2(d, cx, cy, sx, sy, a1_in, 3);
    static const float r1_out[][2] = {
        { 4.65f, 0.45f }, { 5.80f, 0.45f }, { 5.80f, 1.90f }, { 7.15f, 1.90f },
        { 8.75f, 0.45f }, { 10.40f, 0.45f }, { 8.50f, 2.10f }, { 9.45f, 2.50f },
        { 9.90f, 3.10f }, { 9.90f, 3.80f }, { 9.20f, 4.45f }, { 4.65f, 4.45f }
    };
    static const float r1_in[][2] = {
        { 5.80f, 2.75f }, { 8.25f, 2.75f }, { 8.70f, 3.10f },
        { 8.70f, 3.30f }, { 8.25f, 3.60f }, { 5.80f, 3.60f }
    };
    draw_poly2(d, cx, cy, sx, sy, r1_out, 12);
    draw_poly2(d, cx, cy, sx, sy, r1_in, 6);
    static const float w_poly[][2] = {
        { -10.40f, -0.45f }, { -9.20f, -0.45f }, { -8.40f, -3.15f }, { -7.75f, -0.45f },
        {  -6.75f, -0.45f }, { -6.10f, -3.15f }, { -5.30f, -0.45f }, { -4.10f, -0.45f },
        {  -5.40f, -4.45f }, { -6.60f, -4.45f }, { -7.25f, -2.00f }, { -7.90f, -4.45f },
        {  -9.10f, -4.45f }
    };
    draw_poly2(d, wx, wy, sx, sy, w_poly, 13);
    static const float a2_out[][2] = {
        { -4.05f, -4.45f }, { -2.95f, -4.45f }, { -2.50f, -3.50f }, { -0.50f, -3.50f },
        { -0.05f, -4.45f }, {  1.05f, -4.45f }, { -0.95f, -0.45f }, { -2.05f, -0.45f }
    };
    static const float a2_in[][2] = { { -2.05f, -2.60f }, { -0.95f, -2.60f }, { -1.50f, -1.45f } };
    draw_poly2(d, wx, wy, sx, sy, a2_out, 8);
    draw_poly2(d, wx, wy, sx, sy, a2_in, 3);
    static const float r2_out[][2] = {
        { 1.35f, -4.45f }, { 2.40f, -4.45f }, { 2.40f, -3.00f }, { 3.55f, -3.00f },
        { 4.65f, -4.45f }, { 5.92f, -4.45f }, { 4.62f, -2.80f }, { 5.40f, -2.40f },
        { 5.75f, -1.80f }, { 5.75f, -1.10f }, { 5.10f, -0.45f }, { 1.35f, -0.45f }
    };
    static const float r2_in[][2] = {
        { 2.40f, -2.15f }, { 4.30f, -2.15f }, { 4.70f, -1.80f },
        { 4.70f, -1.60f }, { 4.30f, -1.30f }, { 2.40f, -1.30f }
    };
    draw_poly2(d, wx, wy, sx, sy, r2_out, 12);
    draw_poly2(d, wx, wy, sx, sy, r2_in, 6);
    static const float s2_poly[][2] = {
        {  6.22f, -4.45f }, {  9.70f, -4.45f }, { 10.40f, -3.75f }, { 10.40f, -2.65f },
        {  9.70f, -2.00f }, {  7.42f, -2.00f }, {  7.42f, -1.40f }, { 10.20f, -1.40f },
        { 10.20f, -0.45f }, {  6.92f, -0.45f }, {  6.22f, -1.15f }, {  6.22f, -2.25f },
        {  6.92f, -2.90f }, {  9.20f, -2.90f }, {  9.20f, -3.50f }, {  6.22f, -3.50f }
    };
    draw_poly2(d, wx, wy, sx, sy, s2_poly, 16);
}

void draw_starwars_logo(vp_dvg *d, float cx, float cy, float scale)
{
    sw_letters(d, cx, cy, scale * ASPECT, scale, 0.0f, 0.0f);
}

/* ---- Iconic Atari Fuji Vector Emblem -------------------------------------- */

void draw_atari_logo(vp_dvg *d, float cx, float cy, float scale)
{
    float sx = scale * ASPECT;
    float sy = scale;
    static const float mid[4][2] = {
        { -0.09f, 0.0f }, { 0.09f, 0.0f }, { 0.09f, 1.0f }, { -0.09f, 1.0f }
    };
    draw_poly2(d, cx, cy, sx, sy, mid, 4);
    static const float wing[][2] = {
        { 0.20f, 1.00f }, { 0.36f, 1.00f },
        { 0.38f, 0.78f }, { 0.46f, 0.56f }, { 0.62f, 0.37f }, { 0.84f, 0.24f }, { 1.05f, 0.19f },
        { 1.05f, 0.00f },
        { 0.80f, 0.02f }, { 0.55f, 0.11f }, { 0.36f, 0.28f }, { 0.24f, 0.54f }, { 0.20f, 0.78f }
    };
    int nw = (int)(sizeof wing / sizeof wing[0]);
    draw_poly2(d, cx, cy, sx, sy, wing, nw);
    for (int i = 0; i < nw; i++) {
        int j = (i + 1) % nw;
        line2(d, cx - wing[i][0] * sx, cy + wing[i][1] * sy,
                 cx - wing[j][0] * sx, cy + wing[j][1] * sy);
    }
}

/* ---- Animated 3D Atari Flight Yoke (modeled after dogfight.c howto) ------- */

static vec3 yoke_xf(vec3 p, const float m[9], vec3 tr)
{
    return vadd(rot_apply(m, p), tr);
}

/* The yoke goes through the v3d pipeline (solid faces hide what is behind
 * them). It sits 40 units ahead of a camera of focal sc*40; every view point
 * is shifted in proportion to its depth, which moves the picture on the
 * screen to (cx, cy) without changing its perspective. */
static float yk_cx, yk_cy, yk_f;

static vec3 yoke_view(vec3 p)
{
    float z = 40.0f + p.z;
    return v3(p.x + (yk_cx - SCR_CX) * z / (yk_f * ASPECT), p.y + (yk_cy - SCR_CY) * z / yk_f, z);
}

static void yoke_line(vec3 a, vec3 b)
{
    v3d_line_view(yoke_view(a), yoke_view(b));
}

static void yoke_face(const vec3 *p, int n)
{
    vec3 v[6];
    for (int i = 0; i < n; i++) v[i] = yoke_view(p[i]);
    v3d_occlude_face_view(v, n);
}

static void yoke_box(const float m[9], vec3 tr,
                     float x0, float y0, float z0, float x1, float y1, float z1)
{
    static const int F[6][4] = {
        { 0, 1, 3, 2 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 3, 7, 5 }
    };
    vec3 p[8];
    for (int i = 0; i < 8; i++)
        p[i] = yoke_xf(v3(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0), m, tr);
    for (int f = 0; f < 6; f++) {
        vec3 q[4] = { p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]] };
        yoke_face(q, 4);
    }
    for (int i = 0; i < 8; i++) {
        if (!(i & 1)) yoke_line(p[i], p[i | 1]);
        if (!(i & 2)) yoke_line(p[i], p[i | 2]);
        if (!(i & 4)) yoke_line(p[i], p[i | 4]);
    }
}

static void yoke_color(int r, int g, int b, float k)
{
    v3d_color((int)(r * k), (int)(g * k), (int)(b * k));
}

void draw_yoke_3d(vp_dvg *d, float cx, float cy, float scale,
                  float turn, float push, float yaw_view, int trig_lit, int thumb_lit)
{
    float m_base[9], m_grip[9];
    rot_matrix(m_base, yaw_view, 0.25f, -turn * 0.55f);
    rot_matrix(m_grip, yaw_view, 0.25f + push * 0.45f, -turn * 0.55f);
    vec3 zero = v3(0, 0, 0);

    camera c = { 0 };
    c.focal = scale * 40.0f;
    c.near_z = 1.0f;
    c.fog_near = 1e6f; c.fog_far = 2e6f;
    cam_set(&c, v3(0, 0, 0), 0, 0, 0);
    c.focal = scale * 40.0f;
    yk_cx = cx; yk_cy = cy; yk_f = c.focal;
    v3d_begin(d, &c);

    /* Center Atari flight yoke control box */
    v3d_new_obj();
    yoke_color(200, 210, 225, 0.9f);
    yoke_box(m_base, zero, -4.8f, -4.0f, -3.2f, 4.8f, 4.0f, 3.2f);
    /* Red Atari Fuji emblem on front face (-z) */
    yoke_color(255, 50, 45, 1.0f);
    yoke_line(yoke_xf(v3(-0.35f, -2.5f, -3.25f), m_base, zero),
              yoke_xf(v3(-0.35f,  2.5f, -3.25f), m_base, zero));
    yoke_line(yoke_xf(v3( 0.35f, -2.5f, -3.25f), m_base, zero),
              yoke_xf(v3( 0.35f,  2.5f, -3.25f), m_base, zero));
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 5; k++) {
            float t0 = k / 5.0f, t1 = (k + 1) / 5.0f;
            float y0 = 2.5f - 5.0f * t0, y1 = 2.5f - 5.0f * t1;
            float x0 = (0.95f + 1.75f * t0 * t0) * s, x1 = (0.95f + 1.75f * t1 * t1) * s;
            yoke_line(yoke_xf(v3(x0, y0, -3.25f), m_base, zero),
                      yoke_xf(v3(x1, y1, -3.25f), m_base, zero));
        }
    }

    /* Mounting cones, left & right grips, blinking triggers & thumb buttons */
    for (int s = -1; s <= 1; s += 2) {
        v3d_new_obj();
        yoke_color(65, 105, 255, 0.95f);
        vec3 cr[6], orr[6];
        for (int j = 0; j < 6; j++) {
            float a0 = 6.2831853f * j / 6;
            cr[j]  = yoke_xf(v3(4.8f * s, 1.1f * cosf(a0), 1.1f * sinf(a0)), m_grip, zero);
            orr[j] = yoke_xf(v3(8.0f * s, 2.1f * cosf(a0), 2.1f * sinf(a0)), m_grip, zero);
        }
        yoke_face(cr, 6);
        yoke_face(orr, 6);
        for (int j = 0; j < 6; j++) {
            int k = (j + 1) % 6;
            vec3 q[4] = { cr[j], cr[k], orr[k], orr[j] };
            yoke_face(q, 4);
            yoke_line(cr[j], cr[k]);
            yoke_line(orr[j], orr[k]);
            if (!(j & 1)) yoke_line(cr[j], orr[j]);
        }
        v3d_new_obj();
        yoke_color(55, 230, 235, 1.0f);
        yoke_box(m_grip, zero, 8.0f * s, -5.6f, -1.3f, 10.6f * s, 5.6f, 1.3f);
        /* Trigger in front (+z) */
        v3d_new_obj();
        if (trig_lit) yoke_color(255, 255, 255, 1.0f);
        else          yoke_color(255, 55, 45, 0.95f);
        yoke_box(m_grip, zero, 8.6f * s, 1.0f, 1.3f, 10.0f * s, 3.6f, 2.6f);
        /* Thumb button behind (-z) */
        v3d_new_obj();
        if (thumb_lit) yoke_color(255, 255, 255, 1.0f);
        else           yoke_color(255, 225, 50, 0.95f);
        yoke_box(m_grip, zero, 8.5f * s, 3.2f, -2.3f, 10.1f * s, 4.8f, -1.3f);
    }
    v3d_flush();
}

/* ---- Endor Imperial bunker (the back door of the shield generator) ----------
 * A low trapezoid of armor plate: sloped walls, a thick roof slab that
 * overhangs them, a recessed gate with rust-brown double doors and a lock
 * plate, slanted buttresses beside it, slotted wall panels, two vent stacks
 * on the roof, moss along the edges. 24 m wide, 14 m deep, 7 m high; its
 * gate faces -z (yaw turns it). */

static float bk_c, bk_s;
static vec3 bk_pos;

static vec3 BP(float x, float y, float z)
{
    return v3(bk_pos.x + x * bk_c + z * bk_s, bk_pos.y + y, bk_pos.z - x * bk_s + z * bk_c);
}

static void BL(float x0, float y0, float z0, float x1, float y1, float z1)
{
    v3d_line(BP(x0, y0, z0), BP(x1, y1, z1));
}

/* a point on the sloped front wall: x across, y up */
static float bk_front_z(float y) { return -7.0f + 2.2f * y / 5.6f; }
static float bk_half_w(float y)  { return 12.0f - 3.0f * y / 5.6f; }

void draw_endor_bunker(vec3 pos, float yaw)
{
    bk_pos = pos;
    bk_c = cosf(yaw);
    bk_s = sinf(yaw);
    const float H = 5.6f;                   /* walls' top */
    v3d_new_obj();

    /* the body: a sloped trapezoid prism */
    v3d_color(165, 182, 165);
    float bx = 12.0f, bz = 7.0f, tx = 9.0f, tz = 4.8f;
    BL(-bx, 0, -bz,  bx, 0, -bz); BL( bx, 0, -bz,  bx, 0,  bz);
    BL( bx, 0,  bz, -bx, 0,  bz); BL(-bx, 0,  bz, -bx, 0, -bz);
    BL(-tx, H, -tz,  tx, H, -tz); BL( tx, H, -tz,  tx, H,  tz);
    BL( tx, H,  tz, -tx, H,  tz); BL(-tx, H,  tz, -tx, H, -tz);
    BL(-bx, 0, -bz, -tx, H, -tz); BL( bx, 0, -bz,  tx, H, -tz);
    BL( bx, 0,  bz,  tx, H,  tz); BL(-bx, 0,  bz, -tx, H,  tz);

    /* the roof slab, overhanging, and its top */
    float rx = 9.9f, rz = 5.5f, r0 = 5.6f, r1 = 6.9f;
    for (int k = 0; k < 2; k++) {
        float y = k ? r1 : r0;
        BL(-rx, y, -rz, rx, y, -rz); BL(rx, y, -rz, rx, y, rz);
        BL(rx, y, rz, -rx, y, rz);   BL(-rx, y, rz, -rx, y, -rz);
    }
    BL(-rx, r0, -rz, -rx, r1, -rz); BL(rx, r0, -rz, rx, r1, -rz);
    BL(rx, r0, rz, rx, r1, rz);     BL(-rx, r0, rz, -rx, r1, rz);
    /* a raised band on the slab's front, and its little vents */
    BL(-rx, 6.25f, -rz, rx, 6.25f, -rz);
    static const float vents[7] = { -7.2f, -6.2f, -1.1f, 0.0f, 1.1f, 6.2f, 7.2f };
    for (int k = 0; k < 7; k++) {
        float x = vents[k];
        BL(x - 0.35f, 5.75f, -rz - 0.02f, x + 0.35f, 5.75f, -rz - 0.02f);
        BL(x + 0.35f, 5.75f, -rz - 0.02f, x + 0.35f, 6.15f, -rz - 0.02f);
        BL(x + 0.35f, 6.15f, -rz - 0.02f, x - 0.35f, 6.15f, -rz - 0.02f);
        BL(x - 0.35f, 6.15f, -rz - 0.02f, x - 0.35f, 5.75f, -rz - 0.02f);
    }

    /* the gate: an opening in the sloped wall, recessed doors inside */
    float g0 = 3.4f, g1 = 2.6f, gh = 5.0f, dz = -4.6f;
    BL(-g0, 0, bk_front_z(0), -g1, gh, bk_front_z(gh));
    BL( g0, 0, bk_front_z(0),  g1, gh, bk_front_z(gh));
    BL(-g1, gh, bk_front_z(gh), g1, gh, bk_front_z(gh));
    /* the recess: its jambs back to the doors */
    BL(-g0, 0, bk_front_z(0), -2.4f, 0, dz);  BL(g0, 0, bk_front_z(0), 2.4f, 0, dz);
    BL(-g1, gh, bk_front_z(gh), -2.4f, gh, dz); BL(g1, gh, bk_front_z(gh), 2.4f, gh, dz);
    /* slanted buttresses beside the gate, and at the corners */
    for (int s = -1; s <= 1; s += 2) {
        BL(s * 4.3f, 0, bk_front_z(0), s * 3.3f, H, bk_front_z(H));
        BL(s * 10.6f, 0, bk_front_z(0), s * 8.2f, H, bk_front_z(H));
        BL(s * 11.4f, 0, bk_front_z(0), s * 8.7f, H, bk_front_z(H));
        /* the side wall's panel and ribs */
        for (int k = 1; k <= 3; k++) {
            float z = -bz + k * 3.5f;
            BL(s * bx, 0, z, s * tx, H, z * tz / bz);
        }
    }
    /* slotted wall panels, five a side */
    v3d_color(130, 150, 130);
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 5; k++) {
            float y0 = 0.55f + k * 1.0f, y1 = y0 + 0.55f;
            float xi0 = s * (4.9f - 0.15f * y0), xo0 = s * (bk_half_w(y0) - 2.6f);
            float xi1 = s * (4.9f - 0.15f * y1), xo1 = s * (bk_half_w(y1) - 2.6f);
            BL(xi0, y0, bk_front_z(y0) - 0.02f, xo0, y0, bk_front_z(y0) - 0.02f);
            BL(xo0, y0, bk_front_z(y0) - 0.02f, xo1, y1, bk_front_z(y1) - 0.02f);
            BL(xo1, y1, bk_front_z(y1) - 0.02f, xi1, y1, bk_front_z(y1) - 0.02f);
            BL(xi1, y1, bk_front_z(y1) - 0.02f, xi0, y0, bk_front_z(y0) - 0.02f);
        }

    /* the doors: rust brown, two leaves with panels, the lock plate */
    v3d_color(215, 125, 65);
    BL(-2.4f, 0, dz, 2.4f, 0, dz);  BL(2.4f, 0, dz, 2.4f, gh, dz);
    BL(2.4f, gh, dz, -2.4f, gh, dz); BL(-2.4f, gh, dz, -2.4f, 0, dz);
    BL(0, 0, dz, 0, gh, dz);
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 5; k++) {
            float y0 = 0.35f + k * 0.92f, y1 = y0 + 0.6f, x0 = s * 0.35f, x1 = s * 1.25f;
            BL(x0, y0, dz - 0.02f, x1, y0, dz - 0.02f); BL(x1, y0, dz - 0.02f, x1, y1, dz - 0.02f);
            BL(x1, y1, dz - 0.02f, x0, y1, dz - 0.02f); BL(x0, y1, dz - 0.02f, x0, y0, dz - 0.02f);
        }
    v3d_color(200, 205, 210);
    for (int k = 0; k < 8; k++) {
        float a0 = 0.3927f + k * 0.7854f, a1 = a0 + 0.7854f;
        BL(-1.7f + 0.55f * cosf(a0), 2.6f + 0.55f * sinf(a0), dz - 0.05f,
           -1.7f + 0.55f * cosf(a1), 2.6f + 0.55f * sinf(a1), dz - 0.05f);
    }

    /* the vent stacks on the roof */
    for (int s = -1; s <= 1; s += 2) {
        float cx = s * 7.0f, cz = 1.2f;
        for (int k = 0; k < 4; k++) {
            float y = r1 + 0.35f * k, w = 1.3f - 0.18f * k;
            BL(cx - w, y, cz - w, cx + w, y, cz - w); BL(cx + w, y, cz - w, cx + w, y, cz + w);
            BL(cx + w, y, cz + w, cx - w, y, cz + w); BL(cx - w, y, cz + w, cx - w, y, cz - w);
        }
        BL(cx, r1 + 1.05f, cz, cx, r1 + 2.2f, cz);
        BL(cx - 0.5f, r1 + 1.9f, cz, cx + 0.5f, r1 + 1.9f, cz);
    }

    /* moss along the roof's front edge and the base */
    v3d_color(80, 200, 80);
    unsigned h = 0x9e3779b9u;
    for (int k = 0; k < 26; k++) {
        h ^= h << 13; h ^= h >> 17; h ^= h << 5;
        float x = -rx + (2.0f * rx) * k / 26.0f, j = (float)(h & 255) / 255.0f;
        if (j < 0.35f) continue;
        BL(x, r1 + 0.02f, -rz + 0.2f + j * 1.5f, x + 0.75f, r1 + 0.02f, -rz + 0.2f + (1.0f - j) * 1.4f);
        BL(x, r1 - 0.25f * j, -rz - 0.03f, x + 0.75f, r1 - 0.45f * (1.0f - j), -rz - 0.03f);
    }
    for (int k = 0; k < 18; k++) {
        h ^= h << 13; h ^= h >> 17; h ^= h << 5;
        float x = -bx + (2.0f * bx) * k / 18.0f, j = (float)(h & 255) / 255.0f;
        if (fabsf(x) < g0 + 0.5f || j < 0.3f) continue;
        BL(x, 0.05f + 0.5f * j, bk_front_z(0) - 0.05f, x + 1.2f, 0.05f + 0.4f * (1.0f - j), bk_front_z(0) - 0.05f);
    }

    /* solid: walls, roof and slab */
    /* the front wall: left and right of the gate, and the lintel above it */
    v3d_occlude_quad(BP(-bx, 0, -bz), BP(-g0, 0, -bz), BP(-g1, H, -tz), BP(-tx, H, -tz));
    v3d_occlude_quad(BP(g0, 0, -bz), BP(bx, 0, -bz), BP(tx, H, -tz), BP(g1, H, -tz));
    v3d_occlude_quad(BP(-g1, gh, bk_front_z(gh)), BP(g1, gh, bk_front_z(gh)), BP(g1, H, -tz), BP(-g1, H, -tz));
    /* the doors close the recess */
    v3d_occlude_quad(BP(-2.4f, 0, dz), BP(2.4f, 0, dz), BP(2.4f, gh, dz), BP(-2.4f, gh, dz));
    v3d_occlude_quad(BP(bx, 0, -bz), BP(bx, 0, bz), BP(tx, H, tz), BP(tx, H, -tz));
    v3d_occlude_quad(BP(-bx, 0, bz), BP(-bx, 0, -bz), BP(-tx, H, -tz), BP(-tx, H, tz));
    v3d_occlude_quad(BP(bx, 0, bz), BP(-bx, 0, bz), BP(-tx, H, tz), BP(tx, H, tz));
    v3d_occlude_quad(BP(-rx, r1, -rz), BP(rx, r1, -rz), BP(rx, r1, rz), BP(-rx, r1, rz));
    v3d_occlude_quad(BP(-rx, r0, -rz), BP(rx, r0, -rz), BP(rx, r1, -rz), BP(-rx, r1, -rz));
    v3d_no_obj();
}

/* ---- Admiral Ackbar, a vector portrait for the briefing after the space battle
 * (as ESB shows Darth Vader between waves). Modeled after Admiral Ackbar in
 * Return of the Jedi (1983, Home One briefing & command bridge): slight 3/4
 * portrait showing his high swept-back Mon Calamari cranium dome, hooded
 * golden-amber eyes nested inside sculpted lateral orbital brow ridges, broad
 * salmon-like snout & wide mouth, paler ventral chin with soft fleshy barbels
 * and ribbed gill/throat folds, mottled terracotta skin markings, and his crisp
 * white high-collared Rebel Admiral tunic with chest rank plaque.
 * (cx, cy): portrait anchor, s: scale, t: seconds (blinks), talk: 0..1, a: alpha. */
static float ak_cx, ak_cy, ak_s;
static void ak_line(vp_dvg *d, float x0, float y0, float x1, float y1)
{
    line2(d, ak_cx + x0 * ak_s * ASPECT, ak_cy + y0 * ak_s,
             ak_cx + x1 * ak_s * ASPECT, ak_cy + y1 * ak_s);
}
static void ak_poly(vp_dvg *d, const float *p, int n, int closed)
{
    for (int i = 0; i + 1 < n; i++)
        ak_line(d, p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3]);
    if (closed && n >= 3)
        ak_line(d, p[2 * (n - 1)], p[2 * (n - 1) + 1], p[0], p[1]);
}
static void ak_arc(vp_dvg *d, float x, float y, float rx, float ry,
                   float a0, float a1, int n)
{
    for (int i = 0; i < n; i++) {
        float t0 = a0 + (a1 - a0) * i / (float)n;
        float t1 = a0 + (a1 - a0) * (i + 1) / (float)n;
        ak_line(d, x + rx * cosf(t0), y + ry * sinf(t0),
                   x + rx * cosf(t1), y + ry * sinf(t1));
    }
}
static void ak_box(vp_dvg *d, float x0, float y0, float x1, float y1)
{
    ak_line(d, x0, y0, x1, y0); ak_line(d, x1, y0, x1, y1);
    ak_line(d, x1, y1, x0, y1); ak_line(d, x0, y1, x0, y0);
}

void draw_ackbar(vp_dvg *d, float cx, float cy, float s, float t, float talk, float a)
{
    ak_cx = cx; ak_cy = cy; ak_s = s;
    float o  = 0.105f * talk;   /* mouth opening */
    float jo = 0.045f * talk;   /* lower jaw & chin barbel drop */

    /* ---- 1. Outer Head, Broad Swept-Back Mon Calamari Cranium & Muscular Rear Neck ---- */
    color2(d, 255, 118, 66, a);
    static const float SKULL[] = {
        -0.52f, -0.26f,   /* upper lip front-left tip */
        -0.57f, -0.17f,   /* broad salmon snout curve */
        -0.56f, -0.06f,   /* snout bridge */
        -0.50f,  0.04f,   /* hollow under far eye socket */
        -0.56f,  0.11f,   /* far orbital bulge bottom */
        -0.57f,  0.22f,   /* far orbital bulge outer */
        -0.52f,  0.31f,   /* far brow crest */
        -0.43f,  0.36f,   /* temple hollow above far brow */
        -0.37f,  0.48f,   /* sloping forehead lower */
        -0.27f,  0.61f,   /* sloping forehead mid */
        -0.13f,  0.72f,   /* forehead upper rise */
         0.04f,  0.80f,   /* broad dome crest front */
         0.23f,  0.83f,   /* broad swept-back Mon Calamari crown */
         0.41f,  0.80f,   /* full rounded rear crown */
         0.56f,  0.71f,   /* broad occipital dome slope */
         0.66f,  0.57f,   /* back of cranium upper */
         0.72f,  0.40f,   /* back of cranium mid (full & noble!) */
         0.72f,  0.22f,   /* occipital curve */
         0.68f,  0.04f,   /* rear lateral gill-crest */
         0.61f, -0.13f,   /* rear cheek transition */
         0.54f, -0.30f,   /* thick muscular rear neck upper */
         0.49f, -0.50f,   /* rear neck mid */
         0.47f, -0.71f,   /* meets rear of white collar */
    };
    ak_poly(d, SKULL, (int)(sizeof SKULL / sizeof SKULL[0]) / 2, 0);

    /* Front-left neck line descending cleanly into collar */
    float fneck[] = {
        -0.35f, -0.51f - jo * 0.6f,
        -0.35f, -0.63f,
        -0.35f, -0.74f,
    };
    ak_poly(d, fneck, 3, 0);

    /* ---- 2. Sweeping Cranial Dome Ridges, Lateral Gill-Crests & Facial Contours ---- */
    color2(d, 200, 80, 44, a * 0.88f);
    /* Smooth 3/4 forehead & cranial dome contour ridges (clean, organic, no confetti!) */
    static const float DR1[] = { -0.34f, 0.43f,  -0.14f, 0.49f,   0.10f, 0.49f,   0.33f, 0.44f,   0.49f, 0.35f };
    static const float DR2[] = { -0.26f, 0.56f,  -0.06f, 0.63f,   0.18f, 0.64f,   0.41f, 0.58f,   0.58f, 0.47f };
    static const float DR3[] = { -0.12f, 0.68f,   0.09f, 0.74f,   0.31f, 0.73f,   0.49f, 0.66f };
    ak_poly(d, DR1, 5, 0);
    ak_poly(d, DR2, 5, 0);
    ak_poly(d, DR3, 4, 0);
    /* Swept-back lateral cranial & temple gill-crest ridges behind near eye */
    static const float TR1[] = { 0.48f, 0.34f,  0.60f, 0.38f,  0.69f, 0.33f };
    static const float TR2[] = { 0.51f, 0.16f,  0.62f, 0.17f,  0.69f, 0.11f };
    static const float TR3[] = { 0.46f, -0.02f, 0.56f, -0.04f, 0.63f, -0.10f };
    static const float TR4[] = { 0.38f, -0.22f, 0.47f, -0.26f, 0.53f, -0.34f };
    ak_poly(d, TR1, 3, 0); ak_poly(d, TR2, 3, 0);
    ak_poly(d, TR3, 3, 0); ak_poly(d, TR4, 3, 0);
    /* Broad dorsal snout ridge, subtle nostril creases & sweeping cheek-to-mouth folds */
    static const float SNOUT_R[] = { -0.22f, 0.18f,  -0.30f, 0.03f,  -0.33f, -0.11f };
    static const float CHEEK_F[] = {  0.07f, 0.02f,   0.18f, -0.11f,  0.22f, -0.25f,  0.19f, -0.35f };
    static const float CHEEK_2[] = {  0.28f, -0.03f,  0.36f, -0.16f,  0.36f, -0.31f,  0.26f, -0.43f };
    ak_poly(d, SNOUT_R, 3, 0);
    ak_poly(d, CHEEK_F, 4, 0);
    ak_poly(d, CHEEK_2, 4, 0);
    ak_line(d, -0.44f, -0.08f, -0.39f, -0.11f);
    ak_line(d, -0.19f, -0.10f, -0.13f, -0.12f);

    /* ---- 3. Sculpted Orbital Mounds, Hooded Eyelids & Expressive Amber Eyes ---- */
    int blink = fmodf(t, 4.1f) > 3.94f;

    /* Near Eye (viewer's right, centered at +0.265, +0.165) */
    color2(d, 255, 118, 66, a);
    static const float N_ORBIT[] = {
        0.02f, 0.24f,   0.10f, 0.32f,   0.21f, 0.36f,   0.33f, 0.36f,
        0.44f, 0.31f,   0.50f, 0.22f,   0.50f, 0.11f,   0.44f, 0.03f,
        0.33f, -0.02f,  0.20f, -0.01f,  0.09f, 0.05f,   0.04f, 0.14f
    };
    ak_poly(d, N_ORBIT, 12, 0);
    /* Upper lid fold & puffy lower eyelid crease */
    color2(d, 200, 80, 44, a * 0.9f);
    static const float N_UCRE[] = { 0.08f, 0.24f,  0.21f, 0.30f,  0.36f, 0.30f,  0.46f, 0.23f };
    static const float N_LCRE[] = { 0.12f, 0.04f,  0.26f, 0.01f,  0.40f, 0.05f };
    ak_poly(d, N_UCRE, 4, 0); ak_poly(d, N_LCRE, 3, 0);
    /* Heavy hooded upper eyelid & curved lower eyelid */
    color2(d, 255, 152, 92, a);
    static const float N_ULID[] = { 0.08f, 0.18f,  0.19f, 0.24f,  0.34f, 0.24f,  0.45f, 0.17f };
    static const float N_LLID[] = { 0.08f, 0.16f,  0.19f, 0.08f,  0.34f, 0.07f,  0.45f, 0.15f };
    if (blink) {
        static const float N_CL[] = { 0.08f, 0.17f,  0.22f, 0.14f,  0.36f, 0.14f,  0.45f, 0.16f };
        ak_poly(d, N_CL, 4, 0);
    } else {
        ak_poly(d, N_ULID, 4, 0);
        ak_poly(d, N_LLID, 4, 0);
        /* Expressive golden-amber Mon Calamari eye + dark glossy pupil + crisp catchlight */
        float ex = 0.262f, ey = 0.158f;
        color2(d, 255, 205, 45, a);
        ak_arc(d, ex, ey, 0.105f, 0.078f, -2.55f, 0.58f, 14);
        ak_arc(d, ex, ey, 0.105f, 0.078f,  0.58f, 2.55f, 8);
        /* Clean dark horizontal-oval pupil */
        color2(d, 225, 110, 32, a);
        ak_arc(d, ex - 0.014f, ey, 0.056f, 0.044f, 0.0f, 6.2831853f, 14);
        color2(d, 150, 40, 24, a);
        ak_line(d, ex - 0.052f, ey, ex + 0.024f, ey);
        /* Crisp bright white specular catchlight glint */
        color2(d, 255, 255, 240, a);
        ak_line(d, ex - 0.048f, ey + 0.028f, ex - 0.030f, ey + 0.034f);
        ak_line(d, ex - 0.039f, ey + 0.021f, ex - 0.039f, ey + 0.041f);
    }

    /* Far Eye (viewer's left, nested neatly in left brow bulge around -0.475, +0.18) */
    color2(d, 255, 118, 66, a);
    static const float F_ORBIT[] = {
        -0.43f, 0.34f,  -0.36f, 0.26f,  -0.36f, 0.13f,  -0.42f, 0.05f,  -0.50f, 0.04f
    };
    ak_poly(d, F_ORBIT, 5, 0);
    color2(d, 255, 152, 92, a);
    static const float F_ULID[] = { -0.55f, 0.21f,  -0.48f, 0.26f,  -0.39f, 0.23f };
    static const float F_LLID[] = { -0.54f, 0.15f,  -0.48f, 0.10f,  -0.39f, 0.14f };
    if (blink) {
        static const float F_CL[] = { -0.55f, 0.18f,  -0.48f, 0.16f,  -0.39f, 0.18f };
        ak_poly(d, F_CL, 3, 0);
    } else {
        ak_poly(d, F_ULID, 3, 0);
        ak_poly(d, F_LLID, 3, 0);
        float fx = -0.482f, fy = 0.178f;
        color2(d, 255, 205, 45, a);
        ak_arc(d, fx, fy, 0.054f, 0.070f, 0.0f, 6.2831853f, 14);
        color2(d, 225, 110, 32, a);
        ak_arc(d, fx - 0.008f, fy, 0.028f, 0.038f, 0.0f, 6.2831853f, 10);
        color2(d, 255, 255, 240, a);
        ak_line(d, fx - 0.018f, fy + 0.022f, fx - 0.008f, fy + 0.028f);
    }

    /* ---- 4. Broad Salmon Mouth, Upper Lip, Moving Lower Jaw & Pale Ventral Chin ---- */
    color2(d, 255, 162, 104, a);
    static const float ULIP_TOP[] = {
        -0.52f, -0.26f,  -0.43f, -0.20f,  -0.28f, -0.18f,  -0.10f, -0.20f,   0.07f, -0.25f,   0.21f, -0.34f
    };
    static const float ULIP_BOT[] = {
        -0.50f, -0.28f,  -0.39f, -0.24f,  -0.24f, -0.22f,  -0.07f, -0.24f,   0.09f, -0.29f,   0.20f, -0.36f
    };
    ak_poly(d, ULIP_TOP, 6, 0);
    ak_poly(d, ULIP_BOT, 6, 0);
    color2(d, 200, 80, 44, a);
    static const float MCORN[] = { 0.18f, -0.29f,  0.24f, -0.36f,  0.19f, -0.43f };
    ak_poly(d, MCORN, 3, 0);

    if (talk > 0.12f) {
        color2(d, 155, 42, 34, a * fminf(1.0f, talk * 1.4f));
        float cav[] = {
            -0.44f, -0.28f - o * 0.35f,
            -0.23f, -0.24f - o * 0.55f,
            -0.03f, -0.26f - o * 0.50f,
             0.14f, -0.33f - o * 0.25f,
        };
        ak_poly(d, cav, 4, 0);
    }

    /* Lower lip & pale cream-peach ventral Mon Calamari chin/jaw */
    color2(d, 255, 196, 142, a);
    float llip_t[] = {
        -0.49f, -0.29f - o * 0.25f,
        -0.38f, -0.27f - o * 0.85f,
        -0.22f, -0.26f - o,
        -0.05f, -0.28f - o * 0.95f,
         0.09f, -0.32f - o * 0.55f,
         0.19f, -0.36f - o * 0.15f,
    };
    float llip_b[] = {
        -0.46f, -0.35f - o * 0.45f,
        -0.28f, -0.34f - o * 0.90f,
        -0.07f, -0.35f - o * 0.88f,
         0.11f, -0.39f - o * 0.40f,
    };
    ak_poly(d, llip_t, 6, 0);
    ak_poly(d, llip_b, 4, 0);
    /* Smooth rounded jawline curving into rear cheek */
    float jaw[] = {
        -0.49f, -0.29f - o * 0.25f,
        -0.47f, -0.39f - jo,
        -0.38f, -0.47f - jo,
        -0.22f, -0.52f - jo,
        -0.01f, -0.53f - jo * 0.85f,
         0.19f, -0.49f - jo * 0.50f,
         0.34f, -0.40f - jo * 0.20f,
         0.42f, -0.24f,
    };
    ak_poly(d, jaw, 8, 0);

    /* ---- 5. Tapered Organic Mon Calamari Chin Barbels (Wattles) & Throat Gill Folds ---- */
    color2(d, 255, 180, 126, a * 0.95f);
    /* Soft curved, pointed-teardrop fleshy barbels sweeping gently back under the chin */
    float b1[] = { -0.39f, -0.47f - jo, -0.38f, -0.55f - jo, -0.34f, -0.58f - jo, -0.33f, -0.50f - jo };
    float b2[] = { -0.28f, -0.51f - jo, -0.26f, -0.62f - jo, -0.20f, -0.67f - jo, -0.19f, -0.59f - jo, -0.18f, -0.52f - jo };
    float b3[] = { -0.11f, -0.53f - jo * 0.9f, -0.09f, -0.63f - jo * 0.9f, -0.02f, -0.67f - jo * 0.9f, -0.01f, -0.59f - jo * 0.85f, 0.00f, -0.53f - jo * 0.85f };
    float b4[] = {  0.07f, -0.51f - jo * 0.65f,  0.10f, -0.59f - jo * 0.65f,  0.15f, -0.61f - jo * 0.6f,  0.16f, -0.50f - jo * 0.55f };
    ak_poly(d, b1, 4, 0); ak_poly(d, b2, 5, 0);
    ak_poly(d, b3, 5, 0); ak_poly(d, b4, 4, 0);

    /* Ribbed throat / gill folds sweeping cleanly below the barbels & up rear neck */
    color2(d, 215, 118, 72, a * 0.85f);
    static const float GF1[] = { -0.35f, -0.68f,  -0.08f, -0.73f,   0.22f, -0.71f,   0.46f, -0.63f };
    static const float GF2[] = {  0.20f, -0.60f,   0.34f, -0.57f,   0.47f, -0.51f };
    static const float GF3[] = {  0.26f, -0.47f,   0.38f, -0.44f,   0.49f, -0.39f };
    ak_poly(d, GF1, 4, 0); ak_poly(d, GF2, 3, 0); ak_poly(d, GF3, 3, 0);

    /* ---- 6. Crisp White ROTJ Rebel Admiral Uniform (flush to viewscreen bottom -1.27) ---- */
    color2(d, 238, 244, 255, a);
    /* High standing white mandarin collar */
    static const float COL_TOP[] = { -0.37f, -0.73f,  -0.21f, -0.77f,   0.02f, -0.79f,   0.28f, -0.76f,   0.48f, -0.70f };
    static const float COL_BOT[] = { -0.42f, -0.89f,  -0.21f, -0.94f,   0.04f, -0.95f,   0.30f, -0.92f,   0.53f, -0.86f };
    ak_poly(d, COL_TOP, 5, 0);
    ak_poly(d, COL_BOT, 5, 0);
    ak_line(d, -0.37f, -0.73f, -0.42f, -0.89f);
    ak_line(d,  0.48f, -0.70f,  0.53f, -0.86f);

    /* Broad authoritative Admiral shoulders & upper torso reaching v = -1.27 */
    static const float SH_L[] = { -0.42f, -0.89f,  -0.78f, -0.95f,  -1.08f, -1.04f,  -1.24f, -1.16f,  -1.30f, -1.27f };
    static const float SH_R[] = {  0.53f, -0.86f,   0.92f, -0.93f,   1.22f, -1.03f,   1.38f, -1.15f,   1.44f, -1.27f };
    ak_poly(d, SH_L, 5, 0);
    ak_poly(d, SH_R, 5, 0);

    /* Asymmetric ROTJ Admiral double-breasted diagonal front crossover */
    ak_line(d,  0.22f, -0.93f, -0.10f, -1.27f);
    ak_line(d, -0.34f, -0.92f, -0.42f, -1.27f);

    /* Subtle tailored uniform seams, shoulder yokes & inner collar shadow (cool steel blue) */
    color2(d, 145, 178, 225, a * 0.85f);
    static const float COL_IN[] = { -0.35f, -0.77f,  -0.16f, -0.81f,   0.08f, -0.82f,   0.32f, -0.79f,   0.46f, -0.74f };
    ak_poly(d, COL_IN, 5, 0);
    ak_line(d,  0.16f, -0.94f, -0.16f, -1.27f);
    ak_line(d, -0.84f, -0.97f, -0.92f, -1.27f);
    ak_line(d,  0.98f, -0.95f,  1.06f, -1.27f);
    ak_line(d, -0.42f, -0.89f, -0.86f, -1.03f);
    ak_line(d,  0.53f, -0.86f,  1.00f, -1.01f);
    ak_line(d,  0.22f, -0.93f,  0.28f, -1.27f);

    /* ---- 7. Authentic ROTJ Rebel Fleet Admiral Rank Plaque (left chest = viewer's right) ---- */
    color2(d, 195, 220, 250, a);
    ak_box(d, 0.44f, -1.14f, 0.82f, -0.99f);
    color2(d, 255, 65, 50, a);
    for (int k = 0; k < 4; k++) {
        float x0 = 0.465f + k * 0.086f;
        ak_box(d, x0, -1.055f, x0 + 0.062f, -1.012f);
    }
    color2(d, 75, 195, 255, a);
    for (int k = 0; k < 4; k++) {
        float x0 = 0.465f + k * 0.086f;
        ak_box(d, x0, -1.118f, x0 + 0.062f, -1.075f);
    }
    color2(d, 255, 215, 70, a * 0.9f);
    ak_line(d, 0.34f, -0.98f, 0.34f, -1.11f);
    ak_line(d, 0.38f, -0.98f, 0.38f, -1.11f);
}

/* ---- Imperial troopers at the Endor Shield Bunker ---------------------------
 * A plain flat figure, as the cabinet's frame budget wants (the detailed 3D
 * figure took 335 lines; on the screen they are tiny): white outline of the
 * helmet, torso, arms and legs (legs as closed outlines, not sticks), a dark
 * visor band, the gun. About 45 lines. The figure stands in its own x-y plane
 * and faces +z before `yaw` turns it; the levels turn it toward the player.
 * kind 0: standing / running with a rifle; kind 1: kneeling behind a heavy
 * blaster on a tripod; kind 2: a rocket launcher on the shoulder. run: 0..1 running (the legs scissor), t: seconds,
 * fire: muzzle flare, hit: white. */
static float st_rot[9];
static vec3  st_pos;
static float st_sc;
static float st_lx, st_lz, st_ly;   /* running: the body above the hips (st_ly) leans this much a unit up */

static vec3 st_pt(float x, float y, float z)
{
    if (y > st_ly) { x += st_lx * (y - st_ly); z += st_lz * (y - st_ly); }
    return vadd(st_pos, rot_apply(st_rot, v3(x * st_sc, y * st_sc, z * st_sc)));
}

/* a running leg (owner 2026-12-14: "the troopers need a proper walking
 * animation"): the classic run cycle - 40 % stance, the foot planted and
 * sliding back under the hip, 60 % swing, the heel kicking up and the foot
 * swinging forward - along the way it runs (mx, mz, in the figure's own
 * frame); the knee found by two-bone IK, bent forward. Hip at (hx, hy),
 * foot under it at x fx. Gives the knee and the foot. */
static void st_leg(float w, float hx, float hy, float fx, float mx, float mz, vec3 *knee, vec3 *foot)
{
    const float A = 0.36f, LIFT = 0.34f, L = 0.55f;   /* half stride, heel lift, thigh = shin */
    float u = w / 6.2831853f;
    u -= floorf(u);
    float along, lift;
    if (u < 0.4f) { along = A * (1.0f - 2.0f * u / 0.4f); lift = 0.0f; }
    else {
        float q = (u - 0.4f) / 0.6f;
        along = A * (-cosf(3.14159265f * q));
        lift = LIFT * sinf(3.14159265f * powf(q, 0.7f));   /* the heel up early, the foot reaching late */
    }
    vec3 h = v3(hx, hy, 0.0f);
    vec3 f = v3(fx + mx * along, lift, mz * along);
    vec3 b = vsub(f, h);
    float d = sqrtf(b.x * b.x + b.y * b.y + b.z * b.z);
    if (d > 1.98f * L) { b = vscale(b, 1.98f * L / d); d = 1.98f * L; f = vadd(h, b); }
    vec3 un = vscale(b, 1.0f / d);
    vec3 dir = v3(mx, 0.0f, mz);                       /* the knee bends forward */
    float k = dir.x * un.x + dir.y * un.y + dir.z * un.z;
    vec3 pp = vsub(dir, vscale(un, k));
    float pl = sqrtf(pp.x * pp.x + pp.y * pp.y + pp.z * pp.z);
    pp = pl > 1e-4f ? vscale(pp, 1.0f / pl) : v3(0.0f, 0.0f, 1.0f);
    float a = 0.5f * d, hh = sqrtf(fmaxf(0.0f, L * L - a * a));
    *knee = vadd(h, vadd(vscale(un, a), vscale(pp, hh)));
    *foot = f;
}

static void st_l(float x0, float y0, float z0, float x1, float y1, float z1)
{
    v3d_line(st_pt(x0, y0, z0), st_pt(x1, y1, z1));
}

/* a closed outline in the figure's plane (z = 0) */
static void st_poly(const float (*p)[2], int n)
{
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        st_l(p[i][0], p[i][1], 0.0f, p[j][0], p[j][1], 0.0f);
    }
}

void draw_trooper(vec3 pos, float yaw, float head, int kind, float run, float t, int fire, int hit)
{
    st_pos = pos;
    st_sc = 1.32f;
    rot_matrix(st_rot, yaw, 0.0f, 0.0f);
    v3d_new_obj();

    /* a little life at no cost in lines (owner 2026-12-10: no animation at all
     * any more; a middle way): standing, the weight shifts from foot to foot and
     * the shoulders breathe; a shot kicks the gun and the arms back. Running
     * (owner 2026-12-14): a real run cycle (st_leg) the way it runs (head, the
     * world heading, turned into the figure's frame: the body still faces us),
     * the hips dipping at each footfall, the body leaning into the run */
    int gait = run > 0.0f && kind != 1;
    float dy = kind == 1 ? -0.44f : 0.0f;   /* kneeling */
    float w = t * 13.0f;                    /* ~2 strides a second at 5.5 m/s */
    float mx = cosf(yaw) * sinf(head) - sinf(yaw) * cosf(head);   /* the heading in the figure's frame */
    float mz = sinf(yaw) * sinf(head) + cosf(yaw) * cosf(head);
    float bob = gait ? run * (-0.05f + 0.035f * cosf(2.0f * w)) : 0.0f;
    float idle = (1.0f - run) * (kind == 1 ? 0.3f : 1.0f);
    float ox = idle * 0.035f * sinf(t * 1.6f);              /* the upper body over one foot, then the other */
    float br = idle * 0.012f * sinf(t * 2.9f + 1.0f);       /* breath */
    float rc = fire ? -0.08f : 0.0f;                        /* recoil */
    float hy = 1.57f + dy + br + bob, sy = 1.49f + dy + br + bob, by = 1.02f + dy + bob;
    st_ly = by;
    st_lx = gait ? run * 0.16f * mx : 0.0f;
    st_lz = gait ? run * 0.16f * mz : 0.0f;
    int wr = hit ? 255 : 240, wg = hit ? 255 : 245, wb = 255;

    /* helmet: a rounded outline, the visor band across it */
    v3d_color(wr, wg, wb);
    {
        const float H[8][2] = {
            { ox - 0.07f, hy + 0.00f }, { ox + 0.07f, hy + 0.00f }, { ox + 0.15f, hy + 0.08f }, { ox + 0.15f, hy + 0.24f },
            { ox + 0.08f, hy + 0.34f }, { ox - 0.08f, hy + 0.34f }, { ox - 0.15f, hy + 0.24f }, { ox - 0.15f, hy + 0.08f }
        };
        st_poly(H, 8);
    }
    /* torso: shoulders to the waist */
    {
        const float T[6][2] = {
            { ox - 0.25f, sy }, { ox - 0.07f, sy + 0.04f }, { ox + 0.07f, sy + 0.04f }, { ox + 0.25f, sy },
            { 0.6f * ox + 0.17f, by }, { 0.6f * ox - 0.17f, by }
        };
        st_poly(T, 6);
        st_l(0.6f * ox - 0.17f, by + 0.07f, 0.0f, 0.6f * ox + 0.17f, by + 0.07f, 0.0f);     /* belt */
        vec3 q[4] = { st_pt(ox - 0.24f, sy, 0), st_pt(ox + 0.24f, sy, 0), st_pt(0.6f * ox + 0.17f, by, 0), st_pt(0.6f * ox - 0.17f, by, 0) };
        v3d_occlude_face(q, 4);
    }
    /* legs: each a closed outline, hip - knee - foot; standing, the knee of
     * the unweighted leg bends a little */
    for (int s = -1; s <= 1 && gait; s += 2) {             /* running: the same six lines a leg */
        vec3 kn, ft;
        st_leg(w + (s > 0 ? 3.14159265f : 0.0f), s * 0.10f, by, s * 0.13f, mx, mz, &kn, &ft);
        /* the outline's width across the leg, to the outside */
        float bx = ft.x - s * 0.10f, byy = ft.y - by;
        float wl = sqrtf(bx * bx + byy * byy);
        float wx = wl > 1e-4f ? byy / wl : 1.0f, wy = wl > 1e-4f ? -bx / wl : 0.0f;
        if (wx * s < 0) { wx = -wx; wy = -wy; }
        /* at the foot across the shin (a heel kicked up stays an ankle, not a spike) */
        float cx = ft.x - kn.x, cy = ft.y - kn.y, cl = sqrtf(cx * cx + cy * cy);
        float fx2 = cl > 1e-4f ? cy / cl : 1.0f, fy2 = cl > 1e-4f ? -cx / cl : 0.0f;
        if (fx2 * s < 0) { fx2 = -fx2; fy2 = -fy2; }
        vec3 L[6] = {
            v3(s * 0.17f, by, 0.0f), v3(kn.x + wx * 0.07f, kn.y + wy * 0.07f, kn.z),
            v3(ft.x + fx2 * 0.06f, ft.y + fy2 * 0.06f, ft.z), v3(ft.x - fx2 * 0.06f, ft.y - fy2 * 0.06f, ft.z),
            v3(kn.x - wx * 0.06f, kn.y - wy * 0.06f, kn.z), v3(s * 0.02f, by - 0.06f, 0.0f)
        };
        for (int i = 0; i < 6; i++) {
            int j = (i + 1) % 6;
            st_l(L[i].x, L[i].y, L[i].z, L[j].x, L[j].y, L[j].z);
        }
    }
    for (int s = -1; s <= 1 && !gait; s += 2) {
        float k = kind == 1 ? (s < 0 ? 0.30f : 0.0f) : 0.0f;    /* kneeling: one knee up, out */
        float fx = s * 0.14f;
        float kx = s * 0.13f + 0.5f * (fx - s * 0.14f) + s * k * 0.3f + 0.3f * ox;
        float bend = kind == 1 ? 0.0f : fmaxf(0.0f, -s * ox) * 0.9f;   /* the leg the weight is off */
        float ky = kind == 1 ? (s < 0 ? by - 0.25f : 0.12f) : 0.52f - bend;
        const float L[6][2] = {
            { 0.6f * ox + s * 0.17f, by }, { kx + s * 0.07f, ky }, { fx + s * 0.06f, 0.0f },
            { fx - s * 0.06f, 0.0f }, { kx - s * 0.06f, ky }, { 0.6f * ox + s * 0.02f, by - 0.06f }
        };
        st_poly(L, 6);
    }

    /* arms to the gun, each a thin closed outline (the launcher rests on the
     * right shoulder, the hands up at it) */
    float gy = kind == 1 ? 0.94f : kind == 2 ? (sy + 0.02f) : (sy - 0.30f);
    for (int s = -1; s <= 1; s += 2) {
        float hx = ox + rc + s * (kind == 1 ? 0.10f : kind == 2 ? 0.12f : 0.05f);
        float swing = gait ? -s * run * 0.03f * sinf(w) : 0.0f;   /* running: the gun rocks against the legs */
        const float A[4][2] = {
            { ox + s * 0.25f, sy - 0.01f }, { ox + s * 0.30f, sy - 0.10f },
            { hx + s * 0.03f, gy - 0.03f + swing }, { hx - s * 0.02f, gy + 0.04f + swing }
        };
        st_poly(A, 4);
    }

    /* the visor band and the gun, darker, drawn last over the white */
    if (!hit) v3d_color(72, 112, 182);
    st_l(ox - 0.13f, hy + 0.17f, 0.0f, ox + 0.13f, hy + 0.17f, 0.0f);
    st_l(ox - 0.11f, hy + 0.12f, 0.0f, ox + 0.11f, hy + 0.12f, 0.0f);
    v3d_color(hit ? 255 : 155, hit ? 255 : 180, hit ? 255 : 215);
    float gl = kind == 1 ? 0.62f : kind == 2 ? 0.58f : 0.42f;   /* the gun across the body, muzzle to the right */
    float gx = kind == 1 ? 0.0f : ox + rc;
    if (kind == 2) {                        /* a rocket launcher: a thick tube over the shoulder */
        const float G[4][2] = {
            { gx - 0.34f, gy + 0.00f }, { gx + gl, gy + 0.00f }, { gx + gl, gy + 0.13f }, { gx - 0.34f, gy + 0.13f }
        };
        st_poly(G, 4);
        st_l(gx + gl - 0.05f, gy - 0.03f, 0.0f, gx + gl - 0.05f, gy + 0.16f, 0.0f);    /* the muzzle ring */
        st_l(gx + 0.08f, gy, 0.0f, gx + 0.05f, gy - 0.12f, 0.0f);                       /* the grip */
    } else {
        const float G[4][2] = {
            { gx - 0.20f, gy - 0.03f }, { gx + gl, gy + 0.03f }, { gx + gl, gy + 0.08f }, { gx - 0.20f, gy + 0.04f }
        };
        st_poly(G, 4);
    }
    if (kind == 1) {                        /* the tripod */
        st_l(0.20f, gy - 0.01f, 0.0f, -0.05f, 0.0f, 0.0f);
        st_l(0.20f, gy - 0.01f, 0.0f,  0.45f, 0.0f, 0.0f);
        st_l(0.20f, gy - 0.01f, 0.0f,  0.20f, 0.0f, 0.0f);
    }
    if (fire) {
        v3d_color(255, kind == 2 ? 170 : 70, 50);
        float m = gx + gl + 0.10f, c = gy + (kind == 2 ? 0.065f : 0.04f), f = kind == 2 ? 1.6f : 1.0f;
        st_l(m - 0.12f * f, c, 0.0f, m + 0.12f * f, c, 0.0f);
        st_l(m, c - 0.12f * f, 0.0f, m, c + 0.12f * f, 0.0f);
        st_l(m - 0.08f * f, c - 0.08f * f, 0.0f, m + 0.08f * f, c + 0.08f * f, 0.0f);
        st_l(m - 0.08f * f, c + 0.08f * f, 0.0f, m + 0.08f * f, c - 0.08f * f, 0.0f);
        if (kind == 2) {                    /* the back blast */
            float bx = gx - 0.34f - 0.06f;
            st_l(bx, c, 0.0f, bx - 0.22f, c + 0.06f, 0.0f);
            st_l(bx, c, 0.0f, bx - 0.22f, c - 0.06f, 0.0f);
        }
    }
    v3d_no_obj();
}

/* ---- a shield generator tower around the Endor bunker -----------------------
 * A tapering pylon (16 m) with a projector dish on top; while it stands its
 * blue energy beam rises into the sky. hit: white flash; dmg 0..1: sparks
 * and a flickering beam as it is shot up. */
void draw_shield_gen(vec3 pos, float t, int hit, float dmg)
{
    float rot[9];
    rot_matrix(rot, 0.0f, 0.0f, 0.0f);
    v3d_new_obj();
    if (hit) v3d_color(255, 255, 255); else v3d_color(165, 182, 165);
    /* the pylon: square, 3.4 m at the foot, 1.5 m at 10 m */
    const float b = 1.7f, u = 0.75f, H = 10.0f;
    vec3 f[4] = { v3(-b, 0, -b), v3(b, 0, -b), v3(b, 0, b), v3(-b, 0, b) };
    vec3 c[4] = { v3(-u, H, -u), v3(u, H, -u), v3(u, H, u), v3(-u, H, u) };
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        v3d_line(vadd(pos, f[i]), vadd(pos, f[j]));
        v3d_line(vadd(pos, c[i]), vadd(pos, c[j]));
        v3d_line(vadd(pos, f[i]), vadd(pos, c[i]));
    }
    for (int k = 1; k < 4; k++) {           /* panel bands */
        float y = H * k / 4.0f, w = b + (u - b) * k / 4.0f;
        v3d_line(vadd(pos, v3(-w, y, -w)), vadd(pos, v3(w, y, -w)));
        v3d_line(vadd(pos, v3(w, y, -w)), vadd(pos, v3(w, y, w)));
        v3d_line(vadd(pos, v3(-w, y, -w)), vadd(pos, v3(-w, y, w)));
    }
    /* side fins */
    v3d_line(vadd(pos, v3(-b, 0, 0)), vadd(pos, v3(-3.2f, 0, 0)));
    v3d_line(vadd(pos, v3(-3.2f, 0, 0)), vadd(pos, v3(-1.0f, 6.5f, 0)));
    v3d_line(vadd(pos, v3(b, 0, 0)), vadd(pos, v3(3.2f, 0, 0)));
    v3d_line(vadd(pos, v3(3.2f, 0, 0)), vadd(pos, v3(1.0f, 6.5f, 0)));
    /* collar and the projector dish, tipped back toward the sky */
    vec3 hub = vadd(pos, v3(0, H + 1.2f, 0));
    v3d_line(vadd(pos, v3(0, H, 0)), hub);
    const int N = 12;
    vec3 prev = v3(0, 0, 0);
    for (int i = 0; i <= N; i++) {
        float a = 6.2831853f * i / N;
        vec3 r = v3(3.2f * cosf(a), 2.2f + 0.9f * sinf(a), 3.2f * sinf(a) * 0.55f);
        vec3 p = vadd(hub, r);
        if (i > 0) v3d_line(prev, p);
        if (i % 3 == 0) v3d_line(hub, p);
        prev = p;
    }
    v3d_occlude_box_m(pos, rot, 1.0f, -1.2f, 0.0f, -1.2f, 1.2f, H, 1.2f);
    v3d_no_obj();
    /* the energy: core lights in the pylon, the beam into the sky */
    int flick = ((int)(t * 14.0f)) & 1;
    if (dmg > 0.5f && ((int)(t * 23.0f) % 3) == 0) flick = 2;     /* failing */
    if (flick < 2) {
        v3d_color(flick ? 110 : 60, flick ? 245 : 200, 255);
        vec3 top = vadd(hub, v3(0, 3.2f, 0));
        v3d_line(top, vadd(top, v3(0, 70.0f, 0)));
        v3d_line(vadd(top, v3(-0.8f, 0, 0)), vadd(top, v3(-1.6f, 70.0f, 0)));
        v3d_line(vadd(top, v3(0.8f, 0, 0)), vadd(top, v3(1.6f, 70.0f, 0)));
        for (int r = 0; r < 3; r++) {
            float q = fmodf(t * 0.8f + r * 0.333f, 1.0f);
            vec3 cc = vadd(top, v3(0, 4.0f + q * 50.0f, 0));
            float rad = 1.2f + q * 1.6f;
            v3d_line(vadd(cc, v3(-rad, 0, 0)), vadd(cc, v3(0, 0, rad)));
            v3d_line(vadd(cc, v3(0, 0, rad)), vadd(cc, v3(rad, 0, 0)));
            v3d_line(vadd(cc, v3(rad, 0, 0)), vadd(cc, v3(0, 0, -rad)));
            v3d_line(vadd(cc, v3(0, 0, -rad)), vadd(cc, v3(-rad, 0, 0)));
        }
        v3d_color(70, 160, 255);
        for (int k = 0; k < 3; k++) {
            float y = 2.0f + 2.6f * k;
            v3d_line(vadd(pos, v3(-0.5f, y, -1.25f)), vadd(pos, v3(0.5f, y, -1.25f)));
        }
    }
    float q1 = fabsf(sinf(t * 91.7f)), q2 = sinf(t * 57.3f), q3 = fabsf(sinf(t * 33.1f));
    if (dmg > 0.0f && q1 < 0.15f + 0.5f * dmg) {             /* sparks off the damage */
        v3d_color(255, 220, 90);
        vec3 s = vadd(pos, v3(q2 * 1.2f, 3.0f + q3 * 7.0f, -1.3f));
        v3d_line(s, vadd(s, v3(q2 * 1.5f, q1 * 1.5f, -q3)));
    }
}

/* the bunker after it blew: a ring of broken walls, smoking */
void draw_bunker_ruin(vec3 pos, float t)
{
    v3d_new_obj();
    v3d_color(150, 120, 95);
    const int N = 14;
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * i / N, a1 = 6.2831853f * (i + 1) / N;
        float h0 = 0.6f + 1.8f * fabsf(sinf(i * 2.7f)), h1 = 0.6f + 1.8f * fabsf(sinf((i + 1) * 2.7f));
        vec3 p0 = vadd(pos, v3(12.0f * cosf(a0), 0, 7.0f * sinf(a0)));
        vec3 p1 = vadd(pos, v3(12.0f * cosf(a1), 0, 7.0f * sinf(a1)));
        v3d_line(p0, p1);
        v3d_line(p0, vadd(p0, v3(0, h0, 0)));
        v3d_line(vadd(p0, v3(0, h0, 0)), vadd(p1, v3(0, h1 * 0.6f, 0)));
    }
    v3d_no_obj();
    v3d_color(255, 120, 40);                /* embers */
    for (int k = 0; k < 6; k++) {
        float q = fmodf(t * 0.5f + k * 0.17f, 1.0f);
        vec3 e = vadd(pos, v3(9.0f * sinf(k * 1.9f), 1.0f + q * 9.0f, 5.0f * cosf(k * 2.3f)));
        v3d_line(e, vadd(e, v3(0.2f, 0.5f, 0)));
    }
}

/* ---- Waving Ewok (Wicket-style foreground portrait at Endor village) ------
 * Modeled after the classic Return of the Jedi Ewok: warm stitched leather
 * hood & scalloped shoulder cowl with two rounded furry teddy-bear ears poking
 * through the top, fluffy round face with bright amber eyes and upturned bear
 * snout, stocky furry torso with diagonal bandolier strap, wooden spear with
 * stone head & feathers in his right hand (viewer's left), and his furry left
 * arm raised high waving enthusiastically at the camera.
 * Local coordinates: (0, 0) at upper chest / collar; head y = +0.20..+1.06,
 * torso y = -1.05..+0.20, waving arm x = +0.52..+1.25. */
static void ew_occ_poly(float cx, float cy, float s, const float *xy, int n)
{
    float xs[8], ys[8];
    if (n > 8) n = 8;
    for (int i = 0; i < n; i++) {
        xs[i] = cx + xy[2 * i] * s * ASPECT;
        ys[i] = cy + xy[2 * i + 1] * s;
    }
    v3d_occlude_screen(xs, ys, n, 900.0f);
}

/* Transform a point on the waving forearm/paw rotated around elbow (0.82, 0.24) */
static void ew_wave_pt(float lx, float ly, float ang, float *ox, float *oy)
{
    float c = cosf(ang), si = sinf(ang);
    *ox = 0.82f + lx * c - ly * si;
    *oy = 0.24f + lx * si + ly * c;
}

void draw_ewok_occlude(float cx, float cy, float s, float wave)
{
    /* 1. Hood & head dome */
    static const float HEAD_OCC[] = {
        -0.46f, 0.22f,  -0.50f, 0.56f,  -0.38f, 0.84f,  -0.14f, 0.94f,
         0.14f, 0.94f,   0.38f, 0.84f,   0.50f, 0.56f,   0.46f, 0.22f,
    };
    ew_occ_poly(cx, cy, s, HEAD_OCC, 8);
    /* 2. Left & right bear ears poking through the hood */
    static const float LEAR_OCC[] = {
        -0.48f, 0.80f,  -0.48f, 0.97f,  -0.36f, 1.07f,  -0.21f, 1.02f,  -0.19f, 0.85f,
    };
    static const float REAR_OCC[] = {
         0.19f, 0.85f,   0.21f, 1.02f,   0.36f, 1.07f,   0.48f, 0.97f,   0.48f, 0.80f,
    };
    ew_occ_poly(cx, cy, s, LEAR_OCC, 5);
    ew_occ_poly(cx, cy, s, REAR_OCC, 5);
    /* 3. Broad draped cowl, shoulders & furry torso down past bottom of screen */
    static const float BODY_OCC[] = {
        -0.78f, -1.15f,  -0.84f, -0.30f,  -0.70f,  0.14f,  -0.44f,  0.26f,
         0.44f,  0.26f,   0.70f,  0.14f,   0.82f, -0.30f,   0.76f, -1.15f,
    };
    ew_occ_poly(cx, cy, s, BODY_OCC, 8);
    /* 4. Upper right arm (viewer's right) connecting shoulder to waving elbow */
    static const float UARM_OCC[] = {
         0.50f,  0.14f,   0.84f,  0.34f,   0.92f,  0.18f,   0.62f, -0.18f,
    };
    ew_occ_poly(cx, cy, s, UARM_OCC, 4);
    /* 5. Waving forearm & furry paw */
    float ang = -0.18f + 0.42f * wave;
    static const float FARM_LOC[] = {
        -0.13f, -0.04f,  -0.15f, 0.44f,  -0.20f, 0.68f,  -0.05f, 0.82f,
         0.14f,  0.80f,   0.22f, 0.62f,   0.14f, 0.42f,   0.13f, -0.04f,
    };
    float farm_occ[16];
    for (int i = 0; i < 8; i++)
        ew_wave_pt(FARM_LOC[2 * i], FARM_LOC[2 * i + 1], ang, &farm_occ[2 * i], &farm_occ[2 * i + 1]);
    ew_occ_poly(cx, cy, s, farm_occ, 8);
}

void draw_ewok(vp_dvg *d, float cx, float cy, float s, float t, float wave, float a)
{
    ak_cx = cx; ak_cy = cy; ak_s = s;
    float ang = -0.18f + 0.42f * wave;
    float sbob = 0.025f * sinf(t * 5.0f);     /* gentle spear bob */

    /* ---- 1. Wooden Ewok Spear (held in right hand, viewer's left) ---- */
    {
        float sx0 = -0.96f, sy0 = -1.10f + sbob;
        float sx1 = -0.78f, sy1 =  1.06f + sbob;
        float dx = sx1 - sx0, dy = sy1 - sy0;
        float len = sqrtf(dx * dx + dy * dy);
        float nx = -dy / len, ny = dx / len;      /* perpendicular across shaft */
        float ux = dx / len, uy = dy / len;       /* along shaft */
        /* Wooden shaft (two parallel grain edges), cleanly interrupted by his gripping paw */
        color2(d, 195, 130, 62, a);
        float p_lo = 0.295f, p_hi = 0.375f;        /* paw grip span along shaft */
        float lx0 = sx0 + dx * p_lo, ly0 = sy0 + dy * p_lo;
        float hx0 = sx0 + dx * p_hi, hy0 = sy0 + dy * p_hi;
        ak_line(d, sx0 - nx * 0.024f, sy0 - ny * 0.024f, lx0 - nx * 0.022f, ly0 - ny * 0.022f);
        ak_line(d, sx0 + nx * 0.024f, sy0 + ny * 0.024f, lx0 + nx * 0.022f, ly0 + ny * 0.022f);
        ak_line(d, hx0 - nx * 0.022f, hy0 - ny * 0.022f, sx1 - nx * 0.020f, sy1 - ny * 0.020f);
        ak_line(d, hx0 + nx * 0.022f, hy0 + ny * 0.022f, sx1 + nx * 0.020f, sy1 + ny * 0.020f);
        /* Leather lashings below spearhead */
        color2(d, 235, 165, 85, a);
        for (int k = 0; k < 3; k++) {
            float b = 0.84f + 0.035f * k;
            float px = sx0 + dx * b, py = sy0 + dy * b;
            ak_line(d, px - nx * 0.036f, py - ny * 0.036f, px + nx * 0.036f, py + ny * 0.036f);
        }
        /* Two fluttering feathers tied under the spearhead */
        color2(d, 255, 215, 95, a * 0.92f);
        float fx = sx0 + dx * 0.85f, fy = sy0 + dy * 0.85f;
        float fw = 0.03f * sinf(t * 7.5f);
        ak_line(d, fx - nx * 0.03f, fy, fx - 0.14f, fy - 0.11f + fw);
        ak_line(d, fx - 0.14f, fy - 0.11f + fw, fx - 0.10f, fy - 0.16f + fw);
        ak_line(d, fx - 0.10f, fy - 0.16f + fw, fx - nx * 0.03f, fy - 0.04f);
        ak_line(d, fx + nx * 0.03f, fy, fx + 0.11f, fy - 0.13f - fw);
        ak_line(d, fx + 0.11f, fy - 0.13f - fw, fx + 0.06f, fy - 0.17f - fw);
        ak_line(d, fx + 0.06f, fy - 0.17f - fw, fx + nx * 0.03f, fy - 0.04f);
        /* Chipped stone leaf-shaped spearhead */
        color2(d, 215, 225, 235, a);
        float tipx = sx1 + ux * 0.28f, tipy = sy1 + uy * 0.28f;
        float mx = sx1 + ux * 0.10f, my = sy1 + uy * 0.10f;
        ak_line(d, sx1 - nx * 0.025f, sy1 - ny * 0.025f, mx - nx * 0.095f, my - ny * 0.095f);
        ak_line(d, mx - nx * 0.095f, my - ny * 0.095f, tipx, tipy);
        ak_line(d, tipx, tipy, mx + nx * 0.095f, my + ny * 0.095f);
        ak_line(d, mx + nx * 0.095f, my + ny * 0.095f, sx1 + nx * 0.025f, sy1 + ny * 0.025f);
        ak_line(d, sx1, sy1, tipx, tipy);          /* central stone ridge */
    }

    /* ---- 2. Rounded Teddy-Bear Ears poking out of the top of the hood ---- */
    color2(d, 195, 118, 56, a);
    /* Left ear (viewer's left) */
    ak_arc(d, -0.35f, 0.90f, 0.155f, 0.165f, 0.35f, 3.55f, 9);
    /* Right ear (viewer's right) */
    ak_arc(d,  0.35f, 0.90f, 0.155f, 0.165f, -0.41f, 2.79f, 9);
    /* Inner ear hollows + fluffy ear-tufts */
    color2(d, 145, 78, 36, a * 0.9f);
    ak_arc(d, -0.34f, 0.90f, 0.085f, 0.090f, 0.55f, 3.30f, 6);
    ak_arc(d,  0.34f, 0.90f, 0.085f, 0.090f, -0.16f, 2.59f, 6);

    /* ---- 3. Iconic Stitched Leather Hood & Draped Shoulder Cowl ---- */
    color2(d, 238, 168, 86, a);
    /* Outer hood silhouette: dome top, cheek drape, flared ragged shawl over shoulders */
    static const float HOOD_OUT[] = {
        -0.21f,  0.90f,  -0.08f,  0.95f,   0.08f,  0.95f,   0.21f,  0.90f,  /* crown between ears */
    };
    ak_poly(d, HOOD_OUT, 4, 0);
    /* Left side of hood + shawl drape */
    static const float HOOD_L[] = {
        -0.46f,  0.77f,  -0.52f,  0.60f,  -0.52f,  0.40f,  -0.48f,  0.24f,
        -0.64f,  0.14f,  -0.76f, -0.02f,  -0.78f, -0.22f,
    };
    ak_poly(d, HOOD_L, 7, 0);
    /* Right side of hood + shawl drape */
    static const float HOOD_R[] = {
         0.46f,  0.77f,   0.52f,  0.60f,   0.52f,  0.40f,   0.48f,  0.24f,
         0.64f,  0.14f,   0.74f,  0.00f,   0.70f, -0.18f,
    };
    ak_poly(d, HOOD_R, 7, 0);
    /* Scalloped / ragged leather cowl hem across chest (very Wicket!) */
    static const float COWL_HEM[] = {
        -0.78f, -0.22f,  -0.60f, -0.28f,  -0.45f, -0.20f,  -0.28f, -0.31f,
        -0.12f, -0.24f,   0.00f, -0.33f,   0.14f, -0.24f,   0.30f, -0.30f,
         0.48f, -0.21f,   0.70f, -0.18f,
    };
    ak_poly(d, COWL_HEM, 10, 0);
    /* Inner hood face-opening (classic rounded teardrop gathered under chin) */
    static const float HOOD_IN[] = {
         0.00f,  0.17f,  -0.16f,  0.22f,  -0.31f,  0.34f,  -0.37f,  0.50f,
        -0.34f,  0.67f,  -0.20f,  0.79f,   0.00f,  0.83f,   0.20f,  0.79f,
         0.34f,  0.67f,   0.37f,  0.50f,   0.31f,  0.34f,   0.16f,  0.22f,
         0.00f,  0.17f,
    };
    ak_poly(d, HOOD_IN, 13, 0);
    /* Hood ear-slit rims */
    ak_line(d, -0.47f, 0.77f, -0.21f, 0.89f);
    ak_line(d,  0.47f, 0.77f,  0.21f, 0.89f);
    /* Leather knot & two dangling hood-tie cords under the chin */
    color2(d, 255, 198, 110, a);
    ak_arc(d, 0.00f, 0.13f, 0.045f, 0.036f, 0.0f, 6.2831853f, 6);
    ak_line(d, -0.02f, 0.10f, -0.09f, -0.09f);
    ak_line(d,  0.02f, 0.10f,  0.08f, -0.11f);
    /* Iconic rough hand-stitched hood seams & cowl folds */
    color2(d, 175, 108, 48, a * 0.9f);
    ak_line(d, 0.00f, 0.83f, 0.00f, 0.95f);       /* center crown seam */
    ak_line(d, -0.35f, 0.56f, -0.51f, 0.54f);
    ak_line(d,  0.35f, 0.56f,  0.51f, 0.54f);
    ak_line(d, -0.30f, 0.28f, -0.49f, 0.14f);
    ak_line(d,  0.30f, 0.28f,  0.49f, 0.14f);
    /* Little X / tick stitches along the brow & cowl seams */
    for (int k = -2; k <= 2; k++) {
        float sx = 0.09f * k;
        float sy = 0.865f - 0.014f * k * k;
        ak_line(d, sx, sy - 0.025f, sx, sy + 0.025f);
    }
    ak_line(d, -0.42f, 0.42f, -0.47f, 0.39f);
    ak_line(d, -0.41f, 0.34f, -0.46f, 0.31f);
    ak_line(d,  0.42f, 0.42f,  0.47f, 0.39f);
    ak_line(d,  0.41f, 0.34f,  0.46f, 0.31f);
    ak_line(d, -0.26f, -0.02f, -0.36f, -0.22f);   /* cowl drape folds */
    ak_line(d,  0.26f, -0.02f,  0.35f, -0.22f);

    /* ---- 4. Fluffy Round Ewok Face: Fur Cheeks, Glossy Eyes, Snout & Smile ---- */
    /* Fluffy cheek & brow fur contours inside the hood */
    color2(d, 215, 148, 88, a * 0.92f);
    static const float FUR_L[] = {
        -0.28f, 0.64f,  -0.33f, 0.55f,  -0.29f, 0.48f,  -0.32f, 0.40f,  -0.24f, 0.32f,
    };
    static const float FUR_R[] = {
         0.28f, 0.64f,   0.33f, 0.55f,   0.29f, 0.48f,   0.32f, 0.40f,   0.24f, 0.32f,
    };
    ak_poly(d, FUR_L, 5, 0);
    ak_poly(d, FUR_R, 5, 0);
    /* Soft brow arches & forehead fur tuft */
    ak_line(d, -0.24f, 0.68f, -0.11f, 0.71f);
    ak_line(d,  0.11f, 0.71f,  0.24f, 0.68f);
    ak_line(d, -0.05f, 0.76f,  0.00f, 0.72f);
    ak_line(d,  0.00f, 0.72f,  0.05f, 0.76f);

    /* Big expressive glossy dark-amber Ewok eyes (blinking naturally) */
    int blink = fmodf(t + 0.9f, 3.6f) > 3.45f;
    for (int side = -1; side <= 1; side += 2) {
        float ex = 0.155f * side, ey = 0.585f;
        if (blink) {
            color2(d, 255, 200, 90, a);
            ak_line(d, ex - 0.068f, ey, ex, ey + 0.022f);
            ak_line(d, ex, ey + 0.022f, ex + 0.068f, ey);
        } else {
            /* Outer warm amber iris */
            color2(d, 255, 195, 65, a);
            ak_arc(d, ex, ey, 0.068f, 0.062f, 0.0f, 6.2831853f, 10);
            /* Deep dark pupil ring */
            color2(d, 175, 88, 30, a);
            ak_arc(d, ex, ey, 0.036f, 0.034f, 0.0f, 6.2831853f, 8);
            /* Crisp bright white specular catchlight (brings him to life!) */
            color2(d, 255, 255, 245, a);
            ak_line(d, ex - 0.026f, ey + 0.024f, ex - 0.008f, ey + 0.024f);
            ak_line(d, ex - 0.017f, ey + 0.015f, ex - 0.017f, ey + 0.033f);
        }
    }

    /* Distinctive cute rounded bear-nose / snout & happy welcoming smile */
    color2(d, 245, 175, 115, a);
    /* Lighter furry muzzle pad around nose & mouth */
    ak_arc(d, 0.00f, 0.40f, 0.145f, 0.115f, -2.5f, -0.64f, 6);
    /* Cute dark button nose */
    color2(d, 255, 140, 75, a);
    static const float NOSE[] = {
        -0.068f, 0.465f,  -0.025f, 0.495f,   0.025f, 0.495f,   0.068f, 0.465f,
         0.048f, 0.422f,   0.000f, 0.408f,  -0.048f, 0.422f,
    };
    ak_poly(d, NOSE, 7, 1);
    ak_line(d, -0.026f, 0.455f, -0.014f, 0.445f);    /* nostrils */
    ak_line(d,  0.026f, 0.455f,  0.014f, 0.445f);
    /* Happy upturned Ewok grin + little philtrum line */
    color2(d, 255, 215, 130, a);
    ak_line(d, 0.00f, 0.408f, 0.00f, 0.365f);
    static const float SMILE[] = {
        -0.115f, 0.375f,  -0.060f, 0.335f,   0.000f, 0.328f,   0.060f, 0.335f,   0.115f, 0.375f,
    };
    ak_poly(d, SMILE, 5, 0);
    /* Little happy open-mouth shadow curve & chin fluff */
    color2(d, 180, 95, 45, a * 0.85f);
    ak_line(d, -0.055f, 0.335f, 0.00f, 0.295f);
    ak_line(d,  0.00f,  0.295f, 0.055f, 0.335f);

    /* ---- 5. Stocky Furry Torso, Chest Fur & Diagonal Leather Strap ---- */
    color2(d, 190, 115, 54, a);
    /* Torso sides extending past bottom of screen */
    static const float TORSO_L[] = {
        -0.74f, -0.24f,  -0.80f, -0.52f,  -0.75f, -0.82f,  -0.78f, -1.12f,
    };
    static const float TORSO_R[] = {
         0.68f, -0.18f,   0.76f, -0.48f,   0.74f, -0.80f,   0.76f, -1.12f,
    };
    ak_poly(d, TORSO_L, 4, 0);
    ak_poly(d, TORSO_R, 4, 0);
    /* Left furry arm & fist gripping the wooden spear */
    static const float LARM[] = {
        -0.74f, -0.26f,  -0.96f, -0.34f,  -0.98f, -0.52f,  -0.80f, -0.58f,
    };
    ak_poly(d, LARM, 4, 0);
    color2(d, 225, 150, 82, a);
    /* Cute furry paw wrapped around the spear shaft */
    ak_arc(d, -0.89f, -0.38f + sbob, 0.095f, 0.085f, 0.0f, 6.2831853f, 8);
    /* Diagonal woven leather bandolier strap across chest */
    color2(d, 235, 165, 85, a * 0.92f);
    ak_line(d, -0.48f, -0.24f,  0.58f, -0.86f);
    ak_line(d, -0.36f, -0.28f,  0.66f, -0.76f);
    /* Fluffy chest & belly fur strokes */
    color2(d, 165, 96, 44, a * 0.85f);
    ak_line(d, -0.22f, -0.46f, -0.14f, -0.56f);
    ak_line(d, -0.14f, -0.56f, -0.05f, -0.47f);
    ak_line(d,  0.12f, -0.48f,  0.22f, -0.58f);
    ak_line(d,  0.22f, -0.58f,  0.30f, -0.49f);
    ak_line(d, -0.32f, -0.72f, -0.22f, -0.82f);
    ak_line(d,  0.00f, -0.74f,  0.08f, -0.85f);

    /* ---- 6. Raised Enthusiastically Waving Arm & Furry Ewok Paw ---- */
    /* Upper arm reaching from right shoulder seamlessly to the waving elbow pivot */
    color2(d, 195, 118, 56, a);
    {
        float fl0x, fl0y, fr0x, fr0y;
        ew_wave_pt(-0.09f,  0.02f, ang, &fl0x, &fl0y);
        ew_wave_pt( 0.11f, -0.04f, ang, &fr0x, &fr0y);
        ak_line(d, 0.62f,  0.12f, fl0x, fl0y);
        ak_line(d, 0.68f, -0.16f, fr0x, fr0y);
        /* Outer & inner forearm contours */
        static const float FL[] = { -0.09f, 0.02f,  -0.13f, 0.26f,  -0.10f, 0.46f };
        static const float FR[] = {  0.11f, -0.04f,  0.15f, 0.24f,   0.11f, 0.46f };
        float px, py, qx, qy;
        for (int i = 0; i < 2; i++) {
            ew_wave_pt(FL[2 * i], FL[2 * i + 1], ang, &px, &py);
            ew_wave_pt(FL[2 * i + 2], FL[2 * i + 3], ang, &qx, &qy);
            ak_line(d, px, py, qx, qy);
            ew_wave_pt(FR[2 * i], FR[2 * i + 1], ang, &px, &py);
            ew_wave_pt(FR[2 * i + 2], FR[2 * i + 3], ang, &qx, &qy);
            ak_line(d, px, py, qx, qy);
        }
        /* Open friendly furry paw (thumb + 3 rounded fingers waving!) */
        color2(d, 232, 162, 92, a);
        static const float PAW[] = {
            -0.10f, 0.46f,
            -0.19f, 0.54f,  -0.21f, 0.63f,  -0.14f, 0.66f,  -0.09f, 0.60f,  /* thumb */
            -0.11f, 0.74f,  -0.06f, 0.80f,  -0.02f, 0.74f,                  /* index */
             0.00f, 0.66f,   0.02f, 0.78f,   0.07f, 0.81f,   0.10f, 0.74f,  /* middle */
             0.10f, 0.65f,   0.16f, 0.73f,   0.20f, 0.68f,   0.16f, 0.58f,  /* ring/pinky */
             0.11f, 0.46f,
        };
        int np = (int)(sizeof PAW / sizeof PAW[0]) / 2;
        ew_wave_pt(PAW[0], PAW[1], ang, &px, &py);
        for (int i = 1; i < np; i++) {
            ew_wave_pt(PAW[2 * i], PAW[2 * i + 1], ang, &qx, &qy);
            ak_line(d, px, py, qx, qy);
            px = qx; py = qy;
        }
        /* Cute paw-pad arc in the palm */
        color2(d, 175, 102, 48, a * 0.9f);
        float c0x, c0y, c1x, c1y;
        ew_wave_pt(-0.06f, 0.54f, ang, &c0x, &c0y);
        ew_wave_pt( 0.00f, 0.58f, ang, &c1x, &c1y);
        ak_line(d, c0x, c0y, c1x, c1y);
        ew_wave_pt( 0.07f, 0.54f, ang, &c0x, &c0y);
        ak_line(d, c1x, c1y, c0x, c0y);
    }
}
