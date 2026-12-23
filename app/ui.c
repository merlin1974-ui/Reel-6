/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* AMB-1 UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   keys           the scale: each key adds or removes its note from the pool (the root stays)
 *   PLAY           the garden grows / rests        ARP   the next chord, now
 *   REC            FREEZE: the chord holds, the reverb rings on    OCT- / OCT+   the bells' octave
 *   ENV            the pad's colour: Rhodes / Voices (lit: Voices), kept with the piece
 *   SELECT tempo   ALGORITHM mode (loads a pool)   PRESETS the piece (Root is on the Setup page)
 *   HOME SEQ FX SEL GLO   the pages: LAYERS, MOTION, SPACE, TONE, SETUP (EDIT steps through them)
 *   KNOB 1-4       the page's four values
 *   SAVE           saves (it also saves by itself a few seconds after a change, while resting);
 *                  held 1.5 s: the piece back to its recipe */
#include "fastmath.h"

/* the pages, one a layer (a button each); SELECT steps through them in this order */
enum { V_GARDEN, V_PAD, V_BELLS, V_BASS, V_PULSE, V_SPACE, V_SETUP, V_ENV, V_LFO, V_OSC, V_MIX, V_FILT, NVIEWS };   /* from V_ENV: custom pieces only */
static const char *const VIEW_NAME[NVIEWS] = {"Garden", "Pad", "Bells", "Bass", "Pulse", "Space", "Setup", "", ""};
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_ENV, B_ARP, B_LFO, B_SEQ, B_FX, B_GLO, B_ENV, B_LFO, B_ARP, B_ARP, B_ARP};
/* the four knobs of each page: a parameter, or one of these; and what the knob is called there */
enum { K_LP = 40, K_US = 70, K_LEDS = 100, K_CPU, K_NONE };   /* K_LP + LP_*: the selected loop's setting, K_US + US_*: its User sound's (loops.h) */
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_TEMPO, P_EVOLVE, P_MOTION, P_DRIFT},
    {P_PAD, P_SWELL, P_BRIGHT, P_PADTONE},
    {P_BELLS, P_DENSITY, P_BTONE, P_BOCT},
    {P_BASS, P_BASSOCT, P_GLIDE, P_FIFTH},
    {P_PULSE, P_HITS, P_SWING, P_HATS},
    {P_ECHO, P_ETIME, P_REVERB, P_SIZE},
    {P_ROOT, P_TUNE, P_MIDI, K_LEDS},
    {K_NONE, K_NONE, K_NONE, K_NONE},
    {K_NONE, K_NONE, K_NONE, K_NONE},
};
static const char *const KNOB_LABEL[NVIEWS][4] = {
    {"Tempo", "Evolve", "Motion", "Drift"},
    {"Level", "Swell", "Bright", "Colour"},
    {"Level", "Density", "Tone", "Octave"},
    {"Level", "Octave", "Glide", "Fifth"},
    {"Level", "Hits", "Swing", "Hats"},
    {"Echo", "Echo time", "Reverb", "Size"},
    {"Root", "Tune", "MIDI out", "Lights"},
    {"", "", "", ""},
    {"", "", "", ""},
};
/* a custom piece: the layers' buttons open the selected loop's pages (ENV and LFO two each: again for the envelope, the LFO), and one with AMB-1's own four layers */
static const char *const VIEW_NAME_C[NVIEWS] = {"Garden", "Loop", "Tone", "Take", "Layers", "Space", "Setup", "Envelope", "LFO", "Osc", "Mix", "Filter"};
static const uint8_t VIEW_KNOB_C[NVIEWS][4] = {
    {P_TEMPO, P_EVOLVE, P_MOTION, P_DRIFT},
    {K_LP + LP_LEVEL, K_LP + LP_SOUND, K_LP + LP_LEN, K_LP + LP_OCT},
    {K_LP + LP_TONE, K_LP + LP_SPEED, K_LP + LP_PAN, K_LP + LP_SPACE},
    {K_LP + LP_EVOLVE, K_LP + LP_FOLLOW, K_LP + LP_SNAP, K_LP + LP_DENS},
    {P_PAD, P_BELLS, P_BASS, P_PULSE},
    {P_ECHO, P_ETIME, P_REVERB, P_SIZE},
    {P_ROOT, P_TUNE, P_MIDI, K_LEDS},
    {K_LP + LP_ATT, K_LP + LP_DEC, K_LP + LP_SUS, K_LP + LP_REL},
    {K_LP + LP_LRATE, K_LP + LP_LDEPTH, K_LP + LP_LSHAPE, K_LP + LP_LDEST},
    {K_US + US_W1, K_US + US_W2, K_US + US_TUNE, K_US + US_DETUNE},
    {K_US + US_BAL, K_US + US_FM, K_US + US_NOISE, K_US + US_DRIVE},
    {K_US + US_CUT, K_US + US_RESO, K_US + US_SWEEP, K_US + US_TIME},
};
static const char *const KNOB_LABEL_C[NVIEWS][4] = {
    {"Tempo", "Evolve", "Motion", "Drift"},
    {"Level", "Sound", "Beats", "Octave"},
    {"Tone", "Speed", "Pan", "Space"},
    {"Evolve", "Notes", "Snap", "Density"},
    {"Pad", "Bells", "Bass", "Pulse"},
    {"Echo", "Echo time", "Reverb", "Size"},
    {"Root", "Tune", "MIDI out", "Lights"},
    {"Attack", "Decay", "Sustain", "Release"},
    {"Rate", "Depth", "Shape", "Target"},
    {"Wave 1", "Wave 2", "Tune 2", "Detune"},
    {"Balance", "FM", "Noise", "Drive"},
    {"Cutoff", "Reso", "Sweep", "Time"},
};
/* the pages in SELECT's order; the User sound's three only where the loop has one (user_now, below) */
static const uint8_t VIEW_ORDER_C[NVIEWS] = {V_GARDEN, V_PAD, V_ENV, V_BELLS, V_OSC, V_MIX, V_FILT, V_BASS, V_LFO, V_PULSE, V_SPACE, V_SETUP};
static user_t *user_now(void);
static int nviews(void) { return !is_custom() ? V_ENV : user_now() ? NVIEWS : NVIEWS - 3; }
static int view_at(int i) { return !is_custom() ? i : VIEW_ORDER_C[i > 3 && !user_now() ? i + 3 : i]; }
static int view_place(int v)
{
    int i;
    for (i = 0; i < nviews() - 1 && view_at(i) != v; i++)
        ;
    return i;
}
#define VN (is_custom() ? VIEW_NAME_C : VIEW_NAME)
#define VK (is_custom() ? VIEW_KNOB_C : VIEW_KNOB)
#define KL (is_custom() ? KNOB_LABEL_C : KNOB_LABEL)

/* the screen's colours: the cover of Ambient 1: Music for Airports (1978), as the web app and the site.
 * The map's paper, its ink; the land's greens for the pad (the chord) and the scale, its rivers for the
 * bells; the bass and the pulse in darker inks. Each layer has a pale tint for the shapes at rest. */
#define K_BG RGB(222, 227, 233)
#define K_PANEL RGB(246, 249, 252)
#define K_LINE RGB(174, 185, 198)
#define K_DIM RGB(84, 97, 113)
#define K_TEXT RGB(16, 24, 36)
#define K_ACC RGB(20, 98, 184)          /* the accent: the page, the knob being turned, a message's word */
#define K_BELL RGB(52, 138, 212)
#define K_BELL_T RGB(170, 206, 236)
#define K_PAD RGB(52, 92, 146)
#define K_PAD_T RGB(178, 197, 222)
#define K_PULSE RGB(58, 66, 80)
#define K_PULSE_T RGB(192, 199, 209)
#define K_BASS RGB(102, 122, 150)
#define K_BASS_T RGB(202, 211, 223)
#define K_FROST RGB(0, 146, 186)
#define K_FROST_T RGB(166, 214, 230)

static struct {
    uint8_t view;
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last knob turn */
    uint8_t help;                      /* a button's card is up: the button + 1 */
    uint8_t reset_done;                /* SAVE held: the piece went back to its recipe this hold */
    uint8_t dirty;                     /* the project changed since the last save */
    uint32_t act_t, saved_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[3];                   /* what each band shows: redrawn when it changes */
    uint8_t loop;                      /* a custom piece: the selected loop */
    uint8_t part;                      /* the eight pieces: the layer whose sound the keys play (V_PAD ..) */
    int8_t oct;                        /* the keys' octave when they play */
    uint8_t knote[NKEYS];              /* each held key's note + 1 as it was struck; 0: it struck none */
    uint8_t full;                      /* en_lp_full as last seen */
    uint32_t edits;                    /* en_lp_edits as last copied */
    uint32_t live;                     /* the keys' sound as last sent (hash) */
} ui;

/* the screen reader (announce.c; speak() below): a message went to it this frame, so speak() leaves what it
 * changed be; and the transport as last said (PLAY says its own: the engine takes it a block later) */
static uint8_t sp_said;
static struct {
    uint8_t playing;
    uint32_t play_t;                   /* when PLAY (or the start) set it: the engine catches up within ms */
} sp_tp;
static void sp_piece(void);
static uint32_t hash(uint32_t h, uint32_t v);
static void msg_text(const char *a, const char *b, char *t)   /* the message as a reader gets it: "a b" */
{
    uint32_t i, k = 0;
    for (i = 0; i < 23u && a && a[i]; i++)
        t[k++] = a[i];
    if (b && b[0])
        t[k++] = ' ';
    for (i = 0; i < 23u && b && b[i]; i++)
        t[k++] = b[i];
    while (k && t[k - 1] == '.')               /* "UPDATE MODE IN 3..": the dots are for the eye */
        k--;
    t[k] = 0;
}
/* a message for a moment in the header; flags: how a screen reader gets it (0: the caller tells it) */
static void say_as(const char *a, const char *b, uint32_t flags)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (flags && ann_on()) {
        msg_text(a, b, t);
        ann_say(t, 0, flags);
        sp_said = 1;
    }
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void mark_dirty(void) { ui.dirty = 1; }
int ui_dirty(void) { return ui.dirty != 0; }

static int pool_count(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}
static uint32_t pool_abs(void)                 /* the pool as absolute pitch classes */
{
    uint32_t p = proj.pool, r = (uint32_t)proj.par[P_ROOT];
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}
static const char *mode_name(void)
{
    return proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom";
}

