/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Silk Road performance features. Everything here runs in the control task on
 * the FM-1 and uses only public engine calls:
 * - Maqam composer: writes a new phrase in the scene's scale into a track.
 * - Quarter-tone steps: marks a step to use the scene's alternate tuning.
 * - Living sounds: slow, tiny pitch drift and per-note loudness variation
 *   (MIDI pitch bend and expression posted to the track, never saved).
 * - Breath and pressure: breath (CC2) shapes loudness, pressure (channel or
 *   key aftertouch) adds a gentle vibrato. */
#include "silk.h"
#include "instrument.h"
#include <string.h>

static uint32_t rng = 0x9e3779b9U;
static unsigned rand_below(unsigned n)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return n ? rng % n : 0;
}

/* ---- Quarter-tone steps --------------------------------------------------- */
int silk_step_alt(unsigned track, unsigned step)
{
    if (track >= GROOVE_TRACKS || step >= GROOVE_STEPS || groove_pad_count(track)) return -1;
    struct groove_step cell;
    groove_sequence_read(track, step, &cell, 1);
    return cell.velocity ? (cell.drums & GROOVE_STEP_ALT) != 0 : -1;
}
int silk_step_alt_set(unsigned track, unsigned step, unsigned on)
{
    if (track >= GROOVE_TRACKS || step >= GROOVE_STEPS || groove_pad_count(track)) return -1;
    if (groove_track_role(track) != GROOVE_TRACK_NORMAL) return -1;
    struct groove_step cell;
    groove_sequence_read(track, step, &cell, 1);
    if (!cell.velocity) return -1;
    uint16_t drums = (uint16_t)(on ? cell.drums | GROOVE_STEP_ALT : cell.drums & ~GROOVE_STEP_ALT);
    if (drums == cell.drums) return 0;
    cell.drums = drums;
    groove_sequence_replace(track, step, &cell, 1);
    return 0;
}

