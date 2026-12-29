#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""MIDI files -> a SEIZE song (app/song.c's bytes). A file with one instrument is one track; a file's tracks that share a
channel and program too. midi2song.py OUT NAME [FILE:TRACKNAME:INST:VOL:PAN:REV:DLY:CHO:BRIGHT ...]"""
import struct
import sys
import mido

PPQ = 192
GM = [0, 0, 0, 0, 1, 1, 1, 1, 23, 23, 3, 3, 3, 3, 23, 3] + [2] * 8 + [4, 4, 4, 5, 5, 5, 5, 5] + [6, 7, 7, 7, 7, 7, 8, 8] + \
     [9, 9, 9, 9, 9, 10, 11, 10] + [9, 9, 9, 9, 12, 13, 12, 15] + [14] * 8 + [17] * 8 + [16] * 8 + [18, 18, 19, 18, 18, 12, 18, 18] + \
     [21, 20, 20, 12, 20, 20, 21, 24] + [24, 20, 23, 21, 21, 23, 21, 24] + [11, 4, 4, 11, 3, 17, 9, 17] + [23, 3, 23, 3, 3, 3, 3, 24] + [24] * 8


def notes(path):
    """FILE@4,50 keeps those programs' notes, @k the drum channel's"""
    path, _, only = path.partition("@")
    only = only.split(",") if only else None
    m = mido.MidiFile(path)
    out, tempos = [], []
    for tr in m.tracks:
        t, act, prog = 0, {}, {}
        for e in tr:
            t += e.time
            tick = round(t * PPQ / m.ticks_per_beat)
            if e.type == "set_tempo":
                tempos.append(mido.tempo2bpm(e.tempo))
            elif e.type == "program_change":
                prog[e.channel] = e.program
            elif e.type == "note_on" and e.velocity:
                if only and ("k" if e.channel == 9 else str(prog.get(e.channel, 0))) not in only:
                    continue
                act.setdefault((e.channel, e.note), []).append((tick, e.velocity))
            elif e.type in ("note_on", "note_off") and act.get((e.channel, e.note)):
                a, v = act[(e.channel, e.note)].pop(0)
                out.append((a, e.note, v, max(1, tick - a), e.channel))
    return out, (sorted(tempos)[len(tempos) // 2] if tempos else 120)


def var(v):
    b = bytearray()
    while v >= 128:
        b.append(v & 127 | 128)
        v >>= 7
    b.append(v)
    return bytes(b)


def pack(name, bpm, tracks, evs, grid=5, loop=(0, 3072)):
    b = bytearray(struct.pack("<IB", 0x31455A53, 1)) + name.encode()[:16].ljust(16, b"\0")
    b += struct.pack("<H", round(bpm * 10)) + bytes([0, grid, 1, 60, 3, 35]) + struct.pack("<II", *loop)
    for i in range(16):
        t = tracks[i] if i < len(tracks) else {}
        b += t.get("name", "").encode()[:8].ljust(9, b"\0")
        b += bytes([t.get("inst", 0), t.get("vol", 75), t.get("pan", 50), t.get("rev", 20), t.get("dly", 0), t.get("cho", 0),
                    t.get("bright", 50), 50, 50, t.get("out", 0), 0, 0])
    evs.sort(key=lambda e: e[0])
    b += struct.pack("<I", len(evs))
    last = 0
    for t, trk, n, v, ln in evs:
        b += bytes([trk]) + var(t - last) + bytes([n, v]) + var(min(ln, 65535))
        last = t
    s = 2166136261
    for x in b:
        s = ((s ^ x) * 16777619) & 0xFFFFFFFF
    return bytes(b) + struct.pack("<I", s)


if __name__ == "__main__":
    out, name, specs = sys.argv[1], sys.argv[2], sys.argv[3:]
    tracks, evs, bpm = [], [], 120
    for i, s in enumerate(specs):
        path, *a = s.split("|")
        ns, bpm = notes(path)
        keys = ("inst", "vol", "pan", "rev", "dly", "cho", "bright")
        tracks.append(dict(name=a[0], **{k: int(v) for k, v in zip(keys, a[1:])}))
        evs += [(t, i, n, v, ln) for t, n, v, ln, _ in ns]
        print(f"{i + 1:2} {a[0]:9} {len(ns):5} notes, {min(x[1] for x in ns)}..{max(x[1] for x in ns)}, channels {sorted({x[4] for x in ns})}")
    data = pack(name, bpm, tracks, evs, loop=(8 * 768, 4 * 768))
    if out.endswith(".inc"):
        with open(out, "w") as f:
            f.write("/* The demo song: \"Just to be\", by Stephane Vlachos (M00NDARK). Made by tools/midi2song.py from its MIDI files. */\n")
            f.write(f"static const uint8_t DEMO[{len(data)}] = {{\n" + "\n".join(",".join(map(str, data[i:i + 40])) + "," for i in range(0, len(data), 40)) + "\n};\n")
    else:
        open(out, "wb").write(data)
    print(len(evs), "notes,", len(data), "bytes, bpm", round(bpm, 2))
