/* lvl_forest.c - Wave 1: Endor Speeder Chase (Atari 1983 Surface Loop style).
 *
 * Scouts that are not shot down in time break away and radio the Empire, as
 * ESB's probots do in its first wave (transmission bar, messages, bonus for
 * stopping them all). The wave done, our bike rides off to the right.
 *
 * The forest sector wraps seamlessly in both X and Z (like Atari's 1983 Death
 * Star surface), giving the player multiple passes to hunt down every Imperial
 * Ground Laser Turret for a massive "ALL TURRETS DESTROYED" bonus that scales
 * harder from wave to wave — while weaving through giant occluding redwoods,
 * fighting aggressive Scout Trooper speeder bikes, and dodging fire from
 * multiple marching ESB AT-ST Walkers and small ground turrets!
 */
#include "game.h"

#include <stdio.h>

#define CELL        16.0f
#define FOREST_TIME 45.0f   /* s: the ride to the village, kills or not (a rail shooter: as long as the
                             * 1983 game's second phase, the towers on the surface) */
#define VIEW_FAR    170.0f     /* how far we see: everything fades in out of the dark there (was 250,
                                * then 205; 170 saves ~7 % beam, owner 2026-12-08;
                                * the trees come in later now, owner 2026-12-05) */
#define TREE_RANGE  VIEW_FAR
#define BIKE_SPEED  48.0f      /* our own speed, the same every wave (owner, 2026-12-05) */
#define ACCEL_T     2.5f       /* s from a stand to it at the start */
#define ESCAPE_Z    100.0f     /* a fleeing scout this far ahead has got away to radio in (was 150:
                                * out there it was still hit; owner 2026-12-05) */
#define FERN_RANGE  80.0f
#define LOG_RANGE   150.0f                     /* fallen trunks show early enough to dodge */
#define CORRIDOR_W  112.0f     /* lateral repeat width so turrets never get lost */
#define LAP_LEN     448.0f     /* longitudinal repeat sector length (28 cells) */
#define MAX_HITS    8
#define MAX_BIKES   6
#define MAX_WALK    6
#define MAX_TUR     20
#define RIDE_Y      1.6f
#define FLY_LO      1.0f
#define FLY_HI      4.5f
#define MAX_BANK    0.785f

typedef struct { int kind, hit; float x, z, r, h; } tree;
typedef struct { int live, state, hp, passed, sig_out, id; float x, z, speed, t, fire_t, phase, hit_t, jink, jink_t,
                 sig_wait, lane; unsigned rs; } bike;   /* lane: its own line beside ours (m, from px) */          /* sig_out: its signal is in the air */
/* a scout's radio signal, as ESB's probot transmissions (seen in MAME): a stack
 * of short bars in turning colours rises straight up off the scout, up the
 * screen into the transmission box; there it is through. It keeps the scout's
 * distance, so it rises straight on the screen. sx0/sy0: the screen point it
 * started from, rise: how far up it has come (screen units). */
typedef struct { int live, owner, owner_id; float x, dz, y0, rise, v, sy0; } radio;
#define MAX_SIG  6
/* the transmission box on the screen (f_draw): opaque, nothing of the world
 * shows through it (owner 2026-12-08) */
#define TBX0 1000.0f
#define TBX1 3096.0f
/* right under the shield gauge (owner 2026-12-15: up against it, the texts
 * under it): its top as high as the most shields this game can show allow
 * (gauge_under; 3400..3565), 420 high; under it the jam hint, the JEDI line,
 * the alerts (tb_place) */
static float tb_y0 = 2980.0f, tb_y1 = 3400.0f;
#define TBY0 tb_y0
#define TBY1 tb_y1
static void tb_place(void)
{
    tb_y1 = gauge_under(0.5f * (TBX1 - TBX0));
    tb_y0 = tb_y1 - 420.0f;
    jedi_y = tb_y0 - 265.0f;            /* (was 2715 under a box at 2980) */
    alert_y = tb_y0 - 580.0f;           /* (was 2400) */
}
#define SIG_TOP  TBY0          /* the box's bottom edge: a signal there is through */
typedef struct { int live, hp, step, bumped, pt; float x, z, yaw, ph, fire_t, hit_t, dir, pace, aim_t; unsigned rs; } walker;
typedef struct { int live, hp; float x, z, fire_t, hit_t; unsigned rs; } gturret;

static int     seed;
static int     hit_i[MAX_HITS], hit_j[MAX_HITS], nhit;
static int     bike_n, walk_n;     /* scouts and walkers sent so far: each flies its own fixed way */
static bike    bk[MAX_BIKES];
static walker  wk[MAX_WALK];
static gturret gt[MAX_TUR];
static int     nturret, turrets_left, turret_bonus_given;
static float   px, pvx, py, pz, speed, bike_t, walk_t, won_t;
/* how long the bike has been up; past HIGH_MAX it comes down whatever the yoke
 * does, and climbs again only once it is low (owner, 2026-12-06: even with the
 * yoke held it must not stay up for ever) */
static float   high_t;
static int     sinking;
#define HIGH_Y   2.6f
#define HIGH_MAX 1.8f
static float   bank, hit_roll, last_flash;
static int     kills, rnd;
static int     stg;            /* the wave itself (W.round): what the forest holds goes by it, not by
                                * the difficulty (owner 2026-12-09: wave 1 scouts only, 2 trunks,
                                * 3 AT-STs, 4 turrets) - rnd sets how many and how keen */
static float   rk;             /* the round for the pace of fire and spawns: wave 2 counts 1.4 (user: the step from wave 1 to 2 was too big) */
static float   shot_gap;       /* till an enemy may fire again (enemy_fire) */
static float   end_z;          /* where the chase ends; from there on to the village no enemy stands */
/* the wave done: the camera stays behind, our bike rides off to the right */
static int     ending;
static float   cam_x, cam_y, cam_z, cam_v, exit_t, out_t, bvx;
/* scouts that get away radio the Empire (ESB's probot transmissions) */
static int     escaped, bonus_given;
/* the signals are shot with the normal laser (owner 2026-12-14; was a jammer
 * on the thumb buttons): a hit one bursts, the blue jamming bolt to it */
static radio   sg[MAX_SIG];
/* signals in the air at once (owner 2026-12-08: "not more than 3"; ESB seen
 * in MAME: one or two at a time in waves 1 and 3, wave 3 more probots
 * sending): 2 in rounds 1-4, 3 from round 5 */
static int     sig_cap;
static float   jam_t, jam_beam, jam_bx, jam_by;   /* jam_beam: the bolt on screen */
static float   jam_px, jam_py, jam_pw, jam_pop;          /* a jammed signal bursting there */
static int     talk;            /* which of the riders' lines have been said (sfx_say) */
static float   ref_x, ref_z;          /* where the view is: px/pz, the camera in the ending */
/* the ending arrives at an Ewok village: a clearing of tree houses ahead,
 * where the camera glides in and stops */
static int     vil_on;
static float   vil_x, vil_z;
static float   vil_cz0;                /* the camera's z when the ending began */
#define VIL_R  34.0f                   /* the clearing: no forest trees inside it */
static sfx_vloop engine;     /* the owner's engine recording (2026-12-16), inside muffled */
static float multi_at = -10.0f;     /* when the Multi-Flyby last began (W.time) */
static float swish_at = -10.0f;     /* when a trunk's swish last began (W.time) */

/* ---- repeating field helpers ---------------------------------------------- */

