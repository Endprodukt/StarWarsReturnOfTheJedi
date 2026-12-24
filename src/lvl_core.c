/* lvl_core.c - level 3: the run into the station's core.
 *
 * Down a long square shaft inside the unfinished station: like the trench of
 * the old game, but with the station's own blockades. The yoke moves the
 * ship about the shaft; the thumb buttons roll it about its own axis, and
 * some blockades let it through only the right way up:
 *
 *   beams across or up, shutter walls with one opening, rotating cross-arms,
 *   slots (level, upright, slanted, from wave 3 turning) that the ship fits
 *   only rolled to their angle, cross-shaped openings (level through the
 *   arm across, upright through the arm up), and tubes that must be flown
 *   through centered.
 *
 * It opens as the 1983 game ends its space wave: the Death Star (our DS-II)
 * ahead, growing until it fills the view, then down into a shaft's mouth.
 * From wave 3 a TIE chase, as in the film (owner 2026-12-15: no wall guns):
 * fighters come up from behind, pass, and fly on ahead of the ship, shooting
 * back at it; they keep to the openings, and now and then one misjudges a
 * blockade and blows up on it.
 * At the end, the reactor chamber, as the 1983 trench's exhaust port
 * (WSMAIN PHEBS, WSLAZR CLBLZ, WSGUNS FRPTGN; owner 2026-12-15: "one chance,
 * timed"): the ship flies on, the reactor turns, and its port faces the ship
 * once on the way in. A laser on the port sends two proton torpedoes (1983's
 * turquoise tip picture) home into it; nothing else counts. Not away by the
 * time the ship is PORT_DEC from the core: missed, a shield lost, R2 swears,
 * and back up the shaft (SETBACK) to try again; the first pass's hit earns a
 * bonus, a later one only the level. Then, from
 * outside, the Death Star blows up as in the 1983 game (WSXPLD's circles and
 * rings, from its own vector ROM circle and arithmetic) and the Millennium
 * Falcon comes flying out of it, toward us.
 */
#include "game.h"
#include "fireball_rom.h"

#include <stdio.h>
#include <string.h>

#define HW 10.0f            /* the shaft's half width */
#define HH 7.0f             /* and half height */
#define RING 12.0f          /* frame rings every 12 m */
#define MAX_OB 24
#define MAX_PU 4
#define FAL_L 2.0f          /* the Falcon's half span here (its model at 0.34) */
#define FAL_T 0.45f         /* and half thickness */
#define ROLL_RATE 2.6f      /* rad/s with a thumb button held */

enum { OB_BARH, OB_BARV, OB_DOOR, OB_ROTOR, OB_TURRET, OB_SLOT, OB_CROSS, OB_TUBE };

typedef struct { float x0, y0, x1, y1; } rect;
typedef struct {
    int live, type, hit, hp, nr;
    float z, ang, spin, fire_t, hit_t;
    rect r[8];              /* blocking rectangles in the cross-section */
    float tx, ty;           /* turret: on the wall at (tx, ty); slot/cross/tube: the center */
    float len, wid;         /* slot: half length and width; tube: length and radius */
    unsigned rs;            /* turret: its own firing sequence (prnd) */
    float vx, vy, lx, ly;   /* door / slot drifting (later waves): its speed, how far it may go */
    float gw, gh;           /* door: the opening's half width and height */
} obst;
typedef struct {
    int live, mode, doom;   /* doom: it will miss the opening ahead and hit the wall */
    float x, y, z, t, fire_t, hit_t;
    float roll, judged_z, ex, ey;   /* its roll; the obstacle last judged; the miss's error */
    unsigned rs;
} pursuer;
#define TIE_MISS 0.07f      /* the chance a TIE misjudges an opening (crnd): not all get through */

static obst    ob[MAX_OB];
static pursuer pu[MAX_PU];
static float   px, py, pz, speed, spawn_z, length, pu_t, won_t, core_hit_t;
static float   roll, roll_v;
static float   bank_vx;       /* the sideways speed the view banks with, smoothed */
static int     rnd, core_dead, wall_hits;
static int     stg;           /* what the shaft holds, by the wave (owner, 2026-12-06): 1-4, 5th on 6 */
static int     roll_hint;     /* round 2: the roll explained once, at the first upright slot */
/* As 1983 (WSBASE.MAC: the trench by BS.WAV alone, its guns by WV.HRD;
 * owner, 2026-12-07): the shaft itself goes by the wave, the settings'
 * difficulty only by how its guns fire. rk = wave_pace(wrd): how tight and
 * close the shaft's things come, by the wave. hk = wave_pace(rnd): the
 * fighters from behind, by gh. gh (0-7): the wall guns as TGPROB, the shots
 * in flight as TGNBS - but not by W.hard, which is at 5-8 by wave 3 whatever
 * the setting: 2 x the settings' difficulty + 0/1/2 for waves 3/4/5 on
 * (owner, 2026-12-07: the setting must show, wave 5 not that fierce). What the
 * shaft holds goes by the wave itself (stg; owner, 2026-12-06: first learn to
 * roll, then roll under fire): wave 1 nothing to roll for, no guns; wave 2 the
 * roll (slots upright and level, crosses), still no guns; wave 3 the guns on
 * top; wave 4 on the diagonal slots and rotors (no turning slots: owner,
 * 2026-12-07, far too hard). */
static float   rk, hk;
static int     wrd, gh;
static vp_voice hum;
static sfx_vloop engine;     /* the Falcon's engines (film samples only) */

/* the finale */
static int     fin;          /* 0 no, 1 the chamber blows, 2 the Death Star from outside, 3 it explodes */
static float   fin_t, fx_acc, fal_t;
static unsigned short dt_scl, dt_stp;   /* DX1: the Death Star's scale and step */
static int     xp_phs;
static unsigned short xp_cnt;
typedef struct { unsigned short u; unsigned char col, dim; } xcirc;
static xcirc   xl[260];
static int     xn, fal_on, fal_sound;

static float core_z(void) { return length + 90.0f; }

/* the reactor's port, on its turning drum (1983's exhaust port: three
 * squares, green base, turquoise berm, red hole, 0x100 : 0xA0 : 0x60; its
 * laser square twice the base, +-0x200). It turns with the ship's way, not
 * the clock: it faces the ship squarely PORT_FACE from the core, and once
 * only on the way in (the turn takes port_period; seen within some 72 degrees
 * of facing: a third of it, 3 s in wave 1, about 2 s by wave 5) */
#define CORE_S    1.6f          /* the reactor's size (1 till 2026-12-15: its port too small to see) */
#define PORT_R    (5.9f * CORE_S)   /* off the drum's axis (its box 5.8) */
#define PORT_HALF 3.2f          /* the base's half side: half the drum's face */
#define PORT_HIT  4.5f          /* the laser's reach round it */
#define PORT_FACE 150.0f        /* m from the core: facing the ship */
#define PORT_SEEN (0.30f + 0.12f * (rk - 1.0f))   /* how far round it may face and still be shot:
                                 * +-72 degrees in wave 1, +-58 in wave 6 */
#define PORT_DEC  60.0f         /* m from the core: hit or missed (1983: 0x800 past the port) */
#define SETBACK   300.0f        /* missed: back to this far before the shaft's end */
static int     torp_on;         /* 0 not yet, 1 the torpedoes on their way, 2 in */
static int     misses, port_hint;
static vec3    torp_from, torp_p[2];
static float   torp_z;

/* one turn in 2 s (9 s down to 6.4 s till 2026-12-16, the owner: too easy): at
 * 42 m/s it faces the ship every 84 m - at 234, 150 and 66 m, the last cut
 * short by the decision at 60 m: two or three chances, ~0.8 s each */
static float port_period(void) { return 2.0f; }
static float port_yaw(void)
{
    return 6.28318f * (pz - (core_z() - PORT_FACE)) / (speed * port_period());
}
/* where the port is; *facing: 1 square to the ship, <= 0 round the back */
static vec3 port_pos(float *facing)
{
    float rot[9];
    rot_matrix(rot, port_yaw(), 0.0f, 0.0f);
    vec3 n = rot_apply(rot, v3(0.0f, 0.0f, -1.0f));
    if (facing) *facing = -n.z;
    return vadd(v3(0.0f, 0.0f, core_z()), vscale(n, PORT_R));
}

/* the approach before the shaft (moved here from the end of the space wave) */
#define APPR_LEN 5.4f
#define MOUTH_U (-0.16f)        /* the shaft's mouth on the station's disc (in its radii) */
#define MOUTH_V 0.18f
#define MOUTH_W 0.020f          /* its half width */
static float   appr_t;

static float ap_jit(int i, int k)
{
    float s = sinf(i * 37.719f + k * 91.133f + 3.1f) * 43758.547f;
    return s - floorf(s);
}

/* a rectangle on the screen, half sizes (w, h) */
static void ap_rect(float x, float y, float w, float h, int r, int g, int b, float k)
{
    if (x + w < 0 || x - w > SCR_MAX || y + h < 0 || y - h > SCR_MAX) return;
    v3d_line_screen(x - w, y - h, x + w, y - h, 0.00001f, r, g, b, k);
    v3d_line_screen(x + w, y - h, x + w, y + h, 0.00001f, r, g, b, k);
    v3d_line_screen(x + w, y + h, x - w, y + h, 0.00001f, r, g, b, k);
    v3d_line_screen(x - w, y + h, x - w, y - h, 0.00001f, r, g, b, k);
}

static void draw_shaft(float z0, float rz, float end);
static void spawn_obstacles(void);

