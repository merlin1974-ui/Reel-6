/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* AMB-1 in fm1-base's host simulator (host/plat_host.c, which includes app.c and so this): AMB-1's checks for
 * "expect", its command, a reboot and the screen reader's dump.
 *
 * AMB-1's checks: playing frozen view piece pool dirty sixteenths ext pad_level bass_level chordroot chordN loopnotes
 * parN battery (fm1-base's own: store_writes clocks_out midi_out peak_db_max peak_db_min). And the loops': keys loop recording
 * voices takenotesN lpL.P. Its commands: storecust2, battery N (the
 * battery read as N, plat.h's plat_battery: -1..4; "battery off" the simulator's own, full). */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "playing"))
        g = en_playing;
    else if (!strcmp(what, "frozen"))
        g = en_frozen;
    else if (!strcmp(what, "view"))
        g = ui.view;
    else if (!strcmp(what, "piece"))
        g = proj.piece;
    else if (!strcmp(what, "pool"))               /* the scale, relative to the root (hex ok) */
        g = proj.pool;
    else if (!strcmp(what, "battery"))
        g = batt();
    else if (!strcmp(what, "dirty"))
        g = ui.dirty;
    else if (!strcmp(what, "sixteenths"))
        g = (int)en_bars;
    else if (!strcmp(what, "ext"))
        g = en_ext;
    else if (!strcmp(what, "pad_level"))
        g = (int)(en_pad_level * 100.0f);
    else if (!strcmp(what, "bass_level"))
        g = (int)(en_bass_level * 100.0f);
    else if (!strcmp(what, "chordroot"))
        g = en_chord_root;
    else if (!strncmp(what, "chord", 5))          /* chordN: pad voice N's note */
        g = en_chord[atoi(what + 5) & 3];
    else if (!strcmp(what, "loopnotes")) {        /* the notes in all the loops */
        int l, i;
        g = 0;
        for (l = 0; l < EN_NLOOP; l++)
            for (i = 0; i < EN_LOOP_MAX; i++)
                g += en_loop_note[l][i] >= 0;
    } else if (!strcmp(what, "keys")) {
        g = keys_play();
    } else if (!strcmp(what, "loop")) {
        g = ui.loop;
    } else if (!strcmp(what, "recording")) {
        g = en_lp_recording;
    } else if (!strcmp(what, "voices")) {        /* sounding: the loops' and the keys' */
        g = en_lp_active;
    } else if (!strncmp(what, "takenotes", 9)) { /* takenotesN: the notes in custom loop N (0..5), as the project has them */
        g = cust_now()->lp[atoi(what + 9) % LP_N].n;
    } else if (!strncmp(what, "us", 2) && strchr(what, '.')) {   /* usN.P: User sound N's (0..7) setting P; 12..15 its envelope */
        const user_t *u = &users.u[atoi(what + 2) % NUSER];
        int q = atoi(strchr(what, '.') + 1) % 16;
        g = q < US_NPAR ? u->par[q] : u->env[q - US_NPAR];
    } else if (!strncmp(what, "lp", 2) && strchr(what, '.')) {   /* lpL.P: loop L's setting P (loops.h LP_*) */
        const lp_t *o = &cust_now()->lp[atoi(what + 2) % LP_N];
        int q = atoi(strchr(what, '.') + 1) % LP_NPAR;
        g = q == LP_SPEED ? o->speed : o->par[q];
    } else if (!strncmp(what, "par", 3))          /* parN: parameter N (amb.h P_*) */
        g = proj.par[atoi(what + 3)];
    else
        return 0;
    *got = g;
    return 1;
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "storecust2")) {            /* storecust2: custom piece 1 saved as 0.2 wrote it (format 2) */
        static uint8_t old[sizeof(cust_t)];
        uint32_t l, f = 2u, z = CUST2_LP;
        memcpy(old, &cust[0], 8);
        memcpy(old + 4, &f, 4);
        for (l = 0; l < LP_N; l++) {
            memcpy(old + 8 + l * z, &cust[0].lp[l], CUST2_PAR);
            old[8 + l * z + LP_SPEED] = (uint8_t)(l == 1 ? 2 : 3);     /* loop 2 at half speed */
            memcpy(old + 8 + l * z + CUST2_PAR, (const uint8_t *)&cust[0].lp[l] + LP_NPAR, z - CUST2_PAR);
        }
        plat_store_save(OBJ_CUST0, old, CUST2_SIZE);
        return 1;
    }
    if (!strcmp(cmd, "battery")) {               /* battery N: plat_battery as N (-1..4), "battery off" its own */
        batt_host = (int8_t)(strcmp(a, "off") ? atoi(a) : -2);
        return 1;
    }
    return 0;
}

void app_host_reboot(void)
{
    memset(&proj, 0, sizeof proj);
    memset(cust, 0, sizeof cust);
    cust_dirty = 0;
    memset(&users, 0, sizeof users);
}

void app_speak_dump(void) { speak_dump(); }