static unsigned cell_hash(int i, int j)
{
    /* Wrap cell coordinates modulo sector repeat so the forest loops cleanly */
    int wi = ((i % 7) + 7) % 7;
    int wj = ((j % 28) + 28) % 28;
    unsigned h = (unsigned)wi * 73856093u ^ (unsigned)wj * 19349663u ^ (unsigned)seed * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

static float cell_rnd(unsigned h, int k)
{
    h ^= (unsigned)k * 0x9e3779b9u;
    h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16;
    return (float)(h & 0xffffff) / 16777216.0f;
}

static int was_hit(int i, int j)
{
    for (int k = 0; k < nhit; k++) if (hit_i[k] == i && hit_j[k] == j) return 1;
    return 0;
}

/* Compute wrapped world position of a repeating ground turret nearest (px, pz) */
static vec3 turret_world(const gturret *t)
{
    float dx = t->x - ref_x;
    dx -= CORRIDOR_W * floorf((dx + CORRIDOR_W * 0.5f) / CORRIDOR_W);
    float dz = t->z - ref_z;
    dz -= LAP_LEN * floorf((dz + 18.0f) / LAP_LEN);
    /* none on the last stretch to the Ewok village: far behind, where nothing
     * draws, fires at or hits it */
    if (ref_z + dz > end_z - 10.0f) return v3(ref_x + dx, 0.0f, ref_z - 1000.0f);
    return v3(ref_x + dx, 0.0f, ref_z + dz);
}

/* ---- tree tunnels (owner 2026-12-16; a hollow trunk since the same day): from wave 3 once, from wave 5 twice:
 * a fallen giant lying along the way, hollow, and rather tight: through it.
 * An octagon of TUN_R lying on its flat side, TUN_LEN m long; no signals are
 * sent from 40 m before to its end. Placed on our line before it comes into
 * view (tun_x). */
#define TUN_LEN  80.0f
#define TUN_R    3.8f                       /* to its corners */
#define TUN_IN_R (TUN_R * 0.9238795f)       /* to its sides (cos 22.5) */
#define TUN_CY   TUN_IN_R                   /* the axis: the floor on the ground */
#define TUN_MARG 0.8f                       /* the bike's half width and a little */
static int   tun_n, tun_on[2];
static float tun_z[2], tun_x[2], tun_hit_t;
static int   tun_done[2];                   /* its bonus paid (or missed) */
static int   in_lane[2];                    /* we went in at its mouth (else round it) */

/* no tree, trunk nor leaning trunk on the hollow trunk (and a little round it) */
static int tun_clear(float x, float z)
{
    for (int k = 0; k < tun_n; k++)
        if (tun_on[k] && z > tun_z[k] - 12.0f && z < tun_z[k] + TUN_LEN + 10.0f &&
            fabsf(x - tun_x[k]) < TUN_R + 6.0f) return 1;
    return 0;
}

/* a tunnel near: no signals sent (one need not shoot any in it) */
static int tun_quiet(void)
{
    for (int k = 0; k < tun_n; k++)
        if (pz > tun_z[k] - 40.0f && pz < tun_z[k] + TUN_LEN) return 1;
    return 0;
}

static float tree_p(void) { return fminf(0.26f + 0.035f * (stg - 1), 0.35f); }

static int cell_tree(int i, int j, tree *t)
{
    if (j * CELL < 40.0f && j * CELL >= 0.0f) return 0;
    unsigned h = cell_hash(i, j);
    /* thinner, thickening wave by wave (owner 2026-12-09): 0.26 in wave 1,
     * 0.035 more a wave, at most 0.40 (was 0.37 + 0.02 a round; 0.43 till
     * 2026-12-08). Stays under cell_log's pt, so no trunk lies in a tree.
     * At most 0.35 (owner 2026-12-19: too much at once on HARD). */
    float p = tree_p();
    if (cell_rnd(h, 0) >= p) return 0;
    t->kind = 0;
    t->x = (i + 0.15f + 0.7f * cell_rnd(h, 1)) * CELL;
    t->z = (j + 0.15f + 0.7f * cell_rnd(h, 2)) * CELL;
    if (vil_on) {                               /* the village clearing */
        float dx = t->x - vil_x, dz = t->z - vil_z;
        if (dx * dx + dz * dz < VIL_R * VIL_R) return 0;
        /* drop the rear forest behind the village (owner 2026-12-14): frees
         * beam budget and leaves a clean backdrop for the waving Ewok */
        if (t->z > vil_z - 4.0f) return 0;
        /* and a widening lane from where the camera stood when the ride ended
         * to the clearing: no tree ever stands between the view and the village */
        if (t->z > vil_cz0 - 3.0f && t->z < vil_z) {
            float hw = fminf(7.0f + 0.6f * (t->z - vil_cz0), VIL_R + 6.0f);
            if (fabsf(dx) < hw + 3.0f) return 0;
        }
    }
    if (tun_clear(t->x, t->z)) return 0;
    t->r = 1.0f + 1.5f * cell_rnd(h, 3);
    t->h = 26.0f + 20.0f * cell_rnd(h, 4);
    t->hit = was_hit(i, j);
    return 1;
}

static int cell_fern(int i, int j, tree *t)
{
    unsigned h = cell_hash(i, j);
    if (cell_rnd(h, 10) >= 0.38f) return 0;     /* 0.55 till 2026-12-08, 0.46 till 2026-12-15 (beam budget) */
    t->kind = 1;
    t->x = (i + cell_rnd(h, 11)) * CELL;
    t->z = (j + cell_rnd(h, 12)) * CELL;
    t->r = 0.6f + 0.6f * cell_rnd(h, 13);
    t->h = 0;
    t->hit = 0;
    if (vil_on && t->z > vil_z + 6.0f) return 0;
    return 1;
}

/* more undergrowth: a bush (kind 2) or a tangle of scrub (kind 3) */
static int cell_scrub(int i, int j, tree *t)
{
    unsigned h = cell_hash(i, j);
    if (cell_rnd(h, 14) >= 0.31f) return 0;     /* 0.45 till 2026-12-08, 0.38 till 2026-12-15 (beam budget) */
    t->kind = cell_rnd(h, 15) < 0.55f ? 2 : 3;
    t->x = (i + cell_rnd(h, 16)) * CELL;
    t->z = (j + cell_rnd(h, 17)) * CELL;
    t->r = 0.9f + 1.1f * cell_rnd(h, 18);
    t->h = 0;
    t->hit = 0;
    if (vil_on && t->z > vil_z + 6.0f) return 0;
    if (vil_on && t->z > vil_cz0 - 3.0f && t->z < vil_z &&     /* nor a bush in the view */
        fabsf(t->x - vil_x) < fminf(7.0f + 0.6f * (t->z - vil_cz0), VIL_R + 6.0f) + 2.0f)
        return 0;
    return 1;
}

/* fallen trunks lying across the way, from wave 2 on: steer round them or pull
 * up over them (kind 4: x, z the middle, r the half length, h the angle) */
#define LOG_R    0.55f                  /* the trunk's radius */
#define LOG_TOP  (2.0f * LOG_R)
static int cell_log(int i, int j, tree *t)
{
    if (stg < 2 || j * CELL < 120.0f) return 0;
    unsigned h = cell_hash(i, j);
    float pt = 0.43f + 0.02f * (rnd - 1);       /* not where a tree stands (cell_tree) */
    if (pt > 0.72f) pt = 0.72f;
    if (cell_rnd(h, 0) < pt) return 0;
    float p = fminf(0.08f + 0.04f * (rnd - 2), 0.20f);
    if (cell_rnd(h, 20) >= p) return 0;
    t->kind = 4;
    t->x = (i + 0.3f + 0.4f * cell_rnd(h, 21)) * CELL;
    t->z = (j + 0.3f + 0.4f * cell_rnd(h, 22)) * CELL;
    if (t->z > end_z - 40.0f) return 0;         /* the last stretch to the village stays clear */
    if (tun_clear(t->x, t->z)) return 0;
    t->r = 3.5f + 2.0f * cell_rnd(h, 23);
    t->h = (cell_rnd(h, 24) - 0.5f) * 1.1f;
    t->hit = was_hit(i, j);
    return 1;
}

/* a trunk fallen against a standing one, across the way (owner 2026-12-16),
 * from wave 4, now and then: from the ground at x0 up to h m on the standing
 * trunk at x (kind 5; r its span in x, signed). Under it where it is high
 * enough, over it near the ground; the standing trunk is hit as any. */
#define LEAN_H   8.5f
#define LEAN_R   0.6f
static int cell_lean(int i, int j, tree *t)
{
    if (stg < 4 || j * CELL < 160.0f) return 0;
    unsigned h = cell_hash(i, j);
    if (cell_rnd(h, 0) < tree_p()) return 0;   /* (a tree's cell) */
    if (cell_rnd(h, 30) >= fminf(0.025f + 0.008f * (stg - 4), 0.05f)) return 0;
    float side = cell_rnd(h, 31) < 0.5f ? -1.0f : 1.0f;
    t->kind = 5;
    t->x = (i + 0.5f + 0.3f * side) * CELL;         /* the standing trunk */
    t->z = (j + 0.3f + 0.4f * cell_rnd(h, 32)) * CELL;
    t->r = -side * (14.0f + 4.0f * cell_rnd(h, 33)); /* the fallen one lies toward the other side */
    t->h = LEAN_H + 1.5f * cell_rnd(h, 34);
    if (t->z > end_z - 40.0f || tun_clear(t->x, t->z) || tun_clear(t->x + t->r, t->z)) return 0;
    t->hit = was_hit(i, j);
    return 1;
}

/* the leaning trunk's height over x (< 0 where it is not) */
static float lean_y(const tree *t, float x)
{
    float u = (x - (t->x + t->r)) / -t->r;          /* 0 at its foot, 1 at the standing trunk */
    return (u < 0.0f || u > 1.0f) ? -1.0f : u * t->h;
}

/* how near (px, pz) comes to the log's axis, on the ground plane */
static float log_dist(const tree *t, float x, float z)
{
    float cx = cosf(t->h), cz = sinf(t->h);
    float u = (x - t->x) * cx + (z - t->z) * cz;
    if (u > t->r) u = t->r;
    if (u < -t->r) u = -t->r;
    float dx = x - (t->x + u * cx), dz = z - (t->z + u * cz);
    return sqrtf(dx * dx + dz * dz);
}

/* A scout steers round the trunks on its way: the lateral aim tx moved past
 * a trunk standing in the next stretch (*dodge); a trunk right at it is a
 * crash (*crash). They drove through the trees before (owner, 2026-12-05). */
static float bike_avoid(float x, float z, float tx, int *dodge, int *crash)
{
    float near = 1e9f;
    int j0 = (int)floorf(z / CELL), j1 = (int)floorf((z + 30.0f) / CELL);
    int i0 = (int)floorf((fminf(x, tx) - 4.0f) / CELL), i1 = (int)floorf((fmaxf(x, tx) + 4.0f) / CELL);
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            tree t;
            if (!cell_tree(i, j, &t)) continue;
            float dz = t.z - z;
            if (dz < -0.6f || dz > 30.0f) continue;
            float dx = fabsf(t.x - x);
            if (dz < 0.8f && dx < t.r + 0.45f) *crash = 1;
            /* on its way there: the nearest such trunk decides the side */
            float lane = x + (tx - x) * fminf(1.0f, dz / 30.0f);
            if (fabsf(t.x - lane) < t.r + 2.2f && dz < near) {
                near = dz;
                float side = x >= t.x ? 1.0f : -1.0f;
                tx = t.x + side * (t.r + 3.2f);
                *dodge = 1;
            }
        }
    return tx;
}

static void spawn_bike(void)
{
    for (int i = 0; i < MAX_BIKES; i++) {
        if (bk[i].live) continue;
        bike *b = &bk[i];
        b->live = 1;
        b->rs = rng_seed(0xB000u + (unsigned)bike_n++);
        b->state = 0;
        b->hp = 1;
        b->passed = 0;
        /* its own lane, left or right of us and clear of the others' (owner
         * 2026-12-10: they came up the middle, straight in front of the
         * sight); it comes up from behind along it */
        {
            static const float LANES[6] = { -13.0f, -9.0f, -5.5f, 5.5f, 9.0f, 13.0f };
            int k0 = (int)(prnd(&b->rs) * 6.0f) % 6, pick = k0;
            for (int n = 0; n < 6; n++) {
                int k = (k0 + n * 5) % 6, clear = 1;   /* steps of 5: the other side next */
                for (int j = 0; j < MAX_BIKES; j++)
                    if (j != i && bk[j].live && fabsf(bk[j].lane - LANES[k]) < 3.0f) clear = 0;
                if (clear) { pick = k; break; }
            }
            b->lane = LANES[pick] + (prnd(&b->rs) - 0.5f) * 1.5f;
        }
        b->x = px + b->lane;
        b->z = pz - 20.0f - prnd(&b->rs) * 18.0f;
        b->speed = speed + 24.0f;
        b->t = 0;
        b->fire_t = 0.9f + prnd(&b->rs) * 1.1f;
        b->phase = prnd(&b->rs) * 6.28f;
        b->hit_t = 0;
        b->jink = 0;
        b->jink_t = 0.6f + prnd(&b->rs) * 0.6f;
        b->id = bike_n;
        b->sig_out = 0;
        b->sig_wait = 0.2f + prnd(&b->rs) * 0.3f;     /* at once, once it is ahead of us (owner: much earlier) */
        return;
    }
}

/* the AT-ST's gun port, the red window at the front of its head, in the world
 * (as draw_walker places it: model point 0, 2.2, 1.2 over the bobbing hip) */
static vec3 walker_port(const walker *w)
{
    float rot[9];
    rot_matrix(rot, w->yaw, 0.0f, 0.045f * sinf(w->ph));
    vec3 hip = v3(w->x, 5.15f + 0.24f * fabsf(sinf(w->ph)), w->z);
    return vadd(hip, rot_apply(rot, v3(0.0f, 2.2f, 1.2f)));
}

static void spawn_walker(float ahead_z)
{
    for (int i = 0; i < MAX_WALK; i++) {
        if (wk[i].live) continue;
        walker *w = &wk[i];
        w->live = 1;
        w->rs = rng_seed(0xA000u + (unsigned)walk_n++);
        w->hp = 3 + (rnd >= 4) + (rnd >= 6);   /* body hits; the gun port takes one */
        w->x = px + (prnd(&w->rs) < 0.5f ? -1 : 1) * (9.5f + prnd(&w->rs) * 14.5f);
        w->z = pz + ahead_z;
        w->yaw = (w->x > px ? -1 : 1) * (2.55f + prnd(&w->rs) * 0.35f);
        w->ph = prnd(&w->rs) * 6.28f;
        w->step = (int)(w->ph / 3.14159f);
        w->fire_t = 0.7f + prnd(&w->rs) * 0.7f;
        w->hit_t = 0;
        w->pt = 0;
        w->aim_t = 0;
        w->bumped = 0;
        w->dir = w->x > px ? -1.0f : 1.0f;     /* it strides across our way (ESB's walk) */
        w->pace = 2.6f + 1.2f * prnd(&w->rs) + 0.25f * fminf(rk - 1.0f, 3.0f);
        return;
    }
}

/* an enemy's shot; from wave 3 on the next, whoever fires it, waits a moment, so
 * no salvos come (owner 2026-12-19: too much at once on HARD) */
#define SHOT_GAP 0.4f
static void enemy_fire(vec3 p, float t, float spread, int smp)
{
    fb_spawn(p, t, spread, smp);
    if (stg >= 3) shot_gap = SHOT_GAP;
}

static void f_start(int round)
{
    rnd = round;
    stg = W.round < 1 ? 1 : W.round;
    /* slower (owner 2026-12-09: was 1, 1.2, 2.2, 4, 5, 6) */
    rk = round <= 1 ? 1.0f : round == 2 ? 1.2f : round == 3 ? 1.5f : round == 4 ? 1.9f : 2.4f + 0.5f * (round - 5);
    sig_cap = round <= 4 ? 2 : 3;   /* (3 from round 3 till 2026-12-19) */
    shot_gap = 0;
    jedi_level_begin(0, 1);
    seed = (int)(frnd() * 1000000.0f);
    nhit = 0;
    bike_n = walk_n = 0;
    for (int i = 0; i < MAX_BIKES; i++) bk[i].live = 0;
    for (int i = 0; i < MAX_WALK; i++)  wk[i].live = 0;
    for (int i = 0; i < MAX_TUR; i++)   gt[i].live = 0;

    /* Repeating sector of Imperial Ground Turrets, spread over the whole forest
     * floor as the towers of the 1983 game's surface phase (not along the edges
     * of a lane): one has to weave between them. As 1983 (wave 1 without towers,
     * wave 2 bunkers only, then 16, 20...): none in wave 1, a few, then more */
    /* one new thing a wave (owner, 2026-12-09, was 2026-12-05): wave 1 the
     * scouts alone, wave 2 the fallen trunks, wave 3 the AT-STs, wave 4 the
     * turrets */
    static const int NT[6] = { 0, 0, 0, 4, 9, 13 };
    nturret = stg < 4 ? 0 : NT[round < 4 ? 3 : round > 6 ? 5 : round - 1];
    if (nturret > MAX_TUR) nturret = MAX_TUR;
    turrets_left = nturret;
    turret_bonus_given = 0;
    for (int i = 0; i < nturret; i++) {
        gt[i].live = 1;
        gt[i].hp = 1 + (round >= 5 ? 1 : 0);
        /* evenly along the repeating lap, anywhere across its whole width; every
         * third one near the line the bike starts on */
        float frac = (float)(i + 0.5f) / (float)nturret;
        gt[i].x = (i % 3 == 0) ? srnd() * 9.0f : srnd() * (CORRIDOR_W * 0.5f - 4.0f);
        gt[i].z = 70.0f + frac * (LAP_LEN - 45.0f) + srnd() * 8.0f;
        gt[i].rs = rng_seed(0x6000u + (unsigned)i);
        gt[i].fire_t = 0.8f + prnd(&gt[i].rs) * 1.1f;
        gt[i].hit_t = 0.0f;
    }

    px = pvx = 0;
    py = RIDE_Y;
    high_t = 0; sinking = 0;
    bank = hit_roll = last_flash = 0;
    pz = 0;
    /* our own speed is the same every wave (owner, 2026-12-05: faster felt
     * hectic; the waves get harder by what comes at us, not by our pace) */
    speed = 0.0f;       /* off from a stand to BIKE_SPEED (owner 2026-12-16) */
    sfx_fx(SMP_BIKE_ACCEL, -1, 0.9f, 1.0f);
    bike_t = round == 1 ? 1.6f : 1.1f;
    walk_t = round <= 2 ? 4.8f : 2.4f;
    won_t = 0;
    kills = 0;
    end_z = BIKE_SPEED * FOREST_TIME;     /* (not speed: 0 at the start since 2026-12-16) */
    tun_n = stg >= 5 ? 2 : stg >= 3 ? 1 : 0;
    tun_z[0] = end_z * (tun_n == 2 ? 0.38f : 0.52f);
    tun_z[1] = end_z * 0.70f;
    tun_on[0] = tun_on[1] = 0;
    tun_done[0] = tun_done[1] = 0;
    in_lane[0] = in_lane[1] = 0;
    tun_hit_t = 0;
    ending = 0;
    exit_t = out_t = bvx = 0;
    vil_on = 0;
    escaped = bonus_given = 0;
    jam_t = jam_beam = jam_pop = 0;
    memset(sg, 0, sizeof sg);
    talk = 0;
    W.alarm = 0;
    multi_at = -10.0f;
    swish_at = -10.0f;
    tb_place();                         /* the box, the JEDI line and the alerts under it */
    ref_x = px; ref_z = pz;

    /* no AT-ST before wave 3; wave 3 opens with one ahead, wave 5 on with two */
    if (stg >= 3) spawn_walker(165.0f);
    if (stg >= 3 && round >= 5) spawn_walker(240.0f);

    W.cam.focal = 2300.0f;
    W.cam.near_z = 0.4f;
    W.cam.fog_near = 25.0f;
    W.cam.fog_far = VIEW_FAR;
    W.cam.fog_fade = 1;
    W.gun_style = 2;
    W.vehicle = VEH_BIKE;
    sfx_vloop_start(&engine, SMP_BIKE_ENG_INT, SMP_BIKE_ENG_EXT, SFX_ENGINE, 0.28f, 1.0f);
}