static void draw_approach(vp_dvg *d)
{
    float u = appr_t / APPR_LEN;
    /* one flight, from far out to the shaft's mouth: the station grows steadily
     * (each second the same factor), the mouth swings from the side to dead
     * ahead as we turn in, and the surface's plating comes up in finer and
     * finer detail until the mouth swallows the view */
    float r = 270.0f * expf(6.2f * powf(u, 1.2f));
    float e = fminf(1.0f, u / 0.72f);
    e = e * e * (3.0f - 2.0f * e);
    float bank = 0.30f * sinf(fminf(1.0f, u / 0.72f) * 3.14159f);      /* the turn in */
    float mx = SCR_CX + (1.0f - e) * 620.0f, my = SCR_CY + (1.0f - e) * 470.0f - 140.0f * bank;
    float cx = mx - MOUTH_U * r * ASPECT, cy = my - MOUTH_V * r;
    /* the stars, not through the station nor the moon (owner: it looked hollow) */
    stars_hide_disc(cx, cy, r);
    if (r < 3200.0f) stars_hide_disc(SCR_CX - 1250.0f, SCR_CY - 900.0f, 1840.0f);
    stars_draw(d, 0.0f, 0.0f, 0.0f, 1.0f + 1.6f * u, W.time);   /* (faded in by draw_play's color2_scale) */
    v3d_set_fade(fminf(1.0f, appr_t / 0.5f));
    camera c = { 0 };
    c.focal = 2300.0f;
    cam_set(&c, v3(0, 0, 0), 0, 0, 0);
    v3d_begin(d, &c);
    /* the forest moon behind it, huge and still, until the station covers it */
    if (r < 3200.0f)
        draw_endor2d(d, SCR_CX - 1250.0f, SCR_CY - 900.0f, 1840.0f, 0.80f * fminf(1.0f, (3200.0f - r) / 1200.0f), cx, cy, r);
    draw_station2d(d, cx, cy, r, 0.95f, W.time);

    /* the fly-in: once the mouth is dead ahead, the real shaft takes over,
     * seen from as far out as makes its entrance the drawn mouth's size (or,
     * nearer the end, from where the run's speed puts us), so the camera
     * arrives at the run's start as the approach ends: no cut to the tunnel */
    float D = fminf(c.focal * HH / (MOUTH_W * r), speed * (APPR_LEN - appr_t));
    float hh3 = D > 0.05f ? c.focal * HH / D : 1e9f;
    int fly_in = u > 0.72f;
    float m_w = MOUTH_W * r * HW / HH, m_h = MOUTH_W * r;      /* the shaft's own shape */
    if (fly_in) { m_w = fmaxf(m_w, hh3 * HW / HH); m_h = fmaxf(m_h, hh3); }

    /* the plating round the mouth: six rings of panels, each ring 0.4 the size
     * of the one before, each seen while it is a fair size on the screen */
    for (int L = 0; L < 6; L++) {
        float sc = 0.20f * powf(0.40f, (float)L) * r;         /* the ring's reach on the screen */
        if (sc < 260.0f || sc > 26000.0f) continue;
        float k = 0.55f * fminf(1.0f, (sc - 260.0f) / 500.0f);
        for (int i = 0; i < 12; i++) {
            float a = 2.0f * ap_jit(L * 16 + i, 0) - 1.0f, b = 2.0f * ap_jit(L * 16 + i, 1) - 1.0f;
            if (fabsf(a) < 0.42f && fabsf(b) < 0.42f) continue;       /* the next ring's ground */
            float w = (0.05f + 0.13f * ap_jit(L * 16 + i, 2)) * sc * ASPECT;
            float h = (0.04f + 0.10f * ap_jit(L * 16 + i, 3)) * sc;
            float x = mx + a * sc * ASPECT, y = my + b * sc;
            /* none over the shaft's mouth: the smaller rings' panels stood in
             * the dark of the shaft (owner, 2026-12-05: unclean lines) */
            if (fabsf(x - mx) - w < m_w * ASPECT && fabsf(y - my) - h < m_h) continue;
            if (i % 3 == 0) ap_rect(x, y, w, h, 215, 220, 230, k);
            else            ap_rect(x, y, w, h, 125, 130, 145, k);
            if (i % 4 == 1) ap_rect(x, y, w * 0.45f, h * 0.45f, 125, 130, 145, k);
        }
    }
    if (fly_in) {
        camera c3 = W.cam;
        c3.focal = c.focal;
        cam_set(&c3, v3(0.0f, 0.0f, -D), 0.0f, 0.0f, 0.0f);
        v3d_camera(&c3);
        draw_shaft(0.0f, 0.0f, fminf(c3.fog_far - D, length));
        v3d_camera(&c);
    }
    /* the mouth: a square shaft, its walls running in to the dark */
    if (!fly_in) {
        float hw = MOUTH_W * r * ASPECT * HW / HH, hh = MOUTH_W * r;
        if (hh > 14.0f) {
            float k = fminf(1.0f, (hh - 14.0f) / 60.0f);
            static const float Q[4] = { 1.0f, 0.66f, 0.42f, 0.25f };
            for (int i = 0; i < 4; i++) {
                if (hh * Q[i] < 10.0f) break;
                ap_rect(mx, my, hw * Q[i], hh * Q[i], 70, 120, 255, k * (1.0f - 0.2f * i));
            }
            if (hh > 120.0f)
                for (int q = 0; q < 4; q++) {
                    float sx = (q & 1) ? 1.0f : -1.0f, sy = (q & 2) ? 1.0f : -1.0f;
                    v3d_line_screen(mx + sx * hw, my + sy * hh, mx + sx * hw * 0.25f, my + sy * hh * 0.25f,
                                    0.00001f, 70, 120, 255, k * 0.6f);
                }
            /* its lights, running in */
            float run = fmodf(W.time * 1.6f, 1.0f);
            float q = 1.0f - 0.75f * run;
            if (hh * q > 20.0f) ap_rect(mx, my, hw * q, hh * q, 255, 235, 120, k * (1.0f - run));
        }
    }
    /* two X-wings of the attack go in ahead of us: they come up from behind,
     * pass us well off to the side and close in on the mouth (owner
     * 2026-12-09: starting 5 m ahead in the middle they came out of us) */
    for (int i = 0; i < 2; i++) {
        float t = appr_t - 0.5f - 0.45f * i;
        if (t <= 0.0f) continue;
        float g = fminf(1.0f, t / 3.6f);
        float z = -30.0f + 42.0f * t + 60.0f * t * t;      /* level with us at ~0.5 s */
        if (z > 900.0f) continue;
        float side = i ? 1.0f : -1.0f;
        float zc = fmaxf(0.0f, z);
        float tx = (mx - SCR_CX) * zc / (c.focal * ASPECT), ty = (my - SCR_CY) * zc / c.focal;
        vec3 p = v3(tx + side * (13.0f - 11.0f * g), ty - 2.6f * (1.0f - g) + 0.5f * side * g, z);
        float rot[9];
        rot_matrix(rot, -0.10f * side * (1.0f - g), 0.0f, -bank * 1.6f + 0.12f * side * sinf(W.time * 2.0f + i));
        draw_xwing_m(p, rot, 2.0f);
    }
    /* our ship, as in the shaft */
    if (W.view_mode == VIEW_EXTERNAL) {
        cam_set(&W.cam, v3(0.0f, 1.85f, -10.2f), 0.0f, -0.075f, 0.0f);
        v3d_begin(d, &W.cam);
        float rot[9];
        rot_matrix(rot, 0.0f, 0.0f, 0.05f * sinf(W.time * 1.3f));
        draw_millennium_falcon_3d(v3(0.0f, -0.35f, 0.0f), rot, 0.34f, W.time);
    } else if (W.view_mode == VIEW_COCKPIT) {
        draw_falcon_cockpit(d, 0.0f, 0.0f, 0.0f, W.time);
    } else {
        draw_falcon_view(d, 0.0f, 0.0f, 0.0f);
    }
    v3d_flush();
    v3d_set_fade(1.0f);
}

/* ---- the ship: where it is, how it lies ------------------------------------ */

/* the ship's right and up axes in the cross-section, by its roll */
static void ship_axes(float *rx, float *ry, float *ux, float *uy)
{
    float m[9];
    rot_matrix(m, 0.0f, 0.0f, roll);
    *rx = m[0]; *ry = m[3];
    *ux = m[1]; *uy = m[4];
}

/* its outline: ten points across its span and thickness */
static int footprint(float *xs, float *ys)
{
    float rx, ry, ux, uy;
    ship_axes(&rx, &ry, &ux, &uy);
    int n = 0;
    for (int i = -2; i <= 2; i++)
        for (int j = -1; j <= 1; j += 2) {
            float u = i * 0.5f * FAL_L, v = j * FAL_T;
            xs[n] = px + rx * u + ux * v;
            ys[n] = py + ry * u + uy * v;
            n++;
        }
    return n;
}

static int view_rolls(void) { return W.view_mode != VIEW_EXTERNAL; }

/* ---- obstacles ------------------------------------------------------------- */

/* the shaft's things each draw from their own fixed sequence (by where they
 * stand; the TIEs by their count): with one sequence for all, the frame times
 * decided which came first, and a wave was not the same every time (owner
 * 2026-12-16: "fest aufgebaut") */
static unsigned ob_rs, pu_rs;
static int      pu_n;
static float ofr(void) { return prnd(&ob_rs); }
static float osr(void) { return psrnd(&ob_rs); }

/* a door's four walls round its opening (tx, ty) */
static void door_rects(obst *o)
{
    float gx = o->tx, gy = o->ty, gw = o->gw, gh = o->gh;
    o->r[0] = (rect){ -HW, -HH, gx - gw, HH };
    o->r[1] = (rect){ gx + gw, -HH, HW, HH };
    o->r[2] = (rect){ gx - gw, -HH, gx + gw, gy - gh };
    o->r[3] = (rect){ gx - gw, gy + gh, gx + gw, HH };
    o->nr = 4;
}

/* later waves: some openings slide slowly across the shaft (owner
 * 2026-12-15), half the doors and slots in wave 4, most from wave 5 */
static void drift_maybe(obst *o)
{
    float p = stg >= 6 ? 0.8f : stg >= 4 ? 0.5f : 0.0f;
    if (ofr() >= p) return;
    float sp = 0.9f + 0.6f * ofr() + 0.15f * (rk - 1.0f);
    o->vx = (ofr() < 0.5f ? -1.0f : 1.0f) * sp;
    o->vy = (ofr() < 0.5f ? -1.0f : 1.0f) * sp * 0.5f;
}

/* it slides, turning back at the edge of its room */
static void drift(obst *o, float dt)
{
    o->tx += o->vx * dt;
    o->ty += o->vy * dt;
    if (o->tx > o->lx)  { o->tx = o->lx;  o->vx = -fabsf(o->vx); }
    if (o->tx < -o->lx) { o->tx = -o->lx; o->vx = fabsf(o->vx); }
    if (o->ty > o->ly)  { o->ty = o->ly;  o->vy = -fabsf(o->vy); }
    if (o->ty < -o->ly) { o->ty = -o->ly; o->vy = fabsf(o->vy); }
    if (o->type == OB_DOOR) door_rects(o);
}

