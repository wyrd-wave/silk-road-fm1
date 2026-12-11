/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Caravan FM instruments. Each voice is a compact recipe for a 6-operator DX7
 * patch: algorithm, feedback, and six operators listed OP1..OP6.
 * Algorithms used (1-based): 1 = 6>5>4>3 + 2>1; 5 = three pairs 2>1 4>3 6>5;
 * 22 = 6>3,4,5 + 2>1; 31 = 6>5 + carriers 1-4; 32 = six carriers.
 * Ratio = coarse * (1 + fine/100); coarse 0 = 0.5. det 7 = centred. */
#ifndef CARAVAN_VOICES_H
#define CARAVAN_VOICES_H
#include <stdint.h>
struct rop { uint8_t coarse, fine, det, out, r1, r2, r3, r4, l2, l3; };
struct rvoice { char name[11]; uint8_t algo, fb, mode; struct rop op[6]; };
#define OP(c,f,d,o,r1,r2,r3,r4,l2,l3) {c,f,d,o,r1,r2,r3,r4,l2,l3}
#define PLK(c,f,d,o,dec)  OP(c,f,d,o,99,dec,30,60,0,0)      /* struck/plucked, fades */
#define DEC(c,f,d,o,dec,fl) OP(c,f,d,o,99,dec,35,55,fl,fl)  /* decays to a floor level */
#define SUS(c,f,d,o,att,rel) OP(c,f,d,o,att,60,50,rel,99,99)  /* held */
#define SWL(c,f,d,o,att,fl,rel) OP(c,f,d,o,att,40,50,rel,78+(fl)/3,78+(fl)/3) /* settles, stays bright enough to sing */
#define NIL OP(1,0,7,0,99,50,30,60,0,0)
enum { MODE_NONE, MODE_DRIFT, MODE_VIB };
enum {
    V_OUD, V_QANUN, V_SANTUR, V_NEY, V_DUDUK, V_ZURNA, V_KEMENCHE, V_MORIN,
    V_SITAR, V_KALIMBA, V_HANDPAN, V_TUBULAR, V_CELESTA, V_TILE, V_GLASS, V_MARIMBA,
    V_NYLON, V_BANSURI, V_JAWHARP, V_CHIME, V_RABAB, V_VIBES,
    V_GUEMBRI, V_THUMP, V_TANBUR, V_FMBASS, V_SUBDUNE, V_DIDGE, V_CELLO, V_WOOD, V_REEDLOW, V_STONE,
    V_HARMONIUM, V_SILK, V_AIR, V_SUNRISE, V_DRONEORG, V_KHOOMEI, V_CHOIR, V_ICEPAD, V_GLASSPAD, V_WIND,
    V_COUNT
};
#endif