/* ------------------------------------------------------------ values --- */
static user_t *user_now(void)                    /* the selected loop's User sound; 0: it has another */
{
    int k = is_custom() ? cust_now()->lp[ui.loop].par[LP_SOUND] : 0;
    return IS_USER(k) ? &users.u[k - IN_USER1] : 0;
}
/* the sounds in the knob's order, by kind */
static const uint8_t SOUND_ORDER[IN_N] = {IN_RHODES, IN_PIANO, IN_ORGAN, IN_VOICES, IN_STRINGS, IN_FLUTE,
                                          IN_VELVET, IN_HALO, IN_SHIMMER, IN_DRONE, IN_PLUCK, IN_KALIMBA, IN_BELL, IN_BOWL,
                                          IN_BASS, IN_SUB, IN_THUMP, IN_HATS, IN_CHIMES, IN_BIRDS, IN_WIND, IN_WATER, IN_VINYL, IN_HISS,
                                          IN_USER1, IN_USER1 + 1, IN_USER1 + 2, IN_USER1 + 3, IN_USER1 + 4, IN_USER1 + 5,
                                          IN_USER1 + 6, IN_USER1 + 7};
static int sound_place(int k)
{
    int i;
    for (i = 0; i < IN_N - 1 && SOUND_ORDER[i] != k; i++)
        ;
    return i;
}
static const char *sound_kind(int k)
{
    int i = sound_place(k);
    return i < 4 ? "KEYS" : i < 6 ? "ORCHESTRA" : i < 10 ? "PADS" : i < 14 ? "STRUCK" : i < 18 ? "LOW & DRUMS" : i < 22 ? "NATURE" :
           i < 24 ? "LO-FI" : "YOURS";
}
static const int8_t *sound_env(int k) { return IS_USER(k) ? users.u[k - IN_USER1].env : EN_INST_ENV[k]; }

static int is_us(int k) { return k >= K_US && k < K_US + US_NPAR; }
static int is_lp(int k) { return k >= K_LP && k < K_LP + LP_NPAR; }
static int knob_get(int k)
{
    if (k < P_NPARAMS)
        return proj.par[k];
    if (k == K_LP + LP_SPEED)
        return cust_now()->lp[ui.loop].speed;
    if (is_us(k))
        return user_now() ? user_now()->par[k - K_US] : 0;
    if (is_lp(k))
        return cust_now()->lp[ui.loop].par[k - K_LP];
    if (k == K_LEDS)
        return proj.leds;
    if (k == K_CPU)
        return (int)plat_cpu_pct();
    return 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    if (k < P_NPARAMS) {
        *lo = en_param_info(k)->lo;
        *hi = en_param_info(k)->hi;
    } else if (k == K_LP + LP_SPEED) {
        *lo = LP_SPEED_MIN;
        *hi = LP_SPEED_MAX;
    } else if (is_us(k)) {
        *lo = EN_US_INFO[k - K_US].lo;
        *hi = EN_US_INFO[k - K_US].hi;
    } else if (is_lp(k)) {
        *lo = EN_LP_INFO[k - K_LP].lo;
        *hi = EN_LP_INFO[k - K_LP].hi;
    } else {
        *lo = 0;
        *hi = k == K_LEDS ? 2 : k == K_CPU ? 100 : 0;
    }
}
static const char *knob_name(int k)
{
    if (k < P_NPARAMS)
        return en_param_info(k)->name;
    return k == K_LEDS ? "Lights" : k == K_CPU ? "CPU" : "";
}
static void knob_text(int k, char *b)
{
    int v = knob_get(k);
    if (k < P_NPARAMS) {
        en_param_text(k, v, b);
    } else if (is_us(k)) {
        en_us_text(k - K_US, v, b);
    } else if (is_lp(k)) {
        en_lp_text(k - K_LP, v, b);
    } else if (k == K_LEDS) {                    /* On: the keys, and the unlit buttons glow; Keys: no glow */
        const char *n = v == 2 ? "Keys" : v ? "On" : "Off";
        while ((*b++ = *n++))
            ;
    } else if (k == K_CPU) {
        itoa_u((uint32_t)v, b);
        while (*b)
            b++;
        *b++ = '%';
        *b = 0;
    } else {
        b[0] = 0;
    }
}

static void knob_set(int k, int v)
{
    int lo, hi;
    if (k == K_CPU || k == K_NONE)
        return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == knob_get(k))
        return;
    if (k < P_NPARAMS) {
        proj.par[k] = (int16_t)v;
        en_set(k, v);
    } else if (is_us(k)) {                       /* (the engine reads it where it is) */
        if (!user_now())
            return;
        user_now()->par[k - K_US] = (int8_t)v;
        users_dirty = 1;
    } else if (is_lp(k)) {
        if (k == K_LP + LP_SPEED)
            cust_now()->lp[ui.loop].speed = (uint16_t)v;
        else
            cust_now()->lp[ui.loop].par[k - K_LP] = (int8_t)v;
        cust_dirty |= (uint8_t)(1u << (proj.piece - EN_NPIECES));
        en_lp_set(ui.loop, k - K_LP, v);
        if (k == K_LP + LP_SOUND)                /* another instrument comes with its own envelope */
            for (lo = 0; lo < 4; lo++) {
                cust_now()->lp[ui.loop].par[LP_ATT + lo] = sound_env(v)[lo];
                en_lp_set(ui.loop, LP_ATT + lo, sound_env(v)[lo]);
            }
        if (k == K_LP + LP_SOUND)
            say(sound_kind(v), EN_INST_NAME[v]);
        if (k >= K_LP + LP_ATT && k <= K_LP + LP_REL && user_now()) {     /* a User sound remembers its envelope */
            user_now()->env[k - K_LP - LP_ATT] = (int8_t)v;
            users_dirty = 1;
        }
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    }
    mark_dirty();
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small
 * corrections stay exact; a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100.
 * Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

/* a loop's speed, by ear: each step the same ratio (about 3 percent), stopping at half, one and two times on the way */
static int speed_step(int v, int32_t steps)
{
    static const int STOP[3] = {500, 1000, 2000};
    int w = (int)((float)v * fm_exp2f((float)steps * (1.0f / 24.0f)) + 0.5f), i;
    if (w == v)
        w += steps > 0 ? 1 : -1;
    for (i = 0; i < 3; i++)
        if ((v < STOP[i] && w > STOP[i]) || (v > STOP[i] && w < STOP[i]))
            return STOP[i];
    return w;
}

static void turn(int role, int k, int32_t e, int fine)     /* fine (HOME held): the smallest step a click, however quick */
{
    int lo, hi;
    if (!e || k == K_NONE || k == K_CPU)
        return;
    knob_range(k, &lo, &hi);
    if (k == K_LP + LP_SOUND) {
        lo = sound_place(knob_get(k)) + e;
        knob_set(k, SOUND_ORDER[lo < 0 ? 0 : lo >= IN_N ? IN_N - 1 : lo]);
    } else if (fine)
        knob_set(k, knob_get(k) + e);
    else if (k == K_LP + LP_SPEED)
        knob_set(k, speed_step(knob_get(k), accel(role, e, 100)));
    else
        knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* ------------------------------------------------------------- the pool --- */
static void toggle_note(int pc)                 /* a key: its note in or out of the scale */
{
    int rel = (pc - proj.par[P_ROOT] + 12) % 12;
    uint32_t p = proj.pool ^ (1u << rel);
    if (rel == 0) {
        warn("THE ROOT STAYS", "(SETUP)");
        return;
    }
    if (pool_count(p) < 3) {
        warn("3 NOTES", "AT LEAST");
        return;
    }
    proj.pool = (uint16_t)p;
    en_pool(p);
    say(p >> rel & 1u ? "ADDED" : "REMOVED", EN_NOTE_NAME[pc]);
    mark_dirty();
}

static void set_mode(int m)
{
    m = (m % EN_NMODES + EN_NMODES) % EN_NMODES;
    proj.par[P_MODE] = (int16_t)m;
    proj.pool = EN_MODE_POOL[m];
    en_set(P_MODE, m);
    en_pool(proj.pool);
    say("MODE", EN_MODE_NAME[m]);
    mark_dirty();
}

/* ------------------------------------------------- the keys, the loops --- */
static uint8_t *keys_mode(void) { return &proj.keys[is_custom()]; }
static int keys_play(void) { return *keys_mode(); }

static void keys_up(void)                        /* every held key's note let go */
{
    int i;
    for (i = 0; i < NKEYS; i++)
        if (ui.knote[i]) {
            en_note(ui.knote[i] - 1, 0);
            ui.knote[i] = 0;
        }
}

static void set_keys(int play)
{
    keys_up();
    *keys_mode() = (uint8_t)play;
    mark_dirty();
}

/* what the keys sound like: in a custom piece the selected loop's instrument (the engine has it); in the eight, the
 * layer whose page was open last, as the piece has it */
static void live_sound(void)
{
    int v[3] = {IN_RHODES, proj.par[P_BRIGHT], 0};         /* sound, tone, octave */
    uint32_t h;
    if (ui.view >= V_PAD && ui.view <= V_PULSE)
        ui.part = ui.view;
    if (is_custom()) {
        h = 1u + ui.loop;
        if (h != ui.live)
            en_lp_sel(ui.loop);
        ui.live = h;
        return;
    }
    switch (ui.part) {
    case V_BELLS: v[0] = IN_BELL; v[1] = proj.par[P_BTONE]; break;
    case V_BASS: v[0] = IN_BASS; v[1] = 25; v[2] = proj.par[P_BASSOCT] - 1; break;
    case V_PULSE: v[0] = IN_THUMP; v[1] = 35; break;
    default: v[0] = proj.par[P_PADTONE] ? IN_VOICES : IN_RHODES; break;
    }
    h = hash(hash(2166136261u, (uint32_t)v[0] | (uint32_t)v[1] << 8), (uint32_t)v[2]) | 0x100u;
    if (h == ui.live)
        return;
    ui.live = h;
    en_lp_sel(LP_LIVE);
    en_lp_set(LP_LIVE, LP_SOUND, v[0]);
    en_lp_set(LP_LIVE, LP_TONE, v[1]);
    en_lp_set(LP_LIVE, LP_OCT, v[2]);
}

static int play_note(int n, int vel)             /* a note of the keys (or MIDI); the one that sounds */
{
    n = n < 0 ? 0 : n > 127 ? 127 : n;
    if (vel && !is_custom() && ui.part == V_PULSE)   /* the pulse: the thump low, the hats from F4 up */
        en_lp_set(LP_LIVE, LP_SOUND, n < 65 ? IN_THUMP : IN_HATS);
    en_note(n, vel);
    return n;
}

static void loops_sync(void)                     /* the loops as the engine has them (recorded, grown) into the project */
{
    uint32_t e = en_lp_edits;
    if (en_lp_full != ui.full) {
        ui.full = en_lp_full;
        warn("LOOP FULL", "48 NOTES");
    }
    if (e == ui.edits)
        return;
    if (is_custom()) {
        if (!en_lp_get(cust_now()->lp))
            return;                              /* a load is on its way: next frame */
        cust_dirty |= (uint8_t)(1u << (proj.piece - EN_NPIECES));
        mark_dirty();
    }
    ui.edits = e;
}

static void say_loop(const char *what, int l)    /* "UNDO LOOP 2" */
{
    char t[8] = "LOOP 1";
    t[5] = (char)('1' + l);
    say(what, t);
}

static void set_loop(int l)
{
    char t[8] = "LOOP 1";
    ui.loop = (uint8_t)((l % LP_N + LP_N) % LP_N);
    t[5] = (char)('1' + ui.loop);
    say(t, EN_INST_NAME[cust_now()->lp[ui.loop].par[LP_SOUND]]);
    ui.touched = -1;
}

static void set_piece(int i)                    /* the piece playing kept as it is; piece i as it was left */
{
    loops_sync();
    keys_up();
    project_piece(i);
    project_apply();
    if (ui.view >= V_ENV && !is_custom())        /* (pages only custom pieces have) */
        ui.view = ui.view == V_ENV ? V_PAD : ui.view == V_LFO ? V_BASS : V_BELLS;
    en_seed(plat_ms());
    en_regrow();
    say_as("PIECE", piece_name(proj.piece), 0);
    sp_piece();                                  /* a screen reader: the piece with its key and tempo */
    mark_dirty();
}

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touched = -1;
}

