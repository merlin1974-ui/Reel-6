/* SPDX-License-Identifier: MPL-2.0 */
/* The player's loops and the keys (loops.h). Part of amb.c's unit, before its mix; it has a random generator of its
 * own, so the eight pieces play exactly as they did. */

const char *const EN_INST_NAME[IN_N] = {"Rhodes", "Voices", "Bell", "Bass", "Organ", "Piano", "Pluck", "Thump", "Hats",
                                       "Kalimba", "Bowl", "Flute", "Strings", "Chimes", "Birds", "Wind", "Water",
                                       "User 1", "User 2", "User 3", "User 4", "User 5", "User 6", "User 7", "User 8",
                                       "Vinyl", "Hiss", "Velvet", "Halo", "Shimmer", "Drone", "Sub"};
const lp_info_t EN_LP_INFO[LP_NPAR] = {{0, 100}, {0, IN_N - 1}, {1, LP_LEN_MAX}, {-3, 3}, {0, 100}, {0, 4},
                                       {-50, 50}, {0, 100}, {0, 100}, {0, 1}, {0, 3}, {0, 100},
                                       {0, 100}, {0, 100}, {0, 100}, {0, 100},
                                       {0, 100}, {0, 100}, {0, LS_N - 1}, {0, LD_N - 1}};
/* attack, decay, sustain, release as each instrument comes; Decay and Sustain make it a struck or a held one */
const int8_t EN_INST_ENV[IN_N][4] = {{57, 73, 80, 63}, {67, 73, 90, 66}, {5, 77, 0, 79}, {27, 67, 85, 49}, {21, 50, 100, 36},
                                     {8, 80, 0, 51}, {0, 67, 0, 49}, {0, 45, 0, 50}, {0, 20, 0, 27},
                                     {0, 70, 0, 60}, {30, 95, 0, 95}, {44, 60, 90, 45}, {65, 70, 90, 65},
                                     {0, 60, 100, 82}, {0, 60, 100, 55}, {76, 60, 100, 78}, {40, 60, 100, 66},
                                     [IN_VINYL] = {20, 60, 100, 40}, {45, 60, 100, 55}, {68, 70, 90, 70}, {73, 70, 95, 75},
                                     {74, 70, 100, 82}, {80, 70, 100, 80}, {25, 60, 95, 45}};   /* (a User sound's: its own) */
const lp_info_t EN_US_INFO[US_NPAR] = {{0, UW_N - 1}, {0, UW_N - 1}, {-24, 24}, {0, 100}, {0, 100}, {0, 100},
                                       {0, 100}, {0, 100}, {0, 100}, {0, 100}, {-50, 50}, {0, 100}};
static const uint16_t SNAP_T[4] = {1, LP_TPQ / 4, LP_TPQ / 2, LP_TPQ};

/* an envelope time: a knob's 0..100 over a wide range, even to the ear. 2 ms..10 s, 20 ms..20 s, 10 ms..20 s */
static float env_secs(int p, int v)
{
    return p == LP_ATT ? 0.002f * fm_expf((float)v * 0.08517f)
                       : p == LP_DEC ? 0.02f * fm_expf((float)v * 0.06908f) : 0.01f * fm_expf((float)v * 0.07601f);
}

static float lfo_hz(int v) { return 0.02f * fm_expf((float)v * 0.069078f); }      /* 0.02..20 Hz */

void en_lp_text(int p, int v, char *b)
{
    static const char *const SHAPE[LS_N] = {"Sine", "Tri", "Square", "Saw", "Random"};
    static const char *const DEST[LD_N] = {"Pitch", "Filter", "Level", "Pan"};
    static const char *const SNAP[4] = {"Off", "1/16", "1/8", "1/4"};
    const char *s = 0;
    if (p == LP_SOUND)
        s = EN_INST_NAME[(unsigned)v < IN_N ? v : 0];
    else if (p == LP_FOLLOW)
        s = v ? "Follow" : "Fixed";
    else if (p == LP_SNAP)
        s = SNAP[v & 3];
    else if (p == LP_LSHAPE)
        s = SHAPE[(unsigned)v < LS_N ? v : 0];
    else if (p == LP_LDEST)
        s = DEST[(unsigned)v < LD_N ? v : 0];
    else if (p == LP_PAN && !v)
        s = "Mid";
    if (s) {
        while ((*b++ = *s++))
            ;
        return;
    }
    if (p == LP_SPEED) {                          /* 0.500x */
        *b++ = (char)('0' + v / 1000);
        *b++ = '.';
        *b++ = (char)('0' + v / 100 % 10);
        *b++ = (char)('0' + v / 10 % 10);
        *b++ = (char)('0' + v % 10);
        *b++ = 'x';
        *b = 0;
        return;
    }
    if (p == LP_LRATE) {                          /* 0.32Hz, 5.0Hz, 12Hz */
        int c = (int)(lfo_hz(v) * 100.0f + 0.5f);
        if (c >= 1000) {
            b = itoa_s((c + 50) / 100, b);
        } else {
            c = c >= 100 ? (c + 5) / 10 * 10 : c;
            b = itoa_s(c / 100, b);
            *b++ = '.';
            *b++ = (char)('0' + c / 10 % 10);
            if (c < 100)
                *b++ = (char)('0' + c % 10);
        }
        *b++ = 'H';
        *b++ = 'z';
        *b = 0;
        return;
    }
    if (p == LP_ATT || p == LP_DEC || p == LP_REL) {     /* 35ms, 1.2s, 12s */
        int ms = (int)(env_secs(p, v) * 1000.0f + 0.5f);
        if (ms >= 10000) {
            b = itoa_s((ms + 500) / 1000, b);
        } else if (ms >= 1000) {
            ms = (ms + 50) / 100;
            b = itoa_s(ms / 10, b);
            *b++ = '.';
            *b++ = (char)('0' + ms % 10);
        } else {
            b = itoa_s(ms, b);
            *b++ = 'm';
        }
        *b++ = 's';
        *b = 0;
        return;
    }
    if (p == LP_PAN) {
        *b++ = v < 0 ? 'L' : 'R';
        v = v < 0 ? -v : v;
    } else if (p == LP_OCT && v > 0) {
        *b++ = '+';
    }
    *itoa_s(v, b) = 0;
}

