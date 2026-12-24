/* lvl_walker.c - level 3: the captured walker at the shield bunker.
 *
 * From the cab of a captured scout walker, stomping down a forest trail
 * toward the Endor bunker. The yoke turns the cab (the view swings with
 * it) and moves the chin gun's crosshair. Enemy walkers stride in from
 * ahead (the red gun port takes one shot, as in the speeder chase), squads
 * of stormtroopers with heavy blasters and E-Webs wait along the trail,
 * bikes race past; fallen trees (stepped round) and mines (shot away or
 * stepped round) lie on the trail. At the trail's end the clearing with the bunker and its
 * three shield generator towers, all that has to be shot there (troopers
 * pour out of the gate, an AT-ST guards the clearing, more on alarm). With
 * the third the bunker blows up. Scouts that got away in the speeder chase
 * (W.alarm) put more troops here.
 */
#include "game.h"

#include <stdio.h>

#define MAX_TR  150
#define VIEW_FAR 260.0f     /* how far we see: the forest fades in out of the dark there (was 300, owner 2026-12-08) */
#define MAX_BK  6
#define MAX_WK  8
#define MAX_ST  24
#define MAX_OB  20
#define NGEN    3
#define CAB_Y   7.6f
#define TRAIL   8.0f
/* the chin gun's reach (m): as far as we see (owner 2026-12-09: no limit, as
 * in the other waves; was 80 m, the far enemies had to be let come) */
#define GUN_RANGE VIEW_FAR

enum { PH_TRAIL, PH_BUNKER, PH_BLOW };

typedef struct { int live; float x, z, r, h; } tree;
typedef struct { int live; float x, z, vx, vz, t, fire_t; int passed; unsigned rs; } bike;
typedef struct { int live, hp, step, pt, dmg; float x, z, yaw, ph, fire_t, hit_t, dir, pace; unsigned rs; } walker;
/* a stormtrooper: kind 0 rifle (its bolts only spark off our armour), 1 E-Web,
 * 2 a rocket launcher on the shoulder (these two hurt); runs to (tx, tz), then fires */
typedef struct { int live, kind, set; float x, z, tx, tz, t, fire_t, hit_t, flare_t; unsigned rs;
                 int cover; float hx, hz, ox, oz, out, hold, mv; } trooper;
/* cover: a trooper along the trail stands behind a trunk at (hx, hz) and steps
 * out to (hx + ox, hz + oz) (out 0..1) to look and to fire; only out there can it
 * be hit - the trunk takes the shot (owner, 2026-12-05: everything was shot
 * down from far off, no challenge) */
typedef struct { float x, z, hit_t; int hp, hp0, dead; } shieldgen;
/* kind 0: a fallen tree from x0 to x1; 1: a mine at x0 */
typedef struct { int live, kind, hp; float x0, x1, z, yaw, hit_t; } obst;

static tree   tr[MAX_TR];
static bike   bk[MAX_BK];
static walker wk[MAX_WK];
static trooper st[MAX_ST];
/* the rifles' bolts: red streaks that spark off the walker's armour and do no
 * harm (owner 2026-12-10: "die kleinen Gewehre ... sollten überhaupt nichts bei
 * uns ausrichten können"; they were the most of the fire there) */
#define MAX_BL 12
typedef struct { int live; vec3 p, v; float t; } bolt;
static bolt bl[MAX_BL];
static shieldgen gen[NGEN];
static float  px, pvx, pz, ph, yaw, pitch, speed, spawn_z, length, bike_t, walk_t, squad_t, wave_t, blow_t;
static int    rnd, step_n, phase, gens_left, wave_n, blow_step;
/* rk = wave_pace(rnd): the pace of fire and spawns. One new thing a wave (waves
 * 1-5 play rounds 1, 2, 4, 5, 6): wave 2 fallen trees, wave 3 a second walker at
 * the bunker and mines in pairs, wave 4 tougher walkers and generators, a third
 * bike, more fallen trees, wave 5 more troopers, walkers in threes */
static float  rk;
/* the bunker has a time limit (a rail shooter: no farming the troopers that keep coming);
 * when it runs out the strike team blows the bunker, without its bonus */
static float  bunker_t;
static int    bunker_warned;
/* short, so waiting it out for points does not pay (user): what is left of it
 * when the last generator falls is paid as TIME BONUS */
static float  bunker_time(void) { return 10.0f; }     /* was 25 s, less each wave (owner, 2026-12-06: too long) */
#define TIME_BONUS 250                  /* points per second left */
/* what was sent so far: each one's own fixed sequence comes from its number */
static int    bike_n, walk_n, squad_n, troop_n;
static sfx_vloop engine;     /* the cab's motor (film samples only) */

static float bunker_z(void) { return length + 72.0f; }
static int   in_range(float x, float z) { return hypotf(x - px, z - pz) <= GUN_RANGE; }
/* where the walk ends: well into the clearing, 48 before the bunker (was at
 * the trail's end, 72 off: from there everything was hit too safely; owner
 * 2026-12-05) */
#define CLOSE_IN 24.0f

/* the clearing round the bunker: no trees there */
static int in_clearing(float x, float z)
{
    return z > length + 15.0f && z < bunker_z() + 40.0f && fabsf(x) < 58.0f;
}

/* the gun port of an enemy walker (as draw_walker places it: model point
 * 0, 2.2, 1.2 over the bobbing hip) */
/* how far its walk cycle moves on: by the ground it covers (a cycle is two steps
 * of about 1.55 m in atst_walk.h, so the feet stay put), and stepping round on
 * the spot as it turns; standing it stands still (owner, 2026-12-06: the enemy
 * walkers barely moved their legs - 0.9 + 0.42 v rad/s was a third of their
 * stride, and standing they shuffled) */
static float walk_phase(float v, float dyaw, float dt)
{
    return 2.0f * v * dt + 1.5f * fabsf(dyaw);
}

static vec3 walker_port(const walker *w)
{
    float rot[9];
    rot_matrix(rot, w->yaw, 0.0f, 0.045f * sinf(w->ph));
    vec3 hip = v3(w->x, 5.15f + 0.24f * fabsf(sinf(w->ph)), w->z);
    return vadd(hip, rot_apply(rot, v3(0.0f, 2.2f, 1.2f)));
}

static void spawn_walker(float x, float z)
{
    unsigned rs = rng_seed(0x9000u + (unsigned)walk_n++);
    for (int i = 0; i < MAX_WK; i++) {
        walker *w = &wk[i];
        if (w->live) continue;
        w->live = 1;
        w->hp = 3 + (rnd >= 4) + (rnd >= 6);   /* body hits; the gun port takes fewer */
        w->pt = w->dmg = 0;
        w->x = x;
        w->z = z;
        w->yaw = 3.14159f;
        w->rs = rs;
        w->ph = prnd(&w->rs) * 6.0f;
        w->step = (int)(w->ph / 3.14159f);
        w->fire_t = 2.0f + prnd(&w->rs) * 1.2f;
        w->hit_t = 0;
        w->dir = x > px ? -1.0f : 1.0f;        /* it strides across (ESB's walk) */
        w->pace = 2.4f + 1.2f * prnd(&w->rs) + 0.2f * fminf(rk - 1.0f, 3.0f);
        return;
    }
}

static void spawn_trooper(int kind, float x, float z, float tx, float tz)
{
    unsigned rs = rng_seed(0x9400u + (unsigned)troop_n++);
    for (int i = 0; i < MAX_ST; i++) {
        trooper *t = &st[i];
        if (t->live) continue;
        t->live = 1;
        t->kind = kind;
        t->x = x; t->z = z;
        t->tx = tx; t->tz = tz;
        t->set = (x == tx && z == tz);
        t->rs = rs;
        t->t = prnd(&t->rs) * 3.0f;
        t->fire_t = 1.8f + prnd(&t->rs) * 2.0f;
        t->hit_t = t->flare_t = 0;
        t->cover = 0;
        t->out = 1.0f;
        t->hold = 0;
        t->mv = 0;
        return;
    }
}

/* the trooper just spawned at (x, z) takes cover behind a trunk on its line to
 * where we will pass it (some 50 m before it); it steps out to side s */
static void take_cover(float x, float z, float s, float ph0)
{
    trooper *t = NULL;
    for (int i = 0; i < MAX_ST; i++)
        if (st[i].live && st[i].x == x && st[i].z == z) t = &st[i];
    if (!t) return;
    float dx = 0.0f - x, dz = -50.0f, d = hypotf(dx, dz);
    dx /= d; dz /= d;
    for (int i = 0; i < MAX_TR; i++) {
        if (tr[i].live) continue;
        tr[i].live = 1;
        tr[i].x = x + dx * 1.7f;
        tr[i].z = z + dz * 1.7f;
        tr[i].r = 0.95f;
        tr[i].h = 30.0f;
        t->cover = 1;
        t->hx = x; t->hz = z;
        t->ox = -dz * s * 1.9f; t->oz = dx * s * 1.9f;
        t->out = 0;
        t->t = ph0 * 4.0f;
        return;
    }
}

