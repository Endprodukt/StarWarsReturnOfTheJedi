/* jedi.c - The Empire Strikes Back's JEDI letters (1985), as the arcade ROMs
 * do them (read from the ESB main CPU listing and checked in the emulator,
 * 2026-12-04; RAM names in brackets):
 *
 *  - Each level has a quota of its own targets (4C53): shot down, the
 *    bonus is earned: 5,000 and a JEDI letter. The quota is set once at a
 *    game's start from the starting wave (wave 1: 6, 2: 8, 3: 10, later
 *    wave + 8) and goes up by one for a level each time its letter is won
 *    (4C55..57). The core run is ESB's asteroid field: no count, the
 *    letter for coming through ("SURVIVE TO EARN NEXT JEDI LETTER").
 *  - After the quota, for the rest of that level, the starred enemies
 *    score ten times (no timer: the next level reloads the quota).
 *  - Which letter (operator option, ESB's 10D): LEVEL: fixed by the level
 *    (forest J, space E, bunker D, core I; a letter already lit still pays
 *    and plays the animation); INCREMENT (the factory setting): the next
 *    letter in J-E-D-I order, whatever level won it.
 *  - All four (4C80 = 0F): JEDI BONUS 20,000 more, and, if the mode is
 *    not "ONLY", the Jedi Force timer (4C50) starts: 448 units, counted
 *    down 1.75 / 2.0 / 2.25 a game frame for the first / second / third
 *    and later complete set (4C7D). While it runs (and while a letter's
 *    animation runs, 4C84) enemy shots that come close explode on their
 *    own (fireball 3, star shot 7): nothing gets through. The letters go
 *    out after the set's animation and a new J-E-D-I begins.
 *  - Shown: the four letters in the top-right corner instead of the wave
 *    (lit ones in cycling colours, the rest dim blue) once a letter is
 *    lit; the targets still needed under them and as a status line
 *    "SHOOT n ... FOR BONUS"; a letter won: the word JEDI big in the
 *    middle of the screen, a ray from every corner of every letter to one
 *    vanishing point above the screen's top right: the word seen in depth
 *    (here the rays end in the corner letters, which lie on them);
 *    the new letter in the cycling colours flies off along its rays,
 *    shrinking toward that point (scale 1 - 5n/256, held at the corner's
 *    from frame 40), and stays in its corner slot; the other three (lit or
 *    not) and their rays dim blue, fading (128 - 3n); 48 frames (R8.1:9663,
 *    97DA, rays 983C; checked in MAME 2026-12-15), "5,000 POINTS AND JEDI
 *    LETTER AWARDED"; the Force: the
 *    shield gauge gives way to a big JEDI in a box whose top and bottom
 *    edges are the timer, shrinking from the right, blinking at the end.
 *
 * Times: ESB's game frame rate depends on the load (8.5..20.5 per second
 * measured); ESB_FPS is the port's measured mean.
 */
#include "game.h"
#include <math.h>
#include <stdio.h>

#define ESB_FPS     13.0f       /* ESB game frames a second (mean) */
#define ANIM_FRAMES 48.0f       /* a letter's animation: 4C81 += 5 a frame up to F0 */
#define FORCE_FULL  448.0f      /* 0x01C0 */
#define FORCE_WARN  96.0f       /* 0x60: blinking and the warning below this */
/* the corner letters where they always stood: the old word (715 high at y
 * 2600) scaled 0.21 toward (4000, 4060) */
#define OH   715.0f
#define OX0  (SCR_CX - 3.82f * OH * ASPECT * 0.5f)
#define OY0  2600.0f
#define OK   0.21f
/* the big word: as ESB's, in the middle of the screen, some 70 % of its width
 * (owner 2026-12-15); the vanishing point the letters fly to is where that
 * same scaling toward it lands them in their corner slots: (3862, 4143),
 * just over the screen's top right (ESB's: over it, at the right) */
#define WH   1000.0f
#define WX0  (SCR_CX - 3.82f * WH * ASPECT * 0.5f)
#define WY0  (2048.0f - WH * 0.5f)
#define HUD_K (OK * OH / WH)            /* the corner letters: the big word scaled toward the anchor */
#define AX   ((4000.0f * (1.0f - OK) + OK * OX0 - HUD_K * WX0) / (1.0f - HUD_K))
#define AY   ((4060.0f * (1.0f - OK) + OK * OY0 - HUD_K * WY0) / (1.0f - HUD_K))
/* the Force: half the old word's size at the top centre, in its box */
#define FH   (OH * 0.5f)
#define FCY  3745.0f

