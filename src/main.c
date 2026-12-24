/* main.c - Star Wars: Return of the Jedi (Atari QuadraScan color-vector style).
 *
 * Modeled directly after Atari's 1983 Star Wars & 1985 The Empire Strikes Back:
 *   - Authentic receding Return of the JEDI vector logo + yellow perspective crawl
 *   - Rebel Training Manual (3D Atari flight yoke + ESB AT-ST Weaponry + Scoring)
 *   - Rebel Force Roster (classic Atari blue 10-entry leaderboard + copyright)
 *   - ESB + Star Wars Difficulty Select (WAVE 1 EASY / WAVE 3 MEDIUM +100,000 /
 *     WAVE 5 HARD +250,000) with two interactive ESB REBEL INSTRUCTIONS booklets!
 *   - Authentic 1983 Star Wars cursor-shooting Highscore Initials Entry screen
 *     (red A-Z / _ / RUB / END alphabet + live flashing Rebel Force table!)
 *   - Cinematic Atari mission-to-mission transitions (including Space Mission
 *     X-Wing Friendly-Fire Warning, Tunnel Approach & Death Star II Explosion!)
 *   - Structured Star Wars POKEY / Modern music cues for every scene & jingle.
 */
#include <vectorpie/vp.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "menu.h"

static const level_api *const LEVELS[4] = { &LV_FOREST, &LV_SPACE, &LV_WALKER, &LV_CORE };
/* Authentic 1983 Star Wars music architecture: NO permanent looping in gameplay!
 * Each mission plays its opening theme ONCE at start, then triggers a second
 * Star Wars jingle mid-wave (exact 1983 Star Wars phesp1: PMTH5 -> PMTHB!). */
static const int LEVEL_MUSIC[4]     = { MUS_FOREST, MUS_MAIN,  MUS_WALKER, MUS_CORE };
static const int LEVEL_MID_MUSIC[4] = { MUS_WALKER, MUS_SPACE, MUS_FOREST, MUS_VADER };

enum {
    ST_ATTRACT,
    ST_SELECT,       /* ESB + SW Difficulty Select with 3 Planets + 2 REBEL Manual Booklets */
    ST_SELECT_MAN,   /* Interactive Manual opened from Difficulty Select */
    ST_PLAY,
    ST_FINISH,       /* Live coast-out with Atari completion banner & smooth fade-out */
    ST_DEAD,
    ST_CLEAR,        /* Authentic 1983 PHSNXT/vewnxt live score & bonus tally */
    ST_INITIALS,     /* Authentic 1983 Star Wars shoot-the-alphabet initials entry */
    ST_BRIEF,        /* Admiral Ackbar's briefing after the space battle (as ESB's Vader) */
    ST_FLEET,        /* Rebel Fleet side-profile -> hyperspace jump -> Endor & Death Star II */
    ST_SHUTTLE,      /* the shuttle Tydirium through the Imperial blockade (a game's start) */
    ST_CONTINUE,     /* ESB: "YOU MAY START YOUR NEXT GAME ON WAVE n" after a game */
    ST_CALIB         /* the yoke's calibration, at the first start (as in the test menu) */
};
enum { PG_TITLE, PG_DEMO, PG_MANUAL, PG_ATST_MANUAL, PG_SCORES, PG_SCORING, PG_INSTR };
enum {
    MAN_BIKE = 0,
    MAN_ATST,
    MAN_TIE,
    MAN_INTERCEPTOR,
    MAN_DESTROYER,
    MAN_DEATHSTAR,
    N_MANUAL_ENEMIES
};

/* The cycle follows ESB's attract (roster → logo → crawl → scoring → flight
 * instructions) and the 1983 one (typed-in instructions, scoring list), with
 * this game's demo pieces in between, as the port has them. */
enum { PI_ROSTER = 0, PI_TITLE = 1 };
static const int PAGES[] = {
    PG_SCORES, PG_TITLE, PG_DEMO, PG_SCORING, PG_DEMO, PG_INSTR, PG_DEMO,
    PG_ATST_MANUAL, PG_DEMO              /* the yoke page (PG_MANUAL) is out: not in the 1983 game (user) */
};
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))

typedef struct { char name[4]; int score; int knight; } roster_entry;   /* knight: ESB's JEDI KNIGHT */
static const roster_entry DEF_ROSTER[10] = {
    { "LUK", 285353, 0 }, { "HAN", 170936, 0 }, { "LEI", 154650, 0 }, { "LAN", 140212, 0 }, { "WED", 127645, 0 },
    { "CHW", 113710, 0 }, { "OBI", 100175, 0 }, { "YOD",  88614, 0 }, { "R2D",  75800, 0 }, { "ACK",  62436, 0 }
};

typedef struct { int live; float t, tx, ty; int done, hit, gun; } laser;   /* gun: ESB beams take turns */

/* The converging beams: four steps toward the sight (LZ_STEP each), the hit
 * judged when they arrive, then the splash (LZ_SPLASH). The steps take 0.06 s,
 * about one 1983 game frame (the 1983 hit came on the frame of the pull); they
 * were 0.1 s before. Drawing the whole beam at once for 8 frames, as 1983
 * does, lost the converging look (user: "sieht total scheisse aus"). */
#define LZ_STEP   0.015f
#define LZ_ARRIVE (4.0f * LZ_STEP)
#define LZ_SPLASH 0.16f
#define MAX_LZ 4

static struct {
    int   state;
    float st;
    int   level;
    int   page, page_i;
    float pt;
    int   demo_level;
    int   manual_enemy, manual_next;        /* attract enemy showcase: next enemy each attract round */
    float demo_end;
    laser lz[MAX_LZ];
    float fire_cd;
    int   fire_queue;
    int   play_view;                        /* the view in this game (START switches it) */                       /* cabinet: presses not yet fired (quick tapping) */
    int   bonus, bonus_shown;
    int   stage_start_score, clear_score_base;
    int   clear_diff_awarded, clear_shield_given, clear_shield_full, clear_shield_added;
    int   diff_bonus, diff_bonus_pending;   /* 0 / 100,000 / 250,000 from Difficulty Select (ESB) */
    int   sel_hover;                        /* -1 none, 0..2 planet, 3..4 manual booklets */
    float sel_timer;                        /* 10s countdown on Difficulty Select */
    int   man_page;                         /* 0..2 interactive manual pages */
    float man_timer;                        /* 12s per-page time limit on INSTRUCTIONS */
    int   brief_snd;                        /* ST_BRIEF: which of Ackbar's lines have played */
    int   test_brief;                       /* test_brief=1: show the briefing, then quit */
    int   fleet_snd;                        /* ST_FLEET: which audio cues have fired */
    int   end_page;                         /* game_end: where the attract picks up (PI_TITLE / PI_ROSTER) */
    int   shut_snd;                         /* ST_SHUTTLE: which cues have fired */
    int   test_jedi;                        /* test_jedi=N: start with N JEDI letters lit */
    int   test_shuttle;                     /* test_shuttle=1: show the shuttle scene, then quit */
    int   test_over;                        /* test_over=1 no high score, 2 a high score, 3 the higher-wave offer */
    int   test_fleet;                       /* test_fleet=1: show the fleet jump intro, then quit */
    int   test_manual;                      /* test_manual=1: cycle all attract enemy showcase pages, then quit */
    int   mid_jingle_done;                  /* 1 once the mid-wave second jingle has played */
    int   level_track;                      /* the level's opening track (for the refill) */
    int   refill_n;                         /* tracks played after the mid jingle */
    float tick_t;                           /* ST_CLEAR: when the next bonus-count blip may sound */
    float msg_t;
    char  msg[64];
    vp_credits credits;
    /* Authentic 1983 Star Wars initials entry state (hscore.c) */
    int   hi_rank;                          /* 0..9 in live 10-entry roster */
    int   hi_pos;                           /* 0..3 current initial slot */
    int   hi_cur;                           /* 0..28 hovered symbol (0='_', 1..26='A'..'Z', 27=RUB, 28=END) */
    char  hi_name[4];                       /* 3 initials + NUL (space for blank) */
    float hi_timer;                         /* 30s entry countdown */
    roster_entry live_roster[10];           /* roster with player's new row inserted live */
    vp_score table[VP_HISCORE_MAX];
    int   ntable;
    roster_entry roster[10];
    int   cur_music;
    int   keep_music;                       /* to_attract: the high-score music plays on into the roster */
    /* settings */
    int   sound_mode, free_play, attract_sound, invert_y, start_shields, view_mode;
    int   mouse;                            /* the mouse aims too (PC: on) */
    int   mouse_sens;                       /* percent */
    int   jedi_mode;                        /* JEDI LETTERS (ESB 10D): JEDI_LEVEL_ONLY..JEDI_INCR */
    int   jedi_mode_open;                   /* the mode when the menu was opened */
    int   difficulty, bonus_shields;        /* the operator's: 0-3 (moderate 1), shields after a wave 0-3 */
    rtj_menu menu;                          /* the service menu (Tab) */
    int   mouse_aim, mouse_grab;            /* the mouse has the crosshair / is captured */
    int   music_volume, effects_volume;     /* 0-100, as the VectorPie menu's */
    int   start_wave;                       /* the planet chosen: wave 1, 3 or 5 */
    /* ESB's start at a higher wave (4BEE..4BF7, R6.0:72B1/7468/69B0) */
    int   chk_wave, chk_score;              /* this game: the next wave and the score at a wave's end */
    int   cont_wave, cont_score;            /* the offer: start on this wave, this as the bonus (0: none) */
    int   first_wave_open;                  /* the game's first wave not finished yet (4C62) */
    int   cont_bonus;                       /* 1: this game's start bonus is for continued play */
    int   cont_hover;                       /* ST_CONTINUE: the sight on the plaque */
    /* snapshots */
    const char *snap_dir;
    const char *snap_ui_dir;
    const char *snap_views_dir;
    int   test_level, test_round, test_view;   /* test_level=N: autopilot plays level N */
    float snap_dt;                              /* snap_dt=S: seconds between pictures */
    int   test_nofire;                          /* test_nofire=1: it does not shoot (the threat alone) */
    int   test_die;                             /* test_die=1: one shield, not refilled: the death */
    int   test_start;                           /* test_start=W: the game began on wave W (1, 3, 5 as the selection) */
    int   test_calib;                           /* test_calib=1: the calibration with a made-up yoke */
    int   calib_asked;                          /* the first start's calibration offered this run */
    int   snap_n;
    /* rec=DIR: a picture of every frame at a steady 30 a second of game time,
     * for a trailer (tools/make_trailer.py); rec_scene=1 the opening crawl,
     * 2 the logo; with test_level=N the autopilot's level */
    const char *rec_dir;
    int   rec_scene, rec_n, rec_steps, rec_drawn;
    int   rec_vec, rec_step_div;
    FILE *rec_log, *rec_vec_f;
    double clock;
} G;

/* ---- settings & Rebel Force Roster ---------------------------------------- */

/* Where the yoke rests, as learned and kept from start to start (as Star Wars
 * Enhanced keeps it in its swenhanced.ini: yoke_center_known/x/y). */
static struct { int known; float x, y; } yoke_saved;
/* how far the yoke has reached each way, raw (-1..1), learned once and kept:
 * an old yoke's pots may stop short of the axis' ends (owner 2026-12-13: a
 * friend's original Star Wars yoke did not reach the screen's bottom edge) */
static struct { float xlo, xhi, ylo, yhi; } yoke_reach;
static int yoke_calibrated;     /* the calibration done (test menu or first start) */

static void ini_path(char *buf, size_t n) { snprintf(buf, n, "%s/rtj.ini", vp_save_dir()); }

static void load_settings(void)
{
    char path[1024], line[256];
    G.sound_mode = SND_MODERN;       /* the owner's choice: the modern soundtrack by default */
    G.free_play = 1;
    G.attract_sound = 1;
    G.invert_y = 0;
#ifdef _WIN32
    G.mouse = 1;
#else
    G.mouse = 0;
#endif
    G.start_shields = START_SHIELDS;
    G.mouse_sens = 100;
    G.difficulty = 1;
    G.bonus_shields = 1;
    G.jedi_mode = JEDI_INCR;               /* ESB's factory setting */
    G.view_mode = VIEW_ORIGINAL;
    G.music_volume = 100;
    G.effects_volume = 100;
    ini_path(path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char key[64], val[64];
        if (line[0] == ';' || line[0] == '#') continue;
        if (sscanf(line, " %63[a-z_] = %63s", key, val) != 2) continue;
        if (!strcmp(key, "sound_mode")) G.sound_mode = !strcmp(val, "modern") ? SND_MODERN : SND_80S;
        else if (!strcmp(key, "free_play")) G.free_play = atoi(val);
        else if (!strcmp(key, "attract_sound")) G.attract_sound = atoi(val);
        else if (!strcmp(key, "invert_y")) G.invert_y = atoi(val);
        else if (!strcmp(key, "mouse")) G.mouse = atoi(val);
        else if (!strcmp(key, "mouse_sens")) G.mouse_sens = atoi(val) < 20 ? 20 : atoi(val) > 400 ? 400 : atoi(val);
        else if (!strcmp(key, "difficulty")) G.difficulty = atoi(val) & 3;
        else if (!strcmp(key, "jedi_letters")) G.jedi_mode = atoi(val) & 3;
        else if (!strcmp(key, "bonus_shields")) G.bonus_shields = atoi(val) < 0 ? 0 : atoi(val) > 3 ? 3 : atoi(val);
        else if (!strcmp(key, "start_shields")) {
            G.start_shields = atoi(val);
            if (G.start_shields < 1) G.start_shields = 1;
            if (G.start_shields > MAX_SHIELDS) G.start_shields = MAX_SHIELDS;
        } else if (!strcmp(key, "music_volume")) {
            G.music_volume = atoi(val);
        } else if (!strcmp(key, "effects_volume")) {
            G.effects_volume = atoi(val);
        } else if (!strcmp(key, "yoke_center_known")) {
            yoke_saved.known = atoi(val);
        } else if (!strcmp(key, "yoke_center_x")) {
            yoke_saved.x = (float)atof(val);
        } else if (!strcmp(key, "yoke_center_y")) {
            yoke_saved.y = (float)atof(val);
        } else if (!strcmp(key, "yoke_calibrated")) {
            yoke_calibrated = atoi(val);
        } else if (!strcmp(key, "yoke_reach_left")) {
            yoke_reach.xlo = (float)atof(val);
        } else if (!strcmp(key, "yoke_reach_right")) {
            yoke_reach.xhi = (float)atof(val);
        } else if (!strcmp(key, "yoke_reach_low")) {
            yoke_reach.ylo = (float)atof(val);
        } else if (!strcmp(key, "yoke_reach_high")) {
            yoke_reach.yhi = (float)atof(val);
        } else if (!strcmp(key, "view_mode")) {
            G.view_mode = atoi(val);
            if (G.view_mode < 0 || G.view_mode > 2) G.view_mode = VIEW_ORIGINAL;
        }
    }
    fclose(f);
    W.view_mode = G.view_mode;
}

static void save_settings(void)
{
    char path[1024];
    ini_path(path, sizeof path);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "; Star Wars: Return of the Jedi (Atari vector style) settings\n");
    fprintf(f, "sound_mode = %s\n", G.sound_mode == SND_MODERN ? "modern" : "80s");
    fprintf(f, "free_play = %d\n", G.free_play);
    fprintf(f, "attract_sound = %d\n", G.attract_sound);
    fprintf(f, "invert_y = %d\n", G.invert_y);
    fprintf(f, "mouse = %d              ; 1: the mouse aims, left button fires\n", G.mouse);
    fprintf(f, "start_shields = %d\n", G.start_shields);
    fprintf(f, "difficulty = %d           ; 0 easy, 1 moderate, 2 hard, 3 hardest\n", G.difficulty);
    fprintf(f, "bonus_shields = %d        ; shields added after each wave, 0-3\n", G.bonus_shields);
    fprintf(f, "jedi_letters = %d         ; 0 level only, 1 level, 2 increment only, 3 increment (ESB)\n", G.jedi_mode);
    fprintf(f, "mouse_sens = %d          ; percent\n", G.mouse_sens);
    fprintf(f, "view_mode = %d\n", G.view_mode);
    fprintf(f, "music_volume = %d      ; 0-100, on top of the cabinet menu's MUSIC VOLUME\n", G.music_volume);
    fprintf(f, "effects_volume = %d    ; 0-100, on top of the cabinet menu's SOUND VOLUME\n", G.effects_volume);
    fprintf(f, "; where the yoke rests, learned (-1..1; kept from start to start)\n");
    fprintf(f, "yoke_center_known = %d\n", yoke_saved.known);
    fprintf(f, "yoke_center_x = %g\n", yoke_saved.x);
    fprintf(f, "yoke_center_y = %g\n", yoke_saved.y);
    fprintf(f, "; the yoke calibrated (test menu, CONTROLS; 0: asked for at the next start)\n");
    fprintf(f, "yoke_calibrated = %d\n", yoke_calibrated);
    fprintf(f, "; how far the yoke reaches each way, learned (raw -1..1; 0 = not yet; delete to learn again)\n");
    fprintf(f, "yoke_reach_left = %g\n", yoke_reach.xlo);
    fprintf(f, "yoke_reach_right = %g\n", yoke_reach.xhi);
    fprintf(f, "yoke_reach_low = %g\n", yoke_reach.ylo);
    fprintf(f, "yoke_reach_high = %g\n", yoke_reach.yhi);
    fclose(f);
}

/* ESB marks a high score made in a game with the JEDI bonus (all four
 * letters) as a JEDI KNIGHT (bit 7 of its first initial, RA.1:E363), a badge
 * before its rank on the roster. VectorPie's table keeps name and score
 * only, so the knights are listed in a file of their own beside it. */
static void knights_path(char *buf, size_t n) { snprintf(buf, n, "%s/jedi_knights.txt", vp_save_dir()); }

static int is_knight(const char *name, int score)
{
    char path[1024], line[64], nm[8];
    int sc;
    knights_path(path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int hit = 0;
    while (!hit && fgets(line, sizeof line, f))
        if (sscanf(line, "%3s %d", nm, &sc) == 2 && sc == score && !strncmp(nm, name, 3)) hit = 1;
    fclose(f);
    return hit;
}

static void knight_add(const char *name, int score)
{
    char path[1024];
    knights_path(path, sizeof path);
    FILE *f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "%.3s %d\n", name, score);
    fclose(f);
}

static void reset_scores(void)
{
    char path[1024];
    remove(vp_hiscore_path());
    knights_path(path, sizeof path);
    remove(path);
}

static void rebuild_roster(void)
{
    G.ntable = vp_hiscore_load(G.table);
    roster_entry all[10 + VP_HISCORE_MAX];
    int n = 0;
    for (int i = 0; i < 10; i++) all[n++] = DEF_ROSTER[i];
    for (int i = 0; i < G.ntable && i < VP_HISCORE_MAX; i++) {
        roster_entry e;
        snprintf(e.name, sizeof e.name, "%.3s", G.table[i].name);
        e.score = (int)G.table[i].score;
        e.knight = is_knight(e.name, e.score);
        all[n++] = e;
    }
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (all[j].score > all[i].score) {
                roster_entry tmp = all[i]; all[i] = all[j]; all[j] = tmp;
            }
    for (int i = 0; i < 10; i++) G.roster[i] = all[i];
}

static int roster_rank_of(int score)
{
    if (score <= 0) return -1;
    for (int i = 0; i < 10; i++)
        if (score >= G.roster[i].score) return i;
    return -1;
}

static void begin_initials_1983(int score)
{
    rebuild_roster();
    int r = roster_rank_of(score);
    if (r < 0) r = 9;
    G.hi_rank = r;
    G.hi_pos = 0;
    G.hi_cur = 0; /* INITL 0: the underline */
    G.hi_name[0] = ' '; G.hi_name[1] = ' '; G.hi_name[2] = ' '; G.hi_name[3] = 0;
    G.hi_timer = 30.0f;
    W.aimx = 0.0f; W.aimy = 0.0f;
    for (int i = 0; i < 10; i++) G.live_roster[i] = G.roster[i];
    for (int i = 9; i > r; i--) G.live_roster[i] = G.live_roster[i - 1];
    memcpy(G.live_roster[r].name, "   ", 4);
    G.live_roster[r].score = score;
    G.live_roster[r].knight = W.jedi_bonus;
}

static void fmt_commas(char *buf, size_t n, int v)
{
    if (v >= 1000000) snprintf(buf, n, "%d,%03d,%03d", v / 1000000, (v / 1000) % 1000, v % 1000);
    else if (v >= 1000) snprintf(buf, n, "%d,%03d", v / 1000, v % 1000);
    else snprintf(buf, n, "%d", v);
}

/* ---- flow & structured music ---------------------------------------------- */

static void set_state(int s) { G.state = s; G.st = 0; }

static void play_music(int track, float vol, int loop);

/* Ackbar's briefing and the fleet's jump: the briefing music (modern sound mode) */
static void play_brief_music(int lv)
{
    (void)lv;
    if (G.cur_music != MUS_BRIEF || !sfx_music_playing()) play_music(MUS_BRIEF, 1.0f, 0);
}

/* the high-score music: the owner's Ewok track (modern), the Cantina band (80s) */
static int hiscore_music(void) { return sfx_mode() == SND_MODERN ? MUS_EWOKS : MUS_CANTINA; }

static void play_music(int track, float vol, int loop)
{
    G.cur_music = track;
    sfx_music_play(track, vol, loop);
}

static void stop_level(void)
{
    LEVELS[G.level]->stop();
    fb_clear();
    boom_clear();
    score_pop_clear();
    alert_clear();
    for (int i = 0; i < MAX_LZ; i++) G.lz[i].live = 0;
}

/* ---- difficulty, as the 1983 game does it -----------------------------------
 * (Star Wars Enhanced port, game/mainline.c PHIBGN and the wrap to the next
 * Death Star): a wave's difficulty WV_HRD = its number GM_WAV + the game's
 * difficulty GM_DIF, at most 15. GM_DIF grows after every wave by GM_BMP,
 * and GM_BMP itself grows by one a wave up to 4 - but only while the wave
 * number is below 5, so that who starts on a later wave does not get the
 * steep climb of the first ones. From wave 1 that gives 0, 2, 5, 9, 14, 15...
 * The three planets of the selection start at waves 1, 3, 5 (owner
 * 2026-12-15; were 1, 2, 3 for the 1983 starting waves 1, 3, 5, so doubled
 * here: till 2026-12-19 HARD began at 9, MEDIUM at 5 (moderate); 1983 5, 3). */
static int game_hard(void)
{
    int wav = G.start_wave - 1, dif = 0, bmp = 0;
    for (int r = G.start_wave; r < W.round; r++) {
        wav++;
        if (wav < 5 && bmp < 4) bmp++;
        dif += bmp;
        if (dif > 15) dif = 15;
    }
    int h = wav + dif + G.difficulty;       /* 1983 WV.HRD = GM.WAV + GM.DIF, GM.DIF from the operator (owner, 2026-12-06: as 1983) */
    return h < 0 ? 0 : h > 15 ? 15 : h;
}

/* what the levels get as their "round": 1..6 by the difficulty (each level
 * keeps its own amounts in check; only the space wave reads W.hard itself) */
static int level_round(int hard)
{
    /* (owner 2026-12-09: slower; moderate waves 1-5 give 1, 2, 3, 4, 6, were 1, 2, 3, 5, 6) */
    static const int R[16] = { 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 4, 5, 5, 6, 6, 6 };
    return R[hard < 0 ? 0 : hard > 15 ? 15 : hard];
}

/* the view a level is played in: the walker has no ORIGINAL view any more, its
 * cockpit (more detail) stands for it, so there the views are COCKPIT and
 * EXTERIOR (owner 2026-12-11); the other levels keep all three */
static int level_view(int lv, int view)
{
    return lv == 2 && view == VIEW_ORIGINAL ? VIEW_COCKPIT : view;
}

static void begin_level(int lv)
{
    G.level = lv;
    G.mid_jingle_done = 0;
    G.stage_start_score = W.score;
    W.jedi_new = 0;
    W.alarm_bonus = 0;
    W.ds_blown = 0;
    W.finishing = 0;
    W.ext_ng = 0;
    W.cab_sill = 0.0f;
    W.fb_rel = 0;
    W.roll_in = 0;
    W.cinematic = 0;
    W.dying = 0;
    alert_y = ALERT_Y;                      /* (the forest moves them under its box) */
    jedi_y = JEDI_Y;
    W.view_mode = level_view(lv, W.demo ? VIEW_ORIGINAL : G.play_view);
    W.time = 0;
    W.hit_flash = W.shake = 0;
    W.aimx = W.aimy = 0;
    fb_clear();
    boom_clear();
    score_pop_clear();
    alert_clear();
    if (G.start_wave < 1) G.start_wave = 1;
    W.hard = game_hard();
    W.wave = W.round > G.start_wave ? W.round - 1 : G.start_wave - 1;
    W.dif = G.difficulty;
    /* shots in flight at once, as the 1983 game allows them by the difficulty
     * (TGPROB's guns 1, 1, 2, 3, 4, 5, 6; one more here, as several kinds fire) */
    /* softer (owner 2026-12-09: too many shots from wave 3; moderate gave
     * 2, 4, 7, 7, 7 over waves 1-5, now 2, 3, 4, 5, 6) */
    /* (owner 2026-12-10: medium a bit too easy now: W.hard 3-4, medium's start
     * and the second wave, one more) */
    static const int FB_MAX[16] = { 2, 2, 3, 4, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6 };
    W.fb_max = FB_MAX[W.hard];
    sfx_say_reset();
    rng_level(lv, level_round(W.hard));      /* a wave runs the same every time */
    LEVELS[lv]->start(level_round(W.hard));
    /* Play the level's opening Star Wars theme ONCE (no loop, exact 1983 Atari!) */
    int tr = LEVEL_MUSIC[lv];
    /* the speeder chase: the film's chase score in the modern sound mode
     * (sounds/music/modern/PMSPD.ogg, 40 s, outlasts the level) */
    if (lv == 0 && sfx_mode() == SND_MODERN) tr = MUS_CHASE;
    if (lv == 1 && W.round >= 2 && (W.round & 1) == 0) tr = MUS_VADER;
    /* the space battle: the owner's track in the modern mode (53 s, outlasts the level) */
    if (lv == 1 && sfx_mode() == SND_MODERN) tr = MUS_SPACEFIGHT;
    if (lv == 3 && sfx_mode() == SND_MODERN) tr = MUS_TUNNEL;
    G.level_track = tr;
    G.refill_n = 0;
    play_music(tr, W.demo ? 0.85f : 1.0f, 0);
}

static void attract_volume(void) { sfx_set_volume(G.attract_sound ? 0.90f : 0.0f); }

static void enter_page(int idx)
{
    G.page_i = idx % NPAGES;
    G.page = PAGES[G.page_i];
    G.pt = 0;
    attract_volume();
    if (G.page == PG_DEMO) {
        W.demo = 1;
        W.round = 1;
        G.start_wave = 1;
        W.score = 0;
        W.shields = START_SHIELDS;
        G.demo_end = 0;
        begin_level(G.demo_level);
        G.demo_level = (G.demo_level + 1) % 4;
    } else {
        W.demo = 0;
        /* Deliberate, calm attract music — each attract page has its signature theme;
         * after a game the game's music (Ben's theme, the high-score music) plays
         * on into the first page instead (1983: MUSTIM, no banner music then) */
        int kept = G.keep_music && sfx_music_playing();
        if (G.page == PG_SCORES) rebuild_roster();
        if (G.page == PG_ATST_MANUAL) {
            G.manual_enemy = G.manual_next;
            G.manual_next = (G.manual_next + 1) % N_MANUAL_ENEMIES;
        }
        if (kept) { /* it plays on */ }
        else if (G.page == PG_TITLE)            play_music(sfx_mode() == SND_MODERN ? MUS_ATTRACT : MUS_MAIN, 0.90f, 0);
        else if (G.page == PG_MANUAL)      play_music(MUS_WALKER, 0.78f, 0);
        else if (G.page == PG_ATST_MANUAL) play_music(MUS_VADER, 0.80f, 0);
        else if (G.page == PG_SCORES)      play_music(hiscore_music(), 0.82f, 0);
        else if (G.page == PG_SCORING)     play_music(MUS_VADER, 0.78f, 0);
        else if (G.page == PG_INSTR)       play_music(MUS_SPACE, 0.78f, 0);
    }
}

/* Seconds a page stays up (a demo piece ends earlier when its ship is lost). */
static float page_len(int page)
{
    switch (page) {
    case PG_TITLE:       return 528.0f / 20.5f;   /* 25.8 s: the 1983 banner (BANNER_FPS) and the rise in from below */
    case PG_DEMO:        return 12.0f;
    case PG_MANUAL:      return 11.0f;
    case PG_ATST_MANUAL: return 5.6f;
    case PG_SCORING:     return 10.5f;
    case PG_INSTR:       return 13.0f;
    default:             return 9.0f;
    }
}

/* ESB fades its attract pages in and out. */
static float page_fade(void)
{
    if (G.page == PG_DEMO || G.page == PG_TITLE) return 1.0f;
    float k = fminf(G.pt / 0.6f, (page_len(G.page) - G.pt) / 0.6f);
    return k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
}

static void leave_page(void)
{
    if (G.page == PG_DEMO) stop_level();
}

static void to_attract(int page)
{
    if (!G.keep_music) sfx_stop_all(0.3f);
    set_state(ST_ATTRACT);
    enter_page(page);
    G.keep_music = 0;
}

/* As in ESB: no mission card between the waves (user): the difficulty select
 * has the instructions; each wave starts straight away (Ackbar's briefing and
 * the fleet's jump stay, as ESB's Vader between its waves) */
static void start_mission(void)
{
    begin_level(G.level);
    set_state(ST_PLAY);
}

static void begin_shuttle(void);