/* a squad waiting along the trail ahead: two or three, one with an E-Web */
static void spawn_squad(void)
{
    unsigned qs = rng_seed(0x8000u + (unsigned)squad_n++);
    float side = prnd(&qs) < 0.5f ? -1.0f : 1.0f;
    float z = pz + 85.0f + prnd(&qs) * 45.0f;     /* near enough to be seen coming */
    if (z > length + 10.0f) return;
    int n = 3 + (prnd(&qs) < 0.4f) + (W.alarm >= 2);
    for (int k = 0; k < n; k++) {
        float x = side * (TRAIL + 3.0f + 2.6f * k + prnd(&qs));
        float zz = z + psrnd(&qs) * 4.0f;
        /* the first an E-Web, the second now and then a rocket launcher (more
         * with the alarm), the rest rifles */
        int kind = k == 0 ? 1 : (k == 1 && prnd(&qs) < 0.35f + 0.15f * W.alarm) ? 2 : 0;
        spawn_trooper(kind, x, zz, x, zz);
        if (k > 0) take_cover(x, zz, prnd(&qs) < 0.5f ? -1.0f : 1.0f, prnd(&qs));
    }
}

/* a wave at the bunker: troopers run out of the gate and spread out before
 * it; walkers step out of the trees at the clearing's edge */
static void bunker_wave(void)
{
    wave_n++;
    unsigned ws = rng_seed(0x8800u + (unsigned)wave_n);
    /* the bunker is defended: troopers pour out of the gate every wave */
    int n = 4 + (rnd >= 6) + W.alarm, out = 0, cap = 9 + (rnd >= 6) + W.alarm;
    for (int i = 0; i < MAX_ST; i++) out += st[i].live;
    if (n > cap - out) n = cap - out;
    float gz = bunker_z() - 7.5f;
    for (int k = 0; k < n; k++) {
        float tx = psrnd(&ws) * 24.0f, tz = gz - 8.0f - prnd(&ws) * 14.0f;
        float kr = prnd(&ws);
        spawn_trooper(kr < 0.25f ? 1 : kr < 0.45f ? 2 : 0, psrnd(&ws) * 2.0f, gz, tx, tz);
    }
    /* one walker guards the clearing from the start; a second from round 3
     * or when the scouts told, a third on a full alarm */
    int nw = (wave_n == 1) + (wave_n == 2 && (rnd >= 3 || W.alarm >= 2)) + (wave_n == 3 && W.alarm >= 4);
    int maxw = 1 + (rnd >= 3 || W.alarm >= 2) + (W.alarm >= 4), standing = 0;
    for (int i = 0; i < MAX_WK; i++) standing += wk[i].live;
    if (wave_n > 3 && standing == 0 && (wave_n & 1)) nw = 1;     /* never quiet for long */
    if (nw > maxw - standing) nw = maxw - standing;
    for (int k = 0; k < nw; k++) {
        float side = ((wave_n + k) & 1) ? 1.0f : -1.0f;
        spawn_walker(side * (40.0f + prnd(&ws) * 8.0f), bunker_z() - 8.0f - prnd(&ws) * 12.0f);
    }
}

/* Walkers from the sides, near the trail (owner 2026-12-18): one at a time,
 * left and right by turns, each on its own lane through the trees. The lanes
 * are fixed by the wave before the trees are set (no tree stands in one), so
 * the walker strides in clear of the trunks. Lane k: at side_lane_z(k), on
 * side side_lane_s(k). */
#define SIDE_X     (TRAIL + 20.0f)          /* where it steps out (its x) */
#define SIDE_AHEAD 75.0f                    /* how far ahead of us it comes out */
static int   side_k;                        /* the next lane to walk */
static float side_gap(void) { return fmaxf(34.0f, 58.0f - 6.0f * (rk - 1.0f)); }
static float side_lane_z(int k)
{
    unsigned ls = rng_seed(0x9D00u + (unsigned)k);
    return 95.0f + side_gap() * (float)k + prnd(&ls) * 10.0f;
}
static float side_lane_s(int k) { return (k & 1) ? 1.0f : -1.0f; }
static int in_side_lane(float x, float z)
{
    int k0 = (int)((z - 95.0f) / side_gap()) - 1;
    for (int k = k0 < 0 ? 0 : k0; k <= k0 + 2; k++) {
        float lz = side_lane_z(k);
        if (x * side_lane_s(k) > 0.0f && fabsf(x) < SIDE_X + 9.0f &&
            z > lz - 24.0f && z < lz + 7.0f) return 1;
    }
    return 0;
}

static void spawn_trees(void)
{
    while (spawn_z < pz + VIEW_FAR + 20.0f && spawn_z < bunker_z() + 120.0f) {
        unsigned ts = rng_seed(0x7100u + (unsigned)(spawn_z * 16.0f));   /* by where it stands */
        for (int i = 0; i < MAX_TR; i++) {
            if (tr[i].live) continue;
            float side = prnd(&ts) < 0.5f ? -1.0f : 1.0f;
            float x = side * (TRAIL + 2.0f + prnd(&ts) * 45.0f);
            if (in_clearing(x, spawn_z) || in_side_lane(x, spawn_z)) x = side * (60.0f + prnd(&ts) * 30.0f);
            tr[i].live = 1;
            tr[i].x = x;
            tr[i].z = spawn_z;
            tr[i].r = 0.9f + prnd(&ts) * 1.4f;
            tr[i].h = 28.0f + prnd(&ts) * 18.0f;
            break;
        }
        spawn_z += 2.0f + prnd(&ts) * 2.5f;
    }
}

/* ---- on the trail: fallen trees and mines ------------------------------------ *
 * A fallen tree lies across part of the trail (one side stays open); it
 * can't be shot, only walked round (the yoke steps the walker aside). A mine
 * sits on the trail and blows with one shot, or is walked round. Walked into,
 * either costs a shield. */

static obst ob[MAX_OB];
static float ob_z;
static int   no_tree;           /* places since the last fallen tree */

static void add_mine(float x, float z)
{
    for (int i = 0; i < MAX_OB; i++) {
        if (ob[i].live) continue;
        obst *o = &ob[i];
        o->live = 1; o->kind = 1; o->hp = 1; o->hit_t = 0;
        o->x0 = o->x1 = x;
        o->z = z;
        o->yaw = 0;
        return;
    }
}

static void spawn_obstacles(void)
{
    while (ob_z < pz + 150.0f && ob_z < length - 45.0f) {
        unsigned os = rng_seed(0x7000u + (unsigned)(ob_z * 16.0f));      /* by where it lies */
        /* fallen trees: none in wave 1, a few in round 2, nearly half in 3, half
         * from 4, and from round 2 never more than two places without one
         * (owner 2026-12-16: MEDIUM's first had none at all, three mines) */
        float tree_p = rnd <= 1 ? 0.0f : rnd == 2 ? 0.3f : rnd == 3 ? 0.45f : 0.5f;
        int is_tree = prnd(&os) < tree_p || (rnd >= 2 && no_tree >= 2);
        no_tree = is_tree ? 0 : no_tree + 1;
        if (is_tree) {                                   /* a fallen tree, open on one side */
            for (int i = 0; i < MAX_OB; i++) {
                if (ob[i].live) continue;
                obst *o = &ob[i];
                float s = prnd(&os) < 0.5f ? -1.0f : 1.0f, open = 6.5f + prnd(&os) * 2.0f;   /* room to step round */
                o->live = 1; o->kind = 0; o->hp = 3; o->hit_t = 0;
                o->x0 = s > 0 ? -TRAIL + open : -TRAIL - 3.0f - prnd(&os) * 3.0f;
                o->x1 = s > 0 ? TRAIL + 3.0f + prnd(&os) * 3.0f : TRAIL - open;
                o->z = ob_z;
                o->yaw = psrnd(&os) * 0.12f;
                break;
            }
        } else {                                      /* a row of mines */
            /* rounds 1-2 one at a time, then more the harder it gets: 1-3 in
             * round 3, 2-3 in 4-5, 2-4 from 6 (owner 2026-12-15/16: too easy) */
            int most = rnd <= 2 ? 1 : rnd <= 5 ? 3 : 4, least = rnd >= 4 ? 2 : 1;
            int n = least + (int)(prnd(&os) * (float)(most - least + 1));
            if (n > most) n = most;
            for (int k = 0; k < n; k++) {
                float x = psrnd(&os) * (TRAIL - 2.0f);      /* (one draw after the other: */
                add_mine(x, ob_z + k * (3.5f + prnd(&os) * 4.0f));   /* the order fixed) */
            }
        }
        /* closer the harder (30-48 m every round till 2026-12-16: on the 300 m
         * trail four places) */
        float gap = fmaxf(16.0f, 30.0f - 2.5f * (float)(rnd - 1)) + prnd(&os) * 12.0f - 1.2f * (rk - 1.0f);
        /* from round 3 a mine between the obstacles too, more often later */
        if (rnd >= 3 && prnd(&os) < 0.25f + 0.15f * (float)(rnd - 3) && ob_z + gap * 0.6f < length - 45.0f)
            add_mine(psrnd(&os) * (TRAIL - 2.0f), ob_z + gap * 0.6f);
        ob_z += gap;
    }
}

/* a point along a fallen tree (u 0..1) */
static vec3 log_pt(const obst *o, float u)
{
    float x = o->x0 + (o->x1 - o->x0) * u;
    return v3(x, 0.8f, o->z + (x - 0.5f * (o->x0 + o->x1)) * o->yaw);
}

static void obst_blow(obst *o)
{
    o->live = 0;
    if (o->kind == 0) {
        for (int k = 0; k < 4; k++) boom_spawn(log_pt(o, (k + 0.5f) / 4.0f), 1.4f, 200, 130, 60, 6);
        sfx_fx(SMP_FLAK, SFX_BOOM_S, 0.7f, 0.8f);
    } else {
        vec3 p = v3(o->x0, 0.4f, o->z);
        boom_spawn(p, 3.0f, 255, 180, 60, 18);
        shock_spawn(p, 6.0f, 255, 200, 90);
        sfx_fx(SMP_TURRET_EXPL, SFX_BOOM_S, 0.85f, 1.0f);
    }
}