/* the letters, ESB's outline font (height 1; R8.1:9935/993D, drawn after the
 * emulator's frames): strokes end at a NAN */
typedef struct { float x, y; } gpt;
#define BRK { NAN, NAN }
static const gpt GL_J[] = { {0.17f,1}, {0.84f,1}, BRK, {0.51f,1}, {0.51f,0}, {0,0}, {0,0.15f}, BRK, BRK };
static const gpt GL_E[] = { {0.67f,1}, {0,1}, {0,0}, {0.67f,0}, BRK, {0,0.49f}, {0.34f,0.49f}, BRK, BRK };
static const gpt GL_D[] = { {0,0}, {0,1}, {0.34f,1}, {0.67f,0.66f}, {0.67f,0.16f}, {0.51f,0}, {0,0}, BRK, BRK };
static const gpt GL_I[] = { {0,1}, {0.68f,1}, BRK, {0.34f,1}, {0.34f,0}, BRK, {0,0}, {0.68f,0}, BRK, BRK };
static const gpt *const GLYPH[4] = { GL_J, GL_E, GL_D, GL_I };
static const float GL_X[4] = { 0.0f, 1.17f, 2.15f, 3.14f };

/* the cycling colours (JSRL A015): blue, green, turquoise, red, purple, yellow, white */
static const unsigned char CYC[7][3] = {
    { 70, 90, 255 }, { 60, 255, 70 }, { 60, 240, 255 }, { 255, 50, 40 },
    { 215, 60, 255 }, { 255, 235, 60 }, { 255, 255, 255 }
};

static const char *const TARGET[4] = { "SCOUTS", "TIE FIGHTERS", "IMPERIALS", "" };

/* the game's JEDI state */
static int   mode = JEDI_INCR;
static int   quota[4];
static int   quota_set;
static int   lvl;                       /* this level's letter (0..3) */
static int   sets;                      /* complete J-E-D-I sets, up to 3 */
static int   anim_bit = -1;             /* the letter being awarded */
static float anim_t = -1.0f;            /* s into its animation, < 0 none */
static int   clear_after;               /* the set is complete: letters out after the animation */
static int   last_award;                /* 5,000 / 20,000 under the score during it */
static float force;                     /* the Jedi Force timer, FORCE_FULL..0 */
static float force_rate;                /* units a game frame */
static int   force_warned;
static float jclock;
static float won_t = -1.0f;              /* s since the letter was awarded (its line goes after AWARD_SHOW) */
#define AWARD_SHOW 4.0f

void jedi_new_game(int m, int start_wave)
{
    mode = m < 0 || m > 3 ? JEDI_INCR : m;
    /* by the planet chosen: easy 6, medium 8, hard 10 (they start at waves
     * 1, 3, 5 since 2026-12-15, were 1, 2, 3) */
    int q = start_wave <= 1 ? 6 : start_wave <= 3 ? 8 : start_wave <= 5 ? 10 : start_wave + 5;
    for (int i = 0; i < 4; i++) quota[i] = q;
    quota_set = 1;
    W.jedi_bits = 0;
    W.jedi = 0;
    W.jedi_bonus = 0;
    sets = 0;
    anim_bit = -1;
    anim_t = -1.0f;
    clear_after = 0;
    force = 0.0f;
    force_warned = 0;
}

void jedi_level_begin(int level, int counted)
{
    if (!quota_set) jedi_new_game(JEDI_INCR, W.round);
    lvl = level & 3;
    W.jedi_kills = 0;
    W.jedi_goal = counted ? quota[lvl] : 0;
    W.jedi_won = 0;
    won_t = -1.0f;
    anim_t = -1.0f;                     /* a letter's animation ends with its level */
    if (clear_after) { W.jedi_bits = 0; W.jedi = 0; clear_after = 0; }
}

static int popcount4(int b) { return (b & 1) + (b >> 1 & 1) + (b >> 2 & 1) + (b >> 3 & 1); }

