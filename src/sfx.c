/* sfx.c - see sfx.h. A tiny offline synthesizer: each sound is rendered
 * into a float buffer per mode at start-up and handed to vp_audio.
 */
#include "sfx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RATE   44100
#define TWO_PI 6.2831853f

enum { W_SQ, W_TRI, W_SAW, W_SINE };
enum { V_LEAD, V_BASS, V_ARP, V_PAD };

typedef struct {
    float *b;
    int    n;
    int    mode;
} sbuf;

static vp_audio *A;
static vp_sound *bank[2][SFX_COUNT];
static int   cur_mode = SND_80S;
static float master = 1.0f;
static float user_mus = 1.0f, user_fx = 1.0f;   /* rtj.ini music_volume / effects_volume */

/* ---- primitives ------------------------------------------------------------ */

static unsigned lfsr = 0x1ACE1u;
static float poly_noise(void)
{
    /* 17-bit polynomial counter, as the POKEY's */
    unsigned bit = ((lfsr >> 0) ^ (lfsr >> 5)) & 1u;
    lfsr = (lfsr >> 1) | (bit << 16);
    return (lfsr & 1u) ? 1.0f : -1.0f;
}

static unsigned wrng = 22222u;
static float white(void)
{
    wrng = wrng * 1664525u + 1013904223u;
    return (float)(wrng >> 8) / 8388608.0f - 1.0f;
}

/* POKEY: 64 kHz clock, 8-bit divider, square out */
static float pokey_freq(float f)
{
    if (f < 30.0f) return f;
    float div = roundf(63921.0f / (2.0f * f)) - 1.0f;
    if (div < 0) div = 0;
    if (div > 255) {
        /* 16-bit mode for low notes: 1.79 MHz clock */
        float d16 = roundf(1789773.0f / (2.0f * f)) - 7.0f;
        return 1789773.0f / (2.0f * (d16 + 7.0f));
    }
    return 63921.0f / (2.0f * (div + 1.0f));
}

static float q4(float a)      /* 4-bit volume */
{
    float s = a < 0 ? -1.0f : 1.0f;
    return s * roundf(fabsf(a) * 15.0f) / 15.0f;
}

/* polyBLEP for band-limited edges (modern mode) */
static float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

static float osc(int wave, float ph, float dt, float duty, int mode)
{
    if (mode == SND_80S) {
        /* the board has square waves only; a triangle is a quiet square */
        float v = ph < duty ? 1.0f : -1.0f;
        return wave == W_TRI || wave == W_SINE ? 0.7f * v : v;
    }
    switch (wave) {
    case W_SINE: return sinf(TWO_PI * ph);
    case W_TRI:  return 4.0f * fabsf(ph - 0.5f) - 1.0f;
    case W_SAW:  return (2.0f * ph - 1.0f) - blep(ph, dt);
    default: {
        float v = ph < duty ? 1.0f : -1.0f;
        v += blep(ph, dt);
        float p2 = ph - duty; if (p2 < 0) p2 += 1.0f;
        v -= blep(p2, dt);
        return v;
    }
    }
}

/* A tone at t0 for dur seconds: pitch slides f0 -> f1 (exponential), volume
 * a0 -> a1 (linear), short attack and release against clicks. vib: vibrato
 * depth (fraction), starting after 0.12 s. lp: one-pole low-pass amount in
 * modern mode (0 none .. 0.98 dark). */
static void tone(sbuf *s, float t0, float dur, float f0, float f1, float a0, float a1,
                 int wave, float duty, float vib, float lp)
{
    int i0 = (int)(t0 * RATE), n = (int)(dur * RATE);
    float ph = 0, y = 0;
    float att = 0.003f * RATE, rel = 0.006f * RATE;
    for (int i = 0; i < n; i++) {
        int k = i0 + i;
        if (k < 0) continue;
        if (k >= s->n) break;
        float t = (float)i / RATE, u = (float)i / n;
        float f = f0 * powf(f1 / f0, u);
        if (vib > 0 && t > 0.12f) f *= 1.0f + vib * sinf(TWO_PI * 5.5f * t);
        if (s->mode == SND_80S) f = pokey_freq(f);
        float dt = f / RATE;
        ph += dt;
        if (ph >= 1.0f) ph -= floorf(ph);
        float a = a0 + (a1 - a0) * u;
        if (i < att) a *= i / att;
        if (n - i < rel) a *= (n - i) / rel;
        float v = osc(wave, ph, dt, duty, s->mode);
        if (s->mode == SND_80S) {
            v *= q4(a);
        } else {
            y += (v - y) * (1.0f - lp);
            v = y * a;
        }
        s->b[k] += v;
    }
}

/* Noise at t0: c0 -> c1 is the color (80s: the counter's clock in Hz;
 * modern: a low-pass cutoff in Hz), volume a0 -> a1. */
static void noise(sbuf *s, float t0, float dur, float c0, float c1, float a0, float a1)
{
    int i0 = (int)(t0 * RATE), n = (int)(dur * RATE);
    float hold = 0, acc = 0, y1 = 0, y2 = 0;
    for (int i = 0; i < n; i++) {
        int k = i0 + i;
        if (k < 0) continue;
        if (k >= s->n) break;
        float u = (float)i / n;
        float c = c0 * powf(c1 / c0, u);
        float a = a0 + (a1 - a0) * u;
        if (i < 120) a *= i / 120.0f;
        float v;
        if (s->mode == SND_80S) {
            acc += c / RATE;
            if (acc >= 1.0f) { acc -= floorf(acc); hold = poly_noise(); }
            v = hold * q4(a);
        } else {
            float g = 1.0f - expf(-TWO_PI * c / RATE);
            y1 += (white() - y1) * g;
            y2 += (y1 - y2) * g;
            v = y2 * a * 1.8f;
        }
        s->b[k] += v;
    }
}

/* ---- post ------------------------------------------------------------------ */

static void post_80s(sbuf *s, float gain)
{
    /* sample-and-hold at the board's 15.7 kHz, 8-bit, hard limit */
    float hold = 0, acc = 1.0f;
    for (int i = 0; i < s->n; i++) {
        acc += 15720.0f / RATE;
        if (acc >= 1.0f) {
            acc -= 1.0f;
            float v = s->b[i] * gain;
            if (v > 1) v = 1;
            if (v < -1) v = -1;
            hold = roundf(v * 127.0f) / 127.0f;
        }
        s->b[i] = hold;
    }
}

