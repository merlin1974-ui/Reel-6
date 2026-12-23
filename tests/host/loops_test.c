/* SPDX-License-Identifier: MPL-2.0 */
/* The loops and the keys (app/dsp/loops.inc), through the engine's own calls and its MIDI out. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "amb.h"
#include "loops.h"

static struct { uint8_t st, d1, d2; } out[20000];
static int nout;
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st < 0xF0u && nout < 20000)
        out[nout].st = (uint8_t)st, out[nout].d1 = (uint8_t)d1, out[nout++].d2 = (uint8_t)d2;
}
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int32_t buf[512];
static double peak, sumsq;
static long nsum;
static void run(double secs)
{
    long n = (long)(secs * 44100.0 / 256.0) + 1;
    int j;
    while (n--) {
        en_render(buf, 256, 2048);
        for (j = 0; j < 512; j++) {
            double x = buf[j] / 8388608.0;
            peak = fabs(x) > peak ? fabs(x) : peak;
            sumsq += x * x;
        }
        nsum += 512;
    }
}
static void meter(void) { peak = sumsq = 0; nsum = 0; }
static double rms(void) { return sqrt(sumsq / (double)(nsum ? nsum : 1)); }
static int ons(int ch, uint8_t *n, int max)      /* the notes started on a channel since nout = 0 */
{
    int i, k = 0;
    for (i = 0; i < nout; i++)
        if (out[i].st == (0x90 | ch) && k < max)
            n[k++] = out[i].d1;
    return k;
}

static lp_t L[LP_N];
static void fresh(void)
{
    int l, p;
    static const int8_t D[LP_NPAR] = {70, IN_PIANO, 4, 0, 40, 3, 0, 0, 0, 1, 0, 40, 8, 80, 0, 51, 50, 0, 0, 0};
    memset(L, 0, sizeof L);
    for (l = 0; l < LP_N; l++)
        for (p = 0; p < LP_NPAR; p++)
            L[l].par[p] = D[p], L[l].speed = 1000;
}
static void quiet_layers(void) { en_set(P_PAD, 0); en_set(P_BELLS, 0); en_set(P_BASS, 0); en_set(P_PULSE, 0); }

static const user_t U[NUSER] = {
    {{UW_SAW, UW_SAW, 0, 25, 50, 0, 0, 0, 52, 15, 8, 60}, {62, 70, 75, 62}}, {{UW_SINE, UW_SINE, 19, 6, 0, 38, 0, 0, 100, 0, 0, 0}, {3, 74, 0, 72}},
    {{UW_SQUARE, UW_TRI, -12, 5, 40, 0, 0, 0, 55, 20, 0, 0}, {22, 60, 70, 45}}, {{UW_SINE, UW_TRI, 12, 5, 25, 0, 50, 0, 58, 45, 0, 0}, {55, 60, 90, 60}},
    {{UW_PULSE, UW_SINE, -12, 0, 45, 0, 0, 25, 38, 35, 22, 35}, {2, 55, 60, 35}}, {{UW_SINE, UW_SQUARE, 7, 40, 12, 60, 0, 0, 85, 0, 0, 0}, {0, 62, 0, 62}},
    {{UW_SAW, UW_PULSE, 0, 60, 50, 0, 0, 10, 34, 65, 32, 50}, {0, 64, 30, 50}}, {{UW_SINE, UW_SINE, 0, 0, 0, 0, 0, 0, 100, 0, 0, 40}, {21, 50, 100, 36}}};
static const int8_t *env_of(int l) { return l >= IN_USER1 ? U[l - IN_USER1].env : EN_INST_ENV[l]; }