static void f_stop(void) { sfx_vloop_stop(&engine, 0.3f); alert_y = ALERT_Y; jedi_y = JEDI_Y; }

/* a signal got through: it reaches the Empire. As ESB's probots: a bar of
 * segments fills, one per signal through, with its message; a full bar
 * costs the transmission bonus. The garrison at the shield bunker
 * hears of it (W.alarm: more troops there). */
static void alarm_up(void)
{
    static const char *const MSG[ALARM_SEGS] = {
        "PARTIAL TRANSMISSION SENT TO EMPIRE",
        "IMPERIAL PATROLS SEARCHING FOR REBELS",
        "SHIELD BUNKER GARRISON ALERTED",
        "FULL TRANSMISSION SENT TO EMPIRE",
    };
    if (W.alarm >= ALARM_SEGS) {            /* full already: the sound only, no message again */
        sfx_fx(SMP_TRANSMIT, SFX_ALARM, 0.5f, 1.3f);
        return;
    }
    W.alarm++;
    alert_show(MSG[W.alarm - 1], 255, 70, 50, 3.0f);
    sfx_fx(SMP_TRANSMIT, SFX_ALARM, 0.8f, 1.3f);
}

/* an escape no longer fills the bar (owner 2026-12-08: the transmission is
 * the signals sent and nothing else); Leia still says so */
static void scout_escaped(void)
{
    escaped++;
    sfx_say(SMP_LEIA_JAM, 1.0f, 1.0f, 3.0f);    /* the owner's take (was Luke's "do") */
}

/* where a signal is on the screen now (its centre); 0 when out of the view */
static int sig_screen(const radio *r, float *sx, float *sy, float *w)
{
    float x, y, z;
    if (!cam_project(&W.cam, v3(r->x, r->y0, pz + r->dz), &x, &y, &z) || z < 1.0f) return 0;
    *sx = x; *sy = y + r->rise;
    *w = fmaxf(220.0f, 3.6f * W.cam.focal / z);      /* as ESB: a probot head wide, never small */
    return 1;
}

static void sig_launch(int owner)
{
    bike *b = &bk[owner];
    int up = 0;
    for (int i = 0; i < MAX_SIG; i++) up += sg[i].live;
    if (up >= sig_cap) return;              /* it waits for one to be gone */
    for (int i = 0; i < MAX_SIG; i++) {
        radio *r = &sg[i];
        if (r->live) continue;
        float x, y, w;
        r->x = b->x; r->y0 = RIDE_Y + 1.3f; r->dz = b->z - pz;
        r->rise = 0;
        r->v = 380.0f * (1.0f + 0.08f * (fminf(rk, 6.0f) - 1.0f));   /* screen units/s, then faster */
        if (!sig_screen(r, &x, &y, &w) || y > SIG_TOP - 200.0f) return;   /* not in view: not now */
        r->sy0 = y;
        r->live = 1;
        r->owner = owner;
        r->owner_id = b->id;
        b->sig_out = 1;
        sfx_fx(SMP_TRANSMIT, SFX_ALARM, 0.35f, 1.7f);
        return;
    }
}

static void sig_gone(radio *r)
{
    bike *b = &bk[r->owner];
    r->live = 0;
    if (b->live && b->id == r->owner_id) {            /* its scout sends again before long */
        b->sig_out = 0;
        b->sig_wait = fmaxf(0.5f, 1.2f + crnd() * 0.6f - 0.12f * rk);
    }
}

/* the signals rise, faster as they go; at the box they are through */
static void sig_update(float dt)
{
    for (int i = 0; i < MAX_SIG; i++) {
        radio *r = &sg[i];
        if (!r->live) continue;
        if (ending) { sig_gone(r); continue; }
        r->v += 260.0f * dt;
        r->rise += r->v * dt;
        float x, y, w;
        if (!sig_screen(r, &x, &y, &w)) { sig_gone(r); continue; }
        if (y >= SIG_TOP) { sig_gone(r); alarm_up(); }
    }
}

/* a laser shot at the sight (sx, sy): does it hit a flying signal? Then it
 * bursts in blue sparks with the jamming bolt up to it (owner 2026-12-14: shot
 * with the normal laser, and the bolt still comes when one is hit). The
 * signals fly over the trees: nothing blocks them. A signal rises while the
 * beams fly (main.c LZ_ARRIVE 0.06 s): where it was then counts too. */
#define SIG_SHOT_T 0.06f
static int sig_shoot(float sx, float sy)
{
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < MAX_SIG; i++) {
        radio *r = &sg[i];
        float x, y, w;
        if (!r->live || !sig_screen(r, &x, &y, &w)) continue;
        float dx = fabsf(sx - x);
        float dy = fminf(fabsf(sy - y), fabsf(sy - (y - r->v * SIG_SHOT_T)));
        if (dx < 0.5f * w + 60.0f && dy < 0.3f * w + 70.0f && dx + dy < bd) { bd = dx + dy; best = i; }
    }
    if (best < 0) return 0;
    radio *r = &sg[best];
    float x = sx, y = sy, w = 110.0f;
    sig_screen(r, &x, &y, &w);
    jam_px = x; jam_py = y; jam_pw = w; jam_pop = 0.3f;
    jam_beam = 0.25f;
    jam_bx = x; jam_by = y;
    sig_gone(r);
    jam_t = 0.6f;
    sfx_fx(SMP_TRANSMIT, SFX_ALARM, 0.6f, 0.55f);
    alert_show("TRANSMISSION JAMMED", 90, 200, 255, 1.5f);
    return 1;
}

static void begin_ending(void)
{
    /* no more fighting: nothing spawns, fires or hurts (W.finishing); our
     * bike rides off to the right out of the picture, the view stays */
    ending = 1;
    W.finishing = 1;
    W.cinematic = 1;
    cam_v = speed;
    cam_x = px;
    if (W.view_mode == VIEW_EXTERNAL) { cam_y = py + 2.15f; cam_z = pz - 6.6f; }
    else                              { cam_y = py;         cam_z = pz; }
    for (int i = 0; i < MAX_BIKES; i++) {
        bike *b = &bk[i];
        if (!b->live) continue;
        b->state = b->z < pz + 6.0f ? 3 : 4;   /* behind: fall back; ahead: off on their way */
    }
    /* the bonus as long as the bar is not full (owner 2026-12-09: was only
     * with no signal through at all) */
    if (W.alarm < ALARM_SEGS && !bonus_given) {
        bonus_given = 1;
        /* ESB: FLYING BONUS, progressive from 5,000; a share for every bar
         * still empty (owner 2026-12-09): all four empty the whole of it */
        int bonus = 5000 * rnd * (ALARM_SEGS - W.alarm) / ALARM_SEGS;
        add_score(bonus);
        W.alarm_bonus = bonus;
        char msg[64];
        snprintf(msg, sizeof msg, W.alarm ? "TRANSMISSION INCOMPLETE  BONUS %d" : "NO TRANSMISSION SENT  BONUS %d", bonus);
        alert_show(msg, 255, 235, 50, 3.4f);
        sfx_fx(SMP_R2_BONUS, SFX_COIN, 0.95f, 1.25f);
    }
    sfx_vloop_stop(&engine, 2.8f);
    sfx_fx(SMP_BIKE_FLYBY, SFX_WHOOSH, 0.8f, 1.0f);
    /* the camera glides to a stop (cam_v / 0.55 ahead) short of the village */
    vil_on = 1;
    vil_x = cam_x;
    vil_z = cam_z + cam_v / 0.55f + 42.0f;
    vil_cz0 = cam_z;
}

/* ---- the Ewok village at the end of the chase ---------------------------- *
 * Five great trees round the clearing, platforms ringing their trunks, round
 * huts with pointed roofs on them, rope bridges between, ladders down, a
 * camp fire in the middle and lamps flickering on the platforms. */
#define VIL_N 5

static void vil_tree(int k, float *x, float *z, float *r)
{
    static const float AN[VIL_N] = { -1.25f, -0.55f, 0.15f, 0.8f, 1.45f };
    static const float RAD[VIL_N] = { 21.0f, 25.0f, 23.0f, 26.0f, 20.0f };
    *x = vil_x + RAD[k] * sinf(AN[k]);
    *z = vil_z + RAD[k] * cosf(AN[k]) - 6.0f;
    *r = 2.0f + 0.25f * (k & 1);
}

static float vil_plat_y(int k, int lv) { return (lv ? 17.5f : 10.0f) + 1.2f * (k % 3); }

static void ring(vec3 c, float r, int n)
{
    for (int i = 0; i < n; i++) {
        float a0 = 6.2831853f * i / n, a1 = 6.2831853f * (i + 1) / n;
        v3d_line(v3(c.x + r * cosf(a0), c.y, c.z + r * sinf(a0)),
                 v3(c.x + r * cosf(a1), c.y, c.z + r * sinf(a1)));
    }
}

static void hut(vec3 b, float r)
{
    /* round wall, a pointed thatched roof, a dark door (owner 2026-12-14: the
     * village flickered on the cabinet; six sides, the wall's top ring and
     * posts left to the roof's eave: 21 lines, were 39) */
    v3d_color(200, 130, 60);
    ring(b, r, 6);
    v3d_color(170, 110, 45);
    vec3 top = v3(b.x, b.y + 4.3f, b.z);
    for (int i = 0; i < 6; i++) {
        float a = 6.2831853f * i / 6;
        v3d_line(v3(b.x + (r + 0.5f) * cosf(a), b.y + 1.6f, b.z + (r + 0.5f) * sinf(a)), top);
    }
    ring(v3(b.x, b.y + 1.6f, b.z), r + 0.5f, 6);
    v3d_color(90, 60, 30);
    float dz = b.z - 0.87f * r;             /* the wall's flat side toward us */
    v3d_line(v3(b.x - 0.45f, b.y, dz), v3(b.x - 0.45f, b.y + 1.3f, dz));
    v3d_line(v3(b.x + 0.45f, b.y, dz), v3(b.x + 0.45f, b.y + 1.3f, dz));
    v3d_line(v3(b.x - 0.45f, b.y + 1.3f, dz), v3(b.x + 0.45f, b.y + 1.3f, dz));
}

static void bridge(vec3 a, vec3 b)
{
    /* two hand ropes and the plank walk, sagging between the platforms */
    v3d_color(185, 140, 80);
    vec3 pa = a, pr = v3(a.x, a.y + 1.1f, a.z);
    for (int i = 1; i <= 6; i++) {          /* 6 spans (were 8: the village flickered) */
        float u = i / 6.0f, sag = 1.6f * 4.0f * u * (1.0f - u);
        vec3 p = v3(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u - sag, a.z + (b.z - a.z) * u);
        vec3 r = v3(p.x, p.y + 1.1f, p.z);
        v3d_line(pa, p);
        v3d_line(pr, r);
        v3d_line(p, r);
        pa = p; pr = r;
    }
}