static void post_modern(sbuf *s, float gain, float wet)
{
    /* Schroeder reverb: four combs in parallel, two allpasses in series */
    static const int cl[4] = { 1557, 1617, 1491, 1422 };
    static const int al[2] = { 225, 556 };
    float *cb[4], *ab[2];
    int ci[4] = { 0 }, ai[2] = { 0 };
    for (int k = 0; k < 4; k++) cb[k] = calloc((size_t)cl[k] * 2, sizeof(float));
    for (int k = 0; k < 2; k++) ab[k] = calloc((size_t)al[k] * 2, sizeof(float));
    float lpst[4] = { 0 };
    for (int i = 0; i < s->n; i++) {
        float x = s->b[i] * gain, r = 0;
        for (int k = 0; k < 4; k++) {
            int L = cl[k] * 2;
            float o = cb[k][ci[k]];
            lpst[k] = o * 0.75f + lpst[k] * 0.25f;
            cb[k][ci[k]] = x + lpst[k] * 0.80f;
            ci[k] = (ci[k] + 1) % L;
            r += o;
        }
        r *= 0.25f;
        for (int k = 0; k < 2; k++) {
            int L = al[k] * 2;
            float o = ab[k][ai[k]];
            float in = r + o * 0.5f;
            ab[k][ai[k]] = in;
            ai[k] = (ai[k] + 1) % L;
            r = o - in * 0.5f;
        }
        float v = x + wet * r;
        s->b[i] = tanhf(v);
    }
    for (int k = 0; k < 4; k++) free(cb[k]);
    for (int k = 0; k < 2; k++) free(ab[k]);
}

/* ---- music ----------------------------------------------------------------- */

static float mtof(int m) { return 440.0f * powf(2.0f, (m - 69) / 12.0f); }

typedef struct { int note, len; } nt;   /* MIDI note (0 rest), length in eighths */

static void voice_note(sbuf *s, float t, float dur, int midi, float vol, int voice)
{
    if (midi <= 0) return;
    float f = mtof(midi);
    int m = s->mode;
    switch (voice) {
    case V_LEAD:
        if (m == SND_80S) {
            tone(s, t, dur * 0.95f, f, f, vol, vol * 0.55f, W_SQ, 0.5f, 0.006f, 0);
        } else {
            tone(s, t, dur * 0.98f, f * 0.997f, f * 0.997f, vol * 0.5f, vol * 0.35f, W_SAW, 0.5f, 0.007f, 0.80f);
            tone(s, t, dur * 0.98f, f * 1.004f, f * 1.004f, vol * 0.5f, vol * 0.35f, W_SAW, 0.5f, 0.007f, 0.80f);
            tone(s, t, dur * 0.98f, f * 0.5f, f * 0.5f, vol * 0.3f, vol * 0.2f, W_SINE, 0.5f, 0.0f, 0.0f);
        }
        break;
    case V_BASS:
        if (m == SND_80S) tone(s, t, dur * 0.8f, f, f, vol, vol * 0.4f, W_SQ, 0.25f, 0, 0);
        else {
            tone(s, t, dur * 0.9f, f, f, vol * 0.9f, vol * 0.4f, W_SINE, 0.5f, 0, 0);
            tone(s, t, dur * 0.9f, f, f, vol * 0.35f, vol * 0.1f, W_SAW, 0.5f, 0, 0.93f);
        }
        break;
    case V_ARP:
        if (m == SND_80S) tone(s, t, dur * 0.9f, f, f, vol, vol * 0.3f, W_SQ, 0.5f, 0, 0);
        else tone(s, t, dur * 0.9f, f, f, vol * 0.6f, vol * 0.1f, W_TRI, 0.5f, 0, 0.3f);
        break;
    case V_PAD:
        if (m == SND_MODERN) {
            tone(s, t, dur, f * 0.995f, f * 0.995f, vol * 0.25f, vol * 0.25f, W_SAW, 0.5f, 0.003f, 0.96f);
            tone(s, t, dur, f * 1.005f, f * 1.005f, vol * 0.25f, vol * 0.25f, W_SAW, 0.5f, 0.003f, 0.96f);
        }
        break;
    }
}

static float track(sbuf *s, float t0, const nt *n, int count, float eighth, float vol, int voice, int transpose)
{
    float t = t0;
    for (int i = 0; i < count; i++) {
        float d = n[i].len * eighth;
        if (n[i].note) voice_note(s, t, d, n[i].note + transpose, vol, voice);
        t += d;
    }
    return t;
}

static void drum_kick(sbuf *s, float t, float vol)
{
    if (s->mode == SND_80S) noise(s, t, 0.09f, 900, 200, vol, 0.0f);
    else {
        tone(s, t, 0.22f, 120, 42, vol, 0.0f, W_SINE, 0.5f, 0, 0);
        noise(s, t, 0.03f, 3000, 800, vol * 0.3f, 0);
    }
}

static void drum_snare(sbuf *s, float t, float vol)
{
    if (s->mode == SND_80S) noise(s, t, 0.12f, 9000, 5000, vol, 0.0f);
    else {
        noise(s, t, 0.18f, 7000, 3000, vol, 0.0f);
        tone(s, t, 0.08f, 220, 160, vol * 0.4f, 0, W_SINE, 0.5f, 0, 0);
    }
}

static void drum_hat(sbuf *s, float t, float vol)
{
    if (s->mode == SND_80S) noise(s, t, 0.025f, 15000, 15000, vol, 0.0f);
    else noise(s, t, 0.04f, 14000, 9000, vol, 0.0f);
}

