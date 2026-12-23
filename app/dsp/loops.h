/* SPDX-License-Identifier: MPL-2.0 */
/* The player's own tape loops, and the keys as an instrument (not in AMB-1; built into its engine, amb.c).
 *
 * Six loops of notes, each with its own instrument, length and place. A loop holds notes, not sound: what was
 * played can change its instrument afterwards.
 * A note keeps both what was played (for a loop that stays as played) and where it lay on the scale, counted from the
 * chord's degree (for a loop that follows the harmony).
 *
 * Threads, as amb.h: the main loop posts commands, the render does the work. The loops belong to the render; the UI
 * takes its copy with en_lp_get when en_lp_edits has moved. */
#pragma once
#include <stdint.h>

#define LP_N 6                         /* loops */
#define LP_LIVE 6                      /* and the keys' own settings, where no loop is selected (the eight pieces) */
#define LP_EV 48                       /* notes a loop */
#define LP_TPQ 960                     /* ticks a quarter note: fine enough to play into at 1 beat a minute */
#define LP_LEN_MAX 64                  /* quarter notes */

/* instruments */
enum { IN_RHODES, IN_VOICES, IN_BELL, IN_BASS, IN_ORGAN, IN_PIANO, IN_PLUCK, IN_THUMP, IN_HATS,
       IN_KALIMBA, IN_BOWL, IN_FLUTE, IN_STRINGS, IN_CHIMES, IN_BIRDS, IN_WIND, IN_WATER,
       IN_USER1, IN_USER8 = IN_USER1 + 7,
       IN_VINYL, IN_HISS, IN_VELVET, IN_HALO, IN_SHIMMER, IN_DRONE, IN_SUB, IN_N };   /* (numbers are saved: new ones at the end) */

/* a User sound: two oscillators, noise and a filter, and the envelope it comes with */
#define NUSER 8
#define IS_USER(k) ((k) >= IN_USER1 && (k) <= IN_USER8)
enum { UW_SINE, UW_TRI, UW_SAW, UW_SQUARE, UW_PULSE, UW_N };
enum {
    US_W1, US_W2, US_TUNE, US_DETUNE,             /* Osc page */
    US_BAL, US_FM, US_NOISE, US_DRIVE,            /* Mix page */
    US_CUT, US_RESO, US_SWEEP, US_TIME,           /* Filter page */
    US_NPAR
};
typedef struct {
    int8_t par[US_NPAR], env[4];
} user_t;
extern const char *const EN_INST_NAME[IN_N];

/* an LFO's shapes, and what it moves */
enum { LS_SINE, LS_TRI, LS_SQUARE, LS_SAW, LS_RANDOM, LS_N };
enum { LD_PITCH, LD_FILTER, LD_LEVEL, LD_PAN, LD_N };

#define LP_SPEED_MIN 10                /* a loop's speed: 0.010 to 8.000 times the tempo */
#define LP_SPEED_MAX 8000

/* a loop's settings */
enum {
    LP_LEVEL, LP_SOUND, LP_LEN, LP_OCT,           /* Loop page */
    LP_TONE, LP_SPEED, LP_PAN, LP_SPACE,           /* Tone page */
    LP_EVOLVE, LP_FOLLOW, LP_SNAP, LP_DENS,       /* Take page */
    LP_ATT, LP_DEC, LP_SUS, LP_REL,               /* Envelope page */
    LP_LRATE, LP_LDEPTH, LP_LSHAPE, LP_LDEST,     /* LFO page */
    LP_NPAR
};
typedef struct {
    int8_t lo, hi;
} lp_info_t;
extern const lp_info_t EN_LP_INFO[LP_NPAR];
extern const lp_info_t EN_US_INFO[US_NPAR];
void en_us_text(int p, int v, char *buf);
void en_users(const user_t *u);                   /* the eight, where the UI keeps them; it may change them as they play */
float en_user_shape(const user_t *u, float t);    /* to draw: the waves, t cycles in; the filter's gain at hz */
float en_user_filter(const user_t *u, float hz, int swept);
extern const int8_t EN_INST_ENV[IN_N][4];         /* each instrument's own attack, decay, sustain, release */
void en_lp_text(int p, int v, char *buf);         /* the value as the screen shows it (10 bytes) */

typedef struct {
    uint16_t t, len;                   /* ticks: when in the loop, and how long */
    uint8_t note, vel;                 /* as played (MIDI) */
    int8_t oct;                        /* on the scale, from the chord's degree: octaves from the root ... */
    uint8_t step;                      /* ... and steps above */
} lp_ev_t;
typedef struct {
    int8_t par[LP_NPAR];
    uint8_t n, rsv;
    uint16_t speed;                    /* thousandths of the tempo (its place in par[LP_SPEED] is unused) */
    lp_ev_t ev[LP_EV];
} lp_t;

/* commands (main loop -> render) */
void en_lp_load(const lp_t *src);                 /* six loops into play (src stays put), or 0: a piece, no loops */
void en_lp_set(int l, int p, int v);              /* loop l, or LP_LIVE */
void en_lp_sel(int l);                            /* what the keys play and REC records: a loop, or LP_LIVE */
void en_lp_rec(int on);                           /* record over the selected loop (starts playing) */
void en_lp_clear(int l);
void en_lp_grow(int l);                           /* the loop filled by AMB-1's own hand (Density) */
void en_lp_undo(void);                            /* the last take, clear or grow back; again: redone */
void en_note(int note, int vel);                  /* the keys: vel 0 lets go */
int en_lp_get(lp_t *dst);                         /* the notes copied out (the settings are the UI's); 0: not now */

/* state for the screen */
extern volatile uint8_t en_lp_on, en_lp_recording, en_lp_active;   /* active: voices sounding */
extern volatile uint8_t en_lp_full;               /* counts notes that found no room */
extern volatile uint32_t en_lp_edits;             /* moves when a loop's notes do */
extern volatile uint16_t en_lp_pos[LP_N];         /* ticks */
extern volatile float en_lp_glow[LP_N];
extern volatile uint32_t en_lfo_cyc[LP_N];        /* each loop's LFO: turns so far, and where in this one */
extern volatile float en_lfo_ph[LP_N];
float en_lfo(int shape, uint32_t cyc, float ph);  /* its value there, -1..1 */
extern volatile int8_t en_lp_undo_l;              /* the loop an undo would touch, -1 none */
const lp_t *en_lp(int l);                         /* to draw from */
