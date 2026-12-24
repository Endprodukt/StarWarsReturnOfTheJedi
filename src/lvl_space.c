/* lvl_space.c - Wave 2: Battle of Endor, the Millennium Falcon.
 *
 * The TIE fight is the space wave of Atari's 1983 Star Wars, after its own
 * program (the Star Wars Enhanced port, src/game: player.c, alien.c,
 * aliencpu.c, guns.c):
 *
 *   - The ship is not steered. It flies a fixed route, straight at the Star
 *     Destroyer at full speed (a rail shooter: no number of kills is asked
 *     for), and turns its view by itself toward the enemy it tracks, the first live
 *     one (AIM: the turn rate from where that enemy is in the view, at most
 *     about 66 degrees a second, easing in); with none left, toward the
 *     Death Star. The yoke moves only the sight. A hit rolls the ship.
 *   - The TIEs and Darth Vader are the 1983 drones, flight and fire: see
 *     "the TIEs" below.
 *
 * Then, added to the 1983 wave: the view turns ahead and the Falcon runs
 * along an Imperial-II Star Destroyer, some 60 m over its deck, beside the
 * bridge tower; its heavy turbolaser turrets turn and elevate onto the
 * Falcon, charge and fire. From wave 2 a second one follows. At the end, as
 * after the 1983 space wave, the view turns to the Death Star and the ship
 * closes on it, faster and faster, until it fills the screen.
 *
 * The world is in meters and to scale: Falcon 35 m, TIE 7 m, X-wing 12.5 m,
 * Star Destroyer 1,600 m, Mon Calamari cruiser 1,200 m, Death Star II 160 km
 * across, 420 km away.
 */
#include "game.h"

#include <stdio.h>
#include <string.h>

#define V_RAIL     150.0f      /* m/s along the destroyer */
/* s of the TIE fight, kills or not: 1983's space wave is 420 game frames (28 s),
 * the first one starts its timer at 39 (25.4 s) */
#define TIES_TIME  (rnd <= 1 ? 25.4f : 28.0f)
#define MAX_EN     4           /* the 1983 game's three slots, and a spare */
#define MAX_ALLY   2
#define MAX_FAR    14
#define MAX_DUST   42
#define MAX_BG     7
#define MAX_TUR    14

#define SD_SCALE   11.0f       /* model 146 units -> 1,600 m */
#define TUR_SCALE  6.0f        /* turret ~26 m across */
#define FALCON_SC  2.5f        /* model 13.8 units -> 35 m */
/* the TIEs a quarter over size: the 1983 picture (1020 x 1212 vector words on
 * a 4:3 tube) is stretched 1.58 across, its TIEs look that much wider (owner,
 * 2026-12-06: still too far off; the 1983 scale itself is ours) */
#define TIE_SC     1.75f       /* 7.3 m, x1.25 */
#define INT_SC     1.9f        /* 9.7 m, x1.25 */
#define FOCAL_TIES 2740.0f     /* the TIE fight: the 1983 view's 90 degrees across (PERS 512 Y/X) */
#define FOCAL_RUN  2300.0f     /* the destroyer run and the end, as before */
#define XW_SC      2.0f        /* 12.5 m */

#define DS_DIST    420000.0f
#define DS_RAD     80000.0f
#define DS_RATE    0.36f       /* the end: the station's distance closes by this share a second */
#define ENDOR_RAD  0.80f       /* the moon's radius on the screen, by its distance: over 4x the station's */
#define TUR_RANGE  1100.0f     /* turrets fire, and can be hit, from this close */
#define SD_SPEED   45.0f       /* the destroyer comes on at this */
#define SD_FAR     2500.0f     /* m: further off when the second one first shows */
#define SD_GAP     400.0f      /* m to its bow once that extra distance has closed */
#define SD_CLOSE   1.6f        /* 1/s: how fast that extra distance closes */

#define AIM_RATE   1.06f       /* rad/s: the view's turn at most (1983 AIM: R 127, about 61 deg/s) */
#define AIM_EASE   6.0f        /* rad/s per s: the turn rate follows at once, nearly (1983: set each frame) */

enum { PH_TIES, PH_TURN, PH_SD, PH_DS, PH_DONE };

typedef struct {
    int   live;     /* 0 free, 1 flying */
    int   kind;     /* 1 TIE/ln (green), 2 red: flies as Darth Vader's */
    int   hp, passed;
    int   pc, ret, op, tm;  /* its choreography: where, GOSUB's return, the op, its timer */
    unsigned cn, chst;      /* the UNTIL it waits for, its status (S_*) */
    int   tw, mv;           /* the step's twirls and moves */
    int   rol, glw;         /* hit: frames of tumbling and glowing */
    int   fin;              /* 1: one of the last TIEs, fleeing to the Death Star at the end */
    vec3  af, ar, au;       /* its frame (1983 X ahead, Y right, Z up) */
    vec3  q, q0, v;         /* to the player (this frame, the last), velocity per frame */
    vec3  f, r, u, f0, r0, u0;  /* its axes (this frame, the last) */
    float hit_t;
    vec3  p, df, dr, du;    /* as drawn: in between the frames */
} enemy;

typedef struct {
    int   live, near;
    float phase, speed;
    vec3  p, f;
} ally;

typedef struct {
    int   live, hp;
    vec3  loc;          /* on the ship, model units */
    vec3  wp;           /* world */
    float yaw, pitch;   /* where the guns point, ship frame */
    float cd, charge, hit_t;
    unsigned rs;        /* its own firing sequence */
} turret;

typedef struct { int live, red; vec3 a, b; float t; } streak;
typedef struct { vec3 pos; float yaw, pitch, roll; int kind; } bgship; /* 0 ISD, 1 MonCal, 2 Nebulon-B, 3 CR90 */

static enemy  en[MAX_EN];
static ally   al[MAX_ALLY];
static turret tu[MAX_TUR];
static streak fs[MAX_FAR];
static vec3   dust[MAX_DUST];
static bgship bg[MAX_BG];

static vec3  ppos;                 /* the Falcon */
static vec3  cf, cr, cu;           /* where it looks (the view's axes) */
static float yaw_r, pitch_r, roll_left, last_flash;
static int   aim_i = -1;        /* the TIE the view follows, until it is gone or out of reach */
static vec3  sd_pos;               /* the destroyer being passed */
static float sd_rot[9];
static int   sd_live, sd_side, sd_n, sd_total, ntur, tur_left, bonus_given;
static float sway_x, sway_y, rail_t, track_x, nose_x, nose_y, ds_d, ds_k;
static float far_t, won_t, sd_cd, phase_t, sd_far;
static int   phase, kills, rnd, diff, diff83;   /* TGPROB rows: over the destroyers, in the TIE fight */
static float rk;                   /* wave_pace(rnd): how fast and keen they come */
static sfx_vloop engine;

/* ---- helpers --------------------------------------------------------------- */