/* The title theme: 8 bars in D minor, 120 bpm. Our own tune. */
static const nt TITLE_LEAD[] = {
    { 62, 2 }, { 69, 3 }, { 67, 1 }, { 65, 1 }, { 67, 1 },
    { 69, 4 }, { 74, 2 }, { 72, 2 },
    { 70, 2 }, { 69, 1 }, { 67, 1 }, { 69, 2 }, { 65, 2 },
    { 64, 6 }, { 0, 2 },
    { 62, 2 }, { 69, 3 }, { 67, 1 }, { 65, 1 }, { 67, 1 },
    { 69, 4 }, { 77, 2 }, { 76, 2 },
    { 74, 2 }, { 72, 1 }, { 70, 1 }, { 72, 2 }, { 76, 2 },
    { 74, 8 },
};
static const int TITLE_ROOT[8] = { 38, 38, 34, 33, 38, 41, 43, 38 };
static const int TITLE_CHORD[8][3] = {
    { 62, 65, 69 }, { 62, 65, 69 }, { 58, 62, 65 }, { 57, 61, 64 },
    { 62, 65, 69 }, { 60, 65, 69 }, { 58, 62, 67 }, { 62, 66, 69 },
};

static void render_title(sbuf *s)
{
    const float e = 0.25f;     /* an eighth at 120 bpm */
    float t0 = 0.3f;
    track(s, t0, TITLE_LEAD, (int)(sizeof TITLE_LEAD / sizeof TITLE_LEAD[0]), e, 0.42f, V_LEAD, 0);
    for (int bar = 0; bar < 8; bar++) {
        float tb = t0 + bar * 8 * e;
        int last = (bar == 7);
        for (int k = 0; k < 8; k++) {
            if (last && k > 0) break;
            int note = TITLE_ROOT[bar] + ((k & 1) ? 12 : 0);
            voice_note(s, tb + k * e, last ? 8 * e : e, note, 0.30f, V_BASS);
            if (!last) {
                if (k == 0 || k == 4) drum_kick(s, tb + k * e, 0.5f);
                if (k == 2 || k == 6) drum_snare(s, tb + k * e, 0.28f);
                drum_hat(s, tb + k * e + e * 0.5f, 0.10f);
            }
        }
        if (s->mode == SND_80S) {
            /* 16th-note arpeggio on the chord, as a third channel */
            for (int k = 0; k < (last ? 4 : 16); k++)
                voice_note(s, tb + k * e * 0.5f, e * 0.5f, TITLE_CHORD[bar][k % 3] + 12, 0.12f, V_ARP);
        } else {
            for (int c = 0; c < 3; c++)
                voice_note(s, tb, 8 * e, TITLE_CHORD[bar][c], 0.22f, V_PAD);
        }
    }
    if (s->mode == SND_MODERN) drum_kick(s, t0 + 56 * e, 0.6f);
}

static void render_start(sbuf *s)
{
    static const nt lead[] = { { 62, 1 }, { 66, 1 }, { 69, 1 }, { 74, 1 }, { 0, 1 }, { 69, 1 }, { 74, 6 } };
    const float e = 0.13f;
    track(s, 0.05f, lead, 7, e, 0.42f, V_LEAD, 0);
    voice_note(s, 0.05f + 4 * e, 8 * e, 38, 0.35f, V_BASS);
    for (int k = 0; k < 4; k++) drum_snare(s, 0.05f + k * e, 0.12f + 0.05f * k);
    drum_kick(s, 0.05f + 6 * e, 0.6f);
    if (s->mode == SND_MODERN) for (int c = 0; c < 3; c++) voice_note(s, 0.05f + 6 * e, 6 * e, (int[]){ 62, 66, 69 }[c], 0.25f, V_PAD);
}

static void render_clear(sbuf *s)
{
    static const nt lead[] = { { 69, 1 }, { 73, 1 }, { 76, 1 }, { 81, 2 }, { 76, 1 }, { 81, 6 } };
    const float e = 0.14f;
    track(s, 0.05f, lead, 6, e, 0.40f, V_LEAD, 0);
    voice_note(s, 0.05f, 6 * e, 45, 0.3f, V_BASS);
    voice_note(s, 0.05f + 6 * e, 6 * e, 33, 0.3f, V_BASS);
    drum_kick(s, 0.05f, 0.5f);
    drum_kick(s, 0.05f + 6 * e, 0.6f);
    if (s->mode == SND_MODERN) for (int c = 0; c < 3; c++) voice_note(s, 0.05f + 6 * e, 6 * e, (int[]){ 69, 73, 76 }[c], 0.25f, V_PAD);
    else for (int k = 0; k < 12; k++) voice_note(s, 0.05f + 6 * e + k * e * 0.5f, e * 0.5f, (int[]){ 81, 85, 88 }[k % 3], 0.1f, V_ARP);
}

static void render_over(sbuf *s)
{
    static const nt lead[] = { { 74, 2 }, { 69, 2 }, { 65, 2 }, { 62, 6 } };
    const float e = 0.22f;
    track(s, 0.05f, lead, 4, e, 0.40f, V_LEAD, 0);
    voice_note(s, 0.05f, 6 * e, 38, 0.32f, V_BASS);
    voice_note(s, 0.05f + 6 * e, 6 * e, 34, 0.32f, V_BASS);
    if (s->mode == SND_MODERN) for (int c = 0; c < 3; c++) voice_note(s, 0.05f + 6 * e, 6 * e, (int[]){ 58, 62, 65 }[c], 0.25f, V_PAD);
}

/* ---- effects --------------------------------------------------------------- */