/* ---- Maqam composer ------------------------------------------------------- */
/* Melodic cells: bits 5..8 gate (15 = full step), 9..11 probability. */
enum { GATE_FULL = 15U << 5, PROB_SIX_EIGHTHS = 6U << 9 };
static int degree_note(int base, const uint8_t *steps, unsigned len, int degree)
{
    int octave = degree >= 0 ? degree / (int)len : -((-degree + (int)len - 1) / (int)len);
    int index = degree - octave * (int)len;
    int note = base + octave * 12 + steps[index];
    return note < 24 ? 24 : note > 108 ? 108 : note;
}
int silk_compose(unsigned track, unsigned density, uint32_t seed)
{
    static const uint8_t minor[7] = {0, 2, 3, 5, 7, 8, 10};
    if (track >= GROOVE_TRACKS || groove_pad_count(track)) return -1;
    if (groove_track_role(track) != GROOVE_TRACK_NORMAL) return -1;
    unsigned root = 57, len = 0;
    const uint8_t *steps = NULL;
    len = groove_scene_scale(&root, &steps);
    unsigned scene = len != 0;
    if (!len) { len = 7; steps = minor; root = 57; }
    if (density < 1) density = 1;
    if (density > 8) density = 8;
    rng = seed ? seed : 0x6d2b79f5U;
    for (unsigned i = 0; i < 4; ++i) (void)rand_below(2);

    unsigned length = groove_sequence_length(track);
    if (length < 16 || length > GROOVE_STEPS) length = 16;
    struct groove_step cells[GROOVE_STEPS];
    groove_sequence_read(track, 0, cells, length);

    /* Keep the track's register: centre on its existing notes, else A3-G#4. */
    unsigned sum = 0, count = 0;
    for (unsigned i = 0; i < length; ++i) if (cells[i].velocity) { sum += cells[i].note; ++count; }
    int centre = count ? (int)(sum / count) : 62;
    int base = (int)(root % 12U) + 12 * ((centre - (int)(root % 12U) + 3) / 12);
    if (base > centre + 6) base -= 12;

    /* Rhythm: bar 1 is new, bar 2 answers it, bars 3-4 vary 1-2. */
    uint8_t rhythm[16], contour[16];
    int degree = rand_below(3) == 0 ? 4 : 0;
    for (unsigned i = 0; i < 16; ++i) {
        unsigned chance = 12 + density * 9 + (i % 4 == 0 ? 25 : i % 2 == 0 ? 10 : 0);
        rhythm[i] = i == 0 || rand_below(100) < chance;
        contour[i] = (uint8_t)(degree + 8);           /* phrase opens on tonic or fifth */
        static const int8_t moves[10] = {0, 1, -1, 1, -1, 2, -2, 1, -1, 3};
        degree += moves[rand_below(10)];
        if (degree < -2) degree = -2 + (int)rand_below(2);
        if (degree > (int)len + 2) degree = (int)len - (int)rand_below(3);
    }
    memset(cells, 0, length * sizeof cells[0]);
    for (unsigned i = 0; i < length; ++i) {
        unsigned bar = i / 16U, at = i % 16U;
        unsigned on = rhythm[at];
        if (bar & 1U) on = rhythm[(at + 8U) % 16U] || (at % 4 == 0 && rand_below(3) == 0);
        if (bar >= 2 && rand_below(6) == 0) on = !on && at % 2 == 0;
        if (!on) continue;
        int d = (int)contour[at] - 8;
        if (bar & 1U) d += (int)rand_below(3) - 1;
        if (bar >= 2 && rand_below(4) == 0) d += rand_below(2) ? 2 : -2;
        /* Phrase endings come home: tonic, or the fifth at a half cadence. */
        if (at >= 14 && rand_below(3) != 0) d = (bar & 1U) ? 0 : (len == 5 ? 3 : 4);
        if (i == length - 1 || i == length - 2) d = 0;
        int note = degree_note(base, steps, len, d);
        unsigned velocity = at % 4 == 0 ? 92 + rand_below(14) : at % 2 == 0 ? 78 + rand_below(12) : 62 + rand_below(14);
        uint16_t bits = 0;
        unsigned next_free = i + 1 < length && !rhythm[(at + 1) % 16U];
        if (next_free) bits |= GATE_FULL;                 /* let notes ring into rests */
        if (at % 2 == 1 && rand_below(5) == 0) bits |= PROB_SIX_EIGHTHS; /* breathing ornaments */
        /* Descending thirds and sevenths may take the quarter-tone colour. */
        unsigned interval = steps[((d % (int)len) + (int)len) % (int)len] % 12U;
        if (scene && (interval == 3 || interval == 4 || interval == 10 || interval == 11) && rand_below(3) == 0)
            bits |= GROOVE_STEP_ALT;
        cells[i].note = (uint8_t)note;
        cells[i].velocity = (uint8_t)velocity;
        cells[i].drums = bits;
    }
    groove_edit_checkpoint(0x80000U + track);
    groove_sequence_replace(track, 0, cells, length);
    return 0;
}

/* ---- Living sounds, breath and pressure ----------------------------------- */
static unsigned living_level = 3;               /* 0 off .. 8 */
static volatile uint8_t pressure[16], breath_seen[16];
static volatile uint32_t external_bend[16];     /* time of last outside pitch bend */
static struct { int16_t bend, target, sent; uint8_t step, expression; uint8_t active; } life[GROOVE_TRACKS];
static uint32_t last_tick, tick_count;
static uint16_t vibrato_phase[GROOVE_TRACKS];

unsigned silk_living(void) { return living_level; }
void silk_living_set(unsigned level) { living_level = level > 8 ? 8 : level; }

/* Routing task: note breath and pressure; returns 1 if the message was
 * consumed (replaced by what the instrument understands). */