static vec3 vcross(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static void basis_to_rot(float m[9], vec3 r, vec3 u, vec3 f)
{
    m[0] = r.x; m[1] = u.x; m[2] = f.x;
    m[3] = r.y; m[4] = u.y; m[5] = f.y;
    m[6] = r.z; m[7] = u.z; m[8] = f.z;
}

static void basis_from_f(vec3 f, float bank, vec3 *r, vec3 *u)
{
    vec3 up = fabsf(f.y) < 0.95f ? v3(0, 1, 0) : v3(0, 0, 1);
    vec3 rr = vnorm(vcross(up, f));
    vec3 uu = vcross(f, rr);
    float c = cosf(bank), s = sinf(bank);
    *r = vadd(vscale(rr, c), vscale(uu, s));
    *u = vsub(vscale(uu, c), vscale(rr, s));
}

/* turn a toward b by ang (both unit and square to each other) */
static void turn2(vec3 *a, vec3 *b, float ang)
{
    float c = cosf(ang), s = sinf(ang);
    vec3 na = vadd(vscale(*a, c), vscale(*b, s));
    vec3 nb = vsub(vscale(*b, c), vscale(*a, s));
    *a = na; *b = nb;
}

static void square_up(vec3 *f, vec3 *r, vec3 *u)
{
    *f = vnorm(*f);
    *r = vnorm(vsub(*r, vscale(*f, vdot(*r, *f))));
    *u = vcross(*f, *r);
}

/* world direction into the destroyer's frame (rotation only) */
static vec3 rot_apply_t(const float m[9], vec3 v)
{
    return v3(m[0] * v.x + m[3] * v.y + m[6] * v.z,
              m[1] * v.x + m[4] * v.y + m[7] * v.z,
              m[2] * v.x + m[5] * v.y + m[8] * v.z);
}

static float wrap_pi(float a)
{
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}

static float approach(float v, float want, float step)
{
    float d = want - v;
    return d > step ? v + step : d < -step ? v - step : want;
}

static vec3 ds_dir(void) { return vnorm(v3(-0.42f, 0.20f, 1.0f)); }

/* the destroyer's dorsal hull height (model units) over local (x, z) */
static float deck_y(float x, float z) { return -0.1442f * fabsf(x) - 0.05714f * z + 4.8f; }
/* the top of what stands on the deck there (model units): the two stepped
 * tiers and the plinth under the tower, as draw_star_destroyer's occluders */
static float top_y(float x, float z)
{
    static const float T[2][5] = {          /* nose y, z; back x, y, z (models.c) */
        { 5.5f, 36.0f, 24.0f,  6.6f, -54.0f },
        { 9.6f, 10.0f, 15.5f, 10.6f, -52.0f },
    };
    float y = deck_y(x, z);
    for (int k = 0; k < 2; k++) {
        if (z > T[k][1] || z < T[k][4]) continue;
        float s = (T[k][1] - z) / (T[k][1] - T[k][4]);
        if (fabsf(x) < T[k][2] * s) y = fmaxf(y, T[k][0] + (T[k][3] - T[k][0]) * s);
    }
    if (fabsf(x) < 12.3f && z > -53.2f && z < -24.2f) y = fmaxf(y, 12.9f);
    return y;
}

static float hull_hw(float z)
{
    float t = (84.0f - z) / 146.0f;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return 3.5f + 41.0f * t;
}

/* ---- the TIEs: the 1983 space wave's drones ------------------------------------ *
 * As Atari's 1983 Star Wars (WSCPU.MAC in F:/_ref/star-wars: the wave sets
 * TSPWAV, the starting places TBG, the choreography tables TCH; CPUAL, the
 * drone CPU, as the port's aliencpu.c; owner, 2026-12-06: "the green ones
 * exactly as in the first game, the red ones exactly as Darth Vader").
 *
 *   - Three slots. The wave's set of groups (by the wave) gives the ships in
 *     order; a slot that comes free is filled at once by the next, at its
 *     starting place 248 m ahead (one ship size = 8 m apart), facing us.
 *   - Each ship runs its choreography: a little program of timed steps of
 *     twirls (roll, pitch, yaw 4.48 degrees a frame; T0 chases us: it turns
 *     toward us itself; T9 aims in front of us) and moves along its own axes
 *     (2 or 4 m a frame forward, up or down), with UNTIL (leave the step when
 *     a flag comes: AS we are in its sights, AG it fired, PN we are near, PS
 *     it is in our sight, AH it was hit), IF (R1 / R2 random bits), GOTO,
 *     GOSUB (SPLIT: the second-round groups first break apart).
 *   - It fires when it is in our view, not aiming in front of us, more than
 *     16 m before its nose and not glowing from a hit: on the wave's beat
 *     (every 16, 8 or 4 frames), by chance, only so many shots in flight
 *     (TGPROB by WV_HRD).
 *   - The red one flies as Darth Vader (TRTH1D groups): weaves in, chases
 *     us bobbing, then is mean as the others; and as 1983's Vader he is not
 *     shot down: a hit scores, he glows and tumbles for 31 frames and is
 *     thrown off (s_shoot; owner 2026-12-11, was shot down as the green ones
 *     since 2026-12-06). Only as one of the last ones fleeing at the end.
 * The logic runs at the 1983 game's frame rate (T83) and is drawn in
 * between; distances by the TIE's size (U83: 936 units high = 7.3 m). The
 * frame of a ship (its 1983 X ahead, Y right, Z up) is the TIE fight's way
 * ahead, or along the destroyer the view's at its start. */

#define T83   (1.0f / 15.0f)    /* s: one game frame (the cabinet ran ~14.8 a second in space) */
#define U83   (1.0f / 128.0f)   /* m per 1983 world unit */
#define ANG83 0.07813f          /* sin of one twirl step (0x4FF / 0x4000): 4.48 degrees */
#define COS83 0.99695f
#define ROL83 0.34766f          /* sin of the hit tumble (5696 / 0x4000): 20.34 degrees */
#define ROLC83 0.93762f

enum { C_RL = 1, C_RR = 2, C_PU = 4, C_PD = 8, C_YR = 0x10, C_YL = 0x20, C_T9 = 0x40, C_T0 = 0x80 };
enum { C_MD = 1, C_MD2 = 2, C_MU = 4, C_MU2 = 8, C_MF = 0x10, C_MF2 = 0x20 };
#define C_MF3 (C_MF + C_MF2)
#define C_MU3 (C_MU + C_MU2)
#define C_MD3 (C_MD + C_MD2)
enum { S_AH = 1, S_AS = 4, S_AV = 8, S_R1 = 0x10, S_R2 = 0x20, S_AG = 0x40,
       S_PN = 0x400, S_PS = 0x800, S_PV = 0x1000, S_PM = 0x2000 };

enum { OP_LABEL, OP_UNTIL, OP_IF, OP_GOTO, OP_GOSUB, OP_RET, OP_CT, OP_EXEC };
typedef struct { unsigned char op; unsigned short a; unsigned char tw, mv; } chop;

enum { L_2A1, L_1A1, L_2A2, L_1A2, L_2A3, L_1A3, L_1AZ,
       L_2B1, L_1B1, L_2B2, L_1B2, L_2B3, L_1B3, L_1BZ,
       L_2C1, L_1C1, L_2C2, L_1C2, L_2C3, L_1C3, L_1CZ,
       L_2D1, L_1D1, L_2D2, L_1D2, L_2D3, L_1D3,
       L_SPLIT, L_SP20, L_SP40, L_1DZ, L_1DZ20, L_COUNT };

#define LBL(l)        { OP_LABEL, l, 0, 0 }
#define UNTIL(m)      { OP_UNTIL, m, 0, 0 }
#define IF(m)         { OP_IF, m, 0, 0 }
#define GOTO(l)       { OP_GOTO, l, 0, 0 }
#define GOSUB(l)      { OP_GOSUB, l, 0, 0 }
#define RETURN        { OP_RET, 0, 0, 0 }
#define CT(t, tw, mv) { OP_CT, t, tw, mv }

/* the choreography tables, line by line after WSCPU.MAC (times as there: high
 * digit seconds, low quarter seconds) */
static const chop CH[] = {
    LBL(L_2A1), GOSUB(L_SPLIT),
    LBL(L_1A1),
    CT(0x40, 0, C_MF),                  /* TAKES ME HALFWAY TO PLAYER */
    CT(0x40, 0, C_MF2),
    CT(0x20, C_PU, C_MF),               /* PREPARE FOR TURNOVER */
    UNTIL(S_AS), CT(0x20, C_T0, 0),
    UNTIL(S_PN), CT(0x40, C_RL + C_T0, C_MF),
    UNTIL(S_AS), CT(0x20, C_T0, 0),
    UNTIL(0), GOTO(L_1AZ),

    LBL(L_2A2), GOSUB(L_SPLIT),
    LBL(L_1A2),
    CT(0x40, C_RR, C_MF2),              /* GO FAST TO OTHER WALL */
    CT(0x20, C_YR, C_MF),
    UNTIL(S_AS), CT(0x20, C_YR + C_T0, C_MF), UNTIL(0),
    CT(0x40, C_RR, C_MF),
    UNTIL(S_AS), CT(0x20, C_YR + C_T0, C_MF), UNTIL(0),
    CT(0x20, C_RR, C_MF2),
    UNTIL(S_AS), CT(0x20, C_YR + C_T0, C_MF), UNTIL(0),
    GOTO(L_1AZ),

    LBL(L_2A3), GOSUB(L_SPLIT),
    LBL(L_1A3),
    CT(0x40, C_RL, C_MF2),
    CT(0x20, C_YL, C_MF),
    UNTIL(S_AS), CT(0x20, C_YL + C_T0, C_MF), UNTIL(0),
    CT(0x40, C_RL, C_MF),
    UNTIL(S_AS), CT(0x20, C_YL + C_T0, C_MF), UNTIL(0),
    CT(0x20, C_RL, C_MF2),
    UNTIL(S_AS), CT(0x20, C_YL + C_T0, C_MF), UNTIL(0),
    GOTO(L_1AZ),

    LBL(L_1AZ),                         /* BE MEAN TO PLAYER */
    UNTIL(S_AS + S_AG), CT(0x20, C_RR + C_T0, C_MF2),
    UNTIL(S_AG), CT(0x20, C_RL, C_MF2),
    GOTO(L_1AZ),
    UNTIL(0), CT(0x10, 0, C_MU2),
    GOTO(L_1AZ),

    LBL(L_2B1), GOSUB(L_SPLIT),
    LBL(L_1B1),
    CT(0x20, 0, C_MF + C_MU), CT(0x20, 0, C_MF + C_MD),     /* PARTNERS PASS PLAYER */
    CT(0x20, 0, C_MF + C_MU), CT(0x20, 0, C_MF + C_MD),
    CT(0x20, C_PU, C_MF),               /* PREPARE FOR TURNOVER */
    UNTIL(S_AS), CT(0x20, C_T0, 0), UNTIL(0),
    CT(0x20, 0, C_MF + C_MU), CT(0x20, 0, C_MF + C_MD),     /* GOTO EDGE */
    CT(0x40, C_T0, C_MF + C_MU),
    CT(0x20, 0, C_MF + C_MU), CT(0x20, 0, C_MF + C_MD),
    UNTIL(S_AS), CT(0x20, C_T0, C_MU), UNTIL(0),
    GOTO(L_1BZ),

    LBL(L_2B2), GOSUB(L_SPLIT),
    LBL(L_1B2),
    CT(0x10, 0, C_MF + C_MU2), CT(0x10, 0, C_MF + C_MD2),   /* GOTO OTHER WALL */
    CT(0x10, 0, C_MF2 + C_MU2), CT(0x10, 0, C_MF2 + C_MD2),
    UNTIL(S_AS), CT(0x20, C_T0, C_MF + C_MD), UNTIL(0),
    UNTIL(S_AS), CT(0x20, C_T0, C_MF + C_MU), UNTIL(0),
    GOTO(L_1BZ),

    LBL(L_2B3), GOSUB(L_SPLIT),
    LBL(L_1B3),
    CT(0x10, 0, C_MF + C_MU2), CT(0x10, 0, C_MF + C_MD2),
    CT(0x10, 0, C_MF2 + C_MU2), CT(0x10, 0, C_MF2 + C_MD2),
    UNTIL(S_AS), CT(0x20, C_T0, C_MF + C_MD), UNTIL(0),
    GOTO(L_1BZ),

    LBL(L_1BZ),
    UNTIL(S_AS + S_AG), CT(0x20, C_RR + C_T0, C_MF2),
    UNTIL(S_AG), CT(0x20, C_RR, C_MF2),
    GOTO(L_1BZ),
    UNTIL(0), CT(0x10, 0, C_MU2),
    UNTIL(S_PN), CT(0x80, C_RR + C_T0, C_MF), UNTIL(0),
    CT(0x20, C_RR + C_T0, C_MU2), CT(0x20, C_RL + C_T0, C_MD2),
    CT(0x20, C_RL + C_T0, C_MU2), CT(0x20, C_RR + C_T0, C_MD2),
    GOTO(L_1BZ),

    LBL(L_2C1), GOSUB(L_SPLIT),
    LBL(L_1C1),
    CT(0x10, 0, C_MF + C_MU), CT(0x10, 0, C_MF + C_MD),     /* PARTNERS PASS PLAYER */
    CT(0x10, 0, C_MF + C_MU), CT(0x10, 0, C_MF + C_MD),
    CT(0x20, C_PU, C_MF),
    UNTIL(S_AS), CT(0x20, C_T0, 0), UNTIL(0),
    UNTIL(S_AS), CT(0x20, C_T0, C_MU), UNTIL(0),
    /* (no GOTO in the original: on into TCH2C2) */
    LBL(L_2C2), GOSUB(L_SPLIT),
    LBL(L_1C2),
    CT(0x20, C_RR + C_T0, C_MF + C_MU), CT(0x20, C_RR + C_T0, C_MF2 + C_MU),
    CT(0x20, C_YR, C_MF + C_MU),
    UNTIL(S_AS), CT(0x20, C_YR + C_T0, C_MF + C_MU), UNTIL(0),
    GOTO(L_1CZ),

    LBL(L_2C3), GOSUB(L_SPLIT),
    LBL(L_1C3),
    CT(0x20, C_RL + C_T0, C_MF + C_MU), CT(0x20, C_RL + C_T0, C_MF2 + C_MU),
    CT(0x20, C_YL, C_MF + C_MU),
    UNTIL(S_AS), CT(0x20, C_YL + C_T0, C_MF + C_MU), UNTIL(0),
    GOTO(L_1CZ),

    LBL(L_1CZ),
    UNTIL(S_AS + S_AG), CT(0x20, C_RR + C_T0, C_MF2 + C_MU),
    UNTIL(S_AG), CT(0x20, C_RL, C_MF2),
    GOTO(L_1CZ),
    UNTIL(0), CT(0x10, 0, C_MD2),
    GOTO(L_1CZ),

    LBL(L_2D1), GOSUB(L_SPLIT),
    LBL(L_1D1),
    UNTIL(S_PN), CT(0x80, C_RR + C_T0, C_MF + C_MU2), UNTIL(0),
    CT(0x80, C_RR + C_T0, C_MU2), CT(0x80, C_RR + C_T0, C_MU2),
    CT(0x80, C_RR + C_T0, C_MU2), CT(0x80, C_RR + C_T0, C_MU2),
    UNTIL(S_AS), CT(0x20, C_RL + C_T0, C_MU2), UNTIL(0),
    GOTO(L_1DZ),

    LBL(L_2D2), GOSUB(L_SPLIT),
    LBL(L_1D2),
    UNTIL(S_PN), CT(0x80, C_RR + C_T0, C_MF + C_MU2), UNTIL(0),
    CT(0x40, C_RL + C_T0, C_MU2),
    IF(S_R1), CT(0x20, C_RR + C_T0, C_MU2),
    IF(0), CT(0x40, C_RL + C_T0, C_MU2),
    IF(S_R1), CT(0x20, C_RL + C_T0, C_MU2),
    IF(0), CT(0x40, C_RL + C_T0, C_MU2),
    UNTIL(S_AS), CT(0x20, C_RR + C_T0, C_MU2), UNTIL(0),
    GOTO(L_1DZ),

    LBL(L_2D3), GOSUB(L_SPLIT),
    LBL(L_1D3),                         /* Darth Vader's */
    UNTIL(S_PN),
    CT(0x02, C_T0, C_MF + C_MU2), CT(0x02, C_T0, C_MF + C_MD2),
    CT(0x02, C_T0, C_MF + C_MU2), CT(0x02, C_T0, C_MF + C_MD2),
    CT(0x02, C_T0, C_MF + C_MU2), CT(0x02, C_T0, C_MF + C_MD2),
    CT(0x02, C_T0, C_MF + C_MU2), CT(0x02, C_T0, C_MF + C_MD2),
    UNTIL(0),
    UNTIL(S_AH),
    CT(0x20, C_T0 + C_YL + C_YR, C_MU2), CT(0x20, C_T0 + C_PU + C_PD, C_MU2),
    CT(0x20, C_T0 + C_YL + C_YR, C_MD2), CT(0x20, C_T0 + C_PU + C_PD, C_MD2),
    CT(0x20, C_T0 + C_YL + C_YR, C_MU2), CT(0x20, C_T0 + C_PU + C_PD, C_MU2),
    CT(0x20, C_T0 + C_YL + C_YR, C_MD2), CT(0x20, C_T0 + C_PU + C_PD, C_MD2),
    UNTIL(S_AS), CT(0x20, C_RL + C_T0, C_MF), UNTIL(0),
    GOTO(L_1DZ),

    LBL(L_SPLIT),
    CT(0x01, C_T0, C_MF),               /* ALLOW RANDOM TO GET SET */
    IF(S_R1), GOTO(L_SP20),
    IF(S_R2), CT(0x20, C_T0, C_MF3 + C_MU3), GOTO(L_SP40),
    IF(0), CT(0x20, C_T0, C_MF3 + C_MD3), GOTO(L_SP40),
    LBL(L_SP20),
    IF(S_R2), CT(0x20, C_T0 + C_RR, C_MF3 + C_MU3), GOTO(L_SP40),
    IF(0), CT(0x20, C_T0 + C_RR, C_MF3 + C_MD3), GOTO(L_SP40),
    LBL(L_SP40),
    IF(S_R2), CT(0x20, C_T9 + C_RL, C_MF2),
    IF(0), RETURN,

    LBL(L_1DZ),
    CT(0x10, 0, C_MU2),
    UNTIL(S_PN), CT(0x40, C_RL + C_T0, C_MF2),
    UNTIL(S_AS + S_AG), CT(0x20, C_RR + C_T0, C_MF2),
    UNTIL(S_AG), CT(0x20, C_RL, C_MF),
    UNTIL(0),
    UNTIL(S_PN + S_PS), CT(0x40, C_RL + C_T0, C_MF2),
    UNTIL(S_AS + S_AG + S_PS), CT(0x20, C_RR + C_T0, C_MF2),
    UNTIL(S_AG + S_PS), CT(0x20, C_RL, C_MF),
    UNTIL(0),
    IF(S_PS), GOTO(L_1DZ20),
    IF(0), GOTO(L_1DZ),
    LBL(L_1DZ20),
    IF(S_R1), CT(0x20, C_RR, C_MU2), GOTO(L_1DZ),
    IF(0), CT(0x20, C_RL, C_MF2), GOTO(L_1DZ),
};
#define NCH ((int)(sizeof CH / sizeof CH[0]))
static int ch_at[L_COUNT];              /* where each label is in CH */

/* the waves: a ship is its kind (1 TIE, 2 Darth Vader), program and starting
 * place (in ship sizes: right, up); a group is three, the 2Z group eighteen */
typedef struct { unsigned char kind, prog; signed char y, z; } wship;
#define S1A(p) { 1, L_##p##1, 0, 1 }, { 1, L_##p##2, -1, 0 }, { 1, L_##p##3, 1, 0 }
#define S1D(p) { 1, L_##p##1, -2, 0 }, { 1, L_##p##2, 2, 0 }, { 1, L_##p##3, 0, 2 }
static const wship G1A[] = { S1A(1A) }, G1B[] = { S1A(1B) }, G1C[] = { S1A(1C) }, G1D[] = { S1D(1D) };
static const wship GRTH[] = { { 1, L_1D1, -2, 0 }, { 1, L_1D2, 2, 0 }, { 2, L_1D3, 0, 2 } };
static const wship G2A[] = { S1A(2A) }, G2B[] = { S1A(2B) }, G2C[] = { S1A(2C) }, G2D[] = { S1D(2D) };
static const wship G2Z[] = { S1A(2A), S1D(2D), S1A(2B), S1D(2D), S1A(2C), S1D(2D) };
typedef struct { const wship *s; int n; } wgroup;
#define GR(g) { g, (int)(sizeof g / sizeof g[0]) }
static const wgroup SETS[6][7] = {
    { GR(G1A), GR(G2B), GR(G2C), GR(G2Z) },
    { GR(G1B), GR(GRTH), GR(G2D), GR(G2C), GR(G2Z) },
    { GR(G1C), GR(GRTH), GR(G2D), GR(G2A), GR(G2B), GR(G2C), GR(G2Z) },
    { GR(GRTH), GR(G2D), GR(G2A), GR(G2B), GR(G2C), GR(G2Z) },
    { GR(G1D), GR(GRTH), GR(G2C), GR(G2D), GR(G2B), GR(G2Z) },
    { GR(GRTH), GR(G2D), GR(G2B), GR(G2D), GR(G2C), GR(G2Z) },
};

/* TGPROB (aliencpu.c): the beat (frame mask), the odds (fires when a random
 * byte is above it) and the shots allowed in flight, by WV_HRD */
static const struct { unsigned char mask, prob, guns; } TGPROB[11] = {
    { 0x0f, 0x80, 1 }, { 0x0f, 0x80, 1 }, { 0x0f, 0x80, 2 }, { 0x0f, 0x40, 3 }, { 0x07, 0x80, 4 },
    { 0x07, 0x20, 5 }, { 0x07, 0x20, 6 }, { 0x03, 0x80, 6 }, { 0x03, 0x60, 6 }, { 0x03, 0x40, 6 },
    { 0x03, 0x30, 6 },
};

static int   wv_set, wv_lvl, wv_i;      /* the wave's set, its group, the next ship in it */
static unsigned tick83;                 /* game frames so far */
static float tie_acc;                   /* time toward the next game frame */

static int ct_len(unsigned a)           /* .CT: the step's timer (it runs one frame more) */
{
    if (a > 0x73) a = 0x73;
    return (int)((4u + ((a & 0x70u) << 1) + ((a & 3u) << 3)) >> 1);
}

static int count_live(int kind)
{
    int n = 0;
    for (int i = 0; i < MAX_EN; i++) if (en[i].live && (!kind || en[i].kind == kind)) n++;
    return n;
}

/* CHNXT: the next instruction; UNTIL is taken at once */
static void ch_load(enemy *e)
{
    for (int g = 0; g < NCH; g++) {
        const chop *c = &CH[e->pc];
        if (c->op == OP_LABEL) { e->pc++; continue; }
        if (c->op == OP_UNTIL) { e->cn = c->a; e->pc++; continue; }
        e->op = c->op;
        return;
    }
}

/* CHOPDO: one frame of the choreography */
static void ch_do(enemy *e)
{
    for (int g = 0; g < 64; g++) {
        if (e->chst & e->cn) {          /* the event came: on to the next UNTIL */
            while (CH[e->pc].op != OP_UNTIL) e->pc++;
            ch_load(e);
            continue;
        }
        const chop *c = &CH[e->pc];
        switch (e->op) {
        case OP_EXEC:
            if (--e->tm >= 0) return;
            ch_load(e);
            break;
        case OP_CT:
            e->tm = ct_len(c->a);
            e->tw = c->tw;
            e->mv = c->mv;
            e->pc++;
            e->op = OP_EXEC;
            return;
        case OP_IF: {
            int pc = e->pc;
            for (;;) {
                if (CH[pc].a == 0 || (e->chst & CH[pc].a)) { e->pc = pc + 1; break; }
                do pc++; while (CH[pc].op != OP_IF);
            }
            ch_load(e);
        }   break;
        case OP_GOTO:  e->pc = ch_at[c->a]; ch_load(e); break;
        case OP_GOSUB: e->ret = e->pc + 1; e->pc = ch_at[c->a]; ch_load(e); break;
        case OP_RET:   e->pc = e->ret; ch_load(e); break;
        default:       return;
        }
    }
}

/* turns about its own axes: roll (right +), pitch (up +), yaw (right +) */
static void ship_roll(enemy *e, float s, float c)
{
    vec3 u = vadd(vscale(e->u, c), vscale(e->r, s)), r = vsub(vscale(e->r, c), vscale(e->u, s));
    e->u = u; e->r = r;
}
static void ship_pitch(enemy *e, float s, float c)
{
    vec3 f = vadd(vscale(e->f, c), vscale(e->u, s)), u = vsub(vscale(e->u, c), vscale(e->f, s));
    e->f = f; e->u = u;
}
static void ship_yaw(enemy *e, float s, float c)
{
    vec3 f = vadd(vscale(e->f, c), vscale(e->r, s)), r = vsub(vscale(e->r, c), vscale(e->f, s));
    e->f = f; e->r = r;
}

/* NWASHP: the next ship of the wave into slot i (ADASHP: at a group's end the
 * next group, the last one over again) */
static void add_ship(int i)
{
    const wgroup *grp = &SETS[wv_set][wv_lvl];
    if (wv_i >= grp->n) {
        if (wv_lvl + 1 < 7 && SETS[wv_set][wv_lvl + 1].n) wv_lvl++;
        grp = &SETS[wv_set][wv_lvl];
        wv_i = 0;
    }
    const wship *w = &grp->s[wv_i++];
    enemy *e = &en[i];
    memset(e, 0, sizeof *e);
    e->live = 1;
    e->kind = w->kind;
    e->hp = 1;
    /* 1983 (traced from the port, 2026-12-10): the ship starts facing -X and TBG
     * puts the TIEs at +X: behind it. The view needs 3.5 s to
     * come round to them (no enemy before the nose at the start, the first shot
     * after 4 s), and they are met 30 degrees off the middle, not head-on. Ours
     * had them straight ahead, flying into the sight (owner 2026-12-10). */
    if (phase == PH_TIES) { e->af = v3(0, 0, -1); e->ar = v3(-1, 0, 0); e->au = v3(0, 1, 0); }
    else { e->af = cf; e->ar = cr; e->au = cu; }
    /* TBG: 7C00 ahead, a ship size (400) a step; facing us */
    e->q = vadd(vadd(vscale(e->af, 0x7C00 * U83), vscale(e->ar, w->y * 0x400 * U83)),
                vscale(e->au, w->z * 0x400 * U83));
    e->q0 = e->q;
    e->f = vscale(e->af, -1.0f); e->r = vscale(e->ar, -1.0f); e->u = e->au;
    e->f0 = e->f; e->r0 = e->r; e->u0 = e->u;
    e->pc = ch_at[w->prog];
    ch_load(e);
    ch_do(e);                           /* NWASHP runs the first step at once */
}

/* S2VW: 1983 draws a ship only when its centre is in front of the eye, in the
 * 90 degree cone (|Y| < X, |Z| < X); behind or beside the eye it is not there
 * (q: from the Falcon) */
static int seen83(vec3 q)
{
    float z = vdot(q, cf), x = vdot(q, cr), y = vdot(q, cu);
    return z > 0x20 * U83 && z <= 0xFE00 * U83 && fabsf(x) < z && fabsf(y) < z;
}

/* one game frame of a ship: CPUAL, then the player's view of it (S2VW) */
static void ship_frame(enemy *e, int over)
{
    e->q0 = e->q; e->f0 = e->f; e->r0 = e->r; e->u0 = e->u;
    if (e->glw > 0) e->glw--;
    if (over) {                         /* CPURET: away ahead and toward the middle */
        /* toward the middle only while a high byte is 9 or more; gone when
         * X runs out and it is in the middle */
        float a = vdot(e->q, e->af), y = vdot(e->q, e->ar), z = vdot(e->q, e->au);
        const float mid = 9 * 256 * U83;
        int out = fabsf(y) >= mid || fabsf(z) >= mid;
        if (fabsf(y) >= mid) y += y > 0 ? -4.0f : 4.0f;
        if (fabsf(z) >= mid) z += z > 0 ? -6.0f : 6.0f;
        /* the last ones flee slower than 1983's 0x400 (2 s from 25 m): about 3 s
         * to shoot them (owner 2026-12-12: "ein kurzes Zeitfenster") */
        float step = (e->fin ? 0x280 : 0x400) * U83;
        if (a + step > 0x7FFF * U83) { if (!out) { e->live = 0; return; } }
        else a += step;
        e->q = vadd(vadd(vscale(e->af, a), vscale(e->ar, y)), vscale(e->au, z));
        return;
    }
    ch_do(e);
    e->chst = (e->chst & S_PV) | (crnd_u() & (S_R1 | S_R2));
    int cp_rl = 0, cp_pt = 0, cp_yw = 0;
    if (e->rol > 0) {                   /* hit: it tumbles, no twirls */
        e->rol--;
        ship_roll(e, ROL83, ROLC83);
    } else {
        if (e->tw & C_RL) { ship_roll(e, -ANG83, COS83); cp_rl--; }
        if (e->tw & C_RR) { ship_roll(e, ANG83, COS83); cp_rl++; }
        if (e->tw & C_PU) { ship_pitch(e, ANG83, COS83); cp_pt++; }
        if (e->tw & C_PD) { ship_pitch(e, -ANG83, COS83); cp_pt--; }
        if (e->tw & C_YR) { ship_yaw(e, ANG83, COS83); cp_yw++; }
        if (e->tw & C_YL) { ship_yaw(e, -ANG83, COS83); cp_yw--; }
    }
    if (e->glw == 0) {                  /* CPUMVL: no new velocity while it glows */
        e->v = v3(0, 0, 0);
        const float s1 = 0x100 * U83, s2 = 0x200 * U83;
        if (e->mv & C_MD)  e->v = vsub(e->v, vscale(e->u, s1));
        if (e->mv & C_MD2) e->v = vsub(e->v, vscale(e->u, s2));
        if (e->mv & C_MU)  e->v = vadd(e->v, vscale(e->u, s1));
        if (e->mv & C_MU2) e->v = vadd(e->v, vscale(e->u, s2));
        if (e->mv & C_MF)  e->v = vadd(e->v, vscale(e->f, s1));
        if (e->mv & C_MF2) e->v = vadd(e->v, vscale(e->f, s2));
    }
    e->q = vadd(e->q, e->v);
    {   /* CPCHKL: within reach */
        const float lim = 0x7CFF * U83, nlim = -0x7D00 * U83;
        float a = vdot(e->q, e->af), y = vdot(e->q, e->ar), z = vdot(e->q, e->au);
        a = fmaxf(nlim, fminf(lim, a)); y = fmaxf(nlim, fminf(lim, y)); z = fmaxf(nlim, fminf(lim, z));
        e->q = vadd(vadd(vscale(e->af, a), vscale(e->ar, y)), vscale(e->au, z));
    }
    square_up(&e->f, &e->r, &e->u);

    /* the player seen from the ship (T9: a point 32 m in front of the player) */
    vec3 d = vscale(e->q, -1.0f);
    if (e->tw & C_T9) d = vadd(d, vscale(e->af, 0x1000 * U83));
    float x = vdot(d, e->f), y = vdot(d, e->r), z = vdot(d, e->u);
    if (x > 0 && x < 0x8000 * U83) {
        e->chst |= S_AV;
        if (y * y + z * z <= 1448.0f * 1448.0f * U83 * U83) e->chst |= S_AS;
    }
    /* fire: on our screen (1983: anywhere in view), not aiming in front
     * of us, not too close, not glowing; on the beat, by chance, guns free */
    int ti = phase == PH_TIES ? diff83 : diff;
    if (ti > 10) ti = 10;
    if ((e->chst & S_PV) && !(e->tw & C_T9) && x > 0x800 * U83 && e->glw == 0 &&
        (tick83 & TGPROB[ti].mask) == 0 && (crnd_u() & 0xFF) > TGPROB[ti].prob &&
        fb_guns() < TGPROB[ti].guns) {      /* a gun is free only once its shot is quite gone (1983) */
        /* anywhere it is seen (C$PV: the 90 degree view, wider than the board), as 1983
         * (owner 2026-12-11: exactly; was only while on the board) */
        fb_spawn(vadd(ppos, e->q), 1.0f, 0.0f, SMP_TIE_FIRE);
        e->chst |= S_AG;
    }
    if (e->tw & C_T0) {                 /* chase: turn toward us, roll to help */
        const float off = 0x200 * U83;
        if (cp_yw == 0) {
            ship_yaw(e, y >= 0 ? ANG83 : -ANG83, COS83);
            if (cp_rl == 0 && fabsf(z) >= off) {
                ship_roll(e, (z >= 0) == (y >= 0) ? -ANG83 : ANG83, COS83);
                cp_rl = 1;
            }
        }
        if (cp_pt == 0) {
            ship_pitch(e, z >= 0 ? ANG83 : -ANG83, COS83);
            if (cp_rl == 0 && fabsf(y) >= off)
                ship_roll(e, (z >= 0) == (y >= 0) ? ANG83 : -ANG83, COS83);
        }
        square_up(&e->f, &e->r, &e->u);
    }
    e->chst &= ~S_PV;

    /* S2VW: as the player sees it */
    float dist = vlen(e->q);
    if (dist <= 0x1800 * U83 * 2.0f) e->chst |= S_PM;
    if (dist <= 0x1000 * U83) e->chst |= S_PN;
    if (!e->passed && dist <= 3238.0f * U83) {              /* the pass-by */
        e->passed = 1;
        sfx_fx(e->kind == 2 ? SMP_TIEI_FLYBY : SMP_TIE_FLYBY, SFX_WHOOSH, 0.75f, e->kind == 2 ? 1.35f : 1.05f);
        if (dist < 15.0f) W.shake = fminf(1.0f, W.shake + 0.35f);
    } else if (e->passed && dist > 40.0f) e->passed = 0;
    if (seen83(e->q)) {
        e->chst |= S_PV;
        float px_, py_, pz_;
        if (e->live == 1 && cam_project(&W.cam, vadd(ppos, e->q), &px_, &py_, &pz_)) {
            /* in our sight: within three times its size and the cursor's */
            float s = W.cam.focal * 1.25f / fmaxf(pz_, 1.0f) + 40.0f;
            float ox = fabsf(px_ - W.cross_x), oy = fabsf(py_ - W.cross_y);
            if (ox + oy <= 3.0f * s) e->chst |= S_PS;
        }
    }
}

/* the end: three TIEs (with any still about) run before us for the Death Star,
 * a last chance for points (owner 2026-12-10: "die muss man noch abschießen
 * können"); they do not fire, as CPURET */
static void fin_ties(void)
{
    vec3 f = ds_dir();
    vec3 r = vnorm(vcross(v3(0, 1, 0), f)), u = vcross(f, r);
    /* close before us, as 1983's are at the fight's end (owner 2026-12-12: at
     * 55..95 m they were dots, not seen on the tube) */
    static const float SP[3][3] = { { 18.0f, -5.0f, 1.5f }, { 24.0f, 4.5f, -1.0f }, { 30.0f, 0.5f, 3.5f } };
    /* any still about are put before us too (owner 2026-12-12: none were seen;
     * the ones left from the destroyer run were 120..290 m off, beside and
     * behind us, and ran out of sight); more than three go */
    for (int k = 0, i = 0; i < MAX_EN; i++) {
        enemy *e = &en[i];
        int kind = e->live ? e->kind : 1;
        if (k >= 3) { e->live = 0; continue; }
        memset(e, 0, sizeof *e);
        e->live = 1;
        e->kind = kind;
        e->hp = 1;
        e->fin = 1;
        e->af = f; e->ar = r; e->au = u;
        e->q = vadd(vadd(vscale(f, SP[k][0]), vscale(r, SP[k][1])), vscale(u, SP[k][2]));
        e->q0 = e->q;
        e->f = f; e->r = r; e->u = u;          /* tails to us: away they go */
        e->f0 = f; e->r0 = r; e->u0 = u;
        e->p = vadd(ppos, e->q);
        e->df = f; e->dr = r; e->du = u;
        k++;
    }
}

static void update_ties(float dt)
{
    int over = phase >= PH_DS || W.finishing;
    int slots = phase == PH_TIES ? 3 : phase == PH_SD ? (rnd <= 2 ? 2 : 3) : 0;
    tie_acc += dt;
    while (tie_acc >= T83) {
        tie_acc -= T83;
        tick83++;
        for (int i = 0; i < MAX_EN; i++)
            if (en[i].live) ship_frame(&en[i], over);
        /* ADASHP: after the ships' frame, one free slot a frame is filled */
        if (!over && count_live(0) < slots)
            for (int i = 0; i < MAX_EN; i++)
                if (!en[i].live) { add_ship(i); break; }
    }
    /* drawn in between the game frames */
    float k = tie_acc / T83;
    for (int i = 0; i < MAX_EN; i++) {
        enemy *e = &en[i];
        if (!e->live) continue;
        if (e->hit_t > 0) e->hit_t -= dt;
        e->p = vadd(ppos, vadd(e->q0, vscale(vsub(e->q, e->q0), k)));
        e->df = vnorm(vadd(e->f0, vscale(vsub(e->f, e->f0), k)));
        e->dr = vnorm(vadd(e->r0, vscale(vsub(e->r, e->r0), k)));
        e->du = vnorm(vadd(e->u0, vscale(vsub(e->u, e->u0), k)));
    }
}

/* ---- the ship's view: AIM ---------------------------------------------------- */

static void aim_view(float dt)
{
    /* as the 1983 ship's AIM: a live enemy not glowing from a hit, wherever it
     * is (behind: the largest turn), kept while it lasts; then the next slot on,
     * only past the last one the first again (owner 2026-12-20: always the first
     * brought the red one back at once after a hit; in 1983 he is gone a while); with
     * none, the way to the destroyer. The TIEs break past and come round, and the
     * view turns after them (owner, 2026-12-06: as in the first game). */
    vec3 tgt = vadd(ppos, v3(0, 0, 10000.0f));
    if (aim_i >= 0 && (en[aim_i].live != 1 || en[aim_i].glw > 0)) {
        do aim_i++; while (aim_i < MAX_EN && (en[aim_i].live != 1 || en[aim_i].glw > 0));
        if (aim_i >= MAX_EN) aim_i = -1;
    }
    for (int i = 0; aim_i < 0 && i < MAX_EN; i++)
        if (en[i].live == 1 && en[i].glw == 0) aim_i = i;
    if (aim_i >= 0 && en[aim_i].hit_t <= 0) tgt = en[aim_i].p;
    vec3 d = vsub(tgt, ppos);
    float x = vdot(d, cr), y = vdot(d, cu), z = vdot(d, cf);
    float wy, wp;
    {
        /* 1983 AIMA, as it stands there: X, Y and Z (the enemy as the ship sees it)
         * are doubled together until the first of them is past 4000; the high
         * bytes of Y and Z are the rates of turn. Behind the ship (X's high byte
         * not above 0) only Y and Z count. So the rate is 64..127 times Y/X in
         * front, and behind it the larger axis turns at 64..127, not always the
         * most: the view comes round in 3.5 s and trails the TIE it follows
         * (traced from the port 2026-12-10). 4.99 degrees a frame at 156. */
        const float K = 4.99f * 0.0174533f / 156.0f / T83;
        float X = z / U83, Y = x / U83, Z = y / U83;
        float m = fmaxf(fmaxf(fabsf(Y), fabsf(Z)), X >= 256.0f ? X : 1.0f), sc = 1.0f;
        while (m * sc < 16384.0f) sc *= 2.0f;
        wy = fmaxf(-AIM_RATE, fminf(AIM_RATE, floorf(Y * sc / 256.0f) * K));
        wp = fmaxf(-AIM_RATE, fminf(AIM_RATE, floorf(Z * sc / 256.0f) * K));
    }
    yaw_r = approach(yaw_r, wy, AIM_EASE * dt);
    pitch_r = approach(pitch_r, wp, AIM_EASE * dt);
    turn2(&cf, &cr, yaw_r * dt);
    turn2(&cf, &cu, pitch_r * dt);
    /* a hit rolls the ship (4.48 degrees a game frame) */
    if (W.hit_flash > last_flash + 0.01f) roll_left += (fxrnd() < 0.5f ? -1.0f : 1.0f) * 0.62f;
    last_flash = W.hit_flash;
    if (roll_left != 0) {
        float step = 1.3f * dt, r = roll_left > 0 ? fminf(roll_left, step) : fmaxf(roll_left, -step);
        roll_left -= r;
        turn2(&cr, &cu, r);
    }
    square_up(&cf, &cr, &cu);
}

/* turn the view, level, toward want (unit): ahead for the destroyer run,
 * at the Death Star at the end */
static int turn_view(vec3 want, float dt)
{
    float c = vdot(cf, want);
    float step = AIM_RATE * dt;
    if (c < 0.9995f) {
        vec3 side = vnorm(vsub(want, vscale(cf, c)));
        float ang = fminf(acosf(fmaxf(-1.0f, c)), step);
        vec3 nf = vadd(vscale(cf, cosf(ang)), vscale(side, sinf(ang)));
        cf = vnorm(nf);
    } else cf = want;
    /* roll level */
    vec3 r_want = vnorm(vcross(v3(0, 1, 0), cf));
    float rc = vdot(cr, r_want);
    cr = vnorm(vadd(cr, vscale(vsub(r_want, cr), fminf(1.0f, 2.5f * dt))));
    square_up(&cf, &cr, &cu);
    return c > 0.9995f && rc > 0.999f;
}

/* ---- the Star Destroyer run ------------------------------------------------ *
 * The destroyer steams toward the Falcon; the Falcon passes along its deck,
 * some 60 m up, beside the bridge tower and under its wings. */

static void start_destroyer(int k)
{
    sd_side = (k & 1) ? 1 : -1;
    rot_matrix(sd_rot, 3.14159265f, 0.0f, 0.0f);    /* bow toward the Falcon */
    /* the lane: well clear of the bridge's wings (16.2), high enough to see over
     * the tiers onto the turrets across the ridge (user: at 16.5 and 7 up the
     * far half of the guns was hidden and the bridge passed within meters) */
    float lx = sd_side * (20.0f + frnd() * 1.0f), ly = 14.0f;
    vec3 w = rot_apply(sd_rot, v3(lx * SD_SCALE, ly * SD_SCALE, 0));
    sd_pos = v3(ppos.x - w.x, ppos.y - w.y, ppos.z + SD_GAP + 84.0f * SD_SCALE);
    /* it comes up out of the distance instead of appearing near */
    /* the first one stands where the flight through the TIEs ends: in sight from
     * the start and growing all the way (nothing closes it up artificially) */
    sd_far = k == 0 ? V_RAIL * TIES_TIME + 300.0f : SD_FAR;
    sd_pos.z += sd_far;
    track_x = ppos.x;
    sd_live = 1;
    bonus_given = 0;

    ntur = 6 + 2 * (rnd >= 6);
    if (ntur > MAX_TUR) ntur = MAX_TUR;
    for (int i = 0; i < MAX_TUR; i++) tu[i].live = 0;
    for (int i = 0; i < ntur; i++) {
        turret *t = &tu[i];
        float z = 70.0f - i * (126.0f / (ntur - 1));
        float maxx = hull_hw(z) - 3.0f;
        /* all on our side of the ridge (owner 2026-12-08: those across it were
         * hidden, fired out of nowhere and could not be hit; was every third) */
        float near_side = 1.0f;
        float x = near_side * (3.0f + frnd() * fmaxf(0.5f, (near_side < 0 ? fminf(maxx, 10.0f) : maxx) - 3.0f));
        if (near_side > 0 && x > fabsf(lx) + 6.0f) x = fabsf(lx) + 6.0f * frnd();
        x *= sd_side;
        t->live = 1;
        t->hp = 1 + (rnd >= 2) + (rnd >= 6);
        t->loc = v3(x, top_y(x, z), z);       /* on a tier where one stands there */
        t->wp = vadd(sd_pos, rot_apply(sd_rot, vscale(t->loc, SD_SCALE)));
        t->yaw = srnd() * 3.0f;
        t->pitch = 0.1f;
        t->rs = rng_seed(0x5A00u + (unsigned)(k * 32 + i));
        t->cd = 0.3f + prnd(&t->rs) * 1.0f;
        t->charge = 0;
        t->hit_t = 0;
    }
    tur_left = ntur;
    sd_cd = 0.6f;
    if (!W.demo) alert_show(k == 0 ? "STAR DESTROYER AHEAD! TAKE OUT ITS TURBOLASERS"
                                   : "SECOND STAR DESTROYER!", 255, 235, 50, 3.0f);
}

/* the guns by the wave's number too (W.wave, from 0): waves 1 and 2 as they
 * were, a game begun on wave 5 keen from its first destroyer (owner
 * 2026-12-18: there it did not fire once) */
static float rk_sd(void)
{
    return fminf(5.0f, rk + 1.0f * fmaxf(0.0f, (float)(W.wave - 1)));
}

static void update_destroyer(float dt)
{
    if (!sd_live) return;
    if (sd_cd > 0) sd_cd -= dt;
    sd_pos.z -= SD_SPEED * dt;
    if (sd_far > 0.0f) {
        float dz = sd_far * (1.0f - expf(-SD_CLOSE * dt));
        if (sd_far < 5.0f) dz = sd_far;
        sd_far -= dz;
        sd_pos.z -= dz;
    }
    /* its guns by the wave (rk_sd) */
    float rk = rk_sd();
    float slew = fminf(2.2f, 0.75f + 0.22f * (rk - 1.0f));
    float charge_time = fmaxf(0.2f, 0.45f - 0.05f * (rk - 1.0f));
    int ti = diff > 10 ? 10 : diff;
    int guns = TGPROB[ti].guns + 1;
    for (int i = 0; i < ntur; i++) {
        turret *t = &tu[i];
        if (!t->live) continue;
        t->wp = vadd(sd_pos, rot_apply(sd_rot, vscale(t->loc, SD_SCALE)));
        if (t->hit_t > 0) t->hit_t -= dt;
        if (t->cd > 0) t->cd -= dt;
        vec3 to = vsub(ppos, t->wp);
        float dist = vlen(to);
        if (dist > 2500.0f) continue;
        /* turn and elevate onto the Falcon */
        vec3 l = rot_apply_t(sd_rot, to);
        float want_yaw = atan2f(l.x, l.z);
        float want_pitch = atan2f(l.y, sqrtf(l.x * l.x + l.z * l.z));
        want_pitch = fmaxf(0.0f, fminf(1.45f, want_pitch));
        float dy = wrap_pi(want_yaw - t->yaw);
        t->yaw = wrap_pi(t->yaw + (dy > 0 ? fminf(dy, slew * dt) : fmaxf(dy, -slew * dt)));
        t->pitch = approach(t->pitch, want_pitch, slew * 0.8f * dt);
        int aimed = fabsf(wrap_pi(want_yaw - t->yaw)) < 0.12f && fabsf(want_pitch - t->pitch) < 0.12f;

        /* as the TIEs: only from where the player sees it, within the sight's
         * reach (owner, 2026-12-05: shots came from off the screen) */
        float tx_, ty_, tz_;
        int seen = cam_project(&W.cam, t->wp, &tx_, &ty_, &tz_) && tz_ > 40.0f && in_sight_reach(tx_, ty_);
        if (t->charge > 0) {
            t->charge -= dt;
            if (t->charge <= 0 && seen) {
                fb_spawn(sd_turret_muzzle(t->wp, sd_rot, TUR_SCALE, t->yaw, t->pitch), 1.0f, 0.0f, SMP_TURBOLASER);
                t->cd = fmaxf(0.9f, 2.3f - 0.3f * (rk - 1.0f)) + crnd() * 0.8f;
            }
        } else if (!W.finishing && aimed && t->cd <= 0 && sd_cd <= 0 && seen &&
                   dist < TUR_RANGE + 120.0f * (rk - 1.0f) && fb_live() < guns) {
            t->charge = charge_time;
            sd_cd = fmaxf(0.2f, 0.62f - 0.08f * (rk - 1.0f));
        }
    }
}

/* ---- level interface ------------------------------------------------------- */

static int talk;        /* which of the Falcon crew's lines have been said (sfx_say) */

static void s_start(int round)
{
    talk = 0;
    rnd = round;
    rk = wave_pace(round);
    jedi_level_begin(1, 1);
    diff = W.hard * 2 / 3;                  /* TGPROB row: the 1983 WV_HRD, two thirds of it
                                             * (owner 2026-12-09: too many shots from wave 3) */
    if (W.hard == 3 || W.hard == 4) diff = 3;   /* medium / wave 2 a little keener (owner
                                             * 2026-12-10: a bit too easy; was row 2) */
    /* The TIE fight itself fires exactly as 1983: its row is WV_HRD, which W.hard is
     * (main.c game_hard: GM.WAV + GM.DIF, GM.DIF from the operator's setting and
     * growing by the wave). The softer `diff` above is for the run over the
     * destroyers only, its turrets and the TIEs there (owner 2026-12-11: "the TIE
     * level exactly as the original, the runs of shots too; only over the
     * destroyers not too much at once"; the too many shots of 2026-12-09 were
     * other levels). On row 4 and up (a try every 8 frames, 4 guns or more) a TIE
     * circling before us drops shot after shot, "I can't shake him". Measured
     * without firing against the 1983 port's trace, fifth set, row 6: ours 49
     * shots in 25 s, 22 of them while the TIE goes away, up to 8 from one TIE;
     * 1983 44, 25 and 6. */
    diff83 = W.hard;
    memset(en, 0, sizeof en);
    memset(fs, 0, sizeof fs);
    for (int i = 0; i < MAX_TUR; i++) tu[i].live = 0;
    ppos = v3(0, 0, 0);
    cf = v3(0, 0, 1); cr = v3(1, 0, 0); cu = v3(0, 1, 0);
    yaw_r = pitch_r = roll_left = 0;
    aim_i = -1;
    last_flash = 0;
    sway_x = sway_y = nose_x = nose_y = 0;
    ds_d = DS_DIST;
    ds_k = 0;
    phase = PH_TIES;
    phase_t = 0;
    kills = 0;
    sd_total = W.wave >= 2 ? 2 : 1;  /* the second destroyer from wave 3 */
    sd_n = 0;
    sd_live = 0;
    ntur = tur_left = 0;
    rail_t = 0;
    far_t = 0;
    won_t = 0;
    /* the wave's set of groups (TSPWAV: past the sixth wave A5 and A6 by turns),
     * by the wave's number as 1983 (SP.WAV), not by the difficulty: the medium
     * planet starts on the third set, the hard one on the fifth (owner 2026-12-10;
     * by `round` waves 1-5 gave sets 0, 1, 2, 3, 5, medium 1, hard 2) */
    wv_set = W.wave < 6 ? W.wave : 4 + (W.wave & 1);
    if (wv_set < 0) wv_set = 0;
    wv_lvl = wv_i = 0;
    tick83 = 0;
    tie_acc = T83;                          /* the first three at once (NWNSHP) */
    for (int i = 0; i < NCH; i++) if (CH[i].op == OP_LABEL) ch_at[CH[i].a] = i;
    /* the destroyer we will run along: there from the start, far ahead (its
     * turrets wake in PH_SD) */
    start_destroyer(0);
    sd_live = 0;

    for (int i = 0; i < MAX_DUST; i++)
        dust[i] = v3(fxsrnd() * 110.0f, fxsrnd() * 110.0f, fxsrnd() * 110.0f);

    /* the fleets, kilometers away, to scale, all round */
    static const bgship BG[MAX_BG] = {
        { { -4200.0f,   700.0f,  9000.0f },  0.55f,  0.03f, -0.04f, 0 },
        { {  6600.0f,  -500.0f, -3000.0f }, -0.70f, -0.02f,  0.05f, 0 },
        { { -1800.0f,  1900.0f, 21000.0f },  2.60f,  0.00f,  0.03f, 0 },
        { {  3300.0f, -1300.0f,  6500.0f }, -2.30f,  0.04f, -0.06f, 1 },
        { { -7600.0f, -1700.0f, -2000.0f },  2.80f, -0.03f,  0.04f, 1 },
        { {  2100.0f,   950.0f,  7400.0f }, -1.85f,  0.02f, -0.03f, 2 },
        { { -2800.0f,  -850.0f,  5200.0f },  1.15f, -0.02f,  0.04f, 3 },
    };
    memcpy(bg, BG, sizeof bg);

    for (int i = 0; i < MAX_ALLY; i++) {
        al[i].live = 1;
        al[i].near = 0;
        al[i].phase = i * 2.6f + fxrnd();
        al[i].speed = 0.45f + 0.1f * i;
        al[i].p = vadd(ppos, v3((i ? 1 : -1) * 120.0f, 40.0f, 400.0f));
        al[i].f = v3(0, 0, 1);
    }

    if (!W.demo) alert_show("DO NOT SHOOT REBEL X-WINGS!", 255, 65, 45, 3.6f);

    W.fb_rel = 1;
    W.fb_max = 0;                           /* its own TGPROB budget (update_ties) */
    W.ship = ppos;
    W.cam.focal = FOCAL_TIES;
    W.cam.near_z = 0.6f;
    W.cam.fog_near = 2500.0f;
    W.cam.fog_fade = 0;
    W.cam.fog_far = 48000.0f;
    W.gun_style = 0;
    W.vehicle = VEH_FALCON;
    sfx_vloop_start(&engine, SMP_FALC_ENG_INT, SMP_FALC_ENG_EXT, SFX_ENGINE, 0.22f, 0.82f);
}

static void s_stop(void) { sfx_vloop_stop(&engine, 0.3f); W.fb_rel = 0; }

static void place_camera(void)
{
    vec3 f = cf, r = cr, u = cu;
    if (phase >= PH_SD) {                   /* along the destroyer: the yoke sways the view */
        turn2(&f, &r, sway_x);
        turn2(&f, &u, sway_y);
    }
    float sh = W.shake * 0.8f;
    vec3 jit = vadd(vscale(r, fxsrnd() * sh), vscale(u, fxsrnd() * sh));
    W.cam.pos = vadd(ppos, jit);
    W.cam.f = f; W.cam.r = r; W.cam.u = u;
    if (W.view_mode == VIEW_EXTERNAL) {
        W.cam.pos = vadd(W.cam.pos, vsub(vscale(u, 22.0f), vscale(f, 64.0f)));
        turn2(&W.cam.f, &W.cam.u, -0.045f);
        /* quad laser muzzles on the mandibles and the dorsal turret */
        float rot[9];
        basis_to_rot(rot, cr, cu, cf);
        static const float mx[4] = { -4.35f, 4.35f, -1.5f, 1.5f };
        static const float my[4] = {  0.27f, 0.27f,  4.75f, 4.75f };
        static const float mz[4] = { 20.6f, 20.6f,  6.5f, 6.5f };
        int ok = 1;
        for (int i = 0; i < 4; i++) {
            vec3 mp = vadd(ppos, rot_apply(rot, v3(mx[i], my[i], mz[i])));
            if (!cam_project(&W.cam, mp, &W.ext_gx[i], &W.ext_gy[i], NULL)) ok = 0;
        }
        W.ext_ng = ok ? 4 : 0;
    } else {
        W.ext_ng = 0;
    }
}

static int s_update(float dt)
{
    /* Lando calls the fleet, the fighters come; Wedge sees the destroyer */
    if (!(talk & 1) && W.time > 1.0f && sfx_say(SMP_LANDO_REPORT, 1.0f, 1.0f, 1.0f)) talk |= 1;
    if (!(talk & 2) && W.time > 3.5f && sfx_say(SMP_LANDO_FIGHTERS, 1.0f, 1.0f, 3.0f)) talk |= 2;
    if (phase == PH_SD && !(talk & 4) && phase_t > 1.5f && sfx_say(SMP_WEDGE_SIZE, 1.0f, 1.0f, 2.0f)) talk |= 4;
    if (phase == PH_SD && !(talk & 8) && sd_n == 0 && phase_t > 3.5f && sfx_say(SMP_LANDO_FEW, 1.0f, 1.0f, 2.0f)) talk |= 8;
    /* over the last destroyer's stern half, the end in sight: the Death Star's
     * shield is still up (so: to the bunker). Tried every frame until it is said. */
    if (!(talk & 16) && (phase >= PH_DONE || (phase == PH_SD && sd_n == sd_total - 1 && ppos.z > sd_pos.z - 10.0f * SD_SCALE)) &&
        sfx_say(SMP_LANDO_SHIELD, 1.0f, 1.0f, 2.0f)) talk |= 16;
    phase_t += dt;
    float vx = 0, vy = 0, vz = 0;

    if (phase == PH_TIES || phase == PH_TURN) {
        /* on the rail from the first moment: straight at the destroyer at full
         * speed while the view turns to the TIEs (the 1983 ship's AIM) */
        if (phase == PH_TIES) aim_view(dt);
        else if (turn_view(v3(0, 0, 1), dt) || phase_t > 6.0f) {     /* from behind: 4.5 s */
            phase = PH_SD;
            phase_t = 0;
            sd_live = 1;                    /* its turrets wake */
            sd_far = 0;                     /* it is where it is: no closing up */
        }
        ppos.z += V_RAIL * dt;
        vz = V_RAIL;
    } else {
        /* the destroyer run: ahead along the deck; the yoke sways the view */
        float k = 1.0f - expf(-4.0f * dt);
        sway_x += (W.aimx * 0.22f - sway_x) * k;
        sway_y += (W.aimy * 0.14f - sway_y) * k;
        rail_t += dt;
        float tx = ppos.x, ty = ppos.y;
        if (phase >= PH_DS) {
            /* the end, as in 1983: at the Death Star, faster and faster */
            turn_view(ds_dir(), dt);
            /* (owner 2026-12-12: the approach never stops; it closes from the first
             * moment, while the view still turns, until the station fills the
             * screen, about 5.5 s: the short span for the last TIEs) */
            ds_k = fminf(DS_RATE, ds_k + 0.3f * dt);
            ds_d = fmaxf(40000.0f, ds_d * expf(-ds_k * dt));
            if (phase == PH_DS && ds_d < 95000.0f) phase = PH_DONE;
        } else if (sd_live) {
            vec3 l = vscale(rot_apply_t(sd_rot, vsub(ppos, sd_pos)), 1.0f / SD_SCALE);
            float ly = 14.0f;
            if (l.z > -62.0f && l.z < 84.0f && fabsf(l.x) < hull_hw(l.z)) {
                /* over the deck and the tiers, looking a little ahead (the climb lags),
                 * beside the bridge's wings, under their top */
                float h = deck_y(l.x, l.z) + 8.0f;
                for (float a = 0.0f; a <= 12.0f; a += 3.0f)
                    h = fmaxf(h, top_y(l.x, l.z - a) + 7.0f);   /* bow at +z: ahead is -z */
                ly = fmaxf(14.0f, fminf(h, 18.0f));
            }
            tx = track_x;
            ty = sd_pos.y + ly * SD_SCALE;
        }
        float ox = ppos.x, oy = ppos.y;
        if (phase >= PH_DS) {
            ppos = vadd(ppos, vscale(cf, V_RAIL * dt));
        } else {
            ppos.x += (tx - ppos.x) * (1.0f - expf(-1.3f * dt));
            ppos.y += (ty - ppos.y) * (1.0f - expf(-1.8f * dt));
            ppos.z += V_RAIL * dt;
        }
        vx = dt > 0 ? (ppos.x - ox) / dt : 0;
        vy = dt > 0 ? (ppos.y - oy) / dt : 0;
        vz = V_RAIL;
        if (phase < PH_DS) {
            cr = vnorm(vadd(cr, vscale(cu, (-vx * 0.006f - vdot(cr, v3(0, 1, 0))) * fminf(1.0f, 4.0f * dt))));
            square_up(&cf, &cr, &cu);
        }
    }
    if (phase >= PH_DS)                     /* the stars stream past (SMVSP1); before, the flight itself moves them */
        for (int i = 0; i < MAX_DUST; i++) dust[i] = vsub(dust[i], vscale(cf, (140.0f + 300.0f * ds_k / DS_RATE) * dt));
    {
        float kn = 1.0f - expf(-6.0f * dt);
        nose_x += (W.aimx - nose_x) * kn;
        nose_y += (W.aimy - nose_y) * kn;
    }
    W.ship = ppos;
    W.cam_vel = v3(vx, vy, vz);
    W.cam.focal = approach(W.cam.focal, phase == PH_TIES ? FOCAL_TIES : FOCAL_RUN, 220.0f * dt);   /* widens as the view turns ahead */
    place_camera();
    sfx_vloop_update(&engine, W.view_mode == VIEW_EXTERNAL, 1.0f + 0.1f * (fabsf(yaw_r) + fabsf(pitch_r)));

    update_ties(dt);

    /* a rail shooter: the route is fixed, no number of kills is asked for; what
     * gets away is points not made (timed as the 1983 space wave: 25.4 s, then 28 s) */
    if (phase == PH_TIES && phase_t >= TIES_TIME) {
        phase = PH_TURN;
        phase_t = 0;
    }
    if (phase == PH_SD) {
        update_destroyer(dt);
        float stern_z = sd_pos.z + 62.0f * SD_SCALE;
        if (ppos.z > stern_z + 250.0f) {
            sd_live = 0;
            if (++sd_n < sd_total) start_destroyer(sd_n);
            else { phase = PH_DONE; phase_t = 0; fin_ties(); }   /* then Ackbar's briefing (main.c);
                                                     * the Death Star approach opens the core run */
        }
    }

    /* friendly X-wings, now and then across the view */
    for (int i = 0; i < MAX_ALLY; i++) {
        ally *a = &al[i];
        if (!a->live) {
            a->phase -= dt;                 /* respawn delay */
            if (a->phase <= 0) { a->live = 1; a->phase = fxrnd() * 6.0f; }
            continue;
        }
        float t = W.time * a->speed + a->phase;
        vec3 want = vadd(ppos, v3(260.0f * cosf(t * 1.3f), 80.0f * sinf(t * 1.7f) + 20.0f,
                                  300.0f * sinf(t * 0.6f + i)));
        vec3 old = a->p;
        a->p = vadd(a->p, vscale(vsub(want, a->p), 1.0f - expf(-1.2f * dt)));
        vec3 mv = vsub(a->p, old);
        mv.z -= vz * dt * 0.6f;
        if (vlen(mv) > 1e-3f) a->f = vnorm(vadd(vscale(a->f, 0.85f), vscale(vnorm(mv), 0.15f)));
        float ad = vlen(vsub(a->p, ppos));
        if (!a->near && ad < 140.0f) { a->near = 1; sfx_fx(SMP_XW_FLYBY, -1, 0.55f, 1.0f); }
        else if (a->near && ad > 220.0f) a->near = 0;
    }

    /* the fleets trading fire, far away */
    far_t -= dt;
    if (far_t <= 0.0f) {
        far_t = 0.15f + fxrnd() * 0.3f;
        for (int i = 0; i < MAX_FAR; i++) {
            if (fs[i].live) continue;
            const bgship *s = &bg[(int)(fxrnd() * MAX_BG) % MAX_BG];
            vec3 c = vadd(s->pos, v3(fxsrnd() * 1500.0f, fxsrnd() * 600.0f, fxsrnd() * 1500.0f));
            fs[i].live = 1;
            fs[i].a = c;
            fs[i].b = vadd(c, v3(fxsrnd() * 2500.0f, fxsrnd() * 600.0f, fxsrnd() * 2500.0f));
            fs[i].t = 0.0f;
            fs[i].red = (s->kind == 0);
            break;
        }
    }
    for (int i = 0; i < MAX_FAR; i++) {
        if (!fs[i].live) continue;
        fs[i].t += dt;
        if (fs[i].t > 0.6f) fs[i].live = 0;
    }

    /* 1983 (PHESP2): the wave is over when the last TIEs are gone (shot or at the
     * Death Star); then no more shots (ST_FINISH) while the flight goes on 2.6 s.
     * Not before 3 s, so that the station grows large even when they are shot at once */
    if (phase == PH_DONE && ((count_live(0) == 0 && phase_t > 3.0f) || phase_t > 6.0f)) {
        won_t += dt;
        if (won_t > 0.6f) return 1;
    }
    return 0;
}

/* the end's run at the Death Star is drawn as a closing of its distance
 * (ds_d), not flown: the fleets, kilometers off, close in by the same share
 * along the way there and by its root sideways, so they grow with the
 * station (up to 3x .. 9x) and slide out to the sides as we pass
 * (owner 2026-12-10: they shrank while the station grew; 2026-12-12: with
 * the sideways distance kept they hardly grew) */
static vec3 approach_pos(vec3 p)
{
    if (phase < PH_DS) return p;
    vec3 d = ds_dir(), r = vsub(p, W.cam.pos);
    float a = vdot(r, d);
    if (a <= 0.0f) return p;
    float k = fmaxf(0.05f, ds_d / DS_DIST);
    vec3 side = vsub(r, vscale(d, a));
    return vadd(W.cam.pos, vadd(vscale(d, a * k), vscale(side, sqrtf(k))));
}

static void s_draw(vp_dvg *d)
{
    v3d_begin(d, &W.cam);
    {   /* no stars through the Death Star or the moon (as they are drawn below) */
        float cx, cy, z;
        if (cam_project(&W.cam, vadd(W.cam.pos, vscale(ds_dir(), ds_d)), &cx, &cy, &z) && z > 1000.0f)
            stars_hide_disc(cx, cy, W.cam.focal * DS_RAD / ds_d);
        if (cam_project(&W.cam, vadd(W.cam.pos, vscale(vnorm(v3(-0.66f, 0.02f, 1.0f)), 1.0e6f)), &cx, &cy, &z) && z > 1000.0f)
            stars_hide_disc(cx, cy, W.cam.focal * ENDOR_RAD);
    }
    stars_draw_cam(d, &W.cam, 0.75f, W.time);

    /* space dust rushing past along the view */
    v3d_color(175, 195, 235);
    vec3 trail = vscale(cf, phase >= PH_DS ? -4.5f - 6.75f * ds_k / DS_RATE : -4.5f);
    for (int i = 0; i < MAX_DUST; i++) {
        vec3 rel = vsub(dust[i], ppos);
        rel.x -= 220.0f * floorf((rel.x + 110.0f) / 220.0f);
        rel.y -= 220.0f * floorf((rel.y + 110.0f) / 220.0f);
        rel.z -= 220.0f * floorf((rel.z + 110.0f) / 220.0f);
        vec3 wp = vadd(ppos, rel);
        v3d_line(wp, vadd(wp, trail));
    }

    /* Death Star II, 160 km across and 420 km away: fixed in the sky; behind it
     * the forest moon, over four times as large on the screen (not to scale: the
     * real one would fill the sky) */
    {
        float cx, cy, z;
        float hx = 0, hy = 0, hr = 0;
        if (cam_project(&W.cam, vadd(W.cam.pos, vscale(ds_dir(), ds_d)), &cx, &cy, &z) && z > 1000.0f) {
            hx = cx; hy = cy; hr = W.cam.focal * DS_RAD / ds_d;
        }
        if (cam_project(&W.cam, vadd(W.cam.pos, vscale(vnorm(v3(-0.66f, 0.02f, 1.0f)), 1.0e6f)), &cx, &cy, &z) && z > 1000.0f) {
            /* by its distance, not its depth in the view: the same size wherever it
             * stands on the screen (by the depth it swelled toward the screen's edge) */
            float r = W.cam.focal * ENDOR_RAD;
            if (cx + r * ASPECT > -80.0f && cx - r * ASPECT < SCR_MAX + 80.0f && cy + r > -80.0f && cy - r < SCR_MAX + 80.0f)
                draw_endor2d(d, cx, cy, r, 0.50f, hx, hy, hr);     /* dim behind the battle (was 0.80) */
        }
        if (cam_project(&W.cam, vadd(W.cam.pos, vscale(ds_dir(), ds_d)), &cx, &cy, &z) && z > 1000.0f) {
            float r = W.cam.focal * DS_RAD / ds_d;
            if (cx + r > -80.0f && cx - r < SCR_MAX + 80.0f && cy + r > -80.0f && cy - r < SCR_MAX + 80.0f)
                draw_station2d(d, cx, cy, r, 0.90f, W.time);
        }
    }

    /* the fleets */
    for (int i = 0; i < MAX_BG; i++) {
        bgship *s = &bg[i];
        vec3 sp = approach_pos(s->pos);
        if (s->kind == 1)      draw_moncal(sp, s->yaw, s->pitch, s->roll, 10.3f);
        else if (s->kind == 2) draw_nebulon_b(sp, s->yaw, s->pitch, s->roll, 9.2f);
        else if (s->kind == 3) draw_corvette(sp, s->yaw, s->pitch, s->roll, 8.0f);
        else                   draw_star_destroyer(sp, s->yaw, s->pitch, s->roll, SD_SCALE);
    }
    for (int i = 0; i < MAX_FAR; i++) {
        if (!fs[i].live) continue;
        if (fs[i].red) v3d_color(60, 255, 70); else v3d_color(255, 60, 50);
        float u = fs[i].t / 0.6f;
        vec3 a = vadd(fs[i].a, vscale(vsub(fs[i].b, fs[i].a), u));
        vec3 b = vadd(fs[i].a, vscale(vsub(fs[i].b, fs[i].a), u + 0.25f));
        v3d_line(approach_pos(a), approach_pos(b));
    }

    /* the destroyer being passed and its turrets; before that it comes on from afar */
    /* (owner 2026-12-15: the turrets popped in as the run began: they stand
     * on it from the start, asleep until PH_SD) */
    if (sd_live || phase < PH_SD) {
        draw_star_destroyer(sd_pos, 3.14159265f, 0.0f, 0.0f, SD_SCALE);
        for (int i = 0; i < ntur; i++) {
            turret *t = &tu[i];
            if (!t->live) continue;
            vec3 wp = sd_live ? t->wp : vadd(sd_pos, rot_apply(sd_rot, vscale(t->loc, SD_SCALE)));
            int flash = t->charge > 0 && (((int)(W.time * 16)) & 1);
            draw_sd_turret(wp, sd_rot, TUR_SCALE, t->yaw, t->pitch, t->hit_t > 0, flash || t->charge > 0.15f);
        }
    }

    for (int i = 0; i < MAX_ALLY; i++) {
        ally *a = &al[i];
        if (!a->live) continue;
        vec3 r, u;
        basis_from_f(a->f, -a->f.x * 0.8f, &r, &u);
        float rot[9];
        basis_to_rot(rot, r, u, a->f);
        draw_xwing_m(a->p, rot, XW_SC);
    }

    for (int i = 0; i < MAX_EN && !W.dying; i++) {      /* shot down: the TIEs are gone (1983) */
        enemy *e = &en[i];
        if (e->live != 1 || !seen83(vsub(e->p, ppos))) continue;   /* S2VW */
        float rot[9];
        basis_to_rot(rot, e->dr, e->du, e->df);
        /* glowing from a hit (1983 TVWCL, by A.GLW): white and his own color by turns, a frame each */
        if (e->kind == 2) draw_tie_interceptor_m(e->p, rot, INT_SC, e->hit_t > 0 || (e->glw & 1) || e->glw >= 30);
        else              draw_tie_fighter_m(e->p, rot, TIE_SC, e->hit_t > 0);
    }

    boom_draw();
    fb_draw();

    if (W.view_mode == VIEW_EXTERNAL) {
        float frot[9];
        basis_to_rot(frot, cr, cu, cf);
        draw_millennium_falcon_3d(ppos, frot, FALCON_SC, W.time);
    } else if (W.view_mode == VIEW_COCKPIT) {
        /* the ship's nose follows the sight, smoothly, as in 1983; never the view's turns */
        draw_falcon_cockpit(d, -nose_x * 160.0f, -nose_y * 95.0f, 0.0f, W.time);
    } else {
        draw_falcon_view(d, -nose_x * 160.0f, -nose_y * 95.0f, 0.0f);
    }
    v3d_flush();
}

static int s_shoot(float sx, float sy)
{
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < MAX_EN; i++) {
        if (en[i].live != 1 || en[i].glw > 0) continue;     /* glowing Vader: the shots pass */
        if (!seen83(vsub(en[i].p, ppos))) continue;          /* not drawn: not there */
        float r = en[i].kind == 2 ? 6.3f : 5.6f;
        if (screen_hit(en[i].p, r, sx, sy, 34)) {
            float dd = vlen(vsub(en[i].p, ppos));
            if (dd < bd) { bd = dd; best = i; }
        }
    }
    /* friendly fire: a Rebel X-wing costs a shield; in the first wave it
     * takes no harm, a warning only (owner, 2026-12-05) */
    int hit_ally = -1;
    float ad = 1e9f;
    for (int i = 0; i < MAX_ALLY; i++) {
        if (!al[i].live) continue;
        if (screen_hit(al[i].p, 6.0f, sx, sy, 18)) {
            float dd = vlen(vsub(al[i].p, ppos));
            if (dd < ad) { ad = dd; hit_ally = i; }
        }
    }
    if (hit_ally >= 0 && (best < 0 || ad < bd) && W.round <= 1) {
        boom_spawn(al[hit_ally].p, 2.0f, 255, 200, 120, 5);
        sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.45f, 1.2f);
        if (!W.demo) alert_show("FRIENDLY FIRE! FROM THE NEXT WAVE IT COSTS A SHIELD", 255, 200, 50, 3.0f);
        return 1;
    }
    if (hit_ally >= 0 && (best < 0 || ad < bd)) {
        ally *a = &al[hit_ally];
        a->live = 0;
        a->phase = 8.0f;
        boom_spawn(a->p, 9.0f, 255, 70, 50, 20);
        sfx_fx(SMP_FIGHTER_EXPL, SFX_BOOM_S, 0.9f, 0.85f);
        if (!W.demo) {
            player_hit();
            alert_show("FRIENDLY FIRE! -1 SHIELD", 255, 55, 45, 2.2f);
        }
        return 1;
    }
    if (best >= 0) {
        enemy *e = &en[best];
        if (e->kind == 2 && !e->fin) {
            /* 1983 CPHTSA, "KEEP DARTH ALIVE" (owner 2026-12-11: the red one must
             * tumble too, exactly): he is not shot down. He scores, glows and
             * tumbles 31 frames (no shots at him or from him meanwhile, the view
             * lets him go), and is thrown for a loop whatever he was doing: for
             * each of the view's three axes a part of the frame's X on it, the
             * nearer he is the more, and a random kick of its Y and of its Z
             * (bytes multiplied as the 6809 does, unsigned). */
            vec3 ax[3] = { cf, cr, cu };
            int near = (0x4000 - (int)fminf(16383.0f, vdot(vsub(e->p, ppos), cf) * 64.0f)) >> 8;
            int vx = 0, vy = 0, vz = 0;
            for (int i = 0; i < 3; i++) {
                unsigned a = (unsigned)(int)(vdot(e->af, ax[i]) * 64.0f) & 0xFF;
                unsigned b = (unsigned)(int)(vdot(e->ar, ax[i]) * 64.0f) & 0xFF;
                unsigned c = (unsigned)(int)(vdot(e->au, ax[i]) * 64.0f) & 0xFF;
                vx += (signed char)((((unsigned)near * a) >> 8) << 1);
                unsigned d = ((crnd_u() & 0xFF) | 0x80) * b;
                vy += (signed char)((d & 0x80) ? d >> 8 : 0u - (d >> 8));
                d = ((crnd_u() & 0xFF) | 0x80) * c;
                vz += (signed char)((d & 0x80) ? d >> 8 : 0u - (d >> 8));
            }
            e->v = vadd(vadd(vscale(e->af, vx * U83), vscale(e->ar, vy * U83)), vscale(e->au, vz * U83));
            e->chst |= S_AH;
            e->rol = e->glw = 0x1f;
            if (phase == PH_TIES) kills++;
            jedi_count();
            score_pop_spawn(e->p, add_score_star(200));     /* ESB: Darth twice a TIE; 1983 scores every hit on him */
            sfx_fx(SMP_TIE_EXPL, SFX_BOOM_S, 0.85f, 1.0f);  /* 1983: the small explosion's sound */
            return 1;
        }
        e->hit_t = 0.12f;
        if (--e->hp > 0) { sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.45f, 0.7f); return 1; }
        e->live = 0;
        if (phase == PH_TIES) kills++;
        int pts = e->kind == 2 ? 200 : 100;         /* ESB: TIE 100, Darth twice it */
        /* (the last TIEs are no bonus of their own: owner 2026-12-15) */
        jedi_count();
        score_pop_spawn(e->p, add_score_star(pts));
        /* into pieces of its own color; light: 18 pieces and 2-4 blasts were too many
         * lines when several went at once (owner 2026-12-08) */
        if (e->kind == 2) boom_spawn_lite(e->p, 8.0f, 255, 60, 255, 6);
        else              boom_spawn_lite(e->p, 8.0f, 70, 255, 80, 6);
        sfx_fx(SMP_TIE_EXPL, SFX_BOOM_S, 0.85f, 1.0f);
        {   /* Lando, Nien Nunb or Wedge, now and then */
            float r = fxrnd();
            sfx_say(r < 0.3f ? SMP_LANDO_YEE : r < 0.55f ? SMP_NIEN_LAUGH : SMP_WEDGE_SHOT, 1.0f, 0.3f, 6.0f);
        }
        return 1;
    }

    if (!sd_live) return 0;
    int bt = -1;
    float td = 1e9f;
    for (int i = 0; i < ntur; i++) {
        if (!tu[i].live) continue;
        vec3 c = vadd(tu[i].wp, rot_apply(sd_rot, v3(0, 1.5f * TUR_SCALE, 0)));
        if (vlen(vsub(c, ppos)) > TUR_RANGE) continue;
        if (screen_hit(c, 2.6f * TUR_SCALE, sx, sy, 26)) {
            float dd = vlen(vsub(tu[i].wp, ppos));
            if (dd < td) { td = dd; bt = i; }
        }
    }
    if (bt < 0) return 0;
    turret *t = &tu[bt];
    t->hit_t = 0.14f;
    if (--t->hp > 0) { sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.5f, 0.75f); return 1; }
    t->live = 0;
    tur_left--;
    score_pop_spawn(t->wp, add_score_star(20));    /* 1983's TOWER 200 on ESB's scale */
    boom_spawn(t->wp, 30.0f, 255, 160, 50, 18);
    sfx_fx(SMP_LARGE_EXPL, SFX_BOOM_S, 0.85f, 0.9f);
    if (tur_left <= 0 && !bonus_given) {
        bonus_given = 1;
        int bonus = 5000 * rnd;             /* ESB: FLYING BONUS, progressive from 5,000 */
        add_score(bonus);
        score_pop_spawn(vadd(t->wp, v3(0, 40, 0)), bonus);
        shock_spawn(t->wp, 60.0f, 255, 235, 50);
        char msg[64];
        snprintf(msg, sizeof msg, "ALL TURBOLASERS DESTROYED! +%d", bonus);
        alert_show(msg, 255, 235, 50, 3.0f);
        sfx_fx(SMP_R2_BONUS, SFX_COIN, 0.95f, 1.25f);
    }
    return 1;
}