static void draw_village(void)
{
    float x[VIL_N], z[VIL_N], r[VIL_N];
    for (int k = 0; k < VIL_N; k++) {
        vil_tree(k, &x[k], &z[k], &r[k]);
        draw_tree(x[k], z[k], r[k], 52.0f, 0);
    }
    for (int k = 0; k < VIL_N; k++) {
        for (int lv = 0; lv < 1 + (k != 2); lv++) {
            float y = vil_plat_y(k, lv), pr = r[k] + 4.0f;
            vec3 c = v3(x[k], y, z[k]);
            /* the platform: deck, rail, posts and struts (owner 2026-12-14: the
             * village flickered on the cabinet; 10 sides and no inner ring:
             * 30 lines, were 44) */
            v3d_color(205, 140, 70);
            ring(c, pr, 10);
            ring(v3(c.x, y + 1.0f, c.z), pr, 10);
            for (int i = 0; i < 10; i += 2) {
                float a = 6.2831853f * i / 10;
                v3d_line(v3(c.x + pr * cosf(a), y, c.z + pr * sinf(a)), v3(c.x + pr * cosf(a), y + 1.0f, c.z + pr * sinf(a)));
                v3d_line(v3(c.x + pr * cosf(a), y, c.z + pr * sinf(a)), v3(c.x + r[k] * cosf(a), y - 2.2f, c.z + r[k] * sinf(a)));
            }
            /* a hut on the platform, on the side toward the clearing (one each:
             * the second huts went with the flicker) */
            float to = atan2f(vil_z - z[k], vil_x - x[k]);
            {
                float a = to - 0.5f + 0.3f * lv;
                hut(v3(c.x + (r[k] + 2.0f) * cosf(a), y, c.z + (r[k] + 2.0f) * sinf(a)), 1.5f);
            }
            /* a lamp flickering by the rail */
            float fl = 0.6f + 0.4f * sinf(W.time * (9.0f + k) + lv * 2.0f);
            v3d_color((int)(255 * fl), (int)(200 * fl), (int)(70 * fl));
            float la = to + 0.4f;
            vec3 lp = v3(c.x + pr * cosf(la), y + 1.5f, c.z + pr * sinf(la));
            v3d_line(v3(lp.x - 0.3f, lp.y, lp.z), v3(lp.x + 0.3f, lp.y, lp.z));
            v3d_line(v3(lp.x, lp.y - 0.3f, lp.z), v3(lp.x, lp.y + 0.3f, lp.z));
        }
        /* a rope ladder down to the ground */
        float to = atan2f(vil_z - z[k], vil_x - x[k]);
        vec3 l0 = v3(x[k] + (r[k] + 3.5f) * cosf(to), 0, z[k] + (r[k] + 3.5f) * sinf(to));
        float sx = -0.5f * sinf(to), sz = 0.5f * cosf(to), top = vil_plat_y(k, 0);
        v3d_color(160, 120, 70);
        v3d_line(v3(l0.x - sx, 0, l0.z - sz), v3(l0.x - sx, top, l0.z - sz));
        v3d_line(v3(l0.x + sx, 0, l0.z + sz), v3(l0.x + sx, top, l0.z + sz));
        for (float y = 1.0f; y < top; y += 2.0f)       /* rungs (were every 1.4 m) */
            v3d_line(v3(l0.x - sx, y, l0.z - sz), v3(l0.x + sx, y, l0.z + sz));
    }
    /* rope bridges between neighbours, deck to deck */
    for (int k = 0; k + 1 < VIL_N; k++) {
        float a = atan2f(z[k + 1] - z[k], x[k + 1] - x[k]);
        float pa = r[k] + 4.0f, pb = r[k + 1] + 4.0f;
        bridge(v3(x[k] + pa * cosf(a), vil_plat_y(k, 0), z[k] + pa * sinf(a)),
               v3(x[k + 1] - pb * cosf(a), vil_plat_y(k + 1, 0), z[k + 1] - pb * sinf(a)));
    }
    /* the camp fire: a ring of stones, flames licking up */
    vec3 f = v3(vil_x, 0, vil_z + 2.0f);
    v3d_color(150, 150, 140);
    ring(f, 1.6f, 8);
    for (int i = 0; i < 7; i++) {
        float a = 6.2831853f * i / 7 + W.time * 0.7f;
        float h = 1.2f + 0.9f * fabsf(sinf(W.time * (7.0f + i) + i));
        v3d_color(255, 120 + 60 * (i & 1), 40);
        v3d_line(v3(f.x + 0.7f * cosf(a), 0.1f, f.z + 0.7f * sinf(a)), v3(f.x + 0.2f * cosf(a + 0.8f), h, f.z + 0.2f * sinf(a + 0.8f)));
    }
}

/* the ending: our bike speeds up and swerves right, out of the picture;
 * the camera rolls to a halt and rises a little. 1 when it is gone. */
static int ride_off(float dt)
{
    exit_t += dt;
    /* a little faster than the (slowly halting) camera, swerving right */
    cam_v *= expf(-0.55f * dt);     /* gliding to a stop before the village */
    speed = cam_v + 4.0f + 8.0f * expf(-1.5f * exit_t);
    bvx += (14.0f - bvx) * (1.0f - expf(-1.6f * dt));
    px += bvx * dt;
    pz += speed * dt;
    py += (RIDE_Y + 0.3f - py) * (1.0f - expf(-2.0f * dt));
    float want_bank = -fminf(1.0f, bvx / 20.0f) * MAX_BANK;
    bank += (want_bank - bank) * (1.0f - expf(-3.0f * dt));
    cam_z += cam_v * dt;
    cam_y += (3.0f - cam_y) * (1.0f - expf(-1.0f * dt));
    float look = fminf(1.0f, exit_t / 4.0f);                 /* up at the tree houses */
    cam_set(&W.cam, v3(cam_x, cam_y, cam_z), 0.0f, -0.05f + 0.17f * look * look, 0.0f);
    /* the Ewoks blow their horns, then one pops up in front of the camera waving! */
    if (exit_t > 1.6f && exit_t - dt <= 1.6f) sfx_fx(SMP_EWOK_HORN, -1, 0.8f, 1.0f);
    /* his battle cry as he jumps up (owner 2026-12-15: Battle Cry 1 / 2A), the
     * village cheering after it */
    if (exit_t > 3.80f && exit_t - dt <= 3.80f && !W.alarm) sfx_fx(SMP_EWOK_BATTLE, -1, 1.0f, 1.0f);
    if (exit_t > 4.7f && exit_t - dt <= 4.7f) sfx_fx(SMP_EWOK_CHEER, -1, 0.8f, 1.0f);
    W.cam_vel = v3(0, 0, cam_v);
    ref_x = cam_x; ref_z = cam_z;
    float sx, sy, sz;
    int seen = cam_project(&W.cam, v3(px - 1.2f, py, pz), &sx, &sy, &sz) && sx < 4096.0f + 250.0f;
    if (!seen && exit_t > 0.6f) out_t += dt;
    /* the village and the waving Ewok, then out (ST_FINISH shows 2.6 s more of it);
     * without him (a signal got through) sooner (owner 2026-12-20: was 8 s, too long) */
    return exit_t > (W.alarm ? 3.6f : 4.9f);
}

