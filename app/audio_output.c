/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "audio_output.h"
#include "fm1_engine_control.h"
#include "fm1_audio_io.h"
#include "silk.h"

static unsigned output_gain;
static int32_t usb_pcm[FM1_BLOCK_WORDS] __attribute__((aligned(32)));
static int16_t bluetooth_pcm[FM1_BLOCK_WORDS] __attribute__((aligned(32)));

/* Caravan soft filter, device-side. The prebuilt engine renders all tracks
 * internally, so APP can only shape the summed instrument output: a gentle
 * 12 dB/oct state-variable low-pass (Q about 0.8..1.25, never sharp) whose
 * cutoff (about 3.0..5.4 kHz) and damping wander slowly on two independent
 * random targets. Integer only (no FPU or libc in the audio interrupt).
 * USB and Bluetooth audio are mixed in afterwards, unfiltered. */
#define SOFT_Q30 1073741824LL
static struct { int32_t low[2], band[2]; uint32_t rng, fc, fq, tfc, tfq; uint8_t ready; } soft;
static FM1_AUDIO_CODE uint32_t soft_rand(void)
{
    uint32_t r = soft.rng ? soft.rng : 0x6d2b79f5U;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    return soft.rng = r;
}
static FM1_AUDIO_CODE void soft_filter(int32_t *x)
{
    /* Targets and positions are 0..65535. Re-roll ~3% of blocks, glide 1/16. */
    if ((soft_rand() & 31U) == 0) soft.tfc = soft_rand() & 0xffffU;
    if ((soft_rand() & 31U) == 0) soft.tfq = soft_rand() & 0xffffU;
    soft.fc = (uint32_t)((int32_t)soft.fc + (((int32_t)soft.tfc - (int32_t)soft.fc) >> 4));
    soft.fq = (uint32_t)((int32_t)soft.fq + (((int32_t)soft.tfq - (int32_t)soft.fq) >> 4));
    /* hz = 4200 * (0.72 + 0.56 * fc); w = pi * hz / 44100 in Q30.
     * f = 2 sin(w) ~ 2 (w - w^3 / 6); error < 0.01% below 5.5 kHz. */
    int64_t hz = 3024 + ((2352LL * soft.fc) >> 16);
    hz = hz * (256 - (silk_darkness * 77 >> 8)) >> 8;   /* night: about 30% darker */
    hz = hz * (64 + silk_tone * 19) >> 8;                /* live TONE: down to 1/4, never brighter */
    int64_t w = (hz * 3373259426LL) / 44100;            /* pi in Q30 = 3373259426 */
    int64_t w3 = (((w * w) >> 30) * w) >> 30;
    int32_t f = (int32_t)(2 * (w - w3 / 6));
    /* Damping 0.8..1.2 in Q30 (resonance at most about +2 dB). */
    int32_t q = (int32_t)((858993459LL) + ((429496730LL * soft.fq) >> 16));
    for (unsigned c = 0; c < 2; ++c) {
        int32_t low = soft.low[c], band = soft.band[c];
        for (unsigned i = c; i < FM1_BLOCK_WORDS; i += 2) {
            low += (int32_t)(((int64_t)f * band) >> 30);
            int32_t high = x[i] - low - (int32_t)(((int64_t)q * band) >> 30);
            band += (int32_t)(((int64_t)f * high) >> 30);
            x[i] = low;
        }
        soft.low[c] = low; soft.band[c] = band;
    }
}
void fm1_output_reset(void)
{
    output_gain = 0;
    soft.low[0] = soft.low[1] = soft.band[0] = soft.band[1] = 0;
    soft.fc = soft.tfc = 0x8000U; soft.fq = soft.tfq = 0x8000U;
    soft.ready = 1;
}
static inline __attribute__((always_inline)) int32_t limit(int64_t value)
{
    /* Bias signed 24-bit PCM into [0, 2^24). Unsigned arithmetic also
     * defines the check at the int64 limits, without two wide compares. */
    if (((uint64_t)value + 8388608U) >> 24)
        return value < 0 ? -8388608 : 8388607;
    return (int32_t)value;
}
FM1_AUDIO_CODE void fm1_output_mix(int32_t *output)
{
    if (!output) return;
    if (!soft.ready) fm1_output_reset();
    soft_filter(output);
    unsigned target = fm1_engine_output_level();
    if (target > 127U) target = 127U;
    int delta = (int)target - (int)output_gain;
    output_gain = (unsigned)((int)output_gain + (delta > 8 ? 8 : delta < -8 ? -8 : delta));

    uint16_t usb_gain[2] = {0, 0};
    int usb_frames = fm1_usb_audio_read(usb_pcm, FM1_BLOCK_FRAMES, usb_gain);
    unsigned left = ((unsigned)usb_gain[0] * output_gain) >> 7;
    unsigned right = ((unsigned)usb_gain[1] * output_gain) >> 7;
    /* Accumulate USB before clipping, then add Bluetooth.
     * Discard the block if the USB stream resets. */
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
        int64_t value = ((int64_t)output[i] * output_gain) >> 7;
        if (usb_frames == FM1_BLOCK_FRAMES)
            value += ((int64_t)usb_pcm[i] * ((i & 1U) ? right : left)) >> 7;
        output[i] = usb_frames == -2 ? 0 : limit(value);
    }
    if (fm1_bluetooth_audio_read(bluetooth_pcm, FM1_BLOCK_FRAMES) == FM1_BLOCK_FRAMES) {
        /* output is already clipped to 24 bits. Adding signed 16-bit PCM
         * times at most 254 fits in 25 bits, so this stage needs no int64. */
        for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
            int32_t value = output[i] + (int32_t)bluetooth_pcm[i] * (int32_t)(output_gain * 2U);
            output[i] = value > 8388607 ? 8388607 : value < -8388608 ? -8388608 : value;
        }
    }
    (void)fm1_usb_audio_write(output, FM1_BLOCK_FRAMES);
}