static void render_sfx(sbuf *s, int id)
{
    int m = s->mode;
    switch (id) {
    case SFX_LASER:
        if (m == SND_80S) {
            tone(s, 0, 0.20f, 1700, 260, 0.55f, 0.05f, W_SQ, 0.5f, 0, 0);
            noise(s, 0, 0.06f, 12000, 6000, 0.15f, 0);
        } else {
            tone(s, 0, 0.24f, 2600, 180, 0.45f, 0.0f, W_SAW, 0.5f, 0, 0.6f);
            tone(s, 0, 0.18f, 1300, 120, 0.30f, 0.0f, W_SINE, 0.5f, 0, 0);
            noise(s, 0, 0.05f, 9000, 3000, 0.12f, 0);
        }
        break;
    case SFX_ENEMY_FIRE:
        if (m == SND_80S) tone(s, 0, 0.32f, 520, 140, 0.45f, 0.0f, W_SQ, 0.5f, 0, 0);
        else {
            tone(s, 0, 0.35f, 700, 110, 0.40f, 0.0f, W_SAW, 0.5f, 0, 0.85f);
            noise(s, 0, 0.3f, 2500, 400, 0.2f, 0);
        }
        break;
    case SFX_FB_DOWN:
        noise(s, 0, 0.28f, 14000, 3000, 0.45f, 0.0f);
        tone(s, 0, 0.22f, 700, 1900, 0.25f, 0.0f, W_SQ, 0.5f, 0, 0.5f);
        break;
    case SFX_BOOM_S:
        if (m == SND_80S) noise(s, 0, 0.75f, 3500, 250, 0.85f, 0.0f);
        else {
            noise(s, 0, 0.9f, 5000, 150, 0.9f, 0.0f);
            tone(s, 0, 0.5f, 110, 35, 0.6f, 0.0f, W_SINE, 0.5f, 0, 0);
        }
        break;
    case SFX_BOOM_L:
        if (m == SND_80S) {
            noise(s, 0, 1.9f, 2200, 90, 1.0f, 0.0f);
            noise(s, 0.05f, 0.4f, 9000, 2000, 0.4f, 0.0f);
        } else {
            noise(s, 0, 2.4f, 3500, 60, 1.0f, 0.0f);
            tone(s, 0, 1.6f, 70, 25, 0.8f, 0.0f, W_SINE, 0.5f, 0, 0);
            noise(s, 0.12f, 0.8f, 8000, 1500, 0.35f, 0.0f);
        }
        break;
    case SFX_HIT:
        if (m == SND_80S) {
            tone(s, 0, 0.55f, 150, 70, 0.6f, 0.0f, W_SQ, 0.3f, 0, 0);
            noise(s, 0, 0.55f, 1800, 600, 0.5f, 0.0f);
        } else {
            tone(s, 0, 0.6f, 160, 60, 0.6f, 0.0f, W_SAW, 0.5f, 0.03f, 0.7f);
            noise(s, 0, 0.6f, 4000, 300, 0.6f, 0.0f);
        }
        break;
    case SFX_ENGINE:        /* one second, whole cycles: loops cleanly */
        if (m == SND_80S) {
            tone(s, 0, 1.0f, 110, 110, 0.30f, 0.30f, W_SQ, 0.35f, 0, 0);
            noise(s, 0, 1.0f, 1800, 1800, 0.12f, 0.12f);
        } else {
            tone(s, 0, 1.0f, 110, 110, 0.30f, 0.30f, W_SAW, 0.5f, 0, 0.92f);
            tone(s, 0, 1.0f, 111, 111, 0.30f, 0.30f, W_SAW, 0.5f, 0, 0.92f);
            noise(s, 0, 1.0f, 700, 700, 0.18f, 0.18f);
        }
        break;
    case SFX_STOMP:
        if (m == SND_80S) noise(s, 0, 0.35f, 400, 80, 0.8f, 0.0f);
        else {
            tone(s, 0, 0.45f, 75, 32, 0.9f, 0.0f, W_SINE, 0.5f, 0, 0);
            noise(s, 0, 0.3f, 900, 100, 0.5f, 0.0f);
            noise(s, 0.02f, 0.12f, 3000, 2000, 0.12f, 0.0f);   /* servo clank */
        }
        break;
    case SFX_WHOOSH:
        if (m == SND_80S) {
            noise(s, 0, 0.4f, 1500, 6000, 0.0f, 0.5f);
            noise(s, 0.4f, 0.45f, 6000, 900, 0.5f, 0.0f);
        } else {
            noise(s, 0, 0.45f, 600, 5000, 0.0f, 0.6f);
            noise(s, 0.45f, 0.5f, 5000, 400, 0.6f, 0.0f);
            tone(s, 0, 0.9f, 300, 140, 0.15f, 0.0f, W_SAW, 0.5f, 0, 0.9f);
        }
        break;
    case SFX_ALARM:
        for (int k = 0; k < 4; k++)
            tone(s, k * 0.15f, 0.14f, (k & 1) ? 660 : 880, (k & 1) ? 660 : 880, 0.3f, 0.3f,
                 m == SND_80S ? W_SQ : W_TRI, 0.5f, 0, 0.2f);
        break;
    case SFX_COIN:
        tone(s, 0, 0.08f, 988, 988, 0.4f, 0.4f, W_SQ, 0.5f, 0, 0.3f);
        tone(s, 0.08f, 0.25f, 1319, 1319, 0.4f, 0.0f, W_SQ, 0.5f, 0, 0.3f);
        break;
    case SFX_TICK:
        tone(s, 0, 0.05f, 1600, 1600, 0.3f, 0.0f, W_SQ, 0.5f, 0, 0.2f);
        break;
    case SFX_HUM:
        if (m == SND_80S) {
            tone(s, 0, 1.0f, 55, 55, 0.35f, 0.35f, W_SQ, 0.5f, 0, 0);
            tone(s, 0, 1.0f, 165, 165, 0.10f, 0.10f, W_SQ, 0.5f, 0, 0);
        } else {
            tone(s, 0, 1.0f, 55, 55, 0.45f, 0.45f, W_SINE, 0.5f, 0, 0);
            tone(s, 0, 1.0f, 110, 110, 0.15f, 0.15f, W_SAW, 0.5f, 0, 0.95f);
            tone(s, 0, 1.0f, 56, 56, 0.20f, 0.20f, W_SAW, 0.5f, 0, 0.97f);
        }
        break;
    case SFX_MUS_TITLE: render_title(s); break;
    case SFX_MUS_START: render_start(s); break;
    case SFX_MUS_CLEAR: render_clear(s); break;
    case SFX_MUS_OVER:  render_over(s);  break;
    }
}

static float length_of(int id)
{
    switch (id) {
    case SFX_LASER: return 0.3f;
    case SFX_ENEMY_FIRE: return 0.5f;
    case SFX_FB_DOWN: return 0.5f;
    case SFX_BOOM_S: return 1.4f;
    case SFX_BOOM_L: return 3.2f;
    case SFX_HIT: return 1.0f;
    case SFX_ENGINE: return 1.0f;
    case SFX_STOMP: return 0.8f;
    case SFX_WHOOSH: return 1.4f;
    case SFX_ALARM: return 0.7f;
    case SFX_COIN: return 0.5f;
    case SFX_TICK: return 0.08f;
    case SFX_HUM: return 1.0f;
    case SFX_MUS_TITLE: return 17.5f;
    case SFX_MUS_START: return 2.4f;
    case SFX_MUS_CLEAR: return 2.6f;
    case SFX_MUS_OVER: return 3.8f;
    }
    return 1.0f;
}

