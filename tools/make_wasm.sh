#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# docs/midi/voicewasm.js from tools/voice_wasm.c (needs emcc)
cd "$(dirname "$0")/.."
emcc -O2 --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -Itools -Iapp -Ibase/include tools/voice_wasm.c app/voice.c app/vocoder.c -o tests/out/voice.wasm || exit 1
{ echo "// made by tools/make_wasm.sh from app/vocoder.c and app/voice.c"; printf 'const VOICE_WASM = "'; base64 -w0 tests/out/voice.wasm; echo '";'; echo 'export { VOICE_WASM };'; } > docs/midi/voicewasm.js
wc -c docs/midi/voicewasm.js