void en_us_text(int p, int v, char *b)
{
    static const char *const W[UW_N] = {"Sine", "Tri", "Saw", "Square", "Pulse"};
    if (p == US_W1 || p == US_W2) {
        const char *s = W[(unsigned)v < UW_N ? v : 0];
        while ((*b++ = *s++))
            ;
        return;
    }
    if ((p == US_TUNE || p == US_SWEEP) && v > 0)
        *b++ = '+';
    *itoa_s(v, b) = 0;
}

/* ---- state */
volatile uint8_t en_lp_on, en_lp_recording, en_lp_active, en_lp_full;
volatile uint32_t en_lp_edits;
volatile uint16_t en_lp_pos[LP_N];
volatile float en_lp_glow[LP_N];
volatile int8_t en_lp_undo_l = -1;
volatile uint32_t en_lfo_cyc[LP_N];
volatile float en_lfo_ph[LP_N];

static lp_t lp[LP_N];
static int8_t live_par[LP_NPAR] = {70, IN_RHODES, 16, 0, 40, 3, 0, 60, 0, 1, 0, 40, 57, 73, 80, 63};
static uint16_t lp_pos[LP_N];
static uint16_t lp_acc[LP_N];                   /* thousandths of a tick towards the next */
static int lp_sub = LP_TPQ / 24;                /* ticks of this clock pulse run already */
static int8_t lp_var[LP_N][LP_EV];              /* Evolve's turns, over the notes and never in them: steps, or VAR_REST */
#define VAR_REST 127
static uint8_t lp_fresh[LP_EV];                 /* just recorded a little ahead of the tape: not to sound twice */
static int lp_sel = LP_LIVE, lp_fresh_l = -1;
static uint32_t lp_now;                         /* ticks since the start */
static lp_ev_t undo_ev[LP_EV];
static uint8_t undo_n;
static const lp_t *volatile lp_src;
static volatile uint32_t lp_loads, lp_loaded;
static struct {
    uint8_t key, idx, on;
    uint32_t t;
} lp_take[10];                                  /* notes being recorded and still held */

static uint32_t lrng = 0x6D2B79F5u;
static float lrand(void)
{
    lrng ^= lrng << 13;
    lrng ^= lrng >> 17;
    lrng ^= lrng << 5;
    return (float)(lrng >> 8) * (1.0f / 16777216.0f);
}
static int lrandi(int n) { return (int)(lrand() * (float)n); }

const lp_t *en_lp(int l) { return &lp[(unsigned)l < LP_N ? l : 0]; }