static int is_loop(int id) { return id == SFX_ENGINE || id == SFX_HUM; }

/* ---- sampled film sound effects ------------------------------------------- */

#define SMP_TAKES 12                /* (Chewie has 12 a call: 2026-12-15) */

static const struct { const char *name; float gain; } SMP_DEF[SMP_COUNT] = {
    [SMP_BIKE_GUN]      = { "bike_gun",      0.55f },
    [SMP_FALCON_GUN]    = { "falcon_gun",    0.55f },
    [SMP_ATST_GUN]      = { "atst_gun",      0.60f },
    [SMP_BIKE_FIRE]     = { "bike_fire",     0.45f },
    [SMP_TURRET_FIRE]   = { "turret_fire",   0.45f },
    [SMP_TIE_FIRE]      = { "tie_fire",      0.50f },
    [SMP_TURBOLASER]    = { "turbolaser",    0.60f },
    [SMP_DS_TURRET]     = { "ds_turret",     0.50f },
    [SMP_BIKE_ACCEL]    = { "bike_accel",    0.60f },
    [SMP_BIKE_ENG_INT]  = { "bike_eng_int",  0.50f },
    [SMP_BIKE_ENG_EXT]  = { "bike_eng_ext",  0.50f },
    [SMP_FALC_ENG_INT]  = { "falc_eng_int",  0.55f },
    [SMP_FALC_ENG_EXT]  = { "falc_eng_ext",  0.50f },
    [SMP_ATST_ENG_INT]  = { "atst_eng_int",  0.55f },
    [SMP_ATST_ENG_EXT]  = { "atst_eng_ext",  0.40f },
    [SMP_ATST_STEP_INT] = { "atst_step_int", 0.75f },
    [SMP_ATST_STEP_EXT] = { "atst_step_ext", 0.70f },
    [SMP_BIKE_FLYBY]    = { "bike_flyby",    0.40f },
    [SMP_BIKE_MULTI]    = { "bike_multi",    0.40f },
    [SMP_TREE_SWOOSH]   = { "tree_swoosh",   0.35f },
    [SMP_TIE_FLYBY]     = { "tie_flyby",     0.80f },
    [SMP_TIEI_FLYBY]    = { "tiei_flyby",    0.80f },
    [SMP_XW_FLYBY]      = { "xw_flyby",      0.70f },
    [SMP_TIE_EXPL]      = { "tie_expl",      0.50f },
    [SMP_BIKE_CRASH]    = { "bike_crash",    0.50f },
    [SMP_ATST_FALL]     = { "atst_fall",     0.60f },
    [SMP_FIGHTER_EXPL]  = { "fighter_expl",  0.50f },
    [SMP_TURRET_EXPL]   = { "turret_expl",   0.50f },
    [SMP_LARGE_EXPL]    = { "large_expl",    0.60f },
    [SMP_FLAK]          = { "flak",          0.40f },
    [SMP_SPARK_HIT]     = { "spark_hit",     0.55f },
    [SMP_REACTOR_HIT]   = { "reactor_hit",   0.70f },
    [SMP_REACTOR_EXPL]  = { "reactor_expl",  0.65f },
    [SMP_TORPEDO]       = { "torpedo",       0.80f },
    [SMP_TORP_PORT]     = { "torp_port",     0.90f },
    [SMP_BUNKER_EXPL]   = { "bunker_expl",   0.65f },
    [SMP_FALC_HIT]      = { "falc_hit",      0.85f },
    [SMP_GROUND_HIT]    = { "ground_hit",    0.80f },
    [SMP_ALARM]         = { "alarm",         0.50f },
    [SMP_WILHELM]       = { "wilhelm",       0.75f },
    [SMP_DS_EXPL]       = { "ds_expl",       0.70f },
    [SMP_FALC_FLYBY]    = { "falc_flyby",    0.90f },
    [SMP_HYPER_IN]      = { "hyper_in",      1.00f },
    [SMP_HYPER_OUT]     = { "hyper_out",     1.00f },
    [SMP_FLEET_ENG]     = { "fleet_eng",     1.00f },
    [SMP_TRANSMIT]      = { "transmit",      0.55f },
    [SMP_STORM_FIRE]    = { "storm_fire",    0.45f },
    [SMP_R2_TICK]       = { "r2_tick",       0.30f },
    [SMP_R2_BONUS]      = { "r2_bonus",      0.50f },
    [SMP_R2_MISS]       = { "r2_miss",       0.60f },
    [SMP_BRIEFING]      = { "briefing",      0.50f },
    [SMP_ACKBAR_DEFENSE] = { "ackbar_defense", 1.00f },
    [SMP_ACKBAR_ENDOR]  = { "ackbar_endor",  1.00f },
    [SMP_ACKBAR_SHIELD] = { "ackbar_shield", 1.00f },
    [SMP_ACKBAR_FORCE]  = { "ackbar_force",  1.00f },
    [SMP_ACKBAR_TRAP]   = { "ackbar_trap",   1.00f },
    [SMP_LUKE_GO]       = { "luke_go",       1.00f },
    [SMP_LUKE_GOT]      = { "luke_got",      1.00f },
    [SMP_LUKE_DO]       = { "luke_do",       1.00f },
    [SMP_LUKE_WAIT]     = { "luke_wait",     1.00f },
    [SMP_LEIA_JAM]      = { "leia_jam",      1.00f },
    [SMP_LEIA_HERE]     = { "leia_here",     1.00f },
    [SMP_LANDO_REPORT]  = { "lando_report",  1.00f },
    [SMP_LANDO_FIGHTERS] = { "lando_fighters", 1.00f },
    [SMP_LANDO_YEE]     = { "lando_yee",     1.00f },
    [SMP_LANDO_FEW]     = { "lando_few",     1.00f },
    [SMP_LANDO_NOTHING] = { "lando_nothing", 1.00f },
    [SMP_LANDO_LOCK]    = { "lando_lock",    1.00f },
    [SMP_LANDO_GEN]     = { "lando_gen",     1.00f },
    [SMP_LANDO_SHIELD]  = { "lando_shield",  1.00f },
    [SMP_NIEN_LAUGH]    = { "nien_laugh",    1.00f },
    [SMP_NIEN_TIGHT]    = { "nien_tight",    1.00f },
    [SMP_WEDGE_SIZE]    = { "wedge_size",    1.00f },
    /* Chewie and the Ewoks +5 dB (owner 2026-12-15: not heard over the AT-ST;
     * were 0.80) */
    [SMP_CHEWIE_ROAR]   = { "chewie_roar",   1.45f },
    [SMP_CHEWIE_GROWL]  = { "chewie_growl",  1.45f },
    [SMP_CHEWIE_MOAN]   = { "chewie_moan",   1.45f },
    [SMP_EWOK_CRY]      = { "ewok_cry",      1.45f },
    [SMP_EWOK_WHOOP]    = { "ewok_whoop",    1.45f },
    [SMP_EWOK_CHEER]    = { "ewok_cheer",    1.45f },
    [SMP_EWOK_HORN]     = { "ewok_horn",     1.45f },
    [SMP_EWOK_BATTLE]   = { "ewok_battle",   1.45f },
    [SMP_EWOK_LAUGH]    = { "ewok_laugh",    1.45f },
    [SMP_EWOK_SCREAM]   = { "ewok_scream",   1.45f },
    [SMP_WEDGE_SHOT]    = { "wedge_shot",    1.00f },
    [SMP_HIT_FALCON]    = { "hit_falcon",    1.00f },
    [SMP_HIT_BIKE]      = { "hit_bike",      1.00f },
    [SMP_HELLO]         = { "hello",         1.00f },
    [SMP_OBIWAN_REMEMBER] = { "obiwan_remember", 1.00f },
    [SMP_LUKE_FAMILY]   = { "luke_family",   1.00f },
    [SMP_VADER_FORCE]   = { "vader_force",   1.00f },
    [SMP_TYD_BAD]       = { "tyd_bad",       1.00f },
    [SMP_TYD_CONTROL]   = { "tyd_control",   1.00f },
    [SMP_TYD_CASUAL]    = { "tyd_casual",    1.00f },
    [SMP_TYD_SCENE]     = { "tyd_scene",     1.00f },
    [SMP_SHIELD_OFF]    = { "shield_off",    0.70f },
    [SMP_SHUTTLE_ENG]   = { "shuttle_eng",   0.60f },
    [SMP_SHUTTLE_FLYBY] = { "shuttle_flyby", 0.80f },
};