static void freeze(void)
{
    say("FREEZE", en_frozen ? "OFF" : "ON");
    en_freeze(!en_frozen);                       /* the engine takes it at its next block */
}

static void record(void)                         /* a custom piece: over the selected loop, until REC again */
{
    if (en_lp_recording) {
        en_lp_rec(0);
        say_loop("RECORDED", ui.loop);
        return;
    }
    if (!keys_play())
        set_keys(1);
    if (!en_playing) {
        sp_tp.playing = 1;
        sp_tp.play_t = plat_ms();
    }
    live_sound();
    en_lp_rec(1);
    say_loop("RECORDING", ui.loop);
}

static int with_home(int b)                      /* HOME held and button b pressed; 0: nothing special */
{
    switch (b) {
    case B_EDIT:
        set_keys(!keys_play());
        say("KEYS", keys_play() ? "PLAY" : "THE SCALE");
        return 1;
    case B_REC: freeze(); return 1;
    case B_OCTDN:
        if (!is_custom())
            return 0;
        if (en_lp_undo_l < 0) {
            warn("NOTHING", "TO UNDO");
        } else {
            say_loop("UNDO", en_lp_undo_l);
            en_lp_undo();
        }
        return 1;
    case B_OCTUP:
        if (!is_custom())
            return 0;
        en_seed(plat_ms());
        en_lp_grow(ui.loop);
        say_loop("GROWN", ui.loop);
        return 1;
    case B_SAVE:
        if (!is_custom())
            return 0;
        en_lp_clear(ui.loop);
        say_loop("CLEARED", ui.loop);
        return 1;
    default: return 0;
    }
}

static void button(int b)
{
    int v;
    for (v = 0; v < NVIEWS; v++)                 /* a page's button: its page */
        if (VIEW_BTN[v] == b) {
            if (is_custom() && b == B_ARP && ui.view >= V_OSC) {     /* Osc, Mix, Filter, and round to Tone */
                v = ui.view == V_FILT ? V_BELLS : ui.view + 1;
            } else if (is_custom() && v == V_BELLS && ui.view == V_BELLS) {
                if (user_now())
                    v = V_OSC;
                else
                    warn("SOUND DESIGN", "USER 1-8");
            }
            if (is_custom() && v == ui.view && (v == V_PAD || v == V_BASS))
                v = v == V_PAD ? V_ENV : V_LFO;  /* again: the button's other page */
            set_view(v);
            return;
        }
    switch (b) {
    case B_EDIT:
        en_next();
        say("NEXT CHORD", en_playing ? "ON THE BAR" : 0);
        break;
    case B_PLAY:
        sp_tp.playing = !en_playing;
        sp_tp.play_t = plat_ms();
        if (en_playing) {
            en_play(0);
            say("RESTING", 0);
        } else {
            en_seed(plat_ms());
            en_play(1);
            say("GROWING", 0);
        }
        break;
    case B_REC:
        if (is_custom())
            record();
        else
            freeze();
        break;
    case B_OCTDN: case B_OCTUP:
        if (keys_play() || is_custom()) {        /* the keys' own octave */
            char t[4] = "+0";
            int o = ui.oct + (b == B_OCTUP ? 1 : -1);
            ui.oct = (int8_t)(o < -2 ? -2 : o > 2 ? 2 : o);
            t[0] = ui.oct < 0 ? '-' : '+';
            t[1] = (char)('0' + (ui.oct < 0 ? -ui.oct : ui.oct));
            say("KEYS OCTAVE", ui.oct ? t : "0");
            break;
        }
        knob_set(P_BOCT, proj.par[P_BOCT] + (b == B_OCTUP ? 1 : -1));
        {
            char t[8];
            en_param_text(P_BOCT, proj.par[P_BOCT], t);
            say("BELL OCTAVE", t);
        }
        break;
    case B_SAVE:
        if (project_save() == 0) {
            ui.dirty = 0;
            say("SAVED", 0);
        } else {
            warn("NOT SAVED", "FLASH ERROR");
        }
        break;
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): channel 1 notes add or remove their note from the scale; clock and
 * start / stop drive the grid */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt, 0)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        else if (keys_play() && (st == 0x90u || st == 0x80u))
            play_note((int)n, st == 0x90u ? (int)v : 0);
        else if (st == 0x90u && v)
            toggle_note((int)(n % 12u));
    }
}

/* HELP CARDS (X0X's): hold one button alone for HELP_HOLD and a card says what it does. A key, a
 * turn or another button puts it away; letting go after its card does nothing else. PLAY acts on
 * its press, and SEL has no job here: neither has a card. */
#define HELP_HOLD 900u
#define RESET_HOLD 1500u
static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0)
            ui.help = 0;
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys)
        return;
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && i != B_PLAY && i != B_SEL && !(ui.btn_used & btn) && now - ui.down_t[i] >= HELP_HOLD &&
            (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                  /* its release now does nothing */
        }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys, ch, i;
    int32_t e;
    touch_poll();                                /* the keys with their velocities (lib/touch.h) */
    keys = touch_keys();
    loops_sync();
    live_sound();
    if (ui.view >= V_OSC && !user_now())         /* another loop, without a User sound */
        set_view(V_BELLS);
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SAVE)
                ui.reset_done = 0;
            if ((btn >> B_HOME & 1u) && i != B_HOME && with_home((int)i))
                ui.btn_used |= m | 1u << B_HOME;
            else if (i == B_PLAY)              /* transport on the press */
                button((int)i);
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++) {                /* key 0 is F3 */
        if (!(ch >> i & 1u))
            continue;
        if (ui.knote[i]) {                       /* let go, or (a bounce) struck again */
            play_note(ui.knote[i] - 1, 0);
            ui.knote[i] = 0;
        }
        if (!(keys >> i & 1u))
            continue;
        if (keys_play()) {
            int v = touch_vel(i);
            ui.knote[i] = (uint8_t)(1 + play_note(53 + (int)i + 12 * ui.oct, v ? v : 90));
        } else {
            toggle_note((int)((5u + i) % 12u));
        }
    }
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    midi_in();
    if ((e = plat_enc(EN_SELECT)) != 0) {        /* SELECT: the pages; with HOME held, the tempo */
        if (btn >> B_HOME & 1u) {
            turn(EN_SELECT, P_TEMPO, e, 0);
            ui.btn_used |= 1u << B_HOME;
            if (ui.view == V_GARDEN) {           /* Tempo is the Garden's first knob */
                ui.touched = 0;
                ui.touch_until = plat_ms() + 1200u;
            } else {
                char t[8];
                itoa_u((uint32_t)proj.par[P_TEMPO], t);
                say("TEMPO", t);
            }
        } else {
            int v = view_place(ui.view) + (e > 0 ? 1 : -1);
            if (v >= 0 && v < nviews())
                set_view(view_at(v));
        }
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (!is_custom()) {
            set_mode(proj.par[P_MODE] + (e > 0 ? 1 : -1));
        } else if (btn >> B_HOME & 1u) {         /* a custom piece: the loops; with HOME held, the mode */
            set_mode(proj.par[P_MODE] + (e > 0 ? 1 : -1));
            ui.btn_used |= 1u << B_HOME;
        } else {
            set_loop(ui.loop + (e > 0 ? 1 : -1));
        }
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        set_piece(proj.piece + (e > 0 ? 1 : -1));
        ui.turn_t = plat_ms();
    }
    if ((btn >> B_SAVE & 1u) && !(btn >> B_HOME & 1u) && !ui.reset_done && plat_ms() - ui.down_t[B_SAVE] > RESET_HOLD) {
        ui.reset_done = 1;                     /* held: the piece back to its recipe (not saved) */
        ui.btn_used |= 1u << B_SAVE;
        ui.help = 0;
        project_piece_reset();
        project_apply();
        en_regrow();
        say(is_custom() ? "AS SAVED" : "RESET", piece_name(proj.piece));
        mark_dirty();
    }
    for (i = 0; i < 4; i++)
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, VK[ui.view][i], e, (int)(btn >> B_HOME & 1u));
            if (btn >> B_HOME & 1u)
                ui.btn_used |= 1u << B_HOME;
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    help_tick(btn, keys);
}

/* ------------------------------------------------------------- screen --- */
/* three bands: the header (28 px), the garden (144), the knobs (68) */
#define HDR_H 28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y 172
#define KNB_H 68