static void update_obstacles(float dt)
{
    spawn_obstacles();
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live) continue;
        if (o->hit_t > 0) o->hit_t -= dt;
        if (o->z < pz - 6.0f) { o->live = 0; continue; }
        if (W.finishing || o->z > pz + 1.0f || o->z < pz - 1.0f) continue;
        int in = o->kind == 0 ? (px > o->x0 - 0.8f && px < o->x1 + 0.8f) : fabsf(px - o->x0) < 1.3f;
        if (in) {                                     /* walked into it */
            obst_blow(o);
            player_hit();
            W.shake = fminf(1.0f, W.shake + 0.6f);
        }
    }
}

static void draw_obstacles(void)
{
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->z - pz > 170.0f) continue;
        if (o->kind == 0) {
            /* a trunk: eight lines along it, a ring at each end, broken branches */
            if (o->hit_t > 0) v3d_color(255, 230, 150); else v3d_color(225, 140, 60);
            vec3 a = log_pt(o, 0.0f), b = log_pt(o, 1.0f);
            const float R = 0.8f;
            for (int k = 0; k < 8; k++) {
                float an = 6.2831853f * k / 8.0f, an2 = 6.2831853f * (k + 1) / 8.0f;
                float cy = R * cosf(an), cz = R * sinf(an), cy2 = R * cosf(an2), cz2 = R * sinf(an2);
                if (k < 5) v3d_line(v3(a.x, a.y + cy, a.z + cz), v3(b.x, b.y + cy, b.z + cz));
                v3d_line(v3(a.x, a.y + cy, a.z + cz), v3(a.x, a.y + cy2, a.z + cz2));
                v3d_line(v3(b.x, b.y + cy, b.z + cz), v3(b.x, b.y + cy2, b.z + cz2));
            }
            for (int k = 1; k < 4; k++) {
                vec3 p = log_pt(o, k / 4.0f + 0.05f);
                float s = (k & 1) ? 1.0f : -1.0f;
                v3d_line(v3(p.x, p.y + R, p.z), v3(p.x + 0.8f, p.y + R + 1.6f, p.z + s * 0.9f));
            }
        } else {
            /* a mine: a flat octagonal case, a cross on top, a blinking light */
            float x = o->x0, z = o->z;
            v3d_color(175, 180, 195);
            for (int k = 0; k < 8; k++) {
                float an = 6.2831853f * k / 8.0f, an2 = 6.2831853f * (k + 1) / 8.0f;
                v3d_line(v3(x + 0.95f * cosf(an), 0.05f, z + 0.95f * sinf(an)),
                         v3(x + 0.95f * cosf(an2), 0.05f, z + 0.95f * sinf(an2)));
                v3d_line(v3(x + 0.7f * cosf(an), 0.28f, z + 0.7f * sinf(an)),
                         v3(x + 0.7f * cosf(an2), 0.28f, z + 0.7f * sinf(an2)));
                if (!(k & 1)) v3d_line(v3(x + 0.95f * cosf(an), 0.05f, z + 0.95f * sinf(an)),
                                       v3(x + 0.7f * cosf(an), 0.28f, z + 0.7f * sinf(an)));
            }
            v3d_line(v3(x - 0.4f, 0.29f, z), v3(x + 0.4f, 0.29f, z));
            v3d_line(v3(x, 0.29f, z - 0.4f), v3(x, 0.29f, z + 0.4f));
            if (((int)(W.time * 3.0f + i)) & 1) {
                v3d_color(255, 40, 30);
                v3d_line(v3(x - 0.18f, 0.42f, z), v3(x + 0.18f, 0.42f, z));
                v3d_line(v3(x, 0.30f, z), v3(x, 0.56f, z));
            }
        }
    }
}

static void bk_place(void);

/* Chewbacca in the cab, Ewoks in the trees (sfx_say) */
static int   talk, talk_shields;
static float ewok_t, chew_t;

static void w_start(int round)
{
    rnd = round;
    rk = wave_pace(round);
    jedi_level_begin(2, 1);
    talk = 0;
    talk_shields = W.shields;
    ewok_t = 9.0f;
    chew_t = 14.0f;
    for (int i = 0; i < MAX_TR; i++) tr[i].live = 0;
    for (int i = 0; i < MAX_BK; i++) bk[i].live = 0;
    for (int i = 0; i < MAX_WK; i++) wk[i].live = 0;
    for (int i = 0; i < MAX_ST; i++) st[i].live = 0;
    for (int i = 0; i < MAX_BL; i++) bl[i].live = 0;
    for (int i = 0; i < MAX_OB; i++) ob[i].live = 0;
    ob_z = rnd <= 1 ? 110.0f : 70.0f;     /* from round 2 from 70 m (110 till 2026-12-16) */
    no_tree = 0;
    px = pvx = 0; pz = 0; ph = 0; yaw = pitch = 0;
    speed = 8.0f;      /* the same every wave (owner, 2026-12-05) */
    length = 300.0f;   /* the same every wave, as in the originals */
    spawn_z = 5.0f;
    bike_t = 5.0f;
    walk_t = W.alarm ? 3.0f : 4.5f;
    side_k = 0;
    squad_t = 2.5f;
    wave_t = 0;
    wave_n = 0;
    bike_n = walk_n = squad_n = troop_n = 0;
    phase = PH_TRAIL;
    blow_t = 0;
    blow_step = 0;
    step_n = 0;
    /* the three towers: either side of the bunker, and one behind it */
    static const float GX[NGEN] = { -34.0f, 34.0f, 0.0f }, GZ[NGEN] = { -4.0f, -4.0f, 24.0f };
    gens_left = NGEN;
    for (int i = 0; i < NGEN; i++) {
        gen[i].x = GX[i];
        gen[i].z = bunker_z() + GZ[i];
        gen[i].hp = gen[i].hp0 = 3 + (round >= 4);
        gen[i].dead = 0;
        gen[i].hit_t = 0;
    }
    W.cam.focal = 2300.0f;
    W.cam.near_z = 0.4f;
    W.cam.fog_near = 30.0f;
    W.cam.fog_far = VIEW_FAR;
    W.cam.fog_fade = 1;
    W.gun_style = 1;
    W.vehicle = VEH_ATST;
    sfx_vloop_start(&engine, SMP_ATST_ENG_INT, SMP_ATST_ENG_EXT, -1, 0.30f, 1.0f);
    spawn_trees();
}

static void w_stop(void) { sfx_vloop_stop(&engine, 0.4f); }