static vp_sound *smp[SMP_COUNT][SMP_TAKES];
static int       smp_n[SMP_COUNT];
static int       smp_last[SMP_COUNT];
static unsigned  smp_rng = 0x5EEDu;
static FILE     *sfx_rec_f = NULL;
static double    sfx_rec_t = 0.0;

void sfx_rec_open(const char *path)
{
    if (sfx_rec_f) fclose(sfx_rec_f);
    sfx_rec_f = fopen(path, "w");
    sfx_rec_t = 0.0;
}

void sfx_rec_set_time(double t) { sfx_rec_t = t; }

void sfx_rec_close(void)
{
    if (sfx_rec_f) { fclose(sfx_rec_f); sfx_rec_f = NULL; }
}

static void load_samples(vp_audio *a)
{
    int total = 0;
    for (int id = 0; id < SMP_COUNT; id++) {
        smp_n[id] = 0;
        smp_last[id] = -1;
        for (int k = 1; k <= SMP_TAKES; k++) {
            char rel[128], path[1024];
            snprintf(rel, sizeof rel, "sounds/sfx/%s_%d.ogg", SMP_DEF[id].name, k);
            vp_asset_path(rel, path, sizeof path);
            vp_sound *s = NULL;
            if (vp_sound_load(a, path, &s) != VP_OK || !s) break;
            smp[id][smp_n[id]++] = s;
        }
        total += smp_n[id];
    }
    fprintf(stderr, "rtj: %d film sound effects loaded\n", total);
}

/* a random take, not the same one twice in a row */
static vp_sound *smp_pick(int id, int *take_out)
{
    int n = smp_n[id];
    if (n <= 0) return NULL;
    smp_rng = smp_rng * 1664525u + 1013904223u;
    int k = (int)((smp_rng >> 8) % (unsigned)n);
    if (n > 1 && k == smp_last[id]) k = (k + 1) % n;
    smp_last[id] = k;
    if (take_out) *take_out = k + 1;
    return smp[id][k];
}

static float smp_jitter(void)
{
    smp_rng = smp_rng * 1664525u + 1013904223u;
    return 0.96f + 0.08f * (float)(smp_rng >> 8) / 16777216.0f;
}

void sfx_init(vp_audio *a)
{
    A = a;
    if (!a) return;
    for (int m = 0; m < 2; m++) {
        for (int id = 0; id < SFX_COUNT; id++) {
            sbuf s;
            s.mode = m;
            s.n = (int)(length_of(id) * RATE);
            s.b = calloc((size_t)s.n, sizeof(float));
            if (!s.b) continue;
            lfsr = 0x1ACE1u;
            wrng = 22222u + (unsigned)id;
            render_sfx(&s, id);
            if (m == SND_80S) post_80s(&s, 0.9f);
            else post_modern(&s, 0.9f, is_loop(id) ? 0.0f : (id >= SFX_MUS_TITLE ? 0.35f : 0.25f));
            if (vp_sound_from_samples(a, s.b, s.n, 1, RATE, &bank[m][id]) != VP_OK) bank[m][id] = NULL;
            free(s.b);
        }
    }
    load_samples(a);
}

void sfx_set_mode(int mode) { cur_mode = mode ? SND_MODERN : SND_80S; }
int  sfx_mode(void) { return cur_mode; }
void sfx_set_volume(float v) { master = v; }

void sfx_set_levels(int music, int effects)
{
    user_mus = (music < 0 ? 0 : music > 100 ? 100 : music) / 100.0f;
    user_fx  = (effects < 0 ? 0 : effects > 100 ? 100 : effects) / 100.0f;
}