static void launch_selected_game(int start_wave, int diff_bonus)
{
    G.play_view = G.view_mode;
    W.demo = 0;
    W.score = 0;
    W.jedi_new = 0;
    W.round = start_wave;
    jedi_new_game(G.jedi_mode, start_wave);
    G.start_wave = start_wave;
    W.shields = G.start_shields;
    G.level = 0;
    G.diff_bonus = diff_bonus;
    G.diff_bonus_pending = diff_bonus > 0 ? 1 : 0;
    G.cont_bonus = 0;
    G.chk_wave = 0;
    G.first_wave_open = 1;
    W.aimx = W.aimy = 0;
    begin_shuttle();                        /* the Tydirium to Endor, then the speeder chase */
}

static void start_game(void)
{
    G.play_view = G.view_mode;
    if (G.page == PG_DEMO) stop_level();
    sfx_stop_all(0.10f);
    sfx_set_volume(1.0f);
    W.demo = 0;
    W.score = 0;
    W.jedi_new = 0;
    W.round = 1;
    jedi_new_game(G.jedi_mode, 1);
    W.shields = G.start_shields;
    W.aimx = 0.0f; W.aimy = 0.0f;
    W.cross_x = SCR_CX; W.cross_y = SCR_CY;
    G.sel_hover = -1;
    G.sel_timer = 10.0f;
    G.man_page = 0;
    set_state(ST_SELECT);
    /* Difficulty Select: its own music (modern), the Main Theme chiptune fanfare (80s) */
    if (sfx_mode() == SND_MODERN) play_music(MUS_SELECT, 1.0f, 1);
    else play_music(MUS_MAIN, 1.0f, 0);
    sfx_fx(SMP_HELLO, -1, 1.0f, 1.0f);      /* C-3PO: "'Hello,' I think" (modern only) */
}

/* ---- controls ------------------------------------------------------------- */

#define MOUSE_SENS (G.mouse_sens / 42000.0f)  /* aim (-1..1) per mouse count (100 %: 1/420) */

/* The cabinet's yoke (as Star Wars Enhanced, platform/controls.c): its rest is
 * its middle, learned from the first reading near the middle and again while
 * it lies still on the attract pages; past a small dead zone it reaches 1.
 * The rest learned is kept in rtj.ini (yoke_center_*) and used from the
 * start on, as Star Wars Enhanced does (the SDK has no centring of its own). */
#define YOKE_REST   0.35f       /* further out at rest: it is held, not resting */
#define YOKE_STILL  0.015f      /* moving less than this ... */
#define YOKE_FRAMES 100         /* ... for this many readings: it lies still */
#define YOKE_ZONE   0.03f
/* The ends: each way the furthest the yoke has reached (yoke_reach, raw) is
 * the screen's edge, once it is at least YOKE_REACH_MIN of the way the axis
 * nominally goes (less: not pushed out yet, the nominal end). Only ever
 * widened, so pushing it to its stops once is enough, kept in rtj.ini. A
 * reach counts only when two readings running get there (no single spike).
 * YOKE_REACH_K: the edge a hair inside the stop, so it is surely reached. */
#define YOKE_REACH_MIN 0.5f
#define YOKE_REACH_K   0.97f
static struct { int centered, still, reach_dirty; float cx, cy, sx, sy, px, py; double reach_saved_t; } yk;

/* the way from the middle c to the end learned (dir -1 low, +1 high) */
static float yoke_span(float c, float end, float nominal, float dir)
{
    float s = dir * (end - c);
    return s >= YOKE_REACH_MIN * nominal ? s * YOKE_REACH_K : nominal;
}

/* what two readings running both reached: the lesser, on their common side */
static float yoke_held(float a, float b)
{
    if ((a > 0.0f) != (b > 0.0f)) return 0.0f;
    return fabsf(a) < fabsf(b) ? a : b;
}

static float yoke_recenter(float v, float c, float lo, float hi)
{
    v = v >= c ? (v - c) / yoke_span(c, hi, 1.0f - c, 1.0f) : (v - c) / yoke_span(c, lo, 1.0f + c, -1.0f);
    float m = fabsf(v);
    if (m <= YOKE_ZONE) return 0.0f;
    v = (v > 0 ? 1.0f : -1.0f) * (m - YOKE_ZONE) / (1.0f - YOKE_ZONE);
    return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v;
}

static void read_yoke(float *x, float *y, int yoke)
{
    int near = fabsf(*x) < YOKE_REST && fabsf(*y) < YOKE_REST;
    if (!yk.centered && yoke_saved.known && yoke) { /* as learned before */
        yk.cx = yoke_saved.x; yk.cy = yoke_saved.y; yk.centered = 1;
    }
    if (!yk.centered && near) { yk.cx = *x; yk.cy = *y; yk.centered = 1; }
    if (fabsf(*x - yk.sx) < YOKE_STILL && fabsf(*y - yk.sy) < YOKE_STILL) {
        if (yk.still < YOKE_FRAMES) yk.still++;
    } else { yk.sx = *x; yk.sy = *y; yk.still = 0; }
    /* (not once calibrated: the middle is then between its stops, and an
     * original yoke's spring may rest off it for long - owner 2026-12-13) */
    if (G.state == ST_ATTRACT && near && yk.still >= YOKE_FRAMES && !yoke_calibrated) {
        yk.cx += (yk.sx - yk.cx) * 0.1f;
        yk.cy += (yk.sy - yk.cy) * 0.1f;
    }
    if (yoke) {                             /* the ends it reaches, learned */
        float mx = yoke_held(*x, yk.px), my = yoke_held(*y, yk.py);
        if (mx < yoke_reach.xlo - 0.005f) { yoke_reach.xlo = mx; yk.reach_dirty = 1; }
        if (mx > yoke_reach.xhi + 0.005f) { yoke_reach.xhi = mx; yk.reach_dirty = 1; }
        if (my < yoke_reach.ylo - 0.005f) { yoke_reach.ylo = my; yk.reach_dirty = 1; }
        if (my > yoke_reach.yhi + 0.005f) { yoke_reach.yhi = my; yk.reach_dirty = 1; }
        yk.px = *x; yk.py = *y;
        if (yk.reach_dirty && G.clock - yk.reach_saved_t > 1.5f) {
            yk.reach_dirty = 0; yk.reach_saved_t = G.clock;
            save_settings();
        }
    }
    if (yk.centered) {
        float xlo = yoke ? yoke_reach.xlo : 0.0f, xhi = yoke ? yoke_reach.xhi : 0.0f;
        float ylo = yoke ? yoke_reach.ylo : 0.0f, yhi = yoke ? yoke_reach.yhi : 0.0f;
        *x = yoke_recenter(*x, yk.cx, xlo, xhi);
        *y = yoke_recenter(*y, yk.cy, ylo, yhi);
    }
    /* kept for the next start as soon as it is known, or has moved (a
     * cabinet is switched off, not shut down) */
    if (yoke && yk.centered && (!yoke_saved.known || fabsf(yk.cx - yoke_saved.x) > 0.01f ||
                        fabsf(yk.cy - yoke_saved.y) > 0.01f)) {
        yoke_saved.known = 1; yoke_saved.x = yk.cx; yoke_saved.y = yk.cy;
        save_settings();
    }
}

static void read_aim(vp_input *in, float dt)
{
    /* the yoke by its name, read directly; else the cabinet's stick action */
    int yj = vp_input_yoke(in);
    float ax = yj >= 0 ? vp_input_joy_axis(in, yj, 0) : vp_input_axis(in, "p1_stickx");
    float ay = yj >= 0 ? vp_input_joy_axis(in, yj, 1) : vp_input_axis(in, "p1_sticky");
    read_yoke(&ax, &ay, yj >= 0);
    /* a stick's up is its low end; the yoke read directly the other way round
     * (on the cabinet the sight went the wrong way up and down, 2026-12-04) */
    if (yj < 0) ay = -ay;
    if (G.invert_y) ay = -ay;
    int dig = 0;
    float dx = 0, dy = 0;
    /* the digital ways only while the yoke rests: the cabinet's p1_left ... are
     * the yoke's own axes past half (advmame.rc), and would jump the sight */
    int analog = fabsf(ax) >= 0.01f || fabsf(ay) >= 0.01f;
    if (!analog) {
        if (vp_input_held(in, "p1_left"))  { dx = -1; dig = 1; }
        if (vp_input_held(in, "p1_right")) { dx = 1;  dig = 1; }
        if (vp_input_held(in, "p1_up"))    { dy = 1;  dig = 1; }
        if (vp_input_held(in, "p1_down"))  { dy = -1; dig = 1; }
    }
    /* the mouse moves the crosshair like a pointer: it stays where it is put
     * (no spring to the middle) until the stick or the keys take over */
    if (G.mouse) {
        int mx = vp_input_delta(in, "p1_trackballx");
        int my = vp_input_delta(in, "p1_trackbally");
        if (dig || fabsf(ax) >= 0.01f || fabsf(ay) >= 0.01f) G.mouse_aim = 0;
        else if (mx || my) G.mouse_aim = 1;
        if (G.mouse_aim) {
            W.aimx += (float)mx * MOUSE_SENS;
            W.aimy += (float)my * (G.invert_y ? MOUSE_SENS : -MOUSE_SENS);
        }
    }
    if (G.mouse_aim) {
        /* the mouse has it */
    } else if (dig || (yj < 0 && fabsf(ax) < 0.01f && fabsf(ay) < 0.01f)) {
        /* (the yoke always sets the sight, also in its middle: resting there
         * it left the initials' sight where it began, owner 2026-12-05) */
        float rate = 2.4f * dt;
        if (dx != 0) W.aimx += dx * rate;
        else if (G.state == ST_PLAY) W.aimx -= W.aimx * 1.5f * dt;
        if (dy != 0) W.aimy += dy * rate;
        else if (G.state == ST_PLAY) W.aimy -= W.aimy * 1.5f * dt;
    } else {
        float k = 1.0f - expf(-18.0f * dt);
        W.aimx += (ax - W.aimx) * k;
        W.aimy += (ay - W.aimy) * k;
    }
    if (W.aimx < -1) W.aimx = -1;
    if (W.aimx > 1) W.aimx = 1;
    if (W.aimy < -1) W.aimy = -1;
    if (W.aimy > 1) W.aimy = 1;
    W.cross_x = SCR_CX + W.aimx * 1750.0f;
    W.cross_y = SCR_CY + W.aimy * 1550.0f;
}

/* the menu's input test: the sight exactly as the game aims */
static void menu_aim(vp_input *in, float dt, float *x, float *y)
{
    read_aim(in, dt);
    *x = W.aimx; *y = W.aimy;
}

/* every button fires, as on the 1983 cabinet; only in the core run do the
 * thumb buttons roll the ship instead (the speeder chase's jammer on them is
 * gone: the scouts' signals are shot, owner 2026-12-14) */
static int thumbs_fire(void) { return G.level != 3 || W.demo; }

static int fire_wanted(vp_input *in)
{
#ifdef _WIN32
    return menu_fire_held(in, thumbs_fire());     /* the PC: held fires on */
#else
    /* the cabinet: one shot per press, as 1983, but as fast as one taps: a
     * press inside the short cooldown is kept and fires right after it */
    int p = menu_fire_presses(in, thumbs_fire());     /* each button its own presses */
    G.fire_queue += p;
    if (G.fire_queue > 2) G.fire_queue = 2;
    return G.fire_queue > 0;
#endif
}

/* the most shields a game can hold: as many as it starts with, as 1983
 * (ADCGAS: "MAX ALLOWABLE GAS IS STARTING AMOUNT"; owner 2026-12-14: at 9
 * the gauge touches the words left and right of it) */
static int shield_cap(void)
{
    return G.start_shields < MAX_SHIELDS ? G.start_shields : MAX_SHIELDS;
}

float gauge_under(float half_w)
{
    const float GX = 4096.0f / 1020.0f, GY = 4096.0f / 1212.0f;    /* as draw_hud's gauge */
    int m = W.shields > shield_cap() ? W.shields : shield_cap();
    if (m > MAX_SHIELDS) m = MAX_SHIELDS;
    float u = half_w / (30.0f * GX);                       /* the wings' depth there, in shields */
    float dep = (float)m < u ? (float)m : u;
    float wing = 2048.0f + (558.0f - dep * 15.0f) * GY;
    float title = 2048.0f + (558.0f + 456.0f - 552.0f) * GY;      /* SHIELD's foot */
    float y = fminf(wing, title) - 45.0f;
    if (jedi_force_on()) y = fminf(y, 3480.0f - 45.0f);   /* the Force's box in the gauge's place */
    return y;
}

static int fire_pressed(vp_input *in)
{
    return vp_input_pressed(in, FN_NAME[FN_FIRE]) || vp_input_pressed(in, "start1");
}

/* any button: fire, the thumbs (as bound) or START - skips the scenes
 * between the levels (owner 2026-12-13: all buttons must skip them) */
static int skip_pressed(vp_input *in)
{
    return fire_pressed(in) || menu_fire_presses(in, 1) > 0;
}

/* how soon a scene can be skipped (owner 2026-12-15: 2 s "still too long if
 * one does not want to see them"; a moment, so the press that ended what came
 * before does not skip it unseen) */
#define SKIP_AFTER 0.3f

static void autopilot(float dt, int *fire)
{
    const level_api *lv = LEVELS[G.level];
    float sx = SCR_CX, sy = SCR_CY;
    int has = fb_threat(&sx, &sy) || lv->target(&sx, &sy);
    float tx = has ? (sx - SCR_CX) / 1700.0f : 0.0f;
    float ty = has ? (sy - SCR_CY) / 1400.0f : 0.0f;
    lv->pilot(&tx, &ty);
    if (tx < -1) tx = -1;
    if (tx > 1) tx = 1;
    if (ty < -1) ty = -1;
    if (ty > 1) ty = 1;
    float k = 1.0f - expf(-7.0f * dt);
    W.aimx += (tx - W.aimx) * k;
    W.aimy += (ty - W.aimy) * k;
    float ex = W.cross_x - sx, ey = W.cross_y - sy;
    *fire = has && ex * ex + ey * ey < 155.0f * 155.0f;
}

/* ---- Atari QuadraScan converging lasers ----------------------------------- */

static void fire_laser(void)
{
    int i, old = 0;                             /* a free beam, else the oldest one */
    for (i = 0; i < MAX_LZ; i++) {
        if (!G.lz[i].live) break;
        if (G.lz[i].t > G.lz[old].t) old = i;
    }
    if (i == MAX_LZ) i = old;
    G.lz[i].live = 1;
    G.lz[i].t = 0;
    G.lz[i].done = 0;
    G.lz[i].hit = 0;
    G.lz[i].tx = W.cross_x;
    G.lz[i].ty = W.cross_y;
    static int next_gun;
    G.lz[i].gun = next_gun++ & 1;
    /* the Falcon's shot rings out long (owner, 2026-12-07): the next one cuts
     * it, so only a single shot is heard to its end */
    static vp_voice falc_v, bike_v;
    if (W.vehicle == VEH_FALCON) {
        sfx_stop(falc_v, 0.03f);
        falc_v = sfx_fx(SMP_FALCON_GUN, SFX_LASER, 0.55f, 0.95f + 0.1f * fxrnd());
    } else if (W.vehicle == VEH_BIKE) {
        /* the owner's speeder shots (2026-12-16): the two in turn (a take is
         * never picked twice running), the next cutting the one before; the
         * last rings out whole */
        sfx_stop(bike_v, 0.04f);
        bike_v = sfx_fx(SMP_BIKE_GUN, SFX_LASER, 0.95f, 1.0f);   /* louder (owner 2026-12-18) */
    } else
        sfx_fx(W.vehicle == VEH_ATST ? SMP_ATST_GUN : SMP_BIKE_GUN, SFX_LASER, 0.55f, 0.95f + 0.1f * fxrnd());
}

static void update_lasers(float dt)
{
    for (int i = 0; i < MAX_LZ; i++) {
        laser *l = &G.lz[i];
        if (!l->live) continue;
        l->t += dt;
        if (!l->done && l->t >= LZ_ARRIVE) {    /* judged when the beams arrive */
            l->done = 1;
            l->hit = fb_shoot(l->tx, l->ty) || LEVELS[G.level]->shoot(l->tx, l->ty);
        }
        if (l->t > LZ_ARRIVE + LZ_SPLASH) l->live = 0;
    }
}

static void draw_lasers(vp_dvg *d)
{
    /* pure, saturated colours as ESB's (blue from the guns going cyan; seen
     * in its program, esbrun), not the mixed tones before: they looked pale
     * beside the 1983 / ESB shots (owner, 2026-12-05) */
    static const int fc[4][3] = {
        {   0,  40, 255 }, {   0, 170, 255 }, {   0, 255, 255 }, { 190, 255, 255 }
    };
    static const int lc[4][3] = {               /* the bikes' and the walker's: red going yellow */
        { 255,   0,   0 }, { 255, 110,   0 }, { 255, 230,   0 }, { 255, 255, 190 }
    };
    for (int i = 0; i < MAX_LZ; i++) {
        laser *l = &G.lz[i];
        if (!l->live) continue;
        float gx[4], gy[4];
        int ng = 2;
        if (W.view_mode == VIEW_EXTERNAL && W.ext_ng > 0) {
            ng = W.ext_ng;
            for (int k = 0; k < ng; k++) { gx[k] = W.ext_gx[k]; gy[k] = W.ext_gy[k]; }
        } else if (W.gun_style == 1) {
            gx[0] = 1800; gx[1] = 2296; gy[0] = gy[1] = 390;
            ng = 2;
        } else if (W.gun_style == 2 && W.view_mode == VIEW_ORIGINAL) {
            /* the bike's ORIGINAL view: the shots leave the cannon on its nose
             * (owner 2026-12-11); sway, bob and steering as lvl_forest.c draws it */
            bike_view_muzzle(W.aimx * 220.0f, 25.0f * sinf(W.time * 7.0f) + W.aimy * 160.0f, W.aimx, &gx[0], &gy[0]);
            ng = 1;
        } else if (W.gun_style == 2) {
            float ox = W.aimx * 220.0f, oy = W.aimy * 160.0f;
            gx[0] = 1720 + ox; gx[1] = 2376 + ox; gy[0] = gy[1] = 260 + oy;
            ng = 2;
        } else {
            float ox = -W.aimx * 150.0f, oy = -W.aimy * 90.0f;
            gx[0] = SCR_CX - 760.0f + ox; gy[0] = 840.0f + oy;
            gx[1] = SCR_CX + 760.0f + ox; gy[1] = 840.0f + oy;
            gx[2] = SCR_CX - 620.0f + ox; gy[2] = 720.0f + oy;
            gx[3] = SCR_CX + 620.0f + ox; gy[3] = 720.0f + oy;
            ng = 4;
        }
        if (W.gun_style != 0) {
            /* ESB (seen in MAME frame by frame, owner 2026-12-08): one straight
             * beam from one gun, the guns taking turns, the whole way to the
             * sight at once; bright, then its colour, then dark while its near
             * end draws in to the target; gone in ~0.14 s. Where it strikes a
             * small yellow ring opens and fades. (Space and the core run keep
             * 1983's converging bolts.) */
            static const int bc[2][3][3] = {
                { { 200, 255, 200 }, {   0, 255,   0 }, {   0, 120,   0 } },   /* the walker: green */
                { { 255, 255, 190 }, { 255, 120,   0 }, { 170,   0,   0 } },   /* the bike: red */
            };
            const int (*c)[3] = bc[W.gun_style == 1 ? 0 : 1];
            int g = ng >= 2 ? l->gun : 0;
            if (l->t < 0.14f) {
                int ph = l->t < 0.04f ? 0 : l->t < 0.08f ? 1 : 2;
                float near_u = ph < 2 ? 0.0f : 0.85f * (l->t - 0.08f) / 0.06f;
                color2(d, c[ph][0], c[ph][1], c[ph][2], 1.0f);
                int jr, jg, jb;
                if (jedi_cycle_rgb(ph, &jr, &jg, &jb)) color2(d, jr, jg, jb, 1.0f);
                /* the walker's cockpit hides the guns under its window: the
                 * beam shows from the sill up (owner, 2026-12-13) */
                if (W.gun_style == 1 && W.cab_sill > 0.0f && l->ty > W.cab_sill && gy[g] < W.cab_sill)
                    near_u = fmaxf(near_u, (W.cab_sill - gy[g]) / (l->ty - gy[g]));
                float x0 = gx[g] + (l->tx - gx[g]) * near_u, y0 = gy[g] + (l->ty - gy[g]) * near_u;
                line2(d, x0, y0, l->tx, l->ty);
                if (ph == 0) line2(d, x0 + 10, y0 + 6, l->tx, l->ty);
            }
            if (l->t >= LZ_ARRIVE) {
                float u = (l->t - LZ_ARRIVE) / LZ_SPLASH, rr = 45.0f + 50.0f * u;
                color2(d, 255, 235, 50, 1.0f - 0.7f * u);
                for (int k = 0; k < 10; k++) {
                    float a0 = 0.6283f * k, a1 = 0.6283f * (k + 1);
                    line2(d, l->tx + rr * ASPECT * cosf(a0), l->ty + rr * sinf(a0),
                             l->tx + rr * ASPECT * cosf(a1), l->ty + rr * sinf(a1));
                }
            }
            continue;
        }
        int step = (int)(l->t / LZ_STEP);
        if (step < 4) {
            float near_u = 1.0f - 1.0f / (float)(1 << step);
            float far_u  = 1.0f - 1.0f / (float)(1 << (step + 2));
            if (W.gun_style == 0)      color2(d, fc[step][0], fc[step][1], fc[step][2], 1.0f);
            else if (W.gun_style == 1) color2(d, step & 1 ? 170 : 0, 255, step & 1 ? 60 : 0, 1.0f);
            else                       color2(d, lc[step][0], lc[step][1], lc[step][2], 1.0f);
            int jr, jg, jb;             /* ESB (RA.0:B7A5): the Force / a letter won: cycling colours */
            if (jedi_cycle_rgb(step, &jr, &jg, &jb)) color2(d, jr, jg, jb, 1.0f);
            for (int g = 0; g < ng; g++) {
                float x0 = gx[g] + (l->tx - gx[g]) * near_u;
                float y0 = gy[g] + (l->ty - gy[g]) * near_u;
                float x1 = gx[g] + (l->tx - gx[g]) * far_u;
                float y1 = gy[g] + (l->ty - gy[g]) * far_u;
                line2(d, x0, y0, x1, y1);
                line2(d, x0 + 10, y0 + 6, x1 + 3, y1 + 2);
            }
        } else {
            float k = 1.0f - (l->t - LZ_ARRIVE) / LZ_SPLASH;
            color2(d, 255, 225, 110, k);
            for (int q = 0; q < 4; q++) {
                float sx = (q & 1) ? 1.0f : -1.0f, sy = (q & 2) ? 1.0f : -1.0f;
                for (int s = 0; s < 2; s++) {
                    float a0 = 30 + 60 * fxrnd(), a1 = 95 + 115 * fxrnd();
                    float b0 = 30 + 60 * fxrnd(), b1 = 95 + 115 * fxrnd();
                    line2(d, l->tx + sx * a0, l->ty + sy * b0, l->tx + sx * a1, l->ty + sy * b1);
                }
            }
        }
    }
}

/* ---- HUD & shared 2D vector helpers --------------------------------------- */

#define HUD_BOTTOM 3540.0f

static void text(vp_dvg *d, const char *s, float x, float y, float h, int align)
{
    vp_text(d, s, x, y, h, align);
}

/* ---- the yoke's calibration ------------------------------------------------ *
 * In the test menu (CONTROLS, YOKE CALIBRATION) and at the first start with a
 * yoke not yet calibrated (owner 2026-12-13). Two parts, each tried out and
 * then CONFIRM or REPEAT (owner 2026-12-14: in case one pressed wrong):
 *  1. the stick: push it to its four stops (each way ticks off once past
 *     CAL_PAST), let go (resting still: the stops are done; the middle is
 *     halfway between them, not where the spring leaves it); then a sight
 *     moves as the game will take the yoke, a fire button goes on;
 *  2. the buttons: front left, front right, thumb left, thumb right, each
 *     asked for in words and pressed in turn (one already taken is refused);
 *     then the four as boxes (front on top, thumbs below), each pressed once
 *     to see it, and CONFIRM / REPEAT at once.
 * CONFIRM or REPEAT with the yoke (or the arrows) left / right, any button to
 * take it. Nothing is kept before the last CONFIRM: then the stick's middle
 * and ends go to rtj.ini (yoke_saved, yoke_reach, yoke_calibrated; the middle
 * stays, read_yoke only ever widens the ends) and the buttons to controls.ini
 * (fire: both front buttons, roll left / right: the thumbs; the keyboard's and
 * the mouse's as in the yoke standard). Leaving before (Backspace in the menu;
 * at the first start START while at the stops, or CAL_IDLE untouched) keeps
 * what was there. */
#define CAL_PAST  0.4f          /* raw: a way pushed far enough out to count */
#define CAL_STILL 45            /* readings resting still: it was let go */
#define CAL_IDLE  60.0f         /* s untouched at the first start: on to the game (asked again next start) */
#define CAL_BTNS  12            /* the yoke's buttons looked at (cal_btn1 .. : yoke_button1 ..) */
enum { CP_SWEEP, CP_LETGO, CP_STICK_TEST, CP_STICK_ASK, CP_BTN, CP_BTN_TEST, CP_BTN_ASK, CP_DONE };
static struct {
    int   phase;
    int   still, have;          /* readings resting; a yoke there */
    float lo_x, hi_x, lo_y, hi_y, px, py, sx, sy, x, y, idle, t;
    float mx, my;               /* the middle found (from CP_STICK_TEST on) */
    float pt, sweep_t;          /* s in this phase; s since the stops were begun */
    int   ways;                 /* test: the ways reached (bit 0 left, 1 right, 2 raw low, 3 raw high) */
    int   btn[4], nbtn, seen;   /* the buttons (front l, front r, thumb l, thumb r); tested */
    int   sel, sel_lock;        /* 0 CONFIRM, 1 REPEAT; the yoke must come back before the next */
    float taken_t;              /* "THAT BUTTON IS TAKEN" */
    int   round;                /* test_calib: which time round */
} cal;
static char cal_probe[CAL_BTNS][12];
static vp_input *cal_in;        /* for the drawing: the buttons held */

/* once at init: an action for each of the yoke's buttons, to see which one is pressed */
static void calib_probes(vp_input *in)
{
    char ctl[24];
    for (int b = 0; b < CAL_BTNS; b++) {
        snprintf(cal_probe[b], sizeof cal_probe[b], "cal_btn%d", b + 1);
        snprintf(ctl, sizeof ctl, "yoke_button%d", b + 1);
        vp_input_define(in, cal_probe[b], ctl);
    }
}

static void calib_phase(int p) { cal.phase = p; cal.pt = 0.0f; cal.sel = 0; cal.sel_lock = 1; }

static void calib_sweep(void)           /* (again) from the stops */
{
    int round = cal.round;
    memset(&cal, 0, sizeof cal);
    cal.round = round;
    calib_phase(CP_SWEEP);
}

static void calib_begin(void) { memset(&cal, 0, sizeof cal); calib_sweep(); }

#define CAL_AT(s) (cal.pt >= (s) && cal.pt - dt < (s))     /* test_calib: the moment s in the phase */

/* the yoke's raw reading; test_calib: a made-up yoke whose low end stops at
 * -0.80, swept round to its stops and let go, moved round in the test, pushed
 * right once to pick REPEAT */
static int calib_raw(vp_input *in, float *x, float *y)
{
    if (G.test_calib) {
        float t = cal.phase <= CP_LETGO ? cal.sweep_t : cal.pt, a = t * 5.0f, r = fminf(1.0f, t / 2.0f);
        int moving = (cal.phase <= CP_LETGO && t < 5.0f) || (cal.phase == CP_STICK_TEST && t > 0.3f && t < 1.6f);
        if (cal.phase == CP_STICK_TEST) r = 1.0f;
        *x = moving ? 0.92f * r * cosf(a) : 0.04f;
        *y = moving ? r * sinf(a) * (sinf(a) < 0.0f ? 0.80f : 0.95f) : -0.03f;
        if (cal.phase == CP_STICK_ASK && cal.round == 0 && t > 0.4f && t < 0.8f) *x = 0.9f;
        return 1;
    }
    int yj = vp_input_yoke(in);
    if (yj < 0) return 0;
    *x = vp_input_joy_axis(in, yj, 0);
    *y = vp_input_joy_axis(in, yj, 1);
    return 1;
}

/* a button pressed now: the yoke's 1 .., 0 another (START, Enter, the
 * keyboard's fire), -1 none; test_calib: pressed as scripted */
static int calib_press(vp_input *in, float dt)
{
    if (G.test_calib) {
        static const int ORDER[4] = { 2, 1, 4, 3 };
        switch (cal.phase) {
        case CP_STICK_TEST: return CAL_AT(2.0f) ? 1 : -1;
        case CP_STICK_ASK:  return CAL_AT(cal.round == 0 ? 1.2f : 0.8f) ? 2 : -1;
        case CP_BTN:        if (cal.nbtn == 1 && CAL_AT(0.3f)) return 2;   /* taken: refused */
                            return CAL_AT(0.6f) ? ORDER[cal.nbtn] : -1;
        case CP_BTN_TEST:   for (int k = 0; k < 4; k++) if (CAL_AT(0.4f + 0.4f * k)) return ORDER[k];
                            return -1;
        case CP_BTN_ASK:    return CAL_AT(0.6f) ? 3 : -1;
        default:            return -1;
        }
    }
    for (int b = 0; b < CAL_BTNS; b++)
        if (vp_input_pressed(in, cal_probe[b])) return b + 1;
    if (vp_input_pressed(in, "start1") || vp_input_menu_confirm(in) || vp_input_pressed(in, FN_NAME[FN_FIRE])) return 0;
    return -1;
}

static int calib_past(int way)          /* 0 left, 1 right, 2 down (raw low), 3 up */
{
    return way == 0 ? cal.lo_x < -CAL_PAST : way == 1 ? cal.hi_x > CAL_PAST :
           way == 2 ? cal.lo_y < -CAL_PAST : cal.hi_y > CAL_PAST;
}

