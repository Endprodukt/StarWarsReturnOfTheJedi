/* menu.c - see menu.h. */
#include "menu.h"
#include "sfx.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define KEY_BACKSPACE 42        /* SDL scancodes */
#define KEY_DELETE    76

const char *const FN_NAME[FN_COUNT] = { "fire", "roll_left", "roll_right", "menu" };
/* The service menu: TAB always (reserved, menu_define_controls), and its
 * function, F2 by standard (MAME's service key), laid out at will (owner,
 * 2026-12-05: as standard "none" it could not be switched at all). */
static const char *const FN_STANDARD[FN_COUNT] = { "p1_button1+p1_button4", "p1_button2", "p1_button3", "key_F2" };
/* With a yoke (a joystick named "...yoke...", the cabinet's "BL flight
 * yoke"): buttons 1 and 2 are the triggers in front, 4 / 3 the left / right
 * thumb buttons on top (as the owner laid them out on the cabinet,
 * 2026-12-04). The cabinet's advmame.rc gives all four to p1_button1, so the
 * yoke standard names them itself. Outside the core run (roll there; a thumb
 * then never fires, even if bound to fire too) the thumbs fire too
 * (main.c fire_wanted), as on the 1983 cabinet. */
static const char *const FN_STANDARD_YOKE[FN_COUNT] = {
    "yoke_button1+yoke_button2+key_Left_Ctrl+mouse_left", "yoke_button4+key_Left_Alt",
    "yoke_button3+key_Space", "key_F2"
};
/* With a yoke the panel's standard buttons (p1_button1..) are not this
 * game's: the cabinet's advmame.rc names only p1_button1 (all four yoke
 * buttons), so p1_button2 fell to the SDK's standard, joystick button 2 -
 * the second trigger: in the core run it fired and rolled the ship left
 * (owner 2026-12-15: "standardbelegung ignorieren"). The yoke's own buttons
 * and keys only; a saved binding is cleaned of them at the start. */
static void drop_pad_buttons(vp_input *in)
{
    if (vp_input_yoke(in) < 0) return;
    int changed = 0;
    for (int f = FN_FIRE; f <= FN_ROLL_RIGHT; f++) {
        const char *c = vp_input_controls(in, FN_NAME[f]);
        if (!c || !strstr(c, "p1_button")) continue;
        char src[256], out[256] = "";
        snprintf(src, sizeof src, "%s", c);
        for (char *t = strtok(src, "+"); t; t = strtok(NULL, "+")) {
            while (*t == ' ') t++;
            if (!strncmp(t, "p1_button", 9)) continue;
            if (*out) strncat(out, "+", sizeof out - strlen(out) - 1);
            strncat(out, t, sizeof out - strlen(out) - 1);
        }
        vp_input_set(in, FN_NAME[f], *out ? out : "standard");
        changed = 1;
    }
    if (changed) vp_input_save(in, NULL);
}
static const char *const FN_LABEL[FN_COUNT] = {
    "FIRE", "ROLL LEFT", "ROLL RIGHT", "SERVICE MENU",
};

/* The SDK's "fire" is held while any of its buttons is, and "pressed" only
 * when none was held before: with one trigger held, the other's presses
 * did not count, so two triggers tapped in turn cancelled each other
 * (owner, 2026-12-05). So each button of the firing functions is also an
 * action of its own ("fire_part0" ..), and a press of any of them counts. */
#define MAX_PARTS 16
static char part_name[MAX_PARTS][24];
static char part_ctl[MAX_PARTS][48];       /* its control, as bound ("yoke_button1") */
static int  part_fn[MAX_PARTS], n_parts;   /* part_fn: a bit per function it serves */

static void add_parts(vp_input *in, int fn, const char *controls, const char *std, int depth)
{
    char buf[256];
    snprintf(buf, sizeof buf, "%s", controls ? controls : "standard");
    for (char *t = strtok(buf, "+"); t; t = strtok(NULL, "+")) {
        while (*t == ' ') t++;
        size_t n = strlen(t);
        while (n && t[n - 1] == ' ') t[--n] = 0;
        if (!n || !strcmp(t, "none")) continue;
        if (!strcmp(t, "standard")) {
            if (depth == 0) {               /* (strtok is not reentrant: the rest first) */
                char rest[256];
                char *r = strtok(NULL, "");
                snprintf(rest, sizeof rest, "%s", r ? r : "");
                add_parts(in, fn, std, std, 1);
                add_parts(in, fn, rest, std, 1);
            }
            return;
        }
        int k;                              /* one button in two functions: one part */
        for (k = 0; k < n_parts && strcmp(part_ctl[k], t); k++) { }
        if (k < n_parts) { part_fn[k] |= 1 << fn; continue; }
        if (n_parts >= MAX_PARTS) return;
        snprintf(part_name[n_parts], sizeof part_name[n_parts], "fire_part%d", n_parts);
        snprintf(part_ctl[n_parts], sizeof part_ctl[n_parts], "%s", t);
        vp_input_define(in, part_name[n_parts], t);
        part_fn[n_parts++] = 1 << fn;
    }
}

