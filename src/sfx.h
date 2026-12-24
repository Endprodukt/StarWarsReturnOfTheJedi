/* sfx.h - every sound of the game, made in code at start-up, in two modes:
 *
 *   SND_80S     like an arcade sound board of 1983: square and pulse waves
 *               at POKEY divider pitches, polynomial noise, 4-bit volume
 *               steps, 15.7 kHz sample-and-hold, 8-bit output.
 *   SND_MODERN  band-limited saws and sines, filtered noise, detuned layers,
 *               and a room reverb.
 *
 * The music is this project's own composition. Both banks are made once;
 * switching mode is instant.
 */
#ifndef RTJ_SFX_H
#define RTJ_SFX_H

#include <vectorpie/vp.h>

enum {
    SND_80S = 0,
    SND_MODERN = 1
};

enum {
    SFX_LASER,        /* the player's guns */
    SFX_ENEMY_FIRE,   /* a fireball leaves an enemy */
    SFX_FB_DOWN,      /* a fireball shot down */
    SFX_BOOM_S,       /* bike, fighter, turret */
    SFX_BOOM_L,       /* walker, reactor, generator */
    SFX_HIT,          /* the player's shields take a hit */
    SFX_ENGINE,       /* loop: bike / fighter engine */
    SFX_STOMP,        /* walker footfall */
    SFX_WHOOSH,       /* something passes close */
    SFX_ALARM,        /* low shields */
    SFX_COIN,
    SFX_TICK,         /* bonus count */
    SFX_HUM,          /* loop: the station's core */
    SFX_MUS_TITLE,    /* attract title theme */
    SFX_MUS_START,    /* a level begins */
    SFX_MUS_CLEAR,    /* a level done */
    SFX_MUS_OVER,     /* game over */
    SFX_COUNT
};

enum {
    MUS_MAIN = 0,     /* PMTH5: Star Wars Main Theme (Title / Crawl) */
    MUS_SPACE,        /* PMTHB: Space Battle Theme */
    MUS_VADER,        /* PMDAR: Imperial March / Darth Vader */
    MUS_FOREST,       /* PM4TH: Battle Music in Fourths (Speeder Chase) */
    MUS_CORE,         /* PMRRP: Rebel Trench Run Fast Repeats (Core Run) */
    MUS_WALKER,       /* PMREB: Rebel Theme (Endor Shield Bunker) */
    MUS_DESCENT,      /* PMDES: Descent / Wave Intro */
    MUS_VICTORY,      /* PMEND: Victory Fanfare (Wave Clear) */
    MUS_OVER,         /* PMBEN: Ben's / Force Theme (Game Over) */
    MUS_CANTINA,      /* PMCNT: Cantina Band (Initials Entry) */
    MUS_CHASE,        /* PMSPD: the film's speeder bike chase score (modern only) */
    MUS_BRIEF,        /* PMBRF: between the missions (ST_INTRO, Ackbar's briefing) */
    MUS_SELECT,       /* PMSEL: difficulty select */
    MUS_SPACEFIGHT,   /* PMSFT: the owner's space battle music (modern only) */
    MUS_TUNNEL,       /* PMTUN: the owner's tunnel run music, core shaft (modern only) */
    MUS_DSDEST,       /* PMDSX: the owner's "Death Star destroyed" music (modern only) */
    MUS_EWOKS,        /* PMEWK: the owner's Ewok music for the high scores (modern only) */
    MUS_ATTRACT,      /* PMATR: the owner's main melody under the attract's Star Wars logo (modern only) */
    MUS_COUNT
};

void     sfx_init(vp_audio *a);
void     sfx_set_mode(int mode);
int      sfx_mode(void);
void     sfx_set_volume(float v);      /* master factor for what follows (attract quiet) */
/* The game's own music / effects levels, 0-100, like the VectorPie menu's
 * MUSIC VOLUME and SOUND VOLUME (which the SDK applies on top on the cabinet). */
