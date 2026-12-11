/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "instrument.h"
#include "fm_patch.h"
#include "drum808.h"
#include "sampledrum.h"
#include "caravan_voices.h"
#include "extra_voices.h"
#include <string.h>

/* FM1 arrangements. Small musical recipes expand into the normal
 * editable project format, avoiding sixteen 4 KiB images in program Flash.
 * No random generation, engine allocation or live-state changes happen here.
 * Notes are MIDI pitches; masks read from bit 0 (the first sixteenth note).
 * Unused tracks stay empty, muted, and use the small PSG engine. */
enum { KEYS, BASS, ARP, LEAD, PAD, BEAT, PERC, STAB };
struct part {
    uint8_t source : 3, role : 3;
    uint8_t tone, level, sends;
};
struct scene {
    char name[13];
    uint8_t bpm, root, scale, swing, rhythm, motif, count;
    uint8_t decay, delay_steps, feedback, fx_level, prog, chord, notes; /* notes: unused (every stop has patterns) */
    struct part part[8];
};
#define FM(tone, role, level, rev, dly) {GROOVE_DX7, role, tone, level, rev + 16*dly}
#define AC(tone, role, level, rev, dly) {GROOVE_303, role, tone, level, rev + 16*dly}
#define PS(tone, role, level, rev, dly) {GROOVE_PSG, role, tone, level, rev + 16*dly}
#define PL(tone, role, level, rev, dly) {GROOVE_PLUCK, role, tone, level, rev + 16*dly}
#define DR(level) {GROOVE_808, BEAT, 0, level, 0}
#define SA(role, level, tune) {GROOVE_SAMPLE, role, tune, level, 1} /* tune: pot 0..48, 24 = as recorded */
/* Sixteen genre sketches. Sends are intentional per part: bass stays
 * dry, keys get a small room, sparse leads and arps get tempo-related echoes.
 * delay_steps counts sixteenths at the scene's initial tempo. */
/* CARAVAN: sixteen stops along the Silk Road, west to east and north.
 * Turn the HOME presets knob to travel. Each stop sets scale (with
 * quarter-tones), rhythm, tempo, sounds and a steady drone. prog picks the
 * root movement, chord picks the drone/pad voicing (id 13..16). */