/* the yoke as the game will take it, with what was found (-1 .. 1) */
static void calib_aim(float *ax, float *ay)
{
    *ax = yoke_recenter(cal.x, cal.mx, cal.lo_x, cal.hi_x);
    *ay = yoke_recenter(cal.y, cal.my, cal.lo_y, cal.hi_y);
}

/* CONFIRM / REPEAT: the yoke left / right (once back near the middle, the
 * next), or the arrows */
static void calib_choose(vp_input *in)
{
    float ax, ay;
    calib_aim(&ax, &ay);
    if (cal.sel_lock) { if (fabsf(ax) < 0.25f) cal.sel_lock = 0; }
    else if (ax < -0.5f) { cal.sel = 0; cal.sel_lock = 1; sfx_play(SFX_TICK, 0.4f, 1.0f); }
    else if (ax > 0.5f)  { cal.sel = 1; cal.sel_lock = 1; sfx_play(SFX_TICK, 0.4f, 1.0f); }
    if (!G.test_calib && vp_input_menu_left_pressed(in))  cal.sel = 0;
    if (!G.test_calib && vp_input_menu_right_pressed(in)) cal.sel = 1;
}

/* the last CONFIRM: keep it all */
static void calib_keep(vp_input *in)
{
    char fire[96], rl[48], rr[48];
    snprintf(fire, sizeof fire, "yoke_button%d+yoke_button%d+key_Left_Ctrl+mouse_left", cal.btn[0], cal.btn[1]);
    snprintf(rl, sizeof rl, "yoke_button%d+key_Left_Alt", cal.btn[2]);   /* (not p1_button2: menu.c drop_pad_buttons) */
    snprintf(rr, sizeof rr, "yoke_button%d+key_Space", cal.btn[3]);
    if (G.test_calib) {
        printf("rtj: test: calibrated: middle %+.3f %+.3f, left %+.3f right %+.3f low %+.3f high %+.3f; "
               "raw -0.80 low -> %+.3f; fire = %s, roll_left = %s, roll_right = %s\n",
               cal.mx, cal.my, cal.lo_x, cal.hi_x, cal.lo_y, cal.hi_y,
               yoke_recenter(-0.80f, cal.my, cal.lo_y, cal.hi_y), fire, rl, rr);
        return;
    }
    yoke_reach.xlo = cal.lo_x; yoke_reach.xhi = cal.hi_x;
    yoke_reach.ylo = cal.lo_y; yoke_reach.yhi = cal.hi_y;
    yoke_saved.known = 1; yoke_saved.x = cal.mx; yoke_saved.y = cal.my;
    yk.cx = cal.mx; yk.cy = cal.my; yk.centered = 1;
    yoke_calibrated = 1;
    save_settings();
    vp_input_set(in, FN_NAME[FN_FIRE], fire);
    vp_input_set(in, FN_NAME[FN_ROLL_LEFT], rl);
    vp_input_set(in, FN_NAME[FN_ROLL_RIGHT], rr);
    vp_input_save(in, NULL);
    menu_fire_parts(in);
}

/* a step; 1: leave (done, or, first, skipped by START at the stops or left
 * untouched) */
static int calib_step(vp_input *in, float dt, int first)
{
    float x = 0.0f, y = 0.0f;
    cal_in = in;
    cal.t += dt; cal.pt += dt; cal.sweep_t += dt;
    if (cal.taken_t > 0.0f) cal.taken_t -= dt;
    if (cal.phase == CP_DONE) return cal.pt > 1.5f;
    int press = calib_press(in, dt);
    cal.have = calib_raw(in, &x, &y);
    if (!cal.have) {                    /* no yoke: nothing to calibrate */
        cal.idle += dt;
        return press >= 0 || (first && cal.idle > 3.0f);
    }
    cal.x = x; cal.y = y;
    if (fabsf(x - cal.sx) < YOKE_STILL && fabsf(y - cal.sy) < YOKE_STILL) {
        if (cal.still < CAL_STILL) cal.still++;
        cal.idle += dt;
    } else { cal.sx = x; cal.sy = y; cal.still = 0; cal.idle = 0.0f; }
    if (press >= 0) cal.idle = 0.0f;
    if (first && cal.idle > CAL_IDLE) return 1;

    switch (cal.phase) {
    case CP_SWEEP: case CP_LETGO: {      /* the ends: two readings running (no spike) */
        float mx = yoke_held(x, cal.px), my = yoke_held(y, cal.py);
        cal.lo_x = fminf(cal.lo_x, mx); cal.hi_x = fmaxf(cal.hi_x, mx);
        cal.lo_y = fminf(cal.lo_y, my); cal.hi_y = fmaxf(cal.hi_y, my);
        cal.px = x; cal.py = y;
        if (cal.phase == CP_SWEEP && first && vp_input_pressed(in, "start1")) return 1;
        if (cal.phase == CP_SWEEP && calib_past(0) && calib_past(1) && calib_past(2) && calib_past(3)) {
            calib_phase(CP_LETGO);
            sfx_play(SFX_TICK, 0.6f, 1.2f);
        }
        if (cal.phase == CP_LETGO && cal.still >= CAL_STILL && fabsf(x) < YOKE_REST && fabsf(y) < YOKE_REST) {
            /* the middle: halfway between the stops, not where it rests (an
             * original yoke's spring does not centre it well, owner 2026-12-13) */
            cal.mx = 0.5f * (cal.lo_x + cal.hi_x); cal.my = 0.5f * (cal.lo_y + cal.hi_y);
            cal.ways = 0;
            calib_phase(CP_STICK_TEST);
            sfx_play(SFX_TICK, 0.6f, 1.6f);
        }
        break;
    }
    case CP_STICK_TEST: {
        float ax, ay;
        calib_aim(&ax, &ay);
        if (ax < -0.9f) cal.ways |= 1;
        if (ax >  0.9f) cal.ways |= 2;
        if (ay < -0.9f) cal.ways |= 4;
        if (ay >  0.9f) cal.ways |= 8;
        if (press >= 0) { calib_phase(CP_STICK_ASK); sfx_play(SFX_TICK, 0.6f, 1.2f); }
        break;
    }
    case CP_STICK_ASK:
        calib_choose(in);
        if (press >= 0) {
            if (cal.sel) { cal.round++; calib_sweep(); }
            else { cal.nbtn = 0; calib_phase(CP_BTN); }
            sfx_play(SFX_TICK, 0.6f, 1.6f);
        }
        break;
    case CP_BTN:
        if (press > 0) {
            int k;
            for (k = 0; k < cal.nbtn && cal.btn[k] != press; k++) { }
            if (k < cal.nbtn) { cal.taken_t = 1.2f; sfx_play(SFX_TICK, 0.5f, 0.6f); }
            else {
                cal.btn[cal.nbtn++] = press;
                cal.pt = 0.0f;
                cal.taken_t = 0.0f;
                sfx_play(SFX_TICK, 0.6f, 1.2f + 0.1f * cal.nbtn);
                if (cal.nbtn == 4) { cal.seen = 0; calib_phase(CP_BTN_TEST); }
            }
        }
        break;
    case CP_BTN_TEST:
        for (int k = 0; k < 4; k++)
            if (press > 0 && cal.btn[k] == press && !(cal.seen & 1 << k)) {
                cal.seen |= 1 << k;
                sfx_play(SFX_TICK, 0.6f, 1.2f + 0.1f * k);
            }
        if (cal.seen == 15) calib_phase(CP_BTN_ASK);
        break;
    case CP_BTN_ASK:
        calib_choose(in);
        if (press >= 0) {
            if (cal.sel) { cal.round++; cal.nbtn = 0; calib_phase(CP_BTN); }
            else { calib_keep(in); calib_phase(CP_DONE); }
            sfx_play(SFX_TICK, 0.6f, 1.6f);
        }
        break;
    }
    return 0;
}

static void calib_rect(vp_dvg *d, float x0, float y0, float x1, float y1)
{
    line2(d, x0, y0, x1, y0); line2(d, x1, y0, x1, y1);
    line2(d, x1, y1, x0, y1); line2(d, x0, y1, x0, y0);
}

/* CONFIRM  REPEAT, the one chosen bright in a box */
static void calib_draw_ask(vp_dvg *d)
{
    static const char *const OPT[2] = { "CONFIRM", "REPEAT" };
    color2(d, 255, 255, 255, 1.0f);
    text(d, "IS IT ALL RIGHT?", SCR_CX, 560, 75, VP_TEXT_CENTER);
    for (int i = 0; i < 2; i++) {
        float cx = SCR_CX + (i ? 520.0f : -520.0f);
        if (cal.sel == i) {
            color2(d, 255, 230, 40, 1.0f);
            calib_rect(d, cx - 360, 300, cx + 360, 440);
        } else color2(d, 120, 120, 120, 1.0f);
        text(d, OPT[i], cx, 335, 75, VP_TEXT_CENTER);
    }
}

static void calib_draw(vp_dvg *d, int first)
{
    char s[64];
    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 200, 200, 60, 1.0f);
    text(d, cal.phase >= CP_BTN && cal.phase < CP_DONE ? "YOKE CALIBRATION  -  BUTTONS" :
            cal.phase < CP_BTN ? "YOKE CALIBRATION  -  STICK" : "YOKE CALIBRATION", SCR_CX, 3650, 90, VP_TEXT_CENTER);
    if (cal.phase == CP_DONE) {
        color2(d, 80, 230, 80, 1.0f);
        text(d, "CALIBRATION DONE", SCR_CX, 1950, 110, VP_TEXT_CENTER);
        return;
    }
    if (!cal.have) {
        color2(d, 255, 255, 255, 1.0f);
        text(d, "NO YOKE FOUND", SCR_CX, 1950, 90, VP_TEXT_CENTER);
    } else if (cal.phase < CP_BTN) {
        const float bx = SCR_CX, by = 1950, bw = 1000, bh = 1000;
        float fy = G.invert_y ? -1.0f : 1.0f;   /* up on the screen as the sight goes */
        int test = cal.phase >= CP_STICK_TEST;
        /* the axis' whole way (grey), the way reached (cyan), the yoke now:
         * raw while at the stops, as the game takes it in the test */
        color2(d, 120, 120, 120, 1.0f);
        calib_rect(d, bx - bw, by - bh, bx + bw, by + bh);
        if (!test) {
            color2(d, 60, 255, 255, 1.0f);
            calib_rect(d, bx + cal.lo_x * bw, by + cal.lo_y * bh * fy, bx + cal.hi_x * bw, by + cal.hi_y * bh * fy);
        }
        float px = cal.x, py = cal.y;
        if (test) calib_aim(&px, &py);
        float cx = bx + px * bw, cy = by + py * bh * fy;
        color2(d, 255, 255, 255, 1.0f);
        line2(d, cx - 90, cy, cx + 90, cy);
        line2(d, cx, cy - 90, cx, cy + 90);
        /* each way green once reached (at the stops: past CAL_PAST; in the test: to the edge) */
        static const char *const WAY[4] = { "LEFT", "RIGHT", "DOWN", "UP" };
        for (int w = 0; w < 4; w++) {
            int past = test ? (cal.ways >> w) & 1 : calib_past(w);
            int shown = w < 2 ? w : (fy > 0.0f ? w : 5 - w);   /* raw low is down unless inverted */
            if (past) color2(d, 80, 230, 80, 1.0f); else color2(d, 140, 140, 140, 1.0f);
            if (shown == 0) text(d, WAY[w], bx - bw - 80, by - 35, 70, VP_TEXT_RIGHT);
            if (shown == 1) text(d, WAY[w], bx + bw + 80, by - 35, 70, VP_TEXT_LEFT);
            if (shown == 2) text(d, WAY[w], bx, by - bh - 150, 70, VP_TEXT_CENTER);
            if (shown == 3) text(d, WAY[w], bx, by + bh + 80, 70, VP_TEXT_CENTER);
        }
        color2(d, 255, 255, 255, 1.0f);
        if (cal.phase == CP_SWEEP) text(d, "PUSH THE YOKE TO ALL FOUR STOPS", SCR_CX, 560, 75, VP_TEXT_CENTER);
        if (cal.phase == CP_LETGO) text(d, "NOW LET GO OF THE YOKE", SCR_CX, 560, 75, VP_TEXT_CENTER);
        if (cal.phase == CP_STICK_TEST) {
            text(d, "TRY IT IN ALL DIRECTIONS", SCR_CX, 560, 75, VP_TEXT_CENTER);
            text(d, "THEN PRESS A FIRE BUTTON", SCR_CX, 380, 75, VP_TEXT_CENTER);
        }
        if (cal.phase == CP_STICK_ASK) calib_draw_ask(d);
    } else if (cal.phase == CP_BTN) {
        /* the buttons asked for in words only, one after another (owner
         * 2026-12-14: the boxes while laying out were not clear) */
        static const char *const ASK[4] = { "FRONT BUTTON LEFT", "FRONT BUTTON RIGHT",
                                             "THUMB BUTTON LEFT", "THUMB BUTTON RIGHT" };
        color2(d, 255, 255, 255, 1.0f);
        text(d, "PLEASE PRESS", SCR_CX, 2300, 100, VP_TEXT_CENTER);
        color2(d, 255, 230, 40, 1.0f);
        text(d, ASK[cal.nbtn], SCR_CX, 2000, 130, VP_TEXT_CENTER);
        snprintf(s, sizeof s, "%d OF 4", cal.nbtn + 1);
        color2(d, 140, 140, 140, 1.0f);
        text(d, s, SCR_CX, 1700, 70, VP_TEXT_CENTER);
        if (cal.taken_t > 0.0f) { color2(d, 255, 60, 50, 1.0f); text(d, "THAT BUTTON IS TAKEN", SCR_CX, 1200, 80, VP_TEXT_CENTER); }
    } else {
        /* the test: the four buttons, the front ones on top, the thumbs below
         * (owner 2026-12-14) */
        static const char *const NAME[4] = { "FRONT LEFT", "FRONT RIGHT", "THUMB LEFT", "THUMB RIGHT" };
        for (int k = 0; k < 4; k++) {
            float cx = SCR_CX + ((k & 1) ? 850.0f : -850.0f), cy = k < 2 ? 2600.0f : 1450.0f;
            int held = !G.test_calib && cal_in && vp_input_held(cal_in, cal_probe[cal.btn[k] - 1]);
            if (held) color2(d, 255, 255, 255, 1.0f);
            else if ((cal.seen >> k) & 1) color2(d, 80, 230, 80, 1.0f);
            else color2(d, 120, 120, 120, 1.0f);
            calib_rect(d, cx - 380, cy - 210, cx + 380, cy + 210);
            text(d, NAME[k], cx, cy + 50, 62, VP_TEXT_CENTER);
            snprintf(s, sizeof s, "BUTTON %d", cal.btn[k]);
            text(d, s, cx, cy - 120, 62, VP_TEXT_CENTER);
        }
        if (cal.phase == CP_BTN_TEST) {
            color2(d, 255, 255, 255, 1.0f);
            text(d, "PRESS EACH BUTTON ONCE TO TEST IT", SCR_CX, 560, 75, VP_TEXT_CENTER);
        }
        if (cal.phase == CP_BTN_ASK) calib_draw_ask(d);
    }
    color2(d, 110, 110, 110, 1.0f);
    if (cal.phase == CP_STICK_ASK || cal.phase == CP_BTN_ASK)
        text(d, "YOKE LEFT / RIGHT - CHOOSE    ANY BUTTON - TAKE IT", SCR_CX, 160, 52, VP_TEXT_CENTER);
    else if (!first) text(d, "BACKSPACE - BACK", SCR_CX, 160, 52, VP_TEXT_CENTER);
    else if (cal.phase == CP_SWEEP) text(d, "START - SKIP", SCR_CX, 160, 52, VP_TEXT_CENTER);
}

/* the test menu's YOKE CALIBRATION */
static void menu_calib_begin(void) { calib_begin(); }
static int  menu_calib_step(vp_input *in, float dt) { return calib_step(in, dt, 0); }
static void menu_calib_draw(vp_dvg *d) { calib_draw(d, 0); }

static void draw_copyright_symbol(vp_dvg *d, float cx, float cy, float r)
{
    float rx = r * ASPECT;
    const int N = 10;
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * i / N, a1 = 6.2831853f * (i + 1) / N;
        line2(d, cx + rx * cosf(a0), cy + r * sinf(a0),
                 cx + rx * cosf(a1), cy + r * sinf(a1));
    }
    float crx = rx * 0.52f, cry = r * 0.52f;
    for (int i = 0; i < 4; i++) {
        float a0 = 0.8f + (4.68f * i / 4.0f);
        float a1 = 0.8f + (4.68f * (i + 1) / 4.0f);
        line2(d, cx + crx * cosf(a0), cy + cry * sinf(a0),
                 cx + crx * cosf(a1), cy + cry * sinf(a1));
    }
}

static void draw_crosshair_at(vp_dvg *d, float x, float y, int r, int g, int b, int diamond)
{
    color2(d, r, g, b, 1.0f);
    for (int q = 0; q < 4; q++) {
        float sx = (q & 1) ? 1.0f : -1.0f, sy = (q & 2) ? 1.0f : -1.0f;
        float tx = x + sx * 35, ty = y + sy * 35;
        line2(d, tx, ty, x + sx * 95, y + sy * 52);
        line2(d, tx, ty, x + sx * 52, y + sy * 95);
        line2(d, x + sx * 95, y + sy * 52, x + sx * 80, y + sy * 80);
        line2(d, x + sx * 52, y + sy * 95, x + sx * 80, y + sy * 80);
    }
    if (diamond) {
        float rd = 22.0f;
        line2(d, x - rd, y, x, y + rd); line2(d, x, y + rd, x + rd, y);
        line2(d, x + rd, y, x, y - rd); line2(d, x, y - rd, x - rd, y);
    }
}

static void draw_crosshair(vp_dvg *d)
{
    float x = W.cross_x, y = W.cross_y;
    int locked = fb_under_sight(x, y);
    if (!locked) {
        float tx = 0, ty = 0;
        if (LEVELS[G.level]->target(&tx, &ty)) {
            float dx = tx - x, dy = ty - y;
            if (dx * dx + dy * dy < 155.0f * 155.0f) locked = 1;
        }
    }
    if (locked && (((int)(G.clock * 16)) & 1)) draw_crosshair_at(d, x, y, 255, 240, 50, 1);
    else if (locked)                           draw_crosshair_at(d, x, y, 255, 70, 50, 1);
    else                                       draw_crosshair_at(d, x, y, 40, 235, 235, 0);
}

/* Classic Atari ESB / Star Wars Attract Top Bar */
/* VJMFL: the 1983 messages' flash, colors 1-7 a game frame; "PULL TRIGGER TO
 * START" (MS.STR) stands there steadily in it (TCMES.MAC, VWCOIN) */
static void color_mfl(vp_dvg *d)
{
    static const unsigned char FL[7][3] = {
        { 60, 60, 255 }, { 60, 255, 60 }, { 60, 255, 255 }, { 255, 50, 50 },
        { 255, 60, 255 }, { 255, 255, 60 }, { 255, 255, 255 } };
    const unsigned char *c = FL[(int)(G.clock * 15.0f) % 7];
    color2(d, c[0], c[1], c[2], 1.0f);
}

/* the attract's line at the top middle: GAME OVER in turn with PRESS FIRE TO
 * START (or INSERT COINS) */
static void draw_attract_prompt(vp_dvg *d, float y, float k)
{
    vp_text_font(VP_FONT_ASTEROIDS);
    if (G.credits.free_play) {
        if ((int)(G.clock * 1.4) & 1) {
            color2(d, 60, 230, 255, 1.0f);
            text(d, "GAME OVER", SCR_CX, y, 88 * k, VP_TEXT_CENTER);
        } else {
            color_mfl(d);
            text(d, "PRESS FIRE TO START", SCR_CX, y, 84 * k, VP_TEXT_CENTER);
        }
    } else if (G.credits.credits > 0) {
        color_mfl(d);
        text(d, "PRESS FIRE TO START", SCR_CX, y, 84 * k, VP_TEXT_CENTER);   /* owner 2026-12-15: always FIRE */
    } else {
        color2(d, 60, 130, 255, 1.0f);
        text(d, ((int)(G.clock * 1.4) & 1) ? "INSERT COINS" : "GAME OVER", SCR_CX, y, 88 * k, VP_TEXT_CENTER);
    }
}

static void draw_attract_top(vp_dvg *d)
{
    char s[64], n1[24];
    vp_text_font(VP_FONT_ASTEROIDS);
    fmt_commas(n1, sizeof n1, G.roster[0].score);
    snprintf(s, sizeof s, "1. %s", n1);
    color2(d, 255, 50, 45, 0.95f);
    text(d, s, 220, 3915, 68, VP_TEXT_LEFT);
    color2(d, 70, 210, 255, 0.85f);
    line2(d, 220, 3715, 860, 3715); line2(d, 860, 3715, 860, 3855);
    line2(d, 860, 3855, 220, 3855); line2(d, 220, 3855, 220, 3715);
    color2(d, 60, 255, 65, 1.0f);
    text(d, "00", 810, 3745, 76, VP_TEXT_RIGHT);

    if (G.credits.free_play) {
        draw_attract_prompt(d, 3885, 1.0f);
        color2(d, 255, 230, 40, 1.0f);
        text(d, "FREE PLAY", SCR_CX, 3735, 82, VP_TEXT_CENTER);
    } else if (G.credits.credits > 0) {
        draw_attract_prompt(d, 3885, 1.0f);
        snprintf(s, sizeof s, "CREDITS %d", G.credits.credits);
        color2(d, 255, 230, 40, 1.0f);
        text(d, s, SCR_CX, 3735, 82, VP_TEXT_CENTER);
    } else {
        draw_attract_prompt(d, 3885, 1.0f);
        color2(d, 255, 230, 40, 1.0f);
        text(d, "1 COIN 1 PLAY", SCR_CX, 3735, 82, VP_TEXT_CENTER);
    }

    color2(d, 60, 255, 65, 1.0f);
    text(d, "1", 3420, 3885, 115, VP_TEXT_RIGHT);
    color2(d, 255, 50, 45, 1.0f);
    text(d, "WAVE", 3875, 3895, 80, VP_TEXT_RIGHT);
}

static void draw_hud(vp_dvg *d)
{
    char s[64];
    vp_text_font(VP_FONT_ASTEROIDS);
    const level_api *lv = LEVELS[G.level];
    color2(d, 255, 50, 50, 1.0f);
    text(d, "SCORE", 230, 3900, 80, VP_TEXT_LEFT);
    color2(d, 60, 255, 60, 1.0f);
    fmt_commas(s, sizeof s, W.score);
    text(d, s, 230, 3770, 90, VP_TEXT_LEFT);
    const char *name = "";
    int left = lv->left(&name);
    /* the count and its bracket end short of the shield gauge's left wing
     * (owner 2026-12-14: "2 GENERATORS" reached into it): the gauge as wide as
     * the most shields this game can show; a longer line gets narrower letters */
    int gm = W.shields > shield_cap() ? W.shields : shield_cap();
    if (gm > MAX_SHIELDS) gm = MAX_SHIELDS;
    float lim = SCR_CX - 30.0f * gm * (4096.0f / 1020.0f) - 70.0f;
    color2(d, 255, 230, 40, 1.0f);
    snprintf(s, sizeof s, "%d %s", left, name);
    vp_text_fit(d, s, 230, 3650, 70, lim - 40.0f - 230.0f, VP_TEXT_LEFT);
    {   /* ESB's bracket round the count under the score, its colour turning
         * every few frames (seen in MAME; owner 2026-12-08: "looks cool");
         * as wide as three digits and the name, so it does not twitch */
        static const unsigned char BC[7][3] = {
            { 60, 255, 60 }, { 255, 255, 60 }, { 60, 255, 255 }, { 60, 60, 255 },
            { 255, 60, 255 }, { 255, 50, 50 }, { 255, 255, 255 } };
        const unsigned char *bc = BC[((int)(G.clock * 10.0f)) % 7];
        char wbuf[64];
        snprintf(wbuf, sizeof wbuf, "000 %s", name);
        float bx0 = 190.0f, bx1 = fminf(230.0f + vp_text_width(wbuf, 70.0f) + 40.0f, lim), by0 = 3632.0f, by1 = 3700.0f;
        color2(d, bc[0], bc[1], bc[2], 0.95f);
        line2(d, bx0, by1, bx0, by0); line2(d, bx0, by0, bx1, by0); line2(d, bx1, by0, bx1, by1);
    }

    int r, g, b;
    if (jedi_draw_force(d)) goto wave;      /* ESB: the Jedi Force box instead of the gauge */
    /* VWGAS / VWGONE / GSVNEW, exactly as the 1983 game (WSGAS.MAC; the
     * pictures WSVROM.MAC "GAS GAUGE"; owner, 2026-12-06: "take the first
     * game's shield gauge exactly, size and all"). Its coordinates: the
     * visible screen 1020 x 1212 vector units (x +-510, y -612..600) on our
     * board; the gauge hangs from VGRW0 (552), a butterfly of two wedges as
     * wide as the shields (VONM 3n,-n in units of 10 across, 15 up), ticks
     * under its top line (TGALL), green / yellow (4) / red (2) at the
     * default brightness (TGCLR, VGCOPC), bright for 20 frames after a refill
     * (S.CAN); the numeral half a numeral left, two down; SHIELD at VGRW4. */
    {
        const float GX = 4096.0f / 1020.0f, GY = 4096.0f / 1212.0f;
#define GAS_X(u) (SCR_CX + (u) * 10.0f * GX)               /* gauge units (M.=10) */
#define GAS_Y(u) (2048.0f + (552.0f + 6.0f + (u) * 15.0f) * GY)  /* ASPECT: 10 x 3/2 */
        static const unsigned char FL[7][3] = {     /* VJFLS / VJMFL: colors 1-7 a frame */
            { 60, 60, 255 }, { 60, 255, 60 }, { 60, 255, 255 }, { 255, 50, 50 },
            { 255, 60, 255 }, { 255, 255, 60 }, { 255, 255, 255 } };
        static const int TICK[10] = { 0, 1, 1, 3, 1, 1, 6, 1, 1, 9 };   /* GSBk: the tick's depth */
        static int shown = -1, gas_old, stage, len, can;
        static float acc, last_clk;
        float gdt = fminf(0.1f, fmaxf(0.0f, (float)G.clock - last_clk));
        last_clk = (float)G.clock;
        int n = W.shields;
        if (n > MAX_SHIELDS) n = MAX_SHIELDS;
        /* DO1GAS: a hit starts the animation (one at a time, as there) */
        if (shown < 0 || n > shown) { if (shown >= 0) can = 20; shown = n; stage = 0; }
        else if (n < shown && stage == 0) { gas_old = shown; shown = n; stage = 1; len = gas_old - 10; }
        else if (n < shown) shown = n;
        int frames = 0;
        for (acc += gdt; acc >= 1.0f / 15.0f; acc -= 1.0f / 15.0f) frames++;   /* the 1983 game's frames */
        const unsigned char *fl = FL[((int)(G.clock * 15.0f)) % 7];
        if (n <= 0 && stage == 0) {
            /* VWGONE: SHIELD GONE at double size, VJMFL */
            color2(d, fl[0], fl[1], fl[2], 0.85f);
            text(d, "SHIELD GONE", SCR_CX, 2048.0f + (460.0f + 6.0f) * GY, 144, VP_TEXT_CENTER);
            goto wave;
        }
        int on = n > 0 ? n : 0;
        r = on <= 0 ? 0 : on <= 2 ? 255 : on <= 4 ? 255 : 60;
        g = on <= 0 ? 0 : on <= 2 ? 50 : on <= 4 ? 230 : 255;
        b = on <= 0 ? 0 : on <= 2 ? 50 : on <= 4 ? 40 : 60;
        float kb = can > 0 ? 1.0f : 0.8f;
        /* the pictures, both halves (side -1 the left) */
        for (int side = -1; side <= 1; side += 2) {
            int m = stage == 1 ? gas_old : on;              /* GSVNEW first: the old one, flashing */
            if (stage == 1) color2(d, fl[0], fl[1], fl[2], 1.0f);
            else color2(d, r, g, b, kb);
            if (m > 0) {                                    /* VJGAn: diagonal, upstroke, top line and ticks */
                line2(d, GAS_X(0), GAS_Y(0), GAS_X(3 * m * side), GAS_Y(-m));
                line2(d, GAS_X(3 * m * side), GAS_Y(-m), GAS_X(3 * m * side), GAS_Y(0));
                line2(d, GAS_X(3 * m * side), GAS_Y(0), GAS_X(0), GAS_Y(0));
                for (int k = 1; k < m; k++)
                    line2(d, GAS_X(3 * k * side), GAS_Y(0), GAS_X(3 * k * side), GAS_Y(-TICK[k]));
            }
            if (stage >= 2) color2(d, fl[0], fl[1], fl[2], 1.0f);
            if (stage == 2 && gas_old > 0) {                /* VJGUn: the old upstroke and top line, covered */
                int o = gas_old;
                line2(d, GAS_X(3 * o * side), GAS_Y(-o), GAS_X(3 * o * side), GAS_Y(0));
                line2(d, GAS_X(3 * o * side), GAS_Y(0), GAS_X(0), GAS_Y(0));
                for (int k = 1; k < o; k++)
                    line2(d, GAS_X(3 * k * side), GAS_Y(0), GAS_X(3 * k * side), GAS_Y(-TICK[k]));
            }
            if (stage == 3 && len > 0) {                    /* TGDRW: the flashing top line, shorter each frame */
                int k = (len + 1) / 2;                      /* 2k: with the tick at k, 2k-1 ("kA"): without */
                if (!(len & 1))
                    line2(d, GAS_X(3 * k * side), GAS_Y(-TICK[k]), GAS_X(3 * k * side), GAS_Y(0));
                line2(d, GAS_X(3 * k * side), GAS_Y(0), GAS_X(0), GAS_Y(0));
                for (int j = 1; j < k; j++)
                    line2(d, GAS_X(3 * j * side), GAS_Y(0), GAS_X(3 * j * side), GAS_Y(-TICK[j]));
            }
        }
        /* the title in the gauge's color; the numeral flashes while it redraws */
        color2(d, r, g, b, kb);
        text(d, "SHIELD", SCR_CX, GAS_Y(0) + (456.0f - 552.0f) * GY, 92, VP_TEXT_CENTER);   /* 1983: 6 x 24 units = 578 across; ours a little narrower */
        if (stage > 0) color2(d, fl[0], fl[1], fl[2], 1.0f);
        snprintf(s, sizeof s, "%d", on);
        text(d, s, SCR_CX, GAS_Y(0) - 2.0f * 24.0f * GY, 92, VP_TEXT_CENTER);
#undef GAS_X
#undef GAS_Y
        /* the animation, a step a 1983 frame (GSVNEW) */
        for (; frames > 0; frames--) {
            if (can > 0) can--;
            if (stage == 1) { if (++len >= 0) stage = 2; }
            else if (stage == 2) { stage = 3; len = 2 * on; if (len <= 0) stage = 4; }
            else if (stage == 3) { if (--len <= 0) stage = 4; }
            else if (stage == 4) { stage = 0; gas_old = on; }
        }
    }
wave:
    if (!jedi_draw_corner(d)) {             /* ESB: the letters take the wave's place */
        snprintf(s, sizeof s, "%d-%d", W.round, G.level + 1);
        color2(d, 60, 255, 60, 1.0f);
        text(d, s, 3490, 3900, 80, VP_TEXT_RIGHT);
        color2(d, 255, 50, 50, 1.0f);
        text(d, "WAVE", 3880, 3900, 80, VP_TEXT_RIGHT);
    }
    /* under the 1983 gauge (9 shields reach y 3478); in the speeder chase under its
     * transmission box and jam hint (lvl_forest.c TBY0) */
    if (G.state == ST_PLAY) jedi_draw(d, jedi_y);

    if (W.hit_flash > 0) {
        color2(d, 255, 30, 30, W.hit_flash / 0.35f);
        line2(d, 20, 20, 4075, 20); line2(d, 4075, 20, 4075, 4075);
        line2(d, 4075, 4075, 20, 4075); line2(d, 20, 4075, 20, 20);
        line2(d, 60, 60, 4035, 60); line2(d, 4035, 60, 4035, 4035);
        line2(d, 4035, 4035, 60, 4035); line2(d, 60, 4035, 60, 60);
    }
}