static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* a rectangle with rounded corners (radius r, up to 6) */
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* a filled circle of radius r (0..6) centred on (cx, cy): HW[r][d] is the half width d rows from the middle */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {{0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0},
                                     {6, 6, 5, 5, 4, 3, 0}};
    int32_t j;
    if (r <= 0) {
        cv_rect(cx, cy, 1, 1, c);
        return;
    }
    if (r > 6)
        r = 6;
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* anti-aliased drawing (X0X's): a pixel blended over the canvas, a disc, and a knob's ring */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            px_blend(x, y, c, (uint32_t)(fm_clampf(r - d + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f));
        }
}

/* atan2 in turns, 0..1 from +x going clockwise on screen (y down) */
static float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;   /* atan on [0, 1] */
    if (ay > ax)
        r = 1.57079637f - r;
    if (x < 0.0f)
        r = FM_PI - r;
    if (y < 0.0f)
        r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

/* a knob: a 270-degree track from 7:30 to 4:30, anti-aliased, round ends; the value filled from
 * the start (or from the top, for a centred value) and a round handle */
static void arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, uint16_t bg, int bipolar)
{
    const float th = 3.4f, a0 = 0.375f, sweep = 0.75f;
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f, fx = (float)cx + 0.5f, fy = (float)cy + 0.5f, lo, hi;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f;
    hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            float dx = (float)x, dy = (float)y, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f)
                t += 1.0f;
            t /= sweep;
            if (t > 1.0f)
                continue;
            px_blend(cx + x, cy + y, (t >= lo && t <= hi) ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
        }
    {
        float e0 = a0 * FM_TWO_PI, e1 = (a0 + sweep) * FM_TWO_PI, ev = (a0 + sweep * v) * FM_TWO_PI;
        float el = (a0 + sweep * lo) * FM_TWO_PI;
        disc(fx + fm_cosf(e0) * rm - 0.5f, fy + fm_sinf(e0) * rm - 0.5f, th * 0.5f, lo <= 0.0f && hi > 0.0f ? fill : track);
        disc(fx + fm_cosf(e1) * rm - 0.5f, fy + fm_sinf(e1) * rm - 0.5f, th * 0.5f, hi >= 1.0f ? fill : track);
        if (hi > lo)
            disc(fx + fm_cosf(el) * rm - 0.5f, fy + fm_sinf(el) * rm - 0.5f, th * 0.5f, fill);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, bg);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 0.6f, fill);
    }
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r, g, bl;
    if (t <= 0)
        return a;
    if (t >= 16)
        return b;
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16;
    g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int q16(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 16 : (int)(x * 16.0f + 0.5f); }

static void tag(int32_t *x, const char *s, uint16_t bg, uint16_t fg)
{
    int32_t w = text_w(&FONT_XS, s) + 10;
    cv_round(*x, 6, w, 16, 6, bg);
    cv_text(*x + 5, 7, &FONT_XS, s, fg);
    *x += w + 4;
}

/* the battery (plat_battery): 0 (low) .. 3 bars, 4 a USB host powers the FM-1, -1 not read yet. The
 * simulator's "battery N" (host.c) stands in for it */
#ifdef PLAT_HOST
static int8_t batt_host = -2;                  /* -2: plat_battery's */
static int batt(void) { return batt_host > -2 ? batt_host : plat_battery(); }
#else
#define batt() plat_battery()
#endif
#define K_LOW RGB(196, 84, 52)                 /* the battery at one bar or none */
#define BATT_W 20                              /* the body 18 wide and its nub */
/* lying down at the header's right, its middle on the beat light's: three bars, rust at one or none; a
 * bolt instead on USB power; nothing until it is read */
static void draw_batt(int32_t x, int b)
{
    static const int8_t BOLT[7][2] = {{10, 2}, {9, 2}, {8, 2}, {7, 5}, {9, 2}, {8, 2}, {7, 2}};
    uint16_t c = b <= 1 ? K_LOW : K_DIM;
    int i;
    cv_round(x, 9, 18, 10, 2, c);
    cv_rect(x + 1, 10, 16, 8, K_BG);
    cv_rect(x + 18, 12, 2, 4, c);
    if (b == 4) {
        for (i = 0; i < 7; i++)
            cv_rect(x + BOLT[i][0], 10 + i, BOLT[i][1], 1, K_TEXT);
        return;
    }
    for (i = 0; i < b && i < 3; i++)
        cv_rect(x + 2 + i * 5, 11, 4, 6, b <= 1 ? K_LOW : K_PAD);
}
static const char *batt_words(int b)
{
    static const char *const W[5] = {"Battery low", "Battery one third", "Battery two thirds", "Battery full",
                                     "On USB power"};
    return b >= 0 && b <= 4 ? W[b] : 0;
}

/* the header: the piece in a tag, its root and mode; on the right, the battery, the tempo with a slow
 * beat light (a play triangle while resting) and a dot while there is something unsaved. Messages take
 * its place for a moment. */
static void draw_header(void)
{
    char t[24];
    int msg = plat_ms() < ui.msg_until;
    uint32_t h = hash(hash(hash(2166136261u, proj.piece | (uint32_t)proj.par[P_ROOT] << 8 | (uint32_t)proj.pool << 12),
                           en_playing | ui.dirty << 4 | (uint32_t)msg << 5 | (uint32_t)en_ext << 6 | (uint32_t)proj.par[P_MODE] << 8),
                      (uint32_t)proj.par[P_TEMPO] | (ui.view == V_SETUP ? plat_cpu_pct() << 8 : 0u) |
                      (uint32_t)(batt() + 1) << 24);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    if (en_playing)
        h = hash(h, (en_bars / 4u) & 1u);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], K_ACC);
    } else {
        int32_t x = 232, w;
        if (batt() >= 0) {
            x -= BATT_W;
            draw_batt(x, batt());
            x -= 6;
        }
        if (ui.dirty) {                            /* unsaved */
            cv_round(x - 5, 12, 5, 5, 2, K_DIM);
            x -= 11;
        }
        if (en_ext) {
            t[0] = 'E';
            t[1] = 'X';
            t[2] = 'T';
            t[3] = 0;
        } else {
            itoa_u((uint32_t)proj.par[P_TEMPO], t);
        }
        if (ui.view == V_SETUP) {                 /* Setup: the audio load too */
            char c[12] = "CPU ";
            itoa_u(plat_cpu_pct(), c + 4);
            x -= text_w(&FONT_XS, c);
            cv_text(x, 8, &FONT_XS, c, K_DIM);
            x -= 10;
        }
        x -= text_w(&FONT_S, t);
        cv_text(x, 6, &FONT_S, t, en_playing ? K_TEXT : K_DIM);
        x -= 16;
        if (en_playing) {                         /* a slow beat light */
            int on = ((en_bars / 4u) & 1u) == 0u;
            cv_round(x, 9, 10, 10, 5, on ? K_PAD : K_PAD_T);
        } else {
            int32_t j;                            /* resting: a play triangle */
            for (j = 0; j < 5; j++)
                cv_rect(x + 2 + j, 9 + j, 1, 11 - 2 * j, K_DIM);
        }
        w = text_w(&FONT_B, piece_name(proj.piece)) + 12;   /* the piece, in a coral tag */
        cv_round(4, 4, w, 20, 6, K_TEXT);
        cv_text(10, 6, &FONT_B, piece_name(proj.piece), K_BG);
        w += 10;                                  /* the root, then the mode, where they clear the right side */
        if (w + text_w(&FONT_XS, EN_NOTE_NAME[proj.par[P_ROOT]]) + 4 <= x) {
            w = cv_text(w, 8, &FONT_XS, EN_NOTE_NAME[proj.par[P_ROOT]], K_TEXT);
            if (w + 3 + text_w(&FONT_XS, mode_name()) + 4 <= x)
                cv_text(w + 3, 8, &FONT_XS, mode_name(), K_DIM);
        }
    }
    cv_blit(0, 0);
}

/* the garden: the scale as a ring of twelve, the chord lit in it; the four bell loops around it, each
 * a ring of its steps with its notes on it and its playhead going round; the three pulses on the
 * right, the four layers' levels on the left */
#define CX 120
#define CY 84
static const int32_t LOOP_R[EN_NLOOP] = {36, 43, 50, 57};

static void polar(int32_t cx, int32_t cy, float r, int i, int n, int32_t *x, int32_t *y)
{
    float a = (float)i * (FM_TWO_PI / (float)n);  /* step i of n, clockwise from the top */
    float sx = fm_sinf(a) * r, sy = fm_cosf(a) * r;
    *x = cx + (int32_t)(sx + (sx < 0.0f ? -0.5f : 0.5f));
    *y = cy - (int32_t)(sy + (sy < 0.0f ? -0.5f : 0.5f));
}

static const char *chord_now(char *nm)          /* the chord's name, as the garden shows it ("Em7") */
{
    int pcs[EN_NPAD + 1], k;
    pcs[0] = en_chord_root;
    for (k = 0; k < EN_NPAD; k++)
        pcs[k + 1] = en_chord[k] % 12;
    return en_chord_name(pcs, EN_NPAD + 1, nm);
}

static void draw_ring(void)
{
    uint32_t abs_pool = pool_abs(), chord = 0;
    int i, l;
    for (i = 0; i < EN_NPAD; i++)
        chord |= 1u << (en_chord[i] % 12u);
    for (l = 0; l < EN_NLOOP; l++) {
        int len = EN_LOOP_LEN[l], s, pos = en_loop_pos[l], g = q16(en_loop_glow[l]);
        for (s = 0; s < len; s++) {
            int32_t x, y;
            polar(CX, CY, (float)LOOP_R[l], s, len, &x, &y);
            if (en_loop_note[l][s] >= 0)
                cv_disc(x, y, 2, (s == pos && en_playing) ? mix(K_BELL, K_FROST, g / 2) : mix(K_BELL_T, K_BELL, 12));
            else
                cv_rect(x, y, 2, 2, K_LINE);
        }
        if (en_playing) {                        /* the playhead */
            int32_t x, y;
            polar(CX, CY, (float)LOOP_R[l], pos, len, &x, &y);
            cv_disc(x, y, 1 + g / 6, mix(K_DIM, K_BELL, g));
        }
    }
    for (i = 0; i < 12; i++) {                  /* the scale: C at the top */
        int32_t x, y;
        int in = (int)(abs_pool >> i & 1u), ch = (int)(chord >> i & 1u);
        polar(CX, CY, 24.0f, i, 12, &x, &y);
        if (i == proj.par[P_ROOT])
            cv_disc(x, y, 5, K_TEXT);           /* the root: ringed in ink */
        if (ch)
            cv_disc(x, y, 4, mix(K_PAD_T, K_PAD, 6 + q16(en_pad_level) * 10 / 16));
        else if (in)
            cv_disc(x, y, 3, mix(K_PAD_T, K_PAD, 7));
        else
            cv_disc(x, y, 1, K_LINE);
    }
    {   /* the chord's name, in the middle */
        char nm[16];
        chord_now(nm);
        if (text_w(&FONT_B, nm) <= 38)
            text_c(CX, CY - 8, &FONT_B, nm, en_frozen ? K_FROST : K_TEXT);
        else
            text_c(CX, CY - 6, &FONT_XS, nm, en_frozen ? K_FROST : K_TEXT);
    }
}

