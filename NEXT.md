# Where things stand (v0.9.1, Dec 5)

Tested in the web simulator only. Not flashed.

Standing rules: all sounds soft (no sharp frequencies); nothing plays until Play is pressed; natural per-note variation; slow tempos; all features must work on the real device (no simulator-only features: anything that cannot run on the FM-1 itself is not added); keep the repo private for now.

Done in v0.9: 16 scenes in journey order (Granada to Gobi), 8 tracks per scene (1 sampler + 7 FM), demo notes only in TANGIER (scene 2), instrument levels 96, 128 factory voices (42 hand-built + 86 from the DX7 collection or fitted from recordings), unique 8-character voice names, loudness matched. Voice tools are in tools/voice_fit.

Done in v0.9.1: SDK manifest passes again (project-owned web files moved from sdk/ to web/ui/; vendor files unchanged); soft filter now runs on the device as a gentle wandering low-pass on the summed instrument output in app/audio_output.c (the prebuilt engine allows no per-track filter, so the simulator now uses the same master filter); boot loads TANGIER without playing; README refreshed.

Done since: simulator-only fine knob mode removed; the firmware embeds the Silk Road percussion bank (app/silk_bank.inc, 96.5 KB, made by tools/silk_bank) and writes it to the Sampler bank on the first start after install (marker in the tuning sector tail), later only if the bank is empty or damaged (simulator uses the same bytes); web install shows a CAUTION that the device is overwritten; every start reloads TANGIER silently; CREDITS.md stale shortlist removed.

Done (Dec 10): sequencer page 9/9 SILK ROAD in app/silk.c: per-step quarter tone (step bit 13, scenes set neutral 3rds/7ths as the alt table), maqam composer, Living Sounds (pitch bend + CC11 via fm1_midi_post, max 4 posts per 20 ms), breath CC2 → expression, aftertouch → vibrato, day/night sky + darker filter. Not done: tempo slowing at night; living level not saved.

Done (Dec 10): programs 43-128 replaced with our own voices (tools/voice_fit/own_voices.py, level_own.py, write_own.py); fitted oud, setar, kanun, kamancheh, ney in the slots their scenes used; no DX7-collection patches remain; all measured gentle (no energy above 5 kHz) and within 3 dB of the hand-built loudness. Not yet listened to by a person.

Done (Dec 10): main-page K2 is now a live master TONE (app/audio_output.c, silk_tone); source type stays on its own control. Voice audition page re-rendered with all 128 own voices (tools/voice_fit/audition.mjs).

Done (Dec 10): undo history (hold SAVE + turn; app/silk.c, 5 project snapshots, about 20 KB RAM; snapshot after 600 ms without edits, not while recording; new scene or slot starts fresh). SAVE now acts on release (tap = save page, or take undo within 8 s). Scene order fixed: Istanbul before Cairo; web map route and click targets now follow the scene order. banks/ removed (old DX7-collection picks).

Done (Dec 11): 24 instrument voices refitted to sound real (tools/voice_fit/fit_real.py; weakest: ney, handpan). Every stop has its own 4-bar patterns on all 8 parts (app/presets.c write_part: seeded per stop and track; leads take turns, arps rest in different bars). HOME + REC: clear part (REC) or all parts (SAVE). VIBE FM port in vibe/. Natural octaves: 33 voices refitted at their home octave; parts follow the voice transpose (byte 117). UNVERIFIED: that the device's closed FM engine honours byte 117 like the simulator does - check on the unit. Tubular bells came out ~11 dB quiet.

Blind spots (simulator cannot show): image size (now +96.5 KB for the built-in bank), RAM and audio-interrupt CPU time are only checked by the Windows build or real hardware; panel/LCD/USB/Bluetooth drivers (app/board) are never run in the simulator; MIDI queue load from Living Sounds, the 20 KB undo history, a brief audio pause per history snapshot (capture holds the engine gate) and audio-interrupt cost of the filter on real hardware.

Still to do:
- Dancing camels/people while playing (idle art in app/screen.c)
- Random filter on percussion (baked pre-filtered variants per sample, random pick per hit)
- One-page cheat sheet PDF; find how rests are entered and how to browse presets on the sequencer page
- Rename hand-built voices that carry instrument names, if wanted
- Listen through programs 43-128 and redo any that sound wrong; santur still unfitted (no recordings)
- Real flash: Windows toolchain, back up the unit first, find the recovery procedure for sdk/firmware/FM-1_015.fwsc
- Before going public: real-device test, final credits, re-read THIRD_PARTY licences and the sample-pack licences