enum { HIJAZ, BAYATI, RAST, KURD, MONGOL, SIBERIA, HIJAZKAR, SCALES };
enum { CH_FIFTH = 13, CH_TRIAD5 = 14, CH_FOURTH = 15, CH_SUS = 16 };
static const struct scene scenes[GROOVE_FACTORY_PROJECTS] = {
    {"GRANADA", 83,45,KURD,8,3,2,8,70,2,34,78,2,CH_FOURTH, 0, {SA(BEAT,96,25), FM(51,BASS,96,0,0), FM(39,PAD,96,5,0), FM(98,ARP,96,6,3), FM(120,ARP,96,6,3), FM(43,LEAD,96,4,2), FM(119,ARP,96,6,3), FM(14,LEAD,96,5,2)}},
    {"TANGIER", 78,45,HIJAZ,6,0,0,8,72,3,34,80,2,CH_FIFTH, 4, {FM(X_DEEP_PLK,LEAD,96,4,3), FM(V_GUEMBRI,BASS,96,0,0), SA(BEAT,96,24), FM(X_GOLD_RED,PAD,96,5,0), FM(107,LEAD,96,5,2), FM(69,LEAD,96,5,2), FM(76,ARP,96,6,3), FM(41,LEAD,96,4,2)}},
    {"MARRAKESH", 75,40,HIJAZ,4,3,1,8,68,3,30,78,0,CH_TRIAD5, 0, {SA(BEAT,96,21), FM(26,BASS,96,0,0), FM(5,PAD,96,5,0), FM(67,ARP,96,5,2), FM(102,ARP,96,5,2), FM(72,ARP,96,5,2), FM(45,LEAD,96,5,2), FM(91,PAD,96,5,0)}},
    {"FEZ MEDINA", 72,43,BAYATI,10,1,3,8,74,3,32,80,1,CH_FIFTH, 0, {SA(BEAT,96,24), FM(28,BASS,96,0,0), FM(124,PAD,96,5,0), FM(68,ARP,96,6,3), FM(46,LEAD,96,5,2), FM(4,LEAD,96,4,2), FM(75,ARP,96,6,3), FM(55,LEAD,96,5,2)}},
    {"ISTANBUL", 93,43,HIJAZ,8,2,1,8,62,2,34,76,1,CH_SUS, 0, {SA(BEAT,96,25), FM(29,BASS,96,0,0), FM(104,PAD,96,5,0), FM(18,LEAD,96,5,2), FM(103,ARP,96,6,3), FM(40,LEAD,96,4,2), FM(106,LEAD,96,5,2), FM(83,ARP,96,6,3)}},
    {"CAIRO NIGHT", 64,38,HIJAZKAR,8,0,5,8,80,3,36,84,4,CH_FIFTH, 0, {SA(BEAT,96,27), FM(56,BASS,96,0,0), FM(36,PAD,96,5,0), FM(3,LEAD,96,4,2), FM(32,LEAD,96,4,2), FM(81,LEAD,96,4,2), FM(64,LEAD,96,4,2), FM(33,ARP,96,5,2)}},
    {"PETRA DAWN", 58,41,BAYATI,0,7,3,8,96,1,48,92,3,CH_FIFTH, 0, {SA(PERC,96,22), FM(25,BASS,96,0,0), FM(114,PAD,96,5,0), FM(100,ARP,96,6,3), FM(73,ARP,96,6,3), FM(80,ARP,96,6,3), FM(77,ARP,96,6,3), FM(12,ARP,96,5,2)}},
    {"DAMASCUS", 90,45,HIJAZ,6,6,4,8,60,2,30,74,1,CH_SUS, 0, {SA(BEAT,96,25), FM(30,BASS,96,0,0), FM(47,PAD,96,5,0), FM(94,ARP,96,5,2), FM(117,LEAD,96,5,2), FM(0,ARP,96,5,2), FM(87,LEAD,96,5,2), FM(126,ARP,96,5,2)}},
    {"ISFAHAN", 70,40,RAST,4,5,0,8,80,3,40,84,0,CH_FOURTH, 0, {SA(PERC,96,24), FM(24,BASS,96,0,0), FM(108,PAD,96,5,0), FM(6,LEAD,96,4,2), FM(49,PAD,96,5,0), FM(13,ARP,96,5,2), FM(86,ARP,96,5,2), FM(79,PAD,96,5,0)}},
    {"BUKHARA", 74,38,BAYATI,6,1,2,8,72,3,32,80,1,CH_TRIAD5, 0, {SA(BEAT,96,24), FM(23,BASS,96,0,0), FM(48,PAD,96,5,0), FM(53,LEAD,96,5,2), FM(89,ARP,96,5,2), FM(38,PAD,96,5,0), FM(62,LEAD,96,5,2), FM(71,ARP,96,6,3)}},
    {"SAMARKAND", 80,45,RAST,0,3,4,8,88,2,44,86,4,CH_FIFTH, 0, {SA(BEAT,96,26), FM(57,BASS,96,0,0), FM(65,PAD,96,5,0), FM(88,LEAD,96,5,2), FM(66,ARP,96,5,2), FM(111,ARP,96,6,3), FM(116,ARP,96,5,2), FM(44,LEAD,96,5,2)}},
    {"KASHGAR", 85,43,RAST,6,6,5,8,64,2,32,76,0,CH_FIFTH, 0, {SA(BEAT,96,22), FM(31,BASS,96,0,0), FM(78,PAD,96,5,0), FM(8,LEAD,96,5,2), FM(125,ARP,96,5,2), FM(63,ARP,96,6,3), FM(101,ARP,96,5,2), FM(54,ARP,96,6,3)}},
    {"ALTAI", 96,36,SIBERIA,0,4,2,8,66,2,34,76,0,CH_FIFTH, 0, {SA(BEAT,96,15), FM(95,PAD,96,5,0), FM(21,LEAD,96,5,2), FM(35,LEAD,96,4,2), FM(74,ARP,96,6,3), FM(7,LEAD,96,4,2), FM(112,ARP,96,6,3), FM(19,LEAD,96,5,2)}},
    {"BAIKAL ICE", 53,36,SIBERIA,0,7,3,8,100,1,50,94,0,CH_SUS, 0, {SA(PERC,96,14), FM(37,PAD,96,5,0), FM(17,LEAD,96,4,2), FM(93,ARP,96,6,3), FM(27,LEAD,96,5,2), FM(97,LEAD,96,5,2), FM(118,LEAD,96,4,2), FM(11,LEAD,96,5,2)}},
    {"DUNHUANG", 61,38,MONGOL,0,7,3,8,90,1,46,90,0,CH_FIFTH, 0, {SA(PERC,96,20), FM(82,PAD,96,5,0), FM(122,ARP,96,5,2), FM(92,ARP,96,6,3), FM(61,ARP,96,6,3), FM(60,LEAD,96,5,2), FM(20,ARP,96,5,2), FM(84,ARP,96,5,2)}},
    {"GOBI GALLOP", 90,40,MONGOL,0,4,0,8,74,2,36,82,0,CH_TRIAD5, 0, {SA(BEAT,96,17), FM(50,PAD,96,5,0), FM(42,LEAD,96,5,2), FM(85,LEAD,96,5,2), FM(10,LEAD,96,5,2), FM(90,LEAD,96,4,2), FM(15,ARP,96,5,2), FM(113,ARP,96,6,3)}}
};
/* Seven scale degrees per mode (pentatonic modes repeat into the next octave)
 * and per-degree cents offsets from 12-TET: rast/bayati use quarter-tones. */
