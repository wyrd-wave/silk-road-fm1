# SILK ROAD for VIBE FM

A port of the Silk Road FM-1 firmware to the VIBE FM SDK (thefirmwarehub.com).
The FM-1 firmware is the original; this folder only adds a VIBE front end and is not used by the FM-1 build.

- `silk-road/main.c` – the VIBE side: control queue, 44.1 kHz render resampled to the host rate, drawing, storage.
- `silk-road/heap.c` – malloc/free (the SDK has no heap).
- The instrument itself is the same code as the browser preview: `app/` (without `app/board`), `web/engine`,
  `web/synth`, `third_party/synth`.

What the VIBE adds: the 16 pads are the 16 journey stops (lit: here saffron, travelled turquoise), the journey map
on the 480 x 320 screen (tap a stop to travel), four knobs at once, FOCUS (hold ENTER, then DATA reaches every control).

Build (needs WASI SDK 27 and a checkout of the VIBE FM SDK):

    sh vibe/build.sh <wasi-sdk dir> <vibe-fm-sdk dir>
    node <vibe-fm-sdk dir>/tools/vibe-check.mjs build/vibe/silk-road.wasm --manifest vibe/silk-road/firmware.json

Output: `build/vibe/silk-road.wasm` and `silk-road.zip` (drop the zip onto the VIBE FM plugin window).

Credits: built on M-VAVE's fm1_open (GPL-3.0 with the FM1 SDK linking exception) and the VIBE FM SDK
(Apache-2.0, Sven Trogus). Licence of this port: GPL-3.0-only, as the rest of this repository.
