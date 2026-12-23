/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* The project: one flash object (OBJ_PROJ), and one for each custom piece's loops. A project of another
 * format, or none, gives the defaults. Part of the unity build, after app.h.
 *
 * The pieces (their recipes are the engine's, en_piece): each keeps its own settings as you leave it;
 * Tune and MIDI out are global. */
project_t proj;
cust_t cust[NCUSTOM];
uint8_t cust_dirty;
users_t users;
uint8_t users_dirty;

const char *piece_name(int i)
{
    static const char *const C[NCUSTOM] = {"Custom 1", "Custom 2", "Custom 3", "Custom 4"};
    return i >= EN_NPIECES && i < NPIECES ? C[i - EN_NPIECES] : en_piece_name(i);
}

static int global_par(int p) { return p == P_TUNE || p == P_MIDI; }

static void recipe(int i, slot_t *s)
{
    en_piece(i, s->par, &s->pool);
    if (i >= EN_NPIECES)                         /* custom: Garden's space and key, its layers out of the way */
        s->par[P_PAD] = s->par[P_BELLS] = s->par[P_BASS] = s->par[P_PULSE] = 0;
}

static const int8_t LFO0[4] = {50, 0, LS_SINE, LD_PITCH};   /* an LFO at first: depth 0, nothing moves */

/* a custom piece at first: six empty loops of unequal length, an instrument each */
static void cust_defaults(cust_t *c)
{
    static const int8_t D[LP_N][LP_NPAR] = {
        /* lvl sound      len oct ton spd pan spc evo fol snp den */
        {70, IN_RHODES,   13, 0, 40, 3, -15, 60, 0, 1, 0, 40}, {55, IN_VOICES, 17, 0, 45, 3, 15, 70, 0, 1, 0, 30},
        {60, IN_BELL,     23, 1, 35, 3, 30, 75, 0, 1, 0, 30},  {65, IN_BASS,   16, -1, 25, 3, 0, 10, 0, 1, 0, 25},
        {60, IN_THUMP,    12, 0, 35, 3, 0, 12, 0, 1, 1, 40},   {40, IN_HATS,   7, 0, 60, 3, -20, 20, 0, 1, 1, 50}};
    int l, p;
    memset(c, 0, sizeof *c);
    c->magic = CUST_MAGIC;
    c->format = CUST_FORMAT;
    for (l = 0; l < LP_N; l++)
        c->lp[l].speed = 1000;
    for (l = 0; l < LP_N; l++)
        for (p = 0; p < LP_NPAR; p++)
            c->lp[l].par[p] = p < LP_ATT ? D[l][p] : p <= LP_REL ? EN_INST_ENV[D[l][LP_SOUND]][p - LP_ATT] : LFO0[p - LP_LRATE];
}

static int cust_valid(const cust_t *c)
{
    int l, p;
    if (c->magic != CUST_MAGIC || c->format != CUST_FORMAT)
        return 0;
    for (l = 0; l < LP_N; l++) {
        if (c->lp[l].n > LP_EV || c->lp[l].speed < LP_SPEED_MIN || c->lp[l].speed > LP_SPEED_MAX)
            return 0;
        for (p = 0; p < LP_NPAR; p++)
            if (c->lp[l].par[p] < EN_LP_INFO[p].lo || c->lp[l].par[p] > EN_LP_INFO[p].hi)
                return 0;
        for (p = 0; p < c->lp[l].n; p++)
            if (c->lp[l].ev[p].note > 127 || c->lp[l].ev[p].vel > 127 || c->lp[l].ev[p].step > 11)
                return 0;
    }
    return 1;
}

/* format 2, as loaded: each loop without its last four settings. Spread out in place, the last loop first */
#define CUST2_PAR 16
#define CUST2_LP (sizeof(lp_t) - LP_NPAR + CUST2_PAR)
#define CUST2_SIZE (sizeof(cust_t) - LP_N * (LP_NPAR - CUST2_PAR))
static void cust_from2(cust_t *c)
{
    uint8_t *b = (uint8_t *)c->lp;
    int l;
    uint32_t i;
    for (l = LP_N - 1; l >= 0; l--) {
        const uint8_t *from = b + (uint32_t)l * CUST2_LP;
        uint8_t *to = b + (uint32_t)l * sizeof(lp_t);
        for (i = CUST2_LP - CUST2_PAR; i-- > 0;)
            to[LP_NPAR + i] = from[CUST2_PAR + i];
        for (i = CUST2_PAR; i-- > 0;)
            to[i] = from[i];
        for (i = 0; i < 4; i++)
            to[LP_LRATE + i] = (uint8_t)LFO0[i];
    }
    c->format = 3u;
}

static void cust_from3(cust_t *c)                /* format 3: one of five speeds */
{
    static const uint16_t S[5] = {125, 250, 500, 1000, 2000};
    int l;
    for (l = 0; l < LP_N; l++)
        c->lp[l].speed = S[(unsigned)c->lp[l].par[LP_SPEED] < 5u ? c->lp[l].par[LP_SPEED] : 3];
    c->format = CUST_FORMAT;
}

static void cust_load(int c)
{
    int n = plat_store_load(OBJ_CUST0 + (uint32_t)c, &cust[c], sizeof cust[c]);
    if (n == (int)CUST2_SIZE && cust[c].magic == CUST_MAGIC && cust[c].format == 2u) {
        cust_from2(&cust[c]);
        n = (int)sizeof cust[c];
    }
    if (n == (int)sizeof cust[c] && cust[c].magic == CUST_MAGIC && cust[c].format == 3u)
        cust_from3(&cust[c]);
    if (n != (int)sizeof cust[c] || !cust_valid(&cust[c]))
        cust_defaults(&cust[c]);
    cust_dirty &= (uint8_t)~(1u << c);
}

static void take(const slot_t *s)                /* a piece's settings into play, the globals kept */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (!global_par(p))
            proj.par[p] = s->par[p];
    proj.pool = s->pool;
}