static void add_obstacle(float z, int force)    /* force: a type, or -1 by chance */
{
    for (int i = 0; i < MAX_OB; i++) {
        if (ob[i].live) continue;
        obst *o = &ob[i];
        memset(o, 0, sizeof *o);
        ob_rs = rng_seed(0x0B100u + (unsigned)(z * 8.0f));   /* by where it stands: the same every time */
        o->live = 1; o->z = z; o->hp = 1;
        o->rs = rng_seed(0x0B000u + (unsigned)(z * 8.0f));
        /* how open the openings are, by the wave (wrd): wave 1 wide (no luck needed),
         * then a small step tighter each wave (waves 1-5 play rounds 1, 2, 4, 5, 6 at moderate) */
        static const float OPEN[6] = { 1.0f, 0.85f, 0.65f, 0.5f, 0.4f, 0.3f };
        float ease = OPEN[wrd - 1];
        /* what may come, by the round: 1 no guns (as the 1983 first trench's
         * easy dividers), 2 mostly slots and crosses to roll through, still no
         * guns, 3 the guns too, from 4 the rotors */
        static const int W1[] = { OB_BARH, OB_BARV, OB_DOOR, OB_DOOR, OB_SLOT, OB_CROSS, OB_TUBE };
        static const int W2[] = { OB_SLOT, OB_SLOT, OB_SLOT, OB_SLOT, OB_CROSS, OB_CROSS, OB_DOOR, OB_BARH,
                                  OB_TUBE };
        /* (no OB_TURRET since 2026-12-15: the TIE chase instead) */
        static const int W3[] = { OB_BARH, OB_DOOR, OB_SLOT, OB_SLOT, OB_SLOT, OB_CROSS, OB_TUBE,
                                  OB_BARV };
        static const int W4[] = { OB_BARH, OB_DOOR, OB_ROTOR, OB_SLOT, OB_SLOT, OB_SLOT, OB_CROSS, OB_TUBE,
                                  OB_BARV };
        const int *tab = stg >= 4 ? W4 : stg == 3 ? W3 : stg == 2 ? W2 : W1;
        int n = stg >= 4 ? (int)(sizeof W4 / sizeof W4[0]) : stg == 3 ? (int)(sizeof W3 / sizeof W3[0])
              : stg == 2 ? (int)(sizeof W2 / sizeof W2[0]) : (int)(sizeof W1 / sizeof W1[0]);
        o->type = force >= 0 ? force : tab[(int)(ofr() * n) % n];
        switch (o->type) {
        case OB_BARH: {                    /* a beam across: over or under it */
            float y = osr() * 3.0f, h = (1.6f + ofr() * 1.4f) * (1.0f - 0.35f * ease);
            o->r[0] = (rect){ -HW, y - h, HW, y + h }; o->nr = 1;
        } break;
        case OB_BARV: {                    /* a beam up: left or right of it */
            float x = osr() * 4.0f, w = (2.0f + ofr() * 2.0f) * (1.0f - 0.35f * ease);
            o->r[0] = (rect){ x - w, -HH, x + w, HH }; o->nr = 1;
        } break;
        case OB_DOOR: {                    /* a shutter with one opening */
            float gw = 3.4f + 1.2f * ease, gh = 3.0f + 0.9f * ease;   /* never tighter than fair */
            o->gw = gw; o->gh = gh;
            o->lx = HW - gw - 1.0f; o->ly = HH - gh - 1.0f;
            o->tx = osr() * o->lx; o->ty = osr() * o->ly;
            door_rects(o);
            drift_maybe(o);
        } break;
        case OB_ROTOR:
            o->ang = ofr() * 3.14f;
            o->spin = (ofr() < 0.5f ? -1 : 1) * (1.1f + 0.3f * (rk - 1.0f));
            break;
        case OB_TURRET: {
            int wall = (int)(ofr() * 4);
            o->tx = wall == 0 ? -HW : wall == 1 ? HW : osr() * (HW - 2);
            o->ty = wall == 2 ? -HH : wall == 3 ? HH : osr() * (HH - 2);
            o->fire_t = 0.5f + prnd(&o->rs);
        } break;
        case OB_SLOT: {                    /* a slot: through only rolled to its angle */
            o->len = 5.4f;
            o->wid = 1.35f + 0.65f * ease;
            /* round 1 lying level (no roll needed); 2-3 upright more often than
             * level (the roll is the lesson); from 4 the diagonals too */
            int kind = stg >= 4 ? (int)(ofr() * 4.0f) : stg >= 2 ? (ofr() < 0.65f ? 1 : 0) : 0;
            o->ang = kind == 0 ? 0.0f : kind == 1 ? 1.5708f : kind == 2 ? 0.7854f : -0.7854f;
            /* no turning slots (owner, 2026-12-07: far too hard) */
            float ex = fabsf(cosf(o->ang)) * o->len + fabsf(sinf(o->ang)) * o->wid;
            float ey = fabsf(sinf(o->ang)) * o->len + fabsf(cosf(o->ang)) * o->wid;
            if (o->spin != 0) ex = ey = o->len + 0.2f;
            o->lx = fmaxf(0.0f, HW - ex - 0.6f); o->ly = fmaxf(0.0f, HH - ey - 0.6f);
            o->tx = osr() * o->lx;
            o->ty = osr() * o->ly;
            drift_maybe(o);
        } break;
        case OB_CROSS: {                   /* a cross: level through the arm across, upright through the arm up */
            float a = 5.4f, d = 1.35f + 0.65f * ease, c = d, b = 5.4f;
            float gx = osr() * (HW - a - 0.6f), gy = osr() * (HH - b - 0.6f);
            o->tx = gx; o->ty = gy; o->len = a; o->wid = d;
            o->r[0] = (rect){ -HW, -HH, gx - a, HH };
            o->r[1] = (rect){ gx + a, -HH, HW, HH };
            o->r[2] = (rect){ gx - a, gy + b, gx + a, HH };
            o->r[3] = (rect){ gx - a, -HH, gx + a, gy - b };
            o->r[4] = (rect){ gx - a, gy + d, gx - c, gy + b };
            o->r[5] = (rect){ gx + c, gy + d, gx + a, gy + b };
            o->r[6] = (rect){ gx - a, gy - b, gx - c, gy - d };
            o->r[7] = (rect){ gx + c, gy - b, gx + a, gy - d };
            o->nr = 8;
        } break;
        case OB_TUBE: {                    /* a tube: through it, centered */
            o->wid = 3.15f + 0.9f * ease;
            o->len = 26.0f;
            o->tx = osr() * (HW - o->wid - 1.0f);
            o->ty = osr() * (HH - o->wid - 1.0f);
        } break;
        }
        return;
    }
}

static void spawn_obstacles(void)
{
    while (spawn_z < pz + 260.0f && spawn_z < length - 40.0f) {
        add_obstacle(spawn_z, -1);
        float extra = 0;
        for (int i = 0; i < MAX_OB; i++)
            if (ob[i].live && ob[i].z == spawn_z && ob[i].type == OB_TUBE) extra = ob[i].len;
        /* wave 1 far apart, closer each wave */
        float gap = 58.0f - 3.5f * (rk - 1.0f);
        spawn_z += gap + extra + ofr() * 15.0f;
    }
}

static int point_in(const rect *r, float x, float y)
{
    return x > r->x0 && x < r->x1 && y > r->y0 && y < r->y1;
}

static int rotor_point(const obst *o, float x, float y)
{
    for (int k = 0; k < 2; k++) {
        float a = o->ang + k * 1.5708f;
        float dx = cosf(a), dy = sinf(a);
        if (fabsf(-dy * x + dx * y) < 1.1f) return 1;
    }
    return 0;
}

/* does the ship, as it lies, touch the obstacle? */
static int touches(const obst *o)
{
    float xs[10], ys[10];
    int n = footprint(xs, ys);
    for (int k = 0; k < n; k++) {
        float x = xs[k], y = ys[k];
        switch (o->type) {
        case OB_ROTOR:
            if (rotor_point(o, x, y)) return 1;
            break;
        case OB_SLOT: {
            float c = cosf(o->ang), s = sinf(o->ang), dx = x - o->tx, dy = y - o->ty;
            float lx = dx * c + dy * s, ly = -dx * s + dy * c;
            if (fabsf(lx) > o->len || fabsf(ly) > o->wid) return 1;
        } break;
        case OB_TUBE: {
            float dx = x - o->tx, dy = y - o->ty;
            if (dx * dx + dy * dy > o->wid * o->wid) return 1;
        } break;
        default:
            for (int r = 0; r < o->nr; r++) if (point_in(&o->r[r], x, y)) return 1;
        }
    }
    return 0;
}

/* the next obstacle with an opening a fighter at z must fly through (not a turret) */
static obst *next_opening(float z, float within)
{
    obst *n = NULL;
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->type == OB_TURRET) continue;
        float end = o->type == OB_TUBE ? o->z + o->len : o->z;
        if (end < z || o->z > z + within) continue;
        if (!n || o->z < n->z) n = o;
    }
    return n;
}

/* where a fighter at (x, y) goes through it, and its roll there */
static void opening_point(const obst *o, float x, float y, float *tx, float *ty, float *troll)
{
    *tx = x; *ty = y; *troll = 0;
    switch (o->type) {
    case OB_BARH: {                     /* over or under: the wider side */
        float below = o->r[0].y0 + HH, above = HH - o->r[0].y1;
        *ty = below > above ? (o->r[0].y0 - HH) * 0.5f : (o->r[0].y1 + HH) * 0.5f;
        *tx = fmaxf(-HW + 2.5f, fminf(HW - 2.5f, x));
    } break;
    case OB_BARV: {
        float left = o->r[0].x0 + HW, right = HW - o->r[0].x1;
        *tx = left > right ? (o->r[0].x0 - HW) * 0.5f : (o->r[0].x1 + HW) * 0.5f;
        *ty = fmaxf(-HH + 1.5f, fminf(HH - 1.5f, y));
    } break;
    case OB_DOOR:
        *tx = (o->r[0].x1 + o->r[1].x0) * 0.5f;
        *ty = (o->r[2].y1 + o->r[3].y0) * 0.5f;
        break;
    case OB_ROTOR:                      /* between the arms, turning with them */
        *tx = 4.2f * cosf(o->ang + 0.7854f);
        *ty = 4.2f * sinf(o->ang + 0.7854f);
        *troll = o->ang + 0.7854f + 1.5708f;
        break;
    case OB_SLOT:
        *tx = o->tx; *ty = o->ty; *troll = o->ang;
        break;
    default:                            /* cross (its level arm), tube */
        *tx = o->tx; *ty = o->ty;
    }
}

/* how the ship must lie for the next obstacle (autopilot): its angle, mod pi */
static int wants_angle(const obst *o, float *a)
{
    if (o->type == OB_SLOT) { *a = o->ang; return 1; }
    if (o->type == OB_CROSS || o->type == OB_DOOR || o->type == OB_BARH || o->type == OB_BARV) { *a = 0; return 1; }
    return 0;
}

static float wrap_half(float a)
{
    while (a > 1.5708f) a -= 3.14159f;
    while (a < -1.5708f) a += 3.14159f;
    return a;
}

/* ---- the 1983 Death Star explosion (WSXPLD) ------------------------------ */

#define XRED 4
#define XBLU 1
#define XWHT 7
#define VGSCAL 0x7200u

static void xpush(unsigned short u, int col, int dim)
{
    if (xn < (int)(sizeof xl / sizeof xl[0])) { xl[xn].u = u; xl[xn].col = (unsigned char)col; xl[xn].dim = (unsigned char)dim; xn++; }
}

static unsigned short dcircl(int col, unsigned short u, unsigned n, int dim)
{
    if (n == 0) return u;
    do { xpush(u, col, dim); u -= 2; } while (--n != 0 && xn < 255);
    return u;
}

static void dring(int col, unsigned short u, unsigned n)
{
    if (n == 0) return;
    do { xpush(u, col, 0); u = (unsigned short)((u - 4) & 0xff7f); } while (--n != 0 && xn < 255);
}

