/* game.h - what the game's parts share: the world (score, shields, camera,
 * crosshair), enemy fireballs, explosions, floating score popups, and the
 * level interface.
 */
#ifndef RTJ_GAME_H
#define RTJ_GAME_H

#include <vectorpie/vp.h>
#include "v3d.h"
#include "models.h"
#include "sfx.h"

#define START_SHIELDS 6
#define MAX_SHIELDS   9
#define ALARM_SEGS    4      /* the transmission bar, as ESB's probot wave has it */

enum { VIEW_ORIGINAL = 0, VIEW_COCKPIT = 1, VIEW_EXTERNAL = 2 };
enum { VEH_BIKE = 0, VEH_FALCON = 1, VEH_ATST = 2 };   /* what the player drives (its sounds) */

typedef struct world {
    int   score;
    int   shields;
    int   round;            /* 1.. : each pass through the four levels */
    int   hard;             /* the wave's difficulty, 0..15, as the 1983 game's WV_HRD (main.c) */
    int   dif;              /* the settings' difficulty, 0 easy .. 3 hardest */
    int   wave;             /* the wave from 0, as the 1983 game's GM.WAV: the planet chosen (0, 2, 4) and the waves won */
    int   fb_max;           /* enemy shots allowed in flight at once (0: no limit), by the difficulty */
    int   demo;             /* 1: the attract mode's autopilot is flying */
    int   finishing;        /* 1: level cleared, smooth live coast-out transition */
    int   view_mode;        /* VIEW_ORIGINAL / VIEW_COCKPIT / VIEW_EXTERNAL (toggled via START) */
    float hit_flash;        /* seconds of red flash left */
    float shake;            /* camera shake, decays */
    float time;             /* seconds in this level */
    camera cam;
    vec3  cam_vel;          /* the camera's velocity in the world (for aiming fireballs) */
    float aimx, aimy;       /* crosshair, -1..1 */
    float cross_x, cross_y; /* crosshair on the board */
    int   gun_style;        /* 0 quad corners (X-Wing/Falcon), 1 chin (AT-ST), 2 bike nose */
    int   vehicle;          /* VEH_*: picks gun, hit and alarm samples */
    float ext_gx[4], ext_gy[4]; /* projected weapon muzzles for VIEW_EXTERNAL laser origins */
    int   ext_ng;
    float cab_sill;         /* the walker's cockpit: its window's lower sill on screen (the
                             * shots show only above it), 0: no cockpit */
    int   fb_rel;           /* 1: fireballs fly as in the 1983 space wave (relative to ship) */
    vec3  ship;             /* where the player's ship is (fb_rel) */
    int   roll_in;          /* the thumb buttons: -1 roll left, 1 right, 0 none */
    int   cinematic;        /* 1: a cut scene runs (no sight, no firing) */
    int   dying;            /* 1: shot down: the world stands, the view rolls (1983's death) */
    int   alarm;            /* speeder chase: scouts that got away and radioed in (0..ALARM_SEGS);
                             * the shield bunker is the better guarded for it */
    int   alarm_bonus;      /* speeder chase: the transmission bonus won (for the tally) */
    int   jedi;             /* JEDI letters lit (0..4), as ESB (jedi.c) */
    int   jedi_bits;        /* which: bit 0 J .. bit 3 I (ESB's 4C80) */
    int   jedi_new;         /* letters won in this level (for the tally) */
    int   jedi_won;         /* this level's bonus earned: starred enemies score 10 X */
    int   jedi_bonus;       /* all four won this game (ESB's 4C85) */
    int   jedi_saved;       /* enemy shots the Force made explode (for the tests) */
    int   ds_blown;         /* core: 1 the Death Star goes (its music starts), 2 music started */
    int   jedi_kills, jedi_goal;   /* ESB: this level's targets destroyed, and how many earn a letter */
} world;

extern world W;

