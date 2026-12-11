# Silk Road: FM-1 firmware

Mediterranean-to-Siberian caravan groovebox firmware for the M-VAVE FM-1. Soft timbres, slow tempos, natural variation on every note.

- 16 Silk Road scenes in journey order, Granada to the Gobi, each with its own instruments, scale, tuning and tempo
- 8 tracks per scene: 1 sampler + 7 FM
- Scale-locked keys; quarter-tone Rast and Bayati plus Hijaz, Kurd and others; no menu diving
- 128 factory FM voices, all our own (hand-built, plus voices fitted to oud, setar, kanun, kamancheh, ney, duduk and bansuri recordings, plus own variants), unique 8-character names, loudness-matched
- Scene 2 (TANGIER) is the demo with notes and loads at startup; the other scenes are empty and ready to play
- Nothing plays until you press PLAY
- Built-in Silk Road percussion bank: on the first start after installing Silk Road, the firmware writes it to the Sampler bank (about a second) and records that in Flash. Samples you load later stay; only an empty or damaged bank is refilled
- Soft filter: a gentle, slowly wandering low-pass on the instrument output (device and simulator)
- After a take, press SAVE within 8 seconds to undo it
- Sequencer page 9/9 SILK ROAD: K1 quarter-tone per step (neutral third/seventh), K2 maqam composer (turn for a new 4-bar phrase in the scene's scale; SAVE within 8 s undoes), K3 composer density, K4 Living Sounds (slow per-note pitch drift and dynamics on FM tracks; 0 = off, resets to 3 at start)
- Direct performance: REC tap records at once (count-in optional), SAVE within 8 s undoes a take, hold SAVE and turn any knob to step back (left) or forward (right) through the last 4 changes, hold GLO + keys 1-8 mutes / 9-16 solos, HOME + REC then REC clears the selected part or SAVE clears all parts (SAVE + turn undoes), main-page K2 TONE darkens the whole mix live (0-10, never brighter; resets at start)
- Breath (CC2) and pressure (aftertouch) from an external MIDI controller: breath shapes loudness, pressure adds gentle vibrato
- Day and night: every 15 minutes of play the sky moves dawn → day → dusk → night, and the soft filter darkens at night
- Idle camel-caravan screensaver

## Status
Work in progress. Tested in the web simulator only; not yet flashed to a real unit. Back up your FM-1 before flashing anything. See `NEXT.md`.

## Building
- Web preview (Linux): `python3 scripts/build_preview.py . <wasi-sdk-27 dir>` → `build/preview/index.html`
- Device (Windows): `build.bat`, with JieLi toolchain 2.5.3 (see `README.upstream.md`). The build verifies the SDK and toolchain against `sdk/manifest.json`.
- Project-owned web workbench files live in `web/ui/`; `sdk/` holds only the unmodified vendor SDK.
- VIBE FM port (contest build, optional): `sh vibe/build.sh <wasi-sdk dir> <vibe-fm-sdk dir>`; see `vibe/README.md`. The FM-1 build does not use it.
- Voice-fitting tools: `tools/voice_fit`

## License
Based on M-VAVE's open FM-1 sources (`README.upstream.md`). GNU GPL v3; see `LICENSE.md` and `THIRD_PARTY.md`. Sound credits: `CREDITS.md`.
