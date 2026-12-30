#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A MIDI file's tempo map as "second tick" lines for tests/voice_tool.c: voice_map.py FILE.mid LAG > MAP
LAG: how much later than the MIDI file the recording is, in seconds (Suno's stems: a constant 0.2 or so)"""
import sys
import mido
m, lag = mido.MidiFile(sys.argv[1]), float(sys.argv[2])
s = k = 0.0
tp, last = 500000, -1
for x in mido.merge_tracks(m.tracks):
    s += mido.tick2second(x.time, m.ticks_per_beat, tp)
    k += x.time
    if x.type == "set_tempo":
        tp = x.tempo
        if k > last:
            print(f"{s + lag:.6f} {k * 192 / m.ticks_per_beat:.3f}")
            last = k
print(f"{s + lag + 10:.6f} {(k + mido.second2tick(10, m.ticks_per_beat, tp)) * 192 / m.ticks_per_beat:.3f}")