static unsigned short ring_scale(unsigned short cnt)
{
    unsigned short d = (unsigned short)~(unsigned short)(cnt << 3);
    if (!(d & 0x0080)) d = (unsigned short)((d - 0x100) | 0x80);
    d = (unsigned short)(d + VGSCAL + 0x400 + 0x70);
    if (!(d & 0x0080)) d = (unsigned short)(d - 0x100);
    return d;
}

/* one game frame of VWXPLN: what to draw, and the count on */
static void xp_frame(void)
{
    xn = 0;
    unsigned short u, d;
    switch (xp_phs) {
    case 1:                                 /* XP.PH0: from dim to bright */
        dcircl(XRED, VGSCAL + 0x4f0, xp_cnt, 1);
        xp_cnt += 2;
        if (xp_cnt < 0x3f) { xp_cnt = 1; xp_phs++; }
        break;
    case 2:                                 /* XP.PH1: bright blue from the center, red expansion */
        u = dcircl(XBLU, VGSCAL + 0x4f0, xp_cnt, 0);
        xp_cnt += 2;
        if (xp_cnt < 0x3f) {
            dcircl(XRED, u, (unsigned)(0x3f - (xp_cnt & 0xff)), 0);
            d = xp_cnt;
            dring(XRED, ring_scale(d), (unsigned)((((d >> 2) & 7) ^ 7) + 1));
        }
        if (xp_cnt >= 0x3f) { xp_cnt = 1; xp_phs++; }
        break;
    case 3:                                 /* XP.PH2: bright white from the center, blue expansion */
        u = dcircl(XWHT, VGSCAL + 0x470, xp_cnt, 0);
        xp_cnt += 3;
        if (xp_cnt < 0x3f) dcircl(XBLU, u, (unsigned)(0x3f - (xp_cnt & 0xff)), 0);
        if (xp_cnt < 0x3f) dring(XBLU, ring_scale(xp_cnt), (unsigned)(((xp_cnt & 0x0f) ^ 0x0f) + 1));
        if (xp_cnt >= 0x50) { xp_cnt = 0x80; xp_phs++; }
        break;
    case 4:                                 /* XP.PH3: continually expanding white rings */
        xp_cnt -= 4;
        if (xp_cnt >= 0x0008) {
            d = xp_cnt >> 1;
            dring(XWHT, (unsigned short)(xp_cnt + VGSCAL + 0x300), (unsigned)((d & 0x3f) ^ 0x3f));
        } else xp_phs = 0;
        break;
    default:
        break;
    }
}

/* the AVG's scale: linear (lin ^ ff) / 256, binary 1 / 2^bin */
static float avg_scale(unsigned short u)
{
    return (float)((u & 0xff) ^ 0xff) / 256.0f / (float)(1u << ((u >> 8) & 7));
}

#define XKX (4096.0f / 255.0f)     /* the 1983 screen: 255 units across, 303 up */
#define XKY (4096.0f / 303.0f)
static float xp_cx(void) { return SCR_CX; }
static float xp_cy(void) { return SCR_CY - 26.0f * XKY; }    /* VGOFFY: the game's middle, lower */

static void draw_circle_2d(vp_dvg *d, float s, int r, int g, int b, float k)
{
    float cx = xp_cx(), cy = xp_cy();
    if (1600.0f * s * XKX < 3.0f) return;
    for (int i = 1; i < DS_CIRCLE_N; i++) {
        float z = ds_circle[i][2] / 7.0f;
        color2(d, r, g, b, k * z);
        line2(d, cx + ds_circle[i - 1][0] * s * XKX, cy + ds_circle[i - 1][1] * s * XKY,
              cx + ds_circle[i][0] * s * XKX, cy + ds_circle[i][1] * s * XKY);
    }
}

static void draw_xpln(vp_dvg *d)
{
    for (int i = 0; i < xn; i++) {
        int c = xl[i].col;
        int r = (c & 4) ? 255 : 60, g = (c & 2) ? 255 : 60, b = (c & 1) ? 255 : 60;
        if (c == XBLU) { r = 70; g = 90; b = 255; }
        if (c == XRED) { r = 255; g = 50; b = 40; }
        draw_circle_2d(d, avg_scale(xl[i].u), r, g, b, xl[i].dim ? 0.5f : 1.0f);
    }
}

/* ---- the finale ------------------------------------------------------------ */

#define FIN_HZ 20.5f                /* the 1983 game's frames in these phases */
/* the Falcon's flight from far off to past us (was 3.4 s). The wave is cleared
 * FAL_PASS before it is past (the blast is over at 2.85 s): ST_FINISH's scene
 * stays full to 1.35 s and fades out by 2.5 s, so it goes by us just as the
 * picture goes out and the tally comes (owner 2026-12-12: a little longer,
 * just past us when the points come) */
#define FAL_TIME 5.0f
#define FAL_PASS 1.6f

static void fin_begin_outside(void)
{
    fin = 2;
    fin_t = 0;
    fx_acc = 0;
    W.cinematic = 1;
    dt_scl = VGSCAL + 0x100 + 0x04;          /* START DEATH STAR AT VERY LARGE */
    dt_stp = 0x0aff;
    sfx_stop(hum, 0.3f); hum = 0;
    sfx_vloop_stop(&engine, 0.6f);
}

static int fin_update(float dt)
{
    fin_t += dt;
    if (fin == 1) {
        /* the chamber blows up around the ship */
        float cz = core_z();
        if (fin_t < 1.6f && fxrnd() < 0.3f)
            boom_spawn(v3(fxsrnd() * 14, fxsrnd() * 10, cz + fxsrnd() * 8), 6.0f, 255, 220, 120, 8);
        if (fin_t > 1.8f) fin_begin_outside();
        return 0;
    }
    fx_acc += dt * FIN_HZ;
    while (fx_acc >= 1.0f) {
        fx_acc -= 1.0f;
        if (fin == 2) {                     /* DX1: the Death Star, from very large, smaller */
            unsigned short dd = (unsigned short)((signed char)(dt_stp >> 8) + dt_scl + 0x80);
            dd &= 0xff7f;
            dt_scl = dd;
            unsigned short s = (unsigned short)(dt_stp - 0x0010);
            dt_stp = (s & 0x8000) ? 0 : s;
            if (dd >= VGSCAL + 0x400 + 0x80) {
                fin = 3;                    /* DX2: it goes */
                W.ds_blown = 1;
                xp_phs = 1;
                xp_cnt = 1;
                sfx_fx(SMP_DS_EXPL, SFX_BOOM_L, 1.0f, 0.5f);
            }
        } else if (fin == 3 && xp_phs) {
            xp_frame();
            if (xp_phs >= 3 && !fal_on) { fal_on = 1; fal_t = 0; }
        }
    }
    if (fal_on) {
        fal_t += dt;
        if (!fal_sound && fal_t > FAL_TIME - 2.2f) { fal_sound = 1; sfx_fx(SMP_FALC_FLYBY, SFX_WHOOSH, 1.0f, 0.8f); }
    }
    return fin == 3 && xp_phs == 0 && fal_on && fal_t > FAL_TIME - FAL_PASS;
}

static void fin_draw(vp_dvg *d)
{
    if (fin == 2 || (fin == 3 && xp_phs == 1))
        stars_hide_disc(xp_cx(), xp_cy(), 1600.0f * avg_scale(dt_scl) * XKX);
    stars_draw(d, 0.0f, 0.0f, 0.0f, 0.15f, W.time);
    if (fin == 2 || (fin == 3 && xp_phs == 1)) {
        /* our Death Star, as large as the 1983 one at this scale */
        float r = 1600.0f * avg_scale(dt_scl) * XKX;
        draw_station2d(d, xp_cx(), xp_cy(), r, 0.95f, W.time);
    }
    if (fin == 3) draw_xpln(d);
    if (fal_on && fal_t < FAL_TIME + 0.3f) {
        /* the Millennium Falcon, out of the blast and over us */
        camera c = { 0 };
        c.focal = 2300.0f; c.near_z = 0.5f; c.fog_near = 2000.0f; c.fog_far = 5000.0f;
        cam_set(&c, v3(0, 0, 0), 0, 0, 0);
        float u = fminf(1.0f, fal_t / FAL_TIME);
        float e = u * u;                    /* far off, then faster and faster */
        float z0 = 1400.0f, y0 = (xp_cy() - SCR_CY) * z0 / c.focal;
        vec3 p = v3(0.0f + 6.0f * e, y0 + (9.0f - y0) * e, z0 + (-25.0f - z0) * e);
        float rot[9];
        rot_matrix(rot, 3.14159f + 0.15f * sinf(fal_t * 1.3f), -0.05f, 0.35f * sinf(fal_t * 0.9f));
        v3d_begin(d, &c);
        draw_millennium_falcon_3d(p, rot, 2.5f, W.time);
        v3d_flush();
    }
}

/* ---- level interface ------------------------------------------------------- */

static int talk;        /* which of the Falcon crew's lines have been said (sfx_say) */

static void c_start(int round)
{
    talk = 0;
    roll_hint = 0;
    rnd = round;
    stg = W.round <= 4 ? (W.round < 1 ? 1 : W.round) : 6;
    {   /* the wave as the round it played at moderate before (1, 2, 4, 5, 6) */
        static const int WR[5] = { 1, 2, 4, 5, 6 };
        wrd = WR[stg >= 6 ? 4 : stg - 1];
    }
    rk = wave_pace(wrd);
    gh = 2 * W.dif + (stg >= 6 ? 2 : stg >= 4 ? 1 : 0);
    gh = gh > 7 ? 7 : gh < 0 ? 0 : gh;
    hk = wave_pace(1 + gh * 5 / 7);
    {   /* shots in flight at once: the 1983 trench's TGNBS 1,1,2,2,3,3,3,4
         * (the fighters from behind share them) */
        static const int NB[8] = { 1, 1, 2, 2, 3, 3, 3, 4 };
        W.fb_max = NB[gh];
    }
    wall_hits = 0;
    jedi_level_begin(3, 0);     /* its letter: coming through, as ESB's asteroid field */
    for (int i = 0; i < MAX_OB; i++) ob[i].live = 0;
    for (int i = 0; i < MAX_PU; i++) pu[i].live = 0;
    px = py = 0;
    pz = 0;
    roll = roll_v = 0;
    bank_vx = 0;
    /* our own speed and the shaft's length the same every wave (owner,
     * 2026-12-05: faster felt hectic; harder by what is in the shaft) */
    speed = 42.0f;
    length = 1400.0f;
    spawn_z = 70.0f;
    pu_t = 4.0f;
    pu_n = 0;
    won_t = 0;
    core_dead = 0;
    torp_on = 0;
    misses = port_hint = 0;
    core_hit_t = 0;
    fin = 0; fin_t = 0; fal_on = 0; fal_sound = 0; xp_phs = 0; xn = 0;
    appr_t = 0;
    W.cinematic = 1;                        /* the approach: no sight, no firing */
    W.cam.focal = 2300.0f;
    W.cam.near_z = 0.4f;
    W.cam.fog_near = 90.0f;
    W.cam.fog_fade = 0;
    W.cam.fog_far = 280.0f;
    W.gun_style = 0;
    spawn_obstacles();
    hum = sfx_loop(SFX_HUM, 0.3f, 1.0f);
    W.vehicle = VEH_FALCON;
    sfx_vloop_start(&engine, SMP_FALC_ENG_INT, SMP_FALC_ENG_EXT, -1, 0.48f, 1.0f);   /* louder in the tunnel (user) */
}