static void draw_meters(void)                    /* left: the four layers */
{
    static const uint16_t C[4] = {K_PAD, K_BELL, K_BASS, K_PULSE}, T[4] = {K_PAD_T, K_BELL_T, K_BASS_T, K_PULSE_T};
    float lv[4], bm = 0.0f, dm = 0.0f;
    int i;
    for (i = 0; i < EN_NLOOP; i++)
        bm = fm_maxf(bm, en_loop_glow[i]);
    for (i = 0; i < EN_NDRUM; i++)
        dm = fm_maxf(dm, en_drum_glow[i]);
    lv[0] = en_pad_level * (float)proj.par[P_PAD] * 0.01f;
    lv[1] = bm * (float)proj.par[P_BELLS] * 0.01f;
    lv[2] = en_bass_level * (float)proj.par[P_BASS] * 0.01f;
    lv[3] = dm * (float)proj.par[P_PULSE] * 0.01f;
    for (i = 0; i < 4; i++) {
        int32_t x = 10 + i * 11, h = (int32_t)(fm_clampf(lv[i], 0.0f, 1.0f) * 80.0f + 0.5f);
        cv_round(x, 46, 7, 86, 3, T[i]);
        if (h > 0)
            cv_round(x, 46 + 86 - h - 2, 7, h + 2, 3, C[i]);
    }
}

static void draw_pulse(void)                     /* right: the three Euclidean rings */
{
    int d;
    for (d = 0; d < EN_NDRUM; d++) {
        int32_t cx = 212, cy = 52 + d * 34, s, n = EN_DRUM_N[d];
        int g = q16(en_drum_glow[d]);
        uint32_t p = en_drum_pat[d];
        for (s = 0; s < n; s++) {
            int32_t x, y;
            int cur = en_playing && s == en_drum_pos[d];
            polar(cx, cy, 13.0f, s, n, &x, &y);
            if ((p >> s & 1u) && en_pulse_rest)   /* sitting a few bars out: faded */
                cv_disc(x, y, 2, K_LINE);
            else if (p >> s & 1u)
                cv_disc(x, y, cur ? 3 : 2, cur ? K_PULSE : mix(K_PULSE_T, K_PULSE, 10));
            else if (cur)
                cv_disc(x, y, 1, K_DIM);
            else
                cv_rect(x, y, 2, 2, K_LINE);
        }
        if (g)
            cv_disc(cx, cy, 1 + g / 4, mix(K_BG, K_PULSE, g));
    }
}

/* a button's card (help_tick): its name, then what it does, in the garden's place. A line starting with a
 * space goes on from the one before (a screen reader joins them: sp_line) */
#define HELP_LINES 4
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0;
#define L(t) (l[n++] = (t))
    if (is_custom()) {                           /* a custom piece: its own cards */
        switch (b) {
        case B_HOME: L("HOLD, AND PRESS EDIT: KEYS"); L("OCT-: UNDO  OCT+: GROW"); L("SAVE: CLEAR  REC: FREEZE"); L("SELECT: TEMPO  ALGO: MODE"); return n;
        case B_ENV: L("THE LOOP: LEVEL, SOUND,"); L("BEATS, OCTAVE"); L("AGAIN: ITS ENVELOPE"); return n;
        case B_ARP: L("THE LOOP'S TONE"); L("TONE, SPEED, PAN, SPACE"); L("HOME + KNOB: FINE STEPS"); L("AGAIN: USER SOUND DESIGN"); return n;
        case B_LFO: L("THE LOOP'S TAKE"); L("EVOLVE, NOTES, SNAP,"); L("DENSITY"); L("AGAIN: ITS LFO"); return n;
        case B_SEQ: L("AMB-1'S OWN LAYERS"); L("PAD, BELLS, BASS, PULSE"); return n;
        case B_REC: L("RECORDS THE KEYS"); L(" INTO THE LOOP"); L("AGAIN: DONE"); return n;
        case B_OCTDN: L("THE KEYS AN OCTAVE DOWN"); L("WITH HOME: UNDO"); L("WITH OCT+, 5 S: UPDATE MODE"); return n;
        case B_OCTUP: L("THE KEYS AN OCTAVE UP"); L("WITH HOME: GROW THE LOOP"); L("WITH OCT-, 5 S: UPDATE MODE"); return n;
        case B_SAVE: L("SAVES EVERYTHING"); L("KEEP HOLDING: THE PIECE"); L(" AS LAST SAVED"); L("WITH HOME: CLEAR THE LOOP"); return n;
        default: break;
        }
    }
    switch (b) {
    case B_HOME: L("THE GARDEN"); L("TEMPO, EVOLVE, MOTION, DRIFT"); L("+ SELECT: TEMPO"); L("+ EDIT: KEYS PLAY / SCALE"); break;
    case B_ENV: L("THE PAD"); L("LEVEL, SWELL, BRIGHT,"); L("COLOUR"); break;
    case B_ARP: L("THE BELLS"); L("LEVEL, DENSITY, TONE,"); L("OCTAVE"); break;
    case B_LFO: L("THE BASS"); L("LEVEL, OCTAVE, GLIDE, FIFTH"); break;
    case B_SEQ: L("THE PULSE"); L("LEVEL, HITS, SWING, HATS"); break;
    case B_FX: L("THE SPACE"); L("ECHO, ECHO TIME, REVERB,"); L("SIZE"); break;
    case B_GLO: L("SETUP"); L("ROOT, TUNE, MIDI OUT, LIGHTS"); break;
    case B_EDIT: L("THE NEXT CHORD,"); L("ON THE NEXT BAR"); break;
    case B_REC: L("FREEZE: THE CHORD HOLDS"); L(" AND THE REVERB RINGS ON"); L("AGAIN: THAW"); break;
    case B_OCTDN: L("THE BELLS AN OCTAVE DOWN"); L("WITH OCT+, 5 S: UPDATE MODE"); break;
    case B_OCTUP: L("THE BELLS AN OCTAVE UP"); L("WITH OCT-, 5 S: UPDATE MODE"); break;
    case B_SAVE: L("SAVES ALL THE PIECES"); L("KEEP HOLDING: THE PIECE"); L(" BACK TO ITS RECIPE"); break;
    default: break;
    }
#undef L
    return n;
}

static void draw_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    cv_round(16, 14, 208, 116, 6, K_PANEL);
    cv_round(16, 14, 208, 26, 6, K_TEXT);
    cv_rect(16, 34, 208, 6, K_TEXT);
    text_c(120, 18, &FONT_B, BTN_LABEL[ui.help - 1], K_BG);
    for (k = 0; k < n; k++)
        text_c(120, 56 + k * 20, &FONT_S, l[k] + (l[k][0] == ' '), K_TEXT);
}

/* a custom piece: the six loops as strips of tape, each its notes and its playhead; the selected one on a tint. Over
 * them the chord, what the keys do, and the way to the next chord */
#define TAPE_X 74
#define TAPE_W 136
static uint32_t loops_sig(uint32_t h)
{
    int l;
    for (l = 0; l < LP_N; l++) {
        const lp_t *o = en_lp(l);
        int len = o->par[LP_LEN] * LP_TPQ;
        h = hash(h, (uint32_t)(len ? en_lp_pos[l] * TAPE_W / len : 0) | (uint32_t)q16(en_lp_glow[l]) << 8 |
                        (uint32_t)(o->par[LP_SOUND] * 7 ^ o->par[LP_LEN]) << 13 | (uint32_t)o->n << 24);
    }
    return hash(hash(h, en_lp_edits), ui.loop | (uint32_t)en_lp_recording << 4 | (uint32_t)keys_play() << 5);
}

/* the Envelope page: the selected loop's attack, decay, sustain and release drawn, the part being turned in the accent */
static void draw_env(void)
{
    const int8_t *q = cust_now()->lp[ui.loop].par;
    const int w[4] = {4 + q[LP_ATT] * 52 / 100, 6 + q[LP_DEC] * 52 / 100, 40, 6 + q[LP_REL] * 52 / 100};
    const float sus = (float)q[LP_SUS] * 0.01f;
    char t[4] = "1";
    int part, j;
    int32_t x = 12, last = 134, tx;
    t[0] = (char)('1' + ui.loop);
    tx = cv_text(8, 2, &FONT_B, t, K_ACC);
    cv_text(tx + 6, 2, &FONT_B, EN_INST_NAME[q[LP_SOUND]], K_TEXT);
    for (part = 0; part < 4; part++) {
        const int hot = ui.touched == part && plat_ms() < ui.touch_until;
        const uint16_t c = hot ? K_ACC : K_PAD, f = mix(K_BG, c, hot ? 7 : 4);
        for (j = 0; j < w[part]; j++, x++) {
            const float u = (float)(j + 1) / (float)w[part];
            const float e = part == 0 ? u : part == 1 ? sus + (1.0f - sus) * fm_expf(-4.0f * u) : part == 2 ? sus
                                                                                               : sus * fm_expf(-4.0f * u);
            const int32_t y = 134 - (int32_t)(e * 100.0f + 0.5f);
            const int32_t top = y < last ? y : last, h = y < last ? last - y : y - last;
            if (y < 134)
                cv_rect(x, y, 1, 134 - y, f);
            cv_rect(x, top, 1, h + 2, c);
            last = y;
        }
    }
    cv_rect(8, 136, 224, 1, K_LINE);
}

/* the LFO page: the selected loop's wave as deep as it goes, and where it is now */
#define LFO_W 216
static int lfo_turns(void) { return cust_now()->lp[ui.loop].par[LP_LSHAPE] == LS_RANDOM ? 8 : 2; }   /* across the screen */
static int32_t lfo_x(void)
{
    const uint32_t w = (uint32_t)lfo_turns();
    return (int32_t)(((float)(en_lfo_cyc[ui.loop] % w) + en_lfo_ph[ui.loop]) * (float)LFO_W / (float)w);
}