static void award(void)
{
    W.jedi_won = 1;
    won_t = 0.0f;
    W.jedi_new++;
    add_score(5000);                    /* ESB: JEDI LETTER 5,000 */
    last_award = 5000;
    if (lvl < 3) quota[lvl]++;          /* INC 4C55/56/57: one more next time */
    int bit;
    if (mode == JEDI_LEVEL || mode == JEDI_LEVEL_ONLY) bit = lvl;
    else { bit = 0; while (bit < 3 && (W.jedi_bits >> bit & 1)) bit++; }
    anim_bit = bit;
    anim_t = 0.0f;
    W.jedi_bits |= 1 << bit;
    W.jedi = popcount4(W.jedi_bits);
    /* ESB (R8.1:95AF): the third letter lit: request 14, a 3.6 s line -
     * Vader's "The Force is with you, young Skywalker, but you are not a
     * Jedi yet" by its length and its place; any other letter: request 07,
     * a 1 s line not identified (R2-D2's bonus here) */
    if (W.jedi == 3) sfx_say(SMP_VADER_FORCE, 1.0f, 1.0f, 0.5f);
    else if (W.jedi_bits != 0xF) sfx_fx(SMP_R2_BONUS, SFX_MUS_CLEAR, 0.9f, 1.0f);
    if (W.jedi_bits == 0xF) {           /* all four: the JEDI BONUS */
        add_score(20000);
        last_award = 20000;
        W.jedi_bonus = 1;
        if (sets < 3) sets++;
        clear_after = 1;
        /* ESB: request 2A, a 6 s POKEY tune (not in the sample bank): R2-D2's bonus, higher */
        sfx_fx(SMP_R2_BONUS, SFX_MUS_CLEAR, 1.0f, 1.25f);
        if (mode == JEDI_INCR || mode == JEDI_LEVEL) {
            force = FORCE_FULL;
            force_rate = sets == 1 ? 1.75f : sets == 2 ? 2.0f : 2.25f;
            force_warned = 0;
        }
    }
}

void jedi_count(void)
{
    if (W.jedi_goal <= 0 || W.jedi_won) return;
    if (++W.jedi_kills >= W.jedi_goal) award();
}

void jedi_survived(void) { if (!W.jedi_won) award(); }

int add_score_star(int pts)
{
    if (W.jedi_won && W.jedi_goal > 0) pts *= 10;   /* ESB: 10 X after the level's bonus */
    W.score += pts;
    return pts;
}

int jedi_protect(void) { return force > 0.0f || anim_t >= 0.0f; }

/* ESB draws the lasers with the cycling colour (JSRL A015) while the Force
 * runs or a letter's animation does (RA.0:B7A5), else plainly */
int jedi_cycle_rgb(int shift, int *r, int *g, int *b)
{
    if (!jedi_protect()) return 0;
    const unsigned char *c = CYC[((int)(jclock * ESB_FPS) + shift) % 7];
    *r = c[0]; *g = c[1]; *b = c[2];
    return 1;
}
int jedi_force_on(void) { return force > 0.0f; }

void jedi_update(float dt)
{
    jclock += dt;
    if (won_t >= 0.0f) won_t += dt;
    if (anim_t >= 0.0f) {
        anim_t += dt;
        if (anim_t * ESB_FPS >= ANIM_FRAMES) {
            anim_t = -1.0f;
            if (clear_after) { W.jedi_bits = 0; W.jedi = 0; clear_after = 0; }
        }
    }
    /* ESB counts the Force down in its play frames only, and has no cut
     * scene after the asteroid field: here it waits through the core's
     * finale and a level's coast-out (it was spent there before, owner
     * 2026-12-05), so it carries whole into the next level */
    if (force > 0.0f && !W.cinematic && !W.finishing) {
        force -= force_rate * ESB_FPS * dt;
        if (force < FORCE_WARN && !force_warned) {
            force_warned = 1;
            sfx_fx(SMP_ALARM, SFX_ALARM, 0.6f, 1.0f);
        }
        if (force <= 0.0f) {
            force = 0.0f;
            sfx_fx(SMP_SHIELD_OFF, SFX_FB_DOWN, 0.7f, 1.0f);
        }
    }
}