/* ---- ESB + STAR WARS DIFFICULTY SELECT (exact ESB sel/r0020.png!) --------- */

static const float SEL_PX[3] = { 740.0f, 2048.0f, 3355.0f };
static const float SEL_PY[3] = { 2220.0f, 1020.0f, 2220.0f };
static const float SEL_MX[2] = { 860.0f, 3235.0f };
static const float SEL_MY[2] = { 820.0f, 820.0f };

/* Stacked 3D Atari blue REBEL Manual booklet (exact ESB sel/r0020.png!) */
static void draw_manual_booklet(vp_dvg *d, float cx, float cy, int lit)
{
    float w = 310.0f, h = 420.0f;
    float x0 = cx - w * 0.5f, y0 = cy - h * 0.5f;
    /* 3 stacked cover pages */
    for (int p = 2; p >= 0; p--) {
        float ox = p * 26.0f, oy = p * 22.0f;
        if (lit) color2(d, 90, 235, 255, p == 0 ? 1.0f : 0.7f);
        else     color2(d, 70, 125, 255, p == 0 ? 1.0f : 0.7f);
        line2(d, x0 + ox,     y0 + oy,     x0 + w + ox, y0 + oy);
        line2(d, x0 + w + ox, y0 + oy,     x0 + w + ox, y0 + h + oy);
        line2(d, x0 + w + ox, y0 + h + oy, x0 + ox,     y0 + h + oy);
        line2(d, x0 + ox,     y0 + h + oy, x0 + ox,     y0 + oy);
    }
    /* Diagonal green lettering across the front cover: as ESB (MAME, owner
     * 2026-12-09) "REBEL" and "MANUAL" by turns, ~0.8 s each, every word
     * coming up bright and fading out to nearly black */
    static const char *const WD[2] = { "REBEL", "MANUAL" };
    float ph = G.clock / 0.8f;
    const char *wd = WD[((int)ph) & 1];
    int n = (int)strlen(wd);
    float k = 1.0f - 0.92f * (ph - floorf(ph));
    float sx = 200.0f / (n - 1), sy = 272.0f / (n - 1);    /* the same diagonal for both */
    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, lit ? 255 : 65, 255, lit ? 110 : 75, k);
    for (int i = 0; i < n; i++) {
        char c[2] = { wd[i], 0 };
        float lx = x0 + 52.0f + i * sx;
        float ly = y0 + h - 105.0f - i * sy;
        text(d, c, lx, ly, n > 5 ? 64 : 72, VP_TEXT_CENTER);
    }
}

/* A Rebel rank plaque (the user's rank chart): a light square plate with
 * red dots, one per step - lieutenant 1, commander 3, general 5. */
static const char *const SEL_RANK[3] = { "LIEUTENANT", "COMMANDER", "GENERAL" };

static void draw_select_rank(vp_dvg *d, float cx, float cy, float r, int rank, int lit)
{
    static const float DOT[3][5][2] = {
        { { 0, 0 } },
        { { 0, .45f }, { -.45f, -.45f }, { .45f, -.45f } },
        { { -.5f, .5f }, { .5f, .5f }, { 0, 0 }, { -.5f, -.5f }, { .5f, -.5f } },
    };
    static const int N[3] = { 1, 3, 5 };
    float rx = r * ASPECT, c = 0.18f;               /* corner cut */
    if (lit) color2(d, 255, 245, 95, 1.0f);
    else     color2(d, 225, 235, 245, 0.92f);
    float px[8] = { -1 + c, 1 - c, 1, 1, 1 - c, -1 + c, -1, -1 };
    float py[8] = { -1, -1, -1 + c, 1 - c, 1, 1, 1 - c, -1 + c };
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) & 7;
        line2(d, cx + rx * px[i], cy + r * py[i], cx + rx * px[j], cy + r * py[j]);
    }
    color2(d, 255, 55, 45, 1.0f);
    for (int k = 0; k < N[rank]; k++) {
        float dx = cx + rx * DOT[rank][k][0], dy = cy + r * DOT[rank][k][1];
        for (int ring = 0; ring < 2; ring++) {
            float rr = r * (ring ? 0.09f : 0.18f);
            for (int s = 0; s < 12; s++) {
                float a0 = 6.2831853f * s / 12, a1 = 6.2831853f * (s + 1) / 12;
                line2(d, dx + rr * ASPECT * cosf(a0), dy + rr * sinf(a0),
                         dx + rr * ASPECT * cosf(a1), dy + rr * sinf(a1));
            }
        }
    }
    if (lit) {
        color2(d, 65, 255, 100, 1.0f);
        float e = 1.12f;
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) & 7;
            line2(d, cx + rx * e * px[i], cy + r * e * py[i], cx + rx * e * px[j], cy + r * e * py[j]);
        }
    }
}

static int select_hit_test(float x, float y)
{
    for (int i = 0; i < 3; i++) {
        float dx = (x - SEL_PX[i]) / ASPECT, dy = y - SEL_PY[i];
        if (dx * dx + dy * dy < 380.0f * 380.0f) return i;
    }
    for (int i = 0; i < 2; i++) {
        if (fabsf(x - SEL_MX[i]) < 240.0f && fabsf(y - SEL_MY[i]) < 290.0f) return 3 + i;
    }
    return -1;
}

static void draw_select(vp_dvg *d)
{
    stars_draw(d, 0.0f, 0.0f, 0.0f, 0.12f, G.clock);
    vp_text_font(VP_FONT_ASTEROIDS);

    /* Magenta Atari ESB Header (exact sel/r0020.png!) */
    color2(d, 220, 65, 255, 1.0f);
    text(d, "SELECT STARTING DIFFICULTY", SCR_CX, 3440, 102, VP_TEXT_CENTER);
    text(d, "MOVE CURSOR TO A RANK AND FIRE LASER", SCR_CX, 3230, 82, VP_TEXT_CENTER);

    color2(d, (((int)(G.clock * 4)) & 1) ? 255 : 70, 235, 255, 1.0f);
    text(d, "COUNTDOWN", SCR_CX, 2980, 90, VP_TEXT_CENTER);
    char cd[16];
    int sec = (int)ceilf(G.sel_timer);
    if (sec < 0) sec = 0;
    snprintf(cd, sizeof cd, "%02d", sec);
    color2(d, 255, 55, 45, 1.0f);
    text(d, cd, SCR_CX, 2670, 108, VP_TEXT_CENTER);

    /* Planet 0: WAVE 1 / EASY / NO BONUS */
    color2(d, 255, 55, 45, 1.0f);
    text(d, "WAVE 1", SEL_PX[0], 2720, 92, VP_TEXT_CENTER);
    draw_select_rank(d, SEL_PX[0], SEL_PY[0], 250.0f, 0, G.sel_hover == 0);
    color2(d, 225, 235, 245, 0.92f);
    text(d, SEL_RANK[0], SEL_PX[0], 2540, 62, VP_TEXT_CENTER);
    color2(d, 60, 255, 70, 1.0f);
    text(d, "EASY", SEL_PX[0] + 310, 2020, 92, VP_TEXT_LEFT);
    color2(d, 85, 145, 255, 1.0f);
    text(d, "NO BONUS", SEL_PX[0], 1780, 84, VP_TEXT_CENTER);

    /* Planet 1: WAVE 3 / MEDIUM / BONUS 100,000 (ESB; wave 2 till 2026-12-15) */
    color2(d, 255, 55, 45, 1.0f);
    text(d, "WAVE 3", SEL_PX[1], 1600, 92, VP_TEXT_CENTER);
    color2(d, 60, 255, 70, 1.0f);
    text(d, "MEDIUM", SEL_PX[1], 1430, 92, VP_TEXT_CENTER);
    draw_select_rank(d, SEL_PX[1], SEL_PY[1], 215.0f, 1, G.sel_hover == 1);
    color2(d, 225, 235, 245, 0.92f);
    text(d, SEL_RANK[1], SEL_PX[1], 1320, 56, VP_TEXT_CENTER);
    color2(d, 85, 145, 255, 1.0f);
    text(d, "BONUS", SEL_PX[1], 595, 84, VP_TEXT_CENTER);
    color2(d, 255, 55, 45, 1.0f);
    text(d, "100,000", SEL_PX[1], 440, 88, VP_TEXT_CENTER);

    /* Planet 2: WAVE 5 / HARD / BONUS 250,000 (ESB; wave 3 till 2026-12-15:
     * from 5 the levels hold all they have) */
    color2(d, 255, 55, 45, 1.0f);
    text(d, "WAVE 5", SEL_PX[2], 2720, 92, VP_TEXT_CENTER);
    draw_select_rank(d, SEL_PX[2], SEL_PY[2], 250.0f, 2, G.sel_hover == 2);
    color2(d, 225, 235, 245, 0.92f);
    text(d, SEL_RANK[2], SEL_PX[2], 2540, 62, VP_TEXT_CENTER);
    color2(d, 60, 255, 70, 1.0f);
    text(d, "HARD", SEL_PX[2] - 310, 2020, 92, VP_TEXT_RIGHT);
    color2(d, 85, 145, 255, 1.0f);
    text(d, "BONUS", SEL_PX[2], 1780, 84, VP_TEXT_CENTER);
    color2(d, 255, 55, 45, 1.0f);
    text(d, "250,000", SEL_PX[2], 1625, 88, VP_TEXT_CENTER);

    /* Two ESB Interactive INSTRUCTIONS REBEL Manual Booklets (left & right!) */
    for (int i = 0; i < 2; i++) {
        color2(d, 255, 55, 45, 1.0f);
        text(d, "INSTRUCTIONS", SEL_MX[i], 1245, 82, VP_TEXT_CENTER);
        draw_manual_booklet(d, SEL_MX[i], SEL_MY[i], G.sel_hover == 3 + i);
    }

    /* Cyan cursor normally, bright yellow when zeroed on a Planet or Manual! */
    if (G.sel_hover >= 0) draw_crosshair_at(d, W.cross_x, W.cross_y, 255, 240, 50, 1);
    else                  draw_crosshair_at(d, W.cross_x, W.cross_y, 40, 235, 235, 0);
}

/* ---- ESB's start at a higher wave -------------------------------------------
 * (R6.0:72B1, 7468, 69B0..6B55) At every wave's end the game notes the next
 * wave and the score. At the game's end, if the JEDI bonus was won in it,
 * that becomes the offer; an offer of wave 4 or later (past the three of the
 * difficulty select) is put up: "YOU MAY START YOUR NEXT GAME ON WAVE n,
 * BONUS x" with a countdown (256 ESB frames). Aim at it and fire (start, a
 * credit) and the next game begins there; the bonus (the score that game had)
 * comes with the first wave's tally, "FOR CONTINUED PLAY". The offer stays
 * from game to game until a countdown runs out; a game without the JEDI
 * bonus cannot move it on: "YOU MUST EARN JEDI BONUS TO START AT HIGHER
 * WAVES" (or, if it ended in its first wave, "YOU MUST COMPLETE ADVANCED
 * WAVE AND EARN JEDI BONUS ..."). */
#define CONT_LEN (256.0f / 13.0f)
#define CONT_X   SCR_CX
#define CONT_Y   1850.0f

static void game_end(int page)
{
    G.end_page = page;
    if (W.jedi_bonus && G.chk_wave > 0) { G.cont_wave = G.chk_wave; G.cont_score = G.chk_score; }
    if (G.cont_wave >= 4 && !W.demo) {
        G.cont_hover = 0;
        W.aimx = W.aimy = 0;
        W.cross_x = SCR_CX; W.cross_y = SCR_CY;
        set_state(ST_CONTINUE);
        return;
    }
    to_attract(page);
}

static void step_continue(vp_input *in, float dt)
{
    read_aim(in, dt);
    float dx = (W.cross_x - CONT_X) / ASPECT, dy = W.cross_y - CONT_Y;
    G.cont_hover = dx * dx + dy * dy < 380.0f * 380.0f;
    if (G.st > CONT_LEN) {                  /* the offer is gone (R6.0:6A08) */
        G.cont_wave = 0; G.cont_score = 0;
        to_attract(G.end_page);
        return;
    }
    int want = G.st > 0.5f && G.cont_hover && skip_pressed(in);   /* any button (owner 2026-12-15) */
    if (want && vp_credits_take(&G.credits, 1)) {
        sfx_play(SFX_LASER, 0.7f, 1.0f);
        sfx_stop_all(0.10f);
        sfx_set_volume(1.0f);
        launch_selected_game(G.cont_wave, G.cont_score);
        G.cont_bonus = 1;
    }
}

static void draw_continue(vp_dvg *d)
{
    char s[64], sc[24];
    stars_draw(d, 0.0f, 0.0f, 0.0f, 0.12f, G.clock);
    vp_text_font(VP_FONT_ASTEROIDS);
    static const char *const MSG[3][3] = {
        { "CONGRATULATIONS", "ADVANCED WAVE FINISHED", "AND JEDI BONUS EARNED" },
        { "YOU MUST EARN JEDI BONUS", "TO START AT HIGHER WAVES", "" },
        { "YOU MUST COMPLETE ADVANCED WAVE", "AND EARN JEDI BONUS", "TO START AT HIGHER WAVES" },
    };
    int m = G.first_wave_open ? 2 : W.jedi_bonus ? 0 : 1;
    color2(d, 255, 230, 45, 1.0f);
    for (int i = 0; i < 3; i++) text(d, MSG[m][i], SCR_CX, 3700 - i * 165, 92, VP_TEXT_CENTER);
    color2(d, 220, 65, 255, 1.0f);
    text(d, "YOU MAY START YOUR NEXT GAME ON", SCR_CX, 3020, 92, VP_TEXT_CENTER);
    color2(d, 255, 55, 45, 1.0f);
    snprintf(s, sizeof s, "WAVE %d", G.cont_wave);
    text(d, s, CONT_X, 2400, 100, VP_TEXT_CENTER);
    draw_select_rank(d, CONT_X, CONT_Y, 250.0f, 2, G.cont_hover);
    color2(d, 85, 145, 255, 1.0f);
    text(d, "BONUS", CONT_X, 1340, 84, VP_TEXT_CENTER);
    color2(d, 255, 55, 45, 1.0f);
    fmt_commas(sc, sizeof sc, G.cont_score);
    text(d, sc, CONT_X, 1185, 88, VP_TEXT_CENTER);
    color2(d, (((int)(G.clock * 4)) & 1) ? 255 : 70, 235, 255, 1.0f);
    text(d, "COUNTDOWN", 3500, 1950, 84, VP_TEXT_CENTER);
    int sec = (int)ceilf(CONT_LEN - G.st);
    snprintf(s, sizeof s, "%02d", sec < 0 ? 0 : sec);
    color2(d, 255, 55, 45, 1.0f);
    text(d, s, 3500, 1730, 108, VP_TEXT_CENTER);
    color2(d, 75, 225, 255, 1.0f);
    text(d, "AIM AT THE RANK AND FIRE LASER", SCR_CX, 700, 74, VP_TEXT_CENTER);
    if (G.cont_hover) draw_crosshair_at(d, W.cross_x, W.cross_y, 255, 240, 50, 1);
    else              draw_crosshair_at(d, W.cross_x, W.cross_y, 40, 235, 235, 0);
}

/* Interactive REBEL Manual opened from ESB Difficulty Select booklets */
static void draw_select_manual(vp_dvg *d)
{
    stars_draw(d, 0.0f, 0.0f, 0.0f, 0.15f, G.clock);
    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 255, 50, 45, 1.0f);
    text(d, "REBEL TRAINING MANUAL", 260, 3760, 92, VP_TEXT_LEFT);
    char pg[32];
    snprintf(pg, sizeof pg, "PAGE %d/3", G.man_page + 1);
    color2(d, 75, 225, 255, 1.0f);
    text(d, pg, 3240, 3760, 80, VP_TEXT_RIGHT);
    snprintf(pg, sizeof pg, "TIME %02d", (int)fmaxf(0.0f, ceilf(G.man_timer)));
    color2(d, 255, 230, 45, 1.0f);
    text(d, pg, 3890, 3760, 80, VP_TEXT_RIGHT);

    if (G.man_page == 0) {
        color2(d, 255, 255, 255, 1.0f);
        text(d, "MISSION BRIEFING AND CONTROLS", SCR_CX, 3440, 92, VP_TEXT_CENTER);
        float t = G.st;
        draw_yoke_3d(d, 1060.0f, 2000.0f, 64.0f, sinf(t * 2.2f), 0.0f, 0.45f, ((int)(t * 8)) & 1, 0);
        static const char *const B[5][2] = {
            { "1. ENDOR SPEEDER CHASE",   "STOP THE SCOUTS BEFORE THEY REPORT" },
            { "2. BATTLE OF ENDOR",       "PILOT MILLENNIUM FALCON VS TIES" },
            { "3. ENDOR SHIELD BUNKER",   "DESTROY THE SHIELD GENERATORS" },
            { "4. DEATH STAR CORE RUN",   "FLY THROUGH TUNNEL TO REACTOR" },
            { "SHOOT INCOMING FIREBALLS", "50 PTS EACH - PROTECTS SHIELDS" }
        };
        for (int i = 0; i < 5; i++) {
            float y = 2960.0f - i * 420.0f;
            color2(d, 255, 230, 45, 1.0f);
            text(d, B[i][0], 1920, y, 76, VP_TEXT_LEFT);
            color2(d, 75, 225, 255, 0.95f);
            text(d, B[i][1], 1920, y - 108, 54, VP_TEXT_LEFT);
            /* the chase: shoot the signals; the thumb buttons roll only in the core */
            static const char *const T[5] = { "SHOOT THEIR RADIO SIGNALS", 0, 0, "THUMB BUTTONS ROLL - NO LASER", 0 };
            if (T[i]) { color2(d, 255, 255, 255, 0.9f); text(d, T[i], 1920, y - 200, 54, VP_TEXT_LEFT); }
        }
    } else if (G.man_page == 1) {
        camera c = { 0 };
        c.focal = 2300.0f; c.fog_near = 1000; c.fog_far = 2000;
        cam_set(&c, v3(0, 0, 0), 0, 0, 0);
        v3d_begin(d, &c);
        float z = 14.0f;
        vec3 p = v3((1260.0f - SCR_CX) * z / (c.focal * ASPECT), (900.0f - SCR_CY) * z / c.focal, z);
        int flash = (((int)(G.st * 8)) & 1) ? 2 : 1;
        draw_walker(p, G.st * 0.95f + 0.6f, G.st * 2.1f, 1.34f, 0, flash);
        v3d_flush();

        color2(d, 255, 255, 255, 1.0f);
        text(d, "AT-ST WALKER AND TURRET TACTICS", SCR_CX, 3440, 90, VP_TEXT_CENTER);
        color2(d, 255, 50, 45, 1.0f);
        text(d, "ENEMY MAY",   2420, 2450, 88, VP_TEXT_LEFT);
        text(d, "SHOOT AT",    2420, 2300, 88, VP_TEXT_LEFT);
        text(d, "PLAYER WHEN", 2420, 2150, 88, VP_TEXT_LEFT);
        text(d, "GUN PORT IS", 2420, 2000, 88, VP_TEXT_LEFT);
        color2(d, flash == 2 ? 255 : 70, flash == 2 ? 235 : 135, flash == 2 ? 50 : 255, 1.0f);
        text(d, "FLASHING",    2420, 1850, 88, VP_TEXT_LEFT);
        color2(d, 75, 255, 95, 1.0f);
        text(d, "ENDOR FOREST REPEATS:", 2420, 1460, 62, VP_TEXT_LEFT);
        text(d, "CLEAR ALL GROUND TURRETS", 2420, 1340, 56, VP_TEXT_LEFT);
        text(d, "FOR 10,000 X WAVE BONUS!", 2420, 1220, 56, VP_TEXT_LEFT);
    } else {
        camera c = { 0 };
        c.focal = 2300.0f; c.fog_near = 1000; c.fog_far = 2000;
        cam_set(&c, v3(0, 0, 0), 0, 0, 0);
        v3d_begin(d, &c);
        float z = 14.0f, rot[9];
        rot_matrix(rot, G.st * 1.1f, 0.25f, 0.22f);
        draw_xwing_m(v3((1150.0f - SCR_CX) * z / (c.focal * ASPECT), (2180.0f - SCR_CY) * z / c.focal, z), rot, 0.62f);
        draw_tie_fighter(v3((1150.0f - SCR_CX) * z / (c.focal * ASPECT), (1250.0f - SCR_CY) * z / c.focal, z), G.st * 1.2f, 0.25f, 0, 0.45f, 0);
        draw_tie_interceptor(v3((2945.0f - SCR_CX) * z / (c.focal * ASPECT), (1250.0f - SCR_CY) * z / c.focal, z), -G.st * 1.2f, 0.25f, 0, 0.42f, 0);
        v3d_flush();

        color2(d, 255, 255, 255, 1.0f);
        text(d, "BATTLE OF ENDOR - FRIEND OR FOE", SCR_CX, 3440, 90, VP_TEXT_CENTER);
        color2(d, 255, 60, 45, 1.0f);
        text(d, "DO NOT SHOOT REBEL X-WINGS!", 1820, 2360, 74, VP_TEXT_LEFT);
        color2(d, 255, 235, 50, 1.0f);
        text(d, "FRIENDLY FIRE COSTS 1 SHIELD!", 1820, 2180, 66, VP_TEXT_LEFT);
        color2(d, 70, 255, 95, 1.0f);
        text(d, "TIE FIGHTER  100 PTS", 1150, 820, 62, VP_TEXT_CENTER);
        color2(d, 255, 60, 255, 1.0f);
        text(d, "TIE INTERCEPTOR  200 PTS", 2945, 820, 62, VP_TEXT_CENTER);
    }

    if (((int)(G.clock * 2.5)) & 1) {
        color2(d, 255, 235, 50, 1.0f);
        text(d, G.man_page < 2 ? "FIRE LASER FOR NEXT PAGE" : "FIRE LASER TO RETURN TO DIFFICULTY SELECT",
             SCR_CX, 320, 78, VP_TEXT_CENTER);
    }
}

/* ---- AUTHENTIC 1983 STAR WARS INITIALS ENTRY (exact hscore.c!) ------------ */

/* The 1983 game's screen in its own vector units (x +-510, y -612..600 at the
 * default scale, VGRW0 552 the top line) onto our board. */
#define U83X(x) (SCR_CX + (x) * (4096.0f / 1020.0f))
#define U83Y(y) (2048.0f + ((y) + 6.0f) * (4096.0f / 1212.0f))

/* TINTXY (TCHSCR.MAC): where each symbol's lower left corner stands, in 1983
 * units: 0 the underline (blank), 1..26 A..Z down the left, along the bottom
 * and up the right round the table, 27 RUB, 28 END */
static const short TINTXY[29][2] = {
    { 284, -188 },
    { -292, -92 }, { -292, -140 }, { -292, -188 }, { -292, -236 }, { -292, -284 }, { -292, -332 },
    { -292, -380 }, { -292, -428 }, { -292, -476 }, { -244, -476 }, { -196, -476 }, { -148, -476 },
    { -100, -476 }, { -52, -476 }, { -4, -476 }, { 44, -476 }, { 92, -476 }, { 140, -476 },
    { 188, -476 }, { 236, -476 }, { 284, -476 }, { 284, -428 }, { 284, -380 }, { 284, -332 },
    { 284, -284 }, { 284, -236 },
    { 284, -140 }, { 284, -92 },
};

/* a symbol's middle on the board (GETINT: 8 right of its corner, 12 up) */
static void init_sym_pos(int idx, float *ox, float *oy)
{
    *ox = U83X(TINTXY[idx][0] + 8);
    *oy = U83Y(TINTXY[idx][1] + 12);
}

static void update_initials_1983(vp_input *in, float dt)
{
    read_aim(in, dt);
    G.hi_timer -= dt;

    /* GETINT: the symbol the sight is on, in 1983 units: within 24 across
     * and 24 up of its middle and 32 both together (an octagon); the last
     * one in the table that fits; after three initials only RUB and END */
    float ux = (W.cross_x - SCR_CX) / (4096.0f / 1020.0f);
    float uy = (W.cross_y - 2048.0f) / (4096.0f / 1212.0f) - 6.0f;
    for (int i = G.hi_pos >= 3 ? 27 : 0; i <= 28; i++) {
        float dx = fabsf(ux - (TINTXY[i][0] + 8)), dy = fabsf(uy - (TINTXY[i][1] + 12));
        if (dx < 24.0f && dy < 24.0f && dx + dy < 32.0f) G.hi_cur = i;
    }

    /* Live preview of hovered letter in the player's Rebel Force row (exact hscore.c line 234!) */
    if (G.hi_pos < 3 && G.hi_cur < 27) {
        G.hi_name[G.hi_pos] = G.hi_cur == 0 ? ' ' : (char)('A' + G.hi_cur - 1);
    }
    memcpy(G.live_roster[G.hi_rank].name, G.hi_name, 4);

    int done = (G.hi_timer <= 0.0f);
    if (fire_pressed(in)) {
        if (G.hi_cur == 27) {
            /* RUB: erase current & step back one slot */
            if (G.hi_pos < 3) G.hi_name[G.hi_pos] = ' ';
            if (G.hi_pos > 0) {
                G.hi_pos--;
                G.hi_name[G.hi_pos] = ' ';
            }
            sfx_fx(SMP_FALCON_GUN, SFX_FB_DOWN, 0.6f, 0.85f);    /* a shot, as in the game */
        } else if (G.hi_cur == 28) {
            /* END: finish & save! */
            sfx_fx(SMP_FALCON_GUN, SFX_BOOM_S, 0.6f, 1.0f);
            done = 1;
        } else if (G.hi_pos < 3) {
            G.hi_name[G.hi_pos] = G.hi_cur == 0 ? ' ' : (char)('A' + G.hi_cur - 1);
            G.hi_pos++;
            if (G.hi_pos >= 3) G.hi_cur = 28; /* auto-highlight END once 3 initials entered */
            sfx_fx(SMP_FALCON_GUN, SFX_LASER, 0.6f, 0.95f + 0.1f * fxrnd());
        }
        memcpy(G.live_roster[G.hi_rank].name, G.hi_name, 4);
    }

    if (done) {
        /* Replace all-blank with AAA fallback only if completely empty */
        if (G.hi_name[0] == ' ' && G.hi_name[1] == ' ' && G.hi_name[2] == ' ')
            memcpy(G.hi_name, "RED", 4);
        if (vp_hiscore_insert(G.hi_name, W.score) >= 0 && W.jedi_bonus) knight_add(G.hi_name, W.score);
        rebuild_roster();
        G.keep_music = 1;                   /* the music plays on into the roster */
        game_end(PI_ROSTER);                /* 1983: the high score table, then the banner */
        G.keep_music = 0;
    }
}

static void draw_knight_badge(vp_dvg *d, float x, float y, float h, float k);

