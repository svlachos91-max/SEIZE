#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Grieg's "In the Hall of the Mountain King" for SEIZE. The notes: Grieg's own piano version, typeset by Coyau for
Mutopia (2013/12/07-1888, CC0), its three voices in score-*.mid (LilyPond, articulate.ly). The parts, drums and speed are ours.
A SEIZE song has one tempo: the getting faster is written in the notes' places."""
import os
import mido
H = os.path.dirname(os.path.abspath(__file__)) + "/"
BPM, Q = 138, 192
SPEED = [(1, 100), (2, 104), (18, 116), (34, 132), (49, 148), (50, 154), (66, 172), (74, 184), (84, 172), (86, 150), (88, 138), (92, 138)]
LOUD = [(1, .66), (2, .54), (10, .56), (18, .6), (26, .66), (34, .72), (42, .8), (49.9, .92), (50, 1), (84, .62), (86, .8), (88, 1), (92, 1)]


def at(tab, b):
    for (x, y), (x2, y2) in zip(tab, tab[1:]):
        if b < x2:
            return y + (y2 - y) * (b - x) / (x2 - x)
    return tab[-1][1]


T = [0.0]                                   # the tick of every 1/48 of a beat
for i in range(48 * 4 * 92):
    T.append(T[-1] + Q / 48 * BPM / at(SPEED, 1 + i / 192))


def tick(beat):
    x = max(0.0, beat * 48)
    i = min(int(x), len(T) - 2)
    return round(T[i] + (T[i + 1] - T[i]) * (x - i))


def score(v):
    m, t, on, out = mido.MidiFile(H + f"score-{v}.mid"), 0, {}, []
    for x in mido.merge_tracks(m.tracks):
        t += x.time
        if x.type == "note_on" and x.velocity:
            on.setdefault(x.note, []).append(t)
        elif x.type in ("note_on", "note_off") and on.get(x.note):
            s = on[x.note].pop(0)
            out.append((s / m.ticks_per_beat, x.note, max(.1, (t - s) / m.ticks_per_beat)))
    return sorted(out)