vp_voice sfx_play(int id, float vol, float pitch)
{
    if (!A || id < 0 || id >= SFX_COUNT || !bank[cur_mode][id] || master <= 0) return 0;
    /* Keep synthesized SFX well-balanced below the iconic Star Wars music */
    return vp_sound_play(A, bank[cur_mode][id], vol * master * user_fx * 0.55f, pitch, 0);
}

vp_voice sfx_loop(int id, float vol, float pitch)
{
    if (!A || id < 0 || id >= SFX_COUNT || !bank[cur_mode][id]) return 0;
    return vp_sound_play(A, bank[cur_mode][id], vol * master * user_fx * 0.45f, pitch, 1);
}

static vp_voice mus_voice = 0;
static float    mus_vol = 0;        /* the playing track's volume, before ducking */
static float    mus_duck = 1.0f;    /* 1, or lower while a voice speaks */
static vp_voice voice_v = 0;        /* the last spoken line / creature call (ducks the music) */

static const char *const MUS_FILE[MUS_COUNT] = {
    "PMTH5.ogg", "PMTHB.ogg", "PMDAR.ogg", "PM4TH.ogg", "PMRRP.ogg",
    "PMREB.ogg", "PMDES.ogg", "PMEND.ogg", "PMBEN.ogg", "PMCNT.ogg",
    "PMSPD.ogg", "PMBRF.ogg", "PMSEL.ogg", "PMSFT.ogg", "PMTUN.ogg", "PMDSX.ogg", "PMEWK.ogg",
    "PMATR.ogg"
};

/* Per-track gain: every track's loud passages (95th percentile of 1 s RMS)
 * brought to about -20 dBFS, peaks well below full scale, so the music sits
 * under the effects and the cabinet's MUSIC VOLUME (SDK) still has room to
 * work (the old gains of up to 14x clipped). 80s/ POKEY recordings are around
 * -31 dB, modern/ ones -10..-27 dB. */
static const float MUS_GAIN_80S[MUS_COUNT] = {
    3.47f, 3.85f, 3.59f, 3.24f, 3.80f,
    4.52f, 4.03f, 3.24f, 4.22f, 4.79f,
    3.24f,      /* no 80s chase: main.c plays PM4TH then */
    3.59f, 3.47f,   /* no 80s briefing / select files: main.c plays the old tracks */
    3.85f,          /* no 80s space fight: main.c plays PMTHB then */
    3.80f, 3.24f, 4.79f,    /* no 80s tunnel / Death Star / Ewok files: the old tracks play */
    3.47f                   /* no 80s attract melody: main.c plays PMTH5 then */
};
static const float MUS_GAIN_MOD[MUS_COUNT] = {
    1.12f, 0.68f, 1.26f, 0.32f, 0.83f,
    0.85f, 1.40f, 1.02f, 0.85f, 2.21f,
    0.55f,      /* the chase cut (was 1.93 by a wrong measurement: 10 dB over the others) */
    1.46f, 1.46f,   /* briefing, difficulty select */
    0.63f,          /* space fight (-16.8 dB loud passages, 1.2 dB under the chase) */
    0.76f, 0.80f, 0.71f,    /* tunnel -20.0, Death Star -20.4, Ewoks -18.0 dB (as PMRRP/PMEND/PMCNT) */
    1.10f                   /* attract melody, -21.4 dB loud passages */
};

/* all music under the effects and voices (the per-track gains alone were too loud) */
#define MUS_LEVEL 1.20f   /* +3 dB (owner 2026-12-10: "die Musik kann insgesamt lauter"; was 0.85) */
#define MUS_DUCK  0.22f     /* the music while a voice speaks (about -13 dB; 0.32 = -10 dB till 2026-12-16, the owner: a bit more ducking) */
/* the film voices and creature calls (SMP_ACKBAR_DEFENSE..SMP_TYD_SCENE): the converter
 * brings every take to the same loudness (-14 dB, 90th percentile of 0.2 s RMS), so one
 * level sets them all; the music's loud passages lie about 18 dB under them, 28 ducked */
#define VOICE_LEVEL 1.00f   /* +1.9 dB (owner 2026-12-16: "etwas lauter"; 0.80 since 2026-12-06, 1.25 before) */

int sfx_music_playing(void) { return A && mus_voice && vp_voice_playing(A, mus_voice); }

void sfx_music_stop(float fade)
{
    if (A && mus_voice) vp_voice_stop(A, mus_voice, fade);
    mus_voice = 0;
}

void sfx_music_play(int track, float vol, int loop)
{
    if (!A || track < 0 || track >= MUS_COUNT || master <= 0.0f) return;
    /* the old track fades out under the new one; under the victory fanfare,
     * which fades in (PMEND starts 2.5 s into the piece), slowly: a crossfade
     * (owner, 2026-12-06) */
    sfx_music_stop(track == MUS_VICTORY ? 1.5f : 0.6f);
    char rel[128], path[1024];
    const char *dir = cur_mode == SND_MODERN ? "modern" : "80s";
    snprintf(rel, sizeof rel, "sounds/music/%s/%s", dir, MUS_FILE[track]);
    vp_asset_path(rel, path, sizeof path);
    float gain = cur_mode == SND_MODERN ? MUS_GAIN_MOD[track] : MUS_GAIN_80S[track];
    mus_vol = vol * master * user_mus * gain * MUS_LEVEL;
    mus_voice = vp_music_play(A, path, mus_vol * mus_duck, loop, 0.02f);
    if (!mus_voice) {
        fprintf(stderr, "rtj: music load failed (%s): %s\n", path, vp_last_error());
        int fb = track == MUS_VICTORY ? SFX_MUS_CLEAR :
                 track == MUS_OVER    ? SFX_MUS_OVER  :
                 track == MUS_DESCENT ? SFX_MUS_START : SFX_MUS_TITLE;
        mus_voice = sfx_play(fb, vol, 1.0f);
    }
}