static void draw_initials_1983(vp_dvg *d)
{
    /* PHEENT / VWHSCR (WSMAIN.MAC, TCHSCR.MAC; owner, 2026-12-06: "take the
     * first game's high score entry exactly"): no stars; the messages of
     * TCMES.MAC at their places; the table low on the screen (THSY1) in the
     * phase's blue, the player's line white, the initial being entered
     * flashing every frame; the alphabet in red round it (TINTXY), RUB and
     * END smaller and dimmer, the symbol the sight is on white; the yellow
     * sight. Every text centered where the 1983 one stands (24 units a
     * character; our font is narrower). */
    static const unsigned char FL[7][3] = {     /* VJMFL: colors 1-7 a frame */
        { 60, 60, 255 }, { 60, 255, 60 }, { 60, 255, 255 }, { 255, 50, 50 },
        { 255, 60, 255 }, { 255, 255, 60 }, { 255, 255, 255 } };
    int fr = (int)(G.clock * 15.0f);        /* 1983 frames */
    const unsigned char *mf = FL[fr % 7];
    const int BR = 60, BG = 120, BB = 255;  /* PH.COL: VGCBLU */
    vp_text_font(VP_FONT_ASTEROIDS);
#define MESS(x, y, str, sz) text(d, str, U83X((x) + 12.0f * (float)strlen(str)), U83Y(y), sz, VP_TEXT_CENTER)

    /* VWMES: the score, as in play */
    char s[48];
    color2(d, 255, 50, 50, 1.0f);
    text(d, "SCORE", 230, 3900, 80, VP_TEXT_LEFT);
    color2(d, 60, 255, 60, 1.0f);
    fmt_commas(s, sizeof s, W.score);
    text(d, s, 230, 3770, 90, VP_TEXT_LEFT);

    /* MS.HS1 .. MS.HSZ */
    color2(d, 255, 230, 40, 1.0f);
    MESS(-368, 340, "MESSAGE FROM REBEL COMMAND POST", 84);
    color2(d, 230, 60, 255, 1.0f);
    MESS(-308, 280, "YOU ARE A TRUE REBEL PILOT", 84);
    color2(d, mf[0], mf[1], mf[2], 1.0f);
    MESS(-248, 220, "THE FORCE IS WITH YOU", 84);
    color2(d, BR, BG, BB, 1.0f);
    MESS(-224, 120, "SHOOT YOUR INITIALS", 84);
    /* MS.RF1: the table's title, middle of the screen, flashing colors */
    color2(d, mf[0], mf[1], mf[2], 1.0f);
    MESS(-320, 0, "PRINCESS LEIA'S REBEL FORCE", 84);

    /* the table: initials at -128, the place at -200, the score from -16 */
    static const short THSY1[10] = { -72, -108, -142, -190, -226, -260, -296, -330, -366, -402 };
    for (int i = 0; i < 10; i++) {
        float y = U83Y(THSY1[i]);
        int is_me = (i == G.hi_rank);
        int cr = is_me ? 255 : BR, cg = is_me ? 255 : BG, cb = is_me ? 255 : BB;
        color2(d, cr, cg, cb, 1.0f);
        snprintf(s, sizeof s, "%d.", i + 1);
        text(d, s, U83X(-128), y, 72, VP_TEXT_RIGHT);
        fmt_commas(s, sizeof s, G.live_roster[i].score);
        text(d, s, U83X(-16 + 10 * 24), y, 72, VP_TEXT_RIGHT);
        if (G.live_roster[i].knight) {      /* (ours: the JEDI knights) */
            draw_knight_badge(d, U83X(-250), y, 64, 1.0f);
        }
        for (int k = 0; k < 3; k++) {
            float ix = U83X(-128 + 24 * k + 8);
            char ch = G.live_roster[i].name[k];
            if (is_me && k == G.hi_pos && !(fr & 1)) color2(d, BR, BG, BB, 1.0f);   /* off this frame */
            else color2(d, cr, cg, cb, 1.0f);
            if (ch == ' ' || ch == 0) {
                if (is_me) line2(d, ix - 30, y, ix + 30, y);        /* the underline for a blank */
            } else {
                char cs[2] = { ch, 0 };
                text(d, cs, ix, y, 72, VP_TEXT_CENTER);
            }
        }
    }

    /* the alphabet, red; RUB and END smaller (VGSCAL-40) and dimmer, 8 left */
    for (int i = 0; i <= 28; i++) {
        int hil = G.hi_cur == i;
        float x = U83X(TINTXY[i][0] + 8), y = U83Y(TINTXY[i][1]);
        if (i >= 27) {
            if (hil) color2(d, 255, 255, 255, 0.82f);
            else     color2(d, 255, 50, 45, 0.82f);
            text(d, i == 27 ? "RUB" : "END", U83X(TINTXY[i][0] - 8 + 27), y, 54, VP_TEXT_CENTER);
            continue;
        }
        if (hil) color2(d, 255, 255, 255, 1.0f);
        else     color2(d, 255, 50, 45, 1.0f);
        if (i == 0) {
            line2(d, x - 30, y, x + 30, y);
        } else {
            char ch[2] = { (char)('A' + i - 1), 0 };
            text(d, ch, x, y, 72, VP_TEXT_CENTER);
        }
    }
#undef MESS

    /* the yellow sight */
    draw_crosshair_at(d, W.cross_x, W.cross_y, 255, 240, 50, 1);
}

/* ---- ATTRACT PAGES (ROTJ Logo + Scroll, Manual 1.1, Manual 2.2, Roster) --- */

/* The title page, timed as the 1983 game's banner (mess.c, 20.5 game frames a
 * second, F below): the logo stands for 64 frames while it brightens, then
 * shrinks evenly (one linear-scale step a frame) toward a point high above
 * the middle until frame 248. The eight story lines start one after another
 * from frame 64 and recede the same way, stop at frame 224 and stand 128
 * frames, then from frame 352 the first leaves four times as fast, and when
 * it has gone the next, and so on; at frame 528 (25.8 s) the page ends. The
 * words are this game's own. */
#define BANNER_FPS 20.5f
#define CRAWL_IN   24                /* scale steps a line starts below the screen */
static void draw_title_crawl(vp_dvg *d)
{
    static const char *const CRAWL[8] = {
        "THE EMPIRE IS BUILDING",
        "A NEW DEATH STAR",
        "ABOVE THE FOREST MOON",
        "OF ENDOR. A SHIELD SENT",
        "UP FROM THE MOON GUARDS IT.",
        "THE REBELS MUST BRING",
        "THE SHIELD DOWN BEFORE",
        "THEIR FLEET ATTACKS...",
    };
    stars_1983(d, v3(0.0f, 0.7071f, 0.7071f), G.clock);     /* 45 degrees up and forward */
    draw_attract_top(d);

    const float VANISH_Y = SCR_CY + 1632.0f;     /* the 1983 VGLIMT, +408 */
    int F = (int)(G.pt * BANNER_FPS);
    if (F > 528) F = 528;

    /* the logo */
    if (F < 248) {
        float L = F < 64 ? 64.0f : (float)F;
        float f = (256.0f - L) / 192.0f;            /* 1 at the start, then evenly down */
        float k = F < 64 ? fminf(1.0f, (24.0f + 3.0f * F) / 213.0f) : (279.0f - L) / 215.0f;
        float cy = VANISH_Y - (VANISH_Y - 2650.0f) * f;     /* the lines recede below it, never through it */
        draw_rotj_logo(d, SCR_CX, cy, 205.0f * f, k);
        if (F < 64) {
            float ak = F < 52 ? 1.0f : (64 - F) / 12.0f;
            color2(d, 255, 55, 45, ak);
            draw_atari_logo(d, SCR_CX, 460.0f, 180.0f);
            vp_text_font(VP_FONT_ASTEROIDS);
            color2(d, 255, 255, 255, ak);
            text(d, "ATARI", SCR_CX, 325.0f, 88.0f, VP_TEXT_CENTER);
        }
    }

    /* the lines: each one's linear scale (0 full size .. 240 gone), stepped
     * frame by frame as the 1983 SPMESS does */
    /* each line rises in from under the screen's bottom edge, as in the film
     * (user): it starts below (L < 0) and comes up twice as fast until it is in */
    int Ls[8], gone[8], fast = 0;
    for (int i = 0; i < 8; i++) { Ls[i] = -CRAWL_IN; gone[i] = 0; }
    for (int f = 64; f < F; f++) {
        if (f >= 224 && f < 352) continue;          /* they stand */
        for (int i = 0; i < 8; i++) {
            if (gone[i] || f < 64 + 20 * i) continue;
            Ls[i] += (f >= 352 && i == fast) ? 4 : Ls[i] < 0 ? 2 : 1;
            if (Ls[i] >= 240) { gone[i] = 1; if (i == fast) fast++; }
        }
    }
    vp_text_font(VP_FONT_ASTEROIDS);
    for (int i = 0; i < 8; i++) {
        if (gone[i] || F < 64 + 20 * i) continue;
        float L = (float)Ls[i];
        float sc = (256.0f - L) / 256.0f;
        float y = VANISH_Y * (1.0f - sc);           /* L = 0 at the bottom edge */
        float h = 145.0f * sc;
        float k = fminf(1.0f, (255.0f - L) / 200.0f);
        color2(d, 255, 225, 40, k);                 /* the film's crawl yellow */
        text(d, CRAWL[i], SCR_CX, y, h, VP_TEXT_CENTER);
    }
}

static void draw_manual(vp_dvg *d)
{
    stars_1983(d, v3(1.0f, 0.0f, 0.0f), G.clock);     /* sideways, as behind the 1983 instructions */
    draw_attract_top(d);

    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 255, 50, 45, 1.0f);
    text(d, "REBEL TRAINING MANUAL", 260, 3440, 92, VP_TEXT_LEFT);
    text(d, "SECTION 1.1", 3835, 3440, 92, VP_TEXT_RIGHT);
    color2(d, 255, 255, 255, 1.0f);
    text(d, "FLIGHT YOKE AND COMBAT CONTROLS", SCR_CX, 3230, 86, VP_TEXT_CENTER);

    float t = G.pt;
    float turn = t < 3.5f ? sinf(t * 2.5f) : 0.0f;
    float push = (t >= 3.5f && t < 7.0f) ? sinf((t - 3.5f) * 2.5f) : 0.0f;
    float yaw_v = (t >= 7.0f && t < 10.0f) ? 2.4f * fminf(1.0f, (t - 7.0f) / 0.8f) : 0.42f;
    int blink = ((int)(t * 8)) & 1;
    draw_yoke_3d(d, 1080.0f, 1860.0f, 62.0f, turn, push, yaw_v,
                 (t >= 7.0f && t < 10.0f) && blink, (t >= 10.0f) && blink);

    static const char *const INST[6][2] = {
        { "TURN YOKE LEFT OR RIGHT",  "STEER AND BANK YOUR CRAFT" },
        { "PUSH OR PULL YOKE",        "AIM SIGHT AND CONTROL PITCH" },
        { "PULL TRIGGER BUTTON",      "FIRE CONVERGING QUAD LASERS" },
        { "SHOOT ENEMY FIREBALLS",    "DESTROY INCOMING FIRE FOR 3 PTS" },
        { "DESTROY DEATH STAR II",    "SURVIVE ALL 4 REBEL WAVES" },
        { "THUMB BUTTONS",            "FIRE / ROLL IN CORE RUN" }
    };
    int hi = (t < 3.5f) ? 0 : (t < 7.0f) ? 1 : (t < 10.0f) ? 2 : 5;
    for (int i = 0; i < 6; i++) {
        float y = 2760.0f - i * 365.0f;
        if (i == hi) color2(d, 255, 235, 45, 1.0f);
        else         color2(d, 255, 65, 50, 0.92f);
        text(d, INST[i][0], 1950, y, 76, VP_TEXT_LEFT);
        color2(d, i == hi ? 255 : 70, i == hi ? 255 : 225, 255, 0.95f);
        text(d, INST[i][1], 1950, y - 105, 56, VP_TEXT_LEFT);
    }

    color2(d, 55, 255, 65, 0.9f);
    draw_copyright_symbol(d, 1205.0f, 188.0f, 24.0f);
    text(d, "  1983 LUCASFILM LTD AND ATARI INC", SCR_CX + 20, 162, 54, VP_TEXT_CENTER);
}

static void draw_atst_manual(vp_dvg *d)
{
    static const struct {
        const char *section;
        const char *title;
        const char *lines[5];   /* first 4 red, 5th flashing yellow/blue */
        const char *bottom;
    } ENEMY[N_MANUAL_ENEMIES] = {
        [MAN_BIKE] = {
            "SECTION 2.1",
            "IMPERIAL SCOUT BIKE",
            { "DESTROY ALL", "SCOUT BIKES", "BEFORE THEY", "WARN THE", "EMPIRE" },
            "DESTROY SCOUT BIKES FOR 25 PTS",
        },
        [MAN_ATST] = {
            "SECTION 2.2",
            "AT-ST WALKER WEAPONRY",
            { "ENEMY MAY", "SHOOT AT", "PLAYER WHEN", "GUN PORT IS", "FLASHING" },
            "DESTROY WALKERS FOR 50 PTS",
        },
        [MAN_TIE] = {
            "SECTION 2.3",
            "IMPERIAL TIE FIGHTER",
            { "WATCH FOR", "FAST WAVES", "SHOOT THEIR", "INCOMING", "FIREBALLS" },
            "DESTROY TIE FIGHTERS FOR 100 PTS",
        },
        [MAN_INTERCEPTOR] = {
            "SECTION 2.4",
            "TIE INTERCEPTOR",
            { "IMPERIAL", "ACE HUNTER", "HIT TO SPIN", "HIM OFF FOR", "200 POINTS" },
            "SCORE 200 PTS ON EVERY HIT",
        },
        [MAN_DESTROYER] = {
            "SECTION 2.5",
            "IMPERIAL STAR DESTROYER",
            { "HEAVY DECK", "TURBOLASERS", "FIRE WHEN", "TURRETS ARE", "FLASHING" },
            "CLEAR ALL TURBOLASERS FOR BONUS",
        },
        [MAN_DEATHSTAR] = {
            "SECTION 2.6",
            "DEATH STAR II",
            { "BRING DOWN", "THE SHIELD", "AND DESTROY", "THE MAIN", "REACTOR" },
            "DESTROY REACTOR CORE FOR 2,500 PTS",
        },
    };
    int e = G.manual_enemy;
    if (e < 0 || e >= N_MANUAL_ENEMIES) e = MAN_ATST;

    stars_1983(d, v3(1.0f, 0.0f, 0.0f), G.clock);
    draw_attract_top(d);

    /* Turntable camera: level for AT-ST / Death Star, tilted slightly down for
     * flying craft & the Star Destroyer so the top silhouette stays clear all round */
    static const float TILT[N_MANUAL_ENEMIES] = {
        [MAN_BIKE]        = 0.24f,
        [MAN_ATST]        = 0.00f,
        [MAN_TIE]         = 0.26f,
        [MAN_INTERCEPTOR] = 0.26f,
        [MAN_DESTROYER]   = 0.40f,
        [MAN_DEATHSTAR]   = 0.00f,
    };
    camera c = { 0 };
    c.focal = 2300.0f;
    c.fog_near = 1000; c.fog_far = 2000;
    cam_set(&c, v3(0, 0, 0), 0.0f, -TILT[e], 0.0f);
    v3d_begin(d, &c);
    vp_text_font(VP_FONT_ASTEROIDS);

    color2(d, 255, 50, 45, 1.0f);
    text(d, "REBEL TRAINING MANUAL", 260, 3440, 92, VP_TEXT_LEFT);
    text(d, ENEMY[e].section, 3835, 3440, 92, VP_TEXT_RIGHT);
    color2(d, 255, 255, 255, 1.0f);
    text(d, ENEMY[e].title, SCR_CX, 3210, 96, VP_TEXT_CENTER);

    float z = 14.0f;
#define MAN_WORLD(sx, sy) vadd(vadd(vscale(c.r, ((sx) - SCR_CX) * z / (c.focal * ASPECT)), \
                                    vscale(c.u, ((sy) - SCR_CY) * z / c.focal)),           \
                               vscale(c.f, z))
    int flash = (((int)(G.pt * 8)) & 1) ? 2 : 1;
    switch (e) {
    case MAN_BIKE: {
        z = 18.0f;
        float yaw = G.pt * 0.95f + 0.75f, pitch = 0.0f, roll = 0.14f * sinf(G.pt * 1.6f), sc = 2.65f;
        float rot[9];
        rot_matrix(rot, yaw, pitch, roll);
        vec3 p = vsub(MAN_WORLD(1260.0f, 1920.0f), rot_apply(rot, v3(0.0f, 0.55f * sc, 0.65f * sc)));
        draw_enemy_bike(p, yaw, pitch, roll, sc);
        break;
    }
    case MAN_ATST: {
        vec3 p = MAN_WORLD(1320.0f, 780.0f);
        draw_walker(p, G.pt * 0.95f + 0.6f, G.pt * 2.1f, 1.38f, 0, flash);
        break;
    }
    case MAN_TIE: {
        z = 22.0f;
        float yaw = G.pt * 1.00f + 0.55f, roll = 0.14f * sinf(G.pt * 1.4f);
        draw_tie_fighter(MAN_WORLD(1260.0f, 1900.0f), yaw, 0.0f, roll, 2.15f, 0);
        break;
    }
    case MAN_INTERCEPTOR: {
        z = 22.0f;
        float yaw = G.pt * 1.05f + 0.70f, roll = 0.16f * sinf(G.pt * 1.5f), sc = 2.00f;
        float rot[9];
        rot_matrix(rot, yaw, 0.0f, roll);
        vec3 p = vsub(MAN_WORLD(1260.0f, 1900.0f), rot_apply(rot, v3(0.0f, 0.0f, 0.85f * sc)));
        draw_tie_interceptor_m(p, rot, sc, 0);
        break;
    }
    case MAN_DESTROYER: {
        z = 26.0f;
        float yaw = G.pt * 0.85f + 0.65f, sc = 0.122f;
        float rot[9];
        rot_matrix(rot, yaw, 0.0f, 0.0f);
        vec3 p = vsub(MAN_WORLD(1260.0f, 1880.0f), rot_apply(rot, v3(0.0f, 8.0f * sc, 10.0f * sc)));
        draw_star_destroyer(p, yaw, 0.0f, 0.0f, sc);
        /* Deck turbolaser turrets turning and flashing like in the space run */
        static const float TUR[4][3] = {
            {  -8.5f, 0.97f, 46.0f }, {   8.5f, 0.97f, 46.0f },
            { -16.0f, 1.83f, 12.0f }, {  16.0f, 1.83f, 12.0f },
        };
        for (int i = 0; i < 4; i++) {
            vec3 tp = vadd(p, rot_apply(rot, v3(TUR[i][0] * sc, TUR[i][1] * sc, TUR[i][2] * sc)));
            float ty = 0.65f * sinf(G.pt * 1.4f + i * 1.3f);
            draw_sd_turret(tp, rot, sc * 0.72f, ty, 0.35f, 0, flash == 2);
        }
        break;
    }
    case MAN_DEATHSTAR:
        draw_station2d(d, 1280.0f, 1860.0f, 750.0f, 1.0f, G.pt);
        break;
    }
#undef MAN_WORLD
    v3d_flush();

    color2(d, 255, 50, 45, 1.0f);
    for (int i = 0; i < 4; i++)
        text(d, ENEMY[e].lines[i], 2480, 2200.0f - i * 160.0f, 92, VP_TEXT_LEFT);
    if (flash == 2) color2(d, 255, 235, 50, 1.0f);
    else            color2(d, 65, 120, 255, 1.0f);
    text(d, ENEMY[e].lines[4], 2480, 1560, 92, VP_TEXT_LEFT);

    color2(d, 70, 225, 255, 0.95f);
    text(d, ENEMY[e].bottom, SCR_CX, 460, 74, VP_TEXT_CENTER);
}

/* ESB's JEDI KNIGHT badge (the roster, after the emulator's frame): a small
 * slanted plate, blue edge, cyan hatching; (x, y) its lower left corner */
static void draw_knight_badge(vp_dvg *d, float x, float y, float h, float k)
{
    float w = h * 0.95f * ASPECT, sl = h * 0.55f * ASPECT;
    color2(d, 70, 90, 255, k);
    line2(d, x, y, x + w, y + h * 0.22f);
    line2(d, x + w, y + h * 0.22f, x + w + sl, y + h * 1.22f);
    line2(d, x + w + sl, y + h * 1.22f, x + sl, y + h);
    line2(d, x + sl, y + h, x, y);
    color2(d, 60, 240, 255, k);
    for (int i = 1; i <= 4; i++) {
        float u = i / 5.0f;
        float x0 = x + sl * u + w * 0.12f, y0 = y + h * u + h * 0.03f;
        line2(d, x0, y0, x0 + w * 0.76f, y0 + h * 0.17f);
    }
}

static void draw_scores(vp_dvg *d)
{
    stars_1983(d, v3(0.0f, 0.0f, 1.0f), G.clock);     /* forward, as behind the 1983 high scores */
    draw_attract_top(d);

    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 255, 50, 45, 1.0f);
    text(d, "REBEL FORCE ROSTER", SCR_CX, 3360, 115, VP_TEXT_CENTER);

    float fade = G.pt > 7.5f ? fmaxf(0.25f, 1.0f - (G.pt - 7.5f) / 1.5f) : 1.0f;
    color2(d, 95, 185, 255, fade);
    for (int i = 0; i < 10; i++) {
        char num[12], sc[24];
        float y = 2980.0f - i * 218.0f;
        snprintf(num, sizeof num, "%d.", i + 1);
        fmt_commas(sc, sizeof sc, G.roster[i].score);
        text(d, num, 1180, y, 108, VP_TEXT_RIGHT);
        text(d, G.roster[i].name, 1280, y, 108, VP_TEXT_LEFT);
        text(d, sc, 3120, y, 108, VP_TEXT_RIGHT);
        if (G.roster[i].knight) {
            draw_knight_badge(d, 760, y, 90, fade);
            color2(d, 95, 185, 255, fade);
        }
    }
    draw_knight_badge(d, 1540, 800, 80, fade);         /* ESB's legend under the roster */
    color2(d, 70, 90, 255, fade);
    text(d, "JEDI KNIGHT", 1760, 800, 84, VP_TEXT_LEFT);

    color2(d, 55, 255, 65, 0.95f);
    text(d, "RETURN OF THE JEDI", SCR_CX, 575, 76, VP_TEXT_CENTER);
    draw_copyright_symbol(d, 920.0f, 480.0f, 32.0f);
    text(d, "  1983 LUCASFILM LTD AND ATARI INC", SCR_CX + 35, 448, 72, VP_TEXT_CENTER);
    text(d, "ALL RIGHTS RESERVED", SCR_CX, 338, 64, VP_TEXT_CENTER);
    text(d, "LUCASFILM TRADEMARKS USED UNDER LICENSE", SCR_CX, 236, 62, VP_TEXT_CENTER);
}

/* ESB's scoring-page star in front of the enemies that shoot back */
static void draw_mark(vp_dvg *d, float x, float y, float r)
{
    for (int i = 0; i < 3; i++) {
        float a = 3.14159265f * i / 3.0f + 1.5707963f;
        float dx = cosf(a) * r * ASPECT, dy = sinf(a) * r;
        line2(d, x - dx, y - dy, x + dx, y + dy);
    }
}

/* REBEL SCORING (ESB's list; the 1983 game has its SCORING page in the same place) */
static void draw_scoring(vp_dvg *d)
{
    static const struct { const char *name, *pts; int armed; } ROWS[] = {
        { "SCOUT BIKE",          "25",                  1 },     /* ESB's scale */
        { "STORMTROOPER",        "25",                  1 },
        { "LASER TURRET",        "20",                  1 },
        { "AT-ST",               "50",                  1 },
        { "TIE FIGHTER",         "100",                 1 },
        { "FIREBALL",            "3",                   0 },
        { "MINE",                "7",                   0 },
        { "SHIELD GENERATOR",    "75",                  0 },
        { "SHIELD BUNKER",       "2,500",               0 },
        { "REACTOR CORE",        "2,500",               0 },
        { "FLYING BONUS",        "PROGRESSIVE 5,000",   0 },
        { "REMAINING SHIELDS",   "500 EACH",            0 },
        { "JEDI LETTER",         "5,000",               0 },
        { "JEDI BONUS",          "20,000",              0 },
    };
    const int N = (int)(sizeof ROWS / sizeof ROWS[0]);

    stars_1983(d, v3(0.0f, 1.0f, 0.0f), G.clock);     /* up, as behind the 1983 scoring */
    draw_attract_top(d);
    color2_scale(page_fade());
    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 255, 50, 45, 1.0f);
    text(d, "REBEL SCORING", SCR_CX, 3380, 100, VP_TEXT_CENTER);

    /* rows come up one after another, as the 1983 page scrolls its list in */
    for (int i = 0; i < N; i++) {
        float age = G.pt - 0.4f - i * 0.22f;
        if (age < 0.0f) break;
        float k = fminf(1.0f, age / 0.25f);
        float y = 3150.0f - i * 158.0f;
        if (ROWS[i].armed) {
            color2(d, 255, 235, 50, k);
            draw_mark(d, 560.0f, y + 32.0f, 30.0f);
        }
        color2(d, 255, 70, 55, k);
        text(d, ROWS[i].name, 640, y, 70, VP_TEXT_LEFT);
        color2(d, 255, 235, 50, k);
        text(d, ROWS[i].pts, 3500, y, 70, VP_TEXT_RIGHT);
    }
    if (G.pt > 0.4f + N * 0.22f) {
        float y = 3150.0f - N * 158.0f - 60.0f;
        color2(d, 255, 235, 50, 1.0f);
        draw_mark(d, 400.0f, y + 32.0f, 30.0f);
        color2(d, 255, 70, 55, 1.0f);
        text(d, "10 X SCORING AFTER EARNING JEDI LETTER", 480, y, 66, VP_TEXT_LEFT);
    }
    color2_scale(1.0f);
}

/* FLIGHT INSTRUCTIONS: the 1983 page types its numbered lines in; ESB's has the same
 * title in red over green text. */
static void draw_instr(vp_dvg *d)
{
    char l2[48];
    snprintf(l2, sizeof l2, "   PROTECT YOU FOR %d COLLISIONS", G.start_shields);
    const char *LINES[] = {
        "1. YOUR DEFLECTOR SHIELD WILL", l2, "",
        "2. SHIELD STRENGTH IS LOST WHEN",
        "   ENEMY FIRE STRIKES YOUR CRAFT",
        "   OR YOU HIT TREES OR OBSTACLES", "",
        "3. AIM YOUR LASERS WITH CURSOR TO",
        "   DESTROY SCOUTS, TIE FIGHTERS,",
        "   WALKERS, TROOPERS AND FIREBALLS", "",
        "4. STOP THE IMPERIAL SCOUTS BEFORE",
        "   THEY CAN WARN THE BUNKER", "",
        "5. THE REBEL FLEET IS DEPENDING",
        "   ON YOU TO BRING THE SHIELD DOWN",
        "   AND DESTROY THE DEATH STAR"
    };
    const int N = (int)(sizeof LINES / sizeof LINES[0]);

    stars_1983(d, v3(1.0f, 0.0f, 0.0f), G.clock);     /* sideways, as behind the 1983 instructions */
    draw_attract_top(d);
    color2_scale(page_fade());
    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 255, 50, 45, 1.0f);
    text(d, "FLIGHT INSTRUCTIONS", SCR_CX, 3380, 100, VP_TEXT_CENTER);

    int budget = (int)((G.pt - 0.5f) * 52.0f);   /* characters typed so far */
    color2(d, 60, 255, 65, 1.0f);
    for (int i = 0; i < N && budget > 0; i++) {
        int len = (int)strlen(LINES[i]);
        char buf[48];
        int n = len < budget ? len : budget;
        if (n > (int)sizeof buf - 1) n = (int)sizeof buf - 1;
        memcpy(buf, LINES[i], (size_t)n);
        buf[n] = 0;
        budget -= len > 0 ? len : 6;   /* a blank line is a short pause */
        float y = 3130.0f - i * 160.0f;
        if (n) text(d, buf, 470, y, 72, VP_TEXT_LEFT);
    }
    color2_scale(1.0f);
}

/* ---- MISSION TRANSITIONS (ST_FINISH & ST_CLEAR) ------------------------- */

/* ---- ADMIRAL ACKBAR'S BRIEFING (ST_BRIEF) ----------------------------------
 * After the space battle, as ESB shows Darth Vader between its waves: Ackbar
 * on the screen, his own words from the film, and what comes next - the
 * shield generators at the Endor bunker. */
#define BRIEF_LEN 7.5f      /* was 10.5 with "the forest moon of Endor" (owner, 2026-12-08: shorter, one line) */
static const char *const BRIEF_TXT[4] = {
    "THE DEATH STAR IS PROTECTED BY AN ENERGY SHIELD",
    "GENERATED FROM THE FOREST MOON OF ENDOR.",
    "TAKE A CAPTURED AT-ST TO THE SHIELD BUNKER",
    "AND DESTROY ITS SHIELD GENERATORS!",
};

static void begin_brief(void)
{
    set_state(ST_BRIEF);
    G.brief_snd = 0;
    if (sfx_mode() == SND_MODERN) play_brief_music(G.level);
    else sfx_music_stop(0.8f);
    sfx_fx(SMP_BRIEFING, SFX_TICK, 0.7f, 1.0f);
}

static void step_brief(vp_input *in)
{
    if (G.brief_snd == 0 && G.st > 0.8f) { G.brief_snd = 1; sfx_fx(SMP_ACKBAR_DEFENSE, -1, 1.0f, 1.0f); }
    if (G.st > BRIEF_LEN) start_mission();
    else if (G.st > SKIP_AFTER && in && skip_pressed(in)) { sfx_stop_all(0.15f); start_mission(); }
}

