/* SPDX-License-Identifier: MPL-2.0 */
/* The made sounds beyond the first nine (part of loops.inc): instruments, nature and the User sounds. All are computed
 * as they play; none is a recording. Each writes the bare sound into vbuf, the voice's envelope and LFO come after. */

static float vbuf[BLK];
static float v_bend = 1.0f;                     /* the LFO on Pitch, for the sounds that keep pitches of their own */
static const user_t *volatile users_at;         /* the User sounds, as the UI keeps them (single bytes: read as they change) */
void en_users(const user_t *u) { users_at = u; }

static inline float nz(void)
{
    lrng = lrng * 1664525u + 1013904223u;
    return (float)(int32_t)lrng * (1.0f / 2147483648.0f);
}
static float secs_dec(float s) { return fm_expf(-6.9f / (s * EN_SR)); }
static inline float frac1(float x) { return x - (float)(int32_t)x; }       /* (x >= 0) */

/* ---- the User sounds */
static const user_t *user_of(int inst)
{
    static const user_t none;
    const user_t *u = users_at;
    return u ? &u[inst - IN_USER1] : &none;
}
static inline float user_wave(int w, float p, float inc)
{
    float q;
    switch (w) {
    case UW_TRI: return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
    case UW_SAW: return 0.7f * blep_saw(p, inc);
    case UW_SQUARE: q = p + 0.5f; return 0.6f * (blep_saw(p, inc) - blep_saw(q >= 1.0f ? q - 1.0f : q, inc));
    case UW_PULSE: q = p + 0.2f; return 0.6f * (blep_saw(p, inc) - blep_saw(q >= 1.0f ? q - 1.0f : q, inc));
    default: return sine(p);
    }
}
static float user_ratio(const int8_t *q)        /* the second oscillator's pitch against the first's */
{
    return fm_exp2f(((float)q[US_TUNE] + (float)q[US_DETUNE] * 0.005f) * (1.0f / 12.0f));
}
static float user_cut(const int8_t *q) { return 30.0f * fm_exp2f((float)q[US_CUT] * 0.092f); }
static float user_k(const int8_t *q) { return 1.9f - 1.7f * (float)q[US_RESO] * 0.01f; }
static inline float user_drive(float x, float d)
{
    x *= 1.0f + 8.0f * d * d;
    return x / (1.0f + d * (x < 0.0f ? -x : x));
}
float en_user_shape(const user_t *u, float t)   /* for the screen: the two waves mixed, t cycles in */
{
    const int8_t *q = u->par;
    const float b = (float)q[US_BAL] * 0.01f, fm = (float)(q[US_FM] * q[US_FM]) * 1e-4f;
    const float w2 = user_wave(q[US_W2], frac1(t * user_ratio(q)), 0.002f);
    return user_drive((b < 0.5f ? 1.0f : 2.0f - 2.0f * b) * user_wave(q[US_W1], frac1(t + w2 * fm + 4.0f), 0.002f) +
                      (b < 0.5f ? 2.0f * b : 1.0f) * w2, (float)q[US_DRIVE] * 0.01f);
}
float en_user_filter(const user_t *u, float hz, int swept)      /* for the screen: its gain at hz; swept: where Sweep starts */
{
    float r = hz / fm_clampf(user_cut(u->par) * (swept ? fm_exp2f((float)u->par[US_SWEEP] * 0.1f) : 1.0f), 40.0f, 16000.0f);
    float k = user_k(u->par), a = 1.0f - r * r;
    return 1.0f / fm_sqrtf(a * a + k * k * r * r);
}
static void user_osc(vox_t *v, uint32_t n, float tone)
{
    const int8_t *q = user_of(v->inst)->par;
    const float inc = v->inc, inc2 = fm_clampf(inc * user_ratio(q), 0.0f, 0.45f), b = (float)q[US_BAL] * 0.01f;
    const float a1 = b < 0.5f ? 1.0f : 2.0f - 2.0f * b, a2 = b < 0.5f ? 2.0f * b : 1.0f;
    const float fm = (float)(q[US_FM] * q[US_FM]) * 1e-4f, ns = (float)(q[US_NOISE] * q[US_NOISE]) * 1e-4f;
    const float dr = (float)q[US_DRIVE] * 0.01f;
    const int w1 = q[US_W1], w2 = q[US_W2];
    float p0 = v->p0, p1 = v->p1, s0 = v->ic[0], s1 = v->ic[1], *c = v->c1;
    uint32_t j;
    svf_coefs(c, user_cut(q) * fm_exp2f((tone - 0.5f) * 4.0f + (float)q[US_SWEEP] * 0.1f * v->idx) *
                     fm_sqrtf(inc * (EN_SR / 262.0f)), user_k(q));
    for (j = 0; j < n; j++) {
        const float y = user_wave(w2, p1, inc2);
        float x = a1 * user_wave(w1, fm > 0.0f ? frac1(p0 + y * fm + 4.0f) : p0, inc) + a2 * y, v1, v2, v3;
        if (ns > 0.0f)
            x += ns * nz();
        x = user_drive(x, dr);
        v3 = x - s1;
        v1 = c[0] * s0 + c[1] * v3;
        v2 = s1 + c[1] * s0 + c[2] * v3;
        s0 = 2.0f * v1 - s0;
        s1 = 2.0f * v2 - s1;
        vbuf[j] = v2 / (1.0f + 0.25f * (v2 < 0.0f ? -v2 : v2));
        if ((p0 += inc) >= 1.0f)
            p0 -= 1.0f;
        if ((p1 += inc2) >= 1.0f)
            p1 -= 1.0f;
    }
    v->p0 = p0;
    v->p1 = p1;
    v->ic[0] = fm_flush(s0);
    v->ic[1] = fm_flush(s1);
    v->idx *= fm_expf(-6.9f * (float)n / (0.02f * fm_expf((float)q[US_TIME] * 0.06f) * EN_SR));     /* 20 ms..8 s */
}