void menu_fire_parts(vp_input *in)
{
    const char *const *std = vp_input_yoke(in) >= 0 ? FN_STANDARD_YOKE : FN_STANDARD;
    n_parts = 0;
    for (int fn = FN_FIRE; fn <= FN_ROLL_RIGHT; fn++)
        add_parts(in, fn, vp_input_controls(in, FN_NAME[fn]), std[fn], 0);
}

/* Does this button fire? thumbs 1: every firing button and the thumbs. thumbs
 * 0 (the thumbs roll / jam in this level): only a button that is not also a
 * thumb function - one bound to both fires no more there (owner 2026-12-08:
 * in the tunnel the roll buttons must NOT shoot; the cabinet had them in fire too) */
static int part_fires(int fn, int thumbs)
{
    int thumb = fn & (1 << FN_ROLL_LEFT | 1 << FN_ROLL_RIGHT);
    return thumbs ? 1 : ((fn & 1 << FN_FIRE) && !thumb);
}

int menu_fire_presses(const vp_input *in, int thumbs)
{
    int n = 0;
    for (int i = 0; i < n_parts; i++)
        if (part_fires(part_fn[i], thumbs) && vp_input_pressed(in, part_name[i])) n++;
    return n;
}

int menu_fire_held(const vp_input *in, int thumbs)
{
    for (int i = 0; i < n_parts; i++)
        if (part_fires(part_fn[i], thumbs) && vp_input_held(in, part_name[i])) return 1;
    return 0;
}

void (*menu_aim_hook)(vp_input *in, float dt, float *x, float *y);
void (*menu_calib_begin_hook)(void);
int  (*menu_calib_step_hook)(vp_input *in, float dt);
void (*menu_calib_draw_hook)(vp_dvg *d);

void menu_define_controls(vp_input *in)
{
    const char *const *std = vp_input_yoke(in) >= 0 ? FN_STANDARD_YOKE : FN_STANDARD;
    for (int f = 0; f < FN_COUNT; f++) vp_input_define(in, FN_NAME[f], std[f]);
    vp_input_load(in, NULL);
    drop_pad_buttons(in);
    vp_input_reserve_key(in, 43);   /* TAB: the menu's own */
    menu_fire_parts(in);
}

enum {
    L_GAP = 0,
    L_PAGE_OPTIONS, L_PAGE_SOUND, L_PAGE_CONTROLS, L_PAGE_SCREEN,
    L_RESET_SCORES, L_EXIT, L_BACK,
    L_DEFAULTS, L_HEAD_AIM, L_INVERT, L_MOUSE, L_MOUSE_SENS,
    L_SHIELDS, L_DIFFICULTY, L_BONUS, L_JEDI, L_VIEW,
    L_PRICE,
    L_SOUND_MODE, L_MUSIC, L_EFFECTS, L_ATTRACT,
    L_PATTERN, L_INPUT, L_CALIB,
    L_SND_SMP, L_SND_MUS, L_SND_STOP,
    L_FN0,                      /* + FN_xxx */
    L_END = 0xff
};

/* as Star Wars Enhanced's test menu (F:/Star Wars New/src/platform/menu.c):
 * the main page leads to GAME OPTIONS, SOUND, CONTROLS and SCREEN */
enum { P_MAIN, P_OPTIONS, P_SOUND, P_CONTROLS, P_SCREEN, N_PAGES };
static const char *const TITLE[N_PAGES] = {
    "RETURN OF THE JEDI  TEST MENU", "GAME OPTIONS", "SOUND", "CONTROLS", "SCREEN",
};
static const char *const DIFFICULTY[4] = { "EASY", "MODERATE", "HARD", "HARDEST" };
static const char *const JEDI_MODE[4] = { "LEVEL ONLY", "LEVEL", "INCREMENT ONLY", "INCREMENT" };
static const char *const VIEW[3] = { "ORIGINAL", "COCKPIT", "EXTERIOR" };

#define PAGE_MAX 24