/* rng */
float frnd(void);                       /* 0..1, the level's fixed sequence (rng_level) */
float srnd(void);                       /* -1..1 */
float fxrnd(void);                      /* 0..1, for effects only (explosions, voices, shake) */
float fxsrnd(void);                     /* -1..1 */
void  rng_level(int level, int round);  /* every wave starts its sequence the same */
unsigned rng_hash(unsigned a, unsigned b);
unsigned rng_seed(unsigned k);          /* a fixed seed for the k-th of something, by the wave */
float prnd(unsigned *s);                /* 0..1 from an own stream (an enemy's, a spawn's) */
float psrnd(unsigned *s);               /* -1..1 */
float crnd(void);                       /* 0..1, chance in the details only, as 1983 (shots, turns) */
unsigned crnd_u(void);                  /* a chance seed for a per-entity stream */

void add_score(int pts);
/* ---- ESB's JEDI letters (jedi.c) ------------------------------------------ */
enum { JEDI_LEVEL_ONLY = 0, JEDI_LEVEL, JEDI_INCR_ONLY, JEDI_INCR };   /* the operator's mode (ESB 10D) */
/* ESB's scoring: an enemy that shoots back (a star on the scoring page)
 * scores ten times after the level's JEDI bonus; returns the points */
int  add_score_star(int pts);
void jedi_new_game(int mode, int start_wave);   /* letters out, the quota from the starting wave */
/* a level starts: its letter (0 forest .. 3 core); counted: its targets
 * count toward it (jedi_count), else it is won by coming through (jedi_survived) */
void jedi_level_begin(int level, int counted);
void jedi_count(void);                  /* one of the level's targets down */
void jedi_survived(void);               /* the core: through, the letter */
void jedi_update(float dt);             /* each play frame: the animation, the Force timer */
int  jedi_protect(void);                /* 1: enemy shots explode before they hit */
int  jedi_force_on(void);               /* 1: the Jedi Force timer runs */
int  jedi_cycle_rgb(int shift, int *r, int *g, int *b);   /* the lasers' cycling colour; 0: none now */
int  jedi_draw_corner(vp_dvg *d);       /* the corner letters; 1 if drawn (no wave then) */
int  jedi_draw_force(vp_dvg *d);        /* the Force box; 1 if drawn (no shield gauge then) */
void jedi_draw(vp_dvg *d, float status_y);   /* status line, targets, a letter's animation */
void jedi_test_letters(int n);          /* test: the first n letters lit */
void player_hit(void);                  /* a shield lost (or the end) */

/* ---- fireballs: shootable, like Atari 1983 Star Wars ---------------------- */
void fb_clear(void);
void fb_spawn(vec3 p, float t, float spread, int smp);   /* smp: SMP_* gun sound, -1 generic */
void fb_update(float dt);
void fb_draw(void);
void torpedo_draw(vec3 p);              /* the core's port shot: 1983's proton torpedo */
void fb_draw_2d(vp_dvg *d, float cx, float cy, float r, float spin, float t);
int  fb_shoot(float sx, float sy);
int  fb_threat(float *sx, float *sy);
int  fb_under_sight(float sx, float sy);
int  fb_live(void);                     /* fireballs in flight (not dying) */
int  fb_guns(void);                     /* the 1983 guns taken: in flight, glowing, fading or flown past */
/* (sx, sy) where the sight can reach (main.c: W.cross_x/y, aim +-1). As 1983's
 * VWGUN (SW_VGCURL..R / B..T): a space shot strikes only there, so it can
 * always be shot down; and a TIE or turret fires only from there (C_PV) */
int  in_sight_reach(float sx, float sy);

/* ---- temporary Atari HUD alert banner (friendly fire, turret bonus) ------- */
void alert_clear(void);
#define ALERT_Y 3040.0f           /* where the alerts stand (alert_y: a level may move them); under the
                                  * JEDI line (3330): at 3260 they lay on it (owner 2026-12-08: no overlaps) */
extern float alert_y;
#define JEDI_Y 3330.0f            /* the JEDI status line ("SHOOT n ... FOR BONUS"); jedi_y: a level may move it */
extern float jedi_y;
/* the y right under the shield gauge (and its SHIELD), over a box half_w wide
 * round the middle: as deep as the most shields this game can show (main.c;
 * owner 2026-12-15: the boxes right under the shield) */