int silk_midi_in(const uint8_t *m, size_t n, uint32_t now)
{
    unsigned type = m[0] & 0xf0U, ch = m[0] & 15U;
    if (type == 0xd0 && n == 2) { pressure[ch] = m[1]; return 1; }
    if (type == 0xa0 && n == 3) { pressure[ch] = m[2]; return 1; }
    if (type == 0xe0) external_bend[ch] = now | 1U;
    if (type == 0xb0 && n == 3 && m[1] == 2) {
        /* Breath: a wind player's air becomes the track's expression. */
        uint8_t e[3] = {(uint8_t)(0xb0 | ch), 11, m[2]};
        breath_seen[ch] = 1;
        (void)fm1_midi_post(e, 3);
        return 1;
    }
    return 0;
}
static int post3(uint8_t a, uint8_t b, uint8_t c)
{
    uint8_t m[3] = {a, b, c};
    return fm1_midi_post(m, 3);
}
/* Control task, every iteration. A few messages per tick keep the engine's
 * MIDI queue far from full (overflow would reset it). */
void silk_living_poll(uint32_t now)
{
    if ((uint32_t)(now - last_tick) < 20U) return;
    last_tick = now; ++tick_count;
    unsigned budget = 4;
    /* 1 cent is about 6.8 pitch-bend units with the engine's 12-semitone range. */
    int span = (int)living_level * 14;           /* level 8: about +/-16 cents peak drift */
    for (unsigned t = 0; t < GROOVE_TRACKS && budget; ++t) {
        if (groove_source_type(t) != GROOVE_DX7 || groove_track_role(t) == GROOVE_TRACK_OFF) {
            life[t].active = 0; continue;
        }
        unsigned ch = groove_midi_input_channel(t) & 15U;
        unsigned pressed = pressure[ch];
        uint32_t outside = external_bend[ch];
        if (outside && (uint32_t)(now - outside) < 3000U) { life[t].active = 0; continue; }
        struct groove_view v = {0};
        groove_get_view(t, 0, &v);
        if (!v.playing && !pressed && !life[t].active) continue;
        life[t].active = 1;
        if (!v.playing && !pressed) life[t].target = 0;   /* settle back to true pitch */
        /* New note step: a fresh loudness and a new drift target. */
        if (v.playing && v.play_step != life[t].step) {
            life[t].step = v.play_step;
            struct groove_view s = {0};
            groove_get_view(t, v.play_step, &s);
            if (s.step.velocity && living_level && !breath_seen[ch]) {
                uint8_t e = (uint8_t)(127U - rand_below(living_level * 3U + 1U));
                if (e != life[t].expression && !post3((uint8_t)(0xb0 | ch), 11, e)) { life[t].expression = e; --budget; }
                life[t].target = (int16_t)(span ? (int)rand_below((unsigned)span * 2U + 1U) - span : 0);
            }
        }
        /* Glide slowly toward the target: 2 units (0.3 cent) per update. */
        if (life[t].bend < life[t].target) life[t].bend = (int16_t)(life[t].bend + 2 > life[t].target ? life[t].target : life[t].bend + 2);
        else if (life[t].bend > life[t].target) life[t].bend = (int16_t)(life[t].bend - 2 < life[t].target ? life[t].target : life[t].bend - 2);
        int bend = life[t].bend;
        unsigned due = (tick_count % 5U) == (t % 5U);   /* drift: every 100 ms */
        if (pressed) {
            /* Pressure vibrato: 5.5 Hz, up to about +/-25 cents. */
            vibrato_phase[t] = (uint16_t)(vibrato_phase[t] + 7209U);  /* 65536 * 5.5 Hz * 20 ms */
            int x = (int16_t)vibrato_phase[t];                         /* -32768..32767 sawtooth */
            int tri = (x < 0 ? -x : x) * 2 - 32768;                    /* triangle */
            bend += (int)((int64_t)tri * (int)pressed * 170 / (32768 * 127));
            due = 1;
        }
        if (!due || bend == life[t].sent) continue;
        int value = 8192 + bend;
        if (value < 0) value = 0;
        if (value > 16383) value = 16383;
        if (!post3((uint8_t)(0xe0 | ch), (uint8_t)(value & 127), (uint8_t)(value >> 7))) {
            life[t].sent = (int16_t)bend; --budget;
        }
        if (!v.playing && !pressed && !life[t].bend && !life[t].target) life[t].active = 0;
    }
}
/* ---- Day and night --------------------------------------------------------
 * Each stop starts at its own time of day (dawn, day, dusk, night). While the
 * caravan plays, the day moves on one quarter every 15 minutes. The screensaver
 * sky follows it, and the soft filter closes gently towards night. */
