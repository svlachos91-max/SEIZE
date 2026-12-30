#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# docs/midi/voicewasm.js from tools/voice_wasm.c (needs emcc)
cd "$(dirname "$0")/.."
emcc -O2 --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -Itools -Iapp -Ibase/include tools/voice_wasm.c app/voice.c app/vocoder.c -o tests/out/voice.wasm || exit 1
{ echo "// made by tools/make_wasm.sh from app/vocoder.c and app/voice.c"; printf 'const VOICE_WASM = "'; base64 -w0 tests/out/voice.wasm; echo '";'; echo 'export { VOICE_WASM };'; } > docs/midi/voicewasm.js
wc -c docs/midi/voicewasm.js
emcc -O2 --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sINITIAL_MEMORY=8388608 -w -Itools tools/state_wasm.c $(ls tools/lzfse/*.c) -o tests/out/state.wasm || exit 1
{ echo "// made by tools/make_wasm.sh from tools/state_wasm.c and tools/lzfse (Copyright (c) 2015-2016, Apple Inc., BSD-3-Clause)"; printf 'const STATE_WASM = "'; base64 -w0 tests/out/state.wasm; echo '";'; echo 'export { STATE_WASM };'; } > docs/midi/statewasm.js
wc -c docs/midi/statewasm.js
