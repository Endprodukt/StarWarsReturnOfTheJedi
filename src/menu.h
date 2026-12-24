/* menu.h - the service menu (laid out as Major Havoc PE Enhanced's and
 * Tempest Enhanced's).
 *
 * Tab opens it (or a control laid out for SERVICE MENU); the game stands
 * still meanwhile. Pages:
 *
 *   CONTROLS          the game's functions, laid out the SDK's way
 *                     (vp_capture): START 1 or Enter on a row, then the
 *                     control; the first since the cursor came to the row
 *                     replaces, every further one adds. Left / right: none
 *                     or the standard. Delete: the standard. Kept in
 *                     save/controls.ini. Then the aim: stick up / down,
 *                     the mouse and its speed. YOKE CALIBRATION: the yoke
 *                     to its four stops, let go (main.c calib_step).
 *   GAME SETTINGS     as the 1983 game's operator switches: starting
 *                     shields, difficulty, bonus shields after a wave; the
 *                     view to start in
 *   CREDIT SETTINGS   free play or coins
 *   SOUND SETTINGS    sound (modern / 80s), music, effects, attract sounds
 *   TEST SCREENS      a test pattern, colours, an input test, a sound test
 *   reset the high scores, save and exit
 *
 *   up / down          choose a line
 *   left / right       change its value
 *   START 1 or Enter   change it, open a page, or do what it says
 *   Backspace          back (Esc ends the program: the SDK's)
 *   Tab                save and go back to the game
 */
#ifndef RTJ_MENU_H
#define RTJ_MENU_H

#include <vectorpie/vp.h>
#include <vectorpie/vp_controls.h>

/* the game's functions (vp_input_define), read like any action */
enum { FN_FIRE, FN_ROLL_LEFT, FN_ROLL_RIGHT, FN_MENU, FN_COUNT };
extern const char *const FN_NAME[FN_COUNT];
void menu_define_controls(vp_input *in);     /* once, at init */
void menu_fire_parts(vp_input *in);          /* each firing button its own action (after a rebind) */
int  menu_fire_presses(const vp_input *in, int thumbs);   /* firing buttons gone down this step */
int  menu_fire_held(const vp_input *in, int thumbs);      /* a firing button held (thumbs 0: none that is also a thumb) */
/* the input test's sight: the game sets it to its own aim (-1..1, up +) */
extern void (*menu_aim_hook)(vp_input *in, float dt, float *x, float *y);
/* the yoke's calibration (main.c): begun, a step (1: done, leave), drawn */
extern void (*menu_calib_begin_hook)(void);
extern int  (*menu_calib_step_hook)(vp_input *in, float dt);
extern void (*menu_calib_draw_hook)(vp_dvg *d);

/* the settings the menu changes (main.c keeps them in rtj.ini) */
typedef struct rtj_cfg {
    int sound_mode, free_play, attract_sound;
    int invert_y, mouse, mouse_sens;          /* mouse_sens: percent */
    int start_shields, difficulty, bonus_shields, view_mode;
    int jedi_mode;                  /* JEDI LETTERS: 0 level only .. 3 increment (ESB 10D) */
    int music_volume, effects_volume;          /* 0-100 */
} rtj_cfg;

enum {
    MENU_NOTHING = 0,
    MENU_CHANGED,           /* a setting changed: take it over */
    MENU_RESET_SCORES,      /* the high scores back to the factory's */
    MENU_CLOSE,             /* save and leave */
};

enum { TS_NONE, TS_PATTERN, TS_INPUT, TS_CALIB };

typedef struct rtj_menu {
    int    open;
    int    page;
    int    item[8];         /* the line chosen on each page */
    int    confirm;         /* fire once more resets the high scores */
    int    dir_x, dir_y, rep_n, armed_x, armed_y;
    double repeat_at;
    int    screen;          /* a test screen shown (TS_*) */
    int    snd_smp, snd_mus;    /* the sound test's choice */
    float  in_x, in_y;      /* the input test's crosshair */
    vp_capture cap;         /* laying out a function's controls */
} rtj_menu;

void menu_open(rtj_menu *u);
/* once a step while open */
int  menu_update(rtj_menu *u, rtj_cfg *cfg, vp_input *in, double now, float dt);
void menu_draw(rtj_menu *u, const rtj_cfg *cfg, vp_input *in, vp_dvg *d, double now);

#endif