/* test_jedi=N: start with the first N letters lit; 4: the set just won, the Force runs */
void jedi_test_letters(int n)
{
    if (!quota_set) jedi_new_game(JEDI_INCR, W.round);
    if (n >= 4) {
        W.jedi_bits = 0xF; W.jedi = 4; W.jedi_bonus = 1;
        sets = 1; clear_after = 1;
        force = FORCE_FULL; force_rate = 1.75f; force_warned = 0;
        return;
    }
    W.jedi_bits = (1 << (n < 0 ? 0 : n > 3 ? 3 : n)) - 1;
    W.jedi = popcount4(W.jedi_bits);
}

/* ---- drawing ------------------------------------------------------------- */

static void cyc_color(vp_dvg *d, int shift, float k)
{
    const unsigned char *c = CYC[((int)(jclock * ESB_FPS) + shift) % 7];
    color2(d, c[0], c[1], c[2], k);
}

/* glyph point -> the big word's place, scaled by k toward the anchor */
static void big_pt(int l, gpt p, float k, float *x, float *y)
{
    float X = WX0 + (GL_X[l] + p.x) * WH * ASPECT, Y = WY0 + p.y * WH;
    *x = AX + (X - AX) * k;
    *y = AY + (Y - AY) * k;
}

static void draw_letter_big(vp_dvg *d, int l, float k)
{
    const gpt *g = GLYPH[l];
    for (int i = 0; !isnan(g[i].x) || !isnan(g[i + 1].x); i++) {
        if (isnan(g[i].x) || isnan(g[i + 1].x)) continue;
        float x0, y0, x1, y1;
        big_pt(l, g[i], k, &x0, &y0);
        big_pt(l, g[i + 1], k, &x1, &y1);
        line2(d, x0, y0, x1, y1);
    }
}

/* a ray from each of a letter's corners (once each) toward the anchor: as
 * ESB's (983C), in and out again by turns, so the beam does not jump back for
 * each; they end at the same corner of the letter's slot in the corner JEDI,
 * which lies on them: the word flies off into the JEDI at the top right
 * (owner 2026-12-15; ESB's run on to the point over the screen's edge) */
static void draw_rays(vp_dvg *d, int l, float k)
{
    const gpt *g = GLYPH[l];
    int r = 0;
    for (int i = 0; !isnan(g[i].x) || !isnan(g[i + 1].x); i++) {
        if (isnan(g[i].x)) continue;
        int seen = 0;
        for (int j = 0; j < i; j++) seen |= g[j].x == g[i].x && g[j].y == g[i].y;
        if (seen) continue;
        float x, y, ex, ey;
        big_pt(l, g[i], k, &x, &y);
        big_pt(l, g[i], HUD_K, &ex, &ey);
        if (r++ & 1) line2(d, ex, ey, x, y);
        else line2(d, x, y, ex, ey);
    }
}

static void draw_letter_at(vp_dvg *d, int l, float x0, float y0, float h)
{
    const gpt *g = GLYPH[l];
    for (int i = 0; !isnan(g[i].x) || !isnan(g[i + 1].x); i++) {
        if (isnan(g[i].x) || isnan(g[i + 1].x)) continue;
        line2(d, x0 + (GL_X[l] + g[i].x) * h * ASPECT, y0 + g[i].y * h,
                 x0 + (GL_X[l] + g[i + 1].x) * h * ASPECT, y0 + g[i + 1].y * h);
    }
}

/* the corner letters (in the wave's place); 1 if drawn */
int jedi_draw_corner(vp_dvg *d)
{
    if (!W.jedi_bits) return 0;
    if (W.time < (lvl == 0 ? 20.0f : 60.0f) / ESB_FPS && anim_t < 0.0f) return 0;
    for (int l = 0; l < 4; l++) {
        if (l == anim_bit && anim_t >= 0.0f) continue;      /* on its way there */
        if (W.jedi_bits >> l & 1) cyc_color(d, l, 1.0f);
        else color2(d, 70, 90, 255, 0.5f);
        draw_letter_big(d, l, HUD_K);
    }
    return 1;
}