void     sfx_set_levels(int music, int effects);
vp_voice sfx_play(int id, float vol, float pitch);
vp_voice sfx_loop(int id, float vol, float pitch);
void     sfx_music_play(int track, float vol, int loop);
void     sfx_music_stop(float fade);
int      sfx_music_playing(void);     /* 1 while a music track still sounds */
void     sfx_stop(vp_voice v, float fade);
void     sfx_pitch(vp_voice v, float pitch);
void     sfx_volume(vp_voice v, float vol);
void     sfx_stop_all(float fade);

/* ---- sampled film sound effects (sounds/sfx/<name>_<n>.ogg) ---------------
 * Made from the SW Ultimate SFX Collection by tools/convert_sfx.py. They play
 * in SND_MODERN; SND_80S keeps the synthesized arcade board. Each id has one
 * or more takes and a random take plays. When a sample is missing (or in
 * SND_80S) the synthesized `fallback` SFX_* plays instead (-1: nothing).
 */
enum {
    SMP_BIKE_GUN, SMP_FALCON_GUN, SMP_ATST_GUN,                 /* the player's guns */
    SMP_BIKE_FIRE, SMP_TURRET_FIRE, SMP_TIE_FIRE,               /* enemy guns */
    SMP_TURBOLASER, SMP_DS_TURRET,
    SMP_BIKE_ACCEL, SMP_BIKE_ENG_INT, SMP_BIKE_ENG_EXT,                         /* engine loops: */
    SMP_FALC_ENG_INT, SMP_FALC_ENG_EXT,                         /*   _INT in ORIGINAL / COCKPIT, */
    SMP_ATST_ENG_INT, SMP_ATST_ENG_EXT,                         /*   _EXT in EXTERIOR view */
    SMP_ATST_STEP_INT, SMP_ATST_STEP_EXT,                       /* walker footfalls */
    SMP_BIKE_FLYBY, SMP_BIKE_MULTI, SMP_TREE_SWOOSH, SMP_TIE_FLYBY, SMP_TIEI_FLYBY, SMP_XW_FLYBY,
    SMP_TIE_EXPL, SMP_BIKE_CRASH, SMP_ATST_FALL, SMP_FIGHTER_EXPL,
    SMP_TURRET_EXPL, SMP_LARGE_EXPL, SMP_FLAK, SMP_SPARK_HIT,
    SMP_REACTOR_HIT, SMP_REACTOR_EXPL, SMP_BUNKER_EXPL,
    SMP_TORPEDO, SMP_TORP_PORT,                                 /* the core's port: the torpedoes away, in */
    SMP_FALC_HIT, SMP_GROUND_HIT, SMP_ALARM,
    SMP_WILHELM,                                                /* a scout trooper's fall, now and then */
    SMP_DS_EXPL, SMP_FALC_FLYBY,                                /* the core run's end */
    SMP_HYPER_IN, SMP_HYPER_OUT,                                /* the fleet's jump to lightspeed */
    SMP_FLEET_ENG,                                              /* the fleet's engines before it */
    SMP_TRANSMIT,                                               /* an escaped scout radios in */
    SMP_STORM_FIRE,                                             /* stormtroopers at the bunker */
    SMP_R2_TICK, SMP_R2_BONUS,                                  /* R2-D2: bonus count, bonus won */
    SMP_R2_MISS,                                                /* R2-D2: the core's port missed */
    SMP_BRIEFING, SMP_ACKBAR_DEFENSE, SMP_ACKBAR_ENDOR, SMP_ACKBAR_SHIELD,  /* Ackbar */
    SMP_ACKBAR_FORCE, SMP_ACKBAR_TRAP,                          /* Ackbar in the fleet's jump */
    /* spoken lines and calls (sfx_say): Luke and Leia on the speeder bikes,
     * Lando, Nien Nunb and Wedge in space and the core run, Chewbacca and
     * the Ewoks in the captured AT-ST */
    SMP_LUKE_GO, SMP_LUKE_GOT, SMP_LUKE_DO, SMP_LEIA_HERE,
    SMP_LUKE_WAIT, SMP_LEIA_JAM,                                /* the chase's start; a scout got away */
    SMP_LANDO_REPORT, SMP_LANDO_FIGHTERS, SMP_LANDO_YEE, SMP_LANDO_FEW,
    SMP_LANDO_NOTHING, SMP_LANDO_LOCK, SMP_LANDO_GEN, SMP_LANDO_SHIELD,
    SMP_NIEN_LAUGH, SMP_NIEN_TIGHT, SMP_WEDGE_SIZE,
    SMP_CHEWIE_ROAR, SMP_CHEWIE_GROWL, SMP_CHEWIE_MOAN,
    SMP_EWOK_CRY, SMP_EWOK_WHOOP, SMP_EWOK_CHEER, SMP_EWOK_HORN,
    SMP_EWOK_BATTLE,                                            /* the Ewok at the speeder chase's end (Battle Cry 1, 2A) */
    SMP_EWOK_LAUGH, SMP_EWOK_SCREAM,                            /* the AT-ST: a walker down, a hit (now and then) */
    SMP_WEDGE_SHOT,                                             /* a TIE down in space */
    SMP_HIT_FALCON, SMP_HIT_BIKE,                               /* we are hit (the AT-ST: Chewie) */
    SMP_HELLO,                                                  /* C-3PO, the difficulty select */
    SMP_OBIWAN_REMEMBER,                                        /* "Remember..." (1983's game over; not played now) */
    SMP_LUKE_FAMILY,                                            /* game over, by turns with Ackbar's "May the Force be with us" */
    SMP_VADER_FORCE,                                            /* the third JEDI letter (ESB): "The Force is with you..." */
    SMP_TYD_BAD, SMP_TYD_CONTROL, SMP_TYD_CASUAL,               /* the shuttle Tydirium's approach (single lines, not played now) */
    SMP_TYD_SCENE,                                              /* the approach dialogue in one take, timed to the scene */
    SMP_SHIELD_OFF, SMP_SHUTTLE_ENG, SMP_SHUTTLE_FLYBY,
    SMP_COUNT
};