struct scale { uint8_t len, step[7]; int8_t cents[7]; };
static const struct scale scale_table[SCALES] = {
    [HIJAZ]   = {7, {0,1,4,5,7,8,10}, {0,0,0,0,0,0,0}},
    [BAYATI]  = {7, {0,2,3,5,7,8,10}, {0,-50,0,0,0,0,0}},
    [RAST]    = {7, {0,2,4,5,7,9,11}, {0,0,-50,0,0,0,-50}},
    [KURD]    = {7, {0,1,3,5,7,8,10}, {0,0,0,0,0,0,0}},
    [MONGOL]  = {5, {0,2,4,7,9,12,14}, {0,0,0,0,0,0,0}},
    [SIBERIA] = {5, {0,3,5,7,10,12,15}, {0,0,0,0,0,0,0}},
    [HIJAZKAR]= {7, {0,1,4,5,7,8,11}, {0,0,0,0,0,0,0}}
};
#undef FM
#undef AC
#undef PS
#undef PL
#undef DR
#undef SA

/* Kick, backbeat, closed hat, open hat and a small percussion response:
 * 0 maqsum, 1 saidi, 2 ayyub, 3 3+3+2 tresillo, 4 steppe gallop,
 * 5 swinging six, 6 dabke, 7 slow camel walk. */
static const uint16_t beats[8][5] = {
    {0x0101,0x1044,0x5555,0x0400,0x0080},
    {0x0105,0x1040,0x5555,0x0000,0x8000},
    {0x0909,0x5050,0x5555,0x0000,0x4400},
    {0x4949,0x1010,0x9249,0x0000,0x2080},
    {0x1111,0x0404,0xdddd,0x0000,0x8000},
    {0x0841,0x1010,0x5555,0x4000,0x0080},
    {0x0501,0x1040,0x4545,0x0400,0x2080},
    {0x0001,0x0100,0x1111,0x0000,0x4040}
};
/* Variation baked into every pattern: hit-to-hit velocity wobble and ghost
 * notes that only sometimes play (the engine rolls the dice on each pass). */
