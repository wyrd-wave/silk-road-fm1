/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef SILK_H
#define SILK_H
#include <stddef.h>
#include <stdint.h>
/* Quarter-tone steps: 1/0 for a note step, -1 for a rest or a drum track. */
int silk_step_alt(unsigned track, unsigned step);
int silk_step_alt_set(unsigned track, unsigned step, unsigned on);
/* Maqam composer: replaces the track's notes (undoable). density 1..8. */
int silk_compose(unsigned track, unsigned density, uint32_t seed);
/* Living sounds 0 (off) .. 8, breath and pressure. */
unsigned silk_living(void);
void silk_living_set(unsigned level);
int silk_midi_in(const uint8_t *message, size_t bytes, uint32_t now);
void silk_living_poll(uint32_t now);
void silk_living_reset(void);
/* Day and night: base is the stop's own time of day (0 dawn .. 3 night). */
void silk_day_poll(unsigned base, unsigned playing, uint32_t now);
unsigned silk_day_quarter(void);
/* Undo history (hold SAVE + turn). step: 0 moved, 1 at the end, <0 failed. */
void silk_history_poll(unsigned recording, uint32_t now);
int silk_history_step(int delta);
unsigned silk_history_back(void);   /* steps undone from the newest state */
unsigned silk_history_depth(void);  /* undo steps available in total */
extern volatile uint8_t silk_darkness;
/* Live TONE (overview K2): 0 darkest .. SILK_TONE_MAX unchanged. Not saved. */
enum { SILK_TONE_MAX = 10 };
extern volatile uint8_t silk_tone;
#endif
