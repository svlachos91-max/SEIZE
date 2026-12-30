#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Keep what is sung of a long vocal and drop its echoes, so that it fits a voice track (4500 moments, 64 pieces):
voice_gate.py IN.raw OUT.raw SECONDS PIECES [LEAD.mid LAG]   (mono 16-bit 44100 Hz; LEAD: only where this part sings)"""
import sys
import numpy as np
from scipy.ndimage import maximum_filter1d, uniform_filter1d
a = np.fromfile(sys.argv[1], "<i2").astype(np.float32)
h, want, pieces = 441, float(sys.argv[3]) * 100, int(sys.argv[4])
n = len(a) // h
db = 20 * np.log10(np.sqrt((a[:n * h].reshape(n, h) ** 2).mean(1)) / 32768 + 1e-6)
lead = np.ones(n, bool)
if len(sys.argv) > 5:
    import mido
    lead[:] = False
    t, on, lag = 0.0, {}, float(sys.argv[6])
    for x in mido.MidiFile(sys.argv[5]):
        t += x.time
        if x.type == "note_on" and x.velocity:
            on[x.note] = t
        elif x.type in ("note_on", "note_off") and x.note in on:
            lead[int((on.pop(x.note) + lag - .1) * 100):int((t + lag + .1) * 100)] = True


def runs(m):
    d = np.flatnonzero(np.diff(np.r_[0, m.astype(int), 0]))
    return [list(r) for r in d.reshape(-1, 2)]


def gate(th):
    r = runs(maximum_filter1d(((db > th) & lead).astype(int), 9) > 0)
    r = [x for x in r if x[1] - x[0] > 16]
    while len(r) > 1:                       # the shortest holes closed, until few enough pieces
        g = [r[i + 1][0] - r[i][1] for i in range(len(r) - 1)]
        i = int(np.argmin(g))
        if g[i] > 20 and len(r) <= pieces:
            break
        r[i][1] = r[i + 1][1]
        del r[i + 1]
    return r


th = -46.0
while sum(b - a for a, b in gate(th)) > want:
    th += .5
r = gate(th)
m = np.zeros(n)
for x, y in r:
    m[x:y] = 1
g = np.interp(np.arange(len(a)), np.arange(n) * h + h / 2, uniform_filter1d(m, 3))
(a * g).astype("<i2").tofile(sys.argv[2])
print(f"over {th:.1f} dB: {m.sum() / 100:.0f} s in {len(r)} pieces")