static void draw_brief(vp_dvg *d)
{
    char s[64];
    float t = G.st;
    float a = t < 0.6f ? t / 0.6f : t > BRIEF_LEN - 0.6f ? fmaxf(0.0f, (BRIEF_LEN - t) / 0.6f) : 1.0f;
    color2_scale(a);                        /* the stars fade in and out with the scene */
    stars_draw(d, 0.0f, 0.0f, 0.0f, 0.12f, G.clock);
    color2_scale(1.0f);
    /* the transmission: the picture rolls in line by line, then holds */
    float talk = 0.0f;
    if (t > 0.8f && t < 5.0f) talk = fabsf(sinf(t * 13.0f)) * (0.6f + 0.4f * sinf(t * 3.1f));
    draw_ackbar(d, SCR_CX, 2330.0f, 1000.0f, t, talk, a * (t < 0.35f && ((int)(t * 30.0f) & 1) ? 0.4f : 1.0f));
    /* a viewscreen frame around him */
    color2(d, 70, 125, 255, a * 0.8f);
    float x0 = SCR_CX - 1250.0f, x1 = SCR_CX + 1250.0f, y0 = 1060.0f, y1 = 3380.0f;
    line2(d, x0 + 120, y1, x1 - 120, y1); line2(d, x1 - 120, y1, x1, y1 - 120);
    line2(d, x1, y1 - 120, x1, y0); line2(d, x1, y0, x0, y0);
    line2(d, x0, y0, x0, y1 - 120); line2(d, x0, y1 - 120, x0 + 120, y1);
    vp_text_font(VP_FONT_ASTEROIDS);
    color2(d, 255, 230, 40, a);
    text(d, "ADMIRAL ACKBAR", SCR_CX, 3640, 120, VP_TEXT_CENTER);
    color2(d, 75, 225, 255, a * 0.9f);
    text(d, "REBEL FLAGSHIP HOME ONE", SCR_CX, 3480, 64, VP_TEXT_CENTER);
    /* his words, typed in */
    static const float Y[4] = { 870, 750, 560, 440 };
    for (int i = 0; i < 4; i++) {
        float ti = t - (0.8f + 1.0f * i + (i >= 2 ? 0.5f : 0.0f));
        if (ti <= 0) continue;
        int n = (int)(ti * 34.0f), len = (int)strlen(BRIEF_TXT[i]);
        if (n > len) n = len;
        snprintf(s, sizeof s, "%.*s", n, BRIEF_TXT[i]);
        if (i < 2) color2(d, 120, 255, 120, a);
        else       color2(d, 255, 235, 50, a);
        text(d, s, SCR_CX, Y[i], 68, VP_TEXT_CENTER);
    }
    /* the scouts that got away in the speeder chase have warned the bunker */
    if (W.alarm > 0 && t > 3.5f && ((int)(t * 3.0f) & 1)) {
        color2(d, 255, 70, 50, a);
        snprintf(s, sizeof s, W.alarm >= ALARM_SEGS ? "THE EMPIRE IS ALERTED - EXPECT HEAVY RESISTANCE"
                                                    : "THE BUNKER GARRISON IS ALERTED");
        text(d, s, SCR_CX, 250, 62, VP_TEXT_CENTER);
    }
}

/* ---- THE SHUTTLE TYDIRIUM THROUGH THE BLOCKADE (ST_SHUTTLE) ---------------
 * At a game's start, before the speeder chase, as in the film: the stolen
 * Imperial shuttle flies at the blockade, Vader's Super Star Destroyer over
 * it, the forest moon and the Death Star beyond in the shield.
 *   0.0..3.0  the approach (Han: a bad feeling about this)
 *   3.0..5.6  Imperial control asks for cargo and destination
 *   5.6..8.4  the clearance code goes out, the shuttle under scrutiny (Han: fly casual)
 *   8.4..11.5 code accepted: the shield drops and the shuttle turns for Endor
 * Fire skips it after 2 s. */
#define SHUTTLE_LEN 11.5f
#define SHUT_OK     8.4f            /* the code is accepted, the shield goes down */
#define ENDOR_SX 3220.0f
#define ENDOR_SY 2420.0f
#define ENDOR_SR 640.0f

static void begin_shuttle(void)
{
    set_state(ST_SHUTTLE);
    G.shut_snd = 0;
    if (sfx_mode() == SND_MODERN) sfx_music_stop(0.8f);
    else play_music(MUS_DESCENT, 1.0f, 0);
}

static void step_shuttle(vp_input *in)
{
    static const struct { float t; int smp, fb; float vol; } CUE[] = {
        { 0.00f, SMP_SHUTTLE_ENG,   -1,          0.55f },
        { 0.30f, SMP_TYD_SCENE,     -1,          1.00f },     /* the whole dialogue, 11 s */
        { SHUT_OK, SMP_SHIELD_OFF,  SFX_FB_DOWN, 0.80f },
        { 8.90f, SMP_SHUTTLE_FLYBY, SFX_WHOOSH,  0.90f },
    };
    while (G.shut_snd < (int)(sizeof CUE / sizeof CUE[0]) && G.st >= CUE[G.shut_snd].t) {
        sfx_fx(CUE[G.shut_snd].smp, CUE[G.shut_snd].fb, CUE[G.shut_snd].vol, 1.0f);
        G.shut_snd++;
    }
    if (G.st > SHUTTLE_LEN || (G.st > SKIP_AFTER && in && skip_pressed(in))) {
        sfx_stop_all(0.15f);
        start_mission();
    }
}

/* where the shuttle is at time t, and its heading (yaw, pitch, roll) */
static vec3 shuttle_at(float t, float *yaw, float *pitch, float *roll)
{
    float ta = fminf(t, SHUT_OK);
    vec3 p = v3(3.0f + 0.35f * ta, -5.0f + 0.25f * ta, 32.0f + 5.5f * ta);
    *yaw = 0.55f; *pitch = 0.10f; *roll = 0.03f * sinf(t * 0.9f);
    if (t > SHUT_OK) {                      /* turning away for the forest moon */
        float tau = t - SHUT_OK;
        vec3 dir = vnorm(v3((ENDOR_SX - SCR_CX) / (2300.0f * ASPECT), (ENDOR_SY - SCR_CY) / 2300.0f, 1.0f));
        float sp = 5.5f * tau + 22.0f * tau * tau;
        vec3 straight = v3(0.0f, 0.0f, 5.5f * tau);
        float b = fminf(1.0f, tau / 1.2f);
        p = vadd(p, vadd(vscale(straight, 1.0f - b), vscale(dir, sp * b)));
        *yaw = 0.55f + (atan2f(dir.x, dir.z) - 0.55f) * b;
        *pitch = 0.10f + (asinf(dir.y) - 0.10f) * b;
        *roll = -0.45f * sinf(3.14159f * fminf(1.0f, tau / 2.0f));
    }
    return p;
}

static void draw_shuttle_scene(vp_dvg *d)
{
    float t = G.st;
    float fade = fminf(1.0f, t / 0.6f) * (t > SHUTTLE_LEN - 0.6f ? fmaxf(0.0f, (SHUTTLE_LEN - t) / 0.6f) : 1.0f);
    camera c = { 0 };
    c.focal = 2300.0f;
    c.near_z = 0.5f;
    c.fog_near = 4000.0f;
    c.fog_far = 9000.0f;
    cam_set(&c, v3(0.0f, 0.0f, 0.0f), 0.0f, 0.0f, 0.0f);
    float dsx = 2640.0f, dsy = 3120.0f, dsr = 190.0f;
    stars_hide_disc(ENDOR_SX, ENDOR_SY, ENDOR_SR);  /* no stars through the moon or the station */
    stars_hide_disc(dsx, dsy, dsr);
    color2_scale(fade);
    stars_draw(d, 0.0f, 0.0f, 0.0f, 0.10f, G.clock);
    color2_scale(1.0f);
    v3d_begin(d, &c);
    v3d_set_fade(fade);

    /* the forest moon and the Death Star beyond, the shield over the moon
     * (dashed, flickering); it goes out when the code is accepted */
    draw_endor2d(d, ENDOR_SX, ENDOR_SY, ENDOR_SR, fade, dsx, dsy, dsr);
    draw_station2d(d, dsx, dsy, dsr, fade, G.clock);
    float sk = t < SHUT_OK ? 0.55f + 0.2f * sinf(t * 7.0f)
                           : (t < SHUT_OK + 0.7f && ((int)(t * 18.0f) & 1) ? 0.5f * (1.0f - (t - SHUT_OK) / 0.7f) : 0.0f);
    if (sk > 0.0f) {
        float rr = ENDOR_SR * 1.13f;
        for (int k = 0; k < 36; k += 2) {
            float a0 = 6.2831853f * k / 36.0f, a1 = 6.2831853f * (k + 1) / 36.0f;
            v3d_line_screen(ENDOR_SX + rr * ASPECT * cosf(a0), ENDOR_SY + rr * sinf(a0),
                            ENDOR_SX + rr * ASPECT * cosf(a1), ENDOR_SY + rr * sinf(a1),
                            0.0000025f, 90, 200, 255, sk * fade);
        }
    }

    /* Vader's Super Star Destroyer over us, huge and close */
    draw_executor(v3(-450.0f, -620.0f, 1250.0f - 4.0f * t), 0.75f, 0.0f, 0.0f, 6.0f);

    /* the shuttle Tydirium ahead of us */
    float yw, pt, rl;
    vec3 sp = shuttle_at(t, &yw, &pt, &rl);
    float rot[9];
    rot_matrix(rot, yw, pt, rl);
    draw_shuttle(sp, rot, 1.0f, G.clock);
    v3d_flush();
    v3d_set_fade(1.0f);

    /* under scrutiny: the blockade's sensors lock on it (red brackets) */
    float sx, sy, sz;
    if (t > 3.0f && t < SHUT_OK && cam_project(&c, vadd(sp, v3(0.0f, 3.0f, 0.0f)), &sx, &sy, &sz) &&
        ((int)(t * 5.0f) & 1)) {
        float h = fmaxf(120.0f, c.focal * 9.0f / sz), w = h * 1.1f, l = h * 0.35f;
        color2(d, 255, 60, 50, fade);
        for (int qx = -1; qx <= 1; qx += 2)
            for (int qy = -1; qy <= 1; qy += 2) {
                float x = sx + qx * w, y = sy + qy * h;
                line2(d, x, y, x - qx * l, y);
                line2(d, x, y, x, y - qy * l);
            }
    }

    /* the words below */
    vp_text_font(VP_FONT_ASTEROIDS);
    if (t < 3.0f) {
        color2(d, 75, 225, 255, fade);
        text(d, "SHUTTLE TYDIRIUM", SCR_CX, 560, 110, VP_TEXT_CENTER);
        color2(d, 255, 230, 40, fade);
        text(d, "APPROACHING THE IMPERIAL BLOCKADE", SCR_CX, 400, 72, VP_TEXT_CENTER);
    } else if (t < 5.6f) {
        color2(d, 255, 60, 50, 1.0f);
        text(d, "IMPERIAL CONTROL", SCR_CX, 560, 100, VP_TEXT_CENTER);
        text(d, "STATE YOUR CARGO AND DESTINATION", SCR_CX, 400, 72, VP_TEXT_CENTER);
    } else if (t < SHUT_OK) {
        float u = (t - 5.6f) / (SHUT_OK - 0.4f - 5.6f);
        if (u > 1.0f) u = 1.0f;
        if ((int)(t * 3.0f) & 1 || u >= 1.0f) {
            color2(d, 255, 230, 40, 1.0f);
            text(d, "TRANSMITTING CLEARANCE CODE", SCR_CX, 560, 90, VP_TEXT_CENTER);
        }
        float x0 = 1050.0f, x1 = 3046.0f, y0 = 360.0f, y1 = 450.0f;
        color2(d, 255, 230, 40, 1.0f);
        line2(d, x0, y0, x1, y0); line2(d, x1, y0, x1, y1);
        line2(d, x1, y1, x0, y1); line2(d, x0, y1, x0, y0);
        for (float x = x0 + 30.0f; x < x0 + (x1 - x0) * u - 10.0f; x += 60.0f)
            line2(d, x, y0 + 18.0f, x, y1 - 18.0f);
    } else {
        color2(d, 60, 255, 70, fade);
        text(d, "CODE ACCEPTED", SCR_CX, 560, 110, VP_TEXT_CENTER);
        color2(d, 75, 225, 255, fade);
        text(d, "SHIELD DEACTIVATED - PROCEED TO ENDOR", SCR_CX, 400, 72, VP_TEXT_CENTER);
    }
}

/* ---- REBEL FLEET HYPERSPACE JUMP INTRO (ST_FLEET, before Battle of Endor) --
 * Three-beat ROTJ film sequence (~9.6 s, skippable with Fire after 2.0 s):
 *   1) 0.0..4.2 s : Side profile of the Rebel Fleet gliding across the screen
 *                   (Home One, MC80, Nebulon-B Medical Frigate, CR90 Corvettes,
 *                    GR-75 Transports, Millennium Falcon, X/Y/A/B-Wings).
 *   2) 4.2..6.25 s: Staggered jump to lightspeed (ships stretch & flash off
 *                   into cyan hyperspace streaks -> radial hyperspace tunnel).
 *   3) 6.25..9.6 s: Hard cut to the Forest Moon of Endor & half-built Death
 *                   Star II as the Rebel strike force emerges from hyperspace! */
#define FLEET_LEN 9.6f

enum {
    FL_MONCAL = 0, FL_NEBULON, FL_CORVETTE, FL_TRANSPORT,
    FL_FALCON, FL_XWING, FL_YWING, FL_AWING, FL_BWING
};

typedef struct {
    int   kind;
    float x0, y, z, vx, sc, jump_t, roll;
} fleet_ship;

static const fleet_ship FLEET_SIDE[] = {
    /* Capital ships in majestic parallax depth with clean visual separation */
    { FL_MONCAL,    -178.0f,  92.0f, 315.0f, 44.0f, 1.05f, 4.92f,  0.00f }, /* Home One (upper) */
    { FL_MONCAL,    -275.0f, -96.0f, 415.0f, 48.0f, 0.85f, 5.02f,  0.02f }, /* Liberty MC80 (lower far) */
    { FL_NEBULON,   -122.0f, -18.0f, 168.0f, 38.0f, 0.94f, 4.78f,  0.00f }, /* Nebulon-B Frigate (center hero) */
    { FL_CORVETTE,   -70.0f,  60.0f, 148.0f, 35.0f, 0.88f, 4.66f,  0.03f }, /* CR90 Corvette #1 */
    { FL_CORVETTE,    -8.0f, -68.0f, 212.0f, 37.0f, 0.82f, 4.72f, -0.02f }, /* CR90 Corvette #2 */
    { FL_TRANSPORT, -155.0f, -52.0f, 156.0f, 35.0f, 0.86f, 4.84f,  0.01f }, /* GR-75 Transport #1 */
    { FL_TRANSPORT,   28.0f,  26.0f, 240.0f, 39.0f, 0.80f, 4.88f, -0.02f }, /* GR-75 Transport #2 */
    /* Millennium Falcon & Rebel Starfighter Squadrons in foreground */
    { FL_FALCON,     -56.0f,   8.0f,  62.0f, 22.0f, 0.94f, 4.52f, -0.08f }, /* Millennium Falcon */
    { FL_XWING,      -30.0f,  24.0f,  48.0f, 20.0f, 0.95f, 4.26f, -0.06f }, /* Red Leader X-Wing */
    { FL_XWING,      -58.0f,  20.0f,  54.0f, 21.0f, 0.92f, 4.32f, -0.04f }, /* Red Two X-Wing */
    { FL_YWING,      -26.0f, -18.0f,  58.0f, 19.0f, 0.88f, 4.44f,  0.04f }, /* Gold Leader Y-Wing */
    { FL_YWING,      -52.0f, -24.0f,  66.0f, 19.0f, 0.85f, 4.48f,  0.03f }, /* Gold Two Y-Wing */
    { FL_AWING,      -10.0f,  -4.0f,  44.0f, 22.0f, 0.85f, 4.22f, -0.09f }, /* Green Leader A-Wing */
    { FL_AWING,      -66.0f,  30.0f,  52.0f, 22.0f, 0.85f, 4.36f, -0.05f }, /* Green Two A-Wing */
    { FL_BWING,      -68.0f,  -2.0f,  58.0f, 19.0f, 0.88f, 4.40f,  0.02f }, /* Blue Leader B-Wing */
    { FL_BWING,      -18.0f,  34.0f,  72.0f, 20.0f, 0.84f, 4.58f, -0.03f }, /* Blue Two B-Wing */
};

/* A ship dropping out of lightspeed, as in the film: it comes in fast from
 * behind along its course and brakes hard onto its place *p, while the light
 * streak behind it lags and is drawn in after it (the tail brakes slower than
 * the head). D: how far back it appears, L: how much longer the streak is,
 * w: the streak's width. Returns 0 before the ship's moment ta. */
#define EMERGE_T 0.55f
static int fleet_emerge(vec3 *p, vec3 vel, float t, float ta, float D, float L, float w)
{
    if (t < ta) return 0;
    float a = (t - ta) / EMERGE_T;
    if (a >= 1.0f) return 1;
    vec3 dir = vnorm(vel), fin = *p;
    float h = (1.0f - a) * (1.0f - a) * (1.0f - a) * (1.0f - a);   /* the head: out fast, stops */
    float s = (1.0f - a) * (1.0f - a);                              /* the tail: follows after */
    vec3 head = vsub(fin, vscale(dir, D * h));
    vec3 tail = vsub(fin, vscale(dir, (D + L) * s));
    vec3 side = vscale(vnorm(v3(-dir.z, 0.0f, dir.x)), w), up = v3(0, w, 0);   /* across the course */
    float k = 1.0f - a;
    v3d_no_obj();
    v3d_color((int)(150 + 105 * k), (int)(230 + 25 * k), 255);
    v3d_line(tail, head);
    v3d_line(vadd(tail, side), vadd(head, vscale(side, 0.4f)));
    v3d_line(vsub(tail, side), vsub(head, vscale(side, 0.4f)));
    v3d_line(vadd(tail, up), vadd(head, vscale(up, 0.4f)));
    v3d_line(vsub(tail, up), vsub(head, vscale(up, 0.4f)));
    if (a < 0.18f) {                        /* the flash where it drops out */
        float r = w * (2.5f + 6.0f * a);
        v3d_color(255, 255, 255);
        v3d_line(vsub(head, vscale(side, r / w)), vadd(head, vscale(side, r / w)));
        v3d_line(vsub(head, v3(0, r, 0)), vadd(head, v3(0, r, 0)));
    }
    *p = head;
    return 1;
}

static void draw_fleet_craft(int kind, vec3 pos, float yaw, float pitch, float roll, float sc, float t)
{
    float rot[9];
    rot_matrix(rot, yaw, pitch, roll);
    switch (kind) {
    case FL_MONCAL:    draw_moncal(pos, yaw, pitch, roll, sc); break;
    case FL_NEBULON:   draw_nebulon_b(pos, yaw, pitch, roll, sc); break;
    case FL_CORVETTE:  draw_corvette(pos, yaw, pitch, roll, sc); break;
    case FL_TRANSPORT: draw_transport(pos, yaw, pitch, roll, sc); break;
    case FL_FALCON:    draw_millennium_falcon_3d(pos, rot, sc, t); break;
    case FL_XWING:     draw_xwing_m(pos, rot, sc); break;
    case FL_YWING:     draw_ywing_m(pos, rot, sc); break;
    case FL_AWING:     draw_awing_m(pos, rot, sc); break;
    case FL_BWING:     draw_bwing_m(pos, rot, sc); break;
    }
}

static void begin_fleet(void)
{
    set_state(ST_FLEET);
    G.fleet_snd = 0;
    if (sfx_mode() == SND_MODERN) play_brief_music(G.level);
    else play_music(MUS_DESCENT, 1.0f, 0);
}

static void step_fleet(vp_input *in)
{
    /* Ackbar before the jump (2.0 s, over by the jump at 4.2 s); Lando's
     * "All wings, report in" belongs after it and opens the space battle.
     * (fleet_snd 10: the engines have started, Ackbar not yet) */
    if (G.fleet_snd == 0) {                     /* the fleet's engines, a quiet bed up to the jump */
        G.fleet_snd = 10;
        sfx_fx(SMP_FLEET_ENG, -1, 0.30f, 1.0f);
    }
    if (G.fleet_snd == 10 && G.st > 1.20f) {
        G.fleet_snd = 1;
        sfx_fx(SMP_ACKBAR_FORCE, -1, 1.0f, 1.0f);
    }
    /* the jump: the wind-up peaks 2.05 s in, as the fleet goes (4.2..5.0 s);
     * the drop out of lightspeed on the cut to Endor (6.25 s) */
    if (G.fleet_snd == 1 && G.st > 2.55f) {
        G.fleet_snd = 2;
        sfx_fx(SMP_HYPER_IN, SFX_WHOOSH, 1.0f, 1.0f);
    }
    if (G.fleet_snd == 2 && G.st > 6.20f) {
        G.fleet_snd = 3;
        sfx_fx(SMP_HYPER_OUT, SFX_WHOOSH, 1.0f, 1.0f);
    }
    if (G.fleet_snd == 3 && G.st > 6.55f) {
        G.fleet_snd = 4;
        sfx_fx(SMP_WEDGE_SIZE, -1, 1.0f, 1.0f);
    }
    if (G.fleet_snd == 4 && G.st > 8.25f) {      /* 1.3 s: done as the scene ends at 9.6 s */
        G.fleet_snd = 5;
        sfx_fx(SMP_ACKBAR_TRAP, -1, 1.0f, 1.0f);
    }
    if (G.st > FLEET_LEN) start_mission();
    else if (G.st > SKIP_AFTER && in && skip_pressed(in)) { sfx_stop_all(0.15f); start_mission(); }
}

static void draw_fleet(vp_dvg *d)
{
    float t = G.st;
    camera c = { 0 };
    c.focal = 2300.0f;
    c.near_z = 0.5f;
    c.fog_near = 650.0f;
    c.fog_far = 1500.0f;
    cam_set(&c, v3(0.0f, 0.0f, 0.0f), 0.0f, 0.0f, 0.0f);

    if (t < 5.30f) {
        /* ---- Phase 1 & 2a: Side view of Rebel Fleet gliding left -> right & jumping to hyperspace ---- */
        float fade_in = fminf(1.0f, t / 0.55f);
        color2_scale(fade_in);
        stars_draw(d, t * 0.015f, 0.0f, 0.0f, 0.12f, G.clock);
        color2_scale(1.0f);
        v3d_begin(d, &c);
        v3d_set_fade(fade_in);

        const int NF = (int)(sizeof FLEET_SIDE / sizeof FLEET_SIDE[0]);
        for (int i = 0; i < NF; i++) {
            const fleet_ship *f = &FLEET_SIDE[i];
            float t_move = fminf(t, f->jump_t);
            float x = f->x0 + f->vx * t_move;
            if (t < f->jump_t) {
                /* Gliding cleanly in side profile (+pi/2 yaw, subtle 3D angle) */
                draw_fleet_craft(f->kind, v3(x, f->y, f->z), 1.5707963f, 0.02f, f->roll, f->sc, t);
            } else {
                /* Jumping to lightspeed: ship accelerates violently right & leaves cyan-white streak! */
                float dt = t - f->jump_t;
                if (dt < 0.24f) {
                    float boost = 1400.0f * dt * dt * (f->z / 90.0f);
                    draw_fleet_craft(f->kind, v3(x + boost, f->y, f->z), 1.5707963f, 0.0f, f->roll, f->sc, t);
                }
                if (dt < 0.45f) {
                    float k = 1.0f - dt / 0.45f;
                    float len = (180.0f + 2200.0f * dt) * (f->z / 120.0f);
                    v3d_no_obj();
                    v3d_color((int)(145 + 110 * k), (int)(225 + 30 * k), 255);
                    v3d_line(v3(x - 10.0f, f->y, f->z), v3(x + len, f->y, f->z));
                    v3d_line(v3(x - 4.0f,  f->y + 0.9f * f->sc, f->z), v3(x + len * 0.85f, f->y + 0.4f * f->sc, f->z));
                    v3d_line(v3(x - 4.0f,  f->y - 0.9f * f->sc, f->z), v3(x + len * 0.85f, f->y - 0.4f * f->sc, f->z));
                    if (dt < 0.16f) {
                        /* Crisp hyperspace flash star at jump point */
                        float r = (3.5f + 16.0f * dt) * f->sc * (f->kind <= FL_TRANSPORT ? 2.5f : 1.0f);
                        v3d_color(255, 255, 255);
                        v3d_line(v3(x - r, f->y, f->z), v3(x + r, f->y, f->z));
                        v3d_line(v3(x, f->y - r * 0.7f, f->z), v3(x, f->y + r * 0.7f, f->z));
                    }
                }
            }
        }
        v3d_flush();
        v3d_set_fade(1.0f);
        /* (no words below any more: "REBEL FLEET - STAGING AREA", "JUMP TO
         * HYPERSPACE" and "ENDOR SYSTEM - DEATH STAR II" are out, owner 2026-12-13) */
    } else if (t < 6.25f) {
        /* ---- Phase 2b: Radial Hyperspace Star-Streak Tunnel ---- */
        float u = (t - 5.30f) / 0.95f; /* 0..1 */
        unsigned h = 0x517cc1b7u;
        for (int i = 0; i < 90; i++) {
            h ^= h << 13; h ^= h >> 17; h ^= h << 5;
            float ang = 6.2831853f * (float)(h & 4095) / 4096.0f;
            h ^= h << 13; h ^= h >> 17; h ^= h << 5;
            float ph = fmodf((float)(h & 4095) / 4096.0f + u * 2.6f, 1.0f);
            float r0 = 70.0f + ph * ph * 1950.0f;
            float r1 = r0 + 260.0f + ph * 1050.0f;
            float ca = cosf(ang) * ASPECT, sa = sinf(ang);
            float br = fminf(1.0f, ph * 2.5f);
            if ((i % 3) == 0) color2(d, 245, 252, 255, br);
            else              color2(d, 85, 215, 255, br * 0.9f);
            line2(d, SCR_CX + r0 * ca, SCR_CY + r0 * sa, SCR_CX + r1 * ca, SCR_CY + r1 * sa);
        }
        /* Re-entry flash peaking just before the hard cut to Endor */
        if (u > 0.80f) {
            float fl = (u - 0.80f) / 0.20f;
            color2(d, 220, 248, 255, fl);
            for (int k = 0; k < 12; k++) {
                float a = 6.2831853f * k / 12.0f;
                float r = 220.0f + 1600.0f * fl;
                line2(d, SCR_CX, SCR_CY, SCR_CX + r * ASPECT * cosf(a), SCR_CY + r * sinf(a));
            }
        }
    } else {
        /* ---- Phase 3: Hard Cut to Endor & Half-Built Death Star II! ---- */
        float u = (t - 6.25f) / (FLEET_LEN - 6.25f); /* 0..1 */
        float fade_out = t > FLEET_LEN - 0.65f ? fmaxf(0.0f, (FLEET_LEN - t) / 0.65f) : 1.0f;
        float ds_x = 1840.0f, ds_y = 2480.0f, ds_r = 490.0f + 125.0f * u;
        stars_hide_disc(2760.0f, 1520.0f, 1280.0f);  /* no stars through the moon or the station */
        stars_hide_disc(ds_x, ds_y, ds_r);
        color2_scale(fade_out);
        stars_draw(d, 0.0f, 0.0f, 0.0f, 0.25f, G.clock);
        color2_scale(1.0f);

        v3d_begin(d, &c);
        v3d_set_fade(fade_out);

        /* Giant Forest Moon of Endor behind, half-built Death Star II looming in front! */
        draw_endor2d(d, 2760.0f, 1520.0f, 1280.0f, fade_out, ds_x, ds_y, ds_r);
        draw_station2d(d, ds_x, ds_y, ds_r, fade_out, G.clock);

        /* Rebel strike force emerging from hyperspace & flying toward Endor / Death Star II */
        float e = fminf(1.0f, (t - 6.25f) / 0.40f);
        float snap = 1.0f - (1.0f - e) * (1.0f - e) * (1.0f - e); /* crisp hyperspace deceleration! */

        /* Capital ships flanking cleanly in the distance toward Death Star II;
         * they drop out of lightspeed first, one after another (fleet_emerge) */
        {
            vec3 p = v3(-120.0f + 12.0f * u, -16.0f + 6.0f * u, 285.0f + 40.0f * u);
            if (fleet_emerge(&p, v3(12.0f, 6.0f, 40.0f), t, 6.25f, 160.0f, 260.0f, 5.0f))
                draw_moncal(p, 0.26f, 0.04f, 0.04f, 0.72f);
            p = v3( 120.0f - 10.0f * u, -10.0f + 8.0f * u, 232.0f + 35.0f * u);
            if (fleet_emerge(&p, v3(-10.0f, 8.0f, 35.0f), t, 6.34f, 140.0f, 230.0f, 4.0f))
                draw_nebulon_b(p, -0.28f, 0.05f, -0.04f, 0.76f);
            p = v3(-76.0f + 6.0f * u,  -48.0f + 10.0f * u, 175.0f + 32.0f * u);
            if (fleet_emerge(&p, v3(6.0f, 10.0f, 32.0f), t, 6.42f, 110.0f, 190.0f, 3.0f))
                draw_corvette(p, 0.18f, 0.06f, 0.03f, 0.68f);
        }

        /* Millennium Falcon & Rebel fighters snapping out of hyperspace & banking toward Death Star II */
        {
            float fz = 16.0f + 18.0f * snap + 48.0f * u;
            float fx = -6.0f - 5.0f * u;
            float fy = -8.5f + 7.5f * u;
            float rot[9];
            rot_matrix(rot, -0.14f, 0.08f, -0.22f + 0.14f * u);
            vec3 fp = v3(fx, fy, fz);
            if (fleet_emerge(&fp, v3(-5.0f, 7.5f, 48.0f), t, 6.50f, 15.0f, 40.0f, 1.0f))
                draw_millennium_falcon_3d(fp, rot, 0.90f, t);

            /* Escort X-Wings, A-Wing, Y-Wing & B-Wing flying in tight attack formation */
            static const struct { int kind; float x0, y0, z0, vx, vy, vz, yaw, roll, sc; } ESC[5] = {
                { FL_XWING, -22.0f, -2.0f, 22.0f,  2.0f, 6.0f, 52.0f,  0.08f, -0.28f, 0.95f },
                { FL_XWING,  14.0f, -3.0f, 25.0f, -3.5f, 7.0f, 55.0f, -0.16f,  0.22f, 0.95f },
                { FL_AWING,  24.0f,  8.0f, 20.0f, -6.0f, 5.0f, 62.0f, -0.22f,  0.34f, 0.88f },
                { FL_YWING, -30.0f,-13.0f, 34.0f,  4.0f, 7.5f, 44.0f,  0.12f, -0.14f, 0.88f },
                { FL_BWING,  18.0f,-19.0f, 36.0f, -3.5f, 7.0f, 42.0f, -0.14f,  0.16f, 0.88f },
            };
            for (int k = 0; k < 5; k++) {
                vec3 p = v3(ESC[k].x0 + ESC[k].vx * u,
                            ESC[k].y0 + ESC[k].vy * u,
                            ESC[k].z0 + 14.0f * snap + ESC[k].vz * u);
                if (fleet_emerge(&p, v3(ESC[k].vx, ESC[k].vy, ESC[k].vz), t, 6.56f + 0.07f * k, 18.0f, 30.0f, 0.6f))
                    draw_fleet_craft(ESC[k].kind, p, ESC[k].yaw, 0.08f, ESC[k].roll, ESC[k].sc, t);
            }
        }
        v3d_flush();
        v3d_set_fade(1.0f);

        /* Brief cyan emergence streaks right at the cut (t = 6.25..6.58s) */
        if (t < 6.60f) {
            float ek = 1.0f - (t - 6.25f) / 0.35f;
            color2(d, 155, 235, 255, ek * 0.9f);
            for (int k = 0; k < 18; k++) {
                float a = 6.2831853f * k / 18.0f + 0.17f;
                float r0 = 320.0f + 500.0f * (1.0f - ek);
                float r1 = r0 + 750.0f * ek;
                line2(d, SCR_CX + r0 * ASPECT * cosf(a), SCR_CY + r0 * sinf(a),
                         SCR_CX + r1 * ASPECT * cosf(a), SCR_CY + r1 * sinf(a));
            }
        }
    }
}