float gauge_under(float half_w);
void alert_show(const char *msg, int r, int g, int b, float dur);
void alert_note(const char *msg, int r, int g, int b, float dur);
void color_flash(vp_dvg *d, float t, float k);
void alert_update(float dt);
void alert_draw(vp_dvg *d);

/* ---- explosions & shockwaves ---------------------------------------------- */
void boom_clear(void);
void boom_spawn(vec3 p, float size, int r, int g, int b, int pieces);
void boom_spawn_lite(vec3 p, float size, int r, int g, int b, int pieces);   /* one blast, no ring */
/* ESB: a thing shot down falls apart into its own lines (draw it between the two) */
void shatter_begin(void);
void shatter_end(vec3 centre);
int  trunk_covers(float x, float z, float r, float h, float sx, float sy, float *up);
void shock_spawn(vec3 p, float size, int r, int g, int b);
void boom_update(float dt);
void boom_draw(void);

/* ---- Atari-style floating vector score popups ----------------------------- */
void score_pop_clear(void);
void score_pop_spawn(vec3 p, int pts);
void score_pop_update(float dt);
void score_pop_draw(vp_dvg *d);

/* ---- on-screen hit test --------------------------------------------------- */
int  screen_hit(vec3 p, float r, float sx, float sy, float slack);
/* as screen_hit, but as big as it is seen, at least min_r: no wide margin
 * for something far off (an AT-ST from afar) */
int  screen_hit_true(vec3 p, float r, float sx, float sy, float min_r);
/* the pace of fire and spawns for a level's round (waves 1-5 play rounds
 * 1, 2, 3, 5, 6): 1, 1.3, 2, 3, 3.8 - as the 1983 TGPROB, a small step to
 * wave 2, a bigger one to wave 3, then steady */
float wave_pace(int round);
/* an AT-ST's gun port under (sx, sy): only from in front, as small as it is */
int  walker_port_hit(vec3 port, vec3 at, float yaw, float sx, float sy, float grow);

/* ---- starfield & ground dots ---------------------------------------------- */
void stars_init(void);
void stars_1983(vp_dvg *d, vec3 way, double t);   /* the 1983 attract star field */
void stars_draw(vp_dvg *d, float yaw, float pitch, float roll, float speed, float t);
void stars_draw_cam(vp_dvg *d, const camera *cam, float speed, float t);
/* no stars inside this screen disc (a Death Star / Endor drawn as 2D outline;
 * across r * ASPECT) in the next stars_draw / stars_draw_cam */
void stars_hide_disc(float cx, float cy, float r);
void ground_dots(vp_dvg *d, const camera *c, float cx, float cz, float step,
                 float side, float range, int r, int g, int b);
void ground_dots_ex(vp_dvg *d, const camera *c, float cx, float cz, float step,
                    float side, float range, int r, int g, int b, int scatter);  /* scatter: strewn, no grid */

/* ---- levels --------------------------------------------------------------- */
typedef struct level_api {
    const char *title;      /* "SPEEDER CHASE" */
    const char *where;      /* "FOREST MOON OF ENDOR" */
    const char *goal;       /* "STOP THE IMPERIAL SCOUTS" */
    const char *quote;      /* Atari radio callout on wave start */
    void (*start)(int round);
    int  (*update)(float dt);               /* 1 when the level is won */
    void (*draw)(vp_dvg *d);
    int  (*shoot)(float sx, float sy);      /* a laser arrives at (sx, sy) */
    int  (*target)(float *sx, float *sy);   /* autopilot: what to aim at */
    void (*pilot)(float *ax, float *ay);    /* autopilot: steering override */
    void (*stop)(void);                     /* loops off */
    int  (*progress)(void);                 /* 0..100 */
    int  (*left)(const char **name);        /* HUD counter */
} level_api;

extern const level_api LV_FOREST, LV_SPACE, LV_CORE, LV_WALKER;

#endif
