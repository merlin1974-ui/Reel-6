/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* REEL-6, a fork of AMB-1 (changed from it: the name, the store, the custom pieces). */
/* AMB-1 app: the project (everything that is saved), the app's entry points and its half of the contract with
 * fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "amb.h"
#include "loops.h"

#define APP_NAME "REEL-6"
#define APP_TOUCH                        /* velocity from the keys (lib/touch.h) */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#ifdef APP_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define EN_VERSION APP_VERSION
#else
#define EN_VERSION "DEV"
#endif

/* the store: the project at 0xFC000 and the panel calibration at 0xDC000 (as AMB-1), and a pair of sectors for each
 * custom piece's loops. The magics are this firmware's own: AMB-1's saves are not taken for ours, nor ours for its */
enum { OBJ_PROJ, OBJ_PANEL, OBJ_CUST0, OBJ_CUST1, OBJ_CUST2, OBJ_CUST3, OBJ_USER, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xD4000u, 0xD6000u, 0xD8000u, 0xDA000u, 0xD2000u}
#define PROJ_MAGIC 0x364C5252u           /* "RRL6" */
#define PROJ_FORMAT 1u
#define CUST_MAGIC 0x36504C52u           /* "RLP6" */
#define CUST_FORMAT 4u                   /* 4: any speed. 3 (0.3: five speeds) and 2 (0.2: no LFOs either) are read too */
#define NCUSTOM 4                        /* custom pieces: the player's loops, after AMB-1's eight */
#define NPIECES (EN_NPIECES + NCUSTOM)

typedef struct {
    int16_t par[P_NPARAMS];
    uint16_t pool;
} slot_t;

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* the piece playing, as it is now (amb.h P_*) */
    uint16_t pool;                       /* its scale, relative to the root (bit 0 = the root) */
    uint8_t leds;                        /* lights: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint8_t piece;                       /* which piece */
    uint8_t keys[2];                     /* the keys: 0 the scale, 1 they play; [0] in the eight pieces, [1] in custom ones */
    slot_t slot[NPIECES];                /* every piece as it was left (Tune and MIDI out are global) */
    uint8_t rsv[16];                     /* room to grow */
} project_t;

extern project_t proj;

typedef struct {                         /* a custom piece's loops: an object of the store each */
    uint32_t magic, format;
    lp_t lp[LP_N];
} cust_t;
extern cust_t cust[NCUSTOM];
typedef struct {                         /* the User sounds, one set for every custom piece: an object of the store */
    uint32_t magic, format;
    user_t u[NUSER];
} users_t;
#define USER_MAGIC 0x36535552u           /* "RUS6" */
extern users_t users;
extern uint8_t users_dirty;
extern uint8_t cust_dirty;               /* bit c: custom piece c's loops changed since they were saved */
static inline int is_custom(void) { return proj.piece >= EN_NPIECES; }
static inline cust_t *cust_now(void) { return &cust[is_custom() ? proj.piece - EN_NPIECES : 0]; }

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
void project_apply(void);                /* every value to the engine (boot, load) */
const char *piece_name(int i);
void project_piece(int i);               /* the playing piece kept, piece i taken up as it was left */
void project_piece_reset(void);          /* the playing piece back to its recipe; a custom one to what was saved */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved project (or the defaults) */
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's part (app/host.c): AMB-1's checks, its commands, the screen reader's dump */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
#define APP_HOST_SPEAKDUMP
void app_speak_dump(void);
#define APP_HOST_REBOOT
void app_host_reboot(void);              /* the project forgotten, as RAM is at a restart */