static void c_stop(void)
{
    sfx_stop(hum, 0.4f); hum = 0;
    sfx_vloop_stop(&engine, 0.4f);
    W.cinematic = 0;
}

static obst *next_blockade(float within)
{
    obst *n = NULL;
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->type == OB_TURRET) continue;
        float end = o->type == OB_TUBE ? o->z + o->len : o->z;
        if (end < pz + 0.5f || o->z > pz + within) continue;
        if (!n || o->z < n->z) n = o;
    }
    return n;
}

/* the torpedoes are in: the core goes */
static void core_blow(void)
{
    torp_on = 2;
    core_dead = 1;
    add_score(2500);                        /* ESB: WAVE COMPLETED 2,500 */
    if (!misses && !W.demo) {
        /* as 1983's Force bonus, only on the first pass (owner 2026-12-15) */
        int bonus = 1000 * wrd;
        char msg[48];
        add_score(bonus);
        snprintf(msg, sizeof msg, "FIRST PASS BONUS %d", bonus);
        alert_show(msg, 255, 235, 50, 3.0f);
    }
    /* the letter here, as ESB's asteroid field: survived */
    jedi_survived();
    vec3 c = port_pos(NULL);
    shock_spawn(c, 14.0f, 255, 110, 40);
    boom_spawn(v3(0, 0, core_z()), 14.0f, 255, 220, 120, 45);
    sfx_fx(SMP_TORP_PORT, -1, 1.0f, 1.0f);
    sfx_fx(SMP_REACTOR_EXPL, SFX_BOOM_L, 1.0f, 0.8f);
    sfx_say(SMP_LANDO_YEE, 1.0f, 1.0f, 0.0f);
}

/* the port went by unhit: 1983 PHEBS's miss (the crash, a shield, R2
 * swears, EXHAUST PORT MISSED) and back up the shaft to try again */
static void port_missed(void)
{
    misses++;
    player_hit();
    sfx_fx(SMP_R2_MISS, -1, 0.9f, 1.0f);
    if (!W.demo) alert_show("REACTOR PORT MISSED", 255, 60, 45, 3.0f);
    pz = length - SETBACK;
    for (int i = 0; i < MAX_OB; i++) ob[i].live = 0;
    for (int i = 0; i < MAX_PU; i++) pu[i].live = 0;
    fb_clear();
    spawn_z = pz + 70.0f;
    spawn_obstacles();
    pu_t = 8.0f;
    roll = roll_v = 0;
    bank_vx = 0;
}

static int c_update(float dt)
{
    if (fin >= 2) return fin_update(dt);

    sfx_vloop_update(&engine, W.view_mode == VIEW_EXTERNAL, 1.04f + 0.14f * (fabsf(W.aimx) + fabsf(W.aimy)));
    /* the approach: Ackbar, "the shield is down!" (it was at the bunker's
     * end; owner, 2026-12-05), then Lando, "here goes nothing"; in we go;
     * the way to the reactor; a tight squeeze; there it is */
    if (!(talk & 16) && W.time > 0.5f && sfx_say(SMP_ACKBAR_SHIELD, 1.0f, 1.0f, 0.5f)) talk |= 16;
    if (!(talk & 1) && (talk & 16 || W.time > 2.5f) && W.time > 1.9f &&
        sfx_say(SMP_LANDO_NOTHING, 1.0f, 1.0f, 2.0f)) talk |= 1;
    if (!(talk & 2) && pz > length * 0.25f && sfx_say(SMP_LANDO_LOCK, 1.0f, 1.0f, 4.0f)) talk |= 2;
    if (!(talk & 4) && pz > length * 0.5f && sfx_say(SMP_NIEN_TIGHT, 1.0f, 1.0f, 4.0f)) talk |= 4;
    if (!(talk & 8) && pz > length - 260.0f && sfx_say(SMP_LANDO_GEN, 1.0f, 1.0f, 2.0f)) talk |= 8;
    if (appr_t < APPR_LEN) {
        /* the two X-wings go past us into the shaft: a flyby each */
        for (int i = 0; i < 2; i++) {
            float t0 = 0.5f + 0.45f * i;
            if (appr_t < t0 && appr_t + dt >= t0)
                sfx_fx(SMP_XW_FLYBY, SFX_WHOOSH, 0.75f, i ? 0.94f : 1.04f);
        }
        appr_t += dt;
        if (appr_t < APPR_LEN) {
            W.cam_vel = v3(0, 0, speed);
            return 0;
        }
        W.cinematic = 0;                    /* on into the run this very frame (its camera placed) */
    }

    /* round 2 is where the roll is learned: at the first slot standing upright
     * (or cross) ahead, say how */
    if (stg == 2 && !roll_hint && !W.demo) {
        for (int i = 0; i < MAX_OB; i++) {
            obst *o = &ob[i];
            if (!o->live || o->z < pz + 20.0f || o->z > pz + 90.0f) continue;
            if ((o->type == OB_SLOT && o->ang != 0.0f) || o->type == OB_CROSS) {
                alert_show("ROLL WITH THE THUMB BUTTONS TO FIT THROUGH", 255, 235, 50, 3.0f);
                roll_hint = 1;
                break;
            }
        }
    }

    /* the thumb buttons roll it (the autopilot lines it up for the next blockade) */
    int rin = W.roll_in;
    if (W.demo) {
        rin = 0;
        obst *n = next_blockade(80.0f);
        float want;
        if (n && wants_angle(n, &want)) {
            float rx, ry, ux, uy;
            ship_axes(&rx, &ry, &ux, &uy);
            float err = wrap_half(want - atan2f(ry, rx));
            float r0 = roll;
            roll += 0.01f;
            ship_axes(&rx, &ry, &ux, &uy);
            float dir = wrap_half(atan2f(ry, rx) - (want - err)) > 0 ? 1.0f : -1.0f;
            roll = r0;
            if (fabsf(err) > 0.03f) rin = err * dir > 0 ? 1 : -1;
        }
    }
    float kr = 1.0f - expf(-12.0f * dt);
    if (pz > length - 20.0f) {
        /* the chamber: no blockade to fit through, the thumb buttons roll no
         * more (owner 2026-12-15: they still turned the ship at the core); it
         * rights itself */
        rin = 0;
        roll_v = 0;
        roll -= roll * (1.0f - expf(-3.0f * dt));
    }
    roll_v += (rin * ROLL_RATE - roll_v) * kr;
    roll += roll_v * dt;
    if (roll > 3.14159f) roll -= 6.28318f;
    if (roll < -3.14159f) roll += 6.28318f;

    /* the ship goes where the yoke points, in the picture's axes */
    float rx, ry, ux, uy;
    ship_axes(&rx, &ry, &ux, &uy);
    float sx = W.aimx * (HW - 1.6f), sy = W.aimy * (HH - 1.6f);
    float tx = sx, ty = sy;
    if (view_rolls()) { tx = sx * rx + sy * ux; ty = sx * ry + sy * uy; }
    float exx = fabsf(rx) * FAL_L + fabsf(ux) * FAL_T + 0.3f, exy = fabsf(ry) * FAL_L + fabsf(uy) * FAL_T + 0.3f;
    tx = fmaxf(-HW + exx, fminf(HW - exx, tx));
    ty = fmaxf(-HH + exy, fminf(HH - exy, ty));
    float k = 1.0f - expf(-5.0f * dt);
    float ox = px, oy = py;
    px += (tx - px) * k;
    py += (ty - py) * k;
    float vx = (px - ox) / dt, vy = (py - oy) / dt;

    float cz = core_z();
    float sp = speed;
    if (torp_on) {
        /* the torpedoes away: slow to a hover short of the core (on at full
         * speed till then: the port passes once) */
        float left = (cz - 45.0f) - pz;
        sp = left > 0 ? fminf(speed, 4.0f + left * 0.8f) : 0.0f;
    }
    float oz = pz;
    pz += sp * dt;
    if (!torp_on && !core_dead && cz - pz <= PORT_DEC && W.shields >= 0) {
        port_missed();
        oz = pz;
    }
    W.cam_vel = v3(vx, vy, sp);
    float sh = W.shake * 0.3f;
    if (W.view_mode == VIEW_EXTERNAL) {
        float cx = fmaxf(-HW + 1.5f, fminf(HW - 1.5f, px * 0.72f));
        float cy = fmaxf(-HH + 1.5f, fminf(HH - 1.5f, py * 0.72f + 1.85f));
        cam_set(&W.cam, v3(cx + fxsrnd() * sh, cy + fxsrnd() * sh, pz - 10.2f),
                0.0f, -0.075f, -vx * 0.008f);
        float rot[9];
        rot_matrix(rot, 0.0f, 0.0f, roll);
        static const float mx[4] = { -0.60f, 0.60f, -0.22f, 0.22f };
        static const float my[4] = { -0.32f, -0.32f, 0.28f, 0.28f };
        static const float mz[4] = {  2.65f, 2.65f, 0.85f, 0.85f };
        int ok = 1;
        for (int i = 0; i < 4; i++) {
            vec3 m = vadd(v3(px, py, pz), rot_apply(rot, v3(mx[i], my[i], mz[i])));
            if (!cam_project(&W.cam, m, &W.ext_gx[i], &W.ext_gy[i], NULL)) ok = 0;
        }
        W.ext_ng = ok ? 4 : 0;
    } else {
        /* the view rolls with the ship */
        /* the bank with the sideways speed, smoothed: from the speed of one
         * frame (and a trembling yoke) the whole shaft wobbled (owner,
         * 2026-12-05) */
        bank_vx += (vx - bank_vx) * (1.0f - expf(-4.0f * dt));
        cam_set(&W.cam, v3(px + fxsrnd() * sh, py + fxsrnd() * sh, pz), 0.0f, 0.0f, roll - bank_vx * 0.007f);
        W.ext_ng = 0;
    }

    spawn_obstacles();
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live) continue;
        if (o->hit_t > 0) o->hit_t -= dt;
        if (o->type == OB_ROTOR || (o->type == OB_SLOT && o->spin != 0)) o->ang += o->spin * dt;
        if (o->vx != 0 || o->vy != 0) drift(o, dt);
        float end = o->type == OB_TUBE ? o->z + o->len : o->z;
        if (end < pz - 8.0f) { o->live = 0; continue; }
        if (o->type == OB_TURRET) {
            float ahead = o->z - pz;
            o->fire_t -= dt;
            if (o->fire_t <= 0) {
                /* 1983 TGPROB by the difficulty: a try every 1 s (0-3),
                 * 1/2 s (4-5), 1/4 s (6-7), each with 50, 62, 75, 87 % */
                static const float TI[8] = { 1.0f, 1.0f, 1.0f, 1.0f, 0.5f, 0.5f, 0.25f, 0.25f };
                static const float TP[8] = { 0.5f, 0.625f, 0.75f, 0.875f, 0.625f, 0.875f, 0.625f, 0.875f };
                o->fire_t += TI[gh];
                if (o->fire_t < 0) o->fire_t = TI[gh];
                /* at 0 the 1983 shots go to the trench's side, not to us */
                if (ahead > 25.0f && ahead < 160.0f && crnd() < TP[gh] && !torp_on)   /* (1983: quiet once the torpedoes go) */
                    fb_spawn(v3(o->tx * 0.85f, o->ty * 0.85f, o->z), 1.2f, gh == 0 ? 3.5f : 1.0f, SMP_DS_TURRET);
            }
            continue;
        }
        if (o->hit) continue;
        int at = o->type == OB_TUBE ? (pz >= o->z && oz <= o->z + o->len)   /* all the way through */
                                    : (oz < o->z && pz >= o->z);
        if (at && touches(o)) {
            o->hit = 1; o->hit_t = 0.3f;
            wall_hits++;
            player_hit();
            sfx_fx(SMP_FALC_HIT, -1, 0.6f, 1.0f);
        }
    }

    /* the TIE chase (from wave 3: the shaft alone is enough before); they
     * take the wall guns' place, so more often than the fighters from
     * behind were (10-16 s) */
    pu_t -= dt;
    if (stg >= 3 && pu_t <= 0 && pz < length - 200.0f) {
        pu_rs = rng_seed(0x0C800u + (unsigned)pu_n++);
        pu_t = fmaxf(3.0f, 6.0f + prnd(&pu_rs) * 4.0f - hk);
        float nx = psrnd(&pu_rs) * 5.0f, ny = psrnd(&pu_rs) * 3.0f;   /* drawn whether a slot is free or not */
        unsigned prs = rng_seed(0x0C000u + (unsigned)pu_n);     /* (by its count, not where we are) */
        for (int i = 0; i < MAX_PU; i++) {
            if (pu[i].live) continue;
            pu[i].live = 1; pu[i].mode = 0;
            pu[i].x = nx; pu[i].y = ny; pu[i].rs = prs;
            pu[i].z = pz - 30.0f; pu[i].t = 0; pu[i].fire_t = 1.5f; pu[i].hit_t = 0;
            pu[i].roll = 0; pu[i].doom = 0; pu[i].judged_z = -1.0f;
            break;
        }
    }
    for (int i = 0; i < MAX_PU; i++) {
        pursuer *p = &pu[i];
        if (!p->live) continue;
        p->t += dt;
        if (p->hit_t > 0) p->hit_t -= dt;
        float tz0 = p->z;
        if (p->mode == 0) {
            p->z += (speed + 35.0f) * dt;
            if (p->z > pz - 3 && p->z - (speed + 35.0f) * dt <= pz - 3) sfx_fx(SMP_TIE_FLYBY, SFX_WHOOSH, 0.6f, 1.1f);
            if (p->z > pz + 55.0f) p->mode = 1;
        } else {                                /* ahead of us, fleeing, firing back */
            float want = pz + 55.0f + 10.0f * sinf(p->t);
            p->z += (sp + (want - p->z) * 1.5f) * dt;
            p->fire_t -= dt;
            if (p->fire_t <= 0 && !torp_on) {
                fb_spawn(v3(p->x, p->y, p->z), 1.1f, 0.8f, SMP_TIE_FIRE);
                p->fire_t = 1.8f + crnd() * 1.2f - 0.15f * (hk - 1.0f);
            }
            if (p->t > 16.0f) p->mode = 0;          /* tries to run off ahead */
            if (pz > length - 120.0f) p->mode = 0;
        }
        /* they know the shaft: through the next opening (rolled to a slot),
         * free weaving where none is near */
        float tx = 4.0f * sinf(p->t * 1.3f + i), ty = 2.5f * cosf(p->t * 1.1f + i), troll = 0, kk = dt;
        obst *n = next_opening(p->z, 70.0f);
        if (n) {
            if (n->z != p->judged_z) {          /* a new one: does it make it? */
                p->judged_z = n->z;
                p->doom = crnd() < TIE_MISS;
                p->ex = (crnd() < 0.5f ? -1.0f : 1.0f) * (2.6f + crnd());
                p->ey = (crnd() < 0.5f ? -1.0f : 1.0f) * (1.6f + crnd());
            }
            opening_point(n, p->x, p->y, &tx, &ty, &troll);
            if (p->doom) { tx += p->ex; ty += p->ey; troll += 0.5f; }
            kk = 1.0f - expf(-4.5f * dt);
        }
        p->x += (tx - p->x) * kk;
        p->y += (ty - p->y) * kk;
        p->roll += (troll - p->roll) * (1.0f - expf(-5.0f * dt));
        /* a misjudged one flies into the wall and blows up (not all make it, as in the film) */
        if (n && p->doom && (n->type == OB_TUBE ? (p->z >= n->z) : (tz0 < n->z && p->z >= n->z))) {
            vec3 at = v3(p->x, p->y, n->z);
            p->live = 0;
            boom_spawn(at, 3.0f, 255, 80, 40, 14);
            sfx_fx(SMP_TIE_EXPL, SFX_BOOM_S, 0.7f, 1.0f);
            continue;
        }
        if (p->z > pz + 320.0f) p->live = 0;
    }

    if (!port_hint && !misses && !W.demo && cz - pz < W.cam.fog_far) {
        port_hint = 1;                      /* 1983: EXHAUST PORT AHEAD */
        alert_show("REACTOR PORT AHEAD", 255, 235, 50, 3.0f);
    }
    if (torp_on == 1) {
        /* 1983 MVPTGN: twice the ship's speed, closing in on the port's middle
         * as they near it; the two side by side, together at the end */
        vec3 pp = port_pos(NULL);
        torp_z += 2.0f * speed * dt;
        float u = (torp_z - torp_from.z) / fmaxf(1.0f, pp.z - torp_from.z);
        if (u >= 1.0f) core_blow();
        else {
            float e = u * u;
            for (int k = 0; k < 2; k++) {
                float side = (k ? 1.0f : -1.0f) * 0.9f * (1.0f - u);
                torp_p[k] = v3(torp_from.x + (pp.x - torp_from.x) * e + side,
                               torp_from.y + (pp.y - torp_from.y) * e, torp_z);
            }
        }
    }
    if (core_hit_t > 0) core_hit_t -= dt;
    if (core_dead && fin == 0) { fin = 1; fin_t = 0; }
    if (fin == 1) fin_update(dt);
    return 0;
}