static int w_update(float dt)
{
    /* the Ewoks' horns, Chewie at the controls; Ewok war cries now and then
     * along the trail; Lando radios that the shield is still up; Chewie
     * moans when we take a hit */
    if (!(talk & 1) && W.time > 0.8f && sfx_say(SMP_EWOK_HORN, 1.0f, 1.0f, 1.0f)) talk |= 1;
    if (!(talk & 2) && W.time > 4.5f && sfx_say(SMP_CHEWIE_ROAR, 1.0f, 1.0f, 4.0f)) talk |= 2;
    if (phase == PH_TRAIL && (ewok_t -= dt) <= 0 && sfx_say(SMP_EWOK_CRY, 1.0f, 1.0f, 4.0f))
        ewok_t = 9.0f + fxrnd() * 6.0f;
    /* owner 2026-12-14: more of Chewie (the package has 5 roars, 5 growls,
     * 5 moans): he grumbles at the controls along the trail, moans at most
     * hits, roars at the bunker and when it goes up */
    if (phase != PH_BLOW && (chew_t -= dt) <= 0 &&
        sfx_say(fxrnd() < 0.65f ? SMP_CHEWIE_GROWL : SMP_CHEWIE_ROAR, 1.0f, 1.0f, 3.0f))
        chew_t = 8.0f + fxrnd() * 6.0f;
    /* a hit: now and then an Ewok screams or Chewie moans, not every time
     * (owner 2026-12-15) */
    if (W.shields < talk_shields && phase != PH_BLOW) {
        float r = fxrnd();
        if (r < 0.30f) sfx_say(SMP_EWOK_SCREAM, 1.0f, 1.0f, 3.0f);
        else if (r < 0.65f) sfx_say(SMP_CHEWIE_MOAN, 1.0f, 1.0f, 3.0f);
    }
    talk_shields = W.shields;
    if (!(talk & 4) && phase == PH_BUNKER && sfx_say(SMP_CHEWIE_ROAR, 1.0f, 1.0f, 3.0f)) talk |= 4;
    if (!(talk & 8) && phase == PH_BLOW && blow_t > 0.6f && sfx_say(SMP_CHEWIE_ROAR, 1.0f, 1.0f, 3.0f)) talk |= 8;
    float sp = speed;
    if (pz > length + CLOSE_IN - 30.0f) sp = fmaxf(0.0f, (length + CLOSE_IN - pz) * 0.3f);
    if (phase == PH_TRAIL && pz > length + CLOSE_IN - 12.0f) {
        phase = PH_BUNKER; wave_t = 0.8f;
        bunker_t = bunker_time(); bunker_warned = 0;
        bk_place();                         /* the messages under the countdown's box, clear of it */
    }
    if (phase == PH_BUNKER) {
        bk_place();                         /* (the Force's box can take the gauge's place) */
        bunker_t -= dt;
        if (!bunker_warned && bunker_t <= 5.0f) {
            bunker_warned = 1;
            sfx_say(SMP_CHEWIE_MOAN, 1.0f, 1.0f, 2.0f);     /* Chewie urges us on */
            alert_show("5 SECONDS LEFT", 255, 80, 60, 2.2f);
        }
        if (bunker_t <= 0) {                 /* time up: the strike team's charges do it */
            phase = PH_BLOW;
            blow_t = 0;
            blow_step = 0;
            W.finishing = 1;
            alert_show("TIME UP - THE STRIKE TEAM BLOWS THE BUNKER", 255, 150, 60, 3.5f);
        }
    }
    pz += sp * dt;
    ph += sp * dt * 0.42f;
    int sn = (int)(ph / 3.14159f);
    if (sn != step_n && sp > 1.0f) {
        step_n = sn;
        sfx_fx(W.view_mode == VIEW_EXTERNAL ? SMP_ATST_STEP_EXT : SMP_ATST_STEP_INT,
               SFX_STOMP, 0.55f, 0.9f + 0.1f * fxrnd());
        W.shake += 0.25f;
    }
    sfx_vloop_update(&engine, W.view_mode == VIEW_EXTERNAL, sp > 1.0f ? 1.0f : 0.85f);
    /* the yoke steps the walker across the trail (round fallen trees and mines) */
    if (phase == PH_TRAIL) {
        pvx += (7.5f * W.aimx - pvx) * (1.0f - expf(-6.0f * dt));
        px += pvx * dt;
        if (px > TRAIL - 0.8f) { px = TRAIL - 0.8f; pvx = 0; }
        if (px < -TRAIL + 0.8f) { px = -TRAIL + 0.8f; pvx = 0; }
    }
    float k = 1.0f - expf(-2.2f * dt);
    yaw += (W.aimx * (phase == PH_TRAIL ? 0.40f : 0.55f) - yaw) * k;
    pitch += (W.aimy * 0.18f - 0.06f - pitch) * k;
    float bob = 0.35f * fabsf(sinf(ph));
    float sh = W.shake * 0.12f;
    W.cam_vel = v3(0, 0, sp);
    if (W.view_mode == VIEW_EXTERNAL) {
        cam_set(&W.cam, v3(px - sinf(yaw) * 3.2f + fxsrnd() * sh,
                           CAB_Y + 3.4f + bob * 0.35f + fxsrnd() * sh, pz - 13.5f),
                yaw * 0.55f, pitch - 0.06f, 0.02f * sinf(ph));
        float gx0, gy0, gx1, gy1;
        vec3 m0 = v3(px + sinf(yaw) * 1.4f - 0.55f * cosf(yaw), 5.35f + bob, pz + cosf(yaw) * 1.4f + 0.55f * sinf(yaw));
        vec3 m1 = v3(px + sinf(yaw) * 1.4f + 0.55f * cosf(yaw), 5.35f + bob, pz + cosf(yaw) * 1.4f - 0.55f * sinf(yaw));
        if (cam_project(&W.cam, m0, &gx0, &gy0, NULL) &&
            cam_project(&W.cam, m1, &gx1, &gy1, NULL)) {
            W.ext_gx[0] = gx0; W.ext_gy[0] = gy0;
            W.ext_gx[1] = gx1; W.ext_gy[1] = gy1;
            W.ext_ng = 2;
        }
    } else {
        cam_set(&W.cam, v3(px + fxsrnd() * sh, CAB_Y + bob + fxsrnd() * sh, pz), yaw, pitch, 0.04f * sinf(ph));
        W.ext_ng = 0;
    }

    spawn_trees();
    for (int i = 0; i < MAX_TR; i++) if (tr[i].live && tr[i].z < pz - 10.0f) tr[i].live = 0;
    update_obstacles(dt);

    /* bikes race up the trail and past */
    bike_t -= dt;
    int bikes_out = 0, bikes_max = 2 + (rnd >= 4) + (rnd >= 6);
    for (int i = 0; i < MAX_BK; i++) bikes_out += bk[i].live;
    if (bike_t <= 0 && phase != PH_BLOW && bikes_out < bikes_max) {
        unsigned bs = rng_seed(0x9800u + (unsigned)bike_n++);   /* the n-th bike rides the same way */
        bike_t = fmaxf(1.8f, 3.1f + prnd(&bs) * 2.0f - 0.4f * (rk - 1.0f));
        for (int i = 0; i < MAX_BK; i++) {
            if (bk[i].live) continue;
            bike *b = &bk[i];
            b->live = 1;
            b->passed = 0;
            b->t = 0;
            b->rs = bs;
            b->fire_t = 0.8f + prnd(&b->rs);
            if (prnd(&b->rs) < 0.6f) {      /* head-on, past the side */
                b->x = psrnd(&b->rs) * 6.0f;
                b->z = pz + 220.0f;
                b->vx = (b->x > 0 ? 1 : -1) * 2.0f;
                b->vz = -(50.0f + 5.0f * (rk - 1.0f));
            } else {                        /* across, through the trees */
                float s = prnd(&b->rs) < 0.5f ? -1.0f : 1.0f;
                b->x = -s * 70.0f;
                b->z = pz + 50.0f + prnd(&b->rs) * 60.0f;
                b->vx = s * (45.0f + 5.0f * (rk - 1.0f));
                b->vz = 0;
            }
            break;
        }
    }
    for (int i = 0; i < MAX_BK; i++) {
        bike *b = &bk[i];
        if (!b->live) continue;
        b->t += dt;
        b->x += b->vx * dt;
        b->z += b->vz * dt;
        if (b->vz < 0 && b->z < pz + 25.0f) b->vx += (b->x > 0 ? 1 : -1) * 20.0f * dt;  /* swerve round the legs */
        b->fire_t -= dt;
        float ahead = b->z - pz;
        if (b->fire_t <= 0 && ahead > 30.0f && ahead < 180.0f && fabsf(b->x) < 40.0f) {
            fb_spawn(v3(b->x, 1.6f, b->z), fmaxf(0.9f, 1.32f - 0.08f * (rk - 1.0f)), 2.4f, SMP_BIKE_FIRE);
            b->fire_t = fmaxf(1.6f, 3.85f - 0.35f * (rk - 1.0f)) + crnd() * 1.5f;
        }
        if (!b->passed && ahead < 5.0f && ahead > -5.0f) { b->passed = 1; sfx_fx(SMP_BIKE_FLYBY, SFX_WHOOSH, 0.6f, 1.0f); }
        if (ahead < -20.0f || fabsf(b->x) > 90.0f) b->live = 0;
    }

    /* enemy walkers striding in: the trail's main enemy */
    walk_t -= dt;
    if (walk_t <= 0 && phase == PH_TRAIL && pz < length - 90.0f) {
        unsigned ws = rng_seed(0x9C00u + (unsigned)walk_n);
        walk_t = fmaxf(3.0f, 5.0f + prnd(&ws) * 2.5f - 0.5f * (rk - 1.0f) - 0.6f * W.alarm);
        /* far off at most two at once (owner 2026-12-18: too many back
         * there); the near ones come from the sides */
        int far = 0;
        for (int i = 0; i < MAX_WK; i++) far += wk[i].live && wk[i].z - pz > 90.0f;
        if (far < 2) {
            float sd = prnd(&ws) < 0.5f ? -1.0f : 1.0f;
            spawn_walker(sd * (TRAIL + 4.0f + prnd(&ws) * 10.0f), pz + 150.0f);
        }
    }
    if (phase == PH_TRAIL && pz + SIDE_AHEAD >= side_lane_z(side_k)) {
        float lz = side_lane_z(side_k);
        if (lz < length - 60.0f && lz < bunker_z() - 40.0f) {
            unsigned ls = rng_seed(0x9D80u + (unsigned)side_k);
            spawn_walker(side_lane_s(side_k) * (SIDE_X + prnd(&ls) * 3.0f), lz);
        }
        side_k++;
    }
    for (int i = 0; i < MAX_WK; i++) {
        walker *w = &wk[i];
        if (!w->live) continue;
        if (w->hit_t > 0) w->hit_t -= dt;
        float ahead = w->z - pz;
        /* it walks (ESB): on the trail toward us and across it, at the bunker
         * to and fro before it at range; its body turned along its stride, only
         * to fire does it stop and turn its head on us (the gun port is in its
         * face: a walker seen from the side cannot be hit there) */
        int aiming = w->fire_t < 0.9f && ahead > 18.0f && ahead < 200.0f;
        float heading = phase == PH_TRAIL ? atan2f(w->dir, -0.75f)
                      : atan2f(w->dir, ahead > 30.0f ? -0.25f : 0.25f);
        float want = aiming || phase == PH_BLOW ? atan2f(px - w->x, pz - w->z) : heading;
        float dy = remainderf(want - w->yaw, 6.2831853f), turn = 1.6f * dt;
        float dyaw = dy > turn ? turn : dy < -turn ? -turn : dy;
        w->yaw += dyaw;
        float v = aiming || phase == PH_BLOW ? 0.0f : w->pace;
        w->x += sinf(w->yaw) * v * dt;
        w->z += cosf(w->yaw) * v * dt;
        float reach = phase == PH_TRAIL ? TRAIL + 5.0f + 3.0f * (float)(i % 3) : 30.0f + 6.0f * (float)(i % 3);
        if ((w->x - (phase == PH_TRAIL ? px : 0.0f)) * w->dir > reach) w->dir = -w->dir;   /* past: back again */
        w->ph += walk_phase(v, dyaw, dt);
        int st = (int)(w->ph / 3.14159f);
        if (st != w->step) {                    /* footfall, louder as it nears */
            w->step = st;
            float near = 1.0f - hypotf(w->x, ahead) / 120.0f;
            if (near > 0.08f) sfx_fx(SMP_ATST_STEP_EXT, -1, 0.75f * near, 1.0f);
        }
        w->fire_t -= dt;
        if (w->fire_t <= 0 && ahead > 14.0f && ahead < 200.0f) {
            fb_spawn(v3(w->x, 6.6f, w->z), fmaxf(1.0f, 1.6f - 0.1f * (rk - 1.0f)), 2.0f, SMP_ATST_GUN);
            /* fewer walkers at once now, each fires more; keener by the wave
             * (owner 2026-12-18: the difficulty in more shots) */
            w->fire_t = fmaxf(1.3f, 3.6f + crnd() * 1.6f - 0.45f * (rk - 1.0f));
        }
        if (ahead < -8.0f) w->live = 0;
    }

    /* stormtroopers: squads along the trail, waves out of the bunker */
    if (phase == PH_TRAIL) {
        squad_t -= dt;
        if (squad_t <= 0) {
            unsigned qs = rng_seed(0x9E00u + (unsigned)squad_n);
            spawn_squad();
            squad_t = fmaxf(2.5f, 4.1f + prnd(&qs) * 2.0f - 0.4f * (rk - 1.0f) - 0.5f * W.alarm);
        }
    } else if (phase == PH_BUNKER) {
        int foes = 0;
        for (int i = 0; i < MAX_ST; i++) foes += st[i].live;
        for (int i = 0; i < MAX_WK; i++) foes += 2 * wk[i].live;
        wave_t -= dt;
        if (wave_t <= 0 || (foes <= 1 && wave_t < 4.0f)) {
            bunker_wave();
            wave_t = fmaxf(4.5f, 7.0f - 0.5f * (rk - 1.0f) - 0.5f * W.alarm);
        }
    }
    for (int i = 0; i < MAX_ST; i++) {
        trooper *t = &st[i];
        if (!t->live) continue;
        t->t += dt;
        t->mv = 0;
        if (t->hit_t > 0) t->hit_t -= dt;
        if (t->flare_t > 0) t->flare_t -= dt;
        if (!t->set) {                      /* running to its place */
            float dx = t->tx - t->x, dz = t->tz - t->z, d = hypotf(dx, dz);
            float v = 5.5f * dt;
            if (d <= v) { t->x = t->tx; t->z = t->tz; t->set = 1; }
            else { t->x += dx / d * v; t->z += dz / d * v; }
        } else if (phase != PH_BLOW) {
            float ahead = t->z - pz;
            t->fire_t -= dt;
            if (t->cover) {                 /* behind its trunk: out to fire, and now and then to look */
                if (t->hold > 0) t->hold -= dt;
                int look = fmodf(t->t, 4.0f) < 0.9f;
                float want = (t->fire_t < 0.8f || t->hold > 0 || look) ? 1.0f : 0.0f;
                /* it runs out and back (owner 2026-12-15: it slid as on a rail):
                 * a little slower, eased at both ends; mv: how it moves now (-1..1) */
                float st_ = 2.4f * dt * (0.35f + 0.65f * sinf(3.14159f * fminf(1.0f, fmaxf(0.0f, t->out))));
                float d_ = want - t->out > st_ ? st_ : want - t->out < -st_ ? -st_ : want - t->out;
                t->out += d_;
                t->mv = dt > 0 ? d_ / (2.4f * dt) : 0.0f;
                t->x = t->hx + t->ox * t->out;
                t->z = t->hz + t->oz * t->out;
                if (t->fire_t <= 0 && t->out < 0.95f) t->fire_t = 0;   /* waits till it is out */
            }
            if (t->fire_t <= 0 && ahead > 14.0f && ahead < 125.0f && (!t->cover || t->out >= 0.95f)) {
                float rot[9];
                rot_matrix(rot, atan2f(px - t->x, pz - t->z), 0.0f, 0.0f);
                float gy = t->kind == 1 ? 0.94f : t->kind == 2 ? 1.55f : 1.22f;
                float gz = t->kind == 1 ? 2.04f : t->kind == 2 ? 0.60f : 1.16f;
                vec3 m = vadd(v3(t->x, 0, t->z), rot_apply(rot, v3(0, gy * 1.32f, gz * 1.32f)));
                if (t->kind == 0) {         /* a rifle: a bolt that cannot hurt us */
                    for (int k = 0; k < MAX_BL; k++) {
                        if (bl[k].live) continue;
                        vec3 aim = vadd(W.cam.pos, v3(crnd() * 5.0f - 2.5f, crnd() * 3.0f - 1.5f, speed * 0.9f));
                        bl[k].live = 1;
                        bl[k].p = m;
                        bl[k].v = vscale(vnorm(vsub(aim, m)), 70.0f);
                        bl[k].t = 0;
                        sfx_fx(SMP_STORM_FIRE, -1, 0.30f, 1.15f + 0.1f * fxrnd());
                        break;
                    }
                } else
                    fb_spawn(m, fmaxf(1.1f, 1.65f - 0.1f * (rk - 1.0f)), 3.2f, SMP_STORM_FIRE);
                t->flare_t = 0.12f;
                t->hold = 0.6f;
                /* the rifles less often (they were the most of it: overwhelming) */
                t->fire_t = (t->kind == 1 ? 8.0f : t->kind == 2 ? 9.0f : 13.0f) + crnd() * 3.0f - 0.35f * rk;
                if (t->fire_t < 3.5f) t->fire_t = 3.5f;
            }
        }
        if (t->z < pz - 4.0f) t->live = 0;
    }

    for (int i = 0; i < MAX_BL; i++) {     /* the rifle bolts: they ping off the armour */
        bolt *b = &bl[i];
        if (!b->live) continue;
        b->t += dt;
        b->p = vadd(b->p, vscale(b->v, dt));
        if (b->p.z < W.cam.pos.z + 2.0f) {
            b->live = 0;
            if (fabsf(b->p.x - W.cam.pos.x) < 3.5f && fabsf(b->p.y - W.cam.pos.y) < 3.0f) {
                boom_spawn_lite(v3(b->p.x, b->p.y, W.cam.pos.z + 2.6f), 0.10f, 255, 200, 120, 2);
                sfx_fx(SMP_SPARK_HIT, -1, 0.22f, 1.4f + 0.2f * fxrnd());
            }
        } else if (b->t > 3.0f) b->live = 0;
    }

    for (int i = 0; i < NGEN; i++) if (gen[i].hit_t > 0) gen[i].hit_t -= dt;

    /* all three down: the bunker goes up, the Ewoks cheer */
    if (phase == PH_BLOW) {
        blow_t += dt;
        vec3 b = v3(0.0f, 3.0f, bunker_z());
        static const float AT[5] = { 0.0f, 0.45f, 0.9f, 1.4f, 2.0f };
        while (blow_step < 5 && blow_t >= AT[blow_step]) {
            int k = blow_step++;
            vec3 p = vadd(b, v3(fxsrnd() * 8.0f, fxrnd() * 4.0f, fxsrnd() * 4.0f));
            boom_spawn(p, k == 0 ? 16.0f : 9.0f + 3.0f * fxrnd(), 255, 200 - 25 * k, 90, 26);
            shock_spawn(p, k == 0 ? 30.0f : 14.0f, 255, 220, 120);
            sfx_fx(k == 0 ? SMP_BUNKER_EXPL : SMP_LARGE_EXPL, SFX_BOOM_L, 1.0f, 0.7f + 0.1f * k);
            W.shake += k == 0 ? 2.5f : 1.0f;
        }
        if (blow_t > 1.0f && blow_t - dt <= 1.0f)       /* troops caught in it */
            for (int i = 0; i < MAX_ST; i++)
                if (st[i].live && st[i].z > bunker_z() - 30.0f) {
                    st[i].live = 0;
                    boom_spawn(v3(st[i].x, 1.0f, st[i].z), 1.4f, 255, 150, 60, 6);
                }
        /* (Ackbar's "the shield is down!" comes in the Death Star's approach) */
        if (blow_t > 2.3f && blow_t - dt <= 2.3f) sfx_fx(SMP_EWOK_CHEER, -1, 0.8f, 1.0f);   /* the Ewoks cheer */
        if (blow_t > 4.2f) return 1;
    }
    return 0;
}

