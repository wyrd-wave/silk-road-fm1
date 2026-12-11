/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "fm_patch.h"
#include "caravan_voices.h"
#include <string.h>
#include "caravan_voices.inc"
#include "extra_voices.h"
#include "extra_voices.inc"
_Static_assert(V_COUNT + EX_COUNT == FM1_FM_PROGRAMS, "factory list must have exactly 128 voices");


/* ---- generated families: each row is {name, family, ratio A, ratio B, amount, speed, feedback} ----
 * ratio indices: 0:1 1:2 2:3 3:4 4:5 5:7 6:1.41 7:1.59 8:2.76 9:4.5 10:7.0 11:3.52 12:0.5 13:6 14:9 15:11 */
enum { G_PLUCK, G_STRIKE, G_BOWED, G_REED, G_BREATH, G_PAD, G_ORGAN, G_BASS, G_CHOIR };
static unsigned is_modulator(unsigned algo, unsigned op)
{
    unsigned n = op + 1U;
    switch (algo) {
    case 1: return n == 2 || n >= 4;
    case 5: return !(n & 1U);
    case 22: return n == 2 || n == 6;
    case 31: return n == 6;
    default: return 0;
    }
}
#ifndef DRIFT_DEPTH
#define DRIFT_DEPTH 8
#endif
/* Expand a recipe into the unpacked 156-byte DX7 layout. */
static void build_params(uint8_t p[156], const struct rvoice *rv)
{
    memset(p, 0, 156);
    memset(p + 145, ' ', 10);
    for (unsigned i = 0; i < 10 && rv->name[i]; ++i) p[145 + i] = (uint8_t)rv->name[i];
    for (unsigned i = 0; i < 6; ++i) {
        uint8_t *v = p + 21 * (5 - i);                  /* DX7 data stores OP6 first */
        const struct rop *o = &rv->op[i];
        v[0] = o->r1; v[1] = o->r2; v[2] = o->r3; v[3] = o->r4;
        v[4] = 99; v[5] = o->l2; v[6] = o->l3; v[7] = 0;
        v[8] = 50; v[10] = o->out > 70 ? 8 : 18; v[13] = 1;
        v[15] = o->out > 70 ? 2 : 4;
        v[16] = o->out; v[18] = o->coarse; v[19] = o->fine; v[20] = o->det;
        /* Modulator amounts are written as 0..99; DX7 levels below about 60 add
         * almost no harmonics, so map them to 66..99 and keep a floor. */
        if (is_modulator(rv->algo, i) && o->out) {
            v[16] = (uint8_t)(66U + (o->out * 33U) / 99U);
            if (v[5] < 24) v[5] = 24;
            if (v[6] < 24) v[6] = 24;
        }
        for (unsigned k = 0; k < 4; ++k) if (v[k] > 99) v[k] = 99;
        if (v[0] < 34) v[0] = 34;           /* pads swell in a second or two, not ten */
        if (v[16] > 99) v[16] = 99;
    }
    for (unsigned i = 126; i < 130; ++i) p[i] = 99;
    for (unsigned i = 130; i < 134; ++i) p[i] = 50;
    p[134] = (uint8_t)(rv->algo - 1U); p[135] = rv->fb;
    p[136] = 1; p[137] = 28; p[138] = 35; p[141] = 1; p[142] = 4;
    if (rv->mode == MODE_VIB) { p[137] = 34; p[138] = 55; p[139] = 9; p[141] = 0; p[142] = 0; p[143] = 3; }
    else if (rv->mode == MODE_DRIFT) { p[137] = 4; p[138] = 0; p[139] = DRIFT_DEPTH; p[141] = 0; p[142] = 5; p[143] = 3; }
    p[144] = 24;
}
/* Inverse of groove_fm_unpack: 156-byte layout -> 128-byte VMEM. */
static void pack_raw(uint8_t b[128], const uint8_t p[156])
{
    memset(b, 0, 128);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *v = b + op * 17; const uint8_t *q = p + op * 21;
        memcpy(v, q, 11);
        v[11] = (uint8_t)((q[11] & 3U) | ((q[12] & 3U) << 2));
        v[12] = (uint8_t)((q[13] & 7U) | ((q[20] & 15U) << 3));
        v[13] = (uint8_t)((q[14] & 3U) | ((q[15] & 7U) << 2));
        v[14] = q[16];
        v[15] = (uint8_t)((q[17] & 1U) | ((q[18] & 31U) << 1));
        v[16] = q[19];
    }
    memcpy(b + 102, p + 126, 8); b[110] = p[134] & 31U;
    b[111] = (uint8_t)((p[135] & 7U) | ((p[136] & 1U) << 3));
    memcpy(b + 112, p + 137, 4);
    b[116] = (uint8_t)((p[141] & 1U) | ((p[142] & 7U) << 1) | ((p[143] & 7U) << 4));
    memcpy(b + 117, p + 144, 11);
}
/* Caravan: all 128 factory programs are world instruments, generated from
 * compact recipes at startup before the audio owners are running. */
static uint8_t factory_raw[FM1_FM_PROGRAMS*128];
static unsigned factory_ready;
static FM1_DSP_CODE void factory_init(void)
{
    if (factory_ready) return;
    for (unsigned i = 0; i < V_COUNT; ++i) {
        uint8_t p[156];
        build_params(p, &caravan_voices[i]);
        pack_raw(factory_raw + i * 128, p);
    }
    memcpy(factory_raw, hand_raw, sizeof hand_raw); /* levelled, attack-adjusted copies of the recipes */
    memcpy(factory_raw + V_COUNT * 128, extra_raw, sizeof extra_raw);
    factory_ready = 1;
}
FM1_DSP_CODE const uint8_t *groove_fm_factory_raw(unsigned program)
{
    factory_init();
    return factory_raw+(program%FM1_FM_PROGRAMS)*128;
}
FM1_DSP_CODE void groove_fm_factory(uint8_t p[156], unsigned program)
{
    groove_fm_unpack(p,groove_fm_factory_raw(program));
}