static int f_update(float dt)
{
    tb_place();                         /* (the Force's box can take the gauge's place) */
    /* Luke sets off, Leia sees the scouts coming */
    if (!(talk & 4) && W.time > 0.3f && sfx_say(SMP_LUKE_WAIT, 1.0f, 1.0f, 2.0f)) talk |= 4;   /* "Wait, Leia!" */
    if (!(talk & 1) && W.time > 1.2f && sfx_say(SMP_LUKE_GO, 1.0f, 1.0f, 2.0f)) talk |= 1;
    if (jam_t > 0) jam_t -= dt;
    if (jam_beam > 0) jam_beam -= dt;
    if (jam_pop > 0) jam_pop -= dt;
    /* the first signal in the air: "jam their comlink" (shoot it); it
     * waits for a line still playing (owner 2026-12-10: it was only said when a
     * scout got away, so never in a good ride) */
    if (!(talk & 8) && !ending) {
        int up = 0;
        for (int i = 0; i < MAX_SIG; i++) up += sg[i].live;
        if (up && sfx_say(SMP_LEIA_JAM, 1.0f, 1.0f, 3.0f)) talk |= 8;
    }
    if (!(talk & 2) && W.time > 6.0f && sfx_say(SMP_LEIA_HERE, 1.0f, 1.0f, 3.0f)) talk |= 2;
    float steer = W.aimx;
    int gone = 0;
    if (ending) {
        gone = ride_off(dt);
        hit_roll = 0;
    } else {
    pvx = speed * steer;
    px += pvx * dt;
    /* the bike sinks back to the ground by itself: held up only while the
     * yoke pulls (owner, 2026-12-05: it stayed up too long) */
    if (py > HIGH_Y) high_t += dt; else high_t = 0;
    if (high_t > HIGH_MAX) sinking = 1;
    if (sinking && py < FLY_LO + 0.4f) sinking = 0;
    float pvy = (sinking ? -4.0f : speed * W.aimy * 0.12f - 1.6f - 0.6f * (py - FLY_LO));
    py += pvy * dt;
    if (py < FLY_LO) py = FLY_LO;
    if (py > FLY_HI) py = FLY_HI;
    /* off from a stand at the start: full speed in ACCEL_T, eased (the pack's
     * 74-Z Accelerate under it, f_start) */
    if (speed < BIKE_SPEED) {
        float u = fminf(1.0f, W.time / ACCEL_T);
        speed = BIKE_SPEED * u * u * (3.0f - 2.0f * u);
        if (u >= 1.0f) speed = BIKE_SPEED;
    }
    float oz = pz;
    pz += speed * dt;
    /* a short swish past a trunk close by (owner 2026-12-16): louder the
     * closer, not more than one each 0.12 s */
    if (!ending && W.time - swish_at > 0.12f) {
        int i0 = (int)floorf((px - 8.0f) / CELL), i1 = (int)floorf((px + 8.0f) / CELL);
        int j0 = (int)floorf(oz / CELL) - 1, j1 = (int)floorf(pz / CELL);
        float best = 9.0f;
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++) {
                tree t;
                if (!cell_tree(i, j, &t) || t.z <= oz || t.z > pz) continue;
                float side = fabsf(t.x - px) - t.r;
                if (side < best) best = side;
            }
        if (best < 7.0f) {
            swish_at = W.time;
            sfx_fx(SMP_TREE_SWOOSH, -1, 0.35f + 0.55f * (1.0f - fmaxf(0.0f, best) / 7.0f), 1.0f);
        }
    }
    W.cam_vel = v3(pvx, pvy, speed);
    ref_x = px; ref_z = pz;

    if (W.hit_flash > last_flash + 0.01f) hit_roll = (fxrnd() < 0.5f ? -1.0f : 1.0f) * 0.5f;
    last_flash = W.hit_flash;
    hit_roll *= expf(-4.0f * dt);
    float want_bank = -steer * MAX_BANK, step = 1.05f * dt;
    bank += want_bank - bank > step ? step : want_bank - bank < -step ? -step : want_bank - bank;

    float bob = 0.12f * sinf(W.time * 7.0f);
    float shake = W.shake * 0.3f;
    if (W.view_mode == VIEW_EXTERNAL) {
        cam_set(&W.cam, v3(px - steer * 0.95f + fxsrnd() * shake,
                           py + 2.15f + bob * 0.4f + fxsrnd() * shake, pz - 6.6f),
                0.0f, -0.04f, (bank + hit_roll) * 0.42f);
        float gx0, gy0, gx1, gy1;
        if (cam_project(&W.cam, v3(px - 0.38f, py - 0.15f, pz + 1.5f), &gx0, &gy0, NULL) &&
            cam_project(&W.cam, v3(px + 0.38f, py - 0.15f, pz + 1.5f), &gx1, &gy1, NULL)) {
            W.ext_gx[0] = gx0; W.ext_gy[0] = gy0;
            W.ext_gx[1] = gx1; W.ext_gy[1] = gy1;
            W.ext_ng = 2;
        }
    } else {
        cam_set(&W.cam, v3(px + fxsrnd() * shake, py + bob + fxsrnd() * shake, pz),
                0.0f, 0.02f, bank + hit_roll);
        W.ext_ng = 0;
    }
    sfx_vloop_update(&engine, W.view_mode == VIEW_EXTERNAL, 1.0f + fabsf(pvx) * 0.006f);
    }

    /* Tree collision */
    if (!ending) {
        int ci = (int)floorf(px / CELL), cj = (int)floorf(pz / CELL);
        for (int j = cj - 1; j <= cj + 1; j++)
            for (int i = ci - 1; i <= ci + 1; i++) {
                tree t;
                if (cell_tree(i, j, &t) && !t.hit &&
                    t.z > pz - 0.6f && t.z < pz + 0.9f && fabsf(t.x - px) < t.r + 0.8f) {
                    if (nhit < MAX_HITS) { hit_i[nhit] = i; hit_j[nhit] = j; nhit++; }
                    else { hit_i[0] = i; hit_j[0] = j; }
                    player_hit();
                    px += (px > t.x ? 1 : -1) * 1.5f;
                }
                /* a trunk leaning on a standing one: under it where high enough,
                 * over it near the ground; its standing trunk as any tree */
                if (cell_lean(i, j, &t) && !t.hit && t.z > pz - 0.6f && t.z < pz + 0.9f) {
                    float y = lean_y(&t, px);
                    if ((y >= 0.0f && fabsf(py - y) < LEAN_R + 0.9f) || fabsf(t.x - px) < 1.6f + 0.8f) {
                        if (nhit < MAX_HITS) { hit_i[nhit] = i; hit_j[nhit] = j; nhit++; }
                        else { hit_i[0] = i; hit_j[0] = j; }
                        player_hit();
                    }
                }
                /* a fallen trunk: hit when flying low over it */
                if (cell_log(i, j, &t) && !t.hit && py < LOG_TOP + 1.0f &&
                    log_dist(&t, px, pz) < LOG_R + 0.7f) {
                    if (nhit < MAX_HITS) { hit_i[nhit] = i; hit_j[nhit] = j; nhit++; }
                    else { hit_i[0] = i; hit_j[0] = j; }
                    player_hit();
                }
            }
    }

    /* the hollow trunks: placed on our line before they come into view. Inside,
     * its wall hits and pushes back in; outside, its rim or side pushes out. */
    for (int k = 0; k < tun_n; k++) {
        if (!tun_on[k] && pz > tun_z[k] - TREE_RANGE - 60.0f) { tun_on[k] = 1; tun_x[k] = px; }
        if (!tun_on[k] || ending || pz < tun_z[k] || pz > tun_z[k] + TUN_LEN) continue;
        float d = px - tun_x[k], ad = fabsf(d), dy = py - TUN_CY;
        float in_r = TUN_IN_R - TUN_MARG;
        float half = in_r * in_r > dy * dy ? sqrtf(in_r * in_r - dy * dy) : 0.0f;
        float sg = d > 0 ? 1.0f : -1.0f;
        if (in_lane[k] && ad > half) {                   /* inside: its wall */
            px = tun_x[k] + sg * (half - 0.3f);
            if (tun_hit_t <= 0.0f) { player_hit(); tun_hit_t = 0.8f; }
        } else if (!in_lane[k] && ad < TUN_R + TUN_MARG + 0.6f) {   /* outside: its rim, its side */
            px = tun_x[k] + sg * (TUN_R + TUN_MARG + 0.8f);
            if (tun_hit_t <= 0.0f) { player_hit(); tun_hit_t = 0.8f; }
        }
    }
    for (int k = 0; k < tun_n; k++)                     /* in it or not, as we reach its mouth */
        if (tun_on[k] && pz < tun_z[k]) {
            float dy = py - TUN_CY, in_r = TUN_IN_R - TUN_MARG;
            float half = in_r * in_r > dy * dy ? sqrtf(in_r * in_r - dy * dy) : 0.0f;
            in_lane[k] = fabsf(px - tun_x[k]) < fmaxf(half, (TUN_R + TUN_MARG) * 0.5f);
        }
    if (tun_hit_t > 0.0f) tun_hit_t -= dt;
    for (int k = 0; k < tun_n; k++)                     /* through it: a bonus (owner 2026-12-18) */
        if (tun_on[k] && !tun_done[k] && pz > tun_z[k] + TUN_LEN) {
            tun_done[k] = 1;
            if (!in_lane[k] || ending) continue;
            score_pop_spawn(v3(px, py + 1.6f, pz + 12.0f), add_score_star(500));
            alert_show("HOLLOW TRUNK BONUS", 255, 235, 50, 2.0f);
            sfx_fx(SMP_R2_BONUS, SFX_COIN, 0.85f, 1.25f);
        }

    /* Scout Trooper speeder bikes: approachable on Wave 1, relentless on higher waves */
    bike_t -= dt;
    if (shot_gap > 0) shot_gap -= dt;
    int active = 0;
    for (int i = 0; i < MAX_BIKES; i++) active += bk[i].live;
    int maxb = 2 + (rnd > 2) + (rnd > 4) + (rnd > 5);   /* a third scout from wave 3 */
    if (maxb > MAX_BIKES) maxb = MAX_BIKES;
    if (!W.finishing && bike_t <= 0 && active < maxb && W.time < FOREST_TIME - 5.0f) {
        unsigned ss = rng_seed(0xB800u + (unsigned)bike_n);
        spawn_bike();
        bike_t = fmaxf(0.95f, 2.55f + prnd(&ss) * 1.5f - 0.35f * rk);
    }
    for (int i = 0; i < MAX_BIKES; i++) {
        bike *b = &bk[i];
        if (!b->live) continue;
        b->t += dt;
        if (b->hit_t > 0) b->hit_t -= dt;
        /* weaving, and every second or so a hard jink to the side: hard to hold
         * in the sights (the jink's size and moment are detail chance, crnd) */
        b->jink_t -= dt;
        if (b->jink_t <= 0) {
            float side = b->jink > 0 ? -1.0f : b->jink < 0 ? 1.0f : (crnd() < 0.5f ? -1.0f : 1.0f);
            if (crnd() < 0.25f) side = -side;
            b->jink = side * (3.5f + 0.3f * fminf(rk, 5.0f) + crnd() * 2.5f);
            b->jink_t = fmaxf(0.75f, 1.35f - 0.08f * rk) + crnd() * 0.6f;
        }
        /* about its lane: it weaves round it (and jinks), crossing our line now
         * and then rather than riding on it */
        float target_x = px + b->lane + 4.5f * sinf(b->t * (1.15f + 0.05f * fminf(rk, 5.0f)) + b->phase) + 0.7f * b->jink;
        if (b->state == 0) target_x = px + b->lane;     /* coming up from behind: on its lane */
        /* the village is near: the scouts ahead break off into the trees (it
         * must lie there without an enemy in sight) */
        if (!ending && W.time > FOREST_TIME - 3.5f && b->state < 2 && b->z > pz + 4.0f) b->state = 4;
        if (b->state == 3) {               /* the wave is over: fall back, never overtake */
            b->speed = speed - 30.0f;
            if (b->z < ref_z - 40.0f) b->live = 0;
        } else if (b->state == 4) {        /* the wave is over: off ahead into the trees */
            b->speed = speed + 30.0f;
            target_x = ref_x + (b->x >= ref_x ? 1.0f : -1.0f) * 40.0f;
            if (b->z > ref_z + 200.0f) b->live = 0;
        } else if (b->state == 0) {
            b->speed = speed + 22.0f;
            if (!b->passed && b->z > pz - 4.0f) {
                b->passed = 1;
                sfx_fx(SMP_BIKE_FLYBY, SFX_WHOOSH, 0.6f, 1.0f);
                /* the Multi-Flyby quietly under it, not over itself (owner 2026-12-16) */
                if (W.time - multi_at > 1.8f) { multi_at = W.time; sfx_fx(SMP_BIKE_MULTI, -1, 0.30f, 1.0f); }
            }
            if (b->z > pz + 38.0f + 14.0f * (i % 3)) b->state = 1;
            /* it sends already as it passes us (owner 2026-12-08: much earlier) */
            if (b->z > pz + 12.0f && !b->sig_out && !ending && (b->sig_wait -= dt) <= 0 && !tun_quiet()) sig_launch(i);
        } else if (b->state == 1) {
            float want_z = pz + 38.0f + 14.0f * (i % 3) + 6.0f * sinf(b->t * 0.6f);
            b->speed = speed + (want_z - b->z) * 1.5f;
            b->fire_t -= dt;
            if (b->fire_t <= 0 && shot_gap <= 0) {
                enemy_fire(v3(b->x, RIDE_Y + 0.6f, b->z), fmaxf(1.05f, 1.48f - 0.10f * rk), 1.35f - 0.10f * fminf(rk, 4.0f), SMP_BIKE_FIRE);
                b->fire_t = fmaxf(0.95f, 2.55f + crnd() * 1.4f - 0.35f * rk);
            }
            /* not shot down in time: it breaks away to report us */
            if (b->t > 12.0f - 0.8f * fminf(rk - 1.0f, 4.0f)) { b->state = 2; b->t = 0; }
            /* its radio, as ESB's probots: soon after it has settled in front of us
             * a signal rises off it up into the transmission box (sig_launch); there
             * it is through, a segment of the bar. Only the jammer (the thumb
             * buttons) on the signal itself stops it; then the scout sends again. */
            else if (!b->sig_out && !ending && (b->sig_wait -= dt) <= 0 && !tun_quiet())
                sig_launch(i);
        } else {
            /* escaping: speeds away weaving hard; out in the fog it has radioed in */
            b->speed = speed + 18.0f + fminf(70.0f, 40.0f * b->t);   /* was 10 + 22/s to 48 (owner, 2026-12-06: away faster) */
            target_x = px + 14.0f * sinf(b->t * 1.9f + b->phase);
            if (b->z > pz + ESCAPE_Z) { b->live = 0; scout_escaped(); }
        }
        int dodge = 0, crash = 0;
        target_x = bike_avoid(b->x, b->z, target_x, &dodge, &crash);
        if (crash && !ending && b->state != 4) {        /* too late: into the trunk */
            b->live = 0;
            kills++;
            score_pop_spawn(v3(b->x, RIDE_Y + 0.6f, b->z), add_score_star(25));
            boom_spawn(v3(b->x, RIDE_Y, b->z), 1.6f, 255, 80, 40, 12);
            sfx_fx(SMP_BIKE_CRASH, SFX_BOOM_S, 0.8f, 1.0f);
            continue;
        }
        b->x += (target_x - b->x) * (1.0f - expf(-(dodge ? 7.0f : b->state == 1 ? 2.6f : 1.4f) * dt));
        b->z += b->speed * dt;
    }

    /* Marching ESB AT-ST Walkers: none before wave 3, then one, two from wave 4 */
    walk_t -= dt;
    int w_act = 0;
    for (int i = 0; i < MAX_WALK; i++) w_act += wk[i].live;
    int maxw = stg < 3 ? 0 : 1 + (rnd > 3) + (rnd > 4);
    if (maxw > MAX_WALK) maxw = MAX_WALK;
    if (!W.finishing && walk_t <= 0 && w_act < maxw && pz + 275.0f < end_z) {   /* none left standing before the village */
        unsigned ss = rng_seed(0xA800u + (unsigned)walk_n);
        spawn_walker(225.0f + prnd(&ss) * 35.0f);
        walk_t = fmaxf(1.85f, 5.8f + prnd(&ss) * 2.0f - 0.95f * rk);
    }
    sig_update(dt);
    for (int i = 0; i < MAX_WALK; i++) {
        walker *w = &wk[i];
        if (!w->live) continue;
        if (w->hit_t > 0) w->hit_t -= dt;
        /* it walks (ESB): across our way and back, its body turned along its
         * stride, slanted our way; to fire it stops, turns on us, fires only
         * once it faces us and holds a moment before it walks on (owner,
         * 2026-12-05: it turned away all the time - it walked almost side-on,
         * turned too slowly and fired before it faced us) */
        if (w->aim_t > 0) w->aim_t -= dt;
        int aiming = (w->fire_t < 0.7f || w->aim_t > 0) && w->z - pz > 30.0f && w->z - pz < 180.0f;
        float heading = atan2f(w->dir, -0.9f);
        float want = aiming ? atan2f(px - w->x, pz - w->z) : heading;
        float dy = remainderf(want - w->yaw, 6.2831853f), turn = 2.6f * dt;
        float dyaw = dy > turn ? turn : dy < -turn ? -turn : dy;
        w->yaw += dyaw;
        float v = aiming ? 0.0f : w->pace;
        w->x += sinf(w->yaw) * v * dt;
        w->z += cosf(w->yaw) * v * dt;
        if ((w->x - px) * w->dir > 18.0f + 6.0f * (float)(i % 3)) w->dir = -w->dir;   /* past us: back again */
        /* its walk cycle by the ground it covers (two steps of ~1.55 m a cycle,
         * the feet stay put) and stepping round as it turns; standing, still
         * (owner, 2026-12-06: the legs barely moved) */
        w->ph += 2.0f * v * dt + 1.5f * fabsf(dyaw);
        float ahead = w->z - pz;
        int st = (int)(w->ph / 3.14159f);
        if (st != w->step) {                    /* footfall, louder as it nears */
            w->step = st;
            float near = 1.0f - hypotf(w->x - px, ahead) / 110.0f;
            if (near > 0.08f) sfx_fx(SMP_ATST_STEP_EXT, -1, 0.75f * near, 1.0f);
        }
        /* flown into: its legs and body cost a shield, once (owner, 2026-12-05) */
        if (!ending && !w->bumped && fabsf(w->z - pz) < 1.6f && fabsf(w->x - px) < 2.2f) {
            w->bumped = 1;
            player_hit();
            W.shake = fminf(1.0f, W.shake + 0.6f);
            sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.7f, 0.6f);
            px += (px >= w->x ? 1.0f : -1.0f) * 2.0f;
        }
        if (w->z - ref_z < -12.0f) { w->live = 0; continue; }
        w->fire_t -= dt;
        if (ahead > 30.0f && ahead < 180.0f && w->fire_t <= 0 && shot_gap <= 0 && fabsf(dy) < 0.3f) {
            vec3 gun = v3(w->x, 6.4f, w->z);
            enemy_fire(gun, fmaxf(1.10f, 1.72f - 0.14f * rk), 1.45f - 0.10f * fminf(rk, 4.0f), SMP_ATST_GUN);
            w->fire_t = fmaxf(1.6f, 2.45f + crnd() * 1.2f - 0.32f * rk);   /* 0.7 s of it turning to us, so it walks between shots */
            w->aim_t = 0.25f;
        }
    }

    /* Repeating Imperial Ground Laser Turrets: fairer on Wave 1, deadly on Wave 2+ */
    for (int i = 0; i < nturret; i++) {
        gturret *t = &gt[i];
        if (!t->live) continue;
        if (t->hit_t > 0) t->hit_t -= dt;
        vec3 wp = turret_world(t);
        float ahead = wp.z - pz;
        float lat = fabsf(wp.x - px);
        if (!ending && ahead > -1.0f && ahead < 1.5f && lat < 2.2f && py < 3.0f) {
            player_hit();
            px += (px >= wp.x ? 1.0f : -1.0f) * 2.5f;
        }
        t->fire_t -= dt;
        if (ahead > 28.0f && ahead < 170.0f && lat < 42.0f && t->fire_t <= 0.0f && shot_gap <= 0) {
            enemy_fire(v3(wp.x, 2.75f, wp.z), fmaxf(1.05f, 1.65f - 0.14f * rk), 1.40f - 0.10f * fminf(rk, 4.0f), SMP_TURRET_FIRE);
            t->fire_t = fmaxf(0.90f, 2.75f + crnd() * 1.25f - 0.40f * rk);
        }
    }

    /* a fixed ride: it ends at the village after FOREST_TIME, however many
     * scouts were shot (what got away is points and the bonus lost) */
    if (W.time >= FOREST_TIME && !ending) begin_ending();
    return gone;
}