/* the bunker's countdown box hides the scene behind it, and only there (owner
 * 2026-12-09: the whole band over the screen's width went black; it was cut
 * off at 2870 while the countdown ran) (main.c's HUD_BOTTOM is 3540) */
/* the countdown's box (w_draw): right under the shield gauge (owner
 * 2026-12-15: up against it, the texts under it; a touch smaller than the
 * day before's 1980 x 760): 1700 x 640; bk_place each frame */
#define BK_W     850.0f
#define BK_H     640.0f
static float bk_y0 = 2710.0f, bk_y1 = 3350.0f;
#define BK_X0    (SCR_CX - BK_W - 30.0f)  /* its occluder: the box and 30 more */
#define BK_X1    (SCR_CX + BK_W + 30.0f)
#define BK_Y0    (bk_y0 - 30.0f)
#define BK_Y1    (bk_y1 + 30.0f)
static void bk_place(void)
{
    bk_y1 = gauge_under(BK_W);
    bk_y0 = bk_y1 - BK_H;
    jedi_y = bk_y0 - 130.0f;            /* the JEDI line and the alerts under it */
    alert_y = jedi_y - 300.0f;
}
#define HUD_BOT  3540.0f

static void w_draw(vp_dvg *d)
{
    float scene_top = HUD_BOT;
    v3d_clip_top(scene_top);
    v3d_begin(d, &W.cam);
    if (phase == PH_BUNKER) {
        float xs[4] = { BK_X0, BK_X1, BK_X1, BK_X0 }, ys[4] = { BK_Y0, BK_Y0, BK_Y1, BK_Y1 };
        v3d_occlude_screen(xs, ys, 4, 1000.0f);
    }
    float hx0, hy0, hx1, hy1;
    if (cam_project(&W.cam, v3(-4000, 0, pz + 3000), &hx0, &hy0, NULL) &&
        cam_project(&W.cam, v3(4000, 0, pz + 3000), &hx1, &hy1, NULL)) {
        v3d_line_screen(hx0, hy0, hx1, hy1, 0.0002f, 30, 110, 30, 1.0f);
    }
    ground_dots_ex(d, &W.cam, 0.0f, pz, 11.0f, 42.0f, 130.0f, 110, 170, 70, 1);  /* strewn like stars (user); step 7 till 2026-12-15 (beam budget) */
    /* (owner 2026-12-15, the beam budget: each side whole, the left one out
     * and the right one back, instead of left, right by turns for every few
     * metres: the beam crossed the screen each time; the same things drawn) */
    /* the trail's edges */
    v3d_color(70, 100, 40);
    float tz0 = (W.view_mode == VIEW_EXTERNAL) ? (pz - 18.0f) : pz;
    float ez0 = floorf(tz0 / 9.0f) * 9.0f;     /* a mark every 9 m (6 till 2026-12-15, the beam) */
    int ne = (int)ceilf((pz + 150.0f - ez0) / 9.0f);
    for (int k = 0; k < ne; k++) {
        float z = ez0 + 9.0f * k;
        v3d_line(v3(-TRAIL, 0, z), v3(-TRAIL + 0.6f, 0, z + 2.5f));
    }
    for (int k = ne - 1; k >= 0; k--) {
        float z = ez0 + 9.0f * k;
        v3d_line(v3(TRAIL, 0, z), v3(TRAIL - 0.6f, 0, z + 2.5f));
    }
    for (int s = -1; s <= 1; s += 2)
        for (int i = 0; i < MAX_TR; i++) {
            tree *t = &tr[(s < 0) ? i : MAX_TR - 1 - i];
            if (!t->live || (t->x < 0.0f) != (s < 0)) continue;
            draw_tree(t->x, t->z, t->r, t->h, 0);
        }
    /* undergrowth: bushes among the trees, and beyond them a solid hedge on both
     * sides that closes the forest off (user); fixed by where they stand */
    float bz0 = floorf(tz0 / 5.0f) * 5.0f;
    int nb = (int)ceilf((pz + 115.0f - bz0) / 5.0f);
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < nb; k++) {
            float z = bz0 + 5.0f * (s < 0 ? k : nb - 1 - k);
            unsigned zi = (unsigned)(int)(z / 5.0f);
            unsigned bs = rng_seed(0x7700u + zi * 2u + (s > 0));
            float edge = in_clearing(s * 50.0f, z) ? 93.0f : 52.0f;
            draw_bush(s * (edge + prnd(&bs) * 4.0f), z, 2.4f + prnd(&bs) * 1.6f, 0.0f, z - 1000.0f, 1);
            if (z - pz < 70.0f && prnd(&bs) < 0.30f) {    /* 0.5 till 2026-12-15 (beam budget) */
                float x = s * (TRAIL + 3.0f + prnd(&bs) * 38.0f);
                if (!in_clearing(x, z)) draw_bush(x, z, 0.8f + prnd(&bs) * 1.0f, 0.0f, z - 1000.0f, 0);
            }
        }
    draw_obstacles();
    /* the bunker and its shield generators, once in sight */
    if (bunker_z() - pz < VIEW_FAR + 40.0f) {
        if (phase == PH_BLOW && blow_t > 0.3f) draw_bunker_ruin(v3(0, 0, bunker_z()), W.time);
        else draw_endor_bunker(v3(0, 0, bunker_z()), 0.0f);
        for (int i = 0; i < NGEN; i++) {
            shieldgen *g = &gen[i];
            if (g->dead) continue;
            draw_shield_gen(v3(g->x, 0, g->z), W.time + i * 0.37f, g->hit_t > 0,
                            1.0f - (float)g->hp / (float)g->hp0);
        }
    }
    for (int i = 0; i < MAX_WK; i++) {
        walker *w = &wk[i];
        if (!w->live) continue;
        int flash = (w->fire_t < 0.6f) ? ((((int)(W.time * 12)) & 1) ? 2 : 1) : 1;
        draw_walker(v3(w->x, 0, w->z), w->yaw, w->ph, 1.0f, w->hit_t > 0, flash);
    }
    for (int i = 0; i < MAX_ST; i++) {
        trooper *t = &st[i];
        if (!t->live || t->z - pz > 200.0f) continue;
        float face = atan2f(-t->x, pz - t->z);    /* a flat figure: always turned to the player */
        float head = atan2f(t->tx - t->x, t->tz - t->z), run = t->set ? 0.0f : 1.0f;
        if (t->set && t->cover && fabsf(t->mv) > 0.05f) {   /* out from its trunk or back: running */
            float sg = t->mv > 0 ? 1.0f : -1.0f;
            head = atan2f(t->ox * sg, t->oz * sg);
            run = fminf(1.0f, fabsf(t->mv) * 1.6f);
        }
        draw_trooper(v3(t->x, 0, t->z), face, head, (t->set || t->kind == 2 ? t->kind : 0), run,
                     t->t, t->flare_t > 0, t->hit_t > 0);
    }
    for (int i = 0; i < MAX_BK; i++) {
        bike *b = &bk[i];
        if (!b->live) continue;
        float yw = atan2f(b->vx, b->vz);
        draw_enemy_bike(v3(b->x, 1.2f, b->z), yw, 0.0f, 0.0f, 1.0f);
    }
    v3d_color(255, 60, 40);                 /* the rifle bolts */
    for (int i = 0; i < MAX_BL; i++)
        if (bl[i].live) v3d_line(bl[i].p, vsub(bl[i].p, vscale(vnorm(bl[i].v), 1.8f)));
    boom_draw();
    fb_draw();

    /* Captured AT-ST view: ORIGINAL frame, COCKPIT (ROTJ twin-slit interior), or EXTERIOR (3D Walker)! */
    W.cab_sill = 0.0f;
    if (W.view_mode == VIEW_EXTERNAL) {
        draw_walker(v3(px, 0.0f, pz), yaw, ph, 1.0f, W.hit_flash > 0.18f, 1);
        v3d_flush();
        v3d_clip_top(HUD_BOT);
    } else if (W.view_mode == VIEW_COCKPIT) {
        v3d_clip_top(HUD_BOT);              /* the cab whole, the scene (at the flush) cut */
        float cab_bob = 22.0f * fabsf(sinf(ph)) - W.aimy * 45.0f;
        W.cab_sill = 860.0f + cab_bob;      /* models.c: the window's sill at 860 + bob */
        draw_walker_cockpit_interior(d, W.shake * 20.0f - W.aimx * 65.0f, cab_bob,
                                     W.aimx, W.aimy, W.time);
        v3d_clip_top(scene_top);
        v3d_flush();
        v3d_clip_top(HUD_BOT);
    } else {
        /* Solid foreground occluder for the captured AT-ST viewport armor frame */
        float s = W.shake * 20.0f;
        float bl_x[4] = { 0, 4095, 3425 + s, 670 + s }, bl_y[4] = { 0, 0, 640, 640 };
        v3d_occlude_screen(bl_x, bl_y, 4, 500.0f);
        v3d_flush();
        v3d_clip_top(HUD_BOT);

        /* Captured AT-ST cab dual-brow armored viewport frame & chin gun console */
        color2(d, 165, 175, 190, 1.0f);
        float fx[8] = { 210, 620, 1860, 2048, 2236, 3475, 3885, 3425 };
        float fy[8] = { 2320, 3580, 3580, 3320, 3580, 3580, 2320, 640 };
        for (int i = 0; i < 7; i++) line2(d, fx[i] + s, fy[i], fx[i + 1] + s, fy[i + 1]);
        line2(d, 3425 + s, 640, 670 + s, 640);
        line2(d, 670 + s, 640, 210 + s, 2320);
        /* armored brow divider strut */
        line2(d, 2048 + s, 3320, 2048 + s, 3640);
        /* lower console & twin chin blaster housing */
        color2(d, 75, 110, 255, 0.9f);
        line2(d, 670 + s, 640, 880 + s, 0);
        line2(d, 3425 + s, 640, 3215 + s, 0);
        line2(d, 1300 + s, 640, 1450 + s, 380);
        line2(d, 1450 + s, 380, 2645 + s, 380);
        line2(d, 2645 + s, 380, 2795 + s, 640);
        color2(d, 255, 65, 45, 0.9f);
        line2(d, 1780 + s, 380, 1820 + s, 450);
        line2(d, 2316 + s, 380, 2276 + s, 450);
    }

    /* the bunker's countdown in its own clear box (the scene hidden behind it):
     * a box with the seconds big, a bar running out under them; white-blue
     * (no forest line has that color), red and the box blinking in the last
     * five seconds; the number itself never blinks (owner, 2026-12-06: the old
     * one over the trees was hard to read) */
    if (phase == PH_BUNKER) {
        float left = fmaxf(0.0f, bunker_t), full = bunker_time();
        int warn = left <= 5.0f, blink = warn && (((int)(left * 4.0f)) & 1);
        int r = warn ? 255 : 190, g = warn ? 60 : 225, b = warn ? 45 : 255;
        /* (owner 2026-12-08: no text on a line: number, bar, words and box
         * each 35-45 units apart) */
        /* (owner 2026-12-15: "much bigger", then a touch smaller: BK_W, BK_H;
         * up in the HUD band, under the shield gauge: bk_place) */
        v3d_clip_top(SCR_MAX);
        const float x0 = SCR_CX - BK_W, x1 = SCR_CX + BK_W, y0 = bk_y0, y1 = bk_y1;
        color2(d, r, g, b, blink ? 0.35f : 1.0f);
        line2(d, x0, y0, x1, y0); line2(d, x1, y0, x1, y1);
        line2(d, x1, y1, x0, y1); line2(d, x0, y1, x0, y0);
        float bx = x0 + 40.0f + (x1 - x0 - 80.0f) * left / full;       /* the bar, running out */
        color2(d, r, g, b, 1.0f);
        for (int k = 0; k < 3; k++) line2(d, x0 + 40.0f, y0 + 140.0f + 9.0f * k, bx, y0 + 140.0f + 9.0f * k);
        char buf[16];
        snprintf(buf, sizeof buf, "%d", (int)ceilf(left));
        vp_text_font(VP_FONT_ASTEROIDS);
        color_flash(d, W.time, 1.0f);           /* 1983 COUNTDOWN: VJMFL (owner 2026-12-13) */
        vp_text(d, buf, SCR_CX, y0 + 210.0f, 300.0f, VP_TEXT_CENTER);
        vp_text_fit(d, "SECONDS TO BLOW THE BUNKER", SCR_CX, y0 + 40.0f, 62.0f, x1 - x0 - 80.0f, VP_TEXT_CENTER);
        /* a walker out of sight to a side: a red arrow blinks beside the box,
         * pointing that way (owner 2026-12-15: they come out of the trees
         * where one cannot see them) */
        int side_l = 0, side_r = 0;
        for (int i = 0; i < MAX_WK; i++) {
            const walker *w = &wk[i];
            if (!w->live) continue;
            float x, y, z;
            if (cam_project(&W.cam, v3(w->x, 5.0f, w->z), &x, &y, &z) && z > 1.0f) {
                if (x < 560.0f) side_l = 1;
                else if (x > 3540.0f) side_r = 1;
            } else if (w->x < px) side_l = 1;
            else side_r = 1;
        }
        if ((side_l || side_r) && (((int)(W.time * 5.0f)) & 1) == 0) {
            float ym = y0 + 0.68f * (y1 - y0), ah = 120.0f, al = 230.0f, gap = 70.0f;   /* clear of the window frame */
            color2(d, 255, 60, 45, 1.0f);
            if (side_l) {
                float tip = x0 - gap - al, bk = x0 - gap - al * 0.45f;
                line2(d, x0 - gap, ym, bk, ym);
                line2(d, bk, ym + ah, tip, ym); line2(d, tip, ym, bk, ym - ah); line2(d, bk, ym - ah, bk, ym + ah);
            }
            if (side_r) {
                float tip = x1 + gap + al, bk = x1 + gap + al * 0.45f;
                line2(d, x1 + gap, ym, bk, ym);
                line2(d, bk, ym + ah, tip, ym); line2(d, tip, ym, bk, ym - ah); line2(d, bk, ym - ah, bk, ym + ah);
            }
        }
        v3d_clip_top(HUD_BOT);
    }
}