/* ---- nature */
static void bird_call(vox_t *v, float tone)     /* the next call: one motif, sung a few times */
{
    float f = v->inc * EN_SR;
    while (f < 1500.0f)
        f *= 2.0f;
    while (f > 3000.0f)
        f *= 0.5f;
    v->ic[1] = f * (0.8f + 0.9f * lrand()) * (1.0f / EN_SR);                 /* where it starts */
    v->ic[2] = (lrand() < 0.5f ? 1.0f : -1.0f) * (0.1f + 0.7f * lrand());    /* octaves it slides a note */
    v->ic[3] = (0.05f + 0.22f * lrand()) * (1.5f - 1.2f * tone);             /* a note, seconds */
    v->c1[0] = lrand() < 0.35f ? 0.03f + 0.09f * lrand() : 0.0f;             /* a warble */
    v->c1[1] = (22.0f + 30.0f * lrand()) * (1.0f / EN_SR);
    v->c1[2] = 0.3f + 0.7f * lrand();                                        /* how near it sits */
    v->t2 = 2 + lrandi(3 + (int)(6.0f * tone));
}
static void birds(vox_t *v, uint32_t n, float tone)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        if (--v->t1 <= 0) {
            if (v->m[3] > 0.0f) {                /* a note over: a breath, or the end of the call */
                v->m[3] = 0.0f;
                if (--v->t2 > 0) {
                    v->t1 = (int32_t)(v->ic[3] * (0.4f + 0.3f * lrand()) * EN_SR) + 300;
                } else {
                    v->t1 = (int32_t)((0.3f + 2.4f * lrand()) * (1.7f - 1.4f * tone) * EN_SR);
                    bird_call(v, tone);
                }
            } else {
                const float len = v->ic[3] * (0.85f + 0.3f * lrand()) * EN_SR;
                v->t1 = (int32_t)len + 1;
                v->m[0] = v->ic[1] * (0.97f + 0.06f * lrand());
                v->m[1] = fm_exp2f(v->ic[2] / len);
                v->m[3] = v->c1[2];
            }
        }
        v->m[2] += (v->m[3] - v->m[2]) * 0.006f;
        v->m[0] *= v->m[1];
        vbuf[j] = v->m[2] * (sine(v->p0) + 0.12f * sine(2.0f * v->p0));
        if ((v->p1 += v->c1[1]) >= 1.0f)
            v->p1 -= 1.0f;
        v->p0 += fm_clampf(v->m[0] * v_bend * (1.0f + v->c1[0] * sine(v->p1)), 0.0f, 0.4f);
        if (v->p0 >= 1.0f)
            v->p0 -= 1.0f;
    }
    v->m[2] = fm_flush(v->m[2]);
}