void sfx_stop(vp_voice v, float fade)
{
    if (sfx_rec_f && v)
        fprintf(sfx_rec_f, "%.4f,loop_stop,%u,,0.0000,%.4f,0\n", sfx_rec_t, (unsigned)v, fade);
    if (A && v) vp_voice_stop(A, v, fade);
}
void sfx_pitch(vp_voice v, float pitch)
{
    if (sfx_rec_f && v)
        fprintf(sfx_rec_f, "%.4f,loop_pitch,%u,,0.0000,%.4f,0\n", sfx_rec_t, (unsigned)v, pitch);
    if (A && v) vp_voice_set_pitch(A, v, pitch);
}
void sfx_volume(vp_voice v, float vol)  { if (A && v) vp_voice_set_volume(A, v, vol * master * user_fx * 0.50f, 0.05f); }
void sfx_stop_all(float fade)
{
    if (sfx_rec_f)
        fprintf(sfx_rec_f, "%.4f,stop_all,0,,0.0000,%.4f,0\n", sfx_rec_t, fade);
    mus_voice = 0; if (A) vp_audio_stop_all(A, fade);
}

/* ---- sampled one-shots and view-following engine loops -------------------- */

vp_voice sfx_fx(int id, int fallback, float vol, float pitch)
{
    if (!A || master <= 0) return 0;
    if (cur_mode == SND_MODERN && id >= 0 && id < SMP_COUNT) {
        int take = 1;
        vp_sound *s = smp_pick(id, &take);
        if (s) {
            int voice = id >= SMP_ACKBAR_DEFENSE && id <= SMP_TYD_SCENE;
            float j = smp_jitter();
            float g = vol * master * user_fx * SMP_DEF[id].gain * (voice ? VOICE_LEVEL : 1.0f);
            vp_voice v = vp_sound_play(A, s, g, j, 0);
            if (sfx_rec_f && v)
                fprintf(sfx_rec_f, "%.4f,fx,%u,%s_%d.ogg,%.4f,%.4f,%d\n",
                        sfx_rec_t, (unsigned)v, SMP_DEF[id].name, take, g, j, voice);
            if (voice && v) voice_v = v;
            return v;
        }
    }
    return fallback >= 0 ? sfx_play(fallback, vol, pitch) : 0;
}

/* ---- spoken lines: one at a time, with a pause between them ------------- */

static vp_voice say_v = 0;
static float    say_quiet = 0;      /* seconds until the next line may start */

int sfx_say(int id, float vol, float chance, float gap)
{
    if (!A || cur_mode != SND_MODERN || id < 0 || id >= SMP_COUNT || smp_n[id] <= 0) return 0;
    if (say_quiet > 0 || (say_v && vp_voice_playing(A, say_v))) return 0;
    smp_rng = smp_rng * 1664525u + 1013904223u;
    if ((float)(smp_rng >> 8) / 16777216.0f >= chance) return 0;
    vp_voice v = sfx_fx(id, -1, vol, 1.0f);
    if (!v) return 0;
    say_v = v;
    say_quiet = gap;
    return 1;
}

void sfx_say_update(float dt)
{
    /* the pause counts only once the line has ended */
    if (say_v && A && vp_voice_playing(A, say_v)) return;
    if (say_quiet > 0) say_quiet -= dt;
}

void sfx_say_reset(void) { say_v = 0; say_quiet = 0; }

/* every frame: the music dips under a spoken line and comes back after it */
void sfx_duck_update(void)
{
    if (!A) return;
    float want = voice_v && vp_voice_playing(A, voice_v) ? MUS_DUCK : 1.0f;
    if (want == mus_duck) return;
    mus_duck = want;
    if (mus_voice) vp_voice_set_volume(A, mus_voice, mus_vol * mus_duck, want < 1.0f ? 0.12f : 0.6f);
}

static int vloop_want(const sfx_vloop *l, int exterior)
{
    if (cur_mode == SND_MODERN) {
        int id = exterior ? l->smp_ext : l->smp_int;
        if (id >= 0 && smp_n[id] > 0) return exterior ? 2 : 1;
    }
    return l->fallback >= 0 ? 3 : 0;
}

static void vloop_begin(sfx_vloop *l, int what, float pitch)
{
    l->cur = what;
    l->v = 0;
    if (!A || !what) return;
    if (what == 3) {
        l->v = sfx_loop(l->fallback, l->vol, l->fb_pitch * pitch);
        return;
    }
    int id = what == 2 ? l->smp_ext : l->smp_int;
    vp_sound *s = smp[id][0];
    /* fade in over ~0.15 s so a view switch crossfades instead of clicking */
    float g = l->vol * master * user_fx * SMP_DEF[id].gain;
    l->v = vp_sound_play(A, s, 0.0f, pitch, 1);
    if (l->v) {
        vp_voice_set_volume(A, l->v, g, 0.15f);
        if (sfx_rec_f)
            fprintf(sfx_rec_f, "%.4f,loop_start,%u,%s_1.ogg,%.4f,%.4f,0\n",
                    sfx_rec_t, (unsigned)l->v, SMP_DEF[id].name, g, pitch);
    }
}

void sfx_vloop_start(sfx_vloop *l, int smp_int, int smp_ext, int fallback, float vol, float fb_pitch)
{
    l->smp_int = smp_int;
    l->smp_ext = smp_ext;
    l->fallback = fallback;
    l->vol = vol;
    l->fb_pitch = fb_pitch;
    l->cur = 0;
    l->v = 0;
}

void sfx_vloop_update(sfx_vloop *l, int exterior, float pitch)
{
    int want = vloop_want(l, exterior);
    if (want != l->cur || (want && A && !vp_voice_playing(A, l->v))) {
        if (l->v) sfx_stop(l->v, 0.15f);
        vloop_begin(l, want, pitch);
        return;
    }
    if (l->cur == 3) sfx_pitch(l->v, l->fb_pitch * pitch);
    else if (l->cur) sfx_pitch(l->v, pitch);
}

void sfx_vloop_stop(sfx_vloop *l, float fade)
{
    sfx_stop(l->v, fade);
    l->v = 0;
    l->cur = 0;
}

const char *sfx_smp_name(int smp) { return smp >= 0 && smp < SMP_COUNT ? SMP_DEF[smp].name : ""; }
const char *sfx_music_name(int track) { return track >= 0 && track < MUS_COUNT ? MUS_FILE[track] : ""; }