static int hit_gen(shieldgen *g);

/* The nearest trunk on the way of a shot at (sx, sy): its z, or 1e9. Nothing
 * behind it can be hit: no shooting through the trees. */
static float trunk_block(float sx, float sy, vec3 *hit)
{
    float best = 1e9f;
    for (int i = 0; i < MAX_TR; i++) {
        tree *t = &tr[i];
        float up;
        if (!t->live || t->z < pz + 1.0f || t->z >= best) continue;
        if (!trunk_covers(t->x, t->z, t->r, t->h, sx, sy, &up)) continue;
        best = t->z;
        if (hit) *hit = v3(t->x, up * t->h, t->z - t->r);
    }
    return best;
}

static int w_shoot(float sx, float sy)
{
    vec3 bark = v3(0, 0, 0);
    float blk = trunk_block(sx, sy, &bark);
    if (blk < 1e8f && !in_range(bark.x, bark.z)) blk = 1e9f;   /* the shot fades out before that trunk */
    /* the generator's mast and dish stand high over the troopers' heads: a shot
     * there hits the tower, not a trooper far behind on the screen */
    if (phase == PH_BUNKER)
        for (int i = 0; i < NGEN; i++)
            if (!gen[i].dead && gen[i].z < blk && in_range(gen[i].x, gen[i].z) && screen_hit(v3(gen[i].x, 12.5f, gen[i].z), 3.2f, sx, sy, 10))
                return hit_gen(&gen[i]);
    for (int i = 0; i < MAX_BK; i++) {
        bike *b = &bk[i];
        if (!b->live || b->z < pz + 3 || b->z > blk || !in_range(b->x, b->z)) continue;
        if (screen_hit(v3(b->x, 1.6f, b->z), 1.9f, sx, sy, 30)) {
            b->live = 0;
            jedi_count();
            score_pop_spawn(v3(b->x, 2.0f, b->z), add_score_star(25));
            shatter_begin();                            /* ESB: it falls apart into its lines */
            draw_enemy_bike(v3(b->x, 1.2f, b->z), atan2f(b->vx, b->vz), 0.0f, 0.0f, 1.0f);
            shatter_end(v3(b->x, 1.4f, b->z));
            boom_spawn_lite(v3(b->x, 1.4f, b->z), 1.8f, 255, 80, 40, 4);   /* the pieces are its own lines now */
            sfx_fx(SMP_BIKE_CRASH, SFX_BOOM_S, 0.8f, 1.0f);
            if (fxrnd() < 0.2f) sfx_fx(SMP_WILHELM, -1, 0.8f, 1.0f);   /* the scout trooper's fall */
            else sfx_say(SMP_CHEWIE_GROWL, 1.0f, 0.4f, 3.0f);
            return 1;
        }
    }
    /* mines on the trail (fallen trees can't be shot away: step round them) */
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->kind != 1 || o->z < pz + 3 || o->z > blk || !in_range(o->x0, o->z)) continue;
        int hit = screen_hit(v3(o->x0, 0.3f, o->z), 0.9f, sx, sy, 30);
        if (!hit) continue;
        o->hit_t = 0.12f;
        if (--o->hp <= 0) {
            int pts = o->kind == 1 ? 7 : 3;   /* ESB's 7; 1983's FIREBALL 33 on ESB's scale */
            add_score(pts);
            score_pop_spawn(v3(0.5f * (o->x0 + o->x1), 1.6f, o->z), pts);
            obst_blow(o);
            sfx_say(SMP_CHEWIE_GROWL, 1.0f, 0.5f, 3.0f);
        } else sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.4f, 0.7f);
        return 1;
    }
    /* stormtroopers: one shot each */
    {
        int best = -1;
        float bz = 1e9f;
        for (int i = 0; i < MAX_ST; i++) {
            trooper *t = &st[i];
            if (!t->live || t->z < pz + 3 || t->z > blk || !in_range(t->x, t->z)) continue;
            if (screen_hit(v3(t->x, t->kind == 1 && t->set ? 0.8f : 1.1f, t->z), 1.3f, sx, sy, 26) && t->z < bz) {
                bz = t->z; best = i;
            }
        }
        if (best >= 0) {
            trooper *t = &st[best];
            t->live = 0;
            jedi_count();
            score_pop_spawn(v3(t->x, 2.4f, t->z), add_score_star(25));
            shatter_begin();
            draw_trooper(v3(t->x, 0, t->z), atan2f(-t->x, pz - t->z), atan2f(t->tx - t->x, t->tz - t->z), (t->set || t->kind == 2 ? t->kind : 0), t->set ? 0.0f : 1.0f, t->t, 0, 0);
            shatter_end(v3(t->x, 1.0f, t->z));
            boom_spawn_lite(v3(t->x, 1.0f, t->z), t->kind == 1 ? 2.0f : 1.2f, 255, 120, 60, t->kind == 1 ? 4 : 3);
            sfx_fx(t->kind == 1 ? SMP_TURRET_EXPL : SMP_FLAK, SFX_BOOM_S, 0.7f, 1.0f);
            if (fxrnd() < 0.25f) sfx_fx(SMP_WILHELM, -1, 0.8f, 1.0f);
            else if (fxrnd() < 0.5f) sfx_say(SMP_EWOK_WHOOP, 1.0f, 0.2f, 5.0f);
            else sfx_say(SMP_CHEWIE_GROWL, 1.0f, 0.3f, 3.0f);
            return 1;
        }
    }
    /* walkers: the red gun port takes one shot only up close (within 40 m),
     * from there 2 more the farther it stands, ten at most; the body its hp and
     * up to 8 more far off (owner 2026-12-16: far ones were too easy) */
    for (int i = 0; i < MAX_WK; i++) {
        walker *w = &wk[i];
        if (!w->live || w->z > blk || !in_range(w->x, w->z)) continue;
        int in_port = walker_port_hit(walker_port(w), v3(w->x, 0, w->z), w->yaw, sx, sy, 1.0f);
        if (in_port || screen_hit_true(v3(w->x, 6.8f, w->z), 2.6f, sx, sy, 30.0f) ||
            screen_hit_true(v3(w->x, 3.0f, w->z), 1.6f, sx, sy, 20.0f)) {
            w->hit_t = 0.12f;
            float dist = hypotf(w->x - px, w->z - pz);
            int need = dist < 40.0f ? 1 : 2 + (int)((dist - 40.0f) * 8.0f / (VIEW_FAR - 40.0f));
            int body = w->hp + (int)(dist * 8.0f / VIEW_FAR);
            int down = in_port && ++w->pt >= (need < 10 ? need : 10);
            if (++w->dmg >= body) down = 1;
            if (down) {
                w->live = 0;
                jedi_count();
                score_pop_spawn(v3(w->x, 7.2f, w->z), add_score_star(50));
                shatter_begin();
                draw_walker(v3(w->x, 0, w->z), w->yaw, w->ph, 1.0f, 0, 1);
                shatter_end(v3(w->x, 4.0f, w->z));
                boom_spawn(v3(w->x, 6.5f, w->z), 3.5f, 255, 200, 60, 8);
                sfx_fx(SMP_ATST_FALL, SFX_BOOM_L, 0.9f, 1.0f);
                sfx_fx(SMP_FIGHTER_EXPL, -1, 0.6f, 1.0f);
                if (fxrnd() < 0.35f) sfx_say(SMP_EWOK_LAUGH, 1.0f, 1.0f, 3.0f);   /* now and then (owner 2026-12-15) */
                else sfx_say(SMP_CHEWIE_ROAR, 1.0f, 0.7f, 3.0f);
            } else sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.4f, 0.6f);
            return 1;
        }
    }
    /* the shield generator towers */
    if (phase == PH_BUNKER) {
        for (int i = 0; i < NGEN; i++) {
            shieldgen *g = &gen[i];
            if (g->dead || g->z > blk || !in_range(g->x, g->z)) continue;
            if (!screen_hit(v3(g->x, 5.0f, g->z), 2.6f, sx, sy, 10)) continue;
            return hit_gen(g);
        }
    }
    /* the shot ends in a tree: splinters fly */
    if (blk < 1e8f) {
        boom_spawn(bark, 0.8f, 255, 170, 80, 4);
        sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.25f, 0.8f);
        return 1;
    }
    return 0;
}

