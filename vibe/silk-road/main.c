/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/*
 * SILK ROAD for VIBE FM – the Silk Road FM-1 firmware, unchanged, on the VIBE FM SDK.
 *
 * The instrument (app/) runs on the open FM-1 platform layer of the web simulator (web/engine, web/synth),
 * exactly the code the browser preview runs. This file is only the VIBE side:
 *   audio flow:  drains the control queue into the FM-1 controls, renders 44.1 kHz blocks, resamples to the host rate
 *   event flow:  turns VIBE keys, pads, buttons and encoders into FM-1 controls (queued), saves the flash image
 *   draw flow:   the FM-1 screen on the left, the journey map on the right, soft-key captions below
 * What the VIBE adds (the FM-1 cannot): the 16 pads are the 16 journey stops, lit; the 480 x 320 map;
 * four knobs at once; DATA + ENTER reach every control (FOCUS); a tap on a stop travels there.
 * The FM-1 build is not touched by any of this.
 */
#include "vibe.h"
#include "vibe_gfx.h"
#include "instrument.h"
#include <string.h>

VIBE_PARALLEL_AUDIO

/* the simulator's platform layer (web/engine/Simulator.c) */
void sim_boot(unsigned clear);
void sim_control(unsigned kind, unsigned index, int value);
const float *sim_render(void);
const uint16_t *sim_pixels(void);
uint8_t *sim_flash(void);
uint32_t sim_flash_revision(void);
int sim_preset(unsigned slot);

enum { FM_OCT_DOWN, FM_OCT_UP, FM_FX, FM_SCL, FM_ENV, FM_LFO, FM_EDIT, FM_GLO, FM_HOME, FM_SAVE, FM_ARP, FM_SEQ,
       FM_PLAY, FM_REC };
enum { Q_BUTTON, Q_KEY, Q_ENCODER, Q_KNOB, Q_SCENE, Q_STOP, Q_STEP_SCENE };
enum { STOPS = 16, BLOCK = 128, QUEUE = 256 };
enum { PROJECTS = GROOVE_SAMPLE_OFFSET, FLASH = GROOVE_FLASH_BYTES };

static const char *const NAMES[STOPS] = {
    "GRANADA", "TANGIER", "MARRAKESH", "FEZ MEDINA", "ISTANBUL", "CAIRO NIGHT", "PETRA DAWN", "DAMASCUS",
    "ISFAHAN", "BUKHARA", "SAMARKAND", "KASHGAR", "ALTAI", "BAIKAL ICE", "DUNHUANG", "GOBI GALLOP"};
/* the map of the browser page (web/ui/Update.html.in), in journey order */
static const int16_t MAP[STOPS][2] = {
    {55, 45}, {35, 95}, {60, 170}, {110, 125}, {330, 90}, {330, 205}, {420, 215}, {450, 155},
    {560, 170}, {650, 125}, {700, 95}, {790, 125}, {800, 50}, {930, 30}, {880, 85}, {900, 150}};
enum { SAFFRON = 0xF2A93B, TURQUOISE = 0x3FD0C9, INK = 0x0E1420, PANEL = 0x18202E, DIM = 0x5A6478, TEXT = 0xE6EAF2 };

/* ---- shared between the flows: a single-producer / single-consumer queue and single-writer 32-bit values -------- */
typedef struct { uint8_t kind, index; int16_t value; } command;
static command queue[QUEUE];
static volatile uint32_t q_write, q_read;            /* q_write: event flow only; q_read: audio flow only */
static volatile uint32_t now_scene = 255, now_playing, now_flash;   /* written by the audio flow only */

static void push(unsigned kind, unsigned index, int value)
{
    uint32_t w = q_write;
    if (w - q_read >= QUEUE) return;                 /* full: drop (only on a flood) */
    queue[w % QUEUE] = (command){(uint8_t)kind, (uint8_t)index, (int16_t)value};
    VIBE_RELEASE();
    q_write = w + 1;
}

/* ---- the audio flow --------------------------------------------------------------------------------------------- */
static float host_rate = 44100.0f, step = 1.0f, pos;
static float window[2 * (BLOCK + 1)];                /* frame 0 = the previous block's last, 1..128 = this block */