static int s_target(float *sx, float *sy)
{
    float bd = 1e9f;
    int found = 0;
    for (int i = 0; i < MAX_EN; i++) {
        if (en[i].live != 1 || en[i].glw > 0 || !seen83(vsub(en[i].p, ppos))) continue;
        float x, y, z;
        if (!cam_project(&W.cam, en[i].p, &x, &y, &z)) continue;
        if (x < 160 || x > 3935 || y < 180 || y > 3520 || z < 25 || z > 900) continue;
        if (z < bd) { bd = z; *sx = x; *sy = y; found = 1; }
    }
    if (found || !sd_live) return found;
    for (int i = 0; i < ntur; i++) {
        if (!tu[i].live) continue;
        float x, y, z;
        vec3 c = vadd(tu[i].wp, rot_apply(sd_rot, v3(0, 1.5f * TUR_SCALE, 0)));
        if (!cam_project(&W.cam, c, &x, &y, &z)) continue;
        if (x < 220 || x > 3875 || y < 220 || y > 3460 || z < 60 || z > TUR_RANGE - 50.0f) continue;
        if (z < bd) { bd = z; *sx = x; *sy = y; found = 1; }
    }
    return found;
}

static void s_pilot(float *ax, float *ay) { (void)ax; (void)ay; }   /* the ship turns by itself */

static int s_progress(void)
{
    if (phase == PH_TIES) return (int)(phase_t * 50.0f / TIES_TIME);
    if (phase >= PH_DS) return 100;
    return 50 + 50 * sd_n / sd_total;
}

static int s_left(const char **name)
{
    if (phase < PH_SD) {                    /* the way to the destroyer's bow, in 10 m */
        float bow = sd_pos.z - 84.0f * SD_SCALE - ppos.z;
        *name = "RANGE";
        return bow > 0 ? (int)(bow / 10.0f) : 0;
    }
    *name = "TURRETS";
    return sd_live ? tur_left : 0;
}

const level_api LV_SPACE = {
    "BATTLE OF ENDOR", "MILLENNIUM FALCON - IMPERIAL FLEET", "DESTROY THE TIES, THEN THE TURBOLASERS",
    "ENGAGE STAR DESTROYERS AT POINT-BLANK RANGE",
    s_start, s_update, s_draw, s_shoot, s_target, s_pilot, s_stop, s_progress, s_left
};