R1, R2, LH = score("rightOne"), score("rightTwo"), score("left")
bar = lambda n: int(n[0] // 4 + 1e-6) + 1
# bar 65: the right hand has D where the left hand, and bars 62 to 64, have D sharp
R1 = [(b, n + 1 if bar((b,)) == 65 and n % 12 == 2 else n, d) for b, n, d in R1]
P = {}


def put(part, notes, up=0, vel=100, long=1.0):
    for b, n, d in notes:
        n += up
        while n > 100:
            n -= 12
        v = vel * at(LOUD, 1 + b / 4) * (1.12 if b % 4 < .01 or abs(b % 4 - 2) < .01 else .96)
        P.setdefault(part, []).append((b, n, d * long, max(1, min(127, round(v)))))


def bars(notes, a, z):
    return [n for n in notes if a <= bar(n) <= z]


def top(notes):
    o = {}
    for b, n, d in notes:
        k = round(b, 2)
        if k not in o or o[k][1] < n:
            o[k] = (b, n, d)
    return sorted(o.values())


tune, bass = top(R1), []
low = {}
for b, n, d in LH:
    k = round(b, 2)
    if k not in low or low[k][1] > n:
        low[k] = (b, n, d)
beat = lambda n: abs(n[0] - round(n[0])) < .02
bass = [n for n in sorted(low.values()) if beat(n) or bar(n) >= 50]
rest = [n for n in LH if n not in bass]
# the tune: from the plucked cellos up to everybody
put("horn", bars(R1, 1, 1), 0, 100)
put("pluck", bars(tune, 2, 9) + bars(tune, 18, 25), 12, 105, 1.3)
put("reed", bars(tune, 10, 17), 12, 112, 1.2)
put("marimba", bars(tune, 18, 25), 24, 92)
put("marimba", bars(tune, 26, 49), 12, 84)
put("strings", bars(R1, 26, 49), 0, 104, 1.2)
put("lead", bars(tune, 34, 49), 0, 80, 1.3)
put("lead", bars(tune, 50, 73), -12, 104, 1.5)
put("saw", bars(R1, 50, 73), -12, 92, 1.3)
put("strings", bars(R1, 50, 73), -24, 96, 1.2)
# the bass, and what plays around it
put("bass", bars(bass, 2, 49), 12, 108, 1.2)
put("bass", bars(bass, 50, 92), 0, 108, 1.2)
put("arp", bars(rest, 26, 49), 12, 88)
put("arp", bars(rest, 50, 73), 12, 84, 1.2)
put("horn", bars(R2, 29, 49), 0, 84, 1.4)
# the trolls: long chords under the tune, the harmony of each half bar
CH = {"A": [(47, 54, 59, 62), (47, 54, 59, 62), (47, 54, 59, 61), (47, 54, 60, 64), (47, 54, 59, 62), (47, 54, 59, 62), (50, 57, 62, 66), (50, 57, 62, 66)],
      "B": [(54, 58, 61, 66), (54, 58, 61, 66), (50, 57, 62, 66), (54, 58, 61, 66)] * 2}
CH["B"][2] = CH["B"][6] = (50, 58, 62, 66)
for first, kind, v in ((42, "A", 62), (46, "A", 74), (50, "A", 96), (54, "A", 100), (58, "B", 100), (62, "B", 104), (66, "A", 108), (70, "A", 112)):
    for i, c in enumerate(CH[kind]):
        if first == 62 and i in (2, 6):
            c = (51, 58, 63, 66)
        put("choir", [((first - 1) * 4 + i * 2, n + 12, 1.9) for n in c], 0, v)
# the end: blows, runs, the roll
end1, endL = bars(R1, 74, 92), [n for n in LH if bar(n) >= 74]
put("lead", [n for n in top(end1)], -12, 106)
put("saw", end1, -12, 100)
put("strings", end1, -24, 104)
put("brass", [n for n in endL if n[2] > .14 or beat(n)], 0, 110, 1.2)
hits = sorted({round(n[0], 2) for n in endL if n[1] >= 50 and beat(n) and bar(n) not in (76, 77, 80, 81, 86, 87)})
for h in hits:
    c = (47, 50, 54, 59) if h >= 87 * 4 else (47, 50, 53, 56)
    put("choir", [(h, n + 12, .45) for n in c], 0, 118)
put("horn", bars(R1, 50, 73)[::1], -24, 66)
put("rise", [(48 * 4, 60, 4), (72 * 4, 60, 4), (85 * 4 + 2, 60, 6)], 0, 96)
# drums (GM places)
K, S, HH, OH, CR, RD, T1, T2, T3, CL = 36, 38, 42, 46, 49, 51, 50, 47, 45, 39
dr = lambda b, x, n, v=100: put("drums", [((b - 1) * 4 + x, n, .1)], 0, v)
for b in range(18, 50):
    for i in range(8):
        dr(b, i / 2, HH, 78 if i % 2 else 100)
    if b >= 26:
        for x in (0, 2) if b < 34 else (0, 1, 2, 3):
            dr(b, x, K, 112)
    if b >= 34:
        for x in (1, 3):
            dr(b, x, CL if b < 42 else S, 92)
    if b >= 42:
        for i in range(8):
            dr(b, i / 2 + .25, HH, 62)
for i in range(16):
    dr(49, i / 4, S, 50 + 4 * i)
for b in range(50, 74):
    fill = b in (57, 65, 73)
    for x in range(4):
        dr(b, x, K, 122)
        dr(b, x + .5, OH, 88)
        if not (fill and x >= 2):
            dr(b, x, HH, 80)
            dr(b, x + .25, HH, 60)
            dr(b, x + .75, HH, 60)
    dr(b, 1, S, 118)
    if fill:
        for i, n in enumerate((S, S, T1, T1, T2, T2, T3, T3)):
            dr(b, 2 + i / 4, n, 104 + 2 * i)
    else:
        dr(b, 3, S, 118)
    if b in (50, 54, 58, 62, 66, 70):
        dr(b, 0, CR, 116)
for h in hits:
    b, x = int(h // 4) + 1, h % 4
    dr(b, x, S, 120)
    dr(b, x, CR, 112)
    dr(b, x, K, 120)
for b in (74, 75, 78, 79, 82, 83, 84):
    dr(b, 0, K, 124)
    dr(b, 0, T3, 112)
for b in (76, 77, 80, 81):
    for x in range(4):
        dr(b, x, K, 122)
        dr(b, x + .5, OH, 90)
    dr(b, 1, S, 112)
    dr(b, 3, S, 116)
for i in range(24):
    dr(86, 2 + i / 4, S, 62 + 2.6 * i)
    if i % 2 == 0:
        dr(86, 2 + i / 4, T3, 70 + 2 * i)
dr(88, 0, K, 126)
dr(88, 0, CR, 122)
for part, notes in P.items():
    m, tr = mido.MidiFile(ticks_per_beat=Q), mido.MidiTrack()
    m.tracks.append(tr)
    tr += [mido.MetaMessage("track_name", name=part.upper()), mido.MetaMessage("set_tempo", tempo=mido.bpm2tempo(BPM))]
    ch, ev, t, seen = 9 if part == "drums" else 0, [], 0, {}
    for b, n, d, v in sorted(notes):
        a = tick(b)
        if seen.get((a, n)):
            continue
        seen[a, n] = 1
        ev += [(a, 1, n, v), (max(a + 4, tick(b + d) - 1), 0, n, 0)]
    for k, on, n, v in sorted(ev):
        tr.append(mido.Message("note_on" if on else "note_off", channel=ch, note=n, velocity=v, time=k - t))
        t = k
    m.save(H + part + ".mid")
    print(f"{part:8} {len(notes):4} notes")
print("%.0f s" % (T[88 * 4 * 48] / Q * 60 / BPM), "blows", [(int(h // 4) + 1, h % 4 + 1) for h in hits])
