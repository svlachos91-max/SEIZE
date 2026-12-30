#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The melody of DIR/vocals.mid held through every word of DIR/vocals.vce, into DIR/vocals-sung.mid: sung.py DIR BPM
Where the words go on without a note, the neighbouring one is held (the choir's, when the lead is a bar away)."""
import struct
import sys
import mido
import numpy as np
sys.path.insert(0, "tools")
import midi2song as M
D, bpm = sys.argv[1] + "/", float(sys.argv[2])
d = open(D + "vocals.vce", "rb").read()
S = [struct.unpack_from("<IHHHH", d, 16 + 12 * i) for i in range(struct.unpack_from("<H", d, 12)[0])]
notes = {f: sorted(M.notes(D + f)[0], key=lambda x: (x[0], -x[1])) for f in ("vocals.mid", "backing-vocals.mid")}
E = max([t + n * st // 64 for t, _, n, st, _ in S] + [t + n for q in notes.values() for t, _, _, n, _ in q]) + 8


def lane(q):
    L = np.zeros(E, int)
    for t, n, v, ln, _ in q:
        L[t:t + ln] = n
    return L


act = np.zeros(E, bool)
for t, _, n, st, _ in S:
    act[t:t + n * st // 64] = True
V, B = lane(notes["vocals.mid"]), lane(notes["backing-vocals.mid"])
L, idx = V.copy(), np.flatnonzero(V)
for t in np.flatnonzero(act & (V == 0)):
    i = np.searchsorted(idx, t)
    p, q = idx[i - 1] if i else -10**9, idx[i] if i < len(idx) else 10**9
    if min(t - p, q - t) > 768 and B[t]:
        L[t] = B[t]
    else:
        L[t] = V[p] if t - p <= 2 * (q - t) else V[q]
out, s = [], 0
for t in range(1, E + 1):
    if t == E or L[t] != L[s]:
        if L[s]:
            if out and s - out[-1][1] < 6 and (out[-1][2] == L[s] or t - s < 24):
                out[-1][1] = t
            elif t - s >= 12:
                out.append([s, t, int(L[s])])
        s = t
m = mido.MidiFile(ticks_per_beat=192)
tr = mido.MidiTrack()
m.tracks.append(tr)
tr += [mido.MetaMessage("track_name", name="VOCALS"), mido.MetaMessage("set_tempo", tempo=mido.bpm2tempo(bpm))]
t = 0
for k, on, n in sorted([(a, 1, n) for a, b, n in out] + [(b, 0, n) for a, b, n in out]):
    tr.append(mido.Message("note_on" if on else "note_off", note=n, velocity=100 if on else 0, time=k - t))
    t = k
m.save(D + "vocals-sung.mid")
print(f"{len(out)} notes, {100 * (L[act] > 0).mean():.0f} % of the words have one (from vocals.mid alone {100 * (V[act] > 0).mean():.0f} %)")