static int hit_gen(shieldgen *g)
{
    g->hit_t = 0.12f;
    add_score(5);                           /* 1983's PANEL 50 on ESB's scale */
    if (--g->hp <= 0) {
        g->dead = 1;
        gens_left--;
        add_score(75);                      /* ESB: AT-AT 75 */
        shock_spawn(v3(g->x, 11.0f, g->z), 12.0f, 90, 220, 255);
        boom_spawn(v3(g->x, 8.0f, g->z), 8.0f, 160, 200, 255, 30);
        sfx_fx(SMP_REACTOR_EXPL, SFX_BOOM_L, 0.9f, 0.8f);
        if (gens_left > 0) {
            sfx_say(SMP_CHEWIE_ROAR, 1.0f, 1.0f, 3.0f);
            char msg[48];
            snprintf(msg, sizeof msg, "SHIELD GENERATOR DOWN - %d LEFT", gens_left);
            alert_show(msg, 90, 220, 255, 2.4f);
        } else {
            phase = PH_BLOW;            /* the bunker goes with the last */
            blow_t = 0;
            blow_step = 0;
            W.finishing = 1;
            add_score(2500);                    /* ESB: WAVE COMPLETED 2,500 */
            int tb = TIME_BONUS * (int)ceilf(fmaxf(0.0f, bunker_t));
            add_score(tb);
            char msg[64];
            snprintf(msg, sizeof msg, "BUNKER DOWN  TIME BONUS %d", tb);
            alert_show(msg, 255, 235, 50, 3.5f);
        }
    } else sfx_fx(SMP_SPARK_HIT, SFX_FB_DOWN, 0.5f, 0.5f);
    return 1;
}