static void chimes(vox_t *v, uint32_t n, float tone)    /* tubes of the scale, struck when the breeze will; Tone: how much of it */
{
    const float dec = secs_dec(4.5f);
    uint32_t j;
    int k;
    float v_cut = 0.0f;
    for (j = 0; j < n; j++)
        vbuf[j] = 0.0f;
    v->t1 -= (int32_t)n;
    while (v->t1 <= 0) {
        int b = 0, note = step_note(note_step(v->note) + lrandi(7)) + 24;
        for (k = 1; k < 3; k++)
            if (v->m[k] < v->m[b])
                b = k;
        while (note > 105)
            note -= 12;
        v->c1[b] = mtof((float)note) * (1.0f / EN_SR);
        if (v->m[b] > 1e-4f) {                   /* the tube it was: let down gently, as a stolen voice */
            v_cut += v->m[b] * sine(v->ic[b]);
        }
        v->ic[b] = v->c2[b] = 0.0f;
        v->m[b] = 0.35f + 0.65f * lrand();
        v->t1 += lrand() < 0.35f ? (int32_t)((0.05f + 0.13f * lrand()) * EN_SR)           /* two knocked together */
                                 : (int32_t)((0.1f + 2.0f * lrand()) * 1.8f * fm_exp2f(-4.0f * tone) * EN_SR) + 800;
    }
    for (j = 0; j < n && (v_cut > 1e-4f || v_cut < -1e-4f); j++) {
        vbuf[j] += v_cut;
        v_cut *= 0.985f;
    }
    v_cut = 0.0f;
    for (k = 0; k < 3; k++) {
        const float i1 = v->c1[k] * v_bend, i2 = fm_clampf(i1 * 2.756f, 0.0f, 0.45f);
        float a = v->m[k], p = v->ic[k], q = v->c2[k];
        if (a < 1e-4f)
            continue;
        for (j = 0; j < n; j++) {
            vbuf[j] += a * (sine(p) + 0.45f * a * sine(q));
            a *= dec;
            if ((p += i1) >= 1.0f)
                p -= 1.0f;
            if ((q += i2) >= 1.0f)
                q -= 1.0f;
        }
        v->m[k] = a;
        v->ic[k] = p;
        v->c2[k] = q;
    }
}

static void wind(vox_t *v, uint32_t n, float tone)      /* noise through a band that wanders and gusts; Tone: from a rush to a whistle */
{
    const float w = 1.0f - fm_expf(-(float)n * (1.0f / (1.1f * EN_SR))), k = 1.3f - 1.18f * tone;
    float s0 = v->ic[0], s1 = v->ic[1], *c = v->c1, g0 = v->m[2], dg, amp;
    uint32_t j;
    if ((v->t1 -= (int32_t)n) <= 0) {
        v->t1 = (int32_t)((0.6f + 2.8f * lrand()) * EN_SR);
        v->m[1] = 2.8f * lrand() - 1.3f;
        v->m[3] = 0.12f + 0.88f * lrand();
    }
    v->m[0] += (v->m[1] - v->m[0]) * w;
    v->m[2] += (v->m[3] - v->m[2]) * w;
    dg = (v->m[2] - g0) / (float)n;
    svf_coefs(c, v->inc * EN_SR * 2.0f * v_bend * fm_exp2f(v->m[0]), k);
    amp = 1.3f * fm_sqrtf(k);
    for (j = 0; j < n; j++) {
        const float v3 = nz() - s1, v1 = c[0] * s0 + c[1] * v3, v2 = s1 + c[1] * s0 + c[2] * v3;
        s0 = 2.0f * v1 - s0;
        s1 = 2.0f * v2 - s1;
        g0 += dg;
        vbuf[j] = (v1 * amp + 0.35f * v2) * g0;
    }
    v->ic[0] = fm_flush(s0);
    v->ic[1] = fm_flush(s1);
}

