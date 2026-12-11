/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * Synthesized Silk Road ambience for the optional second built-in sample bank:
 * wind, singing dune, tea, bazaar murmur, wind chimes, camel, goat, bell+hooves.
 * These are stylized impressions, not recordings; all are low-passed and gentle. */
#include "silk_samples.h"
#ifndef FM1_AMBIENCE_BANK_H
#define FM1_AMBIENCE_BANK_H
#include <math.h>
static double amb_rand(uint32_t *s) { *s = *s*1664525u + 1013904223u; return (double)(*s >> 8)/8388608.0 - 1; }
struct amb_res { double y1, y2; };
static double amb_bp(struct amb_res *r, double x, double hz, double q)
{   /* two-pole resonator, unity-ish peak gain */
    const double w = 6.283185307179586*hz/32000.0, rr = exp(-w/(2*q));
    const double y = x*(1-rr) + 2*rr*cos(w)*r->y1 - rr*rr*r->y2;
    r->y2 = r->y1; r->y1 = y; return y;
}
static const uint8_t *ambience_bank(unsigned *bytes)
{
    static uint8_t *bank; static unsigned total;
    static const char *const names[SAMPLE_DRUM_PADS] = SILK_AMBIENCE_NAMES;
    enum { FRAMES = 76800 };
    if (!bank) {
        uint8_t *candidate = calloc(SAMPLE_DRUM_BANK_BYTES, 1);
        float *work = malloc(FRAMES*sizeof *work); int16_t *pcm = malloc(FRAMES*sizeof *pcm);
        unsigned offset = SAMPLE_DRUM_BANK_HEADER;
        const double tau = 6.283185307179586;
        if (!candidate || !work || !pcm) goto failed;
        for (unsigned pad = 0; pad < SAMPLE_DRUM_PADS; ++pad) {
            uint32_t rnd = 12345u + pad*7777u;
            struct amb_res r1 = {0}, r2 = {0}, r3 = {0}, r4 = {0}, v[6][2] = {{{0}}};
            struct amb_res *const rb[2] = {&r1, &r2}, *const rc[2] = {&r3, &r4};
            double lp = 0, lp2 = 0, ph = 0, ph2 = 0, ph3 = 0, mean = 0, peak = 0;
            double strike_t[24], strike_f[24], strike_a[24]; unsigned nstrike = 0;
            double syl_at[6], syl_f0[6], syl_len[6]; double vow_a[6], vow_b[6];
            if (pad == 4) {            /* chime strikes cluster in the first ~1.6 s */
                static const double notes[8] = {1318.5,1568,1760,1975.5,2093,2349,2637,1480};
                for (unsigned k = 0; k < 14; ++k) {
                    strike_t[k] = 0.05 + 1.6*pow(fabs(amb_rand(&rnd)), 0.8);
                    strike_f[k] = notes[(unsigned)(fabs(amb_rand(&rnd))*7.99)];
                    strike_a[k] = 0.35 + 0.65*fabs(amb_rand(&rnd));
                } nstrike = 14;
            }
            if (pad == 3) for (unsigned k = 0; k < 6; ++k) {
                syl_f0[k] = 105 + 110*fabs(amb_rand(&rnd)); syl_at[k] = 0.1*k; syl_len[k] = 0.16 + 0.06*fabs(amb_rand(&rnd));
                vow_a[k] = 350 + 450*fabs(amb_rand(&rnd)); vow_b[k] = 900 + 1300*fabs(amb_rand(&rnd));
            }
            for (unsigned i = 0; i < FRAMES; ++i) {
                const double t = i/32000.0, noise = amb_rand(&rnd);
                lp += (noise-lp)*0.25; lp2 += (noise-lp2)*0.02;
                double value = 0;
                if (pad == 0) {          /* WIND: gusting band-passed noise */
                    double gust = 0.45 + 0.35*sin(tau*0.37*t + 1) + 0.2*sin(tau*0.91*t + 4);
                    double f = 380 + 260*(0.5 + 0.5*sin(tau*0.23*t));
                    value = gust*(1.4*amb_bp(&r1, noise, f, 2.2) + 0.7*amb_bp(&r2, noise, f*2.1, 3.0)) + 0.2*lp2*gust;
                } else if (pad == 1) {   /* DUNE SONG: slow-beating boom around 85 Hz */
                    double sw = sin(3.14159265*t/2.4); sw *= sw;
                    value = sw*(sin(tau*85*t) + 0.8*sin(tau*88.2*t) + 0.6*sin(tau*91.5*t)
                              + 0.25*sin(tau*170.4*t) + 0.15*sin(tau*257*t))*(0.8 + 0.2*sin(tau*2.9*t))
                          + 0.12*sw*amb_bp(&r1, noise, 120, 8);
                } else if (pad == 2) {   /* TEA POUR: trickle, bubbles, glass clink at the end */
                    double flow = fmin(1, t*3)*(t < 1.9 ? 1 : exp(-(t-1.9)*9));
                    value = flow*(0.9*amb_bp(&r1, noise, 1700 + 500*sin(tau*0.8*t), 1.6) + 0.5*amb_bp(&r2, noise, 3000, 2.0));
                    double bub = fmod(t*13.7 + 0.3*sin(tau*0.7*t), 1.0);
                    double bf = 500 + 1500*bub;
                    value += flow*0.55*sin(tau*bf*t)*exp(-bub*9)*(sin(tau*3.1*t) > 0.1 ? 1 : 0.2);
                    if (t > 2.0) { double c = t-2.0; value += 0.7*(sin(tau*2210*c) + 0.6*sin(tau*3180*c) + 0.3*sin(tau*4400*c))*exp(-c*14); }
                } else if (pad == 3) {   /* BAZAAR: six overlapping wordless voices */
                    double voices = 0;
                    for (unsigned k = 0; k < 6; ++k) {
                        double dt = fmod(t - syl_at[k], 0.46 + 0.05*k);
                        if (dt < 0 || dt > syl_len[k]) continue;
                        double env = sin(3.14159265*dt/syl_len[k]); env *= env;
                        double f0 = syl_f0[k]*(1 + 0.04*sin(tau*5*t + k) - 0.08*dt);
                        double pulse = fmod(t*f0, 1.0) < 0.12 ? 1.0 : -0.15;
                        voices += env*(amb_bp(&v[k][0], pulse, vow_a[k], 7) + 0.7*amb_bp(&v[k][1], pulse, vow_b[k], 9));
                    }
                    value = voices*0.9 + 0.25*amb_bp(&r1, noise, 700, 1.2)*(0.5 + 0.5*sin(tau*1.3*t));
                } else if (pad == 4) {   /* CHIMES: scattered bell strikes */
                    for (unsigned k = 0; k < nstrike; ++k) {
                        double c = t - strike_t[k]; if (c < 0) continue;
                        double e = exp(-c*3.2)*strike_a[k]*fmin(1, c*900);
                        value += e*(sin(tau*strike_f[k]*c) + 0.4*sin(tau*strike_f[k]*2.76*c)*exp(-c*5) + 0.15*sin(tau*strike_f[k]*5.4*c)*exp(-c*9));
                    }
                } else if (pad == 5) {   /* CAMEL: rumbling grumble with a snort */
                    double e = sin(3.14159265*fmin(1, t/1.7)); e = e*e*(t < 1.7 ? 1 : 0);
                    double f0 = 92 - 24*t/1.7 + 5*sin(tau*6*t);
                    double rough = 0.55 + 0.45*sin(tau*(26 + 4*sin(tau*3*t))*t);
                    double pulse = fmod(t*f0, 1.0) < 0.2 ? 1.0 : -0.25;
                    double fa = 520 - 140*t/1.7, fb = 1050 + 260*sin(tau*1.7*t);
                    value = e*rough*(amb_bp(&r1, pulse, fa, 5) + 0.6*amb_bp(&r2, pulse, fb, 6));
                    if (t < 0.18) value += 0.8*sin(3.14159265*t/0.18)*amb_bp(&r3, noise, 900, 1.5);
                } else if (pad == 6) {   /* GOAT: two bleats */
                    for (unsigned b = 0; b < 2; ++b) {
                        double dt = t - (0.1 + 0.9*b); if (dt < 0 || dt > 0.7) continue;
                        double e = sin(3.14159265*dt/0.7); e *= e;
                        double f0 = (b ? 255 : 300) - 60*dt + 6*sin(tau*30*dt);
                        double pulse = fmod(dt*f0 + 0.3*b, 1.0) < 0.15 ? 1.0 : -0.18;
                        value += e*(amb_bp(rb[b], pulse, 760 + 120*sin(tau*30*dt), 6) + 0.6*amb_bp(rc[b], pulse, 1500, 7));
                    }
                } else {                 /* BELL HOOF: camel bell with soft hoof thuds */
                    double c = fmod(t, 0.8);
                    value = 0.8*(sin(tau*690*t) + 0.5*sin(tau*1860*t))*exp(-c*5)*(0.5 + 0.5*sin(tau*1.25*t));
                    double h = fmod(t, 0.4);
                    value += 0.9*sin(tau*(75 + 60*exp(-h*30))*h)*exp(-h*22) + 0.3*amb_bp(&r1, noise, 400, 2)*exp(-h*40);
                }
                /* shared softening: two gentle low-passes around 4 kHz */
                ph += (value-ph)*0.55; ph2 += (ph-ph2)*0.55;
                work[i] = (float)ph2; mean += ph2;
            }
            (void)ph3;
            mean /= FRAMES;
            for (unsigned i = 0; i < FRAMES; ++i) {
                double fade = fmin(1, fmin(i/960.0, (FRAMES-1-i)/3200.0));
                work[i] = (float)((work[i]-mean)*fade); if (fabs(work[i]) > peak) peak = fabs(work[i]);
            }
            if (!(peak > 0)) goto failed;
            for (unsigned i = 0; i < FRAMES; ++i) pcm[i] = (int16_t)(work[i]*17000/peak);
            unsigned size = ((FRAMES+SAMPLE_DRUM_CHUNK_FRAMES-1)/SAMPLE_DRUM_CHUNK_FRAMES)*SAMPLE_DRUM_CHUNK_BYTES;
            if (size > SAMPLE_DRUM_BANK_BYTES-offset) goto failed;
            uint8_t *encoded = fm1_sea_encode(pcm, FRAMES, sample_dqt);
            if (!encoded) goto failed;
            uint8_t *entry = candidate+32+pad*28;
            demo_put32(entry,offset); demo_put32(entry+4,FRAMES); demo_put32(entry+8,size);
            memcpy(entry+12,names[pad],strlen(names[pad]));
            memcpy(candidate+offset,encoded,size); offset += size; free(encoded);
        }
        for (unsigned pad = SAMPLE_DRUM_PADS; pad < 16; ++pad) demo_put32(candidate+32+pad*28,offset);
        demo_put32(candidate,0x53314d46); demo_put32(candidate+4,1);
        demo_put32(candidate+8,offset); demo_put32(candidate+20,32000);
        uint32_t crc = UINT32_MAX;
        for (unsigned i = 0; i < offset; ++i) { crc ^= candidate[i]; for (unsigned b = 0; b < 8; ++b) crc = (crc>>1) ^ (0xedb88320u & (0u-(crc&1))); }
        demo_put32(candidate+12,~crc);
        free(work); free(pcm); total = offset; bank = candidate; goto ready;
failed:
        free(work); free(pcm); free(candidate); if (bytes) *bytes = 0; return NULL;
    }
ready:
    if (bytes) *bytes = total;
    return bank;
}
#endif