static int page_lines(int page, unsigned char *out)
{
    int n = 0;
#define ADD(l) out[n++] = (unsigned char)(l)
    switch (page) {
    case P_OPTIONS:             /* the 1983 game's operator options, then the view */
        ADD(L_PRICE); ADD(L_GAP);
        ADD(L_SHIELDS); ADD(L_DIFFICULTY); ADD(L_BONUS); ADD(L_JEDI); ADD(L_ATTRACT); ADD(L_GAP);
        ADD(L_VIEW); ADD(L_GAP); ADD(L_BACK);
        break;
    case P_SOUND:
        ADD(L_SOUND_MODE); ADD(L_GAP); ADD(L_MUSIC); ADD(L_EFFECTS); ADD(L_GAP);
        ADD(L_SND_SMP); ADD(L_SND_MUS); ADD(L_SND_STOP); ADD(L_GAP); ADD(L_BACK);
        break;
    case P_CONTROLS:
        ADD(L_INVERT); ADD(L_MOUSE); ADD(L_MOUSE_SENS); ADD(L_GAP);
        for (int f = 0; f < FN_COUNT; f++) ADD(L_FN0 + f);
        ADD(L_GAP); ADD(L_DEFAULTS); ADD(L_INPUT); ADD(L_CALIB); ADD(L_BACK);
        break;
    case P_SCREEN:
        ADD(L_PATTERN); ADD(L_GAP); ADD(L_BACK);
        break;
    default:
        ADD(L_PAGE_OPTIONS); ADD(L_PAGE_SOUND); ADD(L_PAGE_CONTROLS); ADD(L_PAGE_SCREEN);
        ADD(L_GAP); ADD(L_RESET_SCORES); ADD(L_EXIT);
        break;
    }
#undef ADD
    out[n] = L_END;
    return n;
}

static int selectable(int line) { return line != L_GAP && line != L_HEAD_AIM; }

static int chosen_line(const unsigned char *lines, int item, int *count)
{
    int k = 0, line = L_GAP;
    for (int i = 0; lines[i] != L_END; i++) {
        if (!selectable(lines[i])) continue;
        if (k == item) line = lines[i];
        k++;
    }
    *count = k;
    return line;
}

