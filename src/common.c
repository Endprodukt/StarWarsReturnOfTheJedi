/* common.c - fireballs, explosions, shockwaves, floating score popups, stars,
 * scoring: shared by all levels.
 */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

world W;

/* the level's own sequence: set the same at every start of a level and wave
 * (rng_level), so a wave runs the same each time - practice makes perfect.
 * Only what the route and the clock decide may draw from it; what a player's
 * shot can change (an explosion, a voice) draws from fxrnd instead. */
static unsigned rs = 0x2468ACEu, fxs = 0x5EED1983u;
float frnd(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) / 16777216.0f; }
float srnd(void) { return frnd() * 2.0f - 1.0f; }
float fxrnd(void) { fxs = fxs * 1664525u + 1013904223u; return (float)(fxs >> 8) / 16777216.0f; }
float fxsrnd(void) { return fxrnd() * 2.0f - 1.0f; }

unsigned rng_hash(unsigned a, unsigned b)
{
    unsigned h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
    return h ? h : 1u;
}
static unsigned rs_base = 1u, cs = 0x7A11u;
/* the 1983 game's P_RND1 (POKEY): chance only in the details - whether a gun
 * fires on its beat, how a TIE turns, which way a fireball spreads. The waves
 * themselves (who comes, where, the layout) stay fixed. Never reset per wave. */
float crnd(void) { cs = cs * 1664525u + 1013904223u; return (float)(cs >> 8) / 16777216.0f; }
unsigned crnd_u(void) { crnd(); return cs; }
void rng_level(int level, int round) { rs = rs_base = rng_hash(0x1983u + (unsigned)level, (unsigned)round); cs ^= fxs; }
unsigned rng_seed(unsigned k) { return rng_hash(rs_base, k); }

float prnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.0f; }
float psrnd(unsigned *s) { return prnd(s) * 2.0f - 1.0f; }

void add_score(int pts) { W.score += pts; }

#define HIT_GRACE 0.8f     /* s after a hit when the next one does not count */
void player_hit(void)
{
    if (W.finishing || W.dying) return;
    /* 1983 (DO1GAS): no hit counts while the gauge still shows the last one */
    static float last_t = -10.0f;
    if (W.time >= last_t && W.time - last_t < HIT_GRACE) return;
    last_t = W.time;
    /* as in 1983 (DO1GAS): the hit that takes the last shield leaves us flying
     * with SHIELD GONE; only the next one kills (shields -1) */
    W.shields = W.shields > 0 ? W.shields - 1 : -1;
    W.hit_flash = 0.35f;
    W.shake = 1.0f;
    sfx_fx(W.vehicle == VEH_FALCON ? SMP_FALC_HIT : SMP_GROUND_HIT, SFX_HIT, 0.9f, 1.0f);
    if (W.shields == 1 || W.shields == 0) sfx_fx(SMP_ALARM, SFX_ALARM, 0.6f, 1.0f);
    /* now and then a cry from the crew (in the AT-ST Chewie moans, lvl_walker.c) */
    if (W.shields > 0 && W.vehicle != VEH_ATST)
        sfx_say(W.vehicle == VEH_FALCON ? SMP_HIT_FALCON : SMP_HIT_BIKE, 1.0f, 0.4f, 6.0f);
}

int screen_hit(vec3 p, float r, float sx, float sy, float slack)
{
    float px, py;
    float rr = cam_radius(&W.cam, p, r, &px, &py);
    if (rr < 0) return 0;
    if (rr < 70) rr = 70;
    rr += slack;
    float dx = px - sx, dy = py - sy;
    return dx * dx + dy * dy < rr * rr;
}

float wave_pace(int round)
{
    /* softer (owner 2026-12-09: too hard from wave 3; was 1, 1.3, 2, 2.5, 3, 3.8) */
    static const float P[6] = { 1.0f, 1.25f, 1.6f, 2.0f, 2.4f, 2.9f };
    return P[round < 1 ? 0 : round > 6 ? 5 : round - 1];
}

int screen_hit_true(vec3 p, float r, float sx, float sy, float min_r)
{
    float px, py;
    float rr = cam_radius(&W.cam, p, r, &px, &py);
    if (rr < 0) return 0;
    if (rr < min_r) rr = min_r;
    float dx = px - sx, dy = py - sy;
    return dx * dx + dy * dy < rr * rr;
}

/* The window is small and in its face: from far off it is a few points, from
 * the side not there at all (it was hit from afar too easily, owner
 * 2026-12-05; was a circle of at least 45 from any side). at: the walker.
 * grow: the window's reach (1 as it is; the speeder level's a little more). */
int walker_port_hit(vec3 port, vec3 at, float yaw, float sx, float sy, float grow)
{
    float fx = sinf(yaw), fz = cosf(yaw);
    float tx = W.cam.pos.x - at.x, tz = W.cam.pos.z - at.z, tl = sqrtf(tx * tx + tz * tz) + 1e-3f;
    if ((fx * tx + fz * tz) / tl < 0.35f / grow) return 0;
    float qx, qy, qz;
    if (!cam_project(&W.cam, port, &qx, &qy, &qz) || qz <= 1.0f) return 0;
    float r = grow * fmaxf(16.0f, W.cam.focal * 0.42f / qz);
    return (qx - sx) * (qx - sx) + (qy - sy) * (qy - sy) < r * r;
}

/* A tree's trunk, as draw_tree draws it (x +- r at the ground, +- 0.8 r at the
 * top, in the plane z): 1 if the screen point lies on it; *up: how far up
 * the trunk (0..1). A laser stops there. */
int trunk_covers(float x, float z, float r, float h, float sx, float sy, float *up)
{
    float bx, by, bz, tx, ty, tz;
    if (!cam_project(&W.cam, v3(x, 0, z), &bx, &by, &bz)) return 0;
    if (!cam_project(&W.cam, v3(x, h, z), &tx, &ty, &tz)) return 0;
    float dx = tx - bx, dy = ty - by, l2 = dx * dx + dy * dy;
    if (l2 < 1.0f) return 0;
    float u = ((sx - bx) * dx + (sy - by) * dy) / l2;
    if (u < 0.0f || u > 1.0f) return 0;
    float ex = sx - (bx + dx * u), ey = sy - (by + dy * u);
    float hw = W.cam.focal * ASPECT * r * (1.0f - 0.2f * u) / (bz + (tz - bz) * u);
    if (ex * ex + ey * ey > hw * hw) return 0;
    if (up) *up = u;
    return 1;
}

/* ---- fireballs ------------------------------------------------------------ *
 * The enemy shots of Atari's 1983 Star Wars, drawn from its own pictures
 * (fireball_rom.h, extracted from the owner's ROM set): six red jagged rays,
 * swapped every fourth screen; at each tip a fuse in a color that cycles
 * blue..white every screen. Shot by the laser it bursts into five purple
 * fuses that fade where it was; one that strikes glows white on the shields.
 *
 * Two ways to fly. Default: straight at where the camera will be. With
 * W.fb_rel (the space wave, as in 1983, WSGUNS MOVAM): kept relative to the
 * ship (W.ship) and each game frame (16.7 a second) 1/8 nearer, so it comes
 * on fast and slows. As 1983's VWGUN (the port's guns.c vw1gun; owner 2026-12-11:
 * "exactly"): it strikes when its depth before the ship is 0x310 units or less
 * (FB_NEAR83) and it is where the sight can reach, unless shot first; outside
 * the 90 degree view (not the board: the view is wider) it is gone at once, and
 * after 64 game frames (3.8 s); drawn at 1983's scale for its depth (fb_scale83). */

