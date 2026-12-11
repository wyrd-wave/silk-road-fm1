/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * Synthesized hand percussion (darbuka, frame drums, riq, finger cymbals) for the built-in bank. */
#include "silk_samples.h"
#ifndef FM1_DEMO_BANK_H
#define FM1_DEMO_BANK_H
#include <math.h>

static void demo_put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8*i));
}
struct demo_formant { double a, r2, gain, y1, y2; };
static const uint8_t *demo_bank(unsigned *bytes)
{
    static uint8_t *bank;
    static unsigned total;
    static const char *const names[SAMPLE_DRUM_PADS] = SILK_PERCUSSION_NAMES;
    /* Pad roles match the factory beats: 0 kick, 1 backbeat, 2 response,
     * 3-5 character hits, 6 closed tick, 7 open shake. */
    static const unsigned duration[SAMPLE_DRUM_PADS] = {14400,5760,4800,22400,30400,28800,8960,19200};
    if (!bank) {
        uint8_t *candidate = calloc(SAMPLE_DRUM_BANK_BYTES, 1);
        float *work = malloc(32000 * sizeof *work);
        int16_t *pcm = malloc(32000 * sizeof *pcm);
        unsigned offset = SAMPLE_DRUM_BANK_HEADER;
        uint32_t random = 1;
        const double tau = 6.283185307179586;
        if (!candidate || !work || !pcm) goto failed;
        for (unsigned pad = 0; pad < SAMPLE_DRUM_PADS; ++pad) {
            const unsigned frames = duration[pad];
            double peak = 0, mean = 0, phase = 0, lp = 0, lp2 = 0;
            double roll_at[16], roll_amp[16];
            if (pad == 4) {
                /* Darbuka trill: sixteen alternating tek/ka strokes that speed up and swell. */
                double at = 0.0, gap = 0.100;
                for (unsigned k = 0; k < 16; ++k) { roll_at[k] = at; roll_amp[k] = 0.50 + 0.50*k/15.0; at += gap; gap *= 0.915; }
            }
            for (unsigned i = 0; i < frames; ++i) {
                const double t = i / 32000.0;
                random = random*1664525u + 1013904223u;
                const double noise = (double)(random >> 8)/8388608.0 - 1;
                lp += (noise-lp)*0.30; lp2 += (noise-lp2)*0.06;
                const double bright = noise - lp, hiss = lp - lp2;  /* high / mid-band noise */
                double value = 0;
                if (pad == 0) {            /* DUM: deep darbuka bass, pitch falls into the skin */
                    double f = 88 + 92*exp(-t*32);
                    phase += f/32000; phase -= floor(phase);
                    value = sin(tau*phase)*exp(-t*8.0) + 0.20*sin(tau*2*phase)*exp(-t*19)
                          + 0.30*hiss*exp(-t*210);
                    value = tanh(value*1.7);
                } else if (pad == 1) {     /* TEK: bright rim stroke */
                    static const double f[4] = {1180,1760,2490,3310}, d[4] = {38,31,27,24}, a[4] = {1,0.7,0.45,0.3};
                    for (unsigned k = 0; k < 4; ++k) value += a[k]*sin(tau*f[k]*t)*exp(-t*d[k]);
                    value += 0.55*bright*exp(-t*150);
                } else if (pad == 2) {     /* KA: soft finger tap */
                    static const double f[3] = {640,960,1470}, d[3] = {58,50,42}, a[3] = {1,0.6,0.3};
                    for (unsigned k = 0; k < 3; ++k) value += a[k]*sin(tau*f[k]*t)*exp(-t*d[k]);
                    value += 0.28*hiss*exp(-t*200);
                } else if (pad == 3) {     /* BENDR: big frame drum with a snare-like rattle */
                    double f = 118*(1 + 0.35*exp(-t*26));
                    phase += f/32000; phase -= floor(phase);
                    value = sin(tau*phase)*exp(-t*5.2) + 0.5*sin(tau*1.58*phase)*exp(-t*9)
                          + 0.25*sin(tau*2.3*phase)*exp(-t*13)
                          + 0.34*bright*exp(-t*7.5)*(0.55 + 0.45*sin(tau*183*t))
                          + 0.40*hiss*exp(-t*140);
                } else if (pad == 4) {     /* ROLL: accelerating darbuka trill */
                    for (unsigned k = 0; k < 16; ++k) {
                        double dt = t - roll_at[k];
                        if (dt < 0 || dt > 0.14) continue;
                        double e = exp(-dt*46)*roll_amp[k];
                        if (k & 1) value += e*(sin(tau*640*dt) + 0.6*sin(tau*960*dt));
                        else value += e*(sin(tau*1180*dt) + 0.7*sin(tau*1760*dt) + 0.3*sin(tau*2490*dt));
                    }
                } else if (pad == 5) {     /* DAF: frame drum with ringing jingles */
                    static const double jf[5] = {3980,5230,6740,8110,9570}, jd[5] = {5.5,6.5,7.5,8.5,9.5}, ja[5] = {0.40,0.35,0.30,0.25,0.20};
                    double f = 105*(1 + 0.4*exp(-t*20));
                    phase += f/32000; phase -= floor(phase);
                    value = 0.95*sin(tau*phase)*exp(-t*7);
                    for (unsigned k = 0; k < 5; ++k)
                        value += ja[k]*sin(tau*jf[k]*t + k)*exp(-t*jd[k])*(1 + 0.35*sin(tau*(6.5+k)*t));
                    value += 0.18*bright*exp(-t*12);
                } else if (pad == 6) {     /* SAGAT: finger cymbal ping */
                    static const double f[5] = {2980,3610,4260,5120,5990}, d[5] = {20,17,15,13,12}, a[5] = {0.6,0.5,0.4,0.3,0.2};
                    for (unsigned k = 0; k < 5; ++k) value += a[k]*sin(tau*f[k]*t)*exp(-t*d[k]);
                    value += 0.12*bright*exp(-t*80);
                } else {                   /* RIQ: tambourine shake */
                    static const double f[3] = {6000,7400,9000};
                    double shake = exp(-t*5.5)*(0.55 + 0.45*fabs(sin(tau*10*t)))*fmin(1.0, t*400);
                    value = 0.9*bright*shake;
                    for (unsigned k = 0; k < 3; ++k) value += 0.18*sin(tau*f[k]*t)*shake;
                }
                work[i] = (float)value; mean += value;
            }
            /* Gentle two-pass low-pass (about 4.5 kHz): no piercing top end in any hit. */
            { double a = 0, b = 0; for (unsigned i = 0; i < frames; ++i) { a += (work[i]-a)*0.58; b += (a-b)*0.58; work[i] = (float)b; } mean = 0; for (unsigned i = 0; i < frames; ++i) mean += work[i]; }
            mean /= frames;
            for (unsigned i = 0; i < frames; ++i) {
                double fade = fmin(1, fmin(i/48.0, (frames-1-i)/512.0));
                work[i] = (float)((work[i]-mean)*fade);
                if (fabs(work[i]) > peak) peak = fabs(work[i]);
            }
            if (!(peak > 0)) goto failed;
            double level = pad == 0 ? 23500 : pad == 6 || pad == 7 ? 16500 : 21000;
            for (unsigned i = 0; i < frames; ++i) pcm[i] = (int16_t)(work[i]*level/peak);
            unsigned size = ((frames+SAMPLE_DRUM_CHUNK_FRAMES-1)/SAMPLE_DRUM_CHUNK_FRAMES)*SAMPLE_DRUM_CHUNK_BYTES;
            if (size > SAMPLE_DRUM_BANK_BYTES-offset) goto failed;
            uint8_t *encoded = fm1_sea_encode(pcm, frames, sample_dqt);
            if (!encoded) goto failed;
            uint8_t *entry = candidate+32+pad*28;
            demo_put32(entry,offset); demo_put32(entry+4,frames); demo_put32(entry+8,size);
            memcpy(entry+12,names[pad],strlen(names[pad]));
            memcpy(candidate+offset,encoded,size); offset += size; free(encoded);
        }
        /* Existing 512-byte, 16-entry disk layout; the last eight are empty.
         * Eight playable pads; retain the compatible on-disk format. */
        for (unsigned pad = SAMPLE_DRUM_PADS; pad < 16; ++pad) demo_put32(candidate+32+pad*28,offset);
        demo_put32(candidate,0x53314d46); demo_put32(candidate+4,1);
        demo_put32(candidate+8,offset); demo_put32(candidate+20,32000);
        uint32_t crc = UINT32_MAX;
        for (unsigned i = 0; i < offset; ++i) {
            crc ^= candidate[i];
            for (unsigned b = 0; b < 8; ++b) crc = (crc>>1) ^ (0xedb88320u & (0u-(crc&1)));
        }
        demo_put32(candidate+12,~crc);
        free(work); free(pcm); total = offset; bank = candidate;
        goto ready;
failed:
        free(work); free(pcm); free(candidate);
        if (bytes) *bytes = 0;
        return NULL;
    }
ready:
    if (bytes) *bytes = total;
    return bank;
}
#endif