static void water(vox_t *v, uint32_t n, float tone)     /* bubbles, each a short rising note; Tone: drips, a stream, rain */
{
    const float hiss = tone > 0.45f ? (tone - 0.45f) * 0.5f : 0.0f, up = 1.00004f;
    float low = v->idx;
    uint32_t j;
    int k;
    for (j = 0; j < n; j++) {
        if (--v->t1 <= 0) {
            float f = v->inc * EN_SR * 2.0f * fm_exp2f(2.4f * lrand()), s = 0.02f + 0.09f * lrand(), r = lrand();
            for (k = 1, v->t2 = 0; k < 4; k++)
                if (v->m[k] < v->m[v->t2])
                    v->t2 = k;
            v->c1[v->t2] = fm_clampf(f, 200.0f, 7000.0f) * (1.0f / EN_SR);
            v->c2[v->t2] = secs_dec(s * (1.6f - tone));
            if (v->m[v->t2] < 0.02f)
                v->ic[v->t2] = 0.0f;             /* from a zero: no click */
            v->m[v->t2] = 0.25f + 0.75f * r * r;
            v->t1 = (int32_t)((0.1f + 1.8f * lrand()) * 0.55f * fm_exp2f(-6.5f * tone) * EN_SR) + 60;
        }
        vbuf[j] = 0.0f;
        for (k = 0; k < 4; k++)
            if (v->m[k] > 1e-3f) {
                vbuf[j] += v->m[k] * sine(v->ic[k]);
                v->m[k] *= v->c2[k];
                v->c1[k] *= up;
                if ((v->ic[k] += v->c1[k] * v_bend) >= 1.0f)
                    v->ic[k] -= 1.0f;
            }
        if (hiss > 0.0f) {
            const float x = nz();
            low += 0.35f * (x - low);
            vbuf[j] += (x - low) * hiss;
        }
    }
    v->idx = fm_flush(low);
}

/* ---- all of them: how a voice starts, and its sound */
static void snd_start(vox_t *v, float f, float tone, float fv)
{
    int i;
    for (i = 0; i < 4; i++)
        v->c1[i] = v->c2[i] = v->m[i] = 0.0f;
    v->t1 = v->t2 = 0;
    switch (v->inst) {
    case IN_KALIMBA:                            /* a tine: its fundamental, and a high partial gone at once */
        v->minc = fm_clampf(f * 5.43f, 0.0f, 0.45f);
        v->idx = (0.1f + 0.8f * tone) * (0.3f + 0.7f * fv);
        v->idec = secs_dec(0.09f + 0.2f * tone);
        break;
    case IN_BOWL:
        v->idx = (0.15f + 0.7f * tone) * (0.5f + 0.5f * fv);
        v->idec = secs_dec(5.0f);
        break;
    case IN_FLUTE: svf_coefs(v->c1, f * EN_SR * 2.0f, 0.35f); break;
    case IN_STRINGS:
        v->p1 = lrand();
        v->ic[0] = lrand();
        break;
    case IN_WIND:
        v->m[0] = v->m[1] = 0.6f * lrand() - 0.3f;
        v->m[2] = 0.5f;
        v->m[3] = 0.8f;
        v->t1 = (int32_t)EN_SR;
        break;
    case IN_BIRDS: bird_call(v, tone); break;   /* it sings at once */
    default:
        if (v->inst >= IN_USER1)
            v->idx = 1.0f;                      /* the filter's sweep, from its start */
        break;
    }
}