static int step(int v, int d, int lo, int hi)
{
    v += d;
    return v > hi ? lo : v < lo ? hi : v;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void menu_open(rtj_menu *u)
{
    u->open = 1;
    u->page = P_MAIN;
    u->confirm = 0;
    u->dir_x = u->dir_y = u->rep_n = 0;
    u->armed_x = u->armed_y = 0;
    u->screen = TS_NONE;
    memset(&u->cap, 0, sizeof u->cap);
}

static int key_back(const vp_input *in) { return vp_input_key_pressed(in, KEY_BACKSPACE); }

int menu_update(rtj_menu *u, rtj_cfg *cfg, vp_input *in, double now, float dt)
{
    if (u->page < 0 || u->page >= N_PAGES) u->page = P_MAIN;

    if (u->cap.capturing) {
        if (vp_capture_step(&u->cap, in) == VP_CAPTURE_CHANGED) vp_input_save(in, NULL);
        u->dir_x = vp_input_menu_way_x(in);
        u->dir_y = vp_input_menu_way_y(in);
        u->repeat_at = now + 0.6;
        return MENU_NOTHING;
    }

    /* a test screen: START, Enter or Backspace leave it (the input test only
     * by Backspace: it shows the buttons) */
    if (u->screen != TS_NONE) {
        if (u->screen == TS_CALIB) {        /* Backspace: back, nothing kept */
            if (key_back(in) || !menu_calib_step_hook || menu_calib_step_hook(in, dt)) u->screen = TS_NONE;
        } else if (u->screen == TS_INPUT && menu_aim_hook) {
            menu_aim_hook(in, dt, &u->in_x, &u->in_y);   /* the sight as the game reads it */
            if (key_back(in)) u->screen = TS_NONE;
        } else if (u->screen == TS_INPUT) {
            u->in_x += vp_input_axis(in, "p1_stickx") * dt * 1.5f + vp_input_delta(in, "p1_trackballx") / 420.0f;
            u->in_y -= vp_input_axis(in, "p1_sticky") * dt * 1.5f + vp_input_delta(in, "p1_trackbally") / 420.0f;
            if (vp_input_held(in, "p1_left"))  u->in_x -= 1.5f * dt;
            if (vp_input_held(in, "p1_right")) u->in_x += 1.5f * dt;
            if (vp_input_held(in, "p1_up"))    u->in_y += 1.5f * dt;
            if (vp_input_held(in, "p1_down"))  u->in_y -= 1.5f * dt;
            u->in_x = fmaxf(-1.0f, fminf(1.0f, u->in_x));
            u->in_y = fmaxf(-1.0f, fminf(1.0f, u->in_y));
            if (key_back(in)) u->screen = TS_NONE;
        } else if (key_back(in) || vp_input_menu_confirm(in)) {
            u->screen = TS_NONE;
        }
        return MENU_NOTHING;
    }

    unsigned char lines[PAGE_MAX + 1];
    int n;
    page_lines(u->page, lines);
    int line = chosen_line(lines, u->item[u->page], &n);
    if (u->item[u->page] >= n) {
        u->item[u->page] = 0;
        line = chosen_line(lines, 0, &n);
    }

    if (key_back(in)) {
        vp_capture_moved(&u->cap);
        if (u->page == P_MAIN) return MENU_CLOSE;
        u->page = P_MAIN;
        return MENU_NOTHING;
    }

    /* a push counts once, and again and again while it is held; a direction
     * counts only once it was let go after the menu opened */
    int wx = vp_input_menu_way_x(in), wy = vp_input_menu_way_y(in);
    if (!wx) u->armed_x = 1;
    if (!wy) u->armed_y = 1;
    int x = u->armed_x ? wx : 0, y = u->armed_y ? -wy : 0, dx = 0, dy = 0;
    if (vp_input_menu_up(in))   dy = -1;
    if (vp_input_menu_down(in)) dy = 1;
    if (vp_input_menu_left_pressed(in))  dx = -1;
    if (vp_input_menu_right_pressed(in)) dx = 1;
    if (dx || dy) {
        u->repeat_at = now + 0.45;
        u->rep_n = 0;
    } else if ((x || y) && now >= u->repeat_at) {
        dx = x;
        dy = y > 0 ? -1 : y < 0 ? 1 : 0;
        u->repeat_at = now + 0.08;
        u->rep_n++;
    }
    int mult = u->rep_n < 8 ? 1 : 5;
    int fire = vp_input_menu_confirm(in);

    if (dy) {
        u->item[u->page] = clampi(u->item[u->page] + dy, 0, n - 1);
        u->confirm = 0;
        vp_capture_moved(&u->cap);      /* the next control laid out replaces again */
        return MENU_NOTHING;
    }

    if (line >= L_FN0) {
        const char *name = FN_NAME[line - L_FN0];
        int left = dx < 0, right = dx > 0;
        vp_capture_filter(&u->cap, &left, &right);
        if (fire) vp_capture_begin(&u->cap, in, name);
        else if (vp_input_key_pressed(in, KEY_DELETE)) { vp_capture_standard(&u->cap, in, name); vp_input_save(in, NULL); }
        else if (left || right) { vp_capture_toggle(&u->cap, in, name); vp_input_save(in, NULL); }
        return MENU_NOTHING;
    }

    int d = dx ? dx : (fire ? 1 : 0);
    if (!d) return MENU_NOTHING;
    switch (line) {
    case L_PAGE_OPTIONS:  if (fire) u->page = P_OPTIONS; break;
    case L_PAGE_SOUND:    if (fire) u->page = P_SOUND; break;
    case L_PAGE_CONTROLS: if (fire) { u->page = P_CONTROLS; vp_capture_moved(&u->cap); } break;
    case L_PAGE_SCREEN:   if (fire) u->page = P_SCREEN; break;
    case L_BACK:          if (fire) u->page = P_MAIN; break;
    case L_EXIT:          if (fire) return MENU_CLOSE; break;
    case L_RESET_SCORES:
        if (!fire) break;
        if (!u->confirm) { u->confirm = 1; break; }
        u->confirm = 0;
        return MENU_RESET_SCORES;
    case L_DEFAULTS:
        if (!fire) break;
        for (int f = 0; f < FN_COUNT; f++) vp_input_set(in, FN_NAME[f], "standard");
        vp_input_save(in, NULL);
        break;
    case L_INVERT:        cfg->invert_y = !cfg->invert_y; return MENU_CHANGED;
    case L_MOUSE:         cfg->mouse = !cfg->mouse; return MENU_CHANGED;
    case L_MOUSE_SENS:    cfg->mouse_sens = clampi(cfg->mouse_sens + d * 5 * mult, 20, 400); return MENU_CHANGED;
    case L_SHIELDS:       cfg->start_shields = step(cfg->start_shields, d, 6, 9); return MENU_CHANGED;
    case L_DIFFICULTY:    cfg->difficulty = step(cfg->difficulty, d, 0, 3); return MENU_CHANGED;
    case L_BONUS:         cfg->bonus_shields = step(cfg->bonus_shields, d, 0, 3); return MENU_CHANGED;
    case L_JEDI:          cfg->jedi_mode = step(cfg->jedi_mode, d, 0, 3); return MENU_CHANGED;
    case L_VIEW:          cfg->view_mode = step(cfg->view_mode, d, 0, 2); return MENU_CHANGED;
    case L_PRICE:         cfg->free_play = !cfg->free_play; return MENU_CHANGED;
    case L_SOUND_MODE:    cfg->sound_mode = !cfg->sound_mode; return MENU_CHANGED;
    case L_MUSIC:         cfg->music_volume = clampi(cfg->music_volume + d * 10, 0, 100); return MENU_CHANGED;
    case L_EFFECTS:       cfg->effects_volume = clampi(cfg->effects_volume + d * 10, 0, 100); return MENU_CHANGED;
    case L_ATTRACT:       cfg->attract_sound = !cfg->attract_sound; return MENU_CHANGED;
    case L_PATTERN:       if (fire) u->screen = TS_PATTERN; break;
    case L_INPUT:         if (fire) { u->screen = TS_INPUT; u->in_x = u->in_y = 0; } break;
    case L_CALIB:
        if (fire && menu_calib_begin_hook) { menu_calib_begin_hook(); u->screen = TS_CALIB; }
        break;
    case L_SND_SMP:
        if (dx) u->snd_smp = step(u->snd_smp, dx * mult, 0, SMP_COUNT - 1);
        else sfx_fx(u->snd_smp, SFX_TICK, 1.0f, 1.0f);
        break;
    case L_SND_MUS:
        if (dx) u->snd_mus = step(u->snd_mus, dx, 0, MUS_COUNT - 1);
        else sfx_music_play(u->snd_mus, 1.0f, 0);
        break;
    case L_SND_STOP:      if (fire) { sfx_music_stop(0.3f); sfx_stop_all(0.1f); } break;
    }
    return MENU_NOTHING;
}

/* --- drawing ------------------------------------------------------------------------ */

static void describe(int line, const rtj_menu *u, const rtj_cfg *cfg, vp_input *in, const char **label,
                     char *value, size_t size)
{
    value[0] = '\0';
    if (line >= L_FN0) {
        int fn = line - L_FN0;
        *label = FN_LABEL[fn];
        if (u->cap.capturing && !strcmp(u->cap.action, FN_NAME[fn])) {
            snprintf(value, size, "PRESS THE CONTROL");
        } else {
            char buf[256];
            vp_input_spelled(in, FN_NAME[fn], vp_input_controls(in, FN_NAME[fn]), buf, sizeof buf);
            size_t k = 0;
            for (const char *p = buf; *p && k + 1 < size; p++) value[k++] = (char)toupper((unsigned char)*p);
            value[k] = '\0';
            if (k > 44) strcpy(value + 41, "...");
        }
        return;
    }
    switch (line) {
    case L_PAGE_OPTIONS:  *label = "GAME OPTIONS"; break;
    case L_PAGE_SOUND:    *label = "SOUND"; break;
    case L_PAGE_CONTROLS: *label = "CONTROLS"; break;
    case L_PAGE_SCREEN:   *label = "SCREEN"; break;
    case L_RESET_SCORES:  *label = "RESET HIGH SCORES"; snprintf(value, size, "%s", u->confirm ? "START AGAIN" : ""); break;
    case L_EXIT:          *label = "SAVE AND EXIT"; break;
    case L_BACK:          *label = "BACK"; break;
    case L_DEFAULTS:      *label = "ALL BUTTONS BACK TO STANDARD"; break;
    case L_HEAD_AIM:      *label = "AIM"; break;
    case L_INVERT:        *label = "STICK UP"; snprintf(value, size, "%s", cfg->invert_y ? "AIMS DOWN" : "AIMS UP"); break;
    case L_MOUSE:         *label = "MOUSE AIMS"; snprintf(value, size, "%s", cfg->mouse ? "ON" : "OFF"); break;
    case L_MOUSE_SENS:    *label = "MOUSE SPEED"; snprintf(value, size, "%d %%", cfg->mouse_sens); break;
    case L_SHIELDS:       *label = "STARTING SHIELDS"; snprintf(value, size, "%d", cfg->start_shields); break;
    case L_DIFFICULTY:    *label = "DIFFICULTY"; snprintf(value, size, "%s", DIFFICULTY[cfg->difficulty & 3]); break;
    case L_BONUS:         *label = "BONUS SHIELDS PER WAVE"; snprintf(value, size, "%d", cfg->bonus_shields); break;
    case L_JEDI:          *label = "JEDI LETTERS"; snprintf(value, size, "%s", JEDI_MODE[cfg->jedi_mode & 3]); break;
    case L_VIEW:          *label = "VIEW AT THE START"; snprintf(value, size, "%s", VIEW[cfg->view_mode % 3]); break;
    case L_PRICE:         *label = "PRICE"; snprintf(value, size, "%s", cfg->free_play ? "FREE PLAY" : "1 COIN 1 PLAY"); break;
    case L_SOUND_MODE:    *label = "FILM SOUNDS"; snprintf(value, size, "%s", cfg->sound_mode ? "ON" : "OFF  80S BOARD"); break;
    case L_MUSIC:         *label = "MUSIC VOLUME"; snprintf(value, size, "%d", cfg->music_volume); break;
    case L_EFFECTS:       *label = "EFFECTS VOLUME"; snprintf(value, size, "%d", cfg->effects_volume); break;
    case L_ATTRACT:       *label = "MUSIC IN ATTRACT"; snprintf(value, size, "%s", cfg->attract_sound ? "YES" : "NO"); break;
    case L_PATTERN:       *label = "TEST PATTERN"; break;
    case L_INPUT:         *label = "INPUT TEST"; break;
    case L_CALIB:         *label = "YOKE CALIBRATION"; break;
    case L_SND_SMP: {
        *label = "SOUND TEST";
        const char *nm = sfx_smp_name(u->snd_smp);
        size_t k = 0;
        for (const char *p = nm; *p && k + 1 < size; p++) value[k++] = *p == '_' ? ' ' : (char)toupper((unsigned char)*p);
        value[k] = '\0';
        break;
    }
    case L_SND_MUS:       *label = "MUSIC TEST"; snprintf(value, size, "%s", sfx_music_name(u->snd_mus)); break;
    case L_SND_STOP:      *label = "STOP ALL SOUND"; break;
    default:              *label = "?"; break;
    }
}

static void rect(vp_dvg *d, int x0, int y0, int x1, int y1)
{
    vp_moveto(d, x0, y0); vp_lineto(d, x1, y0); vp_lineto(d, x1, y1); vp_lineto(d, x0, y1); vp_lineto(d, x0, y0);
}

static void circle(vp_dvg *d, float cx, float cy, float rx, float ry)
{
    for (int i = 0; i <= 48; i++) {
        float a = 6.2831853f * i / 48;
        int x = (int)(cx + rx * cosf(a)), y = (int)(cy + ry * sinf(a));
        if (i == 0) vp_moveto(d, x, y); else vp_lineto(d, x, y);
    }
}

/* The test pattern, laid out as Star Wars Enhanced's calibration picture
 * (main.c build_pattern) for a vector tube: few short lines, nothing that
 * keeps the beam on one spot. The picture's edge with a point in each corner
 * (on the tube, the whole picture is), the centre cross, a circle in the
 * tube's 4:3 proportions (round when the size is right), one stroke per
 * colour and eight white strokes from dim to full (gamma and black level). */
static void dot(vp_dvg *d, int x, int y) { vp_moveto(d, x, y); vp_lineto(d, x + 6, y); }

static void draw_pattern(vp_dvg *d, double now)
{
    (void)now;
    const int E = 40;                       /* the edge, just inside the board */
    vp_color(d, 255, 255, 255);
    rect(d, E, E, 4095 - E, 4095 - E);
    vp_moveto(d, 2048 - 160, 2048); vp_lineto(d, 2048 + 160, 2048);
    vp_moveto(d, 2048, 2048 - 160); vp_lineto(d, 2048, 2048 + 160);
    vp_color(d, 70, 110, 255);
    dot(d, E, E); dot(d, 4095 - E - 6, E); dot(d, E, 4095 - E); dot(d, 4095 - E - 6, 4095 - E);
    /* the HUD's limit (where the play picture ends at the top), dim */
    vp_color(d, 90, 90, 90);
    vp_moveto(d, E, 3540); vp_lineto(d, 4095 - E, 3540);
    vp_color(d, 60, 255, 80);
    circle(d, 2048, 2048, 1600 * 0.75f, 1600);
    /* as the colour vector games' own test screens (Tempest, Star Wars):
     * one long stroke per colour, then one white stroke per brightness step */
    static const unsigned char C[7][3] = {
        { 255, 50, 40 }, { 255, 230, 40 }, { 60, 255, 80 }, { 60, 255, 255 },
        { 70, 110, 255 }, { 255, 60, 255 }, { 255, 255, 255 },
    };
    for (int c = 0; c < 7; c++) {
        int x = 1448 + c * 200;
        vp_color(d, C[c][0], C[c][1], C[c][2]);
        vp_moveto(d, x, 2350); vp_lineto(d, x, 3150);
    }
    for (int z = 1; z <= 8; z++) {
        int x = 1348 + (z - 1) * 200, v = 255 * z / 8;
        vp_color(d, (unsigned char)v, (unsigned char)v, (unsigned char)v);
        vp_moveto(d, x, 950); vp_lineto(d, x, 1750);
    }
    vp_text_font(VP_FONT_ASTEROIDS);
    vp_color(d, 110, 110, 110);
    vp_text(d, "BACKSPACE OR START - BACK", 2048, 290, 60, VP_TEXT_CENTER);
}

static void draw_input(rtj_menu *u, vp_input *in, vp_dvg *d)
{
    static const char *const ACT[] = {
        "p1_up", "p1_down", "p1_left", "p1_right", "p1_button1", "p1_button2", "p1_button3",
        "p1_button4", "p1_button5", "p1_button6", "start1", "start2", "coin1", "coin2",
    };
    char s[96];
    vp_text_font(VP_FONT_ASTEROIDS);
    vp_color(d, 200, 200, 60);
    vp_text(d, "INPUT TEST", 2048, 3650, 90, VP_TEXT_CENTER);
    /* with a yoke, its buttons each on a line of their own (the cabinet's
     * advmame.rc gives all four to P1 BUTTON1, which lit for any of them) */
    int row = 0;
    if (vp_input_yoke(in) >= 0) {
        for (int k = 0; k < n_parts; k++, row++) {
            int on = vp_input_held(in, part_name[k]);
            if (on) vp_color(d, 80, 230, 80); else vp_color(d, 120, 120, 120);
            snprintf(s, sizeof s, "%.40s", part_ctl[k]);
            for (char *p = s; *p; p++) *p = *p == '_' ? ' ' : (char)toupper((unsigned char)*p);
            vp_text(d, s, 420, 3350 - row * 165, 62, VP_TEXT_LEFT);
            vp_text(d, on ? "ON" : "-", 1500, 3350 - row * 165, 62, VP_TEXT_RIGHT);
        }
    }
    for (int i = 0; i < (int)(sizeof ACT / sizeof ACT[0]); i++) {
        if (vp_input_yoke(in) >= 0 && i < 10) continue;   /* the yoke's own lines instead */
        int on = vp_input_held(in, ACT[i]);
        if (on) vp_color(d, 80, 230, 80); else vp_color(d, 120, 120, 120);
        snprintf(s, sizeof s, "%s", ACT[i]);
        for (char *p = s; *p; p++) *p = *p == '_' ? ' ' : (char)toupper((unsigned char)*p);
        vp_text(d, s, 420, 3350 - row * 165, 62, VP_TEXT_LEFT);
        vp_text(d, on ? "ON" : "-", 1500, 3350 - row * 165, 62, VP_TEXT_RIGHT);
        row++;
    }
    for (int f = 0; f < FN_COUNT; f++) {
        int on = vp_input_held(in, FN_NAME[f]);
        if (on) vp_color(d, 80, 230, 80); else vp_color(d, 120, 120, 120);
        vp_text(d, FN_LABEL[f], 2050, 3350 - f * 165, 62, VP_TEXT_LEFT);
        vp_text(d, on ? "ON" : "-", 3700, 3350 - f * 165, 62, VP_TEXT_RIGHT);
    }
    vp_color(d, 120, 120, 120);
    int yj = vp_input_yoke(in);
    if (yj >= 0) snprintf(s, sizeof s, "YOKE  %+.2f  %+.2f", vp_input_joy_axis(in, yj, 0), vp_input_joy_axis(in, yj, 1));
    else snprintf(s, sizeof s, "STICK  %+.2f  %+.2f", vp_input_axis(in, "p1_stickx"), vp_input_axis(in, "p1_sticky"));
    vp_text(d, s, 2050, 2550, 62, VP_TEXT_LEFT);
    snprintf(s, sizeof s, "JOYSTICKS  %d", vp_input_joystick_count(in));
    vp_text(d, s, 2050, 2385, 62, VP_TEXT_LEFT);
    /* the aim: a crosshair moved by stick, keys and mouse */
    float bx = 2900, by = 1250, bw = 700, bh = 700;
    vp_color(d, 120, 120, 120);
    rect(d, (int)(bx - bw), (int)(by - bh), (int)(bx + bw), (int)(by + bh));
    float cx = bx + u->in_x * bw, cy = by + u->in_y * bh;
    vp_color(d, 255, 255, 255);
    vp_moveto(d, (int)cx - 80, (int)cy); vp_lineto(d, (int)cx + 80, (int)cy);
    vp_moveto(d, (int)cx, (int)cy - 80); vp_lineto(d, (int)cx, (int)cy + 80);
    vp_color(d, 110, 110, 110);
    vp_text(d, "BACKSPACE - BACK", 2048, 290, 60, VP_TEXT_CENTER);
}

void menu_draw(rtj_menu *u, const rtj_cfg *cfg, vp_input *in, vp_dvg *d, double now)
{
    if (u->screen == TS_PATTERN) { draw_pattern(d, now); return; }
    if (u->screen == TS_INPUT)   { draw_input(u, in, d); return; }
    if (u->screen == TS_CALIB)   { if (menu_calib_draw_hook) menu_calib_draw_hook(d); return; }

    int page = u->page >= 0 && u->page < N_PAGES ? u->page : P_MAIN;
    /* Star Wars Enhanced's look: grey lines, the chosen one white with an
     * arrow, the title in yellow; the controls page closer together */
    const int dense = page == P_CONTROLS || page == P_SOUND;
    float STEP = dense ? 145.0f : 190.0f, GAP = dense ? 70.0f : 120.0f, H = dense ? 66.0f : 90.0f;
    const float LEFT = 760.0f, RIGHT = 3500.0f, ROOM = 3000.0f;
    unsigned char lines[PAGE_MAX + 1];
    page_lines(page, lines);

    vp_text_font(VP_FONT_ASTEROIDS);
    vp_color(d, 200, 200, 60);
    vp_text(d, TITLE[page], 2048, 3650, 90, VP_TEXT_CENTER);

    float height = 0.0f;
    for (int i = 0; lines[i] != L_END; i++) height += !lines[i] ? GAP : STEP;
    if (height > ROOM) {
        float s = ROOM / height;
        STEP *= s; GAP *= s; H *= s; height = ROOM;
    }
    float y = 2048.0f + height * 0.5f - STEP * 0.5f + (dense ? 60.0f : 150.0f);
    int k = 0, chosen_id = L_GAP;
    for (int i = 0; lines[i] != L_END; i++) {
        int line = lines[i];
        if (!line) { y -= GAP; continue; }
        const char *label;
        char value[300];
        describe(line, u, cfg, in, &label, value, sizeof value);
        if (line == L_HEAD_AIM) {
            vp_color(d, 200, 200, 60);
            vp_text(d, label, LEFT, y, H * 0.85f, VP_TEXT_LEFT);
            y -= STEP;
            continue;
        }
        int chosen = k == u->item[page];
        /* a function's row lights while its control is held (to try it) */
        int lit = line >= L_FN0 && vp_input_held(in, FN_NAME[line - L_FN0]);
        if (chosen) vp_color(d, 255, 255, 255);
        else if (lit) vp_color(d, 80, 230, 80);
        else vp_color(d, 120, 120, 120);
        if (chosen) {
            chosen_id = line;
            vp_moveto(d, 600, (int)(y + H * 0.9f));
            vp_lineto(d, 690, (int)(y + H * 0.5f));
            vp_lineto(d, 600, (int)(y + H * 0.1f));
        }
        vp_text(d, label, LEFT, y, H, VP_TEXT_LEFT);
        if (value[0]) {
            float room = RIGHT - LEFT - vp_text_width(label, H) - 150.0f, w = vp_text_width(value, H), h = H;
            if (w > room && w > 0.0f) h = H * room / w;
            if (u->cap.capturing && chosen) vp_color(d, 255, 60, 50);
            vp_text(d, value, RIGHT, y, h, VP_TEXT_RIGHT);
        }
        y -= STEP;
        k++;
    }
    const char *said = vp_capture_said(&u->cap);
    if (said) {
        vp_color(d, 255, 120, 60);
        vp_text(d, said, 2048, 520, 55, VP_TEXT_CENTER);
    }
    vp_color(d, 110, 110, 110);
    const char *one = page == P_MAIN ? "STICK CHOOSE   START OR ENTER OPEN" : "STICK CHOOSE AND CHANGE   START OR ENTER DO";
    const char *two = "BACKSPACE BACK   TAB SAVE AND EXIT";
    if (chosen_id == L_SND_SMP || chosen_id == L_SND_MUS) one = "LEFT RIGHT CHOOSE   START 1 OR ENTER PLAY";
    if (u->cap.capturing || chosen_id >= L_FN0) {
        const char *a = NULL, *b = NULL;
        vp_capture_help(&u->cap, &a, &b);
        if (a) one = a;
        if (b) two = b;
    }
    vp_text(d, one, 2048, 400, 60, VP_TEXT_CENTER);
    vp_text(d, two, 2048, 290, 60, VP_TEXT_CENTER);
}