/* the User sound's pages: its waves (Osc, Mix), its filter's curve and, faint, where Sweep starts (Filter) */
static void draw_user(void)
{
    const user_t *u = user_now();
    char t[4] = "1";
    int32_t x, last = 0, last2 = 0;
    if (!u)
        return;
    t[0] = (char)('1' + ui.loop);
    x = cv_text(8, 2, &FONT_B, t, K_ACC);
    x = cv_text(x + 6, 2, &FONT_B, EN_INST_NAME[cust_now()->lp[ui.loop].par[LP_SOUND]], K_TEXT);
    cv_text(x + 10, 4, &FONT_XS, ui.view == V_FILT ? "low-pass" : "waveform", K_DIM);
    if (ui.view != V_FILT)
        cv_rect(12, 82, LFO_W, 1, K_LINE);
    for (x = 0; x < LFO_W; x++) {
        int32_t y, a, b;
        if (ui.view == V_FILT) {                 /* 30 Hz..17 kHz, +18..-30 dB */
            const float hz = 30.0f * fm_exp2f((float)x * (9.2f / (float)LFO_W));
            if (u->par[US_SWEEP]) {
                y = 60 - (int32_t)(fm_clampf(fm_log2f(en_user_filter(u, hz, 1)) * 6.0f, -30.0f, 18.0f) * 2.0f);
                a = !x || y < last2 ? y : last2;
                b = !x || y > last2 ? y : last2;
                cv_rect(12 + x, a, 1, b - a + 1, K_BELL_T);
                last2 = y;
            }
            y = 60 - (int32_t)(fm_clampf(fm_log2f(en_user_filter(u, hz, 0)) * 6.0f, -30.0f, 18.0f) * 2.0f);
        } else {
            const float ns = (float)(u->par[US_NOISE] * u->par[US_NOISE]) * 1e-4f;
            float w = en_user_shape(u, (float)x * (3.0f / (float)LFO_W)) +
                      ns * (en_lfo(LS_RANDOM, (uint32_t)x, 0.0f));
            y = 82 - (int32_t)(fm_clampf(w * 0.55f, -1.0f, 1.0f) * 48.0f);
        }
        a = !x || y < last ? y : last;
        b = !x || y > last ? y : last;
        cv_rect(12 + x, a - 1, 1, b - a + 3, K_ACC);
        last = y;
    }
}

static uint32_t page_sig(uint32_t h)             /* what the Envelope and the LFO page show */
{
    const int8_t *q = &cust_now()->lp[ui.loop].par[ui.view == V_ENV ? LP_ATT : LP_LRATE];
    int i;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)q[i]);
    h = hash(h, ui.loop | (uint32_t)cust_now()->lp[ui.loop].par[LP_SOUND] << 4 | (uint32_t)ui.view << 8);
    if (ui.view >= V_OSC) {
        for (i = 0; user_now() && i < US_NPAR; i++)
            h = hash(h, (uint32_t)user_now()->par[i]);
        return h;
    }
    if (ui.view == V_LFO)
        return hash(h, (uint32_t)lfo_x() | (en_lfo_cyc[ui.loop] / (uint32_t)lfo_turns()) << 8);
    return hash(h, plat_ms() < ui.touch_until ? (uint32_t)ui.touched : 9u);
}

static void draw_lfo(void)
{
    const int8_t *q = cust_now()->lp[ui.loop].par;
    const int turns = lfo_turns(), depth = q[LP_LDEPTH];
    const uint32_t c0 = en_lfo_cyc[ui.loop] / (uint32_t)turns * (uint32_t)turns;
    const float amp = (float)depth * 0.46f;
    char t[12] = "1";
    int32_t x, y, last = 0, dot = lfo_x(), dy = 0;
    t[0] = (char)('1' + ui.loop);
    x = cv_text(8, 2, &FONT_B, t, K_ACC);
    x = cv_text(x + 6, 2, &FONT_B, EN_INST_NAME[q[LP_SOUND]], K_TEXT);
    en_lp_text(LP_LDEST, q[LP_LDEST], t);
    cv_text(x + 10, 4, &FONT_XS, depth ? t : "off: turn up Depth", K_DIM);
    cv_rect(12, 82, LFO_W, 1, K_LINE);
    for (x = 0; x < LFO_W; x++) {
        const float u = ((float)x + 0.5f) * (float)turns / (float)LFO_W;
        const uint32_t k = (uint32_t)u;
        int32_t a, b;
        y = 82 - (int32_t)(en_lfo(q[LP_LSHAPE], c0 + k, u - (float)k) * amp + 50.5f) + 50;
        a = !x || y < last ? y : last;
        b = !x || y > last ? y : last;
        cv_rect(12 + x, a - 1, 1, b - a + 3, x <= dot ? K_ACC : K_PAD);
        if (x <= dot)
            dy = y;
        last = y;
    }
    cv_disc(12 + dot, dy, 5, K_ACC);
}

static void draw_loops(void)
{
    static const uint16_t C[IN_N] = {K_PAD, K_PAD, K_BELL, K_BASS, K_PAD, K_BELL, K_BELL, K_PULSE, K_PULSE,
                                      K_BELL, K_BELL, K_PAD, K_PAD, K_BELL, K_BELL, K_FROST, K_FROST,
                                      K_ACC, K_ACC, K_ACC, K_ACC, K_ACC, K_ACC, K_ACC, K_ACC,
                                      K_PULSE, K_PULSE, K_PAD, K_PAD, K_BELL, K_BASS, K_BASS};
    char t[16];
    int l, i;
    int32_t x;
    x = cv_text(8, 2, &FONT_B, chord_now(t), en_frozen ? K_FROST : K_TEXT);
    if (en_lp_recording) {
        cv_disc(x + 14, 10, 4, K_LOW);
        cv_text(x + 22, 4, &FONT_XS, "REC", K_LOW);
    } else {
        cv_text(x + 10, 4, &FONT_XS, keys_play() ? "keys play" : "keys: scale", K_DIM);
    }
    for (l = 0; l < LP_N; l++) {
        const lp_t *o = en_lp(l);
        const int len = o->par[LP_LEN] * LP_TPQ, g = q16(en_lp_glow[l]), sel = l == ui.loop;
        const int32_t y = 23 + l * 20;
        const uint16_t c = C[o->par[LP_SOUND]], bg = sel ? K_PANEL : K_BG;
        int lo = 127, hi = 0;
        if (sel)
            cv_round(2, y, 236, 19, 5, K_PANEL);
        t[0] = (char)('1' + l);
        t[1] = 0;
        cv_text(8, y + 1, &FONT_XS, t, sel ? K_ACC : K_DIM);
        cv_text(20, y + 1, &FONT_XS, EN_INST_NAME[o->par[LP_SOUND]], sel ? K_TEXT : K_DIM);
        itoa_u((uint32_t)o->par[LP_LEN], t);
        cv_text(232 - text_w(&FONT_XS, t), y + 1, &FONT_XS, t, K_DIM);
        if (!o->n && sel && !en_lp_recording) {
            cv_text(TAPE_X, y + 1, &FONT_XS, "empty: REC, or HOME+OCT+", K_DIM);
            continue;
        }
        cv_rect(TAPE_X, y + 9, TAPE_W, 1, K_LINE);
        if (len <= 0)
            continue;
        for (i = 0; i < o->n; i++) {
            lo = o->ev[i].note < lo ? o->ev[i].note : lo;
            hi = o->ev[i].note > hi ? o->ev[i].note : hi;
        }
        for (i = 0; i < o->n; i++) {             /* the notes: high ones up, as long as they last */
            const lp_ev_t *e = &o->ev[i];
            int32_t nx = TAPE_X + e->t * TAPE_W / len, nw = e->len * TAPE_W / len, ny;
            if (e->t >= len)
                continue;
            nw = nw < 3 ? 3 : nw;
            nw = nx + nw > TAPE_X + TAPE_W ? TAPE_X + TAPE_W - nx : nw;
            ny = hi > lo ? y + 14 - (e->note - lo) * 11 / (hi - lo) : y + 8;
            cv_rect(nx, ny, nw, 3, mix(bg, c, 7 + e->vel / 15));
        }
        if (en_playing) {
            int32_t px = TAPE_X + en_lp_pos[l] * TAPE_W / len;
            cv_rect(px < TAPE_X + TAPE_W - 2 ? px : TAPE_X + TAPE_W - 2, y + 1, 2, 17,
                    en_lp_recording && sel ? K_LOW : mix(K_DIM, c, g));
        }
    }
}

static void draw_main(void)
{
    uint32_t h = hash(2166136261u, pool_abs() | (uint32_t)proj.par[P_ROOT] << 12 | (uint32_t)en_frozen << 16 | proj.piece << 24 |
                                        (uint32_t)en_playing << 17 | (uint32_t)proj.par[P_MODE] << 20), i;
    if (ui.frame % 3u)                           /* the garden moves slowly: 20 frames a second is plenty */
        return;
    if (ui.help) {
        h = hash(0x48454C50u, ui.help);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_help();
            cv_blit(0, MAIN_Y);
        }
        return;
    }
    for (i = 0; i < EN_NPAD; i++)
        h = hash(h, en_chord[i]);
    for (i = 0; i < EN_NLOOP; i++) {
        uint32_t s;
        h = hash(h, en_loop_pos[i] | (uint32_t)q16(en_loop_glow[i]) << 8);
        for (s = 0; s < EN_LOOP_LEN[i]; s++)
            h = hash(h, (uint32_t)(en_loop_note[i][s] >= 0));
    }
    for (i = 0; i < EN_NDRUM; i++)
        h = hash(h, en_drum_pos[i] | (uint32_t)q16(en_drum_glow[i]) << 8 | en_drum_pat[i] << 13 | (uint32_t)en_pulse_rest << 31);
    h = hash(h, (uint32_t)(en_drift * 40.0f) | (uint32_t)q16(en_pad_level) << 8 | (uint32_t)q16(en_bass_level) << 13);
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)proj.par[i]);
    if (is_custom())
        h = ui.view < V_ENV ? loops_sig(h) : page_sig(h);
    else if (keys_play())
        h = hash(h, 0x4B455953u);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, MAIN_H, K_BG);
    if (en_frozen) {                             /* the way to the next chord, top right (held: frozen) */
        cv_text(232 - text_w(&FONT_XS, "held"), 4, &FONT_XS, "held", K_FROST);
    } else {
        int32_t w = 30, f = (int32_t)(en_drift * (float)w + 0.5f);
        cv_round(232 - w, 8, w, 6, 3, K_LINE);
        if (f > 0)
            cv_round(232 - w, 8, f < 6 ? 6 : f, 6, 3, K_PAD);
    }
    if (is_custom()) {
        if (ui.view == V_ENV)
            draw_env();
        else if (ui.view == V_LFO)
            draw_lfo();
        else if (ui.view >= V_OSC)
            draw_user();
        else
            draw_loops();
        cv_blit(0, MAIN_Y);
        return;
    }
    if (keys_play())
        cv_text(8, 4, &FONT_XS, "keys play", K_ACC);
    draw_ring();
    draw_meters();
    draw_pulse();
    cv_blit(0, MAIN_Y);
}