static void snd_osc(vox_t *v, uint32_t n, float tone)
{
    const float inc = v->inc;
    float p0 = v->p0, p1 = v->p1, idx = v->idx;
    uint32_t j;
    switch (v->inst) {
    case IN_BIRDS: birds(v, n, tone); return;
    case IN_CHIMES: chimes(v, n, tone); return;
    case IN_WIND: wind(v, n, tone); return;
    case IN_WATER: water(v, n, tone); return;
    case IN_KALIMBA:
        for (j = 0; j < n; j++) {
            vbuf[j] = sine(p0) + idx * sine(p1);
            idx *= v->idec;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
            if ((p1 += v->minc) >= 1.0f)
                p1 -= 1.0f;
        }
        break;
    case IN_BOWL: {                             /* pairs a hair apart, beating slowly; two partials over them */
        const float d = 0.45f / EN_SR, i2 = fm_clampf(inc * 2.71f, 0.0f, 0.45f), i3 = fm_clampf(inc * 5.18f, 0.0f, 0.45f);
        float q = v->ic[0], r = v->ic[1];
        for (j = 0; j < n; j++) {
            vbuf[j] = 0.55f * (sine(p0) + sine(p1)) + idx * (0.6f * sine(q) + 0.3f * idx * sine(r));
            idx *= v->idec;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
            if ((p1 += inc + d) >= 1.0f)
                p1 -= 1.0f;
            if ((q += i2) >= 1.0f)
                q -= 1.0f;
            if ((r += i3) >= 1.0f)
                r -= 1.0f;
        }
        v->ic[0] = q;
        v->ic[1] = r;
        break;
    }
    case IN_FLUTE: {                            /* few harmonics, a breath tuned with the note, a vibrato that comes in */
        const float vib = 1.0f + 0.0045f * v->e * sine(p1), h2 = 0.12f + 0.3f * tone, h3 = 0.05f + 0.2f * tone;
        const float br = 0.1f + 0.35f * tone, *c = v->c1;
        float s0 = v->ic[0], s1 = v->ic[1];
        for (j = 0; j < n; j++) {
            const float v3 = nz() - s1, v1 = c[0] * s0 + c[1] * v3, v2 = s1 + c[1] * s0 + c[2] * v3;
            s0 = 2.0f * v1 - s0;
            s1 = 2.0f * v2 - s1;
            vbuf[j] = sine(p0) + h2 * sine(2.0f * p0) + h3 * sine(3.0f * p0) + br * v1;
            if ((p0 += inc * vib) >= 1.0f)
                p0 -= 1.0f;
        }
        p1 += 4.8f * (float)n / EN_SR;
        p1 -= (float)(int)p1;
        v->ic[0] = fm_flush(s0);
        v->ic[1] = fm_flush(s1);
        break;
    }
    case IN_STRINGS: {                          /* three saws, never quite together, under a low-pass */
        const float i2 = inc * 1.0046f, i3 = inc * 0.9951f, c = fm_clampf(inc * FM_TWO_PI * (2.0f + 12.0f * tone), 0.02f, 0.7f);
        float q = v->ic[0], a = v->ic[2], b = v->ic[3];
        for (j = 0; j < n; j++) {
            a += c * (blep_saw(p0, inc) + blep_saw(p1, i2) + blep_saw(q, i3) - a);
            b += c * (a - b);
            vbuf[j] = b * 0.55f;
            if ((p0 += inc) >= 1.0f)
                p0 -= 1.0f;
            if ((p1 += i2) >= 1.0f)
                p1 -= 1.0f;
            if ((q += i3) >= 1.0f)
                q -= 1.0f;
        }
        v->ic[0] = q;
        v->ic[2] = fm_flush(a);
        v->ic[3] = fm_flush(b);
        break;
    }
    default: user_osc(v, n, tone); return;
    }
    v->p0 = p0;
    v->p1 = p1;
    v->idx = fm_flush(idx);
}