#include "fireball_rom.h"
#include "esb_rom.h"

#define MAX_FB 24
#define FB_VG    4.0f          /* board units per VG unit (full scale +-510 -> 4096) */
#define FB_XS    (303.0f / 255.0f)   /* the 1983 screen: 255 units across, 303 up; its pictures are drawn for that */
#define FB_NEAR83 6.125f       /* m: 0x310 of the space wave's units (128 a meter), in depth */
#define FB_LIFE  3.83f         /* s: 64 game frames */
#define FB_CREEP 2.23f         /* 1/s: 1/8 nearer every 1/16.7 s */
#define FB_FADE  0.9f          /* s: 15 game frames of fading */
#define FB_ESB_LOOK 0          /* 1: every enemy shot drawn as ESB's star shot. 0 since 2026-12-10
                                * (owner: red stars from the TIEs are the wrong shot): ESB's vector
                                * ROM has two shots, the fireball as 1983's (36AA.., VWGUN type bit
                                * 40 clear; hit: sparks, 394E) and the star (39C6.., bit 40 set: the
                                * AT-ATs' STAR SHOT; hit: six stars, 3B3E). Only the walkers fire
                                * the star (fireball.esb); the TIEs and the rest the fireball, whose
                                * purple sparks come when it is shot */

enum { FB_FLY, FB_HURT, FB_GLOW, FB_PAST };   /* FB_PAST: flew by out of the sight's reach; not drawn,
                                               * but its 1983 gun stays taken (VWGUN draws it on until G.TMR runs out) */
typedef struct { int live, dying, rel, esb; vec3 p, v, r; float t, gx, gy; } fireball;   /* esb: an ESB star shot */
static fireball fb[MAX_FB];

void fb_clear(void) { for (int i = 0; i < MAX_FB; i++) fb[i].live = 0; }

void fb_spawn(vec3 p, float t, float spread, int smp)
{
    if (W.finishing) return;
    if (W.fb_max > 0 && fb_live() >= W.fb_max) return;   /* the 1983 game's "guns allowed" */
    for (int i = 0; i < MAX_FB; i++) {
        if (fb[i].live) continue;
        fireball *f = &fb[i];
        memset(f, 0, sizeof *f);
        f->live = 1;
        f->dying = FB_FLY;
        f->esb = smp == SMP_ATST_GUN;       /* the walkers fire The Empire Strikes Back's star shot */
        f->p = p;
        if (W.fb_rel) {
            f->rel = 1;
            f->r = vsub(p, W.ship);
        } else {
            vec3 aim = vadd(W.cam.pos, vscale(W.cam_vel, t));
            /* the spread: fixed by where the shot starts, so a shot from the
             * same place at the same moment always flies the same */
            /* which way it spreads: by chance, as the 1983 fireball's roll */
            aim = vadd(aim, v3((crnd() * 2.0f - 1.0f) * spread, (crnd() * 2.0f - 1.0f) * spread * 0.6f, 0));
            f->v = vscale(vsub(aim, p), 1.0f / t);
        }
        sfx_fx(smp, SFX_ENEMY_FIRE, 0.45f, 0.9f + 0.2f * fxrnd());
        return;
    }
}

/* ESB (R8.1:92B4): while the Jedi Force holds, a shot that comes close
 * explodes on its own and scores: fireball 3, star shot 7 */
static void fb_protect(fireball *f)
{
    f->dying = FB_HURT;
    f->t = 0;
    add_score(f->esb ? 7 : 3);
    W.jedi_saved++;
    sfx_fx(SMP_FLAK, SFX_FB_DOWN, 0.6f, 1.0f);
}

/* a shot kept by the ship: its depth before the ship, and whether it is in the
 * 1983 view (X > 1, |Y| < X, |Z| < X) */
static float fb_depth(const fireball *f) { return vdot(f->r, W.cam.f); }
static int fb_in_view(const fireball *f)
{
    float x = fb_depth(f);
    return x > 1.0f / 128.0f && fabsf(vdot(f->r, W.cam.r)) < x && fabsf(vdot(f->r, W.cam.u)) < x;
}

int in_sight_reach(float sx, float sy)
{
    return fabsf(sx - SCR_CX) <= 1700.0f && fabsf(sy - SCR_CY) <= 1400.0f;
}

void fb_update(float dt)
{
    for (int i = 0; i < MAX_FB; i++) {
        fireball *f = &fb[i];
        if (!f->live) continue;
        f->t += dt;
        if (f->dying == FB_PAST) {          /* creeps on unseen until out of view or its 64 frames are up */
            f->r = vscale(f->r, expf(-FB_CREEP * dt));
            f->p = vadd(W.ship, f->r);
            if (f->t > FB_LIFE || !fb_in_view(f)) f->live = 0;
            continue;
        }
        if (f->dying) {
            if (f->rel) f->p = vadd(W.ship, f->r);       /* stays where it was, by the ship */
            if (f->t > FB_FADE) f->live = 0;
            continue;
        }
        if (f->rel) {
            f->r = vscale(f->r, expf(-FB_CREEP * dt));
            f->p = vadd(W.ship, f->r);
            float sx = -1.0f, sy = -1.0f, z;
            if (!fb_in_view(f) || f->t > FB_LIFE) { f->live = 0; continue; }
            int near = fb_depth(f) <= FB_NEAR83;
            if (!cam_project(&W.cam, f->p, &sx, &sy, &z)) sx = sy = -1.0f;
            /* 1983 (VWGUN): it strikes only where the sight can reach; out
             * there it flies past (owner, 2026-12-05: hit from off the screen) */
            if (near && !in_sight_reach(sx, sy)) { f->dying = FB_PAST; continue; }
            if (near && jedi_protect()) {                  /* ESB's Jedi Force: it explodes */
                fb_protect(f);
                continue;
            }
            if (near) {                                   /* on the shields */
                f->dying = FB_GLOW;
                f->t = 0;
                f->gx = sx;
                f->gy = sy;
                player_hit();
            }
            continue;
        }
        f->p = vadd(f->p, vscale(f->v, dt));
        vec3 v = cam_view(&W.cam, f->p);
        if (v.z < 1.5f) {
            if (fabsf(v.x) < 2.6f && fabsf(v.y) < 2.2f && v.z > -2.0f && jedi_protect()) {
                fb_protect(f);
                continue;
            }
            if (fabsf(v.x) < 2.6f && fabsf(v.y) < 2.2f && v.z > -2.0f) {
                f->live = 0;
                player_hit();
            } else if (v.z < -3.0f) {
                f->live = 0;
            }
        }
        if (f->t > 8.0f) f->live = 0;
    }
}

/* the cycling colors of VTFLS: blue, green, turquoise, red, purple, yellow, white */
static const unsigned char FLS_RGB[7][3] = {
    { 70, 90, 255 }, { 60, 255, 70 }, { 60, 240, 255 }, { 255, 50, 40 },
    { 215, 60, 255 }, { 255, 235, 60 }, { 255, 255, 255 }
};

/* One picture at (cx, cy), s = the AVG scale (1 = full size), w = 1/depth. */
typedef void (*fb_line_fn)(float x0, float y0, float x1, float y1, float w, int r, int g, int b, float k);

static void fb_line_2d(float x0, float y0, float x1, float y1, float w, int r, int g, int b, float k);
static vp_dvg *fb_dvg;

static void fb_fuse_at(fb_line_fn ln, float cx, float cy, float s, float w, int fr, int r, int g, int b, float k)
{
    for (int j = 0; j < fb_fuse_n[fr]; j++) {
        const short *q = fb_fuse[fr][j];
        ln(cx + q[0] * s * FB_XS, cy + q[1] * s, cx + q[2] * s * FB_XS, cy + q[3] * s, w, r, g, b, k);
    }
}

static void fb_shot_at(fb_line_fn ln, float cx, float cy, float s, float w, float t)
{
    int ray = ((int)(t * 10.25f)) & 3;      /* every fourth screen */
    int fuse = ((int)(t * 41.0f)) & 3;      /* every screen */
    const unsigned char *fc = FLS_RGB[((int)(t * 41.0f)) % 7];
    for (int j = 0; j < fb_ray_n[ray]; j++) {
        const short *q = fb_ray[ray][j];
        ln(cx + q[0] * s * FB_XS, cy + q[1] * s, cx + q[2] * s * FB_XS, cy + q[3] * s, w, 255, 50, 40, 1.0f);
    }
    for (int j = 0; j < fb_tip_n[ray]; j++)
        fb_fuse_at(ln, cx + fb_tip[ray][j][0] * s * FB_XS, cy + fb_tip[ray][j][1] * s, s, w,
                   fuse, fc[0], fc[1], fc[2], 1.0f);
}

static void fb_burst_at(fb_line_fn ln, float cx, float cy, float s, float w, float t, int r, int g, int b, float k)
{
    int fr = ((int)(t * 10.25f)) & 3, fuse = ((int)(t * 41.0f)) & 3;
    for (int j = 0; j < fb_burst_n[fr]; j++)
        fb_fuse_at(ln, cx + fb_burst[fr][j][0] * s * FB_XS, cy + fb_burst[fr][j][1] * s, s, w,
                   fuse, r, g, b, k);
}

/* The Empire Strikes Back's star shot: a six-pointed star, four pictures
 * each 15 degrees further clockwise, swapped every second screen (ESB's IRQ,
 * RA.0:EC1C: about 20.5 a second); red in play, as ESB colors it */
static void fb_star_at(fb_line_fn ln, float cx, float cy, float s, float w, float t)
{
    int fr = ((int)(t * 20.5f)) & 3;
    float k = 1.0f;                         /* COLOR 64FF: full */
    for (int j = 0; j < ESB_STAR_MAX; j++) {
        const short *q = esb_star[fr][j];
        ln(cx + q[0] * s * FB_XS, cy + q[1] * s, cx + q[2] * s * FB_XS, cy + q[3] * s, w, 255, 50, 40, k);
    }
}

/* ...bursting: six stars round its place, turning, fading (purple when shot,
 * white on the shields) */
static void fb_star_burst_at(fb_line_fn ln, float cx, float cy, float s, float w, float t, int r, int g, int b, float k)
{
    /* the hexagon every screen, 3BB0 -> 3B8A -> 3B64 -> 3B3E (clockwise), its stars as the shot's */
    int fr = 3 - (((int)(t * 41.0f)) & 3), st = ((int)(t * 20.5f)) & 3;
    for (int i = 0; i < 6; i++) {
        float px = cx + esb_burst[fr][i][0] * s * FB_XS, py = cy + esb_burst[fr][i][1] * s;
        for (int j = 0; j < ESB_STAR_MAX; j++) {
            const short *q = esb_star[st][j];
            ln(px + q[0] * s * FB_XS, py + q[1] * s, px + q[2] * s * FB_XS, py + q[3] * s, w, r, g, b, k);
        }
    }
}

static void fb_line_2d(float x0, float y0, float x1, float y1, float w, int r, int g, int b, float k)
{
    (void)w;
    color2(fb_dvg, r, g, b, k);
    line2(fb_dvg, x0, y0, x1, y1);
}

/* the menu's picture of a shot: r = its radius in board units */
void fb_draw_2d(vp_dvg *d, float cx, float cy, float r, float spin, float t)
{
    (void)spin;
    fb_dvg = d;
    fb_shot_at(fb_line_2d, cx, cy, r / 130.0f, 0, t);
}

/* how large the 1983 game draws a shot at this depth (its bin/lin scale,
 * about 290 game units / distance; 28.8 units a meter) */
static float fb_scale(float z)
{
    float s = 10.07f / (z > 0.5f ? z : 0.5f);
    return s > 1.0f ? 1.0f : s < 0.035f ? 0.035f : s;
}

/* ...and exactly, for the space wave's shots (1983 GN1DRW, the port's guns.c): the
 * depth as the math box gives it (half the world's, 128 units a meter) is doubled
 * until its top bit comes, at most seven times: so many binary steps of scale are
 * left, the next seven bits are the linear scale. Twice the picture at binary 0,
 * linear 0 is our size 1 (the AVG draws at twice the length; the shot that strikes
 * is a fifth of the screen across, as seen in MAME). About 4.5 / meters. */
static float fb_scale83(float z)
{
    int d = (int)(z * 64.0f), bin = 8, lin;
    if (d < 1) d = 1;
    if (d > 0x7f00) d = 0x7f00;
    for (;;) {
        if (--bin == 0) { lin = d >> 8; break; }
        d <<= 1;
        if (d & 0x8000) { lin = (d >> 8) & 0x7f; break; }
    }
    if (lin > 255) lin = 255;
    return 2.0f * (float)(256 - lin) / 256.0f / (float)(1 << bin);
}

void fb_draw(void)
{
    for (int i = 0; i < MAX_FB; i++) {
        fireball *f = &fb[i];
        if (!f->live || f->dying == FB_PAST) continue;
        if (f->dying == FB_GLOW) {
            /* GLOWVW: on our shields, white, growing as it fades */
            float k = 1.0f - f->t / FB_FADE;
            float s = 0.25f * (0.3f + 0.7f * (1.0f - k)) * FB_VG;
            if (f->esb || FB_ESB_LOOK) fb_star_burst_at(v3d_line_screen, f->gx, f->gy, s * 0.6f, 500.0f, W.time, 255, 255, 255, k);
            else        fb_burst_at(v3d_line_screen, f->gx, f->gy, s, 500.0f, W.time, 255, 255, 255, k);
            continue;
        }
        float sx, sy, z;
        if (!cam_project(&W.cam, f->p, &sx, &sy, &z)) continue;
        float s = f->rel ? fb_scale83(fb_depth(f)) : fb_scale(z);
        if (f->dying == FB_HURT) {
            /* half the size, kept between 1/8 and 1/64, purple, fading */
            s = fminf(0.125f, fmaxf(1.0f / 64.0f, s * 0.5f));
            if (f->esb || FB_ESB_LOOK) {
                /* ESB's listing (VWGUN R8.1:9412-944B, a shot with G.TYP 20 "hurt"): the
                 * red star is gone and the six stars in a hexagon (vector ROM 3B3E.., each
                 * a JSRL to the star) stand there in purple, COLOR 65 with Z = timer * 8 + 7:
                 * from half brightness (7F) down to nothing in the 15 frames. No colour
                 * turning: that was a misreading of MAME frames (owner 2026-12-10) */
                float tm = 15.0f * fmaxf(0.0f, 1.0f - f->t / FB_FADE);
                fb_star_burst_at(v3d_line_screen, sx, sy, s * FB_VG, 1.0f / z, W.time, 215, 60, 255,
                                 (tm * 8.0f + 7.0f) / 255.0f);
            }
            else        fb_burst_at(v3d_line_screen, sx, sy, s * FB_VG, 1.0f / z, W.time, 215, 60, 255,
                                    1.0f - f->t / FB_FADE);
            continue;
        }
        /* the danger: full brightness, never hidden behind a ship, and every line
         * drawn twice (a vector beam that passes twice glows brighter) */
        /* ESB's shot in flight (VWGUN R8.1:93F3-940E): COLOR 64FF and one JSRL to the
         * star picture, nothing round it; the ring of six stars belongs to the shot
         * that was hit (above) or strikes the shields (owner 2026-12-10: the ring in
         * flight was wrong; checked in the listing and the vector ROM) */
        for (int pass = 0; pass < 2; pass++) {
            if (f->esb || FB_ESB_LOOK) fb_star_at(v3d_line_screen, sx, sy, s * FB_VG, 500.0f, W.time);
            else        fb_shot_at(v3d_line_screen, sx, sy, s * FB_VG, 500.0f, W.time);
        }
    }
}

/* 1983's proton torpedo (WSGUNS VWPTGN/PTVW): the shot's tip picture (VJGNT,
 * the fuse, swapped every screen), bright turquoise, scaled by its depth as
 * a shot */
void torpedo_draw(vec3 p)
{
    float sx, sy, z;
    if (!cam_project(&W.cam, p, &sx, &sy, &z)) return;
    float s = fminf(0.30f, fb_scale(z) * 2.0f);   /* the fuse alone a third of the shot; not over the whole view just out */
    fb_fuse_at(v3d_line_screen, sx, sy, s * FB_VG, 500.0f, ((int)(W.time * 41.0f)) & 3, 60, 240, 255, 1.0f);
}

int fb_shoot(float sx, float sy)
{
    int best = -1;
    float bz = 1e9f;
    for (int i = 0; i < MAX_FB; i++) {
        if (!fb[i].live || fb[i].dying) continue;
        float z, px, py;
        if (!cam_project(&W.cam, fb[i].p, &px, &py, &z)) continue;
        /* (the space wave's shot is drawn smaller, as 1983: its reach stays about what it was) */
        float rr = fb[i].rel ? 130.0f * FB_VG * fb_scale83(fb_depth(&fb[i])) * 1.7f : 130.0f * FB_VG * fb_scale(z) * 0.9f;
        if (rr < 110) rr = 110;
        float dx = px - sx, dy = py - sy;
        if (dx * dx + dy * dy < rr * rr && z < bz) { bz = z; best = i; }
    }
    if (best < 0) return 0;
    fb[best].dying = FB_HURT;
    fb[best].t = 0;
    add_score(3);                           /* 1983's FIREBALL 33 on ESB's scale */
    score_pop_spawn(fb[best].p, 33);
    sfx_fx(SMP_FLAK, SFX_FB_DOWN, 0.6f, 1.0f);
    return 1;
}

/* the 1983 gun records taken: a shot keeps its gun while it glows on the
 * shields or fades after our hit (15 frames) and while it flies past out of
 * reach (to its 64 frames), not only while it flies at us (GNAHIT, GNHTSG) */
int fb_guns(void)
{
    int n = 0;
    for (int i = 0; i < MAX_FB; i++) n += fb[i].live;
    return n;
}

int fb_live(void)
{
    int n = 0;
    for (int i = 0; i < MAX_FB; i++) n += fb[i].live && !fb[i].dying;
    return n;
}

int fb_under_sight(float sx, float sy)
{
    for (int i = 0; i < MAX_FB; i++) {
        if (!fb[i].live || fb[i].dying) continue;
        float z, px, py;
        if (!cam_project(&W.cam, fb[i].p, &px, &py, &z)) continue;
        /* (the space wave's shot is drawn smaller, as 1983: its reach stays about what it was) */
        float rr = fb[i].rel ? 130.0f * FB_VG * fb_scale83(fb_depth(&fb[i])) * 1.7f : 130.0f * FB_VG * fb_scale(z) * 0.9f;
        if (rr < 110) rr = 110;
        float dx = px - sx, dy = py - sy;
        if (dx * dx + dy * dy < rr * rr) return 1;
    }
    return 0;
}

int fb_threat(float *sx, float *sy)
{
    float bz = 1e9f;
    int found = 0;
    for (int i = 0; i < MAX_FB; i++) {
        if (!fb[i].live || fb[i].dying) continue;
        float z, px, py;
        if (!cam_project(&W.cam, fb[i].p, &px, &py, &z)) continue;
        if (z < 4.0f || px < 0 || px > SCR_MAX || py < 0 || py > SCR_MAX) continue;
        if (z < bz) { bz = z; *sx = px; *sy = py; found = 1; }
    }
    return found;
}

/* ---- explosions & shockwaves ---------------------------------------------- *
 * One boom_spawn is a whole blast: a white core flash, a jagged fireball that
 * glows from white through yellow and orange into the thing's own color,
 * two to four delayed secondary blasts around it, sparks streaking out,
 * tumbling hull plates, and from a middling size on a shockwave ring. */

#define MAX_DEBRIS 360
#define MAX_FLASH  48
#define MAX_SHOCK  10
#define FLASH_LIFE 0.75f
typedef struct { int live, spark; vec3 p, v, axis, axis2; float len, ang, spin, t, life; int r, g, b; } debris;
typedef struct { int live; vec3 p; float size, t, wait, life; unsigned seed; int r, g, b; } flash;
typedef struct { int live; vec3 p; float size, t; int r, g, b; } shock;
static debris db[MAX_DEBRIS];
static flash  fl[MAX_FLASH];
static shock  sh[MAX_SHOCK];

/* ESB's falling apart (seen in MAME): a thing shot down breaks into its own
 * lines, which fly off tumbling in turning colours. shatter_begin, draw the
 * thing as it stood, shatter_end. */
#define MAX_SHARD   160
#define SHARD_EACH  30
#define CAP_MAX     512
typedef struct { int live, col; vec3 m, h, v, axis; float ang, spin, t, life; } shard;
static shard sd_[MAX_SHARD];
static vec3  cap_[CAP_MAX * 2];

void shatter_begin(void)
{
    v3d_camera(&W.cam);
    v3d_capture(cap_, CAP_MAX);
}

void shatter_end(vec3 centre)
{
    int n = v3d_captured();
    v3d_capture(NULL, 0);
    if (n <= 0) return;
    int step = (n + SHARD_EACH - 1) / SHARD_EACH, k = 0;
    for (int i = 0; i < n; i += step) {
        while (k < MAX_SHARD && sd_[k].live) k++;
        if (k >= MAX_SHARD) return;
        shard *s = &sd_[k];
        vec3 a = cap_[i * 2], b = cap_[i * 2 + 1];
        s->live = 1;
        s->m = vscale(vadd(a, b), 0.5f);
        s->h = vscale(vsub(b, a), 0.5f);
        vec3 out = vsub(s->m, centre);
        out.y += 0.3f;
        s->v = vadd(vadd(vscale(vnorm(out), 3.0f + 4.0f * fxrnd()),
                         v3(fxsrnd() * 1.5f, 2.0f + 2.0f * fxrnd(), fxsrnd() * 1.5f)), W.cam_vel);
        s->axis = vnorm(v3(fxsrnd(), fxsrnd(), fxsrnd()));
        s->ang = 0;
        s->spin = fxsrnd() * 9.0f;
        s->t = 0;
        s->life = 0.8f + 0.4f * fxrnd();
        s->col = (int)(fxrnd() * 5.0f);
    }
}

static void shard_update(float dt)
{
    for (int i = 0; i < MAX_SHARD; i++) {
        shard *s = &sd_[i];
        if (!s->live) continue;
        s->t += dt;
        s->v.y -= 6.0f * dt;
        s->m = vadd(s->m, vscale(s->v, dt));
        s->ang += s->spin * dt;
        if (s->t > s->life) s->live = 0;
    }
}

static void shard_draw(void)
{
    static const unsigned char PAL[5][3] = { {255,255,255}, {255,235,50}, {255,60,255}, {255,50,40}, {60,230,255} };
    int c0 = (int)(W.time * 14.0f);
    for (int i = 0; i < MAX_SHARD; i++) {
        shard *s = &sd_[i];
        if (!s->live) continue;
        float u = s->t / s->life, c = cosf(s->ang), sn = sinf(s->ang);
        /* Rodrigues: h turned about axis by ang */
        vec3 h = s->h, ax = s->axis;
        vec3 cr = v3(ax.y * h.z - ax.z * h.y, ax.z * h.x - ax.x * h.z, ax.x * h.y - ax.y * h.x);
        vec3 hr = vadd(vadd(vscale(h, c), vscale(cr, sn)), vscale(ax, vdot(ax, h) * (1.0f - c)));
        const unsigned char *p = PAL[(c0 + s->col) % 5];
        v3d_color(p[0], p[1], p[2]);
        v3d_dim(u < 0.7f ? 1.0f : 1.0f - (u - 0.7f) / 0.3f);
        v3d_line(vsub(s->m, hr), vadd(s->m, hr));
    }
    v3d_dim(1.0f);
}

void boom_clear(void)
{
    for (int i = 0; i < MAX_SHARD; i++) sd_[i].live = 0;
    for (int i = 0; i < MAX_DEBRIS; i++) db[i].live = 0;
    for (int i = 0; i < MAX_FLASH; i++)  fl[i].live = 0;
    for (int i = 0; i < MAX_SHOCK; i++)  sh[i].live = 0;
}

static void flash_add(vec3 p, float size, float wait, float life, int r, int g, int b)
{
    int k = -1;
    for (int i = 0; i < MAX_FLASH; i++) if (!fl[i].live) { k = i; break; }
    if (k < 0) {                                  /* full: take the oldest */
        k = 0;
        for (int i = 1; i < MAX_FLASH; i++) if (fl[i].t - fl[i].wait > fl[k].t - fl[k].wait) k = i;
    }
    flash *f = &fl[k];
    f->live = 1; f->p = p; f->size = size; f->t = 0; f->wait = wait; f->life = life;
    f->seed = (unsigned)(fxrnd() * 16777216.0f) | 1u;
    f->r = r; f->g = g; f->b = b;
}

static void debris_add(vec3 p, float size, int spark, int r, int g, int b)
{
    for (int i = 0; i < MAX_DEBRIS; i++) {
        if (db[i].live) continue;
        debris *d = &db[i];
        d->live = 1;
        d->spark = spark;
        d->p = p;
        float sp = spark ? size * (6.0f + 10.0f * fxrnd()) : size * (1.5f + 4.5f * fxrnd());
        d->v = vadd(vscale(vnorm(v3(fxsrnd(), fxsrnd() * 0.9f + 0.25f, fxsrnd())), sp), W.cam_vel);
        d->axis = vnorm(v3(fxsrnd(), fxsrnd(), fxsrnd()));
        d->axis2 = vnorm(v3(fxsrnd(), fxsrnd(), fxsrnd()));
        d->len = spark ? size * (0.25f + 0.35f * fxrnd()) : size * (0.18f + 0.35f * fxrnd());
        d->ang = fxrnd() * 6.28f;
        d->spin = fxsrnd() * 10.0f;
        d->t = 0;
        d->life = spark ? 0.45f + fxrnd() * 0.5f : 1.3f + fxrnd() * 1.1f;
        d->r = r; d->g = g; d->b = b;
        return;
    }
}

void shock_spawn(vec3 p, float size, int r, int g, int b)
{
    for (int i = 0; i < MAX_SHOCK; i++) {
        if (sh[i].live) continue;
        sh[i].live = 1; sh[i].p = p; sh[i].size = size; sh[i].t = 0;
        sh[i].r = r; sh[i].g = g; sh[i].b = b;
        return;
    }
}

static void boom_spawn_n(vec3 p, float size, int r, int g, int b, int pieces, int n2, int ring)
{
    /* the core, and the blasts that follow it */
    flash_add(p, size, 0.0f, FLASH_LIFE, r, g, b);
    for (int k = 0; k < n2; k++) {
        vec3 o = vscale(vnorm(v3(fxsrnd(), fxsrnd(), fxsrnd())), size * (0.5f + 0.7f * fxrnd()));
        flash_add(vadd(p, o), size * (0.45f + 0.35f * fxrnd()), 0.08f + 0.32f * fxrnd() + 0.1f * k,
                  FLASH_LIFE * 0.8f, r, g, b);
    }
    /* sparks and plates */
    int ns = pieces + pieces / 2, np = pieces;
    for (int k = 0; k < ns; k++) debris_add(p, size, 1, 255, 230, 140);
    for (int k = 0; k < np; k++) debris_add(p, size, 0, r, g, b);
    if (ring && size >= 3.0f) shock_spawn(p, size * 0.8f, r, g, b);
}

void boom_spawn(vec3 p, float size, int r, int g, int b, int pieces)
{
    boom_spawn_n(p, size, r, g, b, pieces, 2 + (int)(fxrnd() * 2.99f), 1);
}

/* a lighter blast for what is shot down often (the TIEs in space): one blast
 * after the core, no shockwave; about a third of boom_spawn's lines (owner
 * 2026-12-08: too many pieces, the monitor dropped out) */
void boom_spawn_lite(vec3 p, float size, int r, int g, int b, int pieces)
{
    boom_spawn_n(p, size, r, g, b, pieces, 1, 0);
}

void boom_update(float dt)
{
    shard_update(dt);
    for (int i = 0; i < MAX_DEBRIS; i++) {
        debris *d = &db[i];
        if (!d->live) continue;
        d->t += dt;
        d->p = vadd(d->p, vscale(d->v, dt));
        if (!d->spark) d->v.y -= 4.0f * dt;
        d->v = vscale(d->v, expf(-(d->spark ? 1.6f : 0.4f) * dt));
        d->ang += d->spin * dt;
        if (d->t > d->life) d->live = 0;
    }
    for (int i = 0; i < MAX_FLASH; i++) {
        if (!fl[i].live) continue;
        fl[i].t += dt;
        if (fl[i].t > fl[i].wait + fl[i].life) fl[i].live = 0;
    }
    for (int i = 0; i < MAX_SHOCK; i++) {
        if (!sh[i].live) continue;
        sh[i].t += dt;
        if (sh[i].t > 1.35f) sh[i].live = 0;
    }
}

static float seed_rnd(unsigned *s)
{
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return (float)(*s & 0xffffff) / 16777216.0f;
}

/* white -> yellow -> orange -> the thing's own color */
static void heat_color(float u, int r, int g, int b)
{
    if (u < 0.12f)      v3d_color(255, 255, 255);
    else if (u < 0.30f) v3d_color(255, 245, 150);
    else if (u < 0.52f) v3d_color(255, 160, 45);
    else                v3d_color(r, g, b);
}

void boom_draw(void)
{
    shard_draw();
    for (int i = 0; i < MAX_SHOCK; i++) {
        shock *s = &sh[i];
        if (!s->live) continue;
        vec3 c = cam_view(&W.cam, s->p);
        if (c.z < W.cam.near_z) continue;
        float u = s->t / 1.35f;
        /* expanding concentric shockwave rings */
        for (int ring_i = 0; ring_i < 2; ring_i++) {
            float ru = u - ring_i * 0.14f;
            if (ru <= 0.0f) continue;
            float rad = s->size * (0.25f + 2.8f * ru);
            if (ru < 0.25f) v3d_color(255, 255, 255);
            else if (ru < 0.55f) v3d_color(255, 230, 80);
            else v3d_color(s->r, s->g, s->b);
            v3d_dim(1.0f - 0.85f * ru);
            const int N = 20;
            for (int k = 0; k < N; k++) {
                float a0 = 6.2831853f * k / N + ru * 0.5f;
                float a1 = 6.2831853f * (k + 1) / N + ru * 0.5f;
                v3d_line_view(vadd(c, v3(cosf(a0) * rad, sinf(a0) * rad, 0)),
                              vadd(c, v3(cosf(a1) * rad, sinf(a1) * rad, 0)));
            }
        }
        v3d_dim(1.0f);
    }
    for (int i = 0; i < MAX_FLASH; i++) {
        flash *f = &fl[i];
        if (!f->live || f->t < f->wait) continue;
        vec3 c = cam_view(&W.cam, f->p);
        if (c.z < W.cam.near_z) continue;
        float u = (f->t - f->wait) / f->life;
        float grow = 1.0f - (1.0f - u) * (1.0f - u);       /* fast out, then slow */
        unsigned s = f->seed;
        const int N = 13;
        float rr[13], aa[13];
        for (int k = 0; k < N; k++) {
            aa[k] = 6.2831853f * (k + 0.35f * seed_rnd(&s)) / N + u * 0.6f;
            rr[k] = f->size * (0.55f + 0.9f * seed_rnd(&s)) * (0.35f + 1.9f * grow);
        }
        float fade = 1.0f - u * u;
        /* the jagged fireball's edge */
        heat_color(u, f->r, f->g, f->b);
        v3d_dim(fade);
        for (int k = 0; k < N; k++) {
            int j = (k + 1) % N;
            float am = 0.5f * (aa[k] + aa[j] + (j == 0 ? 6.2831853f : 0.0f));
            float rm = 0.55f * fminf(rr[k], rr[j]);
            vec3 pk = vadd(c, v3(cosf(aa[k]) * rr[k], sinf(aa[k]) * rr[k], 0));
            vec3 pm = vadd(c, v3(cosf(am) * rm, sinf(am) * rm, 0));
            vec3 pj = vadd(c, v3(cosf(aa[j]) * rr[j], sinf(aa[j]) * rr[j], 0));
            v3d_line_view(pk, pm);
            v3d_line_view(pm, pj);
        }
        /* an inner ring of flame, a step hotter */
        heat_color(u * 0.6f, f->r, f->g, f->b);
        v3d_dim(fade);
        for (int k = 0; k < N; k++) {
            int j = (k + 2) % N;
            v3d_line_view(vadd(c, v3(cosf(aa[k]) * rr[k] * 0.45f, sinf(aa[k]) * rr[k] * 0.45f, 0)),
                          vadd(c, v3(cosf(aa[j]) * rr[j] * 0.45f, sinf(aa[j]) * rr[j] * 0.45f, 0)));
        }
        /* the core flash: rays, white, only at first */
        if (u < 0.35f) {
            v3d_color(255, 255, 255);
            v3d_dim(1.0f - u / 0.35f);
            for (int k = 0; k < N; k += 2) {
                float r1 = rr[k] * 1.35f;
                v3d_line_view(c, vadd(c, v3(cosf(aa[k]) * r1, sinf(aa[k]) * r1, 0)));
            }
        }
        v3d_dim(1.0f);
    }
    for (int i = 0; i < MAX_DEBRIS; i++) {
        debris *d = &db[i];
        if (!d->live) continue;
        float u = d->t / d->life;
        if (d->spark) {
            /* a streak along its flight, white-hot to its color */
            vec3 tail = vscale(d->v, -0.045f);
            if (u < 0.4f) v3d_color(255, 250, 200); else v3d_color(d->r, d->g, d->b);
            v3d_dim(1.0f - u);
            v3d_line(d->p, vadd(d->p, tail));
            continue;
        }
        /* a tumbling hull plate: a small triangle */
        float c0 = cosf(d->ang), s0 = sinf(d->ang);
        vec3 a = vscale(vadd(vscale(d->axis, c0), vscale(d->axis2, s0)), d->len);
        vec3 b = vscale(vsub(vscale(d->axis2, c0), vscale(d->axis, s0)), d->len * 0.7f);
        vec3 p0 = vadd(d->p, a), p1 = vsub(vadd(d->p, b), vscale(a, 0.5f)), p2 = vsub(vsub(d->p, b), vscale(a, 0.5f));
        if (u < 0.15f) v3d_color(255, 240, 160); else v3d_color(d->r, d->g, d->b);
        v3d_dim(1.0f - 0.7f * u);
        v3d_line(p0, p1);
        v3d_line(p1, p2);
        v3d_line(p2, p0);
    }
    v3d_dim(1.0f);
}

/* ---- Atari-style floating vector score popups ----------------------------- */

#define MAX_POP 12
typedef struct { int live, pts; float sx, sy, t; } score_pop;
static score_pop pops[MAX_POP];

void score_pop_clear(void)
{
    for (int i = 0; i < MAX_POP; i++) pops[i].live = 0;
}

void score_pop_spawn(vec3 p, int pts)
{
    /* off: the numbers over hit enemies were needless lines on the screen (user,
     * 2026-12-04); the score itself still counts, the bonus banners stay */
    (void)p; (void)pts;
    if (1) return;
    float sx, sy, z;
    if (!cam_project(&W.cam, p, &sx, &sy, &z)) return;
    if (sx < 180) sx = 180;
    if (sx > 3915) sx = 3915;
    if (sy < 180) sy = 180;
    if (sy > 3480) sy = 3480;
    for (int i = 0; i < MAX_POP; i++) {
        if (pops[i].live) continue;
        pops[i].live = 1;
        pops[i].pts = pts;
        pops[i].sx = sx;
        pops[i].sy = sy;
        pops[i].t = 0.0f;
        return;
    }
}

void score_pop_update(float dt)
{
    for (int i = 0; i < MAX_POP; i++) {
        if (!pops[i].live) continue;
        pops[i].t += dt;
        pops[i].sy += 95.0f * dt;
        if (pops[i].t > 0.85f) pops[i].live = 0;
    }
}

void score_pop_draw(vp_dvg *d)
{
    char buf[16];
    vp_text_font(VP_FONT_ASTEROIDS);
    for (int i = 0; i < MAX_POP; i++) {
        score_pop *p = &pops[i];
        if (!p->live) continue;
        float u = p->t / 0.85f;
        if (p->sy > 3560.0f) continue;
        float k = u < 0.6f ? 1.0f : 1.0f - (u - 0.6f) / 0.4f;
        if (p->pts >= 2000) color2(d, 255, 240, 60, k);
        else if (p->pts >= 1000) color2(d, 255, 255, 200, k);
        else color2(d, 100, 255, 220, k);
        snprintf(buf, sizeof buf, "%d", p->pts);
        float h = p->pts >= 2000 ? 95.0f : 75.0f;
        vp_text(d, buf, p->sx, p->sy, h, VP_TEXT_CENTER);
    }
}

/* ---- temporary Atari HUD alert banner ------------------------------------- */

/* VJMFL: the 1983 messages' flash, colors 1-7 a game frame (15 a second): what
 * matters in play and the tally's points stand steadily in it (TCMES.MAC: SHIELD
 * GONE, COUNTDOWN, BONUS FOR REMAINING ENERGY, 5,000 X, ADDED TO DEFLECTOR SHIELD,
 * SHIELD AT FULL STRENGTH, DEATH STAR DESTROYED, CLEARED ALL LASER TOWERS, ...) */
void color_flash(vp_dvg *d, float t, float k)
{
    static const unsigned char FL[7][3] = {
        { 60, 60, 255 }, { 60, 255, 60 }, { 60, 255, 255 }, { 255, 50, 50 },
        { 255, 60, 255 }, { 255, 255, 60 }, { 255, 255, 255 } };
    int i = (int)(t * 15.0f) % 7;
    if (i < 0) i += 7;
    color2(d, FL[i][0], FL[i][1], FL[i][2], k);
}

static char  al_msg[80];
float alert_y = ALERT_Y;
float jedi_y = JEDI_Y;
static int   al_r = 255, al_g = 230, al_b = 50, al_plain;
static float al_t = 0.0f;

void alert_clear(void) { al_t = 0.0f; al_msg[0] = 0; }

/* in play's messages the 1983 flash, steadily (owner 2026-12-13: important
 * things in the colors; they blinked on and off in one color) */
void alert_show(const char *msg, int r, int g, int b, float dur)
{
    snprintf(al_msg, sizeof al_msg, "%s", msg);
    al_r = r; al_g = g; al_b = b; al_t = dur; al_plain = 0;
}

/* a plain note (the view's name): its own color, blinking on and off as before */
void alert_note(const char *msg, int r, int g, int b, float dur)
{
    alert_show(msg, r, g, b, dur);
    al_plain = 1;
}

void alert_update(float dt)
{
    if (al_t > 0.0f) al_t -= dt;
}

void alert_draw(vp_dvg *d)
{
    if (al_t <= 0.0f || !al_msg[0]) return;
    if (!al_plain || (((int)(al_t * 10.0f)) & 1)) {
        /* bigger than before (108; owner, 2026-12-05); too long for one line:
         * two, broken at the space nearest the middle */
        const float h = 136.0f;
        vp_text_font(VP_FONT_ASTEROIDS);
        if (al_plain) color2(d, al_r, al_g, al_b, 1.0f);
        else color_flash(d, W.time, 1.0f);
        if (vp_text_width(al_msg, h) <= 3900.0f) {
            vp_text(d, al_msg, SCR_CX, alert_y, h, VP_TEXT_CENTER);
            return;
        }
        int n = (int)strlen(al_msg), cut = -1;
        for (int i = 0; i < n; i++)
            if (al_msg[i] == ' ' && (cut < 0 || abs(i - n / 2) < abs(cut - n / 2))) cut = i;
        if (cut < 0) { vp_text(d, al_msg, SCR_CX, alert_y, h * 0.8f, VP_TEXT_CENTER); return; }
        char one[96];
        snprintf(one, sizeof one, "%.*s", cut, al_msg);
        vp_text(d, one, SCR_CX, alert_y + 80.0f, h, VP_TEXT_CENTER);
        vp_text(d, al_msg + cut + 1, SCR_CX, alert_y + 80.0f - 1.35f * h, h, VP_TEXT_CENTER);
    }
}

/* ---- stars ---------------------------------------------------------------- */

#define NSTARS 120              /* 150 before (user wanted more); 120 since 2026-12-08 (owner: beam budget) */
static vec3 star[NSTARS];

/* the solid bodies in front of the stars (Death Star, Endor: drawn as outlines,
 * so nothing else hides the stars behind them): screen discs, r across = r * ASPECT,
 * as draw_station2d / draw_endor2d draw them; used up by the next stars_draw */
#define MAX_SKY_DISC 4
static struct { float x, y, r; } sky_disc[MAX_SKY_DISC];
static int sky_discs;

void stars_hide_disc(float cx, float cy, float r)
{
    if (sky_discs < MAX_SKY_DISC && r > 0.0f) {
        sky_disc[sky_discs].x = cx; sky_disc[sky_discs].y = cy; sky_disc[sky_discs].r = r;
        sky_discs++;
    }
}

static int star_hidden(float sx, float sy)
{
    for (int i = 0; i < sky_discs; i++) {
        float dx = (sx - sky_disc[i].x) / ASPECT, dy = sy - sky_disc[i].y;
        if (dx * dx + dy * dy < sky_disc[i].r * sky_disc[i].r) return 1;
    }
    return 0;
}

void stars_init(void)
{
    for (int i = 0; i < NSTARS; i++) star[i] = vnorm(v3(fxsrnd(), fxsrnd(), fxsrnd()));
}

void stars_draw_cam(vp_dvg *d, const camera *cam, float speed, float t)
{
    (void)d;
    camera c = *cam;
    c.pos = v3(0, 0, 0);
    c.near_z = 0.05f;
    for (int i = 0; i < NSTARS; i++) {
        float sx, sy, z;
        if (!cam_project(&c, star[i], &sx, &sy, &z)) continue;
        if (sx < 0 || sx > SCR_MAX || sy < 0 || sy > SCR_MAX) continue;
        if (star_hidden(sx, sy)) continue;
        int tw = ((i * 7 + (int)(t * 6)) % 11) == 0;
        float k = tw ? 1.0f : 0.55f + 0.35f * ((i * 37) % 10) / 10.0f;
        float dx = (sx - SCR_CX) * speed * 0.02f, dy = (sy - SCR_CY) * speed * 0.02f;
        if (fabsf(dx) < 3 && fabsf(dy) < 3) { dx = 3; dy = 0; }
        /* Goes through v3d_line_screen at w=0.0001 so solid ships/Death Star/Falcon
         * occlude stars cleanly when inside v3d_begin..v3d_flush (and draws directly
         * when outside a 3D frame, e.g. attract screens)! */
        v3d_line_screen(sx, sy, sx + dx, sy + dy, 0.0001f, 200, 210, 255, k);
    }
    sky_discs = 0;
}

void stars_draw(vp_dvg *d, float yaw, float pitch, float roll, float speed, float t)
{
    camera c = { 0 };
    c.focal = 2300.0f;
    cam_set(&c, v3(0, 0, 0), yaw, pitch, roll);
    /* Direct 2D starfield for attract/menus (no active 3D frame) */
    for (int i = 0; i < NSTARS; i++) {
        float sx, sy, z;
        if (!cam_project(&c, star[i], &sx, &sy, &z)) continue;
        if (sx < 0 || sx > SCR_MAX || sy < 0 || sy > SCR_MAX) continue;
        if (star_hidden(sx, sy)) continue;
        int tw = ((i * 7 + (int)(t * 6)) % 11) == 0;
        float k = tw ? 1.0f : 0.55f + 0.35f * ((i * 37) % 10) / 10.0f;
        color2(d, 200, 210, 255, k);
        float dx = (sx - SCR_CX) * speed * 0.02f, dy = (sy - SCR_CY) * speed * 0.02f;
        if (fabsf(dx) < 3 && fabsf(dy) < 3) { dx = 3; dy = 0; }
        line2(d, sx, sy, sx + dx, sy + dy);
    }
    sky_discs = 0;
}

/* ---- ground dots (participate in 3D occlusion behind trees/AT-STs/bike!) -- */

void ground_dots_ex(vp_dvg *d, const camera *c, float cx, float cz, float step,
                    float side, float range, int r, int g, int b, int scatter)
{
    (void)d;
    float x0 = floorf((cx - side) / step) * step;
    float z0 = floorf(cz / step) * step;
    int nx = (int)ceilf((cx + side - x0) / step);
    for (float z = z0; z < cz + range; z += step)
        for (int ix = 0; ix < nx; ix++) {
            /* every other row the other way (by the ground's own row, so the
             * order stays put): the beam's way back across the screen after
             * each row was most of the dots' cost (owner 2026-12-15) */
            int back = (int)floorf(z / step + 0.5f) & 1;
            float x = x0 + step * (back ? nx - 1 - ix : ix);
            float px = x, pz = z, kk = 1.0f;
            if (scatter) {
                /* strewn like stars, not a grid: each cell's dot at its own spot
                 * (fixed to the ground), some cells empty, brightness varied */
                unsigned h = (unsigned)(int)floorf(x / step + 0.5f) * 73856093u ^
                             (unsigned)(int)floorf(z / step + 0.5f) * 19349663u;
                h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
                if ((h & 7) < 2) continue;
                px += step * ((float)((h >> 4) & 255) / 256.0f - 0.5f);
                pz += step * ((float)((h >> 12) & 255) / 256.0f - 0.5f);
                kk = 0.55f + 0.45f * (float)((h >> 20) & 15) / 15.0f;
            }
            float sx, sy, vz;
            if (!cam_project(c, v3(px, 0, pz), &sx, &sy, &vz)) continue;
            if (sx < 0 || sx > SCR_MAX || sy < 0 || sy > SCR_MAX) continue;
            if (vz > c->fog_far) continue;
            float k = vz < c->fog_near ? 1.0f : 1.0f - (c->fog_fade ? 1.0f : 0.8f) * (vz - c->fog_near) / (c->fog_far - c->fog_near);
            float w = 4.0f + 300.0f / vz;
            v3d_line_screen(sx - w, sy, sx + w, sy, 1.0f / vz, r, g, b, k * kk);
        }
}

void ground_dots(vp_dvg *d, const camera *c, float cx, float cz, float step,
                 float side, float range, int r, int g, int b)
{
    ground_dots_ex(d, c, cx, cz, step, side, range, r, g, b, 0);
}

/* ---- the 1983 game's attract star field (star.c) ----------------------------
 * Fifty stars fixed in space, all the same white dot whatever their depth;
 * the view moves 0x80 units a game frame (20.5 a second) through them, in a
 * way of its own on each page: forward and up behind the logo, sideways
 * behind the instructions, up behind the scoring, forward behind the high
 * scores. As in WSSTAR's STARNW: a star that leaves the +-45 degree view,
 * comes nearer than 0x100 or lies further than 0xFFF is replaced by a new one
 * ahead, at a random depth and spread, on the side opposite to where the old
 * one left (wrapping the old one at the edge made it flip from edge to edge
 * every frame: the stars gathered in the corners). */
#define AS_N     50
#define AS_FAR   4095.0f
#define AS_NEAR  256.0f
static vec3  as_p[AS_N];
static int   as_init;
static double as_t;

static void as_new(int i, float sx, float sy)
{
    float z = AS_NEAR + 64.0f + (AS_FAR - AS_NEAR - 64.0f) * fxrnd();
    float x = z * 0.97f * fxrnd(), y = z * 0.97f * fxrnd();
    as_p[i] = v3(sx > 0 ? -x : sx < 0 ? x : fxsrnd() * x * 1.03f,
                 sy > 0 ? -y : sy < 0 ? y : fxsrnd() * y * 1.03f, z);
}

void stars_1983(vp_dvg *d, vec3 way, double t)
{
    if (!as_init) { for (int i = 0; i < AS_N; i++) as_new(i, 0, 0); as_init = 1; as_t = t; }
    float dt = (float)(t - as_t);
    as_t = t;
    if (dt < 0.0f || dt > 0.2f) dt = 0.0f;
    vec3 mv = vscale(vnorm(way), 0x80 * 20.5f * dt);
    for (int i = 0; i < AS_N; i++) {
        vec3 *p = &as_p[i];
        *p = vsub(*p, mv);
        if (p->z <= AS_NEAR || p->z > AS_FAR || fabsf(p->x) >= p->z || fabsf(p->y) >= p->z) {
            as_new(i, p->x, p->y);              /* SELECT SIGN OPPOSITE OF CURRENT */
            continue;
        }
        float sx = SCR_CX + 2048.0f * p->x / p->z * ASPECT, sy = SCR_CY + 2048.0f * p->y / p->z;
        if (sx < 0 || sx > SCR_MAX || sy < 0 || sy > SCR_MAX) continue;
        color2(d, 255, 255, 255, 0.75f);
        line2(d, sx, sy, sx + 4.0f, sy);
    }
}