static void apply(const command *c)
{
    switch (c->kind) {
    case Q_BUTTON: case Q_KEY: case Q_ENCODER: case Q_KNOB: sim_control(c->kind, c->index, c->value); break;
    case Q_SCENE: sim_preset(c->index); break;
    case Q_STOP: if (now_playing) { sim_control(0, FM_PLAY, 1); sim_control(0, FM_PLAY, 0); } break;
    case Q_STEP_SCENE: {
        int s = now_scene < STOPS ? (int)now_scene + c->value : 0;
        sim_preset((unsigned)(s < 0 ? STOPS - 1 : s >= STOPS ? 0 : s));
        break;
    }
    }
}
static void next_block(void)
{
    while (q_read != q_write) {
        VIBE_ACQUIRE();
        command c = queue[q_read % QUEUE];
        q_read = q_read + 1;
        apply(&c);
    }
    const float *out = sim_render();
    window[0] = window[2 * BLOCK]; window[1] = window[2 * BLOCK + 1];
    for (int i = 0; i < 2 * BLOCK; ++i) window[2 + i] = out[i];
    uint32_t playing = 0;
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_view v; groove_get_view(t, 0, &v);
        if (v.playing) playing |= 1u << t;
    }
    now_playing = playing; now_scene = groove_scene_index(); now_flash = sim_flash_revision();
}

void vibe_on_audio(const float *in, float *l, float *r, int frames)
{
    (void)in;
    for (int i = 0; i < frames; ++i) {
        while (pos >= BLOCK) { pos -= BLOCK; next_block(); }
        int k = (int)pos; float f = pos - (float)k;
        l[i] = window[2 * k] + (window[2 * k + 2] - window[2 * k]) * f;
        r[i] = window[2 * k + 1] + (window[2 * k + 3] - window[2 * k + 1]) * f;
        pos += step;
    }
}

/* ---- storage: the FM-1's flash as two files, written from the event / draw flow ---------------------------------- */
static uint8_t stage[FLASH], saved[FLASH];
static uint32_t saved_flash, seen_flash;
static uint64_t seen_at;

static int load(void)
{
    uint8_t *flash = sim_flash();
    if (vibe_store_read("projects.bin", flash, PROJECTS) != PROJECTS) return 0;
    if (vibe_store_read_at("bank.bin", 0, flash + PROJECTS, FLASH - PROJECTS) != FLASH - PROJECTS) {
        sim_boot(1);                                  /* the Silk Road bank, then the projects again */
        if (vibe_store_read("projects.bin", flash, PROJECTS) != PROJECTS) return 0;
    }
    return 1;
}
static void save(void)
{
    uint32_t before = now_flash;
    VIBE_ACQUIRE();
    memcpy(stage, sim_flash(), FLASH);
    VIBE_ACQUIRE();
    if (now_flash != before) return;                 /* written meanwhile: try again later */
    if (memcmp(stage, saved, PROJECTS) && !vibe_store_write("projects.bin", stage, PROJECTS))
        memcpy(saved, stage, PROJECTS);
    if (memcmp(stage + PROJECTS, saved + PROJECTS, FLASH - PROJECTS) &&
        !vibe_store_write("bank.bin", stage + PROJECTS, FLASH - PROJECTS))
        memcpy(saved + PROJECTS, stage + PROJECTS, FLASH - PROJECTS);
    if (!memcmp(stage, saved, FLASH)) saved_flash = before;
}

/* ---- init ------------------------------------------------------------------------------------------------------- */
static const char *const F_LABEL[6] = {"SCALE", "GLOBAL", "SAVE", "HOME", "< STOP", "STOP >"};
static const char *const K_LABEL[6] = {"SOUND", "ENV", "LFO", "ARP", "FX", "SEQ"};

void vibe_on_init(float sample_rate)
{
    host_rate = sample_rate > 8000.0f ? sample_rate : 44100.0f;
    step = 44100.0f / host_rate;
    pos = BLOCK;                                      /* render the first block at once */
    if (load()) sim_boot(0); else sim_boot(1);
    memcpy(saved, sim_flash(), FLASH);
    saved_flash = seen_flash = now_flash = sim_flash_revision();
    now_scene = groove_scene_index();
    vf_mode(VF_ON_HOLD);
    vf_clicks(1);
    for (int i = 0; i < 6; ++i) { vibe_label(VB_F1 + i, F_LABEL[i]); vibe_label(VB_K1 + i, K_LABEL[i]); }
    vibe_log("SILK ROAD started");
}