static void draw_plant(const tree *t)
{
    float r = t->r;
    if (t->kind == 1) {
        v3d_color(40, 150, 40);
        for (int k = -2; k <= 2; k++)
            v3d_line(v3(t->x, 0, t->z), v3(t->x + k * r * 0.6f, r * (1.0f - 0.15f * k * k), t->z + 0.2f * k));
        return;
    }
    if (t->kind == 2) {                         /* a bush */
        draw_bush(t->x, t->z, r, ref_x, ref_z - 1000.0f, 0);   /* turned to face down the way */
        return;
    }
    if (t->kind == 3) {                         /* scrub: a low tangle of thorny stems */
        v3d_color(110, 140, 45);
        vec3 prev = v3(t->x - r, 0, t->z);
        for (int k = 1; k <= 6; k++) {
            float y = (k & 1) ? 0.55f * r + 0.15f * r * (k % 3) : 0.05f;
            vec3 p = v3(t->x - r + 2.0f * r * k / 6.0f, y, t->z + 0.3f * ((k % 3) - 1));
            v3d_line(prev, p);
            prev = p;
        }
        return;
    }
    if (t->kind == 4) {                         /* a fallen trunk lying across */
        float cx = cosf(t->h), cz = sinf(t->h);
        vec3 a = v3(t->x - t->r * cx, LOG_R, t->z - t->r * cz);
        vec3 b = v3(t->x + t->r * cx, LOG_R, t->z + t->r * cz);
        v3d_new_obj();
        if (t->hit) v3d_color(255, 120, 60); else v3d_color(150, 85, 35);
        v3d_line(v3(a.x, LOG_TOP, a.z), v3(b.x, LOG_TOP, b.z));     /* the bark: top, */
        v3d_line(v3(a.x, 0.05f, a.z), v3(b.x, 0.05f, b.z));         /* ground line */
        v3d_line(v3(a.x - 0.4f * cz, LOG_R * 1.4f, a.z + 0.4f * cx),
                 v3(b.x - 0.4f * cz, LOG_R * 1.4f, b.z + 0.4f * cx));
        /* a broken branch stub */
        vec3 s = v3(t->x + 0.3f * t->r * cx, LOG_TOP, t->z + 0.3f * t->r * cz);
        v3d_line(s, v3(s.x - 0.5f * cz, s.y + 1.1f, s.z + 0.5f * cx));
        /* the cut ends: rings of the wood */
        if (t->hit) v3d_color(255, 160, 80); else v3d_color(210, 160, 80);
        for (int e = 0; e < 2; e++) {
            vec3 c = e ? b : a;
            vec3 prev = v3(c.x - LOG_R * cz, c.y, c.z + LOG_R * cx);
            for (int k = 1; k <= 6; k++) {
                float an = 6.2831853f * k / 6.0f;
                float sx = cosf(an) * LOG_R, sy = sinf(an) * LOG_R;
                vec3 p = v3(c.x - sx * cz, c.y + sy, c.z + sx * cx);
                v3d_line(prev, p);
                prev = p;
            }
        }
        v3d_occlude_quad(v3(a.x, 0, a.z), v3(b.x, 0, b.z), v3(b.x, LOG_TOP, b.z), v3(a.x, LOG_TOP, a.z));
        v3d_no_obj();
        return;
    }
    if (t->kind == 5) {                         /* a trunk leaning on a standing one */
        /* it rests on the standing trunk's near side, not through it (owner 2026-12-16) */
        float x0 = t->x + t->r, x1 = t->x + (t->r > 0 ? 1.0f : -1.0f) * 1.7f;
        v3d_new_obj();
        if (t->hit) v3d_color(255, 120, 60); else v3d_color(150, 85, 35);
        v3d_line(v3(x0, 0.0f, t->z), v3(x1, t->h + LEAN_R, t->z));             /* its upper side */
        v3d_line(v3(x1, t->h - LEAN_R, t->z), v3(x0 + 0.8f * (t->r > 0 ? -1.0f : 1.0f), 0.0f, t->z));
        v3d_occlude_quad(v3(x0, 0.0f, t->z), v3(x1, t->h - LEAN_R, t->z),
                         v3(x1, t->h + LEAN_R, t->z), v3(x0, 0.6f, t->z));
        v3d_no_obj();
        draw_tree(t->x, t->z, 1.6f, 34.0f, t->hit);
        return;
    }
    draw_tree(t->x, t->z, r, t->h, t->hit);
}

/* the camera in hollow trunk k */
static int tun_cam_in(int k)
{
    vec3 cp = W.cam.pos;
    return tun_on[k] && cp.z > tun_z[k] - 0.5f && cp.z < tun_z[k] + TUN_LEN + 0.5f &&
           hypotf(cp.x - tun_x[k], cp.y - TUN_CY) < TUN_IN_R;
}

/* a hollow trunk: each of its eight sides its own solid (so from outside the
 * near ones hide the far, from inside all show), its lines, seen from outside, a hair outside the
 * faces (inside, a hair outside them); the rings near to far (one fixed
 * order: no sorting) */
static void draw_tunnel(int k, float vz)
{
    if (!tun_on[k]) return;
    float c = tun_x[k], z0 = tun_z[k], z1 = tun_z[k] + TUN_LEN;
    if (z0 > vz + VIEW_FAR || z1 < vz - 12.0f) return;
    int inside = tun_cam_in(k);
    float vxs[9], vys[9];
    for (int i = 0; i <= 8; i++) {
        float a = 6.2831853f * (i + 0.5f) / 8.0f;
        vxs[i] = sinf(a) * TUN_R;
        vys[i] = -cosf(a) * TUN_R;
    }
    for (int i = 0; i < 8; i++) {
        v3d_new_obj();
        v3d_color(150, 85, 35);
        float mx = 0.5f * (vxs[i] + vxs[i + 1]) * 1.03f, my = 0.5f * (vys[i] + vys[i + 1]) * 1.03f;
        v3d_line(v3(c + mx, TUN_CY + my, z0), v3(c + mx, TUN_CY + my, z1));   /* the bark along it */
        for (float z = z0; z <= z1 + 0.1f; z += 8.0f) {                        /* the rings */
            if (z < vz - 2.0f || z > vz + VIEW_FAR) continue;
            if (z == z0 || z + 8.0f > z1 + 0.1f) v3d_color(210, 160, 80); else v3d_color(150, 85, 35);
            v3d_line(v3(c + vxs[i] * 1.03f, TUN_CY + vys[i] * 1.03f, z),
                     v3(c + vxs[i + 1] * 1.03f, TUN_CY + vys[i + 1] * 1.03f, z));
        }
        /* the face behind its own lines from where we look: seen from inside
         * (in it, or into its mouth) a hair outside them, from outside a hair
         * inside them; so the far wall shows through the mouth before we are in */
        float nl = hypotf(mx, my), sdist = ((W.cam.pos.x - c) * mx + (W.cam.pos.y - TUN_CY) * my) / nl;
        float f = (inside || sdist < TUN_IN_R) ? 1.08f : 0.97f;
        v3d_occlude_quad(v3(c + vxs[i] * f, TUN_CY + vys[i] * f, z0), v3(c + vxs[i + 1] * f, TUN_CY + vys[i + 1] * f, z0),
                         v3(c + vxs[i + 1] * f, TUN_CY + vys[i + 1] * f, z1), v3(c + vxs[i] * f, TUN_CY + vys[i] * f, z1));
        v3d_no_obj();
    }
    /* the wood's thickness at both ends: an outer ring */
    v3d_color(210, 160, 80);
    for (int e = 0; e < 2; e++) {
        float z = e ? z1 : z0;
        if (z < vz - 2.0f || z > vz + VIEW_FAR) continue;
        for (int i = 0; i < 8; i++) {
            if (vys[i] < -TUN_R * 0.9f && vys[i + 1] < -TUN_R * 0.9f) continue;     /* not under the ground */
            v3d_line(v3(c + vxs[i] * 1.18f, fmaxf(0.0f, TUN_CY + vys[i] * 1.18f), z),
                     v3(c + vxs[i + 1] * 1.18f, fmaxf(0.0f, TUN_CY + vys[i + 1] * 1.18f), z));
        }
    }
}