int main(void)
{
    uint8_t a[64], b[64];
    int i, l, na, nb, moved = 0, inkey = 1;
    en_init();
    en_users(U);
    quiet_layers();
    en_set(P_TEMPO, 120);                        /* a loop of 4 beats: 2 s */
    en_set(P_DRIFT, 100);
    en_set(P_FIFTH, 0);
    fresh();
    L[1].par[LP_FOLLOW] = 0;
    en_lp_load(L);
    en_lp_sel(0);
    run(0.05);
    CHECK(en_lp_on, "custom on");

    /* a take: two notes, then the loop repeats them exactly (Evolve 0) */
    en_lp_rec(1);
    run(0.25);
    CHECK(en_playing && en_lp_recording, "REC starts it");
    en_note(62, 100); run(0.4); en_note(62, 0); run(0.1);
    en_note(69, 80); run(0.3); en_note(69, 0);
    en_lp_rec(0); run(0.02);
    CHECK(en_lp(0)->n == 2, "2 notes, got %d", en_lp(0)->n);
    CHECK(abs(en_lp(0)->ev[0].t - 480) < 25, "at %d", en_lp(0)->ev[0].t);
    CHECK(abs(en_lp(0)->ev[0].len - 768) < 30, "held %d ticks", en_lp(0)->ev[0].len);
    nout = 0;
    run(8.0);
    na = ons(10, a, 64);
    CHECK(na == 8, "4 passes of 2 notes: %d", na);
    for (i = 0; i < na; i++)
        CHECK(a[i] == (i % 2 == 0 ? 62 : 69) || a[i] == (i % 2 ? 62 : 69), "note %d", a[i]);
    CHECK(en_lp_get(L) && L[0].n == 2, "the copy");

    /* the same take on a loop that stays as played; chords move: one follows, in key; the other doesn't */
    L[1].n = L[0].n;
    memcpy(L[1].ev, L[0].ev, sizeof L[0].ev);
    en_lp_load(L);
    run(0.1);
    for (i = 0; i < 12; i++) {
        int k;
        en_next();
        run(2.1);
        nout = 0;
        run(2.0);
        na = ons(10, a, 64);
        nb = ons(11, b, 64);
        CHECK(na >= 1 && nb >= 1, "both sound");
        for (k = 0; k < na; k++) {
            moved += a[k] != 62 && a[k] != 69;
            inkey &= (int)(EN_MODE_POOL[MODE_DORIAN] >> ((a[k] - 2 + 120) % 12) & 1u);
            CHECK(a[k] >= 62 - 7 && a[k] <= 69 + 7, "near where it was played: %d", a[k]);
        }
        for (k = 0; k < nb; k++)
            CHECK(b[k] == 62 || b[k] == 69, "fixed: %d", b[k]);
    }
    CHECK(moved > 4 && inkey, "follows (%d moved), in key %d", moved, inkey);

    /* snapped ahead: not twice in the pass it was played in */
    fresh();
    L[0].par[LP_SNAP] = 3;
    en_lp_load(L); en_lp_sel(0); en_play(0); run(0.1); en_lp_rec(1);
    run(0.32);                                   /* past the middle of the first beat: goes to the second */
    nout = 0;
    en_note(64, 100); run(0.4); en_note(64, 0); run(0.2);
    CHECK(en_lp(0)->n == 1 && en_lp(0)->ev[0].t == LP_TPQ, "snapped to %d", en_lp(0)->ev[0].t);
    CHECK(ons(10, a, 64) == 0 || nout == 0 || ons(10, a, 64) < 2, "once");
    na = ons(10, a, 64);
    run(2.0);
    CHECK(ons(10, a, 64) == na + 1, "then once a pass");
    en_lp_rec(0);

    /* full: 48 notes and no more; undo takes the take back, again redoes */
    fresh();
    L[0].par[LP_LEN] = 16;
    en_lp_load(L); run(0.1); en_lp_rec(1);
    for (i = 0; i < 60; i++) { en_note(50 + i % 30, 90); run(0.06); en_note(50 + i % 30, 0); run(0.02); }
    en_lp_rec(0); run(0.05);
    CHECK(en_lp(0)->n == LP_EV && en_lp_full > 0, "full: %d, %d", en_lp(0)->n, en_lp_full);
    en_lp_undo(); run(0.02);
    CHECK(en_lp(0)->n == 0, "undone");
    en_lp_undo(); run(0.02);
    CHECK(en_lp(0)->n == LP_EV, "redone");

    /* grow: every instrument and length gives notes that lie inside the loop */
    for (l = 0; l < IN_N; l++)
        for (i = 1; i <= LP_LEN_MAX; i += 9) {
            int k;
            en_lp_set(2, LP_SOUND, l); en_lp_set(2, LP_LEN, i); en_lp_grow(2); run(0.01);
            CHECK(en_lp(2)->n >= 1, "grown");
            for (k = 0; k < en_lp(2)->n; k++)
                CHECK(en_lp(2)->ev[k].t < i * LP_TPQ && en_lp(2)->ev[k].len <= i * LP_TPQ, "inside");
        }

    /* Evolve: the loop varies, the notes kept stay; at 0 it is itself again */
    fresh();
    L[0].n = 4;
    for (i = 0; i < 4; i++) { L[0].ev[i].t = (uint16_t)(i * LP_TPQ); L[0].ev[i].len = LP_TPQ / 4; L[0].ev[i].note = (uint8_t)(62 + 2 * i); L[0].ev[i].vel = 90; }
    L[0].par[LP_FOLLOW] = 0; L[0].par[LP_EVOLVE] = 100;
    en_lp_load(L); en_play(1); run(0.1); nout = 0; run(40.0);
    na = ons(10, a, 64);
    for (i = 0, moved = 0; i < na; i++) moved += a[i] < 62 || a[i] > 68 || (a[i] & 1);
    CHECK(moved > 0 || na < 78, "it varies");
    CHECK(en_lp(0)->n == 4 && en_lp(0)->ev[3].note == 68, "the notes stay");
    en_lp_set(0, LP_EVOLVE, 0); run(0.05); nout = 0; run(8.0);
    na = ons(10, a, 64);
    for (i = 0, moved = 0; i < na; i++) moved += a[i] < 62 || a[i] > 68 || (a[i] & 1);
    CHECK(na == 16 && !moved, "home: %d, %d", na, moved);

    /* every instrument, over the keys, soft to loud: heard, bounded, let go */
    en_play(0);
    en_set(P_ECHO, 0); en_set(P_REVERB, 0);
    fresh(); en_lp_load(L); en_lp_sel(0); run(6.0);
    for (l = 0; l < IN_N; l++) {
        double r[2];
        en_lp_set(0, LP_SOUND, l);
        for (i = 0; i < 4; i++)
            en_lp_set(0, LP_ATT + i, env_of(l)[i]);
        for (i = 0; i < 2; i++) {
            en_lp_set(0, LP_TONE, i ? 100 : 20);
            en_note(57, 100); meter(); run(3.0); r[i] = rms();
            CHECK(peak < 0.9 && peak > 0.005, "%s peak %f", EN_INST_NAME[l], peak);
            en_note(57, 0); run(16.0);
            CHECK(en_lp_active == 0, "%s ends", EN_INST_NAME[l]);
        }
        printf("  %-7s rms %.4f (dark) %.4f (bright)\n", EN_INST_NAME[l], r[0], r[1]);
    }
    /* 20 keys at once: ten voices, no more, all let go */
    /* User sounds: every setting at its ends, held high and low: bounded, never silent for good */
    {
        user_t x[NUSER];
        uint32_t rnd = 1;
        en_lp_set(0, LP_SOUND, IN_USER1); en_lp_set(0, LP_TONE, 50);
        for (i = 0; i < 4; i++) en_lp_set(0, LP_ATT + i, U[7].env[i]);
        memset(x, 0, sizeof x); en_users(x);
        for (l = 0; l < 400; l++) {
            for (i = 0; i < US_NPAR; i++) {
                rnd = rnd * 1664525u + 1013904223u;
                x[0].par[i] = (int8_t)((rnd >> 20) % 3 == 0 ? EN_US_INFO[i].lo : (rnd >> 20) % 3 == 1 ? EN_US_INFO[i].hi : (EN_US_INFO[i].lo + EN_US_INFO[i].hi) / 2);
            }
            en_note(24 + (int)(rnd >> 24) % 80, 127); meter(); run(0.15); en_panic(); run(0.01);
            CHECK(peak < 1.0 && peak == peak, "user %d peak %f", l, peak);
        }
        en_users(U);
    }
    /* the envelope does what it says: a slow attack, a sustain level that holds, a release that ends */
    {
        double a1, a2, s1, s2;
        en_lp_set(0, LP_SOUND, IN_ORGAN); en_lp_set(0, LP_TONE, 20);
        en_lp_set(0, LP_ATT, 81); en_lp_set(0, LP_DEC, 57); en_lp_set(0, LP_SUS, 50); en_lp_set(0, LP_REL, 61);   /* 2 s, 1 s, half, 1 s */
        en_note(57, 100); meter(); run(0.3); a1 = rms(); run(1.4); meter(); run(0.2); a2 = rms();
        run(2.0); meter(); run(0.3); s1 = rms(); run(6.0); meter(); run(0.3); s2 = rms();
        printf("  envelope: %.4f %.4f (attack) %.4f %.4f (sustain)\n", a1, a2, s1, s2);
        CHECK(a1 < 0.2 * a2, "attack"); CHECK(fabs(s1 / s2 - 1) < 0.05 && s1 < 0.65 * a2 && s1 > 0.4 * a2, "sustain");
        en_note(57, 0); run(0.7); CHECK(en_lp_active == 1, "still releasing"); run(1.0); CHECK(en_lp_active == 0, "released");
        for (i = 0; i < 101; i += 50)            /* the extremes: bounded, and they end */
            for (l = 0; l < 101; l += 100) {
                en_lp_set(0, LP_ATT, l); en_lp_set(0, LP_DEC, i); en_lp_set(0, LP_SUS, 100 - l); en_lp_set(0, LP_REL, i / 2);
                en_note(60, 127); meter(); run(0.5); en_note(60, 0); run(2.0);
                CHECK(peak < 0.95 && en_lp_active == 0, "extremes %d %d: %f", i, l, peak);
            }
        for (i = 0; i < 4; i++) en_lp_set(0, LP_ATT + i, EN_INST_ENV[IN_VOICES][i]);
    }
    /* the LFO: level swings, pitch and filter move it, pan goes side to side; every shape and target bounded, no jumps */
    {
        int d, sh, inst;
        double lo = 9, hi = 0, L0, R0, side = 0;
        fresh(); en_lp_load(L); en_lp_sel(0); run(1.0);
        en_lp_set(0, LP_SOUND, IN_ORGAN); en_lp_set(0, LP_SUS, 100); en_lp_set(0, LP_ATT, 10); en_lp_set(0, LP_REL, 20);
        en_lp_set(0, LP_LRATE, 57); en_lp_set(0, LP_LDEPTH, 100); en_lp_set(0, LP_LDEST, LD_LEVEL);   /* ~1 Hz */
        en_note(57, 100); run(0.5);
        for (i = 0; i < 40; i++) { meter(); run(0.05); lo = rms() < lo ? rms() : lo; hi = rms() > hi ? rms() : hi; }
        CHECK(lo < 0.15 * hi, "tremolo %f %f", lo, hi);
        en_lp_set(0, LP_LDEST, LD_PAN);
        for (i = 0; i < 400; i++) {
            int k; L0 = R0 = 0; run(0.001);
            for (k = 0; k < 512; k += 2) { L0 += fabs((double)buf[k]); R0 += fabs((double)buf[k + 1]); }
            side = fabs(L0 - R0) / (L0 + R0 + 1) > side ? fabs(L0 - R0) / (L0 + R0 + 1) : side;
        }
        CHECK(side > 0.9, "pan %f", side);
        en_note(57, 0); run(1.0);
        for (inst = 0; inst < IN_N; inst++)
            for (d = 0; d < LD_N; d++)
                for (sh = 0; sh < LS_N; sh++) {
                    en_lp_set(0, LP_SOUND, inst); en_lp_set(0, LP_LDEST, d); en_lp_set(0, LP_LSHAPE, sh);
                    en_lp_set(0, LP_LRATE, sh & 1 ? 100 : 70); en_lp_set(0, LP_OCT, sh == 2 ? 3 : sh == 3 ? -3 : 0);
                    en_note(76, 127); meter(); run(0.6); en_note(76, 0); run(0.6);
                    CHECK(peak < 0.95 && peak > 0.0005, "LFO %d %d %d peak %f", inst, d, sh, peak);
                }
        for (sh = 0; sh < LS_N; sh++)
            for (i = 0; i < 1000; i++) { float y = en_lfo(sh, (uint32_t)i * 7u, (float)i * 0.001f); CHECK(y >= -1.001f && y <= 1.001f, "range"); }
    }
    /* 1 beat a minute: notes 0.2 s apart stay apart, and the loop's lap is the right length; back up, no old pulse to sit out */
    fresh(); L[0].par[LP_LEN] = 1; L[0].par[LP_FOLLOW] = 0;
    en_set(P_TEMPO, 1); en_lp_load(L); en_play(0); run(0.1); en_lp_rec(1); run(1.0);
    for (i = 0; i < 4; i++) { en_note(60 + i, 90); run(0.15); en_note(60 + i, 0); run(0.05); }
    en_lp_rec(0); run(0.02);
    CHECK(en_lp(0)->n == 4 && en_lp(0)->ev[0].t < en_lp(0)->ev[1].t && en_lp(0)->ev[1].t < en_lp(0)->ev[2].t, "apart at 1");
    nout = 0; run(57.0); CHECK(ons(10, a, 64) == 0, "not yet"); run(3.0); CHECK(ons(10, a, 64) == 4, "a lap: %d", ons(10, a, 64));
    en_set(P_TEMPO, 120); nout = 0; run(2.0); na = ons(10, a, 64); CHECK(na >= 12, "back at 120: %d", na);
    /* a loop at half and at twice the tempo */
    fresh();
    for (l = 0; l < 6; l++) { L[l].n = 1; L[l].ev[0].len = 100; L[l].ev[0].note = 60; L[l].ev[0].vel = 90; L[l].par[LP_FOLLOW] = 0; }
    L[1].speed = 500; L[2].speed = 2000; L[3].speed = 1010; L[4].speed = 10; L[5].speed = 8000;
    en_lp_load(L); en_play(1); nout = 0; run(15.9);
    CHECK(ons(10, a, 64) == 8 && ons(11, a, 64) == 4 && ons(12, a, 64) == 16, "speeds %d %d %d", ons(10, a, 64), ons(11, a, 64), ons(12, a, 64));
    CHECK(ons(14, a, 64) == 1 && ons(15, a, 64) == 64, "the ends %d %d", ons(14, a, 64), ons(15, a, 64));
    run(184.3);                               /* 200 s in all: 100 laps, and 101 at 1.010 (each a lap at the start) */
    {
        int c0 = 0, c3 = 0;
        for (i = 0; i < nout; i++) { c0 += out[i].st == 0x9A; c3 += out[i].st == 0x9D; }
        CHECK(c3 - c0 == 1, "phasing: %d laps against %d", c3, c0);
    }
    en_play(0); run(1.0);
    fresh(); en_lp_load(L); en_lp_sel(0); run(3.0);
    en_lp_set(0, LP_SOUND, IN_VOICES);
    for (i = 0; i < 4; i++) en_lp_set(0, LP_ATT + i, EN_INST_ENV[IN_VOICES][i]);
    meter();
    for (i = 0; i < 20; i++) { en_note(50 + i, 127); run(0.02); }
    CHECK(en_lp_active == 10, "%d voices", en_lp_active);
    run(1.0);
    CHECK(peak <= 1.0, "peak %f", peak);
    {   /* the load, against the heaviest piece (host time) */
        clock_t t0 = clock(); double c1, c2; int16_t par[P_NPARAMS]; uint16_t pool; int p;
        double c3;
        run(20.0); c1 = (double)(clock() - t0);
        en_lp_set(0, LP_LDEPTH, 50); en_lp_set(0, LP_LDEST, LD_FILTER);
        t0 = clock(); run(20.0); c3 = (double)(clock() - t0);
        en_panic(); en_lp_load(0); en_piece(2, par, &pool);
        for (p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
        en_play(1); run(5.0);
        t0 = clock(); run(20.0); c2 = (double)(clock() - t0);
        printf("  load: ten Voices held %.2f x the piece Voices, with an LFO %.2f x\n", c1 / c2, c3 / c2);
    }
    for (i = 0; i < 20; i++) en_note(50 + i, 0);
    en_lp_load(L); en_lp_sel(0); en_play(0);
    printf(fails ? "loops: %d FAILED\n" : "loops: ok\n", fails);
    return fails != 0;
}
