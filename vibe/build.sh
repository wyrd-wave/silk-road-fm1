#!/bin/sh
# Builds SILK ROAD for VIBE FM: build/vibe/silk-road.wasm (+ .json, .png, .zip).
#   sh vibe/build.sh <wasi-sdk dir> <vibe-fm-sdk dir>
# The same instrument sources as the browser preview (app/ without app/board, web/engine, web/synth,
# third_party/synth), compiled for wasm32 with atomics and shared memory as the VIBE FM SDK requires.
# The FM-1 firmware build does not use anything in vibe/.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
WASI=$(cd "${1:?usage: sh vibe/build.sh <wasi-sdk dir> <vibe-fm-sdk dir>}" && pwd)
SDK=$(cd "${2:?usage: sh vibe/build.sh <wasi-sdk dir> <vibe-fm-sdk dir>}" && pwd)
ID=silk-road; OUT="$ROOT/build/vibe"; OBJ="$OUT/obj"
rm -rf "$OBJ"; mkdir -p "$OBJ"
CC="$WASI/bin/clang --target=wasm32-wasip1-threads --sysroot=$WASI/share/wasi-sysroot -matomics -mbulk-memory -O2"
APP="-std=c11 -fwrapv -fno-fast-math -ffp-contract=off -DFM1_HOST_TEST -DFM1_OPEN_WEB -Wall -Wextra -Werror \
 -Wno-unused-function -Wno-array-parameter"
INC="-I$ROOT/web/engine -I$ROOT/web/synth -I$ROOT/third_party/synth -I$ROOT/sdk/include -I$ROOT/app/synth -I$ROOT/app"
cd "$ROOT"
for f in $(find app web/engine web/synth third_party/synth -name '*.c' ! -path 'app/board/*' | sort); do
  $CC $APP $INC -c "$f" -o "$OBJ/$(echo "$f" | tr / _).o"
done
for f in vibe/$ID/*.c; do
  $CC -std=c11 -Wall -Wextra -Werror $INC -I"$SDK/sdk/include" -c "$f" -o "$OBJ/$(echo "$f" | tr / _).o"
done
for f in "$SDK/sdk/src/vibe_sdk.c" "$SDK/sdk/src/vibe_font.c"; do
  $CC -ffast-math -fno-builtin-memset -I"$SDK/sdk/include" -I"$SDK/sdk/src" -c "$f" -o "$OBJ/sdk_$(basename "$f" .c).o"
done
# libm only (sin, cos, exp, pow, fmod, fmin); malloc comes from vibe/silk-road/heap.c
"$WASI/bin/wasm-ld" --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 --strip-all \
  -o "$OUT/$ID.wasm" "$OBJ"/*.o "$WASI/share/wasi-sysroot/lib/wasm32-wasip1-threads/libc.a"
cp "vibe/$ID/firmware.json" "$OUT/$ID.json"
[ -f "vibe/$ID/icon.png" ] && cp "vibe/$ID/icon.png" "$OUT/$ID.png"
(cd "$OUT" && rm -f "$ID.zip" && python3 -c "
import zipfile, sys, os
z = zipfile.ZipFile('$ID.zip', 'w', zipfile.ZIP_DEFLATED)
for f in ('$ID.wasm', '$ID.json', '$ID.png'):
    if os.path.exists(f): z.write(f)
")
echo "built $OUT/$ID.wasm ($(( $(wc -c < "$OUT/$ID.wasm") / 1024 )) KB) and $ID.zip"