/* Live coast-out completion overlay over the gliding 3D scene (ST_FINISH):
 * Immediately celebrates clearing the level, displays your score, and smoothly
 * crossfades the 3D scene out into the starfield of ST_CLEAR (no abrupt cut!). */
static void draw_mission_finish(vp_dvg *d)
{
    float world_fade = G.st < 1.35f ? 1.0f : fmaxf(0.0f, 1.0f - (G.st - 1.35f) / 1.15f);
    /* (no stars here: the level goes out to black first, then the tally's stars
     * come in - owner, 2026-12-05: out, then in, clean) */

    /* Live 3D scene fading down smoothly while top Atari HUD stays 100% crisp! */
    v3d_clip_top(HUD_BOTTOM);
    v3d_set_fade(world_fade);
    color2_scale(world_fade);               /* the level's 2D parts (the speeder's transmission box) too */
    LEVELS[G.level]->draw(d);
    color2_scale(1.0f);
    v3d_set_fade(1.0f);
    draw_lasers(d);
    score_pop_draw(d);
    v3d_clip_top(SCR_MAX);
    draw_hud(d);

    /* no banner: the level's own ending, then the tally (with the score) */
}

/* Authentic 1983 Atari Star Wars PHSNXT / vewnxt wave-clear bonus tally:
 * Keeps the top Atari HUD visible so you watch your score & shield bar update live,
 * then smoothly fades out as stars accelerate into the next mission approach! */
/* how long the tally stays: after the Death Star 5.0 s (PMDSX is fitted to
 * that); else 9.6 s, so the victory fanfare PMEND (its own speed, 2.5 s off
 * its start which fades in over the level's music, the last note faded out at
 * 12.2 s, by tools/fit_music.py) plays out in ST_FINISH's 2.6 s and this
 * (owner: cut off at 7.6 s; a third, then 10 % faster were too fast) */
static float clear_len(void) { return G.level == 3 ? 5.0f : 9.6f; }

/* a tally line: its words steady in yellow, its points in the 1983 flash
 * (owner 2026-12-13: only the bonus points light up) */
static void text_pts(vp_dvg *d, const char *words, const char *pts, float y, float h, float tf, float ft)
{
    char all[96];
    snprintf(all, sizeof all, "%s%s", words, pts);
    float x = SCR_CX - 0.5f * vp_text_width(all, h);
    color2(d, 255, 230, 40, tf);
    text(d, words, x, y, h, VP_TEXT_LEFT);
    color_flash(d, ft, tf);
    text(d, pts, x + vp_text_width(words, h), y, h, VP_TEXT_LEFT);
}

/* the selection's (or the continued game's) bonus is paid after the whole first
 * wave, the Death Star destroyed, as 1983 (SCRWAV in PHENXT; owner 2026-12-20:
 * was after the first level) */
static int diff_bonus_due(void) { return G.level == 3 && G.diff_bonus > 0 && G.diff_bonus_pending; }

static void draw_mission_clear(vp_dvg *d)
{
    char s[64], sc[32];
    float len = clear_len();
    float u  = fminf(1.0f, G.st / len);
    float tf = G.st < 0.45f ? (G.st / 0.45f) : (G.st > len - 0.75f ? fmaxf(0.0f, (len - G.st) / 0.75f) : 1.0f);

    /* Continuous moving starfield that accelerates smoothly into the next stage */
    float sp = G.level == 0 ? (0.4f + 4.8f * u * u) : (0.4f + 1.8f * u * u);
    color2_scale(tf);                       /* the stars come in from black and go out with the page */
    stars_draw(d, 0.0f, 0.0f, 0.0f, sp, G.clock);
    color2_scale(1.0f);

    /* (no rings behind the Death Star's tally: the explosion is over; owner, 2026-12-06) */

    /* Keep top Atari HUD visible live throughout the tally (exact 1983 vewnxt!);
     * it goes out with the page, to black before the next scene */
    color2_scale(G.st > len - 0.75f ? tf : 1.0f);
    draw_hud(d);
    color2_scale(1.0f);

    /* only the points (owner 2026-12-13: too much on it; no level names, no
     * total, no next stage). The score counts up in the HUD above, as 1983's
     * tally. 1983 has every line of it in the flash (VJMFL); the owner: only
     * the bonus points light up, the words stand steady. */
    float ft = (float)G.clock;
    vp_text_font(VP_FONT_ASTEROIDS);
    if (G.level == 3) {
        color2(d, 255, 230, 40, tf);
        text(d, "DEATH STAR II DESTROYED", SCR_CX, 3190, 142, VP_TEXT_CENTER);
    }

    /* Step 1 (0.85s): Shield Energy Bonus (exact 1983 SW_MS_BRE!) */
    if (G.st > 0.85f) {
        color2(d, 255, 230, 40, tf);
        int sh_for_bonus = G.clear_shield_given ? (W.shields - G.clear_shield_added) : W.shields;
        text(d, "BONUS FOR REMAINING SHIELDS", SCR_CX, 2760, 86, VP_TEXT_CENTER);
        snprintf(s, sizeof s, "500 X %d", sh_for_bonus);
        text(d, s, SCR_CX, 2560, 86, VP_TEXT_CENTER);
        fmt_commas(sc, sizeof sc, G.bonus_shown);
        snprintf(s, sizeof s, "+%s", sc);
        color_flash(d, ft, tf);
        text(d, s, SCR_CX, 2300, 126, VP_TEXT_CENTER);
        if (W.jedi_new > 0 && !W.jedi_bits)     /* the JEDI word complete: its points */
            text_pts(d, "JEDI BONUS ", "+20,000", 2020, 86, tf, ft);
    }

    /* the speeder chase's transmission bonus (given at the level's end;
     * owner 2026-12-09: was not shown here) */
    if (G.level == 0 && G.st > 0.85f && W.alarm_bonus > 0) {
        fmt_commas(sc, sizeof sc, W.alarm_bonus);
        snprintf(s, sizeof s, "+%s", sc);
        text_pts(d, "TRANSMISSION BONUS ", s, 1800, 86, tf, ft);
    }

    /* Step 2 (1.85s): Difficulty Select Bonus, once the first wave is done (diff_bonus_due) */
    if (diff_bonus_due() && G.st > 1.85f) {
        fmt_commas(sc, sizeof sc, G.diff_bonus);
        snprintf(s, sizeof s, "+%s", sc);
        text_pts(d, G.cont_bonus ? "CONTINUED PLAY BONUS " : "DIFFICULTY BONUS ", s, 1580, 88, tf, ft);
    }

    /* Step 3 (2.65s): Deflector Shield Restored (1983 MS.BSE) */
    if (G.st > 2.65f) {
        color2(d, 120, 255, 120, tf);
        if (G.clear_shield_full) text(d, "SHIELD AT FULL STRENGTH", SCR_CX, 1240, 86, VP_TEXT_CENTER);
        else if (G.bonus_shields > 0) {
            /* (as many as went on: the cap may take fewer) */
            snprintf(s, sizeof s, "%d ADDED TO DEFLECTOR SHIELD",
                     G.clear_shield_given ? G.clear_shield_added : G.bonus_shields);
            text(d, s, SCR_CX, 1240, 86, VP_TEXT_CENTER);
        }
    }
}

/* ---- step ----------------------------------------------------------------- */

/* Shot down (ST_DEAD), after the 1983 game's death (PHES0D): nothing moves but
 * the explosions and, in space, the view rolling over; Obi-Wan says
 * "Remember... the Force will be with you. Always." (PHIEGM). 1983 counts two
 * seconds of frames; here first the destruction streaks burst across the screen
 * (DEAD_STREAK), then the world fades slowly under the growing GAME OVER. */
#define DEAD_LEN    2.4f         /* 1983 PHES0D: 2 s (40 frames at 20) */
#define DEAD_STREAK 1.7f         /* the destruction streaks */
#define DEAD_GROW   1.6f         /* GAME OVER grows to full size (1983 VWMOVR: 32 frames) */
static void dead_step(float dt)
{
    W.time += dt;
    if (W.hit_flash > 0) W.hit_flash -= dt;
    W.shake -= W.shake * 3.0f * dt;
    boom_update(dt);
    score_pop_update(dt);
    alert_update(dt);
    update_lasers(dt);
    if (G.level == 1) {                     /* space: roll over (1983: -0x04FF a frame, 1.6 rad/s) */
        float a = -1.6f * dt, c = cosf(a), s = sinf(a);
        vec3 r = W.cam.r, u = W.cam.u;
        W.cam.r = vadd(vscale(r, c), vscale(u, s));
        W.cam.u = vsub(vscale(u, c), vscale(r, s));
    }
}

static void play_step(float dt, int fire)
{
    const level_api *lv = LEVELS[G.level];
    W.time += dt;
    sfx_say_update(dt);
    if (W.hit_flash > 0) W.hit_flash -= dt;
    W.shake -= W.shake * 3.0f * dt;
    W.cross_x = SCR_CX + W.aimx * 1700.0f;
    W.cross_y = SCR_CY + W.aimy * 1400.0f;
    int won = lv->update(dt);
    if (W.ds_blown == 1) {                  /* the Death Star goes: its music (modern) */
        W.ds_blown = 2;
        if (sfx_mode() == SND_MODERN && !W.demo) play_music(MUS_DSDEST, 1.0f, 0);
    }
    /* Mid-wave second Star Wars jingle (played ONCE halfway through the wave,
     * exact 1983 Atari Star Wars style — no permanent music looping!) */
    if (!G.mid_jingle_done && !W.demo && !won &&
        !(G.level != 2 && sfx_mode() == SND_MODERN) &&       /* the chase / space fight / tunnel score runs on */
        (lv->progress() >= 45 || W.time >= 11.5f || !sfx_music_playing())) {
        G.mid_jingle_done = 1;
        play_music(LEVEL_MID_MUSIC[G.level], 1.0f, 0);
    }
    /* no silence in a long wave: when a track ends, the level's two take turns
     * (not once the level is done, its ending's music to come: owner 2026-12-15,
     * after the core a level track came in before the Death Star's) */
    if (!W.demo && !won && G.state == ST_PLAY && W.time > 1.0f && !sfx_music_playing() &&
        lv->progress() < 100) {
        G.mid_jingle_done = 1;
        play_music((G.refill_n++ & 1) ? LEVEL_MID_MUSIC[G.level] : G.level_track, 1.0f, 0);
    }
    fb_update(dt);
    boom_update(dt);
    score_pop_update(dt);
    alert_update(dt);
    jedi_update(dt);
    G.fire_cd -= dt;
    if (W.cinematic || W.shields < 0) G.fire_queue = 0;    /* no shots saved up through a cut scene */
    if (fire && G.fire_cd <= 0 && W.shields >= 0 && !W.cinematic) {   /* SHIELD GONE still fights */
        fire_laser();
#ifdef _WIN32
        G.fire_cd = 0.2f;                   /* the PC: held fires on, five a second */
#else
        G.fire_cd = 0.07f;                  /* the cabinet: tapped, up to ~14 a second */
        if (G.fire_queue > 0) G.fire_queue--;
#endif
    }
    update_lasers(dt);
    if (W.shields < 0) {
        if (G.state == ST_PLAY) {
            /* shot down with the shield gone: as in 1983 (PHIS0D) the voices
             * stop, the enemies' shots are gone, the world stands still */
            set_state(ST_DEAD);
            W.dying = 1;
            fb_clear();
            sfx_say_reset();
            sfx_music_stop(1.2f);
            LEVELS[G.level]->stop();            /* the engines die away */
            boom_spawn(vadd(W.cam.pos, vscale(W.cam.f, 6.0f)), 3.0f, 255, 255, 255, 30);
            sfx_fx(SMP_LARGE_EXPL, SFX_BOOM_L, 1.0f, 0.6f);
        }
        return;
    }
    if (won && G.state == ST_PLAY) {
        W.finishing = 1;
        G.bonus = W.shields * 500;          /* 1983's 5,000 per remaining shield on ESB's scale */
        G.bonus_shown = 0;
        G.clear_score_base = W.score;
        G.clear_diff_awarded = 0;
        G.clear_shield_given = 0;
        G.clear_shield_added = 0;
        G.clear_shield_full = (W.shields >= shield_cap());
        set_state(ST_FINISH);
        if (!(G.cur_music == MUS_DSDEST && sfx_music_playing()))   /* let it play out */
            play_music(MUS_VICTORY, 1.0f, 0);
    }
}

/* ---- the service menu (menu.c) --------------------------------------------- */

static rtj_cfg menu_cfg;

static void cfg_from_game(rtj_cfg *c)
{
    c->sound_mode = G.sound_mode; c->free_play = G.free_play; c->attract_sound = G.attract_sound;
    c->invert_y = G.invert_y; c->mouse = G.mouse; c->mouse_sens = G.mouse_sens;
    c->start_shields = G.start_shields; c->difficulty = G.difficulty; c->bonus_shields = G.bonus_shields;
    c->jedi_mode = G.jedi_mode;
    c->view_mode = G.view_mode; c->music_volume = G.music_volume; c->effects_volume = G.effects_volume;
}

static void cfg_to_game(const rtj_cfg *c)
{
    if (c->sound_mode != G.sound_mode) { G.sound_mode = c->sound_mode; sfx_set_mode(G.sound_mode); }
    G.free_play = c->free_play; G.credits.free_play = G.free_play;
    G.attract_sound = c->attract_sound;
    G.invert_y = c->invert_y; G.mouse = c->mouse; G.mouse_sens = c->mouse_sens;
    G.start_shields = c->start_shields; G.difficulty = c->difficulty; G.bonus_shields = c->bonus_shields;
    G.jedi_mode = c->jedi_mode;
    G.view_mode = c->view_mode;
    G.play_view = G.view_mode;
    if (G.state == ST_PLAY && !W.demo) W.view_mode = level_view(G.level, G.view_mode);
    G.music_volume = c->music_volume; G.effects_volume = c->effects_volume;
    sfx_set_levels(G.music_volume, G.effects_volume);
}

/* ESB clears the high scores when the JEDI letters' mode is changed in the
 * test menu (its options 4-6, R6.1:787A -> RA.1:E3E8): the scores were made
 * under other rules. Here when the menu is closed with another mode. */
static void menu_closed(vp_input *in)
{
    menu_fire_parts(in);                    /* the buttons may have been changed */
    save_settings();
    G.menu.open = 0;
    if (G.jedi_mode != G.jedi_mode_open) {
        reset_scores();
        rebuild_roster();
        snprintf(G.msg, sizeof G.msg, "JEDI LETTERS CHANGED: HIGH SCORES RESET");
        G.msg_t = 4.0f;
    }
}

/* 1 while the menu has the step */
static int menu_step(vp_input *in, float dt)
{
    if (!G.menu.open) {
        if (vp_input_key_pressed(in, 43) || vp_input_pressed(in, FN_NAME[FN_MENU])) {
            menu_open(&G.menu);
            cfg_from_game(&menu_cfg);
            G.jedi_mode_open = G.jedi_mode;
            sfx_play(SFX_TICK, 0.6f, 1.2f);
            return 1;
        }
        return 0;
    }
    if (!G.menu.cap.capturing && vp_input_key_pressed(in, 43)) {
        menu_closed(in);
        return 1;
    }
    switch (menu_update(&G.menu, &menu_cfg, in, G.clock, dt)) {
    case MENU_CHANGED:      cfg_to_game(&menu_cfg); break;
    case MENU_RESET_SCORES: reset_scores(); rebuild_roster(); break;
    case MENU_CLOSE:        menu_closed(in); break;
    }
    return 1;
}

static void update(vp_game *g, float dt)
{
    vp_input *in = vp_game_input(g);
    G.clock += dt;
    sfx_duck_update();
    if (menu_step(in, dt)) {
        if (G.mouse_grab) { G.mouse_grab = 0; vp_input_grab_mouse(in, 0); }
        return;
    }
    {   /* the mouse is captured wherever it aims, free on the attract pages */
        int grab = G.mouse && G.state != ST_ATTRACT && G.test_level < 0;
        if (grab != G.mouse_grab) { G.mouse_grab = grab; vp_input_grab_mouse(in, grab); }
    }
    G.st += dt;
    if (G.msg_t > 0) G.msg_t -= dt;
    if (vp_credits_update(&G.credits, in)) sfx_play(SFX_COIN, 0.7f, 1.0f);

    switch (G.state) {
    case ST_ATTRACT: {
        /* the first start with a yoke not yet calibrated: its calibration first
         * (looked for in the first 3 s: a yoke may be found a moment late) */
        if (!G.calib_asked && !G.snap_dir && !G.snap_ui_dir && !G.snap_views_dir) {
            if (G.test_calib || (!yoke_calibrated && vp_input_yoke(in) >= 0)) {
                G.calib_asked = 1;
                leave_page();
                sfx_stop_all(0.3f);
                calib_begin();
                set_state(ST_CALIB);
                return;
            }
            if (G.clock > 3.0) G.calib_asked = 1;
        }
        vp_credits_blink(&G.credits, G.clock);
        G.pt += dt;
        /* (the music is chosen in the test menu only: a thumb button here
         * switched it by accident, owner 2026-12-05) */
        /* every button starts it, as bound, with credits as in free play (owner
         * 2026-12-13: only START did; p1_button1 was not the yoke's; 2026-12-15:
         * with credits too - "all buttons start") */
        int want = vp_input_pressed(in, "start1") || vp_input_pressed(in, "p1_button1") || skip_pressed(in);
        if (want && !G.snap_dir && !G.snap_ui_dir && vp_credits_take(&G.credits, 1)) {
            vp_lamps_set(0);
            start_game();
            return;
        }
        float len = page_len(G.page);
        if (G.page == PG_DEMO) {
            int fire = 0;
            autopilot(dt, &fire);
            int was = W.shields;
            play_step(dt, fire);
            if (G.state != ST_ATTRACT) {
                set_state(ST_ATTRACT);
                G.demo_end = 1.0f;
            }
            if (W.shields < 0 || was < 0) G.demo_end += dt;
            if (G.demo_end > 2.0f) len = 0;
        }
        if (G.pt > len) { leave_page(); enter_page(G.page_i + 1); }
    } break;

    case ST_CALIB:
        if (calib_step(in, dt, 1)) {
            if (G.test_calib) { printf("rtj: test: calibration left\n"); vp_game_quit(g); return; }
            to_attract(PI_TITLE);
        }
        break;

    case ST_SELECT:
        read_aim(in, dt);
        G.sel_hover = select_hit_test(W.cross_x, W.cross_y);
        G.sel_timer -= dt;
        if (G.sel_timer <= 0.0f) {
            launch_selected_game(1, 0);
            return;
        }
        if (G.st > 0.25f && skip_pressed(in)) {        /* any button (owner 2026-12-15) */
            if (G.sel_hover == 0) { sfx_play(SFX_LASER, 0.7f, 1.0f); launch_selected_game(1, 0); }
            else if (G.sel_hover == 1) { sfx_play(SFX_LASER, 0.7f, 1.0f); launch_selected_game(3, 100000); }   /* ESB: 100,000; wave 3 (2 till 2026-12-15) */
            else if (G.sel_hover == 2) { sfx_play(SFX_LASER, 0.7f, 1.0f); launch_selected_game(5, 250000); }   /* ESB: 250,000; wave 5, all there (3 till 2026-12-15) */
            else if (G.sel_hover == 3 || G.sel_hover == 4) {
                sfx_play(SFX_COIN, 0.7f, 1.1f);
                G.man_page = 0;
                G.man_timer = 12.0f;
                set_state(ST_SELECT_MAN);
            }
        }
        break;

    case ST_SELECT_MAN:
        G.man_timer -= dt;
        if (G.man_timer <= 0.0f || (G.st > 0.25f && skip_pressed(in))) {
            sfx_play(SFX_TICK, 0.6f, 1.2f);
            G.man_page++;
            G.man_timer = 12.0f;
            G.st = 0.0f;
            if (G.man_page >= 3) {
                G.sel_timer = 10.0f;
                set_state(ST_SELECT);
            }
        }
        break;

    case ST_BRIEF:
        step_brief(in);
        break;

    case ST_FLEET:
        step_fleet(in);
        break;

    case ST_SHUTTLE:
        step_shuttle(in);
        break;

    case ST_PLAY:
        if (vp_input_pressed(in, "start1")) {
            static const char *const VNAME[3] = {
                "VIEW: ORIGINAL", "VIEW: COCKPIT", "VIEW: EXTERIOR"
            };
            /* for this game only: each game starts in the view set in the
             * settings (ORIGINAL unless changed there) */
            G.play_view = (W.view_mode + 1) % 3;            /* (from the view shown: the walker shows COCKPIT for ORIGINAL) */
            if (level_view(G.level, G.play_view) != G.play_view) G.play_view = (G.play_view + 1) % 3;   /* (a view the level has not) */
            W.view_mode = G.play_view;
            sfx_play(SFX_TICK, 0.75f, 1.25f);
            alert_note(VNAME[W.view_mode], 75, 235, 255, 1.5f);
        }
        read_aim(in, dt);
        /* the thumb buttons roll the ship (where a level uses it: the core run) */
        W.roll_in = (vp_input_held(in, FN_NAME[FN_ROLL_RIGHT]) ? 1 : 0) - (vp_input_held(in, FN_NAME[FN_ROLL_LEFT]) ? 1 : 0);
        play_step(dt, fire_wanted(in));
        break;

    case ST_FINISH:
        /* Level out gently while gliding through the live cleared stage, then crossfade to ST_CLEAR */
        W.aimx *= expf(-3.0f * dt);
        W.aimy *= expf(-3.0f * dt);
        play_step(dt, 0);
        if (G.st > 2.6f) {
            stop_level();
            W.finishing = 0;
            set_state(ST_CLEAR);
            G.tick_t = 0;
        }
        break;

    case ST_DEAD:
        dead_step(dt);
        if (G.st > DEAD_LEN) {
            stop_level();
            W.dying = 0;
            /* as 1983 (PHIEGM, PHEEGM): no page of its own; Obi-Wan's "Remember...
             * the Force will be with you, always" and at once a new high score's
             * initials with their music (PHSENT: the Cantina), or Ben's theme
             * (IDPBEN) and the attract's banner, the theme playing on under it
             * (owner, 2026-12-06) */
            /* (owner, 2026-12-08: in its place Ackbar's "May the Force be with us"
             * and Luke's "The Force is strong in my family", by turns) */
            static int go_line;
            if (!W.demo && sfx_mode() == SND_MODERN)
                sfx_say((go_line++ & 1) ? SMP_LUKE_FAMILY : SMP_ACKBAR_FORCE, 1.0f, 1.0f, 6.0f);
            if (roster_rank_of(W.score) >= 0) {
                begin_initials_1983(W.score);
                set_state(ST_INITIALS);
                play_music(hiscore_music(), 1.0f, 0);
            } else {
                play_music(MUS_OVER, 0.90f, 0);
                G.keep_music = 1;               /* Ben's theme plays on into the banner */
                game_end(PI_TITLE);
                G.keep_music = 0;
            }
        }
        break;

    case ST_CLEAR:
        if (G.st > 0.90f && G.bonus_shown < G.bonus) {
            int step = 500;
            int rem = G.bonus - G.bonus_shown;
            if (step > rem) step = rem;
            G.bonus_shown += step;
            W.score += step;
            /* the count: R2-D2's short blips (modern), the POKEY tick (80s) */
            if (sfx_mode() == SND_MODERN) {
                if (G.st >= G.tick_t) { G.tick_t = G.st + 0.16f; sfx_fx(SMP_R2_TICK, SFX_TICK, 0.5f, 1.05f); }
            } else if (((int)(G.st * 60)) % 4 == 0) sfx_play(SFX_TICK, 0.5f, 1.05f);
        }
        if (G.st > 1.85f && diff_bonus_due() && !G.clear_diff_awarded) {
            G.clear_diff_awarded = 1;
            W.score += G.diff_bonus;
            sfx_fx(SMP_R2_BONUS, SFX_COIN, 0.85f, 1.15f);
        }
        if (G.st > 2.65f && !G.clear_shield_given) {
            G.clear_shield_given = 1;
            G.clear_shield_added = 0;
            while (G.clear_shield_added < G.bonus_shields && W.shields < shield_cap()) { W.shields++; G.clear_shield_added++; }
            if (G.clear_shield_added) sfx_fx(SMP_R2_BONUS, SFX_COIN, 0.75f, 1.35f);
        }
        if (G.st > clear_len()) {
            if (G.bonus_shown < G.bonus) {
                W.score += (G.bonus - G.bonus_shown);
                G.bonus_shown = G.bonus;
            }
            if (diff_bonus_due()) {
                if (!G.clear_diff_awarded) W.score += G.diff_bonus;
                G.diff_bonus_pending = 0;
            }
            if (!G.clear_shield_given)
                for (int k = 0; k < G.bonus_shields && W.shields < shield_cap(); k++) W.shields++;
            int next = G.level + 1;
            if (next >= 4) {
                next = 0; W.round++;
                /* ESB (R6.0:72B1): a wave done: the next one and the score so far */
                G.chk_wave = W.round; G.chk_score = W.score;
                G.first_wave_open = 0;
            }
            G.level = next;
            if (next == 1) begin_fleet();       /* Rebel Fleet jump to hyperspace -> Endor & Death Star II */
            else if (next == 2) begin_brief();  /* Ackbar sends us to the shield bunker */
            else if (next == 0) begin_shuttle(); /* each round, as the first: the Tydirium (owner, 2026-12-05) */
            else start_mission();
        }
        break;

    case ST_INITIALS:
        update_initials_1983(in, dt);
        break;

    case ST_CONTINUE:
        step_continue(in, dt);
        break;
    }
}

/* Shot down: the destruction streaks. Lines burst from the middle of the
 * screen out past its edges, white-hot going red, a fresh burst every few
 * frames, thinning out over DEAD_STREAK. */
static void draw_death_streaks(vp_dvg *d, float t)
{
    if (t >= DEAD_STREAK) return;
    float life = 0.45f;
    for (int i = 0; i < 40; i++) {
        float born = (float)i * (DEAD_STREAK - life) / 40.0f;
        float a = t - born;
        if (a < 0.0f || a > life) continue;
        unsigned h = (unsigned)i * 2654435761u;
        float ang = (float)(h & 1023) * (6.2831853f / 1024.0f);
        float sp = 2600.0f + (float)((h >> 10) & 1023) * 2.4f;    /* units a second */
        float u = a / life;
        float r0 = 120.0f + sp * a * 0.55f, r1 = 200.0f + sp * a;
        float cx = SCR_CX, cy = SCR_CY + 200.0f;
        float c = cosf(ang), sn = sinf(ang);
        int g = (int)(255.0f * (1.0f - u)), b = (int)(255.0f * (1.0f - u) * (1.0f - u));
        color2(d, 255, g, b, (1.0f - u) * (1.0f - 0.5f * t / DEAD_STREAK));
        line2(d, cx + c * r0, cy + sn * r0, cx + c * r1, cy + sn * r1);
    }
}

static void draw_play(vp_dvg *d)
{
    v3d_clip_top(HUD_BOTTOM);
    float fade_in = (G.state == ST_PLAY && W.time < 0.65f) ? fmaxf(0.0f, W.time / 0.65f) : 1.0f;
    if (G.state == ST_DEAD && G.st > DEAD_STREAK * 0.6f)    /* shot down: the world goes slowly */
        fade_in = fmaxf(0.0f, 1.0f - (G.st - DEAD_STREAK * 0.6f) / (DEAD_LEN - DEAD_STREAK * 0.6f));
    v3d_set_fade(fade_in);
    color2_scale(fade_in);                  /* the level's 2D parts with it */
    LEVELS[G.level]->draw(d);
    color2_scale(1.0f);
    v3d_set_fade(1.0f);
    draw_lasers(d);
    score_pop_draw(d);
    alert_draw(d);
    if ((G.state == ST_PLAY || (G.state == ST_ATTRACT && G.page == PG_DEMO)) && !W.cinematic) draw_crosshair(d);
    v3d_clip_top(SCR_MAX);
    color2_scale(G.state == ST_PLAY ? fade_in : 1.0f);  /* a level's start: the HUD comes in with it */
    /* the attract's demo: at the top the same bar as on every attract page,
     * never the game's score, shields and wave (owner 2026-12-17) */
    if (G.state == ST_ATTRACT) draw_attract_top(d);
    else draw_hud(d);
    color2_scale(1.0f);
}