enum { QUARTER_MS = 15U * 60U * 1000U };
static uint32_t played_ms, day_last;
static unsigned day_base;
volatile uint8_t silk_darkness;                 /* read by the audio output */
volatile uint8_t silk_tone = SILK_TONE_MAX;     /* read by the audio output */
void silk_day_poll(unsigned base, unsigned playing, uint32_t now)
{
    if (base != day_base) { day_base = base & 3U; played_ms = 0; }
    uint32_t step = now - day_last; day_last = now;
    if (playing && step < 1000U) played_ms += step;
    if (played_ms >= 4U * QUARTER_MS) played_ms -= 4U * QUARTER_MS;
    /* Darkness by quarter: dawn 100, day 0, dusk 100, night 255; linear between. */
    static const uint8_t dark[5] = {100, 0, 100, 255, 100};
    unsigned q = (day_base + played_ms / QUARTER_MS) & 3U;
    unsigned f = (unsigned)((uint64_t)(played_ms % QUARTER_MS) * 256U / QUARTER_MS);
    silk_darkness = (uint8_t)((dark[q] * (256U - f) + dark[q + 1] * f) >> 8);
}
unsigned silk_day_quarter(void) { return (day_base + played_ms / QUARTER_MS) & 3U; }
void silk_living_reset(void)
{
    memset(life, 0, sizeof life);
    memset((void *)pressure, 0, sizeof pressure);
    memset((void *)breath_seen, 0, sizeof breath_seen);
}

/* ---- Undo history: hold SAVE and turn a knob. Five whole-project snapshots
 * (about 20 KB RAM) give four undo steps. A snapshot is taken once edits have
 * been quiet for 600 ms and no take is recording; loading another scene or
 * slot starts a fresh history. Control task only. */
enum { HIST_SLOTS = 5, HIST_SETTLE_MS = 600 };
static struct groove_project hist[HIST_SLOTS];
static unsigned h_base, h_count, h_pos, h_scene = ~0U, h_slot = ~0U, h_pending;
static uint32_t h_rev, h_seen_rev, h_since;
static struct groove_project *h_at(unsigned i) { return &hist[(h_base + i) % HIST_SLOTS]; }
void silk_history_poll(unsigned recording, uint32_t now)
{
    uint32_t rev = groove_edit_revision();
    unsigned scene = groove_scene_index(), slot = groove_project_slot();
    if (scene != h_scene || slot != h_slot) { h_scene = scene; h_slot = slot; h_count = 0; }
    if (!h_count) {
        if (!groove_project_capture(&hist[h_base])) { h_count = 1; h_pos = 0; h_rev = h_seen_rev = rev; h_pending = 0; }
        return;
    }
    if (rev == h_rev) { h_pending = 0; return; }
    if (!h_pending || rev != h_seen_rev) { h_pending = 1; h_seen_rev = rev; h_since = now; return; }
    if (recording || now - h_since < HIST_SETTLE_MS) return;
    h_count = h_pos + 1;                       /* a new edit drops the redo steps */
    if (h_count == HIST_SLOTS) { h_base = (h_base + 1) % HIST_SLOTS; --h_count; --h_pos; }
    if (groove_project_capture(h_at(h_count))) return;
    h_pos = h_count++; h_rev = rev; h_pending = 0;
}
int silk_history_step(int delta)
{
    if (h_count < 2) return -1;
    int target = (int)h_pos + delta;
    if (target < 0) target = 0;
    if (target > (int)h_count - 1) target = (int)h_count - 1;
    if ((unsigned)target == h_pos) return 1;
    int r = groove_project_apply(h_at((unsigned)target));
    if (r) return r;
    h_pos = (unsigned)target; h_rev = h_seen_rev = groove_edit_revision(); h_pending = 0;
    return 0;
}
unsigned silk_history_back(void) { return h_count ? h_count - 1 - h_pos : 0; }
unsigned silk_history_depth(void) { return h_count ? h_count - 1 : 0; }