/* what the sight locks on (and the autopilot shoots): anything within the
 * gun's reach (owner 2026-12-09: the lock still stopped at 90 / 140 / 150 m,
 * so far walkers and troopers seemed out of range) */
static int w_target(float *sx, float *sy)
{
    float x, y, z, bz = 1e9f;
    int found = 0;
    for (int i = 0; i < MAX_BK; i++) {
        if (!bk[i].live || !in_range(bk[i].x, bk[i].z)) continue;
        if (cam_project(&W.cam, v3(bk[i].x, 1.6f, bk[i].z), &x, &y, &z) && z > 12 && z < bz &&
            x > 300 && x < 3795 && y > 700) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    if (found) return 1;
    /* a mine in our way (fallen trees: w_pilot steps round them) */
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->kind != 1 || !in_range(o->x0, o->z)) continue;
        int in_way = o->kind == 0 ? (px > o->x0 - 1.5f && px < o->x1 + 1.5f) : fabsf(px - o->x0) < 2.5f;
        vec3 p = o->kind == 0 ? log_pt(o, fminf(1.0f, fmaxf(0.0f, (px - o->x0) / (o->x1 - o->x0)))) : v3(o->x0, 0.3f, o->z);
        if (in_way && cam_project(&W.cam, p, &x, &y, &z) && z > 8 && z < bz &&
            x > 250 && x < 3850) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    if (found) return 1;
    /* at the bunker, every other two seconds the towers first (with the
     * busier waves the walkers would otherwise keep the autopilot off them) */
    if (phase == PH_BUNKER && (((int)(W.time * 0.5f)) & 1))
        for (int i = 0; i < NGEN; i++) {
            if (gen[i].dead || !in_range(gen[i].x, gen[i].z)) continue;
            if (cam_project(&W.cam, v3(gen[i].x, 6.0f, gen[i].z), &x, &y, &z) && x > 250 && x < 3850) {
                *sx = x; *sy = y; return 1;
            }
        }
    for (int i = 0; i < MAX_WK; i++) {               /* walkers: the gun port */
        if (!wk[i].live || !in_range(wk[i].x, wk[i].z)) continue;
        if (cam_project(&W.cam, walker_port(&wk[i]), &x, &y, &z) && z > 15 && z < bz &&
            x > 250 && x < 3850 && y > 700 && y < 3450) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    if (found) return 1;
    if (phase == PH_BUNKER)                          /* the towers, while nothing walks at us */
        for (int i = 0; i < NGEN; i++) {
            if (gen[i].dead || !in_range(gen[i].x, gen[i].z)) continue;
            if (cam_project(&W.cam, v3(gen[i].x, 6.0f, gen[i].z), &x, &y, &z) && x > 250 && x < 3850) {
                *sx = x; *sy = y; return 1;
            }
        }
    for (int i = 0; i < MAX_ST; i++) {
        if (!st[i].live || !in_range(st[i].x, st[i].z) || (st[i].cover && st[i].out < 0.8f)) continue;
        if (cam_project(&W.cam, v3(st[i].x, 1.1f, st[i].z), &x, &y, &z) && z > 15 && z < bz &&
            x > 250 && x < 3850 && y > 700 && y < 3450) { bz = z; *sx = x; *sy = y; found = 1; }
    }
    return found;
}

/* the autopilot steps round what it could not shoot away in time */
static void w_pilot(float *ax, float *ay)
{
    (void)ay;
    for (int i = 0; i < MAX_OB; i++) {
        obst *o = &ob[i];
        if (!o->live || o->z < pz || o->z > pz + 22.0f) continue;
        if (o->kind == 0) {
            if (px > o->x0 - 1.3f && px < o->x1 + 1.3f)
                *ax = (o->x0 < -TRAIL) ? 1.0f : -1.0f;      /* to the open side */
        } else if (fabsf(px - o->x0) < 1.9f) {
            *ax = px > o->x0 ? 1.0f : -1.0f;
            if (px > TRAIL - 2.5f) *ax = -1.0f;
            if (px < -TRAIL + 2.5f) *ax = 1.0f;
        }
    }
}

static int w_progress(void)
{
    if (phase == PH_BLOW) return 100;
    int p = (int)(pz * 60.0f / length);
    if (p > 60) p = 60;
    return p + (NGEN - gens_left) * 40 / NGEN;
}

/* HUD counter: the way left (in 10 m), then the generators left */
static int w_left(const char **name)
{
    if (phase == PH_TRAIL) { *name = "RANGE"; return (int)((length - pz) / 10.0f) + 1; }
    *name = "GENERATORS";                   /* the bunker's time: big over the view (w_draw) */
    return gens_left;
}

const level_api LV_WALKER = {
    "ENDOR SHIELD BUNKER", "CAPTURED AT-ST WALKER", "DESTROY THE 3 SHIELD GENERATORS",
    "WE NEED TO GET THAT SHIELD DOWN",
    w_start, w_update, w_draw, w_shoot, w_target, w_pilot, w_stop, w_progress, w_left
};