static void draw_rect_z(const rect *r, float z, int cross)
{
    vec3 a = v3(r->x0, r->y0, z), b = v3(r->x1, r->y0, z), c = v3(r->x1, r->y1, z), d = v3(r->x0, r->y1, z);
    v3d_line(a, b); v3d_line(b, c); v3d_line(c, d); v3d_line(d, a);
    if (cross) { v3d_line(a, c); v3d_line(b, d); }
}

/* A bulkhead is pieced together from occluders that share their edges exactly;
 * a line behind it lying along such an edge (the floor line or a rail, seen
 * from straight ahead) fell between both pieces in v3d's hidden-line test and
 * flickered through as a short dark blue line (owner, 2026-12-05). So each
 * piece is grown by a hair (world units, in its plane z) and the neighbours
 * overlap. (x, y): a convex quad, either winding. */
#define GROW 0.03f
static void occlude_quad_grown(const float *x, const float *y, float z)
{
    float area = 0;
    for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; area += x[i] * y[j] - x[j] * y[i]; }
    float sg = area < 0 ? -1.0f : 1.0f;
    vec3 q[4];
    for (int i = 0; i < 4; i++) {
        int h = (i + 3) & 3, j = (i + 1) & 3;
        float ax = x[i] - x[h], ay = y[i] - y[h], bx = x[j] - x[i], by = y[j] - y[i];
        float la = sqrtf(ax * ax + ay * ay), lb = sqrtf(bx * bx + by * by);
        if (la < 1e-6f || lb < 1e-6f) { q[i] = v3(x[i], y[i], z); continue; }
        float n1x = sg * ay / la, n1y = -sg * ax / la, n2x = sg * by / lb, n2y = -sg * bx / lb;
        float k = GROW / fmaxf(0.25f, 1.0f + n1x * n2x + n1y * n2y);
        q[i] = v3(x[i] + (n1x + n2x) * k, y[i] + (n1y + n2y) * k, z);
    }
    v3d_occlude_quad(q[0], q[1], q[2], q[3]);
}

static void occlude_rect_grown(const rect *r, float z)
{
    float x[4] = { r->x0, r->x1, r->x1, r->x0 }, y[4] = { r->y0, r->y0, r->y1, r->y1 };
    occlude_quad_grown(x, y, z);
}

/* where a ray from (cx, cy) along (dx, dy) leaves the shaft's cross-section */
static float ray_frame(float cx, float cy, float dx, float dy)
{
    float t = 1e9f;
    if (dx > 1e-6f) t = fminf(t, (HW - cx) / dx);
    if (dx < -1e-6f) t = fminf(t, (-HW - cx) / dx);
    if (dy > 1e-6f) t = fminf(t, (HH - cy) / dy);
    if (dy < -1e-6f) t = fminf(t, (-HH - cy) / dy);
    return t;
}

/* ...and where it leaves a convex hole around (cx, cy) */
static float ray_hole(float cx, float cy, float dx, float dy, const float *hx, const float *hy, int n)
{
    float best = 1e9f;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        float ex = hx[j] - hx[i], ey = hy[j] - hy[i];
        float den = dx * ey - dy * ex;
        if (fabsf(den) < 1e-9f) continue;
        float t = ((hx[i] - cx) * ey - (hy[i] - cy) * ex) / den;
        float s = ((hx[i] - cx) * dy - (hy[i] - cy) * dx) / den;
        if (t > 0 && s >= -1e-4f && s <= 1.0001f && t < best) best = t;
    }
    return best;
}

/* a bulkhead filling the shaft at z with a convex hole (hx, hy around cx, cy):
 * outline, frame, corner struts, and solid everywhere but the hole */