static unsigned vary_state;
static unsigned vary(unsigned amount)       /* 0..2*amount, centred on amount */
{
    vary_state ^= vary_state << 13; vary_state ^= vary_state >> 17; vary_state ^= vary_state << 5;
    return vary_state % (2U * amount + 1U);
}
static uint8_t jitter(unsigned base, unsigned amount)
{
    int value = (int)base + (int)vary(amount) - (int)amount;
    return (uint8_t)(value < 20 ? 20 : value > 127 ? 127 : value);
}
static unsigned bar_root(const struct scene *s, unsigned bar)
{
    /* 0 drone, 1 tonic-fourth, 2 Andalusian cadence, 3 tonic-fifth, 4 tonic/second pull */
    static const uint8_t progression[5][4] = {{0,0,0,0},{0,0,5,0},{0,10,8,7},{0,0,7,0},{0,0,1,0}};
    return s->root + progression[s->prog][bar];
}

static unsigned roll(unsigned n)            /* 0..n-1 */
{
    vary_state ^= vary_state << 13; vary_state ^= vary_state >> 17; vary_state ^= vary_state << 5;
    return n ? vary_state % n : 0;
}
/* Scale degree to semitones; degrees wrap into octaves both ways. */
static int degree(const struct scale *sc, int d)
{
    int len = sc->len, o = d >= 0 ? d / len : -((-d + len - 1) / len);
    return 12 * o + sc->step[d - o * len];
}
static void melodic(struct groove_step *n, int pitch, unsigned velocity, unsigned gate, unsigned tie,
                    unsigned chord, unsigned chance)
{
    if (pitch < 24) pitch += 12;
    if (pitch > 96) pitch -= 12;
    n->note = (uint8_t)pitch; n->velocity = (uint8_t)velocity;
    n->drums = (uint16_t)(chord | (gate << 5) | ((chance & 7U) << 9) | (tie << 12));
}
/* One part's 64 steps (4 bars). rank = this part's place among the parts of its role, of `of`.
 * Parts of one role take turns (call and response) so a full stop never turns to mush. */