static void keep(void)                           /* the piece playing, into its slot */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        proj.slot[proj.piece].par[p] = proj.par[p];
    proj.slot[proj.piece].pool = proj.pool;
}

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info(i)->def;
    take(&proj.slot[0]);
    proj.leds = 1;
    proj.keys[1] = 1;                            /* in a custom piece the keys play */
}

static int pool_ok(uint32_t p)                   /* the root and at least two more notes */
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return (p & 1u) && !(p >> 12) && n >= 3;
}

static int pars_ok(const int16_t *par)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    return 1;
}

static int project_valid(void)
{
    int i;
    if (proj.keys[0] > 1 || proj.keys[1] > 1)
        return 0;
    if (proj.magic != PROJ_MAGIC || !pool_ok(proj.pool) || !pars_ok(proj.par))
        return 0;
    if (proj.format != PROJ_FORMAT || proj.piece >= NPIECES)
        return 0;
    for (i = 0; i < NPIECES; i++)
        if (!pool_ok(proj.slot[i].pool) || !pars_ok(proj.slot[i].par))
            return 0;
    return 1;
}

/* the User sounds at first: eight places to start from, the last a bare sine */
static void users_load(void)
{
    static const user_t U[NUSER] = {
        /* wave wave tun det  bal fm noi drv  cut res swp tim    envelope */
        {{UW_SAW, UW_SAW, 0, 25, 50, 0, 0, 0, 52, 15, 8, 60}, {62, 70, 75, 62}},           /* a soft pad */
        {{UW_SINE, UW_SINE, 19, 6, 0, 38, 0, 0, 100, 0, 0, 0}, {3, 74, 0, 72}},            /* glass */
        {{UW_SQUARE, UW_TRI, -12, 5, 40, 0, 0, 0, 55, 20, 0, 0}, {22, 60, 70, 45}},        /* hollow wood */
        {{UW_SINE, UW_TRI, 12, 5, 25, 0, 50, 0, 58, 45, 0, 0}, {55, 60, 90, 60}},          /* breath */
        {{UW_PULSE, UW_SINE, -12, 0, 45, 0, 0, 25, 38, 35, 22, 35}, {2, 55, 60, 35}},      /* a plucked bass */
        {{UW_SINE, UW_SQUARE, 7, 40, 12, 60, 0, 0, 85, 0, 0, 0}, {0, 62, 0, 62}},          /* metal */
        {{UW_SAW, UW_PULSE, 0, 60, 50, 0, 0, 10, 34, 65, 32, 50}, {0, 64, 30, 50}},        /* a squelch */
        {{UW_SINE, UW_SINE, 0, 0, 0, 0, 0, 0, 100, 0, 0, 40}, {21, 50, 100, 36}}};
    int i, p, ok = plat_store_load(OBJ_USER, &users, sizeof users) == (int)sizeof users && users.magic == USER_MAGIC &&
                   users.format == 1u;
    for (i = 0; ok && i < NUSER; i++) {
        for (p = 0; p < US_NPAR; p++)
            ok &= users.u[i].par[p] >= EN_US_INFO[p].lo && users.u[i].par[p] <= EN_US_INFO[p].hi;
        for (p = 0; p < 4; p++)
            ok &= users.u[i].env[p] >= 0 && users.u[i].env[p] <= 100;
    }
    if (!ok) {
        users.magic = USER_MAGIC;
        users.format = 1u;
        memcpy(users.u, U, sizeof U);
    }
    users_dirty = 0;
    en_users(users.u);
}

int project_load(void)
{
    int n, c;
    users_load();
    for (c = 0; c < NCUSTOM; c++)
        cust_load(c);
    n = plat_store_load(OBJ_PROJ, &proj, sizeof proj);
    if (n == (int)sizeof proj && project_valid())
        return 0;
    project_defaults();
    return -1;
}

int project_save(void)
{
    int c, bad = 0;
    keep();
    for (c = 0; c < NCUSTOM; c++)                /* only what changed: a flash write stops the sound for a moment */
        if (cust_dirty >> c & 1u) {
            if (plat_store_save(OBJ_CUST0 + (uint32_t)c, &cust[c], sizeof cust[c]) == 0)
                cust_dirty &= (uint8_t)~(1u << c);
            else
                bad = -1;
        }
    if (users_dirty) {
        if (plat_store_save(OBJ_USER, &users, sizeof users) == 0)
            users_dirty = 0;
        else
            bad = -1;
    }
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj) == 0 ? bad : -1;
}

void project_piece(int i)
{
    keep();
    proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES);
    take(&proj.slot[proj.piece]);
}

void project_piece_reset(void)
{
    slot_t s;
    recipe(proj.piece, &s);
    if (is_custom()) {                           /* the player's own: as last saved */
        static project_t old;
        if (plat_store_load(OBJ_PROJ, &old, sizeof old) == (int)sizeof old && old.magic == PROJ_MAGIC &&
            old.format == PROJ_FORMAT && pool_ok(old.slot[proj.piece].pool) && pars_ok(old.slot[proj.piece].par))
            s = old.slot[proj.piece];
        cust_load(proj.piece - EN_NPIECES);
    }
    take(&s);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, proj.par[i]);
    en_pool(proj.pool);
    en_lp_load(is_custom() ? cust_now()->lp : 0);
}