/* One-shot: the sample at its natural pitch (+-4 % for variety); `pitch`
 * only applies to the synthesized fallback. */
vp_voice sfx_fx(int smp, int fallback, float vol, float pitch);

/* A spoken line or creature call (modern mode only; the 80s board has no
 * voices): never over another line, and not sooner than `gap` seconds after
 * the last one ended. Plays with probability `chance`; returns 1 if it did.
 * sfx_say_update(dt) runs each play frame, sfx_say_reset() at a level start. */
int  sfx_say(int smp, float vol, float chance, float gap);
void sfx_say_update(float dt);
void sfx_say_reset(void);
void sfx_duck_update(void);     /* every frame: music under the voices */

/* A vehicle's engine loop that follows the view: the interior sample in the
 * ORIGINAL and COCKPIT views, the exterior one in EXTERIOR; it crossfades
 * when the view or the sound mode changes. */
typedef struct {
    int smp_int, smp_ext, fallback;
    float vol, fb_pitch;
    int cur;            /* what plays: 0 none, 1 int, 2 ext, 3 synth */
    vp_voice v;
} sfx_vloop;

void sfx_vloop_start(sfx_vloop *l, int smp_int, int smp_ext, int fallback, float vol, float fb_pitch);
void sfx_vloop_update(sfx_vloop *l, int exterior, float pitch);  /* each frame; pitch 1 = rest */
void sfx_vloop_stop(sfx_vloop *l, float fade);

/* the sound test (menu.c): a sample id's / music track's name */
const char *sfx_smp_name(int smp);
const char *sfx_music_name(int track);

/* trailer SFX event recorder (active only when rec=DIR is given) */
void sfx_rec_open(const char *path);
void sfx_rec_set_time(double t);
void sfx_rec_close(void);

#endif