static void write_part(struct groove_step step[GROOVE_STEPS], const struct scene *s, const struct part *v,
                       unsigned rank, unsigned of)
{
    const struct scale *sc = &scale_table[s->scale];
    if (v->role == BEAT || v->role == PERC) {
        const uint16_t *b = beats[s->rhythm];
        unsigned sample = v->source == GROOVE_SAMPLE;
        uint16_t hats = (uint16_t)(b[2] ^ (1U << (1 + 2 * roll(7))));   /* each stop moves one hat */
        uint16_t answer = (uint16_t)(b[4] | (1U << (3 + roll(12))));
        unsigned fill = roll(4), ghost = 4 + roll(3);
        for (unsigned bar = 0; bar < 4; ++bar)
            for (unsigned i = 0; i < 16; ++i) {
                struct groove_step *n = &step[bar * 16 + i];
                unsigned bit = 1U << i;
                if (v->role == BEAT && (b[0] & bit)) n->drums |= 1U;
                if (b[1] & bit) n->drums |= (uint16_t)(1U << (v->role == PERC && sample ? 2 : 1));
                if (hats & bit) n->drums |= (uint16_t)(1U << (sample ? 6 : 10));
                if (b[3] & bit) {
                    n->drums &= (uint16_t)~(1U << (sample ? 6 : 10));
                    n->drums |= (uint16_t)(1U << (sample ? 7 : 9));
                }
                if ((answer & bit) && (bar & 1U)) n->drums |= (uint16_t)(1U << (sample ? 2 : 5));
                if (bar == 3 && i >= 12 && (fill >> (i & 1U) & 1U) && i % 2 == fill % 2)
                    n->drums |= (uint16_t)(1U << (sample ? 4 : 3));
                if (bar == 3 && i == 15) n->drums |= (uint16_t)(1U << (sample ? 4 : 3));
                if (n->drums) {
                    unsigned main = (n->drums & 3U) != 0 || (v->role == PERC && sample && (b[1] & bit));
                    n->velocity = jitter(main ? 96 : i % 4 == 0 ? 72 : 57 + (bar & 1U) * 4, main ? 9 : 12);
                    if (!main && !(bar == 3 && i == 15))
                        n->note = (uint8_t)((i % 4 == 0 ? 7U : ghost + (i & 1U)) << 4);
                }
            }
        return;
    }
    if (v->role == BASS) {
        static const uint8_t spots[8] = {3, 6, 7, 8, 10, 11, 12, 14};
        static const int8_t moves[6] = {0, 7, 12, 5, -2, 3};
        unsigned mask = 1U, extra = 2 + roll(3);
        while (extra) { unsigned b = 1U << spots[roll(8)]; if (!(mask & b)) { mask |= b; --extra; } }
        int line[16];
        for (unsigned i = 0; i < 16; ++i) line[i] = i == 0 ? 0 : moves[roll(6)];
        for (unsigned bar = 0; bar < 4; ++bar) {
            unsigned m = bar == 3 ? (mask | 1U << 15) & ~(1U << 14) : mask;
            for (unsigned i = 0; i < 16; ++i) if (m >> i & 1U) {
                int pitch = (int)bar_root(s, bar) + (bar == 3 && i == 15 ? 7 : line[i]);
                unsigned next = i + 1; while (next < 16 && !(m >> next & 1U)) ++next;
                melodic(&step[bar * 16 + i], pitch, jitter(i == 0 ? 96 : 78, 7), next - i >= 3 ? 14 : 10, 0, 0, i ? 7 : 0);
            }
        }
        return;
    }
    if (v->role == PAD || v->role == KEYS || v->role == STAB) {
        for (unsigned bar = 0; bar < 4; ++bar) {
            unsigned root = bar_root(s, bar);
            if (v->role == PAD && rank == 0) {          /* the drone chord, held */
                melodic(&step[bar * 16], (int)root + 12, jitter(80, 0), 15, 1, s->chord, 0);
            } else if (v->role == PAD) {                /* a second pad: a slow line in long notes */
                static const int8_t lines[4][4] = {{4,3,2,4},{2,4,5,4},{7,6,4,2},{4,5,4,2}};
                const int8_t *ln = lines[(rank + roll(4)) % 4];
                for (unsigned h = 0; h < 2; ++h)
                    melodic(&step[bar * 16 + h * 8], (int)s->root + 24 + degree(sc, ln[(bar * 2 + h) % 4]),
                            jitter(70, 4), 15, 1, 0, 0);
            } else {
                unsigned mask = v->role == STAB ? 0x0444 : (0x0909 | (1U << (2 + roll(12))));
                for (unsigned i = 0; i < 16; ++i) if (mask >> i & 1U)
                    melodic(&step[bar * 16 + i], (int)root + 12, jitter(i % 4 == 0 ? 86 : 72, 6),
                            v->role == STAB ? 9 : 12, v->role == KEYS && (i == 0 || i == 8), s->chord, i % 4 ? 6 : 0);
            }
        }
        return;
    }
    if (v->role == ARP) {
        static const int8_t shapes[6][8] = {
            {0,2,4,7,4,2,0,2}, {7,4,2,0,2,4,7,9}, {0,4,2,5,4,7,5,4},
            {0,4,0,5,0,4,0,2}, {0,2,4,2,5,4,2,4}, {4,2,0,-1,0,2,4,5}};
        const int8_t *shape = shapes[roll(6)];
        unsigned every = rank % 3 == 0 ? 2 : rank % 3 == 1 ? 4 : 3, offset = rank % 3 == 1 ? 2 : 0;
        int lift = rank & 1U ? 12 : 24;
        unsigned rest_bar = of > 1 ? (rank + 1) % 4 : 4;   /* each arp breathes in a different bar */
        for (unsigned bar = 0; bar < 4; ++bar) {
            if (bar == rest_bar) continue;
            int shift = (int)bar_root(s, bar) - (int)s->root;
            unsigned k = 0;
            for (unsigned i = offset; i < 16; i += every, ++k)
                melodic(&step[bar * 16 + i], (int)s->root + lift + shift + degree(sc, shape[(k + bar) % 8]),
                        jitter(k % 2 ? 64 : 76, 6), 9, 0, 0, i % 4 == 0 ? 0 : 6);
        }
        return;
    }
    /* LEAD: a phrase of its own, played in its own bars; the others answer. */
    static const uint8_t onsets[10] = {0, 2, 3, 4, 6, 8, 10, 11, 12, 14};
    unsigned rhythm = 0, notes = 3 + roll(4);
    while (notes) { unsigned b = 1U << onsets[roll(10)]; if (!(rhythm & b)) { rhythm |= b; --notes; } }
    int d = (int)(roll(3) * 2), lift = rank & 1U ? 12 : 24;
    for (unsigned bar = 0; bar < 4; ++bar) {
        unsigned mine = of <= 1 || bar % (of < 4 ? of : 4) == rank % 4 || (of > 4 && bar == (rank + 2) % 4 && rank >= 4);
        if (!mine) {                                    /* outside its bars: now and then one long note */
            if (roll(8) < 3) melodic(&step[bar * 16 + 8 + 2 * roll(3)], (int)s->root + lift + degree(sc, (int)roll(5)),
                                     jitter(62, 5), 14, 1, 0, 4);
            continue;
        }
        unsigned last = 0;
        for (unsigned i = 0; i < 16; ++i) if (rhythm >> i & 1U) last = i;
        for (unsigned i = 0; i < 16; ++i) if (rhythm >> i & 1U) {
            static const int8_t walk[7] = {-2, -1, -1, 0, 1, 1, 2};
            d += walk[roll(7)]; if (d < -2) d = -1; if (d > 8) d = 7;
            int here = d;
            if (bar == 3 && i == last) here = 0;        /* the phrase comes home */
            unsigned next = i + 1; while (next < 16 && !(rhythm >> next & 1U)) ++next;
            melodic(&step[bar * 16 + i], (int)s->root + lift + degree(sc, here),
                    jitter(i % 4 == 0 ? 90 : 78, 7), next - i >= 3 ? 13 : 11, 0, 0, i % 4 == 0 ? 0 : 7);
        }
    }
}
static void demo_voice(uint8_t q[156], unsigned tone)
{
    groove_fm_factory(q, tone < FM1_FM_PROGRAMS ? tone : 0);
}
static void preset(struct groove_preset *p, const struct part *v)
{
    p->type = v->source; p->volume = v->level; p->modified = 1;
    p->controls.envelope[2] = 100;
    if (v->source == GROOVE_DX7) {
        demo_voice(p->data, v->tone); p->program = v->tone; p->modified = 0;
    }
    else if (v->source == GROOVE_303) {
        static const uint8_t bass[4][BASS303_NPARAMS] = {
            {45,24,32,52,62,0,64,96,0,1,14,5},
            {60,66,73,56,74,0,64,94,6,1,26,10},
            {65,44,58,39,65,0,64,92,0,1,14,8},
            {34,18,20,62,42,1,64,100,0,1,20,5}
        };
        memcpy(p->data, bass[v->tone], BASS303_NPARAMS);
        p->program = p->data[BASS303_WAVE]; p->controls.mono = 1;
    } else if (v->source == GROOVE_808) {
        /* Public D8_PRESET_BYTES format: selectors, then two parameter sets.
         * Sound selectors must match each set for a lossless store/load. */
        unsigned at = D8_NUM;
        for (unsigned variant = 0; variant < 2; ++variant)
            for (unsigned part = 0; part <= D8_NUM; ++part)
                for (int i = 0; i < drum808_nparams((int)part); ++i) {
                    const fm1_param_t *d = drum808_param((int)part, i);
                    static const uint8_t levels[D8_NUM] = {70,52,46,42,38,36,46,28,25,30,29};
                    static const uint8_t pans[D8_NUM] = {64,64,49,64,79,54,72,80,47,77,72};
                    unsigned value = d->def;
                    if (!strcmp(d->name, "Sound")) value = variant;
                    if (part < D8_NUM) {
                        if (!strcmp(d->name, "Level")) value = levels[part];
                        else if (!strcmp(d->name, "Pan")) value = pans[part];
                        else if (!strcmp(d->name, "Rev")) value = part == D8_SD || part == D8_CP ? 24 : 9;
                        else if (!strcmp(d->name, "Dly")) value = part == D8_RS ? 12 : 0;
                        else if (!strcmp(d->name, "Decay") && part == D8_SD) value = 84;
                    }
                    p->data[at++] = (uint8_t)value;
                }
    } else if (v->source == GROOVE_SAMPLE) {
        p->sampler_pads = SAMPLE_DRUM_PADS;
        for (unsigned pad = 0; pad < SAMPLE_DRUM_PADS; ++pad) {
            uint8_t *pot = p->data + pad * SAMPLE_DRUM_PARAMS;
            for (unsigned i = 0; i < SAMPLE_DRUM_PARAMS; ++i) pot[i] = sampledrum_param(i)->def;
            static const uint8_t levels[SAMPLE_DRUM_PADS] = {105,83,75,83,72,73,58,62};
            pot[SAMPLE_DRUM_LEVEL] = levels[pad];
            if (v->tone) pot[SAMPLE_DRUM_TUNE] = v->tone;
            pot[SAMPLE_DRUM_VELOCITY_LPF] = pad == 0 ? 45 : 100; /* velocity jitter = per-hit brightness jitter, on the real unit too */
            if (pad == 6 || pad == 7) pot[SAMPLE_DRUM_CHOKE] = 1;
        }
    } else if (v->source == GROOVE_PLUCK) {
        static const uint8_t pluck[3][4] = {{88,70,24,48},{103,52,24,66},{79,89,24,42}};
        memcpy(p->data, pluck[v->tone], 4);
    } else {
        p->program = p->data[0] = v->tone; p->data[1] = 16;
        p->data[2] = 24; p->data[3] = v->role == BASS ? 20 : 38;
    }
    p->data[209] = v->sends;
}
const char *groove_factory_name(unsigned index)
{
    return index < GROOVE_FACTORY_PROJECTS ? scenes[index].name : NULL;
}
int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= GROOVE_FACTORY_PROJECTS) return GROOVE_PROJECT_INVALID;
    const struct scene *s = &scenes[index];
    memset(p, 0, sizeof *p);
    memset(p->name, ' ', sizeof p->name); memcpy(p->name, s->name, strlen(s->name));
    p->tempo = s->bpm; p->mute = (uint8_t)(255U << s->count);
    unsigned delay = FM1_SAMPLE_RATE * 60U * s->delay_steps / (s->bpm * 32U);
    p->effects[0] = s->decay;
    p->effects[1] = (uint8_t)((delay - 166U + 7U) / 14U);
    p->effects[2] = s->feedback; p->effects[3] = s->fx_level;
    groove_sequence_defaults(&p->sequence); p->sequence.swing = s->swing;
    /* ids 13..16: open fifth, root-fifth-octave, fourth, suspended */
    static const uint8_t drone_chords[4][8] = {{2,7},{3,7,12},{2,5},{3,5,7}};
    memcpy(p->sequence.chord[12], drone_chords, sizeof drone_chords);
    groove_project_arp_defaults(p);
    unsigned rank[GROOVE_TRACKS], count[8] = {0};
    for (unsigned t = 0; t < s->count && t < GROOVE_TRACKS; ++t) rank[t] = count[s->part[t].role]++;
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        const struct part empty = {GROOVE_PSG,LEAD,0,100,0};
        const struct part *v = t < s->count ? &s->part[t] : &empty;
        preset(&p->preset[t], v);
        if (t >= s->count) continue;
        /* Every stop and every part has its own pattern: the seed is the stop and the track. */
        vary_state = 0x9e3779b9U ^ (index + 1U) * 2654435761U ^ (t + 1U) * 40503U;
        for (unsigned k = 0; k < 4; ++k) (void)roll(2);
        write_part(p->step[t], s, v, rank[t], count[v->role]);
        if (v->source == GROOVE_DX7 && v->role != BEAT && v->role != PERC) {
            /* Play each instrument in its own octave: the voice's transpose says where it
             * lives (a bass two octaves down, a celesta one up); move the part so it sounds
             * the octave nearest that home, whatever the part's role register is. */
            int tr = (int)p->preset[t].data[144] - 24;
            int centre = (int)s->root + (v->role == BASS ? 0 : v->role == ARP || v->role == LEAD ? 24 : 12);
            int d = 69 + tr - centre, k = d >= 0 ? (d + 6) / 12 : -((-d + 5) / 12), shift = 12 * k - tr;
            for (unsigned i = 0; i < GROOVE_STEPS; ++i) {
                struct groove_step *n = &p->step[t][i];
                if (!n->velocity) continue;
                int note = n->note + shift;
                while (note > 108) note -= 12;
                while (note < 12) note += 12;
                n->note = (uint8_t)note;
            }
        }
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}