/* the Force's box instead of the shield gauge; 1 if drawn */
int jedi_draw_force(vp_dvg *d)
{
    if (force <= 0.0f) return 0;
    if (force < FORCE_WARN && ((int)force >> 3 & 1)) return 1;        /* blinking at the end */
    float w = 3.82f * FH * ASPECT;
    float x0 = SCR_CX - w * 0.5f, y0 = FCY - FH * 0.5f;
    cyc_color(d, 0, 1.0f);
    for (int l = 0; l < 4; l++) draw_letter_at(d, l, x0, y0, FH);
    float bx0 = SCR_CX - w * 0.556f, bx1 = SCR_CX + w * 0.556f;
    float by0 = FCY - FH * 0.74f, by1 = FCY + FH * 0.74f;
    float bx = bx0 + (bx1 - bx0) * force / FORCE_FULL;
    line2(d, bx0, by0, bx0, by1);
    line2(d, bx0, by1, bx, by1);
    line2(d, bx0, by0, bx, by0);
    return 1;
}

/* the status line, the targets still needed, the award and its animation */
void jedi_draw(vp_dvg *d, float status_y)
{
    char s[64];
    vp_text_font(VP_FONT_ASTEROIDS);
    if (W.cinematic || W.finishing) ;   /* a level's ending: only the animation */
    else if (!W.jedi_won && W.jedi_goal > 0) {
        int left = W.jedi_goal - W.jedi_kills;
        color2(d, 235, 235, 235, 1.0f);
        snprintf(s, sizeof s, "SHOOT %d %s FOR BONUS", left, TARGET[lvl]);
        vp_text(d, s, SCR_CX, status_y, 76, VP_TEXT_CENTER);
        color2(d, 255, 50, 50, 1.0f);
        vp_text(d, TARGET[lvl], 3600, 3640, 64, VP_TEXT_CENTER);
        snprintf(s, sizeof s, "%d", left);
        vp_text(d, s, 3600, 3530, 70, VP_TEXT_CENTER);
    } else if (!W.jedi_won && lvl == 3) {
        color2(d, 235, 235, 235, 1.0f);
        vp_text(d, "SURVIVE TO EARN NEXT JEDI LETTER", SCR_CX, status_y, 76, VP_TEXT_CENTER);
    } else if (W.jedi_won) {
        if (won_t < AWARD_SHOW) {           /* a few seconds, then gone (owner, 2026-12-06) */
            cyc_color(d, 3, 1.0f);
            vp_text(d, "5,000 POINTS AND JEDI LETTER AWARDED", SCR_CX, status_y, 76, VP_TEXT_CENTER);
        }
        if (W.jedi_goal > 0) {
            color2(d, 255, 50, 50, 1.0f);
            vp_text(d, TARGET[lvl], 3600, 3640, 64, VP_TEXT_CENTER);
            vp_text(d, "0", 3600, 3530, 70, VP_TEXT_CENTER);
        }
    }

    if (anim_t < 0.0f) return;
    float f = anim_t * ESB_FPS;
    /* the word big in the middle, its rays: the others dim blue and fading
     * (once all but out, as ESB's 8 and 5, not drawn at all: the beam) */
    float dim = (128.0f - 3.0f * f) / 255.0f;
    if (dim > 0.07f) {
        color2(d, 70, 90, 255, dim * 1.4f);
        for (int l = 0; l < 4; l++) if (l != anim_bit) draw_letter_big(d, l, 1.0f);
        if (dim > 0.25f) {                  /* their rays, the most beam: gone sooner (the forest) */
            color2(d, 70, 90, 255, dim * 0.6f);
            for (int l = 0; l < 4; l++) if (l != anim_bit) draw_rays(d, l, 1.0f);
        }
    }
    /* the new one flying off along its rays toward the corner */
    float k = fmaxf(HUD_K, 1.0f - fminf(200.0f, 5.0f * f) / 256.0f);
    cyc_color(d, 0, 0.43f);                 /* the rays at ESB's Z 3 of 7 */
    draw_rays(d, anim_bit, k);
    cyc_color(d, 0, 1.0f);
    draw_letter_big(d, anim_bit, k);
    /* the award under the score */
    color2(d, 255, 235, 60, 1.0f);
    snprintf(s, sizeof s, "%d", last_award);
    vp_text(d, s, 230, 3530, 70, VP_TEXT_LEFT);
}