static void wall_hole(float z, float cx, float cy, const float *hx, const float *hy, int n, int struts)
{
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        v3d_line(v3(hx[i], hy[i], z), v3(hx[j], hy[j], z));
        v3d_line(v3(hx[i], hy[i], z + 1.2f), v3(hx[j], hy[j], z + 1.2f));
    }
    rect fr = { -HW, -HH, HW, HH };
    draw_rect_z(&fr, z, 0);
    /* the angles to split at: the hole's corners and the frame's */
    float ang[64];
    int na = 0;
    for (int i = 0; i < n && na < 56; i++) ang[na++] = atan2f(hy[i] - cy, hx[i] - cx);
    static const float FX[4] = { -HW, HW, HW, -HW }, FY[4] = { -HH, -HH, HH, HH };
    for (int i = 0; i < 4; i++) {
        float a = atan2f(FY[i] - cy, FX[i] - cx);
        ang[na++] = a;
        if (struts) {
            float dx = cosf(a), dy = sinf(a), th = ray_hole(cx, cy, dx, dy, hx, hy, n);
            v3d_line(v3(cx + dx * th, cy + dy * th, z), v3(FX[i], FY[i], z));
        }
    }
    for (int i = 1; i < na; i++)                /* sort */
        for (int j = i; j > 0 && ang[j] < ang[j - 1]; j--) { float t = ang[j]; ang[j] = ang[j - 1]; ang[j - 1] = t; }
    for (int i = 0; i < na; i++) {
        float a0 = ang[i], a1 = i + 1 < na ? ang[i + 1] : ang[0] + 6.2831853f;
        if (a1 - a0 < 1e-4f) continue;
        float d0x = cosf(a0), d0y = sinf(a0), d1x = cosf(a1), d1y = sinf(a1);
        float h0 = ray_hole(cx, cy, d0x, d0y, hx, hy, n), h1 = ray_hole(cx, cy, d1x, d1y, hx, hy, n);
        float f0 = ray_frame(cx, cy, d0x, d0y), f1 = ray_frame(cx, cy, d1x, d1y);
        if (h0 > 1e8f || h1 > 1e8f) continue;
        float qx[4] = { cx + d0x * h0, cx + d1x * h1, cx + d1x * f1, cx + d0x * f0 };
        float qy[4] = { cy + d0y * h0, cy + d1y * h1, cy + d1y * f1, cy + d0y * f0 };
        occlude_quad_grown(qx, qy, z);
    }
}

static void slot_shape(const obst *o, float *hx, float *hy)
{
    float c = cosf(o->ang), s = sinf(o->ang);
    static const float SX[4] = { -1, 1, 1, -1 }, SY[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) {
        float lx = SX[i] * o->len, ly = SY[i] * o->wid;
        hx[i] = o->tx + lx * c - ly * s;
        hy[i] = o->ty + lx * s + ly * c;
    }
}

static void draw_obstacle(const obst *o)
{
    switch (o->type) {
    case OB_BARH: case OB_BARV: {
        v3d_new_obj();
        draw_rect_z(&o->r[0], o->z, 1);
        draw_rect_z(&o->r[0], o->z + 1.5f, 0);
        v3d_occlude_quad(v3(o->r[0].x0, o->r[0].y0, o->z), v3(o->r[0].x1, o->r[0].y0, o->z),
                         v3(o->r[0].x1, o->r[0].y1, o->z), v3(o->r[0].x0, o->r[0].y1, o->z));
        v3d_no_obj();
    } break;
    case OB_DOOR: {
        v3d_new_obj();
        rect gap = { o->r[0].x1, o->r[2].y1, o->r[1].x0, o->r[3].y0 };
        rect fr = { -HW, -HH, HW, HH };
        draw_rect_z(&gap, o->z, 0);
        for (int s = 1; s < 6; s++) {
            float y = -HH + s * (2 * HH / 6);
            if (y > gap.y0 && y < gap.y1) {
                v3d_line(v3(-HW, y, o->z), v3(gap.x0, y, o->z));
                v3d_line(v3(gap.x1, y, o->z), v3(HW, y, o->z));
            } else {
                v3d_line(v3(-HW, y, o->z), v3(HW, y, o->z));
            }
        }
        draw_rect_z(&fr, o->z, 0);
        for (int p = 0; p < o->nr; p++) occlude_rect_grown(&o->r[p], o->z);
        v3d_no_obj();
    } break;
    case OB_ROTOR:
        v3d_new_obj();
        for (int k = 0; k < 2; k++) {
            float a = o->ang + k * 1.5708f;
            float L = 13.0f;
            vec3 dd = v3(cosf(a) * L, sinf(a) * L, 0), nn = v3(-sinf(a) * 0.9f, cosf(a) * 0.9f, 0);
            vec3 c = v3(0, 0, o->z);
            vec3 p0 = vadd(vsub(c, dd), nn), p1 = vadd(vadd(c, dd), nn);
            vec3 p2 = vsub(vadd(c, dd), nn), p3 = vsub(vsub(c, dd), nn);
            v3d_line(p0, p1);
            v3d_line(p3, p2);
            v3d_occlude_quad(p0, p1, p2, p3);
        }
        {
            float r = 1.6f;
            v3d_line(v3(-r, -r, o->z), v3(r, -r, o->z)); v3d_line(v3(r, -r, o->z), v3(r, r, o->z));
            v3d_line(v3(r, r, o->z), v3(-r, r, o->z)); v3d_line(v3(-r, r, o->z), v3(-r, -r, o->z));
            v3d_occlude_quad(v3(-r, -r, o->z), v3(r, -r, o->z), v3(r, r, o->z), v3(-r, r, o->z));
        }
        v3d_no_obj();
        break;
    case OB_TURRET: {
        float yw = 0, pt = 0;
        if (o->tx <= -HW + 0.1f) yw = 1.5708f;
        else if (o->tx >= HW - 0.1f) yw = -1.5708f;
        else if (o->ty <= -HH + 0.1f) pt = 1.5708f;
        else pt = -1.5708f;
        draw_wall_turret(v3(o->tx, o->ty, o->z), yw, pt, 0.0f, 1.0f);
    } break;
    case OB_SLOT: {
        float hx[4], hy[4];
        slot_shape(o, hx, hy);
        v3d_new_obj();
        wall_hole(o->z, o->tx, o->ty, hx, hy, 4, 1);
        v3d_no_obj();
    } break;
    case OB_CROSS: {
        v3d_new_obj();
        float gx = o->tx, gy = o->ty, a = o->len, d = o->wid, c = o->wid, b = o->len;
        float cxs[12] = { -a, -c, -c, c, c, a, a, c, c, -c, -c, -a };
        float cys[12] = { d, d, b, b, d, d, -d, -d, -b, -b, -d, -d };
        for (int zz = 0; zz < 2; zz++)
            for (int i = 0; i < 12; i++) {
                int j = (i + 1) % 12;
                float z = o->z + zz * 1.2f;
                v3d_line(v3(gx + cxs[i], gy + cys[i], z), v3(gx + cxs[j], gy + cys[j], z));
            }
        rect fr = { -HW, -HH, HW, HH };
        draw_rect_z(&fr, o->z, 0);
        v3d_line(v3(-HW, -HH, o->z), v3(gx - c, gy - d, o->z));
        v3d_line(v3(HW, -HH, o->z), v3(gx + c, gy - d, o->z));
        v3d_line(v3(HW, HH, o->z), v3(gx + c, gy + d, o->z));
        v3d_line(v3(-HW, HH, o->z), v3(gx - c, gy + d, o->z));
        for (int p = 0; p < o->nr; p++) occlude_rect_grown(&o->r[p], o->z);
        v3d_no_obj();
    } break;
    case OB_TUBE: {
        const int N = 16;
        float hx[16], hy[16];
        for (int i = 0; i < N; i++) {
            float a = 6.2831853f * i / N;
            hx[i] = o->tx + cosf(a) * o->wid;
            hy[i] = o->ty + sinf(a) * o->wid;
        }
        v3d_new_obj();
        wall_hole(o->z, o->tx, o->ty, hx, hy, N, 1);
        wall_hole(o->z + o->len, o->tx, o->ty, hx, hy, N, 0);
        /* the tube: rings and seams, and solid */
        for (float zz = o->z + 4.0f; zz < o->z + o->len; zz += 4.0f)
            for (int i = 0; i < N; i++) {
                int j = (i + 1) % N;
                v3d_line(v3(hx[i], hy[i], zz), v3(hx[j], hy[j], zz));
            }
        /* its seams only from where the tube is on the screen: inside it
         * they ran out from the nearest ring into the corners as stray
         * diagonals (owner, 2026-12-05) */
        float zs = fmaxf(o->z, W.cam.pos.z + (o->wid + 0.5f) * W.cam.focal / 1900.0f);
        if (zs < o->z + o->len)
            for (int i = 0; i < N; i += 2)
                v3d_line(v3(hx[i], hy[i], zs), v3(hx[i], hy[i], o->z + o->len));
        for (int i = 0; i < N; i++) {
            int j = (i + 1) % N;
            v3d_occlude_quad(v3(hx[i], hy[i], o->z), v3(hx[j], hy[j], o->z),
                             v3(hx[j], hy[j], o->z + o->len), v3(hx[i], hy[i], o->z + o->len));
        }
        v3d_no_obj();
    } break;
    }
}

/* the shaft from z0 on (corner rails, floor line), its frame rings from rz on,
 * and the blockades in it, to end */
static void draw_shaft(float z0, float rz, float end)
{
    v3d_color(70, 120, 255);
    if (z0 < end) {
        v3d_line(v3(-HW, -HH, z0), v3(-HW, -HH, end));
        v3d_line(v3(HW, -HH, z0), v3(HW, -HH, end));
        v3d_line(v3(-HW, HH, z0), v3(-HW, HH, end));
        v3d_line(v3(HW, HH, z0), v3(HW, HH, end));
        v3d_color(40, 70, 170);
        v3d_line(v3(0, -HH, z0), v3(0, -HH, end));
    }
    /* frame rings, every third one with wall ribs */
    v3d_color(70, 120, 255);
    for (; rz < end; rz += RING) {
        rect fr = { -HW, -HH, HW, HH };
        draw_rect_z(&fr, rz, 0);
        if (((int)(rz / RING)) % 3 == 0) {
            v3d_line(v3(-HW, -HH * 0.4f, rz), v3(-HW, -HH * 0.4f, rz + RING * 0.6f));
            v3d_line(v3(HW, HH * 0.4f, rz), v3(HW, HH * 0.4f, rz + RING * 0.6f));
        }
    }
    /* obstacles */
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->z > end) continue;
        float back = o->type == OB_TUBE ? o->z + o->len : o->z;
        if (W.view_mode == VIEW_EXTERNAL && back < pz + 0.2f) continue;
        if (o->hit_t > 0) v3d_color(255, 255, 255);
        else if (o->type == OB_TURRET) v3d_color(255, 90, 90);
        else if (o->type == OB_SLOT || o->type == OB_CROSS) v3d_color(120, 255, 140);
        else if (o->type == OB_TUBE) v3d_color(90, 220, 255);
        else v3d_color(255, 200, 60);
        draw_obstacle(o);
    }
}

/* 1983's port (WSOBJ PORT): three squares, the outer ones' corners joined
 * to the next one's, on the drum's face toward it */