/* Active stop: scale lock for live keys and per-scene tuning (quarter-tones).
 * 0xff means a user project, so keys are chromatic and tuning is 12-TET. */
static unsigned active_scene = 0xff;
void groove_scene_set(unsigned index, struct groove_tuning t[GROOVE_TRACKS])
{
    active_scene = index < GROOVE_FACTORY_PROJECTS ? index : 0xff;
    if (!t) return;
    memset(t, 0, sizeof(struct groove_tuning) * GROOVE_TRACKS);
    if (active_scene == 0xff) return;
    const struct scene *sc = &scenes[active_scene];
    const struct scale *sl = &scale_table[sc->scale];
    for (unsigned d = 0; d < sl->len; ++d)
        for (unsigned tr = 0; tr < GROOVE_TRACKS; ++tr) {
            unsigned key = (sc->root + sl->step[d]) % 12U, interval = sl->step[d] % 12U;
            int alt = sl->cents[d];
            /* Alternate colour for steps marked QTR: thirds and sevenths move
             * to the neutral quarter-tone between minor and major (a scale
             * note already a quarter-tone flat returns to 12-TET instead). */
            if (interval == 3 || interval == 4 || interval == 10 || interval == 11)
                alt = sl->cents[d] ? 0 : (interval == 3 || interval == 10) ? 50 : -50;
            t[tr].main[key] = sl->cents[d];
            t[tr].alt[key] = (int8_t)alt;
        }
}
unsigned groove_scene_scale(unsigned *root_note, const uint8_t **steps)
{
    if (active_scene == 0xff) return 0;
    const struct scene *sc = &scenes[active_scene];
    *root_note = sc->root; *steps = scale_table[sc->scale].step;
    return scale_table[sc->scale].len;
}
unsigned groove_scene_index(void) { return active_scene; }
const char *groove_scene_scale_name(void)
{
    static const char *const names[SCALES] = {"HIJAZ", "BAYATI", "RAST", "KURD", "MONGOL", "SIBERIA", "HIJAZ KAR"};
    return active_scene == 0xff ? "" : names[scenes[active_scene].scale];
}