/* ---- events ----------------------------------------------------------------------------------------------------- */
static int help;
static float turn[VE_COUNT];
static const int8_t BUTTON[VB_COUNT] = {
    [VB_F1] = FM_SCL, [VB_F2] = FM_GLO, [VB_F3] = FM_SAVE, [VB_F4] = FM_HOME, [VB_F5] = -1, [VB_F6] = -1,
    [VB_SHIFT] = -1, [VB_OCT_DOWN] = FM_OCT_DOWN, [VB_OCT_UP] = FM_OCT_UP, [VB_ENTER] = FM_SAVE,
    [VB_K1] = FM_EDIT, [VB_K2] = FM_ENV, [VB_K3] = FM_LFO, [VB_K4] = FM_ARP, [VB_K5] = FM_FX, [VB_K6] = FM_SEQ,
    [VB_RETURN] = FM_HOME, [VB_HOME] = -1, [VB_LEFT] = -1, [VB_MENU] = FM_HOME, [VB_RIGHT] = -1,
    [VB_REC] = FM_REC, [VB_STOP] = -1, [VB_PLAY] = FM_PLAY, [VB_DATA_PUSH] = FM_SAVE};
static const uint8_t ENCODER[VE_COUNT] = {[VE_1] = 2, [VE_2] = 3, [VE_3] = 4, [VE_4] = 5, [VE_A] = 0, [VE_B] = 1,
                                           [VE_DATA] = 6};
static const char *const HELP[] = {
    "KEYS", "play the track", "PADS", "the 16 stops", "ENC 1-4", "FM-1 knobs K1-K4",
    "A / B", "track / page", "DATA", "presets", "K1-K6", "SOUND ENV LFO..",
    "F1 / F2", "scale / global", "F3, ENTER", "SAVE", "SAVE + turn", "undo / redo",
    "F4, RETURN", "FM-1 HOME", "F5 / F6", "prev / next stop", "PLAY  STOP", "transport",
    "REC", "record", "OCT - / +", "octave", "LEFT / RIGHT", "prev / next track",
    "TAP A STOP", "travel there", "HOLD ENTER", "FOCUS (DATA)"};

void vibe_on_event(const vibe_event *e)
{
    int id, r = vf_event(e, &id);
    if (r == VF_PRESS && id >= 0 && id < STOPS) { push(Q_SCENE, (unsigned)id, 0); return; }
    if (r != VF_NO) return;
    switch (e->type) {
    case VIBE_EV_KEY: {
        int k = e->id + 7;                            /* the FM-1's keys start on F: its C is key 7 */
        if (k >= 27) k -= 12;
        push(Q_KEY, (unsigned)k, e->down);
        break;
    }
    case VIBE_EV_PAD: if (e->down && e->id < STOPS) push(Q_SCENE, e->id, 0); break;
    case VIBE_EV_ENCODER:
        if (e->id < VE_COUNT) {
            turn[e->id] += e->value;
            int whole = (int)turn[e->id];
            if (whole) { turn[e->id] -= (float)whole; push(Q_ENCODER, ENCODER[e->id], whole < -127 ? -127 : whole > 127 ? 127 : whole); }
        }
        break;
    case VIBE_EV_BUTTON:
        if (e->id == VB_HOME) { if (e->down) help = !help; break; }
        if (help && (e->id == VB_RETURN || e->id == VB_MENU)) { if (e->down) help = 0; break; }
        if (e->id >= VB_COUNT) break;
        if (e->id == VB_STOP) { if (e->down) push(Q_STOP, 0, 0); break; }
        if (e->id == VB_F5 || e->id == VB_F6) { if (e->down) push(Q_STEP_SCENE, 0, e->id == VB_F5 ? -1 : 1); break; }
        if (e->id == VB_LEFT || e->id == VB_RIGHT) { if (e->down) push(Q_ENCODER, 0, e->id == VB_LEFT ? -1 : 1); break; }
        if (BUTTON[e->id] >= 0 && e->id != VB_SHIFT) push(Q_BUTTON, (unsigned)BUTTON[e->id], e->down);
        break;
    case VIBE_EV_SAVE: save(); break;
    default: break;
    }
}

/* ---- drawing ---------------------------------------------------------------------------------------------------- */
enum { SCREEN_X = 6, SCREEN_Y = 6, SCREEN = 270, MAP_X = 290, MAP_Y = 72, MAP_W = 182, MAP_H = 120 };
static uint32_t lit[STOPS];

static int map_x(int i) { return MAP_X + 6 + MAP[i][0] * (MAP_W - 12) / 940; }
static int map_y(int i) { return MAP_Y + 8 + (MAP[i][1] - 30) * (MAP_H - 16) / 185; }