static void draw_port(void)
{
    float f;
    vec3 c = port_pos(&f);
    if (f <= 0.05f) return;                 /* round the back */
    float rot[9];
    rot_matrix(rot, port_yaw(), 0.0f, 0.0f);
    vec3 t = rot_apply(rot, v3(1.0f, 0.0f, 0.0f)), u = v3(0.0f, 1.0f, 0.0f);
    static const float SZ[3] = { 1.0f, 0.625f, 0.375f };
    static const unsigned char COL[3][3] = { { 60, 255, 70 }, { 60, 240, 255 }, { 255, 50, 40 } };
    static const float CX[4] = { -1, 1, 1, -1 }, CY[4] = { -1, -1, 1, 1 };
    vec3 q[3][4];
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < 4; i++)
            q[k][i] = vadd(c, vadd(vscale(t, CX[i] * PORT_HALF * SZ[k]), vscale(u, CY[i] * PORT_HALF * SZ[k])));
    for (int k = 0; k < 3; k++) {
        v3d_color(COL[k][0], COL[k][1], COL[k][2]);
        for (int i = 0; i < 4; i++) v3d_line(q[k][i], q[k][(i + 1) & 3]);
        if (k < 2) for (int i = 0; i < 4; i++) v3d_line(q[k][i], q[k + 1][i]);
    }
}

static void c_draw(vp_dvg *d)
{
    if (fin >= 2) { fin_draw(d); return; }
    if (appr_t < APPR_LEN) { draw_approach(d); return; }
    v3d_begin(d, &W.cam);
    float cz = core_z();
    draw_shaft(W.cam.pos.z - 1.0f, floorf(W.cam.pos.z / RING) * RING + RING, fminf(pz + W.cam.fog_far, length));
    /* the chamber: a wider room, the reactor in it */
    if (pz > length - W.cam.fog_far) {
        v3d_color(90, 140, 255);
        float CW = 45.0f, CH = 30.0f;
        rect mouth = { -HW, -HH, HW, HH };
        draw_rect_z(&mouth, length, 0);
        v3d_line(v3(-HW, -HH, length), v3(-CW, -CH, length + 5));
        v3d_line(v3(HW, -HH, length), v3(CW, -CH, length + 5));
        v3d_line(v3(-HW, HH, length), v3(-CW, CH, length + 5));
        v3d_line(v3(HW, HH, length), v3(CW, CH, length + 5));
        rect room = { -CW, -CH, CW, CH };
        draw_rect_z(&room, length + 5, 0);
        draw_rect_z(&room, cz + 40, 0);
        v3d_line(v3(-CW, -CH, length + 5), v3(-CW, -CH, cz + 40));
        v3d_line(v3(CW, -CH, length + 5), v3(CW, -CH, cz + 40));
        v3d_line(v3(-CW, CH, length + 5), v3(-CW, CH, cz + 40));
        v3d_line(v3(CW, CH, length + 5), v3(CW, CH, cz + 40));
        if (!core_dead) {
            int flick = ((int)(W.time * 10)) & 1;
            if (core_hit_t > 0) draw_reactor(v3(0, 0, cz), port_yaw(), CORE_S, 255, 255, 255);
            else                draw_reactor(v3(0, 0, cz), port_yaw(), CORE_S, 255, flick ? 205 : 130, 55);
            v3d_color(70, 215, 255);
            v3d_line(v3(-10.5f * CORE_S, 0, cz), v3(-CW, 0, cz));
            v3d_line(v3( 10.5f * CORE_S, 0, cz), v3( CW, 0, cz));
            v3d_line(v3(0,  14.0f * CORE_S, cz), v3(0,  CH, cz));
            v3d_line(v3(0, -14.0f * CORE_S, cz), v3(0, -CH, cz));
            draw_port();
        }
    }
    for (int i = 0; i < MAX_PU; i++) {
        if (!pu[i].live) continue;
        draw_tie_fighter(v3(pu[i].x, pu[i].y, pu[i].z),         /* green, as 1983 */
                         0.0f, 0.0f,                    /* their backs to us */
                         pu[i].roll + 0.12f * sinf(pu[i].t * 2), 0.78f, pu[i].hit_t > 0);
    }
    if (torp_on == 1) { torpedo_draw(torp_p[0]); torpedo_draw(torp_p[1]); }
    boom_draw();
    fb_draw();
    /* Millennium Falcon view: ORIGINAL, COCKPIT (conical canopy), or EXTERIOR (3D YT-1300) */
    if (W.view_mode == VIEW_EXTERNAL) {
        float rot[9];
        rot_matrix(rot, W.aimx * 0.10f, W.aimy * 0.10f, roll);
        draw_millennium_falcon_3d(v3(px, py - 0.35f, pz), rot, 0.34f, W.time);
    } else if (W.view_mode == VIEW_COCKPIT) {
        draw_falcon_cockpit(d, -W.aimx * 130.0f, -W.aimy * 85.0f, 0.0f, W.time);
    } else {
        draw_falcon_view(d, -W.aimx * 130.0f, -W.aimy * 85.0f, 0.0f);
    }
    v3d_flush();
}

static int c_shoot(float sx, float sy)
{
    if (fin >= 2) return 0;
    for (int i = 0; i < MAX_PU; i++) {
        pursuer *p = &pu[i];
        if (!p->live || p->z < pz + 3) continue;
        if (screen_hit(v3(p->x, p->y, p->z), 3.0f, sx, sy, 30)) {
            p->live = 0;
            score_pop_spawn(v3(p->x, p->y, p->z), add_score_star(100));   /* ESB: TIE 100 */
            boom_spawn(v3(p->x, p->y, p->z), 3.0f, 255, 80, 40, 14);
            sfx_fx(SMP_TIE_EXPL, SFX_BOOM_S, 0.8f, 1.0f);
            sfx_say(SMP_NIEN_LAUGH, 1.0f, 0.3f, 6.0f);
            return 1;
        }
    }
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->type != OB_TURRET || o->z < pz + 3) continue;
        if (screen_hit(v3(o->tx, o->ty, o->z), 1.8f, sx, sy, 30)) {
            o->live = 0;
            score_pop_spawn(v3(o->tx, o->ty, o->z), add_score_star(10));    /* 1983's TRENCH TURRET 100 on ESB's scale */
            boom_spawn(v3(o->tx, o->ty, o->z), 2.0f, 255, 90, 90, 10);
            sfx_fx(SMP_TURRET_EXPL, SFX_BOOM_S, 0.7f, 1.2f);
            return 1;
        }
    }
    float dist = core_z() - pz;
    if (!core_dead && !torp_on && dist < W.cam.fog_far) {
        /* the port, facing us: the torpedoes go (1983 CLBLZ: one launch a pass) */
        float f;
        vec3 pp = port_pos(&f);
        if (f > PORT_SEEN && dist > PORT_DEC && screen_hit(pp, PORT_HIT, sx, sy, 0)) {
            torp_on = 1;
            torp_from = v3(px, py - 0.6f, pz + 1.0f);
            torp_z = torp_from.z;
            torp_p[0] = torp_p[1] = torp_from;
            fb_clear();                     /* (1983 PTHTBG: every shot in flight goes) */
            sfx_fx(SMP_TORPEDO, SFX_WHOOSH, 1.0f, 0.7f);
            return 1;
        }
        /* the drum itself takes no harm */
        if (screen_hit(v3(0, 0, core_z()), 6.0f * CORE_S, sx, sy, 0)) {
            core_hit_t = 0.12f;
            sfx_fx(SMP_REACTOR_HIT, SFX_FB_DOWN, 0.35f, 0.5f);
            return 1;
        }
    }
    return 0;
}

static int c_target(float *sx, float *sy)
{
    float x, y, z;
    if (fin) return 0;
    if (!core_dead && !torp_on && core_z() - pz < 260.0f) {
        float f;
        vec3 pp = port_pos(&f);
        if (f > 0.5f && cam_project(&W.cam, pp, &x, &y, &z)) { *sx = x; *sy = y; return 1; }
    }
    for (int i = 0; i < MAX_PU; i++) {
        if (!pu[i].live || pu[i].mode != 1) continue;
        if (cam_project(&W.cam, v3(pu[i].x, pu[i].y, pu[i].z), &x, &y, &z) && z > 15) { *sx = x; *sy = y; return 1; }
    }
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->type != OB_TURRET) continue;
        if (cam_project(&W.cam, v3(o->tx, o->ty, o->z), &x, &y, &z) && z > 30 && z < 150 &&
            x > 100 && x < 3995 && y > 100 && y < 3995) { *sx = x; *sy = y; return 1; }
    }
    return 0;
}

static void c_pilot(float *ax, float *ay)
{
    /* fly at the opening of the next blockade within 70 m */
    obst *n = next_blockade(70.0f);
    if (!n) return;
    float gx = 0, gy = 0;
    switch (n->type) {
    case OB_BARH: {
        float above = HH - n->r[0].y1, below = n->r[0].y0 + HH;
        gy = above > below ? (n->r[0].y1 + HH) * 0.5f : (n->r[0].y0 - HH) * 0.5f;
        gx = px;
    } break;
    case OB_BARV: {
        float right = HW - n->r[0].x1, left = n->r[0].x0 + HW;
        gx = right > left ? (n->r[0].x1 + HW) * 0.5f : (n->r[0].x0 - HW) * 0.5f;
        gy = py;
    } break;
    case OB_DOOR:
        gx = (n->r[0].x1 + n->r[1].x0) * 0.5f;
        gy = (n->r[2].y1 + n->r[3].y0) * 0.5f;
        break;
    case OB_ROTOR: {
        float t = (n->z - pz) / speed;
        float a = n->ang + n->spin * t + 0.785f;   /* between the arms then */
        gx = cosf(a) * 5.0f; gy = sinf(a) * 4.5f;
    } break;
    default:                                /* slot, cross, tube: their middle */
        gx = n->tx; gy = n->ty;
        break;
    }
    /* back into the picture's axes, as the yoke works */
    float sx = gx, sy = gy;
    if (view_rolls()) {
        float rx, ry, ux, uy;
        ship_axes(&rx, &ry, &ux, &uy);
        sx = gx * rx + gy * ry;
        sy = gx * ux + gy * uy;
    }
    *ax = sx / (HW - 1.6f);
    *ay = sy / (HH - 1.6f);
}

static int c_progress(void)
{
    if (core_dead) return 100;
    int p = (int)(pz * 95.0f / (core_z() - PORT_DEC));
    return p > 95 ? 95 : p;
}

/* HUD counter: the way left to the core (in 10 m) */
static int c_left(const char **name)
{
    *name = "TO CORE";
    if (core_dead) return 0;
    float left = core_z() - pz;
    return left > 0 ? (int)(left / 10.0f) + 1 : 0;
}

const level_api LV_CORE = {
    "DEATH STAR CORE RUN", "DEATH STAR II SUPERSTRUCTURE", "DESTROY THE MAIN REACTOR",
    "ALL RIGHT WEDGE GO FOR THE CORE",
    c_start, c_update, c_draw, c_shoot, c_target, c_pilot, c_stop, c_progress, c_left
};