/* ---- the notes on the scale */
static int fdiv(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
static int sdeg(void) { return deg > nsteps / 2 ? deg - nsteps : deg; }   /* the chord's degree, the near way round */
static int step_note(int s)                     /* scale step s, 0 the root at MIDI 0..11 */
{
    int o = fdiv(s, nsteps);
    return par[P_ROOT] + 12 * o + steps[s - o * nsteps];
}
static int note_step(int n)                     /* the scale step nearest note n */
{
    int rel = n - par[P_ROOT], o = fdiv(rel, 12), pc = rel - 12 * o, i, best = 0, bd = 99;
    for (i = 0; i <= nsteps; i++) {             /* (nsteps: the root above) */
        int d = pc - (i < nsteps ? steps[i] : 12);
        d = d < 0 ? -d : d;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return o * nsteps + best;
}
static void ev_place(lp_ev_t *e, int s)         /* step s (absolute) kept from the chord's degree */
{
    int o;
    s -= sdeg();
    o = fdiv(s, nsteps);
    e->oct = (int8_t)o;
    e->step = (uint8_t)(s - o * nsteps);
}
static int ev_note(const lp_ev_t *e, int follow, int var)
{
    int st = e->step < nsteps ? e->step : nsteps - 1;
    if (follow)
        return step_note(e->oct * nsteps + st + sdeg() + var);
    return var ? step_note(note_step(e->note) + var) : e->note;
}

/* ------------------------------------------------------------- voices --- */
/* Ten, shared by the loops and the keys. All have the same envelope, the loop's own: attack (a line), decay to the
 * sustain level and release (each by 60 dB in its time). High notes of the bell, piano and pluck decay sooner. */
#define NVOX 10
typedef struct {
    float p0, p1, inc, minc, e, arate, dec, sus, rel, idx, idec, ic[4], c1[4], c2[4], amp, ll, lr, m[4];
    float gl, gr, gs, f1, f2;                   /* with an LFO: the gains as they stand (gl < 0: not yet), its low-pass */
    int32_t t1, t2;                             /* the nature sounds' own clocks */
    int32_t left;                               /* a loop's note: ticks to go */
    uint8_t on, inst, src, key, live, note, sung, stage;    /* stage: 0 attack, 1 decay and sustain, 2 let go */
} vox_t;
static vox_t vox[NVOX];
static float lp_dcl, lp_dcr;                    /* what a stolen voice leaves behind, let down gently */

static const int8_t *vpar(int src) { return src < LP_N ? lp[src].par : live_par; }
static uint32_t vchan(int src) { return src < LP_N ? 10u + (uint32_t)src : 3u; }   /* MIDI out: loops 11..16, keys 4 */

#include "sounds.inc"

static void vox_off(vox_t *v)                   /* let go */
{
    if (!v->on)
        return;
    if (v->sung) {
        v->sung = 0;
        midi(0x80u | vchan(v->src), v->note, 0);
    }
    v->live = 0;
    v->left = 0;
    v->stage = 2;
}


static void vox_on(int src, int n, int vel, int live, int32_t left)
{
    const int8_t *p = vpar(src);
    const float tone = (float)p[LP_TONE] * 0.01f, fv = (float)vel * (1.0f / 127.0f);
    float f, best = 1e9f, track = 1.0f;
    int i, b = 0, key = n;
    vox_t *v;
    for (i = 0; i < NVOX; i++) {                /* a free voice, else the faintest; a held key's goes last */
        float a = !vox[i].on ? -1.0f : vox[i].e * vox[i].amp + (vox[i].live ? 4.0f : 0.0f) +
                                       (vox[i].stage < 2 && vox[i].sus > 0.05f ? 1.0f : 0.0f);
        if (a < best) {
            best = a;
            b = i;
        }
    }
    v = &vox[b];
    if (v->on) {
        lp_dcl += v->ll;
        lp_dcr += v->lr;
        if (v->sung)
            midi(0x80u | vchan(v->src), v->note, 0);
    }
    for (i = 0; i < 4; i++)
        v->ic[i] = 0.0f;
    v->inst = (uint8_t)p[LP_SOUND];
    v->src = (uint8_t)src;
    v->key = (uint8_t)key;
    v->live = (uint8_t)live;
    v->left = left;
    n += 12 * p[LP_OCT];
    if (v->inst == IN_THUMP) {
        while (n > 50)
            n -= 12;
        while (n < 24)
            n += 12;
    }
    while (v->inst == IN_SUB && n > 47)          /* 33..123 Hz, whatever is played */
        n -= 12;
    while (n > 103)
        n -= 12;
    while (n < 24)
        n += 12;
    f = mtof((float)n) * (1.0f / EN_SR);
    v->note = (uint8_t)n;
    v->p0 = v->p1 = 0.0f;
    v->inc = v->minc = f;
    v->amp = 0.2f + 0.8f * fv * fv;
    v->e = 0.0f;
    v->stage = 0;
    v->idx = 0.0f;
    v->idec = 1.0f;
    switch (v->inst) {
    case IN_VOICES: {
        float vw = tone * 2.999f;
        int a = (int)vw;
        vw -= (float)a;
        svf_coefs(v->c1, VOWEL[a][0] + (VOWEL[a + 1][0] - VOWEL[a][0]) * vw, 0.45f);
        svf_coefs(v->c2, VOWEL[a][1] + (VOWEL[a + 1][1] - VOWEL[a][1]) * vw, 0.3f);
        break;
    }
    case IN_BELL: {
        int ri = (int)(tone * 4.99f);
        v->minc = f * RATIO[ri > 4 ? 4 : ri];
        track = fm_clampf(1.0f - (float)(n - 60) * 0.015f, 0.4f, 1.3f);
        v->idx = (0.15f + 6.5f * tone * tone) * (0.6f + 0.4f * fv) * (1.0f / FM_TWO_PI);
        v->idec = secs_dec(0.35f + 2.6f * tone);
        break;
    }
    case IN_PIANO:                              /* soft: a felted hammer, the overtones gone first */
        track = fm_clampf(1.0f - (float)(n - 48) * 0.013f, 0.25f, 1.2f);
        v->idx = (0.25f + 2.4f * tone) * (0.4f + 0.6f * fv) * (1.0f / FM_TWO_PI);
        v->idec = secs_dec(1.4f);
        break;
    case IN_PLUCK:
        track = fm_clampf(1.0f - (float)(n - 48) * 0.01f, 0.3f, 1.2f);
        v->idx = fm_clampf(f * FM_TWO_PI * (3.0f + 14.0f * tone) * (0.5f + 0.5f * fv), 0.01f, 0.75f);   /* its low-pass */
        v->idec = secs_dec(1.9f);
        break;
    case IN_THUMP:
        v->minc = f;
        v->inc = f * (1.6f + 1.8f * tone);
        break;
    case IN_HATS:
        v->idx = fm_clampf(0.5f + 0.7f * tone, 0.5f, 1.2f);
        for (i = 0; i < 4; i++)
            v->m[i] = 0.0f;
        break;
    default:
        if (v->inst > IN_HATS)
            snd_start(v, f, tone, fv);
        break;
    }
    v->arate = 1.0f / (env_secs(LP_ATT, p[LP_ATT]) * EN_SR);
    v->dec = secs_dec(env_secs(LP_DEC, p[LP_DEC]) * track);
    v->sus = (float)p[LP_SUS] * 0.01f;
    v->rel = secs_dec(env_secs(LP_REL, p[LP_REL]));
    v->gl = -1.0f;
    v->f1 = v->f2 = 0.0f;
    v->on = 1;
    v->sung = 1;
    if (src < LP_N)
        en_lp_glow[src] = 1.0f;
    midi(0x90u | vchan(src), v->note, (uint32_t)vel);
}

static const float IN_GAIN[IN_N] = {0.42f, 0.45f, 0.5f, 0.42f, 0.26f, 0.5f, 0.42f, 1.0f, 0.3f,
                                    0.5f, 0.36f, 0.4f, 0.36f, 0.34f, 0.6f, 0.9f, 0.7f,
                                    0.4f, 0.4f, 0.4f, 0.4f, 0.4f, 0.4f, 0.4f, 0.4f,
                                    0.7f, 0.4f, 0.42f, 0.36f, 0.27f, 0.45f, 0.5f};

static void vox_osc(vox_t *v, uint32_t n, float tone)     /* the instrument alone, into vbuf */
{
    float p0 = v->p0, p1 = v->p1, idx = v->idx;
    const float inc = v->inc, idec = v->idec;
    uint32_t j;
    if (v->inst > IN_HATS) {
        snd_osc(v, n, tone);
        return;
    }
    switch (v->inst) {
    case IN_RHODES: {                           /* AMB-1's pad: the overtones bloom as it swells */
        const float ix = 0.03f + 0.22f * tone * (0.35f + 0.65f * v->e);
        for (j = 0; j < n; j++) {
            vbuf[j] = (sine(p0 + sine(p0) * ix + 1.0f) + 0.12f * sine(2.0f * p0)) * 1.2f;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
        }
        break;
    }
    case IN_VOICES: {
        float s0 = v->ic[0], s1 = v->ic[1], s2 = v->ic[2], s3 = v->ic[3];
        for (j = 0; j < n; j++) {
            float x = (p0 < 0.5f ? 4.0f * p0 - 1.0f : 3.0f - 4.0f * p0) * 1.4f + 0.45f * blep_saw(p0, inc) + 0.6f * sine(p0);
            float v1, v2, v3, b1, l1;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
            v3 = x - s1;
            v1 = v->c1[0] * s0 + v->c1[1] * v3;
            v2 = s1 + v->c1[1] * s0 + v->c1[2] * v3;
            s0 = 2.0f * v1 - s0;
            s1 = 2.0f * v2 - s1;
            b1 = v1 * v->c1[3];
            l1 = v2;
            v3 = x - s3;
            v1 = v->c2[0] * s2 + v->c2[1] * v3;
            v2 = s3 + v->c2[1] * s2 + v->c2[2] * v3;
            s2 = 2.0f * v1 - s2;
            s3 = 2.0f * v2 - s3;
            vbuf[j] = b1 + 0.5f * v1 * v->c2[3] + 0.45f * l1;
        }
        v->ic[0] = fm_flush(s0);
        v->ic[1] = fm_flush(s1);
        v->ic[2] = fm_flush(s2);
        v->ic[3] = fm_flush(s3);
        break;
    }
    case IN_BASS: {                             /* a sine, its sub-octave (two turns), some edge */
        const float h = 0.05f + 0.35f * tone;
        for (j = 0; j < n; j++) {
            vbuf[j] = sine(p0) * 0.75f + sine(p0 * 0.5f + 0.25f) * 0.45f + sine(p0 * 2.0f) * h;
            if ((p0 += inc) >= 2.0f)
                p0 -= 2.0f;
        }
        break;
    }
    case IN_ORGAN: {                            /* four drawbars */
        const float a3 = 0.6f * tone, a4 = 0.45f * tone * tone;
        for (j = 0; j < n; j++) {
            vbuf[j] = sine(p0) + 0.55f * sine(p0 * 2.0f) + a3 * sine(p0 * 3.0f) + a4 * sine(p0 * 4.0f);
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
        }
        break;
    }
    case IN_PLUCK: {                            /* a saw, its low-pass closing: idx the coefficient */
        float s0 = v->ic[0], s1 = v->ic[1];
        for (j = 0; j < n; j++) {
            s0 += idx * (blep_saw(p0, inc) - s0);
            s1 += idx * (s0 - s1);
            vbuf[j] = s1 * 1.5f;
            idx = idx * idec + 1e-6f;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
        }
        v->ic[0] = fm_flush(s0);
        v->ic[1] = fm_flush(s1);
        break;
    }
    case IN_THUMP: {
        float i = inc;
        for (j = 0; j < n; j++) {
            vbuf[j] = sine(p0);
            if ((p0 += i) >= 1.0f)
                p0 -= 1.0f;
            i += (v->minc - i) * 0.0012f;
        }
        v->inc = i;
        break;
    }
    case IN_HATS: {
        float x1 = v->ic[0], x2 = v->ic[1];
        int k;
        for (j = 0; j < n; j++) {
            float in = 0.0f, hp;
            for (k = 0; k < 4; k++) {
                if ((v->m[k] += HAT_INC[k]) >= 1.0f)
                    v->m[k] -= 1.0f;
                in += v->m[k] < 0.5f ? 0.125f : -0.125f;
            }
            lrng = lrng * 1664525u + 1013904223u;
            in += 0.6f * (float)(int32_t)lrng * (1.0f / 2147483648.0f);
            hp = in - x2 - 0.8f * x1;
            x1 += idx * hp;
            x2 += idx * x1;
            vbuf[j] = hp;
        }
        if (!lrng)
            lrng = 1u;
        v->ic[0] = fm_flush(x1);
        v->ic[1] = fm_flush(x2);
        break;
    }
    default:                                    /* two-operator FM: the bell, the piano */
        for (j = 0; j < n; j++) {
            vbuf[j] = sine(p0 + sine(p1) * idx + 4.0f);
            idx *= idec;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
            if ((p1 += v->minc) >= 1.0f)
                p1 -= 1.0f;
        }
        break;
    }
    v->p0 = p0;
    v->p1 = p1;
    v->idx = fm_flush(idx);
}

/* the loops' LFOs: one a loop, always turning */
float en_lfo(int shape, uint32_t cyc, float ph)
{
    switch (shape) {
    case LS_TRI: return ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    case LS_SAW: return 1.0f - 2.0f * ph;
    case LS_RANDOM:                             /* a new value each turn */
        cyc = (cyc ^ cyc >> 15) * 0x2C1B3C6Du + 0x9E3779B9u;
        cyc = (cyc ^ cyc >> 12) * 0x297A2D39u;
        return (float)((cyc ^ cyc >> 15) & 0xFFFFu) * (2.0f / 65535.0f) - 1.0f;
    default: return fm_sinf(FM_TWO_PI * ph);
    }
}

/* one voice, n samples from o on; y: its loop's LFO now (at depth 0 it isn't asked) */
static void vox_part(vox_t *v, uint32_t o, uint32_t n, int depth, float y)
{
    const int8_t *p = vpar(v->src);
    const float d = (float)depth * 0.01f;
    const int dest = depth ? p[LP_LDEST] : -1;
    float g = (float)(p[LP_LEVEL] * p[LP_LEVEL]) * 0.0001f * v->amp * IN_GAIN[v->inst];
    float pan = (float)p[LP_PAN] * 0.02f, gl, gr, gs, tl, tr, ts, il = 0.0f, ir = 0.0f, is = 0.0f, e = v->e, x = 0.0f;
    uint32_t j;
    if (dest == LD_PITCH) {                     /* up to an octave each way, the first half fine */
        const float f = fm_exp2f(d * d * y), inc = v->inc, minc = v->minc;
        v->inc *= f;
        v->minc *= f;
        v_bend = f;
        vox_osc(v, n, (float)p[LP_TONE] * 0.01f);
        v_bend = 1.0f;
        v->inc = v->inst == IN_THUMP ? v->inc / f : inc;
        v->minc = minc;
    } else {
        vox_osc(v, n, (float)p[LP_TONE] * 0.01f);
    }
    if (dest == LD_FILTER) {                    /* a low-pass, open at the top of the turn, closing up to six octaves */
        const float c = 1.0f - fm_expf(-FM_TWO_PI / EN_SR * 10000.0f * fm_exp2f(-3.0f * d * (1.0f - y)));
        float a = v->f1, b = v->f2;
        for (j = 0; j < n; j++) {
            a += c * (vbuf[j] - a);
            b += c * (a - b);
            vbuf[j] = b;
        }
        v->f1 = fm_flush(a);
        v->f2 = fm_flush(b);
    }
    if (dest == LD_LEVEL)
        g *= 1.0f - 0.5f * d * (1.0f - y);
    if (dest == LD_PAN)
        pan = fm_clampf(pan + d * y, -1.0f, 1.0f);
    pan = (pan + 1.0f) * (FM_PI / 4.0f);
    tl = gl = fm_cosf(pan) * 1.4142f * g;
    tr = gr = fm_sinf(pan) * 1.4142f * g;
    ts = gs = (float)p[LP_SPACE] * 0.012f * g;
    if (depth && v->gl >= 0.0f) {               /* gliding from where they stood: no steps, a square's edge no click */
        const float r = 1.0f / (float)n;
        il = (tl - v->gl) * r;
        ir = (tr - v->gr) * r;
        is = (ts - v->gs) * r;
        gl = v->gl;
        gr = v->gr;
        gs = v->gs;
    }
    for (j = 0; j < n; j++) {
        if (v->stage == 1) {
            e = v->sus + (e - v->sus) * v->dec;
        } else if (v->stage == 2) {
            e *= v->rel;
        } else if ((e += v->arate) >= 1.0f) {
            e = 1.0f;
            v->stage = 1;
        }
        x = vbuf[j] * e;
        gl += il;
        gr += ir;
        gs += is;
        mixl[o + j] += x * gl;
        mixr[o + j] += x * gr;
        rsend[o + j] += x * gs;
        esend[o + j] += x * gs * 0.8f;
    }
    v->gl = tl;
    v->gr = tr;
    v->gs = ts;
    v->ll = x * tl;
    v->lr = x * tr;
    v->e = e;
}

#define LFO_SEG 64u                             /* an LFO moves a sound every 1.5 ms */
static void lp_render(uint32_t n)
{
    int i, act = 0;
    uint32_t j;
    float hz[LP_N];
    for (i = 0; i < LP_N; i++) {
        en_lp_glow[i] *= 0.97f;
        hz[i] = lfo_hz(lp[i].par[LP_LRATE]) * (1.0f / EN_SR);
    }
    for (i = 0; i < NVOX; i++) {
        vox_t *v = &vox[i];
        int depth;
        if (!v->on)
            continue;
        act++;
        depth = v->src < LP_N ? lp[v->src].par[LP_LDEPTH] : 0;
        if (!depth && IS_USER(v->inst)) {     /* its filter's sweep, in steps as fine */
            for (j = 0; j < n; j += LFO_SEG)
                vox_part(v, j, n - j < LFO_SEG ? n - j : LFO_SEG, 0, 0.0f);
        } else if (!depth) {
            vox_part(v, 0, n, 0, 0.0f);
        } else {
            const int l = v->src;
            for (j = 0; j < n; j += LFO_SEG) {
                const uint32_t m = n - j < LFO_SEG ? n - j : LFO_SEG;
                const float ph = en_lfo_ph[l] + hz[l] * (float)(j + m);
                const uint32_t w = (uint32_t)ph;
                vox_part(v, j, m, depth, en_lfo(lp[l].par[LP_LSHAPE], en_lfo_cyc[l] + w, ph - (float)w));
            }
        }
        if (v->stage && v->e < 0.0006f) {
            vox_off(v);
            v->on = 0;
        }
    }
    if (lp_dcl > 1e-5f || lp_dcl < -1e-5f || lp_dcr > 1e-5f || lp_dcr < -1e-5f) {
        for (j = 0; j < n; j++) {
            mixl[j] += lp_dcl;
            mixr[j] += lp_dcr;
            lp_dcl *= 0.99f;
            lp_dcr *= 0.99f;
        }
    } else {
        lp_dcl = lp_dcr = 0.0f;
    }
    for (i = 0; i < LP_N; i++) {
        const float ph = en_lfo_ph[i] + hz[i] * (float)n;
        const uint32_t w = (uint32_t)ph;
        en_lfo_cyc[i] += w;
        en_lfo_ph[i] = ph - (float)w;
    }
    en_lp_active = (uint8_t)act;
}

/* -------------------------------------------------------------- loops --- */
static void lp_home(int l)                      /* Evolve's turns undone */
{
    int i;
    for (i = 0; i < LP_EV; i++)
        lp_var[l][i] = 0;
}

static void lp_edited(int l)
{
    lp_home(l);
    en_lp_edits++;
}

static void lp_pass(int l)                      /* the end of a pass: with Evolve, a note turns, rests or comes home */
{
    int ev = lp[l].par[LP_EVOLVE], k, i;
    if (!ev || !lp[l].n)
        return;
    for (k = 0; k < 1 + ev / 40; k++) {
        if (lrand() * 100.0f >= (float)ev)
            continue;
        i = lrandi(lp[l].n);
        if (lp_var[l][i]) {
            lp_var[l][i] = 0;
        } else {
            float r = lrand();
            lp_var[l][i] = (int8_t)(r < 0.25f ? VAR_REST : r < 0.4f ? nsteps : r < 0.7f ? 1 + lrandi(2) : -1 - lrandi(2));
        }
    }
}

/* n ticks go by (at most a clock pulse's, less than a beat): notes over, the loops along, what lies on the way sounds */
static void lp_run(int n)
{
    int i, l;
    if (n <= 0)
        return;
    lp_now += (uint32_t)n;
    for (i = 0; i < NVOX; i++)
        if (vox[i].on && vox[i].left > 0 && (vox[i].left -= n) <= 0)
            vox_off(&vox[i]);
    if (!en_lp_on)
        return;
    for (l = 0; l < LP_N; l++) {
        const int len = lp[l].par[LP_LEN] * LP_TPQ, sp = lp[l].speed, a = lp_acc[l] + n * sp, m = a / 1000;
        int p = lp_pos[l];
        lp_acc[l] = (uint16_t)(a - m * 1000);
        if (!m)
            continue;
        if (p >= len)                           /* (Length was turned down) */
            p = 0;
        for (i = 0; i < lp[l].n; i++) {
            const lp_ev_t *e = &lp[l].ev[i];
            int k, d = e->t - p, var = lp[l].par[LP_EVOLVE] ? lp_var[l][i] : 0;
            if (e->t >= len || (d < 0 ? d + len : d) >= m)
                continue;
            if (l == lp_fresh_l && lp_fresh[i]) {
                lp_fresh[i] = 0;
                continue;
            }
            if (var == VAR_REST)
                continue;
            k = ev_note(e, lp[l].par[LP_FOLLOW], var);
            vox_on(l, k < 0 ? 0 : k > 127 ? 127 : k, e->vel, 0, e->len * 1000 / (sp ? sp : 1) + 1);
        }
        p += m;
        en_lp_pos[l] = (uint16_t)((p - 1) % len);
        if (p >= len) {
            p -= len;
            lp_pass(l);
        }
        lp_pos[l] = (uint16_t)p;
    }
}

#define SUB (LP_TPQ / 24)
static void lp_pulse(void)                      /* a MIDI clock pulse, ours or another's: the rest of the last, the first of this */
{
    lp_run(SUB - lp_sub);
    lp_run(1);
    lp_sub = 1;
}

static void lp_between(float frac)              /* our own clock, that far from one pulse to the next */
{
    int t = 1 + (int)(frac * (float)SUB);
    t = t > SUB ? SUB : t;
    if (t > lp_sub) {
        lp_run(t - lp_sub);
        lp_sub = t;
    }
}

static void lp_let_go(void)                     /* every loop's note let go (the keys' stay) */
{
    int i;
    for (i = 0; i < NVOX; i++)
        if (vox[i].on && !vox[i].live)
            vox_off(&vox[i]);
}

static void lp_restart(void)
{
    int l;
    for (l = 0; l < LP_N; l++)
        lp_pos[l] = en_lp_pos[l] = 0, lp_acc[l] = 999;
    lp_sub = LP_TPQ / 24;
    lp_fresh_l = -1;
}

/* ---- recording */
static void lp_keep_undo(int l)
{
    int i;
    for (i = 0; i < LP_EV; i++)
        undo_ev[i] = lp[l].ev[i];
    undo_n = lp[l].n;
    en_lp_undo_l = (int8_t)l;
}

static void take_end(int k)                     /* a recorded note let go: its length */
{
    uint32_t d = (uint32_t)((uint64_t)(lp_now - lp_take[k].t) * lp[lp_sel].speed / 1000u),
             max = (uint32_t)lp[lp_sel].par[LP_LEN] * LP_TPQ;
    lp_take[k].on = 0;
    if (lp_take[k].idx < lp[lp_sel].n)
        lp[lp_sel].ev[lp_take[k].idx].len = (uint16_t)(d < 1u ? 1u : d > max ? max : d);
    en_lp_edits++;
}

static void rec_stop(void)
{
    int k;
    for (k = 0; k < 10; k++)
        if (lp_take[k].on)
            take_end(k);
    en_lp_recording = 0;
}

static void take_note(int n, int vel)
{
    lp_t *o = &lp[lp_sel];
    const int len = o->par[LP_LEN] * LP_TPQ, s = SNAP_T[o->par[LP_SNAP] & 3], p = (lp_pos[lp_sel] + len - 1) % len;
    int t = (p + s / 2) / s * s % len, i, k, ahead = (t - p + len) % len;
    lp_ev_t *e;
    for (i = 0; i < o->n; i++)                  /* the same note there already: played again */
        if (o->ev[i].t == t && o->ev[i].note == n)
            break;
    if (i == o->n) {
        if (o->n >= LP_EV) {
            en_lp_full++;
            return;
        }
        o->n++;
        lp_fresh[i] = 0;
    }
    e = &o->ev[i];
    e->t = (uint16_t)t;
    e->len = LP_TPQ;
    e->note = (uint8_t)n;
    e->vel = (uint8_t)vel;
    ev_place(e, note_step(n));
    if (lp_fresh_l != lp_sel) {
        for (k = 0; k < LP_EV; k++)
            lp_fresh[k] = 0;
        lp_fresh_l = lp_sel;
    }
    lp_fresh[i] = ahead > 0 && ahead < s;
    for (k = 0; k < 10 && lp_take[k].on; k++)
        ;
    if (k < 10) {
        lp_take[k].on = 1;
        lp_take[k].key = (uint8_t)n;
        lp_take[k].idx = (uint8_t)i;
        lp_take[k].t = lp_now;
    }
    lp_edited(lp_sel);
}

static void key_note(int n, int vel)
{
    int i;
    for (i = 0; i < NVOX; i++)                  /* let go, or struck again */
        if (vox[i].on && vox[i].live && vox[i].key == n)
            vox_off(&vox[i]);
    for (i = 0; i < 10; i++)
        if (lp_take[i].on && lp_take[i].key == n)
            take_end(i);
    if (!vel)
        return;
    vox_on(lp_sel, n, vel, 1, 0);
    if (en_lp_recording && lp_sel < LP_N)
        take_note(n, vel);
}

/* the loop filled as AMB-1 fills its bells': mostly the chord's notes, some between, never two on one beat */
static void lp_grow(int l)
{
    lp_t *o = &lp[l];
    const int snd = o->par[LP_SOUND], held = o->par[LP_SUS] > 0, drum = snd == IN_THUMP || snd == IN_HATS,
              nature = (snd >= IN_CHIMES && snd <= IN_WATER) || (snd >= IN_VELVET && snd <= IN_SHIMMER),     /* few, and long */
              bed = snd == IN_VINYL || snd == IN_HISS || snd == IN_DRONE,       /* one, the whole loop through */
              grid = drum ? LP_TPQ / 2 : LP_TPQ, slots = o->par[LP_LEN] * LP_TPQ / grid,
              home = (fdiv(60 - par[P_ROOT], 12)) * nsteps;
    int want = 1 + (o->par[LP_DENS] * slots + 100) / (nature ? 1000 : held ? 400 : 200), i, j, k;
    lp_keep_undo(l);
    o->n = 0;
    if (bed)
        want = 1;
    if (want > LP_EV / 2)
        want = LP_EV / 2;
    for (i = 0; i < want * 3 && o->n < want; i++) {
        lp_ev_t *e = &o->ev[o->n];
        int t = bed ? 0 : lrandi(slots) * grid, off;
        for (j = 0; j < o->n && o->ev[j].t != t; j++)
            ;
        if (j < o->n)
            continue;
        off = lrand() < 0.72f ? 2 * lrandi(chord_nt) + (lrand() < 0.25f ? nsteps : 0) : 1 + 2 * lrandi(3);
        if (drum || bed)
            off = 0;
        k = bed ? LP_LEN_MAX : nature ? 6 + lrandi(8) : held ? 2 + lrandi(5) : 1;                /* quarter notes */
        e->t = (uint16_t)t;
        e->len = (uint16_t)(k * LP_TPQ > o->par[LP_LEN] * LP_TPQ ? o->par[LP_LEN] * LP_TPQ : k * LP_TPQ);
        if (drum)
            e->len = LP_TPQ / 4;
        e->vel = (uint8_t)(60 + lrandi(45));
        e->oct = (int8_t)fdiv(home + off, nsteps);
        e->step = (uint8_t)(home + off - e->oct * nsteps);
        e->note = (uint8_t)ev_note(e, 1, 0);
        o->n++;
    }
    lp_fresh_l = -1;
    lp_edited(l);
}

static void lp_undo(void)
{
    int l = en_lp_undo_l, i;
    uint8_t n;
    if (l < 0)
        return;
    for (i = 0; i < 10; i++)
        lp_take[i].on = 0;
    for (i = 0; i < LP_EV; i++) {
        lp_ev_t e = undo_ev[i];
        undo_ev[i] = lp[l].ev[i];
        lp[l].ev[i] = e;
    }
    n = undo_n;
    undo_n = lp[l].n;
    lp[l].n = n;
    lp_fresh_l = -1;
    lp_edited(l);
}

/* ---- commands */
enum { LX_LOAD, LX_SEL, LX_REC, LX_CLEAR, LX_GROW, LX_UNDO };
void en_lp_set(int l, int p, int v) { post(C_LP, l << 5 | p, v); }
void en_lp_sel(int l) { post(C_LPX, LX_SEL, l); }
void en_lp_rec(int on) { post(C_LPX, LX_REC, on); }
void en_lp_clear(int l) { post(C_LPX, LX_CLEAR, l); }
void en_lp_grow(int l) { post(C_LPX, LX_GROW, l); }
void en_lp_undo(void) { post(C_LPX, LX_UNDO, 0); }
void en_note(int n, int vel) { post(C_NOTE, n & 127, vel); }
void en_lp_load(const lp_t *src)
{
    lp_src = src;
    lp_loads++;
    BARRIER();
    post(C_LPX, LX_LOAD, 0);
}

int en_lp_get(lp_t *dst)
{
    uint32_t e;
    int l, i;
    if (lp_loads != lp_loaded || !en_lp_on)
        return 0;
    do {                                        /* again if the render wrote meanwhile */
        e = en_lp_edits;
        BARRIER();
        for (l = 0; l < LP_N; l++) {
            dst[l].n = lp[l].n;
            for (i = 0; i < LP_EV; i++)
                dst[l].ev[i] = lp[l].ev[i];
        }
        BARRIER();
    } while (e != en_lp_edits);
    return 1;
}

static void lp_cmd(int a, int b)
{
    int l;
    switch (a) {
    case LX_LOAD:
        rec_stop();
        lp_let_go();
        for (l = 0; l < LP_N; l++) {
            if (lp_src)
                lp[l] = lp_src[l];
            lp_home(l);
        }
        en_lp_on = lp_src != 0;
        en_lp_undo_l = -1;
        lp_restart();
        lp_loaded = lp_loads;
        break;
    case LX_SEL:
        if (b != lp_sel)
            rec_stop();
        lp_sel = (unsigned)b <= LP_LIVE ? b : LP_LIVE;
        break;
    case LX_REC:
        if (!b) {
            rec_stop();
        } else if (en_lp_on && lp_sel < LP_N && !en_lp_recording) {
            lp_keep_undo(lp_sel);
            if (!en_playing)
                play_start(1);
            en_lp_recording = 1;
        }
        break;
    case LX_CLEAR:
        if ((unsigned)b < LP_N) {
            for (l = 0; l < 10; l++)
                lp_take[l].on = 0;
            lp_keep_undo(b);
            lp[b].n = 0;
            lp_edited(b);
        }
        break;
    case LX_GROW:
        if ((unsigned)b < LP_N) {
            rec_stop();
            lp_grow(b);
        }
        break;
    case LX_UNDO: lp_undo(); break;
    default: break;
    }
}

static void lp_param(int a, int v)
{
    int l = a >> 5, p = a & 31;
    int8_t *q;
    if (l > LP_LIVE || p >= LP_NPAR)
        return;
    if (p == LP_SPEED) {
        if (l < LP_N)
            lp[l].speed = (uint16_t)(v < LP_SPEED_MIN ? LP_SPEED_MIN : v > LP_SPEED_MAX ? LP_SPEED_MAX : v);
        return;
    }
    q = l < LP_N ? lp[l].par : live_par;
    q[p] = (int8_t)(v < EN_LP_INFO[p].lo ? EN_LP_INFO[p].lo : v > EN_LP_INFO[p].hi ? EN_LP_INFO[p].hi : v);
    if (p == LP_SOUND && l == LP_LIVE)           /* the keys in the eight pieces: each sound as it comes */
        for (p = 0; p < 4; p++)
            q[LP_ATT + p] = EN_INST_ENV[q[LP_SOUND]][p];
    else if (p == LP_EVOLVE && !v && l < LP_N)
        lp_home(l);
}

static void lp_quiet(void)
{
    int i;
    rec_stop();
    for (i = 0; i < NVOX; i++) {
        vox_off(&vox[i]);
        vox[i].on = 0;
    }
    lp_dcl = lp_dcr = 0.0f;
}
