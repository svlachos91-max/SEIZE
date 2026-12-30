#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Every test that needs no FM-1: the song, the sounds, the MIDI files, the whole app in the simulator.
set -e
cd "$(dirname "$0")/.."
mkdir -p tests/out
C="gcc -std=gnu99 -O2 -DPLAT_HOST -Iapp -Ibase/include"
$C app/song.c app/synth.c tests/test_song.c -lm -o tests/out/song && tests/out/song
$C app/voice.c app/vocoder.c tests/test_voice.c -lm -o tests/out/voice && tests/out/voice
$C app/synth.c app/song.c tests/inst.c -lm -o tests/out/inst && tests/out/inst
node tests/midi_test.mjs
python3 tests/gen.py
./build.sh --host > tests/out/build.log 2>&1 || { tail -20 tests/out/build.log; exit 1; }
for t in tests/sim_a.txt tests/sim_b.txt tests/sim_c.txt tests/sim_d.txt tests/sim_e.txt tests/sim_f.txt tests/sim_g.txt tests/out/sysex.txt tests/out/monkey.txt; do echo "$t"; ./app/build/host/seize_host "$t" tests/out | grep -E "FAIL|host:"; ./app/build/host/seize_host "$t" tests/out > /dev/null; done
echo "=== ALL TESTS OK ==="
