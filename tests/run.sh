#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Every test that needs no FM-1: the song, the sounds, the MIDI files, the whole app in the simulator.
set -e
cd "$(dirname "$0")/.."
mkdir -p tests/out
C="gcc -std=gnu99 -O2 -DPLAT_HOST -Iapp -Ibase/include"
$C app/song.c tests/test_song.c -o tests/out/song && tests/out/song
$C app/synth.c app/song.c tests/inst.c -lm -o tests/out/inst && tests/out/inst
node tests/midi_test.mjs
./build.sh --host > tests/out/build.log 2>&1 || { tail -20 tests/out/build.log; exit 1; }
for t in tests/sim_a.txt tests/sim_b.txt tests/sim_c.txt tests/out/sysex.txt; do echo "$t"; ./app/build/host/seize_host "$t" tests/out | grep -E "FAIL|host:"; ./app/build/host/seize_host "$t" tests/out > /dev/null; done
echo "=== ALL TESTS OK ==="