/* the knob strip (X0X's): a rule with the page's name and five page dots at its right end; under
 * it a cell a knob: its name, a ring (or pips, for a switch of a few positions), the value. The
 * knob being turned is drawn on a tint. Only redrawn when what it shows changes (the rings cost a
 * square root and an arctangent per pixel). */
static void draw_knobs(void)
{
    uint32_t h = hash(2166136261u, ui.view | (uint32_t)is_custom() << 7 | (uint32_t)ui.touched << 8), i;
    int now_touch = plat_ms() < ui.touch_until;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(VK[ui.view][i]));
    h = hash(h, (uint32_t)now_touch);
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    {   /* the rule; at its right end, where you are: the page, then the dots */
        char t[12];
        int k;
        int32_t xd = 237 - nviews() * 6, xt;
        caps(t, VN[ui.view], sizeof t);
        xt = xd - 5 - text_w(&FONT_XS, t);
        cv_rect(4, 5, xt - 9, 1, K_LINE);
        cv_text(xt, -1, &FONT_XS, t, K_ACC);
        for (k = 0; k < nviews(); k++)
            cv_round(xd + k * 6, 3, 4, 4, 2, k == view_place(ui.view) ? K_ACC : K_LINE);
    }
    for (i = 0; i < 4; i++) {
        int k = VK[ui.view][i], lo, hi, v, hot = now_touch && ui.touched == (int)i;
        int32_t x = (int32_t)i * 60, cx = x + 30;
        char t[16];
        uint16_t bg = hot ? K_PANEL : K_BG, fill = hot ? K_ACC : K_PAD;
        if (k == K_NONE)
            continue;
        if (i)
            cv_rect(x, 16, 1, 46, K_LINE);
        if (hot)
            cv_round(x + 3, 11, 54, 57, 6, K_PANEL);
        knob_range(k, &lo, &hi);
        v = knob_get(k);
        caps(t, KL[ui.view][i], sizeof t);
        text_c(cx, 12, &FONT_XS, t, hot ? K_TEXT : K_DIM);
        if (k != K_CPU && hi - lo < 6) {         /* a switch: its positions as pips */
            int n = hi - lo + 1, j, pw = n > 4 ? 6 : 9, gap = 3, w0 = n * (pw + gap) - gap;
            for (j = 0; j < n; j++)
                cv_round(cx - w0 / 2 + j * (pw + gap), 33, pw, 8, 2, j == v - lo ? fill : K_LINE);
        } else if (k != K_CPU) {
            arc(cx, 37, 12, k == K_LP + LP_SPEED ? fm_log2f((float)v / (float)lo) / fm_log2f((float)hi / (float)lo)
                          : k == K_LP + LP_SOUND ? (float)sound_place(v) / (float)(IN_N - 1)
                                                 : hi > lo ? (float)(v - lo) / (float)(hi - lo) : 0.0f, K_LINE, fill, bg, lo < 0);
        }
        knob_text(k, t);
        text_c(cx, 50, &FONT_B, t, hot ? K_ACC : K_TEXT);
    }
    cv_blit(0, KNB_Y);
}

static void leds(void)
{
    uint32_t b = 0, k = 0, i, ap = pool_abs();
    b |= 1u << VIEW_BTN[ui.view];
    if (en_playing)
        b |= 1u << B_PLAY;
    if (is_custom() ? en_lp_recording : en_frozen)
        b |= 1u << B_REC;
    if (proj.leds)
        for (i = 0; i < NKEYS; i++)
            if (ap >> ((5u + i) % 12u) & 1u)
                k |= 1u << i;
    if (keys_play())                             /* they play: a held key turned the other way */
        for (i = 0; i < NKEYS; i++)
            if (ui.knote[i])
                k ^= 1u << i;
    plat_glow(proj.leds == 1);
    plat_leds(b, k);
}

/* AUTOSAVE: a few seconds after a change, while resting and quiet, nothing touched (a flash erase
 * silences the audio for a moment: never while the garden grows; SAVE saves then) */
#define AUTOSAVE_QUIET 4000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || en_playing || ui.btn || ui.keys || now - ui.act_t < AUTOSAVE_QUIET || en_pad_level > 0.01f || en_lp_active)
        return;
    if (project_save() == 0) {
        ui.dirty = 0;
        ui.saved_t = now;
    }
}

/* ------------------------------------------------------ screen reader --- */
/* The screen as text for a screen reader on the computer (announce.c; fm1-reader): a page once it settles,
 * with its knobs; a knob's value as it turns; a help card as it comes up; the chord as it moves (queued: the
 * garden moves it by itself, every 20 s at the quickest); growing and resting from MIDI, and a MIDI clock
 * arriving or going; what a button did (say). WHERE (the reader asks, or it has just started listening) is
 * the whole screen in two: the page, its knobs and the header, then the garden (the chord, the scale).
 * Nothing is built while no reader listens. */
static struct {
    uint8_t view, help, ext, started;
    int16_t val[4];
    uint32_t chord;                            /* the chord's name, hashed */
} sp;
static char sp_buf[ANN_MAX + 1];
static uint32_t sp_n;
/* the chord names (en_chord_name's, after the root) in words: "m" and "M7" differ only in capitals, which
 * the words file ignores */
static const char *const CHORD_Q[][2] = {
    {"", "major"}, {"m", "minor"}, {"7", "7"}, {"M7", "major 7"}, {"m7", "minor 7"}, {"6", "6"},
    {"m6", "minor 6"}, {"add9", "add 9"}, {"madd9", "minor add 9"}, {"aug", "augmented"}, {"dim", "diminished"},
    {"dim7", "diminished 7"}, {"m7b5", "half diminished"}, {"mM7", "minor major 7"}, {"sus2", "suspended 2"},
    {"sus4", "suspended 4"}, {"7sus4", "7 suspended 4"}, {"5", "5"},
};
#define NCHORD_Q (sizeof CHORD_Q / sizeof CHORD_Q[0])

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static void sp_int(uint32_t v)
{
    char t[12];
    itoa_u(v, t);
    sp_cat(t);
}
static int sp_same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* a value as it is said: Drift in minutes and seconds (the screen's "1:05", "45s"), the rest as shown */
static void sp_value(int k)
{
    char t[16];
    knob_text(k, t);
    if (k == P_DRIFT) {
        uint32_t m = 0, s = 0, i;
        for (i = 0; t[i] >= '0' && t[i] <= '9'; i++)
            s = s * 10u + (uint32_t)(t[i] - '0');
        if (t[i] == ':') {
            m = s;
            s = 0;
            for (i++; t[i] >= '0' && t[i] <= '9'; i++)
                s = s * 10u + (uint32_t)(t[i] - '0');
        }
        if (m) {
            sp_int(m);
            sp_cat(m == 1u ? " minute" : " minutes");
            if (!s)
                return;
            sp_cat(" ");
        }
        sp_int(s);
        sp_cat(s == 1u ? " second" : " seconds");
        return;
    }
    sp_cat(t);
}
static void sp_knob(int view, int i)           /* "Swell 60": the name the page gives it, then its value */
{
    sp_cat(KL[view][i]);
    sp_cat(" ");
    sp_value(VK[view][i]);
}

static void sp_chord_q(int root, const char *q)   /* "E minor 7" */
{
    uint32_t i;
    sp_cat(EN_NOTE_NAME[root % 12]);
    sp_cat(" ");
    for (i = 0; i < NCHORD_Q; i++)
        if (sp_same(q, CHORD_Q[i][0])) {
            sp_cat(CHORD_Q[i][1]);
            return;
        }
    sp_cat(q);
}
static void sp_chord(void)                     /* the chord in the middle of the garden */
{
    char nm[16];
    const char *q = chord_now(nm), *r = EN_NOTE_NAME[en_chord_root % 12u];
    while (*r && *q == *r)
        q++, r++;
    sp_chord_q(en_chord_root % 12u, q);
}

/* the page: its name and its knobs; all: the header too (the piece, its key, the tempo, growing or resting) */
static void sp_page(int all)
{
    int i;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(VN[ui.view]);
    sp_cat(" page");
    for (i = 0; i < 4; i++) {
        sp_cat(i ? ", " : ": ");
        sp_knob(ui.view, i);
    }
    if (!all)
        return;
    sp_cat(". Piece ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    if (en_ext) {
        sp_cat(", tempo EXT");
    } else if (ui.view != V_GARDEN) {          /* (the Garden's first knob says it) */
        sp_cat(", tempo ");
        sp_int((uint32_t)proj.par[P_TEMPO]);
    }
    sp_cat(sp_tp.playing ? ", growing" : ", resting");
    if (ui.dirty)
        sp_cat(", not saved yet");
    if (ui.view == V_SETUP) {
        sp_cat(". CPU ");
        sp_int(plat_cpu_pct());
        sp_cat("%");
    }
    if (batt_words(batt())) {
        sp_cat(". ");
        sp_cat(batt_words(batt()));
    }
}

/* the garden: the chord and how far to the next, the scale from the root up ("F and F sharp": one letter's
 * two notes joined, so they are heard as two), the pulse sitting out */
static void sp_garden(void)
{
    uint32_t ap = pool_abs();
    int i, last = -1;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("Chord ");
    sp_chord();
    if (en_frozen) {
        sp_cat(", frozen");
    } else {
        sp_cat(", next chord ");
        sp_int((uint32_t)(fm_clampf(en_drift, 0.0f, 1.0f) * 100.0f + 0.5f));
        sp_cat("% of the way");
    }
    sp_cat(". Scale");
    for (i = 0; i < 12; i++) {
        int pc = (proj.par[P_ROOT] + i) % 12;
        if (ap >> pc & 1u) {
            sp_cat(last < 0 ? " " : EN_NOTE_NAME[last][0] == EN_NOTE_NAME[pc][0] ? " and " : ", ");
            sp_cat(EN_NOTE_NAME[pc]);
            last = pc;
        }
    }
    if (en_pulse_rest && proj.par[P_PULSE])
        sp_cat(". Pulse resting");
    if (is_custom()) {
        const lp_t *o = en_lp(ui.loop);
        sp_cat(". Loop ");
        sp_int(ui.loop + 1u);
        sp_cat(", ");
        sp_cat(EN_INST_NAME[o->par[LP_SOUND]]);
        sp_cat(", ");
        sp_int(o->n);
        sp_cat(o->n == 1 ? " note" : " notes");
        if (en_lp_recording)
            sp_cat(", recording");
    }
    sp_cat(keys_play() ? ". The keys play" : "");
}

/* a help card: its button, then its lines ("ENV button. THE PAD. LEVEL, SWELL, BRIGHT, COLOUR") */
static void sp_line(const char *s)
{
    char p = sp_n ? sp_buf[sp_n - 1] : 0;
    if (*s == ' ')                             /* it goes on from the line before */
        s++;
    else if (p != ',' && p != ':')
        sp_cat(".");
    sp_cat(" ");
    sp_cat(s);
}
static void sp_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(BTN_LABEL[ui.help - 1]);
    sp_cat(" button");
    for (k = 0; k < n; k++)
        sp_line(l[k]);
}