static void f_draw(vp_dvg *d)
{
    v3d_begin(d, &W.cam);
    float hx0, hy0, hx1, hy1;
    float vx = ref_x, vz = ref_z;            /* the view: the bike, or the camera in the ending */
    int in_trunk = 0;                        /* in a hollow trunk: no horizon through its walls */
    for (int k = 0; k < tun_n; k++) in_trunk |= tun_cam_in(k);
    if (!in_trunk && cam_project(&W.cam, v3(vx - 4000, 0, vz + 3000), &hx0, &hy0, NULL) &&
        cam_project(&W.cam, v3(vx + 4000, 0, vz + 3000), &hx1, &hy1, NULL)) {
        v3d_line_screen(hx0, hy0, hx1, hy1, 0.0002f, 30, 110, 30, 1.0f);
    }
    ground_dots_ex(d, &W.cam, vx, vz, 10.0f, 42.0f, 190.0f, 110, 170, 70, 1);  /* strewn like stars (user); step 7 till 2026-12-08, 8 till 2026-12-15 (beam budget) */

    /* Giant Endor redwoods (with solid trunk & canopy occlusion!) */
    {
        float z_back = (W.view_mode == VIEW_EXTERNAL) ? 11.0f : 2.0f;
        int j0 = (int)floorf((vz - z_back) / CELL), j1 = (int)floorf((vz + TREE_RANGE) / CELL);
        for (int j = j1; j >= j0; j--) {
            float dz = j * CELL - vz;
            float hw = 1.5f * (dz > 0 ? dz : 0) + 2.0f * CELL;
            int i0 = (int)floorf((vx - hw) / CELL), i1 = (int)floorf((vx + hw) / CELL);
            for (int ii = i0; ii <= i1; ii++) {
                /* every other row the other way (by the row's own number: the
                 * order stays put), no beam's way back across each row */
                int i = (j & 1) ? i1 - (ii - i0) : ii;
                tree t;
                if (dz < FERN_RANGE && cell_fern(i, j, &t)) draw_plant(&t);
                if (dz < FERN_RANGE && cell_scrub(i, j, &t)) draw_plant(&t);
                if (dz < LOG_RANGE && cell_log(i, j, &t)) draw_plant(&t);
                if (dz < LOG_RANGE && cell_lean(i, j, &t)) draw_plant(&t);
                if (cell_tree(i, j, &t)) draw_plant(&t);
            }
        }
    }
    for (int k = 0; k < tun_n; k++) draw_tunnel(k, vz);

    /* Repeating Imperial Ground Laser Turrets (with solid bunker occlusion!) */
    for (int i = 0; i < nturret; i++) {
        gturret *t = &gt[i];
        if (!t->live) continue;
        vec3 wp = turret_world(t);
        float dz = wp.z - vz;
        if (dz < 1.0f || dz > VIEW_FAR) continue;
        float aim_yaw = atan2f(px - wp.x, pz - wp.z);
        int flash = (t->fire_t < 0.55f) ? ((((int)(W.time * 14)) & 1) ? 2 : 1) : 1;
        draw_ground_turret(wp, aim_yaw, t->hit_t > 0, flash);
    }

    /* Marching ESB AT-ST Scout Walkers (with solid occlusion & flashing gun port!) */
    for (int i = 0; i < MAX_WALK; i++) {
        walker *w = &wk[i];
        if (!w->live) continue;
        if (vil_on && (w->x - vil_x) * (w->x - vil_x) + (w->z - vil_z) * (w->z - vil_z) < (VIL_R + 8.0f) * (VIL_R + 8.0f))
            continue;                       /* none in the Ewoks' clearing */
        int flash = (w->fire_t < 0.6f) ? ((((int)(W.time * 12)) & 1) ? 2 : 1) : 1;
        draw_walker(v3(w->x, 0, w->z), w->yaw, w->ph, 1.0f, w->hit_t > 0, flash);
    }

    /* Enemy Scout Trooper Speeder Bikes */
    for (int i = 0; i < MAX_BIKES; i++) {
        bike *b = &bk[i];
        if (!b->live) continue;
        float bank_b = -0.35f * cosf(b->t * 1.05f + b->phase);
        draw_enemy_bike(v3(b->x, RIDE_Y - 0.4f, b->z), 0.0f, 0.0f, bank_b, 1.0f);
        if (b->state == 2 && !ending && (((int)(W.time * 8.0f)) & 1)) {
            /* transmitting: a red beacon blinks over the escaping scout */
            vec3 c = v3(b->x, RIDE_Y + 1.5f, b->z);
            v3d_color(255, 40, 40);
            v3d_line(vadd(c, v3(-0.5f, 0, 0)), vadd(c, v3(0.5f, 0, 0)));
            v3d_line(vadd(c, v3(0, -0.5f, 0)), vadd(c, v3(0, 0.5f, 0)));
            v3d_line(vadd(c, v3(0, 0.6f, 0)), vadd(c, v3(0, 1.4f, 0)));
        }
    }

    if (vil_on) draw_village();
    boom_draw();
    fb_draw();

    /* Player's Speeder Bike view: ORIGINAL, COCKPIT (POV), or EXTERIOR (3D Chase Cam)!
     * In the ending every view watches our bike ride off. */
    if (ending) {
        if (pz - cam_z > 1.2f)
            draw_player_bike_3d(v3(px, py - 0.52f, pz), atan2f(bvx, speed) * 0.8f, 0.0f, bank * 1.85f, 1.05f, W.time);
    } else if (W.view_mode == VIEW_EXTERNAL) {
        float bob = 0.10f * sinf(W.time * 7.0f);
        draw_player_bike_3d(v3(px, py - 0.52f + bob, pz),
                            W.aimx * 0.16f, 0.0f, bank * 1.85f + hit_roll, 1.05f, W.time);
    } else if (W.view_mode == VIEW_COCKPIT) {
        draw_bike_cockpit(d, W.aimx * 220.0f, 25.0f * sinf(W.time * 7.0f) + W.aimy * 160.0f, W.aimx, W.time);
    } else {
        draw_bike_view(d, W.aimx * 220.0f, 25.0f * sinf(W.time * 7.0f) + W.aimy * 160.0f, W.aimx);
    }
    {   /* the transmission box hides the world behind it */
        float xs[4] = { TBX0, TBX1, TBX1, TBX0 }, ys[4] = { TBY0, TBY0, TBY1, TBY1 };
        v3d_occlude_screen(xs, ys, 4, 1000.0f);
    }
    /* Foreground Ewok jumping up in front of the camera once the village fills the frame! */
    int ewok_show = 0;
    /* at the left edge, not in the middle (owner 2026-12-15); the bike rides
     * off to the right; his spear just inside the picture */
    float ewok_x = 900.0f, ewok_y = 0.0f, ewok_s = 1100.0f, ewok_wave = 0.0f;
    /* only when no signal got through (owner 2026-12-15) */
    if (ending && vil_on && exit_t > 3.75f && !W.alarm) {
        float et = exit_t - 3.75f;
        /* Snappy springy jump from below the bottom edge with playful overshoot bounce */
        float spring = 1.0f - expf(-6.2f * et) * cosf(8.5f * et);
        float bob = et > 0.45f ? 32.0f * fabsf(sinf((et - 0.45f) * 5.2f)) * fminf(1.0f, (et - 0.45f) / 0.25f) : 0.0f;
        ewok_y = -1320.0f + (2460.0f) * spring + bob;   /* lands at y ~ 1140 -> head top ~ 2350 */
        ewok_x = 900.0f - 700.0f * (1.0f - fminf(1.0f, spring));   /* in from the edge as he jumps up */
        float wramp = fminf(1.0f, fmaxf(0.0f, (et - 0.22f) / 0.25f));
        ewok_wave = wramp * sinf((et - 0.22f) * 8.2f);
        ewok_show = 1;
        draw_ewok_occlude(ewok_x, ewok_y, ewok_s, ewok_wave);
    }
    v3d_flush();
    if (ewok_show)
        draw_ewok(d, ewok_x, ewok_y, ewok_s, W.time, ewok_wave, 1.0f);

    /* the scouts' signals in flight (ESB): four short bars stacked, narrower
     * upward, each its own colour, the colours turning; on the screen, over
     * the trees, so they are always seen */
    for (int i = 0; i < MAX_SIG; i++) {
        static const unsigned char COL[5][3] = { {255,255,255}, {255,235,50}, {255,60,255}, {255,50,40}, {60,230,255} };
        radio *r = &sg[i];
        float x, y, w;
        if (!r->live || !sig_screen(r, &x, &y, &w)) continue;
        int c0 = (int)(W.time * 12.0f) + i;
        for (int k = 0; k < 4; k++) {
            const unsigned char *c = COL[(c0 + k) % 5];
            float hw = 0.5f * w * (1.0f - 0.12f * k), yy = y + (k - 1.5f) * 0.16f * w;
            color2(d, c[0], c[1], c[2], 1.0f);
            line2(d, x - hw, yy, x + hw, yy);
        }
    }
    if (jam_pop > 0) {                          /* a jammed signal bursts: blue sparks */
        float u = 1.0f - jam_pop / 0.3f, rr = jam_pw * (0.3f + 0.7f * u);
        color2(d, 90, 200, 255, 1.0f - 0.6f * u);
        for (int k = 0; k < 8; k++) {
            float a = k * 0.785f + 0.4f;
            line2(d, jam_px + cosf(a) * rr * 0.4f, jam_py + sinf(a) * rr * 0.4f, jam_px + cosf(a) * rr, jam_py + sinf(a) * rr);
        }
    }

    if (jam_beam > 0 && !ending) {             /* the jamming bolt: a jagged blue line up to the signal hit */
        float x0 = SCR_CX, y0 = 620.0f;
        float lx = x0, ly = y0;
        color2(d, 90, 200, 255, 0.95f);
        for (int k = 1; k <= 6; k++) {
            float u = k / 6.0f;
            float nx = x0 + (jam_bx - x0) * u, ny = y0 + (jam_by - y0) * u;
            if (k < 6) nx += ((k + (int)(W.time * 30.0f)) & 1 ? 70.0f : -70.0f);
            line2(d, lx, ly, nx, ny);
            lx = nx; ly = ny;
        }
    }

    /* Ground Turret Bonus status counter (just below left HUD band, Atari Surface style!) */
    vp_text_font(VP_FONT_ASTEROIDS);
    if (nturret == 0) {
        /* wave 1: no turrets, no counter */
    } else if (turrets_left > 0) {
        char tb[32];
        snprintf(tb, sizeof tb, "%d TURRETS", turrets_left);
        color2(d, 255, 90, 60, 0.95f);
        vp_text(d, tb, 230.0f, 3546.0f, 58.0f, VP_TEXT_LEFT);
    } else {
        color_flash(d, W.time, 1.0f);           /* as 1983's CLEARED ALL LASER TOWERS (VJMFL) */
        vp_text(d, "TURRET BONUS!", 230.0f, 3546.0f, 58.0f, VP_TEXT_LEFT);
    }

    /* the flying bonus while no scout got away, and ESB's wave 1 probot
     * transmission bar, a segment per scout that did (jedi.c has the
     * "SHOOT N ... FOR BONUS" line) */
    /* no hint line under the box any more (owner 2026-12-08) */
    {
        v3d_clip_top(SCR_MAX);                   /* the bar sits in the HUD band */
        /* as big as the shield gauge above it (owner, 2026-12-05), as ESB's
         * wide box under the line between them: TRANSMISSION in it, under
         * it its segments (the messages come under the box here) */
        /* twice as big (owner 2026-12-08): 2096 x 450, the segments 190 high,
         * TRANSMISSION over them inside the box, clear of every line */
        float x0 = TBX0, x1 = TBX1, y0 = TBY0, y1 = TBY1;   /* under the JEDI line */
        float s0 = y0 + 40.0f, s1 = y0 + 230.0f;           /* the segments */
        float sw = (x1 - x0 - 120.0f) / ALARM_SEGS;
        int warn = W.alarm > 0, full = W.alarm >= ALARM_SEGS;
        /* full: as ESB's probot box, the whole of it turns through its colours;
         * before that its frame and title do (owner 2026-12-08: "more eye-
         * catching", as the score bracket), the segments keep theirs */
        static const unsigned char FULLC[6][3] = { { 70, 90, 255 }, { 60, 240, 255 }, { 255, 255, 255 },
                                                   { 60, 240, 255 }, { 255, 60, 255 }, { 255, 50, 45 } };
        const unsigned char *fc = FULLC[((int)(W.time * (full ? 6.0f : 10.0f))) % 6];
        color2(d, fc[0], fc[1], fc[2], 1.0f);
        line2(d, x0, y0, x1, y0); line2(d, x1, y0, x1, y1);
        line2(d, x1, y1, x0, y1); line2(d, x0, y1, x0, y0);
        if (!full) color2(d, warn ? 255 : 90, warn ? 70 : 200, warn ? 50 : 255, 0.9f);
        for (int k = 0; k < ALARM_SEGS; k++) {
            float a = x0 + 60.0f + k * sw + 18.0f, e = x0 + 60.0f + (k + 1) * sw - 18.0f;
            line2(d, a, s0, e, s0); line2(d, e, s0, e, s1);
            line2(d, e, s1, a, s1); line2(d, a, s1, a, s0);
        }
        if (!full) color2(d, 255, 60, 45, 1.0f);
        for (int k = 0; k < W.alarm; k++)        /* filled segments: hatched */
            for (int h = 1; h < 8; h++) {
                float y = s0 + (s1 - s0) * h / 8.0f;
                line2(d, x0 + 60.0f + k * sw + 32.0f, y, x0 + 60.0f + (k + 1) * sw - 32.0f, y);
            }
        float sending = 0;                       /* the signal nearest to through */
        for (int i = 0; i < MAX_SIG; i++) {
            float x, y, w;
            if (sg[i].live && sig_screen(&sg[i], &x, &y, &w)) {
                float u = (y - sg[i].sy0) / fmaxf(1.0f, SIG_TOP - sg[i].sy0);
                if (u > sending) sending = u;
            }
        }
        if (sending > 0 && W.alarm < ALARM_SEGS && !ending) {   /* the next segment fills as it is sent */
            float a = x0 + 60.0f + W.alarm * sw + 32.0f, e = x0 + 60.0f + (W.alarm + 1) * sw - 32.0f;
            color2(d, 255, 60, 45, (((int)(W.time * 8.0f)) & 1) ? 1.0f : 0.6f);
            for (int h = 1; h < 8; h++) {
                float y = s0 + (s1 - s0) * h / 8.0f;
                line2(d, a, y, a + (e - a) * fminf(sending, 1.0f), y);
            }
        }
        if (jam_t > 0) {                         /* jammed: the box full of static */
            color2(d, 90, 200, 255, 0.9f);
            vp_text(d, "JAMMING", SCR_CX, s1 + 60.0f, 80.0f, VP_TEXT_CENTER);
        } else if (full || (!warn && sending <= 0) || ((int)(W.time * 3.0f) & 1)) {
            color2(d, fc[0], fc[1], fc[2], 1.0f);
            vp_text(d, "TRANSMISSION", SCR_CX, s1 + 60.0f, 80.0f, VP_TEXT_CENTER);
        }
        /* under the box, while a signal is in the air: how to stop it, as the core
         * run's roll hint, in the 1983 flash (owner 2026-12-13) */
        int up = 0;
        for (int i = 0; i < MAX_SIG; i++) up += sg[i].live;
        if (up && !ending) {
            color_flash(d, W.time, 1.0f);
            vp_text(d, "SHOOT THE SIGNALS", SCR_CX, y0 - 115.0f, 56.0f, VP_TEXT_CENTER);
        }
        v3d_clip_top(3540.0f);                   /* main.c's HUD_BOTTOM again */
    }
}