static int seg_frame;                       /* lines of the last whole frame drawn (tests) */

#ifdef RTJ_REC_WRAP
typedef struct {
    int16_t x0, y0, x1, y1;
    uint8_t r, g, b, pad;
} rec_seg;

static rec_seg *rec_segs = NULL;
static uint32_t rec_seg_n = 0, rec_seg_cap = 0;
static int      rec_vec_active = 0;
static int      rec_bx = 0, rec_by = 0;
static uint8_t  rec_cr = 255, rec_cg = 255, rec_cb = 255;
static int      rec_cx0 = 0, rec_cy0 = 0, rec_cx1 = 4095, rec_cy1 = 4095;

extern void __real_vp_color(vp_dvg *d, uint8_t r, uint8_t g, uint8_t b);
extern void __real_vp_moveto(vp_dvg *d, int x, int y);
extern void __real_vp_lineto(vp_dvg *d, int x, int y);
extern void __real_vp_dvg_set_clip(vp_dvg *d, int x0, int y0, int x1, int y1);
extern void __real_vp_dvg_reset_clip(vp_dvg *d);

static void rec_vec_begin_frame(void)
{
    rec_seg_n = 0;
    rec_bx = 0; rec_by = 0;
    rec_cr = 255; rec_cg = 255; rec_cb = 255;
    rec_cx0 = 0; rec_cy0 = 0; rec_cx1 = 4095; rec_cy1 = 4095;
}

static int rec_clip_seg(float *x0, float *y0, float *x1, float *y1)
{
    float dx = *x1 - *x0, dy = *y1 - *y0;
    float t0 = 0.0f, t1 = 1.0f;
    float p[4] = { -dx, dx, -dy, dy };
    float q[4] = { *x0 - rec_cx0, rec_cx1 - *x0, *y0 - rec_cy0, rec_cy1 - *y0 };
    for (int i = 0; i < 4; i++) {
        if (fabsf(p[i]) < 1e-6f) {
            if (q[i] < 0.0f) return 0;
        } else {
            float r = q[i] / p[i];
            if (p[i] < 0.0f) { if (r > t1) return 0; if (r > t0) t0 = r; }
            else             { if (r < t0) return 0; if (r < t1) t1 = r; }
        }
    }
    float nx0 = *x0 + t0 * dx, ny0 = *y0 + t0 * dy;
    float nx1 = *x0 + t1 * dx, ny1 = *y0 + t1 * dy;
    *x0 = nx0; *y0 = ny0; *x1 = nx1; *y1 = ny1;
    return 1;
}

void __wrap_vp_color(vp_dvg *d, uint8_t r, uint8_t g, uint8_t b)
{
    if (rec_vec_active) { rec_cr = r; rec_cg = g; rec_cb = b; }
    __real_vp_color(d, r, g, b);
}

void __wrap_vp_dvg_set_clip(vp_dvg *d, int x0, int y0, int x1, int y1)
{
    if (rec_vec_active) { rec_cx0 = x0; rec_cy0 = y0; rec_cx1 = x1; rec_cy1 = y1; }
    __real_vp_dvg_set_clip(d, x0, y0, x1, y1);
}

void __wrap_vp_dvg_reset_clip(vp_dvg *d)
{
    if (rec_vec_active) { rec_cx0 = 0; rec_cy0 = 0; rec_cx1 = 4095; rec_cy1 = 4095; }
    __real_vp_dvg_reset_clip(d);
}

void __wrap_vp_moveto(vp_dvg *d, int x, int y)
{
    if (rec_vec_active) { rec_bx = x; rec_by = y; }
    __real_vp_moveto(d, x, y);
}

void __wrap_vp_lineto(vp_dvg *d, int x, int y)
{
    if (rec_vec_active && (rec_cr | rec_cg | rec_cb)) {
        float x0 = (float)rec_bx, y0 = (float)rec_by, x1 = (float)x, y1 = (float)y;
        if (rec_clip_seg(&x0, &y0, &x1, &y1)) {
            if (rec_seg_n >= rec_seg_cap) {
                rec_seg_cap = rec_seg_cap ? rec_seg_cap * 2 : 8192;
                rec_segs = realloc(rec_segs, rec_seg_cap * sizeof(rec_seg));
            }
            if (rec_segs) {
                rec_seg *s = &rec_segs[rec_seg_n++];
                s->x0 = (int16_t)lroundf(x0); s->y0 = (int16_t)lroundf(y0);
                s->x1 = (int16_t)lroundf(x1); s->y1 = (int16_t)lroundf(y1);
                s->r = rec_cr; s->g = rec_cg; s->b = rec_cb; s->pad = 0;
            }
        }
    }
    if (rec_vec_active) { rec_bx = x; rec_by = y; }
    __real_vp_lineto(d, x, y);
}
#endif

/* rec_scene=1: the trailer's opening (owner's words), rolling up and away in
 * the crawl's yellow as the title page's lines do, but as one block: each
 * line's place on the tilted plane is s (0 at the screen's bottom edge), its
 * size 1/(1 + s/4) of the full. rec_scene=2: the game's logo stands big as
 * the music starts, then recedes into the stars. */
#define TRAILER_CRAWL_LEN 11.5f
#define TRAILER_LOGO_LEN  6.0f
static void draw_trailer_scene(vp_dvg *d)
{
    const float VANISH_Y = SCR_CY + 1632.0f;
    float t = G.st;
    if (G.rec_scene == 3) {
        draw_rotj_logo(d, SCR_CX, SCR_CY, 180.0f, 1.0f);
        return;
    }
    stars_1983(d, v3(0.0f, 0.7071f, 0.7071f), G.clock);
    if (G.rec_scene == 2) {
        float sc = t < 1.4f ? 230.0f : 230.0f * expf(-0.62f * (t - 1.4f));
        float k = fminf(1.0f, t / 0.12f) * fminf(1.0f, (TRAILER_LOGO_LEN - t) / 0.8f);
        float cy = 2200.0f + (VANISH_Y - 2200.0f) * (1.0f - sc / 230.0f);
        draw_rotj_logo(d, SCR_CX, cy, sc, k);
        return;
    }
    static const char *const LINES[4] = {
        "ATARI THOUGHT THE",
        "FUTURE WAS RASTER.",
        "",
        "THEY THOUGHT WRONG...",
    };
    float out = fminf(1.0f, (TRAILER_CRAWL_LEN - t) / 1.2f);
    vp_text_font(VP_FONT_ASTEROIDS);
    for (int i = 0; i < 4; i++) {
        float s = 1.1f * (t - 1.0f) - 1.15f * i;
        if (s < -1.5f || !LINES[i][0]) continue;
        float p = 1.0f / (1.0f + s / 4.0f);
        float k = fminf(1.0f, (p - 0.08f) / 0.15f) * out;
        if (k <= 0.0f) continue;
        color2(d, 255, 225, 40, k);
        text(d, LINES[i], SCR_CX, VANISH_Y * (1.0f - p), 190.0f * p, VP_TEXT_CENTER);
    }
}

static void draw(vp_game *g, vp_dvg *d)
{
    (void)g;
    seg_frame = v3d_segs;
    v3d_segs = 0;
#ifdef RTJ_REC_WRAP
    if (G.rec_vec) rec_vec_begin_frame();
#endif
    if (G.rec_dir) G.rec_drawn = 1;
    if (G.rec_scene) { draw_trailer_scene(d); return; }
    if (G.menu.open) { menu_draw(&G.menu, &menu_cfg, vp_game_input(g), d, G.clock); return; }
    switch (G.state) {
    case ST_ATTRACT:
        if (G.page == PG_TITLE)             draw_title_crawl(d);
        else if (G.page == PG_MANUAL)       draw_manual(d);
        else if (G.page == PG_ATST_MANUAL)  draw_atst_manual(d);
        else if (G.page == PG_SCORES)       draw_scores(d);
        else if (G.page == PG_SCORING)      draw_scoring(d);
        else if (G.page == PG_INSTR)        draw_instr(d);
        else {
            draw_play(d);                   /* with the attract's top bar (was a hint at the bottom) */
        }
        if (G.msg_t > 0) {
            vp_text_font(VP_FONT_ASTEROIDS);
            color2(d, 80, 255, 255, 1.0f);
            text(d, G.msg, SCR_CX, 65, 80, VP_TEXT_CENTER);
        }
        break;
    case ST_SELECT:
        draw_select(d);
        break;
    case ST_CALIB:
        calib_draw(d, 1);
        break;
    case ST_SELECT_MAN:
        draw_select_manual(d);
        break;
    case ST_PLAY:
    case ST_DEAD:
        draw_play(d);
        if (G.state == ST_DEAD) {
            draw_death_streaks(d, G.st);
            /* VWMOVR: the red GAME OVER grows in the middle (1983: from a
             * quarter size to full in 32 frames; slower here), into the
             * game-over page's */
            float u = fminf(1.0f, G.st / DEAD_GROW);
            u = u * u * (3.0f - 2.0f * u);
            vp_text_font(VP_FONT_ASTEROIDS);
            color2(d, 255, 55, 45, 1.0f);
            text(d, "GAME OVER", SCR_CX, 2400, 290.0f * (0.25f + 0.75f * u), VP_TEXT_CENTER);
        }
        break;
    case ST_FINISH:
        draw_mission_finish(d);
        break;
    case ST_CLEAR:
        draw_mission_clear(d);
        break;
    case ST_BRIEF:
        draw_brief(d);
        break;
    case ST_FLEET:
        draw_fleet(d);
        break;
    case ST_SHUTTLE:
        draw_shuttle_scene(d);
        break;
    case ST_INITIALS:
        draw_initials_1983(d);
        break;
    case ST_CONTINUE:
        draw_continue(d);
        break;
    }
}

/* Optional automated UI snapshot tour (snap_ui=DIR) to inspect Difficulty Select,
 * Interactive Manuals, Space X-Wing Warning Briefing, Clear Explosion & 1983 Initials! */
static void step_snap_ui(vp_game *g)
{
    if (!G.snap_ui_dir) return;
    static int stage = 0;
    static int frames = 0;
    frames++;
    if (frames < 12) return; /* let screen render cleanly */
    char path[1024];
    if (stage > 0) {
        snprintf(path, sizeof path, "%s/ui_%02d.png", G.snap_ui_dir, stage - 1);
        vp_dvg_save_png(vp_game_output(g), path, 1024, 768);
    }
    frames = 0;
    stage++;
    if (stage == 1) {
        start_game();
        G.sel_timer = 7.0f;
        W.cross_x = SEL_PX[1]; W.cross_y = SEL_PY[1];
        G.sel_hover = 1;
    } else if (stage == 2) {
        G.man_page = 1;
        G.man_timer = 11.0f;
        set_state(ST_SELECT_MAN);
        G.st = 1.2f;
    } else if (stage == 3) {
        G.man_page = 2;
        G.man_timer = 9.0f;
        set_state(ST_SELECT_MAN);
        G.st = 1.2f;
    } else if (stage == 4) {
        W.round = 1; W.shields = 6; G.level = 1;
        begin_fleet();
        G.st = 1.6f;
    } else if (stage == 5) {
        W.round = 2; W.shields = 6; G.level = 0; W.score = 128500;
        G.stage_start_score = 0; G.clear_score_base = 18500;
        G.bonus = 10000; G.bonus_shown = 10000;
        G.diff_bonus = 100000; G.diff_bonus_pending = 1;
        G.clear_diff_awarded = 1; G.clear_shield_given = 1; G.clear_shield_full = 0; G.clear_shield_added = 1;
        W.alarm = 1; W.alarm_bonus = 7500;  /* one scout got through: 3/4 of 5,000 x round 2 */
        set_state(ST_CLEAR);
        G.st = 3.1f;
    } else if (stage == 6) {
        W.round = 1; W.shields = 5; W.score = 14850;
        begin_level(0);
        W.finishing = 1;
        G.stage_start_score = 0; G.clear_score_base = 14850;
        set_state(ST_FINISH);
        G.st = 0.85f;
    } else if (stage == 7) {
        stop_level();
        W.finishing = 0;
        W.score = 162450;
        begin_initials_1983(W.score);
        G.hi_name[0] = 'J'; G.hi_pos = 1; G.hi_cur = 5; /* hovering 'E' */
        G.live_roster[G.hi_rank].name[0] = 'J';
        G.live_roster[G.hi_rank].name[1] = 'E';
        init_sym_pos(5, &W.cross_x, &W.cross_y);
        set_state(ST_INITIALS);
    } else if (stage >= 8 && stage <= 14) {
        /* the test menu: main, game options, sound, controls, screen, pattern, input */
        static const int PAGE[7] = { 0, 1, 2, 3, 4, 4, 3 };
        static const int SCREEN[7] = { TS_NONE, TS_NONE, TS_NONE, TS_NONE, TS_NONE, TS_PATTERN, TS_INPUT };
        if (stage == 8) { menu_open(&G.menu); cfg_from_game(&menu_cfg); }
        G.menu.page = PAGE[stage - 8];
        G.menu.screen = SCREEN[stage - 8];
    } else if (stage == 15) {               /* ESB's offer of a higher wave */
        G.menu.open = 0;
        W.jedi_bonus = 1; G.first_wave_open = 0;
        G.chk_wave = 5; G.chk_score = 412850;
        game_end(PI_ROSTER);
        W.cross_x = CONT_X; W.cross_y = CONT_Y; G.cont_hover = 1;
        G.st = 3.0f;
    } else if (stage == 16) {               /* the roster with a JEDI KNIGHT */
        to_attract(PI_ROSTER);
        G.roster[2].knight = 1;
        G.pt = 2.0f;
    } else {
        vp_game_quit(g);
    }
}

/* Optional automated 12-view snapshot tour (snap_views=DIR):
 * captures ORIGINAL, COCKPIT, and EXTERIOR views for ALL 4 game modes! */
static void step_snap_views(vp_game *g)
{
    if (!G.snap_views_dir) return;
    static const char *const LNAME[4] = { "forest", "space", "walker", "core" };
    static const char *const VNAME[3] = { "orig", "cockpit", "ext" };
    static int idx = -1;
    static int frames = 0;
    if (idx < 0) {
        idx = 0;
        frames = 0;
        W.demo = 0; W.round = 1; G.start_wave = 1; W.score = 12500; W.shields = 6;
        G.view_mode = 0;
        begin_level(0);
        W.view_mode = 0;
        set_state(ST_PLAY);
        return;
    }
    frames++;
    if (frames < 55) {
        /* Step live gameplay gently so trees/ships/AT-STs & animations are in full view */
        W.aimx = 0.22f * sinf((float)frames * 0.08f);
        W.aimy = 0.08f * cosf((float)frames * 0.06f);
        play_step(1.0f / 60.0f, 0);
        return;
    }
    int lv = idx / 3;
    int vm = idx % 3;
    char path[1024];
    snprintf(path, sizeof path, "%s/v_%s_%s.png", G.snap_views_dir, LNAME[lv], VNAME[vm]);
    vp_dvg_save_png(vp_game_output(g), path, 1024, 768);
    idx++;
    frames = 0;
    if (idx >= 12) {
        stop_level();
        vp_game_quit(g);
        return;
    }
    int nlv = idx / 3;
    int nvm = idx % 3;
    G.view_mode = nvm;
    W.view_mode = nvm;
    if (nlv != lv) {
        stop_level();
        begin_level(nlv);
        W.view_mode = nvm;
    }
}

static void end_frame_snap(vp_game *g)
{
    if (G.snap_views_dir) { step_snap_views(g); return; }
    if (G.snap_ui_dir) { step_snap_ui(g); return; }
    if (!G.snap_dir) return;
    static double last = -10;
    if (G.clock - last < (G.snap_dt > 0 ? G.snap_dt : G.test_level >= 0 ? 0.7 : 2.2)) return;
    last = G.clock;
    char path[1024];
    snprintf(path, sizeof path, "%s/snap_%03d.png", G.snap_dir, G.snap_n++);
    vp_dvg_save_png(vp_game_output(g), path, 1024, 768);
    if (G.clock > 98.0 && G.test_level < 0) vp_game_quit(g);
}

/* test_level=N [test_round=R] [test_view=V]: the autopilot plays level N
 * (0 forest, 1 space, 2 walker, 3 core) with shields kept full; together with
 * snap=DIR it leaves a picture every 0.7 s (snap_dt=S: every S seconds).
 * Quits when the level is won. */
static void step_test_level(vp_game *g, float dt)
{
    static int started = 0;
    if (!started) {
        started = 1;
        W.demo = 1;
        W.round = G.test_round;
        G.start_wave = G.test_start > 0 && G.test_start <= G.test_round ? G.test_start : 1;
        W.score = 0;
        W.shields = G.test_die ? 1 : MAX_SHIELDS;
        jedi_new_game(G.jedi_mode, G.test_round);
        if (G.test_jedi) jedi_test_letters(G.test_jedi);
        G.view_mode = G.test_view;
        begin_level(G.test_level);
        W.view_mode = level_view(G.test_level, G.test_view);
        set_state(ST_PLAY);
        printf("rtj: test: level %d, round %d (difficulty %d), view %d\n", G.test_level, G.test_round, W.hard, G.test_view);
    }
    G.clock += dt;
    G.st += dt;
    if (!G.test_die) W.shields = MAX_SHIELDS;
    if (G.state == ST_DEAD) {               /* test_die: shot down, the death, then quit */
        dead_step(dt);
        if (G.st > DEAD_LEN + 0.5f) {
            printf("rtj: test: shot down after %.1f s\n", W.time);
            stop_level();
            vp_game_quit(g);
        }
        return;
    }
    if (G.state == ST_FINISH) {             /* the level's own ending, then quit */
        play_step(dt, 0);
        if (G.st > 2.6f) {
            stop_level();
            vp_game_quit(g);
        }
        return;
    }
    static int hits = 0, seg_max = 0, frames = 0;
    static double seg_sum = 0;
    if (seg_frame > seg_max) seg_max = seg_frame;      /* lines of the last frame drawn */
    seg_sum += seg_frame; frames++;    int fire = 0;
    autopilot(dt, &fire);
    if (G.test_nofire) fire = 0;
    float before = W.hit_flash;
    static int force_was = 0, hits_in_force = 0;
    int force_now = jedi_force_on();
    play_step(dt, fire);
    if (W.hit_flash > before + 0.01f && force_now) hits_in_force++;
    static int ds_seen = 0;
    if (W.ds_blown && !ds_seen) { ds_seen = 1; printf("rtj: test: the Death Star goes after %.2f s\n", W.time); }
    if (!force_was && jedi_force_on())
        printf("rtj: test: the Force began after %.1f s\n", W.time);
    if (force_was && !jedi_force_on())
        printf("rtj: test: the Force ended after %.1f s: %d shots exploded, %d hits in it\n", W.time, W.jedi_saved, hits_in_force);
    force_was = jedi_force_on();
    if (W.hit_flash > before + 0.01f) hits++;           /* a shield the autopilot lost */
    if (G.test_nofire && W.time > 40.0f) {               /* the threat alone: 40 s, then stop */
        printf("rtj: test: no fire, 40 s, hits taken %d\n", hits);
        stop_level();
        vp_game_quit(g);
        return;
    }
    if (G.state == ST_FINISH)
        printf("rtj: test: level won after %.1f s, score %d, hits taken %d, jedi %d/%d letters %d, lines avg %d max %d\n",
               W.time, W.score, hits, W.jedi_kills, W.jedi_goal, W.jedi,
               (int)(seg_sum / (frames ? frames : 1)), seg_max);
}

/* rec=DIR: two updates (1/30 s) are let through, then none until a frame is
 * drawn, and that frame is saved; a frame drawn before the two are done is
 * not, and any further steps the loop wants (it falls behind real time while
 * saving) are dropped, so the pictures are evenly 1/30 s of game time apart */
static int rec_gate(vp_game *g)
{
    int div = G.rec_step_div > 0 ? G.rec_step_div : 2;
    if (G.rec_drawn && G.rec_steps >= div) {
        char path[1024];
#ifdef RTJ_REC_WRAP
        if (G.rec_vec) {
            if (!G.rec_vec_f) {
                snprintf(path, sizeof path, "%s/frames.vec", G.rec_dir);
                G.rec_vec_f = fopen(path, "wb");
            }
            if (G.rec_vec_f) {
                uint32_t hdr[2] = { (uint32_t)G.rec_n, rec_seg_n };
                fwrite(hdr, sizeof(uint32_t), 2, G.rec_vec_f);
                if (rec_seg_n) fwrite(rec_segs, sizeof(rec_seg), rec_seg_n, G.rec_vec_f);
            }
        } else
#endif
        {
            snprintf(path, sizeof path, "%s/f_%05d.png", G.rec_dir, G.rec_n);
            vp_dvg_save_png(vp_game_output(g), path, 1440, 1080);
        }
        if (!G.rec_log) {
            snprintf(path, sizeof path, "%s/frames.csv", G.rec_dir);
            G.rec_log = fopen(path, "w");
        }
        if (G.rec_log)              /* frame, state, score, lines, alarm, ds_blown */
            fprintf(G.rec_log, "%d,%d,%d,%d,%d,%d\n",
                    G.rec_n, G.state, W.score, seg_frame, W.alarm, W.ds_blown);
        G.rec_n++;
        G.rec_steps = 0;
    }
    G.rec_drawn = 0;
    if (G.rec_steps >= div) return 0;
    sfx_rec_set_time((double)(G.rec_n * div + G.rec_steps) / 60.0);
    G.rec_steps++;
    return 1;
}

static void update_wrap(vp_game *g, float dt)
{
    if (G.rec_dir && !rec_gate(g)) return;
    if (G.rec_scene) {                      /* rec_scene=N: the trailer's crawl or logo alone */
        G.clock += dt; G.st += dt;
        float limit = G.rec_scene == 1 ? TRAILER_CRAWL_LEN : G.rec_scene == 3 ? 0.1f : TRAILER_LOGO_LEN;
        if (G.st > limit) {
            if (G.rec_log) { fclose(G.rec_log); G.rec_log = NULL; }
            if (G.rec_vec_f) { fclose(G.rec_vec_f); G.rec_vec_f = NULL; }
            vp_game_quit(g);
        }
        return;
    }
    end_frame_snap(g);
    if (G.test_brief) {                     /* test_brief=1: the briefing alone */
        if (G.test_brief == 1) { G.test_brief = 2; G.level = 2; W.alarm = 2; begin_brief(); }
        G.clock += dt; G.st += dt;
        step_brief(NULL);
        if (G.state != ST_BRIEF) vp_game_quit(g);
        return;
    }
    if (G.test_shuttle) {                   /* test_shuttle=1: the Tydirium scene alone */
        if (G.test_shuttle == 1) { G.test_shuttle = 2; G.level = 0; W.round = 1; begin_shuttle(); }
        G.clock += dt; G.st += dt;
        step_shuttle(NULL);
        if (G.state != ST_SHUTTLE) vp_game_quit(g);
        return;
    }
    if (G.test_fleet) {                     /* test_fleet=1: the Rebel Fleet jump intro alone */
        if (G.test_fleet == 1) { G.test_fleet = 2; G.level = 1; begin_fleet(); }
        G.clock += dt; G.st += dt;
        step_fleet(NULL);
        if (G.state != ST_FLEET) vp_game_quit(g);
        return;
    }
    if (G.test_manual) {                    /* test_manual=1: each attract enemy showcase page in turn */
        static int m_idx = -1;
        if (m_idx < 0) {
            m_idx = 0;
            G.state = ST_ATTRACT;
            G.page = PG_ATST_MANUAL;
            G.manual_enemy = 0;
            G.pt = 0.0f;
        }
        G.clock += dt; G.st += dt; G.pt += dt;
        if (G.pt >= 1.5f) {
            m_idx++;
            if (m_idx >= N_MANUAL_ENEMIES) { vp_game_quit(g); return; }
            G.manual_enemy = m_idx;
            G.pt = 0.0f;
        }
        return;
    }
    if (G.test_over) {                      /* test_over=N: from the death on, the states and when */
        static int last_state = -1;
        if (G.test_over > 0) {
            W.demo = 0; W.round = 2; G.level = 1;
            W.score = G.test_over == 2 ? 9999999 : 100;
            W.jedi_bonus = G.test_over == 3;
            G.chk_wave = G.test_over == 3 ? 5 : 0; G.chk_score = 412850; G.first_wave_open = 0;
            set_state(ST_DEAD);
            G.test_over = -G.test_over;
        }
        update(g, dt);
        if (G.state != last_state) {
            printf("rtj: test: %.2f s state %d, music %d\n", G.clock, G.state, G.cur_music);
            last_state = G.state;
        }
        if (G.state == ST_INITIALS || G.state == ST_ATTRACT) vp_game_quit(g);
        return;
    }
    if (G.test_level >= 0) { step_test_level(g, dt); return; }
    if (!G.snap_ui_dir && !G.snap_views_dir) update(g, dt);
    else { G.clock += dt; G.st += dt; }
}

static int init(vp_game *g)
{
    models_init();
    stars_init();
    sfx_init(vp_game_audio(g));
    sfx_set_mode(G.sound_mode);
    sfx_set_levels(G.music_volume, G.effects_volume);
    if (G.rec_dir) {
        char path[1024];
        snprintf(path, sizeof path, "%s/sfx.csv", G.rec_dir);
        sfx_rec_open(path);
    }
    vp_credits_init(&G.credits);
    G.credits.free_play = G.free_play;
    menu_define_controls(vp_game_input(g));
    calib_probes(vp_game_input(g));
    menu_aim_hook = menu_aim;
    menu_calib_begin_hook = menu_calib_begin;
    menu_calib_step_hook = menu_calib_step;
    menu_calib_draw_hook = menu_calib_draw;
    G.cur_music = -1;
    rebuild_roster();
    G.demo_level = 0;
    G.manual_enemy = 0;
    G.manual_next = 0;
    to_attract(PI_TITLE);
    printf("rtj: sound mode %s, %s\n", G.sound_mode == SND_80S ? "80s" : "modern",
           G.free_play ? "free play" : "coins");
    return VP_OK;
}

static void shutdown_game(vp_game *g)
{
    (void)g;
    if (G.rec_log) { fclose(G.rec_log); G.rec_log = NULL; }
    if (G.rec_vec_f) { fclose(G.rec_vec_f); G.rec_vec_f = NULL; }
    sfx_rec_close();
    vp_lamps_set(0);
}

int main(int argc, char **argv)
{
    load_settings();
    G.test_level = -1;
    G.test_round = 1;
    G.rec_step_div = 2;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "80s")) G.sound_mode = SND_80S;
        else if (!strcmp(argv[i], "modern")) G.sound_mode = SND_MODERN;
        else if (!strncmp(argv[i], "snap=", 5)) G.snap_dir = argv[i] + 5;
        else if (!strncmp(argv[i], "snap_ui=", 8)) G.snap_ui_dir = argv[i] + 8;
        else if (!strncmp(argv[i], "snap_views=", 11)) G.snap_views_dir = argv[i] + 11;
        else if (!strncmp(argv[i], "test_level=", 11)) G.test_level = atoi(argv[i] + 11);
        else if (!strncmp(argv[i], "test_round=", 11)) G.test_round = atoi(argv[i] + 11);
        else if (!strncmp(argv[i], "test_view=", 10)) G.test_view = atoi(argv[i] + 10);
        else if (!strncmp(argv[i], "test_nofire=", 12)) G.test_nofire = atoi(argv[i] + 12);
        else if (!strncmp(argv[i], "test_dif=", 9)) G.difficulty = atoi(argv[i] + 9) & 3;   /* (not saved) */
        else if (!strncmp(argv[i], "test_die=", 9)) G.test_die = atoi(argv[i] + 9);
        else if (!strncmp(argv[i], "test_start=", 11)) G.test_start = atoi(argv[i] + 11);
        else if (!strncmp(argv[i], "test_calib=", 11)) G.test_calib = atoi(argv[i] + 11);
        else if (!strncmp(argv[i], "snap_dt=", 8)) G.snap_dt = (float)atof(argv[i] + 8);
        else if (!strncmp(argv[i], "test_brief=", 11)) G.test_brief = atoi(argv[i] + 11);
        else if (!strncmp(argv[i], "test_fleet=", 11)) G.test_fleet = atoi(argv[i] + 11);
        else if (!strncmp(argv[i], "test_manual=", 12)) G.test_manual = atoi(argv[i] + 12);
        else if (!strncmp(argv[i], "test_jedi=", 10)) G.test_jedi = atoi(argv[i] + 10);
        else if (!strncmp(argv[i], "test_shuttle=", 13)) G.test_shuttle = atoi(argv[i] + 13);
        else if (!strncmp(argv[i], "test_over=", 10)) G.test_over = atoi(argv[i] + 10);
        else if (!strncmp(argv[i], "mouse=", 6)) G.mouse = atoi(argv[i] + 6);
        else if (!strncmp(argv[i], "rec=", 4)) G.rec_dir = argv[i] + 4;
        else if (!strncmp(argv[i], "rec_scene=", 10)) G.rec_scene = atoi(argv[i] + 10);
        else if (!strncmp(argv[i], "rec_vec=", 8)) G.rec_vec = atoi(argv[i] + 8);
        else if (!strncmp(argv[i], "rec_fps=", 8)) { int f = atoi(argv[i] + 8); G.rec_step_div = f >= 60 ? 1 : 2; }
    }
#ifdef RTJ_REC_WRAP
    if (G.rec_vec) rec_vec_active = 1;
#endif
    vp_game_desc desc = { 0 };
    desc.title = "STAR WARS: Return of the Jedi (Atari Vector)";
    desc.init = init;
    desc.update = update_wrap;
    desc.draw = draw;
    desc.shutdown = shutdown_game;
    desc.update_hz = 60;
    desc.frame_hz = G.rec_vec ? 500 : 50; /* 50 Hz board; fast when recording vectors */
    return vp_run(&desc, argc, argv);
}