static void sp_piece_text(void)                /* "PIECE Departures, C# Ionian, tempo 60" */
{
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("PIECE ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    sp_cat(", tempo ");
    sp_int((uint32_t)proj.par[P_TEMPO]);
}
static void sp_piece(void)
{
    if (!ann_on())
        return;
    sp_piece_text();
    ann_say(sp_buf, 0, ANN_NOW);
    sp_said = 1;
}

static uint32_t sp_chord_sig(void)
{
    char nm[16];
    const char *s = chord_now(nm);
    uint32_t h = 2166136261u;
    while (*s)
        h = hash(h, (uint8_t)*s++);
    return h;
}
static void sp_snap(void)
{
    int i;
    for (i = 0; i < 4; i++)
        sp.val[i] = (int16_t)knob_get(VK[ui.view][i]);
    sp.view = ui.view;
    sp.help = ui.help;
    sp.ext = en_ext;
    sp.chord = sp_chord_sig();
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where(), i, changed = -1;
    if (!ann_on()) {
        sp.started = 0;
        sp_said = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen, in two */
        sp.started = 1;
        sp_snap();
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            sp_page(1);
        } else {
            sp_page(1);
            ann_say(sp_buf, 0, ANN_NOW);
            sp_garden();
        }
        ann_say(sp_buf, 0, 0);
        sp_said = 0;
        return;
    }
    if (sp_said) {                                    /* a button said what it did (and what it changed) */
        sp_said = 0;
        sp_snap();
        return;
    }
    if (en_playing != sp_tp.playing && now - sp_tp.play_t > 150u) {   /* MIDI start / stop */
        sp_tp.playing = en_playing;
        ann_say(en_playing ? "GROWING" : "RESTING", 0, 0);
    }
    if (en_ext != sp.ext) {                           /* a MIDI clock arrived, or stopped */
        sp.ext = en_ext;
        sp_n = 0;
        sp_cat("Tempo ");
        if (en_ext)
            sp_cat("EXT");
        else
            sp_int((uint32_t)proj.par[P_TEMPO]);
        ann_say(sp_buf, 0, 0);
    }
    if (ui.help != sp.help) {                         /* a help card: at once */
        sp.help = ui.help;
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            return;
        }
    }
    if (ui.view != sp.view) {                         /* a new page: said when it settles */
        sp_snap();
        sp_page(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    for (i = 0; i < 4; i++) {                         /* a knob turning */
        int v = knob_get(VK[ui.view][i]);
        if (v != sp.val[i]) {
            sp.val[i] = (int16_t)v;
            if (changed < 0)
                changed = i;
        }
    }
    if (changed >= 0) {
        sp_n = 0;
        sp_knob(ui.view, changed);
        ann_later(sp_buf, ANN_NOW, 120u, now);
    }
    c = sp_chord_sig();
    if (c != sp.chord) {                              /* the chord moved: queued, after what is being said */
        sp.chord = c;
        sp_n = 0;
        sp_cat("Chord ");
        sp_chord();
        ann_say(sp_buf, 0, 0);
    }
}

#ifdef PLAT_HOST
/* every page, knob value, help card, chord and message as a screen reader gets them (the "speakdump"
 * command): KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const char *const MSG[][2] = {{"UPDATE MODE IN", "3.."}, {"UPDATE MODE", "CANCELLED"},
                                         {"NEXT CHORD", "ON THE BAR"}, {"NEXT CHORD", 0}, {"RESTING", 0},
                                         {"GROWING", 0}, {"FREEZE", "ON"}, {"FREEZE", "OFF"}, {"SAVED", 0}};
    static const char *const WARN[][2] = {{"THE ROOT STAYS", "(SETUP)"}, {"3 NOTES", "AT LEAST"},
                                          {"NOT SAVED", "FLASH ERROR"}};
    project_t keep = proj;
    cust_t keep_c = *cust_now();
    users_t keep_u = users;
    uint8_t keep_view = ui.view, keep_help = ui.help, keep_dirty = ui.dirty, keep_play = sp_tp.playing;
    uint8_t keep_ext = en_ext, keep_frozen = en_frozen, keep_rest = en_pulse_rest;
    int v, i, x, lo, hi;
    char t[48];
    for (v = 0; v < nviews(); v++) {
        ui.view = (uint8_t)v;
        sp_page(0);
        sp_print("SCREEN", sp_buf);
        for (i = 0; i < 4; i++) {
            int k = VK[v][i];
            knob_range(k, &lo, &hi);
            for (x = lo; x <= hi; x++) {
                if (k < P_NPARAMS)
                    proj.par[k] = (int16_t)x;
                else if (k == K_LP + LP_SPEED)
                    cust_now()->lp[ui.loop].speed = (uint16_t)x;
                else if (is_us(k))
                    user_now()->par[k - K_US] = (int8_t)x;
                else if (is_lp(k))
                    cust_now()->lp[ui.loop].par[k - K_LP] = (int8_t)x;
                else
                    proj.leds = (uint8_t)x;
                sp_n = 0;
                sp_knob(v, i);
                sp_print("KNOB", sp_buf);
            }
            proj = keep;
            *cust_now() = keep_c;
            users = keep_u;
        }
    }
    for (x = 0; x < 8; x++) {                         /* WHERE: growing, resting, unsaved, a clock, frozen, custom */
        ui.view = (uint8_t)(x * 3 % nviews());
        sp_tp.playing = (uint8_t)(x & 1);
        ui.dirty = (uint8_t)(x >> 1 & 1);
        en_ext = (uint8_t)(x == 3);
        en_frozen = (uint8_t)(x == 5);
        en_pulse_rest = (uint8_t)(x == 2);
        proj.pool = x == 6 ? 0xFFFu : x == 7 ? 0x91u : keep.pool;
        proj.par[P_ROOT] = (int16_t)(x * 5 % 12);
        sp_page(1);
        sp_print("WHERE", sp_buf);
        sp_garden();
        sp_print("WHERE", sp_buf);
    }
    proj = keep;
    ui.dirty = keep_dirty;
    sp_tp.playing = keep_play;
    en_ext = keep_ext;
    en_frozen = keep_frozen;
    en_pulse_rest = keep_rest;
    ui.view = keep_view;
    for (i = 0; i < NB; i++) {
        const char *l[HELP_LINES];
        if (!help_lines(i, l))
            continue;
        ui.help = (uint8_t)(i + 1);
        sp_help();
        sp_print("HELP", sp_buf);
    }
    ui.help = keep_help;
    for (x = 0; x < 12; x++)
        for (i = 0; i < (int)NCHORD_Q; i++) {
            sp_n = 0;
            sp_cat("Chord ");
            sp_chord_q(x, CHORD_Q[i][0]);
            sp_print("CHORD", sp_buf);
        }
    for (i = 0; i < (int)(sizeof MSG / sizeof MSG[0]); i++) {
        msg_text(MSG[i][0], MSG[i][1], t);
        sp_print("MSG", t);
    }
    for (i = 0; i < (int)(sizeof WARN / sizeof WARN[0]); i++) {
        msg_text(WARN[i][0], WARN[i][1], t);
        sp_print("WARN", t);
    }
    for (x = 0; x < 12; x++) {
        msg_text("ADDED", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
        msg_text("REMOVED", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = 0; x < EN_NMODES; x++) {
        msg_text("MODE", EN_MODE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = -2; x <= 2; x++) {
        char o[8];
        en_param_text(P_BOCT, x, o);
        msg_text("BELL OCTAVE", o, t);
        sp_print("MSG", t);
    }
    for (x = 30; x <= 120; x += 45) {
        char o[8];
        itoa_u((uint32_t)x, o);
        msg_text("TEMPO", o, t);
        sp_print("MSG", t);
    }
    for (x = 0; x < NPIECES; x++) {
        project_piece(x);
        sp_piece_text();
        sp_print("MSG", sp_buf);
        msg_text("RESET", piece_name(x), t);
        sp_print("MSG", t);
    }
    proj = keep;
    sp_print("MSG", "Tempo EXT");
    sp_print("MSG", "Tempo 72");
    for (x = 0; x <= 4; x++)                          /* the battery, at the end of WHERE's first part */
        sp_print("WHERE", batt_words(x));
}
#endif

void ui_init(void)
{
    memset(&ui, 0, sizeof ui);
    ui.touched = -1;
    ui.edits = en_lp_edits;
    ui.full = en_lp_full;
    touch_on(1);
    lcd_fill(0, 0, 240, 240, K_BG);
    if (!en_playing)
        en_play(1);                              /* it grows from the start */
    sp_tp.playing = 1;
    sp_tp.play_t = plat_ms();
}

void ui_frame(void)
{
    input();
    autosave();
    draw_header();
    draw_main();
    draw_knobs();
    leds();
    speak();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void) { input(); }