/* The nearest trunk on the way of a shot at (sx, sy): its z, or 1e9. Nothing
 * behind it can be hit: no shooting through the trees. *hit: where it strikes. */
static float trunk_block(float sx, float sy, vec3 *hit)
{
    float best = 1e9f;
    int j0 = (int)floorf((pz + 1.0f) / CELL) - 1, j1 = (int)floorf((pz + TREE_RANGE) / CELL);
    for (int j = j0; j <= j1; j++) {
        if (j * CELL > best) break;
        float dz = j * CELL - pz;
        float hw = 1.5f * (dz > 0 ? dz : 0) + 2.0f * CELL;
        int i0 = (int)floorf((px - hw) / CELL), i1 = (int)floorf((px + hw) / CELL);
        for (int i = i0; i <= i1; i++) {
            tree t;
            float up;
            if (!cell_tree(i, j, &t) || t.z < pz + 1.0f || t.z >= best) continue;
            if (!trunk_covers(t.x, t.z, t.r, t.h, sx, sy, &up)) continue;
            best = t.z;
            if (hit) *hit = v3(t.x, up * t.h, t.z - t.r);
        }
    }
    return best;
}

static int f_shoot(float sx, float sy)
{
    int best = -1;
    float bz = 1e9f;
    vec3 bark = v3(0, 0, 0);
    float blk = trunk_block(sx, sy, &bark);
    if (!ending && sig_shoot(sx, sy)) return 1;      /* a signal first: it flies over all */
    for (int i = 0; i < MAX_BIKES; i++) {
        if (!bk[i].live || bk[i].z > blk) continue;
        vec3 p = v3(bk[i].x, RIDE_Y, bk[i].z + 0.8f);
        if (bk[i].z - pz < 2.0f || ending) continue;
        if (screen_hit(p, 1.8f, sx, sy, 30) && bk[i].z < bz) { bz = bk[i].z; best = i; }
    }
    if (best >= 0) {
        bike *b = &bk[best];
        b->live = 0;
        kills++;
        jedi_count();
        score_pop_spawn(v3(b->x, RIDE_Y + 0.6f, b->z), add_score_star(25));   /* ESB: PROBOT 25 */
        shatter_begin();                                /* ESB: it falls apart into its lines */
        draw_enemy_bike(v3(b->x, RIDE_Y - 0.4f, b->z), 0.0f, 0.0f, -0.35f * cosf(b->t * 1.05f + b->phase), 1.0f);
        shatter_end(v3(b->x, RIDE_Y, b->z));
        boom_spawn_lite(v3(b->x, RIDE_Y, b->z), 1.6f, 255, 80, 40, 4);   /* the pieces are its own lines now */
        sfx_fx(SMP_BIKE_CRASH, SFX_BOOM_S, 0.8f, 1.0f);
        if (fxrnd() < 0.2f) sfx_fx(SMP_WILHELM, -1, 0.8f, 1.0f);   /* the scout trooper's fall */
        else sfx_say(SMP_LUKE_GOT, 1.0f, 0.3f, 6.0f);
        return 1;
    }

    /* Check Imperial Ground Laser Turrets */
    int btur = -1;
    float btz = 1e9f;
    for (int i = 0; i < nturret; i++) {
        if (!gt[i].live) continue;
        vec3 wp = turret_world(&gt[i]);
        float dz = wp.z - pz;
        if (dz < 2.0f || dz > VIEW_FAR || wp.z > blk) continue;
        if (screen_hit(vadd(wp, v3(0, 1.9f, 0)), 2.4f, sx, sy, 28) && dz < btz) {
            btz = dz; btur = i;
        }
    }
    if (btur >= 0) {
        gturret *t = &gt[btur];
        vec3 wp = turret_world(t);
        t->hit_t = 0.14f;
        if (--t->hp <= 0) {
            t->live = 0;
            turrets_left--;
            score_pop_spawn(vadd(wp, v3(0, 2.8f, 0)), add_score_star(20));    /* 1983's TOWER 200 on ESB's scale */
            shatter_begin();
            draw_ground_turret(wp, atan2f(px - wp.x, pz - wp.z), 0, 1);
            shatter_end(vadd(wp, v3(0, 1.5f, 0)));
            boom_spawn_lite(vadd(wp, v3(0, 2.0f, 0)), 2.4f, 255, 130, 50, 5);
            sfx_fx(SMP_TURRET_EXPL, SFX_BOOM_S, 0.85f, 0.9f);
            /* Classic 1983 Star Wars ALL TURRETS DESTROYED surface bonus! */
            if (turrets_left <= 0 && !turret_bonus_given) {
                turret_bonus_given = 1;
                int bonus = 5000 * rnd;     /* ESB: FLYING BONUS, progressive from 5,000 */
                add_score(bonus);
                score_pop_spawn(vadd(wp, v3(0, 5.0f, 0)), bonus);
                shock_spawn(vadd(wp, v3(0, 2.5f, 0)), 7.0f, 255, 235, 50);
                char msg[64];
                snprintf(msg, sizeof msg, "ALL TURRETS DESTROYED! +%d", bonus);
                alert_show(msg, 255, 235, 50, 3.2f);
                sfx_fx(SMP_R2_BONUS, SFX_COIN, 0.95f, 1.25f);
            }
        } else {
            sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.45f, 0.7f);
        }
        return 1;
    }

    /* Check AT-ST Walkers: as in ESB, a shot into the red gun port destroys
     * one at once ("DESTROY AT-ST WALKER BY SHOOTING LASER AT GUN PORT");
     * anywhere else it takes several hits */
    for (int i = 0; i < MAX_WALK; i++) {
        walker *w = &wk[i];
        if (!w->live || w->z > blk) continue;
        int in_port = walker_port_hit(walker_port(w), v3(w->x, 0, w->z), w->yaw, sx, sy, 1.3f)   /* a little easier here (owner, 2026-12-06) */;
        if (in_port || screen_hit_true(v3(w->x, 6.8f, w->z), 2.6f, sx, sy, 30.0f) ||
            screen_hit_true(v3(w->x, 3.0f, w->z), 1.6f, sx, sy, 20.0f)) {
            w->hit_t = 0.12f;
            /* the bike's guns are too weak for its armour: only shots into the
             * cockpit window bring it down - one up close, more the farther it
             * stands, ten at most (owner 2026-12-15: harder); it flashes */
            int need = 1 + (int)(hypotf(w->x - px, w->z - pz) * 10.0f / VIEW_FAR);
            if (in_port && ++w->pt >= (need < 10 ? need : 10)) {
                w->live = 0;
                jedi_count();
                score_pop_spawn(v3(w->x, 7.2f, w->z), add_score_star(500));  /* ESB: AT-ST 50; ten times that here, it is hard to hit from the bike (owner 2026-12-20; 150 since 2026-12-10) */
                shatter_begin();
                draw_walker(v3(w->x, 0, w->z), w->yaw, w->ph, 1.0f, 0, 1);
                shatter_end(v3(w->x, 4.0f, w->z));
                boom_spawn(v3(w->x, 6.5f, w->z), 3.4f, 255, 200, 60, 8);
                sfx_fx(SMP_ATST_FALL, SFX_BOOM_L, 0.9f, 1.0f);
                sfx_fx(SMP_FIGHTER_EXPL, -1, 0.6f, 1.0f);
            } else sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.4f, 0.6f);
            return 1;
        }
    }
    /* the shot ends in a tree: splinters fly */
    if (blk < 1e8f && !ending) {
        boom_spawn(bark, 0.7f, 255, 170, 80, 4);
        sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.25f, 0.8f);
        return 1;
    }
    return 0;
}

/* autopilot: is the point behind a trunk? */
static int f_hidden(float x, float y, float wz) { return trunk_block(x, y, NULL) < wz; }

static int f_target(float *sx, float *sy)
{
    float bz = 1e9f;
    int found = 0;
    /* a signal in the air first, the one nearest to through (it is shot now,
     * owner 2026-12-14; the demo shows it); led by its rise */
    float hi = -1.0f;
    for (int i = 0; i < MAX_SIG; i++) {
        float x, y, w;
        if (ending || !sg[i].live || !sig_screen(&sg[i], &x, &y, &w)) continue;
        if (x < 200 || x > 3900 || y < 200 || y > SIG_TOP - 150.0f) continue;
        if (y > hi) { hi = y; *sx = x; *sy = y + sg[i].v * 0.12f; found = 1; }
    }
    if (found) return 1;
    for (int i = 0; i < MAX_BIKES; i++) {
        if (!bk[i].live || bk[i].z < pz + 5) continue;
        float x, y, z;
        if (!cam_project(&W.cam, v3(bk[i].x, RIDE_Y, bk[i].z), &x, &y, &z)) continue;
        if (x < 200 || x > 3900 || y < 200 || y > 3500) continue;
        if (f_hidden(x, y, bk[i].z)) continue;
        if (bk[i].state == 2) z -= 1000.0f;     /* an escaping scout first */
        if (z < bz) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    for (int i = 0; i < nturret; i++) {
        if (!gt[i].live) continue;
        vec3 wp = turret_world(&gt[i]);
        if (wp.z < pz + 12 || wp.z > pz + 145) continue;
        float x, y, z;
        if (!cam_project(&W.cam, vadd(wp, v3(0, 2.2f, 0)), &x, &y, &z)) continue;
        if (x < 250 || x > 3850 || y < 250 || y > 3450) continue;
        if (f_hidden(x, y, wp.z)) continue;
        if (z < bz) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    for (int i = 0; i < MAX_WALK; i++) {
        if (!wk[i].live || wk[i].z < pz + 15 || wk[i].z > pz + 160) continue;
        float x, y, z;
        if (!cam_project(&W.cam, walker_port(&wk[i]), &x, &y, &z)) continue;   /* the gun port */
        if (x < 250 || x > 3850 || y < 250 || y > 3450) continue;
        if (f_hidden(x, y, wk[i].z)) continue;
        if (z < bz) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    return found;
}

static void f_pilot(float *ax, float *ay)
{
    int ci = (int)floorf(px / CELL), cj = (int)floorf(pz / CELL);
    float near = 45.0f, dodge = 0;
    for (int j = cj; j <= cj + 3; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            tree t;
            if (!cell_tree(i, j, &t) || t.hit) continue;
            float dz = t.z - pz;
            if (dz > 0 && dz < near && fabsf(t.x - px) < t.r + 3.0f) {
                near = dz;
                dodge = t.x > px ? -0.9f : 0.9f;
            }
        }
    for (int i = 0; i < nturret; i++) {     /* and round a turret left standing in the way */
        if (!gt[i].live) continue;
        vec3 wp = turret_world(&gt[i]);
        float dz = wp.z - pz;
        if (dz > 0 && dz < near && dz < 30.0f && fabsf(wp.x - px) < 3.6f) {
            near = dz;
            dodge = wp.x > px ? -0.9f : 0.9f;
        }
    }
    if (dodge != 0) *ax = dodge;
    /* a tree tunnel ahead: into its middle */
    for (int k = 0; k < tun_n; k++)
        if (tun_on[k] && pz > tun_z[k] - 60.0f && pz < tun_z[k] + TUN_LEN) {
            float d = tun_x[k] - px;
            *ax = fmaxf(-1.0f, fminf(1.0f, d * 0.4f));
        }
    /* a leaning trunk ahead: through where it is high, low under it */
    for (int j = cj; j <= cj + 3; j++)
        for (int i = ci - 2; i <= ci + 2; i++) {
            tree t;
            if (!cell_lean(i, j, &t) || t.hit) continue;
            float dz = t.z - pz, y = lean_y(&t, px);
            if (dz < -2.0f || dz > 45.0f) continue;
            if (fabsf(t.x - px) < 4.0f) *ax = t.x > px ? -1.0f : 1.0f;
            else if (y >= 0.0f && y < 5.5f) *ax = (t.r > 0 ? -1.0f : 1.0f);   /* toward its high end */
            if (y >= 0.0f && dz < 20.0f) *ay = -1.0f;
        }
    /* a fallen trunk ahead on our line: pull up over it */
    for (int j = cj; j <= cj + 2; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            tree t;
            if (!cell_log(i, j, &t) || t.hit) continue;
            float dz = t.z - pz;
            if (dz > -3.0f && dz < 16.0f && fabsf(t.x - px) < t.r + 2.0f) *ay = 1.0f;
        }
}

static int  f_progress(void) { int p = (int)(W.time * 100.0f / FOREST_TIME); return p > 100 ? 100 : p; }
/* HUD counter: the way left to the village, in 10 m */
static int  f_left(const char **name) { *name = "RANGE"; return pz < end_z ? (int)((end_z - pz) / 10.0f) : 0; }

const level_api LV_FOREST = {
    "SPEEDER CHASE", "FOREST MOON OF ENDOR", "STOP THE SCOUTS BEFORE THEY REPORT",
    "DON'T LET THEM GET AWAY",
    f_start, f_update, f_draw, f_shoot, f_target, f_pilot, f_stop, f_progress, f_left
};