static void draw_screen(uint16_t *fb)
{
    const uint16_t *px = sim_pixels();
    for (int y = 0; y < SCREEN; ++y) {
        const uint16_t *row = px + (y * 240 / SCREEN) * 240;
        uint16_t *dst = fb + (SCREEN_Y + y) * VIBE_SCREEN_W + SCREEN_X;
        for (int x = 0; x < SCREEN; ++x) dst[x] = row[x * 240 / SCREEN];
    }
}

void vibe_on_draw(uint16_t *fb)
{
    unsigned scene = now_scene, playing = now_playing;
    VIBE_ACQUIRE();
    /* save a moment after the flash settles (never from the audio flow) */
    uint32_t flash = now_flash;
    if (flash != seen_flash) { seen_flash = flash; seen_at = vibe_frames(); }
    else if (flash != saved_flash && vibe_frames() - seen_at > (uint64_t)(2.0f * host_rate)) save();

    for (int i = 0; i < STOPS; ++i) {               /* pads: here saffron, travelled turquoise, ahead dim */
        uint32_t want = scene < STOPS && (unsigned)i == scene ? 0x1000000u | SAFFRON
                        : scene < STOPS && (unsigned)i < scene ? 0x0800000u | TURQUOISE : 0x0400000u | TURQUOISE;
        if (want != lit[i]) {
            lit[i] = want;
            vibe_led_pad(i, want & 0xFFFFFF, (want >> 24) ? 1.0f : (want & 0x0800000u) ? 0.35f : 0.08f);
        }
    }

    vg_clear(INK);
    if (help) { vg_controls("SILK ROAD", HELP, sizeof HELP / sizeof HELP[0] / 2); return; }
    draw_screen(fb);
    vg_frame(SCREEN_X - 2, SCREEN_Y - 2, SCREEN + 4, SCREEN + 4, 1, PANEL);

    vg_text("SILK ROAD", MAP_X, 6, VG_BOLD, TURQUOISE, VG_LEFT);
    vg_text(playing ? "PLAYING" : "STOPPED", 474, 6, VG_SMALL, playing ? SAFFRON : DIM, VG_RIGHT);
    vg_text(scene < STOPS ? NAMES[scene] : "OWN PROJECT", MAP_X, 28, VG_BIG, TEXT, VG_LEFT);

    vg_round(MAP_X, MAP_Y, MAP_W, MAP_H, 6, PANEL);
    for (int i = 0; i + 1 < STOPS; ++i) {           /* the dotted road */
        float x0 = (float)map_x(i), y0 = (float)map_y(i), x1 = (float)map_x(i + 1), y1 = (float)map_y(i + 1);
        uint32_t c = scene < STOPS && (unsigned)i < scene ? TURQUOISE : DIM;
        for (int d = 0; d < 8; d += 2)
            vg_line(x0 + (x1 - x0) * d / 8.0f, y0 + (y1 - y0) * d / 8.0f,
                    x0 + (x1 - x0) * (d + 1) / 8.0f, y0 + (y1 - y0) * (d + 1) / 8.0f, 1.2f, c);
    }
    vf_begin();
    for (int i = 0; i < STOPS; ++i) {
        uint32_t c = scene < STOPS && (unsigned)i == scene ? SAFFRON : scene < STOPS && (unsigned)i < scene ? TURQUOISE : DIM;
        vg_circle((float)map_x(i), (float)map_y(i), (unsigned)i == scene ? 5.0f : 3.5f, c);
        vf_button(i, map_x(i) - 8, map_y(i) - 8, 16, 16);
    }

    vg_text("TRACKS", MAP_X, 204, VG_SMALL, DIM, VG_LEFT);
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t)
        vg_round(MAP_X + 52 + (int)t * 16, 207, 12, 12, 3, playing >> t & 1 ? SAFFRON : PANEL);
    vg_text("PADS = STOPS", MAP_X, 230, VG_SMALL, DIM, VG_LEFT);
    vg_text("HOME = CONTROLS", MAP_X, 248, VG_SMALL, DIM, VG_LEFT);

    for (int i = 0; i < 6; ++i) {                   /* the soft keys' captions */
        int x = 4 + i * 79;
        vg_round(x, 288, 75, 26, 4, PANEL);
        vg_text(F_LABEL[i], x + 37, 293, VG_BOLD, TEXT, VG_CENTER);
        vf_key(VB_F1 + i, x, 288, 75, 26);
    }
    vf_end(SAFFRON);
}
