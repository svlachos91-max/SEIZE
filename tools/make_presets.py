#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""app/presets.inc: the sounds (20 settings each, as the SOUND pages show them) and SLOOP's synthesised drum kits."""
import math
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WAVES = ["SAW", "SQUARE", "PULSE", "SINE", "ORGAN", "TINE", "STRING", "AH", "OH", "BRASS", "TRIANGLE", "EE", "OO", "DIGITAL"]
SETS = ["PIANO", "BASS", "VIBES", "HORNS", "STAB", "FLUTE", "SECTION"]      # recordings, as samples.inc numbers them


def lg(v, lo, dec):
    return max(0, min(100, round(100 * math.log10(max(v, lo) / lo) / dec)))


def t(sec):
    return lg(sec, 0.001, 4)


def hz(f):
    return 100 if f >= 7900 else max(0, min(100, round(100 * math.log(f / 60) / math.log(133))))


# wave 1, wave 2, its level %, its semitones | unison, fm, noise, drive | cutoff Hz, resonance, envelope octaves, its fall s
# | attack, decay, sustain %, release | vibrato cents, rate Hz, filter lfo, glide | gain
P = []


def fam(name):
    P.append(name)


def s(name, w1, w2="SINE", mix=0, st=0, uni=0, fm=0, noise=0, drive=0, cut=8000, res=32, env=0, fd=0.3, a=0.002, d=1.0, sus=0, r=0.12,
      vib=0, rate=5.3, lf=0, gl=0, g=100, voc=0):
    w = len(WAVES) + SETS.index(w1[1:]) if w1[0] == "*" else WAVES.index(w1)
    P.append((name, [w, WAVES.index(w2), mix, st + 24, uni, fm, noise, drive, hz(cut), res, round(env * 20), t(fd), t(a), t(d), sus, t(r),
                     round(vib * 2), lg(rate, 0.1, 2.08), lf, gl], g, voc))


fam("KEYS")
s("GRAND PIANO", "*PIANO", d=1.6, r=0.18, g=95, a=0.001)
s("E PIANO", "TINE", "SINE", 35, cut=3200, env=1, d=1.4, r=0.15, g=88)
s("FM PIANO", "SINE", "SINE", 0, 24, uni=12, fm=26, cut=8000, env=0, fd=0.5, d=1.7, r=0.2, g=56)
s("CLAV", "PULSE", "STRING", 60, 0, drive=12, cut=1500, res=62, env=2.2, fd=0.10, d=0.7, r=0.05, g=176)
s("ORGAN", "ORGAN", "ORGAN", 55, 12, cut=5500, a=0.006, d=0.1, sus=100, r=0.05, vib=5, g=42)
s("CHURCH ORGAN", "ORGAN", "PULSE", 30, 12, uni=30, cut=6000, a=0.04, d=0.1, sus=100, r=0.35, g=47)
s("HARPSICHORD", "PULSE", "SAW", 60, 12, cut=8000, a=0.001, d=0.9, r=0.07, g=86)
s("ACCORDION", "PULSE", "SQUARE", 50, 12, uni=45, cut=3500, a=0.03, d=0.3, sus=90, r=0.08, vib=4, g=55)
fam("MALLETS")
s("VIBES", "*VIBES", d=2.5, r=0.5, a=0.001, g=85)
s("MARIMBA", "SINE", "SINE", 0, 24, fm=14, cut=8000, d=0.55, r=0.2, g=92, a=0.001)
s("BELL", "SINE", "TINE", 50, 19, d=1.8, r=0.8, a=0.001, g=63)
s("TUBULAR", "SINE", "SINE", 0, 7, fm=48, d=3.0, r=1.2, a=0.001, g=49)
s("MUSIC BOX", "TINE", "SINE", 40, 24, d=1.1, r=0.7, a=0.001, g=64)
s("GLASS", "TRIANGLE", "SINE", 70, 24, uni=30, fm=10, d=1.6, r=1.0, a=0.004, g=55)
s("STEEL DRUM", "SINE", "SINE", 45, 12, fm=30, d=0.8, r=0.25, vib=3, a=0.001, g=72)
fam("GUITARS")
s("NYLON GTR", "STRING", "STRING", 30, cut=1300, env=1.9, fd=0.16, res=43, d=0.9, r=0.12, a=0.001, g=123)
s("STEEL GTR", "STRING", "STRING", 70, 12, uni=10, cut=2300, env=1.9, fd=0.22, res=36, d=1.3, r=0.14, a=0.001, g=89)
s("CLEAN GTR", "STRING", "PULSE", 35, uni=35, cut=1800, env=1.4, fd=0.3, res=40, d=1.5, r=0.12, a=0.001, g=111)
s("MUTED GTR", "STRING", "SQUARE", 30, cut=700, env=2.2, fd=0.05, res=50, d=0.14, r=0.05, a=0.001, g=134)
s("DRIVE GTR", "SAW", "SQUARE", 70, uni=20, drive=55, cut=2400, env=0.7, fd=0.25, res=54, a=0.003, d=2.5, sus=55, r=0.09, vib=6, g=40)
s("LEAD GTR", "SAW", "SQUARE", 60, uni=8, drive=90, cut=3000, env=0.5, res=50, a=0.004, d=3.0, sus=75, r=0.12, vib=14, gl=12, g=38)
s("HARP", "STRING", "SINE", 60, cut=2300, env=1.4, fd=0.12, a=0.001, d=1.1, r=0.4, g=113)
s("SITAR", "PULSE", "SAW", 40, 12, uni=8, cut=1200, res=78, env=2.6, fd=0.35, a=0.001, d=1.3, r=0.2, vib=5, g=88)
fam("BASSES")
s("UPRIGHT BASS", "*BASS", d=1.2, r=0.10, a=0.001, g=125)
s("FINGER BASS", "STRING", "SINE", 80, cut=750, env=1.6, fd=0.18, res=43, a=0.003, d=1.8, sus=25, r=0.08, g=104)
s("SLAP BASS", "STRING", "PULSE", 60, cut=900, env=3.0, fd=0.08, res=62, drive=10, a=0.001, d=1.0, sus=15, r=0.05, g=172)
s("SYNTH BASS", "SAW", "SQUARE", 80, -12, drive=15, cut=480, res=70, env=2.4, fd=0.22, d=0.8, sus=45, r=0.07, g=55)
s("SUB BASS", "SINE", "TRIANGLE", 35, cut=900, a=0.004, d=0.5, sus=90, r=0.09, g=92)
s("ACID BASS", "SAW", "SQUARE", 0, cut=350, res=92, env=3.2, fd=0.20, drive=25, a=0.001, d=0.9, sus=40, r=0.04, gl=22, g=71)
s("REESE", "SAW", "SAW", 100, uni=70, cut=650, res=45, lf=20, rate=0.4, a=0.006, d=0.5, sus=90, r=0.10, g=63)
s("FM BASS", "SINE", "SINE", 0, fm=42, cut=3000, env=0.5, fd=0.15, a=0.001, d=0.9, sus=30, r=0.07, g=68)
s("WOBBLE BASS", "SAW", "SQUARE", 80, -12, uni=30, cut=420, res=72, lf=75, rate=4.5, drive=30, a=0.003, d=0.5, sus=95, r=0.07, g=49)
fam("STRINGS")
s("STRING SECTION", "*SECTION", cut=8000, a=0.10, d=1.0, sus=100, r=0.30, g=95)
s("SLOW STRINGS", "*SECTION", cut=3400, a=0.50, d=1.0, sus=100, r=0.9, g=137)
s("STRING STAB", "*STAB", d=1.5, r=0.15, a=0.001, g=81)
s("STRINGS", "SAW", "SAW", 100, uni=50, cut=2600, env=0.3, fd=0.6, a=0.09, d=1.0, sus=85, r=0.35, vib=7, g=46)
s("ENSEMBLE", "SAW", "SAW", 60, 12, uni=85, cut=3200, a=0.16, d=1.0, sus=90, r=0.6, vib=6, noise=8, g=49)
s("70S STRINGS", "PULSE", "SAW", 90, 12, uni=70, cut=4200, a=0.12, d=1.0, sus=95, r=0.7, vib=5, rate=6.2, g=56)
s("CELLO SOLO", "SAW", "BRASS", 60, cut=1500, env=0.6, fd=0.4, res=48, a=0.08, d=0.6, sus=85, r=0.16, vib=14, gl=10, noise=6, g=56)
s("VIOLIN SOLO", "SAW", "PULSE", 40, cut=3000, res=48, env=0.4, a=0.07, d=0.6, sus=88, r=0.14, vib=17, rate=5.9, gl=10, noise=6, g=49)
fam("VOICES")
s("VOCODER", "SAW", "SAW", 90, uni=25, cut=6000, a=0.006, d=0.3, sus=100, r=0.08, vib=4, gl=6, g=39, voc=100)
s("VOCODER CHOIR", "SAW", "SAW", 100, uni=80, cut=5000, a=0.05, d=0.3, sus=100, r=0.30, vib=8, g=39, voc=100)
s("CHOIR AH", "AH", "AH", 90, uni=40, noise=20, cut=5000, a=0.07, d=1.0, sus=90, r=0.25, vib=12, g=71)
s("CHOIR OH", "OH", "OH", 90, uni=32, noise=17, cut=4200, a=0.09, d=1.0, sus=90, r=0.30, vib=11, g=78)
s("CHOIR OO", "OO", "OO", 90, uni=32, noise=14, cut=3600, a=0.10, d=1.0, sus=90, r=0.30, vib=10, g=41)
s("CHOIR EE", "EE", "EE", 90, uni=36, noise=17, cut=6500, a=0.08, d=1.0, sus=90, r=0.28, vib=11, g=44)
s("SOLO VOICE", "AH", "OH", 35, noise=14, cut=5000, a=0.05, d=0.8, sus=92, r=0.12, vib=22, rate=5.6, gl=18, g=64)
s("CHOIR PAD", "OO", "AH", 80, 12, uni=70, noise=26, cut=3200, a=0.6, d=2.0, sus=92, r=1.4, vib=8, g=66)
s("VOX STAB", "AH", "EE", 60, uni=45, cut=4200, env=1.0, fd=0.12, a=0.004, d=0.35, r=0.12, g=120)
fam("BRASS WINDS")
s("BRASS", "BRASS", "BRASS", 80, uni=22, cut=1300, res=43, env=1.5, fd=0.35, a=0.035, d=0.5, sus=75, r=0.12, vib=5, g=70)
s("HORN STAB", "*HORNS", d=1.5, r=0.15, a=0.001, g=80)
s("TRUMPET", "BRASS", "PULSE", 25, cut=2000, res=43, env=1.0, fd=0.2, a=0.03, d=0.4, sus=80, r=0.08, vib=9, g=63)
s("SYNTH BRASS", "SAW", "SAW", 100, uni=45, cut=700, res=45, env=2.6, fd=0.45, a=0.03, d=0.7, sus=70, r=0.16, g=48)
s("FLUTE", "*FLUTE", a=0.03, d=1.0, sus=90, r=0.12, vib=9, g=70)
s("PAN FLUTE", "SINE", "TRIANGLE", 25, noise=34, cut=3500, a=0.03, d=0.5, sus=75, r=0.12, vib=8, g=57)
s("REED", "SQUARE", "PULSE", 50, noise=14, cut=1900, res=43, env=0.4, a=0.03, d=0.5, sus=85, r=0.10, vib=8, g=62)
s("SAX", "PULSE", "BRASS", 80, noise=16, drive=12, cut=1500, res=52, env=1.0, fd=0.2, a=0.025, d=0.5, sus=85, r=0.09, vib=12, gl=8, g=80)
fam("LEADS")
s("SYNTH LEAD", "SAW", "SQUARE", 80, uni=30, cut=2800, res=65, env=1.2, fd=0.25, a=0.003, d=0.6, sus=70, r=0.12, vib=8, g=30)
s("SOFT LEAD", "SINE", "PULSE", 35, uni=10, cut=2600, env=0.4, a=0.02, d=0.6, sus=85, r=0.18, vib=9, g=62)
s("SUPERSAW", "SAW", "SAW", 100, uni=100, cut=8000, res=0, a=0.004, d=0.6, sus=85, r=0.22, g=37)
s("SQUARE LEAD", "SQUARE", "SQUARE", 40, 12, cut=3500, a=0.003, d=0.5, sus=85, r=0.10, vib=10, gl=14, g=34)
s("ACID LEAD", "SAW", "SAW", 0, cut=700, res=88, env=3.0, fd=0.25, drive=35, a=0.002, d=0.7, sus=55, r=0.08, gl=25, g=57)
s("FM LEAD", "SINE", "SINE", 0, 12, fm=46, uni=14, cut=6000, a=0.004, d=0.6, sus=75, r=0.14, vib=8, g=42)
s("WHISTLE", "SINE", "SINE", 0, noise=16, cut=6000, a=0.04, d=0.4, sus=92, r=0.12, vib=16, gl=20, g=49)
s("CHIP LEAD", "SQUARE", "PULSE", 0, cut=8000, res=0, a=0.001, d=0.3, sus=80, r=0.03, vib=8, rate=7.0, g=35)
fam("PADS")
s("WARM PAD", "SAW", "PULSE", 80, uni=55, cut=1050, env=0.7, fd=1.6, a=0.35, d=1.5, sus=85, r=0.9, vib=5, g=58)
s("AIR PAD", "AH", "SAW", 45, uni=50, noise=32, cut=3000, env=0.4, fd=2.0, a=0.5, d=2.0, sus=85, r=1.2, vib=6, g=49)
s("SUPER PAD", "SAW", "SAW", 90, 12, uni=95, cut=2200, res=40, lf=18, rate=0.25, a=0.4, d=1.5, sus=90, r=1.3, g=55)
s("GLASS PAD", "DIGITAL", "SINE", 60, 12, uni=60, cut=4500, lf=15, rate=0.3, a=0.5, d=2.0, sus=85, r=1.5, g=67)
s("DARK PAD", "SAW", "SQUARE", 80, -12, uni=60, cut=480, res=55, lf=30, rate=0.18, a=0.7, d=2.0, sus=90, r=1.6, g=66)
s("MOVING PAD", "PULSE", "SAW", 70, uni=60, cut=900, res=70, lf=60, rate=0.8, a=0.3, d=1.5, sus=88, r=1.0, g=61)
s("SWEEP", "SAW", "SQUARE", 90, uni=85, noise=60, cut=500, res=76, env=3.0, fd=2.5, a=0.6, d=2.0, sus=80, r=1.2, vib=10, g=49)
fam("PLUCKS FX")
s("SYNTH PLUCK", "SAW", "PULSE", 80, uni=35, cut=900, res=65, env=2.8, fd=0.12, a=0.001, d=0.35, r=0.20, g=94)
s("TRANCE PLUCK", "SAW", "SAW", 100, uni=90, cut=1400, res=45, env=2.4, fd=0.16, a=0.001, d=0.45, r=0.3, g=89)
s("KALIMBA", "SINE", "TINE", 60, 24, fm=8, a=0.001, d=0.7, r=0.3, g=72)
s("DIGI PLUCK", "DIGITAL", "SQUARE", 40, 12, cut=2000, env=2.0, fd=0.1, res=50, a=0.001, d=0.4, r=0.2, g=97)
s("NOISE RISE", "SAW", "SAW", 0, noise=100, cut=400, res=82, env=0, lf=0, a=3.0, d=1.0, sus=100, r=0.6, g=225)
s("LASER", "SQUARE", "SINE", 0, -12, fm=60, cut=600, res=60, env=4.5, fd=0.1, a=0.001, d=0.3, r=0.1, g=79)
s("SPACE", "SINE", "SINE", 40, 7, fm=70, uni=60, lf=40, rate=0.5, cut=2500, a=1.0, d=2.0, sus=85, r=2.0, vib=20, g=82)

with tempfile.TemporaryDirectory() as td:
    subprocess.run([sys.executable, str(ROOT / "tools/sloop_drumkits.py"), td + "/k.h"], check=True, stdout=subprocess.DEVNULL)
    kits = Path(td + "/k.h").read_text()
kits = kits[kits.index("static const dkit_t"):kits.index("#define DS_KIT_NAME_LIST")]
import re
knames = re.findall(r'\{"([^"]+)", "([^"]+)", 0x', kits)
kits = kits.replace("DS_KITS[DS_NKITS]", "DS_KITS[NKIT - 2u]")
kits = re.sub(r'\{"([^"]+)", "([^"]+)", (0x\w+)', r'{\3', kits)

fams, rows, names = [], [], []
for x in P:
    if isinstance(x, str):
        fams.append((x, len(rows)))
    else:
        assert len(x[0]) <= 14 and all(0 <= v <= 100 for v in x[1]), x
        rows.append(x)
        names.append(x[0])
nw = len(rows)
fams.append(("DRUM KITS", nw))
names += ["LIVE KIT", "WORLD KIT"] + [("%s KIT" % n) if len(n) <= 8 and n not in ("AMAPIANO",) else n for n, _ in knames]
out = ["/* made by tools/make_presets.py */", f"#define NPRE {nw}u"]
for i, w in enumerate(WAVES):
    out.append(f"#define W_{w} {i}u")
out.append(f"#define NW {len(WAVES)}u\n#define NSETS {len(SETS)}u")
out.append("static const char *const WAVE_NAMES[NW + NSETS] = {" + ", ".join(f'"{w}"' for w in WAVES + SETS) + "};")
out.append("static const uint8_t PRE[NPRE][NPAR + 2u] = {      /* .., gain, sings */")
out += ["    {" + ", ".join(map(str, r[1] + [r[2], r[3]])) + "}," + f"   /* {r[0]} */" for r in rows]
out.append("};")
out.append("static const char *const INST_NAMES[NINST] = {\n    " + ", ".join(f'"{n}"' for n in names) + "};")
out.append("static const struct { const char *name; uint8_t at; } FAMS[] = {" + ", ".join(f'{{"{n}", {a}}}' for n, a in fams) + "};")
old = ["GRAND PIANO", "E PIANO", "ORGAN", "VIBES", "NYLON GTR", "DRIVE GTR", "UPRIGHT BASS", "FINGER BASS", "SYNTH BASS", "STRINGS",
       "STRING STAB", "HARP", "CHOIR AH", "CHOIR OH", "BRASS", "HORN STAB", "FLUTE", "REED", "SYNTH LEAD", "SOFT LEAD", "WARM PAD", "AIR PAD",
       "SYNTH PLUCK", "BELL", "SWEEP", "LIVE KIT", "808 KIT"]
out.append("static const uint8_t INST_V1[27] = {" + ", ".join(str(names.index(n)) for n in old) + "};     /* a song of 0.1 */")
hdr = ["/* made by tools/make_presets.py */", "#pragma once", f"#define NINST {len(names)}u", f"#define INST_KIT {nw}u", f"#define NKIT {len(names) - nw}u"]
(ROOT / "app/insts.h").write_text("\n".join(hdr) + "\n")
(ROOT / "app/presets.inc").write_text("\n".join(out) + "\n#ifndef PRESETS_ONLY\n" + kits + "#endif\n")
g = lambda n: names.index(n)
GM = ([g("GRAND PIANO")] * 4 + [g("E PIANO"), g("FM PIANO"), g("HARPSICHORD"), g("CLAV")] +
      [g(x) for x in ("BELL", "BELL", "MUSIC BOX", "VIBES", "MARIMBA", "MARIMBA", "TUBULAR", "SITAR")] +
      [g(x) for x in ("ORGAN", "ORGAN", "ORGAN", "CHURCH ORGAN", "ACCORDION", "ACCORDION", "ACCORDION", "ACCORDION")] +
      [g(x) for x in ("NYLON GTR", "STEEL GTR", "CLEAN GTR", "CLEAN GTR", "MUTED GTR", "DRIVE GTR", "LEAD GTR", "LEAD GTR")] +
      [g(x) for x in ("UPRIGHT BASS", "FINGER BASS", "FINGER BASS", "FINGER BASS", "SLAP BASS", "SLAP BASS", "SYNTH BASS", "FM BASS")] +
      [g(x) for x in ("VIOLIN SOLO", "VIOLIN SOLO", "CELLO SOLO", "CELLO SOLO", "STRING SECTION", "STRING STAB", "HARP", "STRING STAB")] +
      [g(x) for x in ("STRING SECTION", "SLOW STRINGS", "STRINGS", "ENSEMBLE", "CHOIR AH", "CHOIR OH", "CHOIR OO", "HORN STAB")] +
      [g(x) for x in ("TRUMPET", "BRASS", "BRASS", "TRUMPET", "BRASS", "BRASS", "SYNTH BRASS", "SYNTH BRASS")] +
      [g(x) for x in ("SAX", "SAX", "SAX", "SAX", "REED", "REED", "REED", "REED")] + [g(x) for x in ("FLUTE", "FLUTE", "FLUTE", "PAN FLUTE", "PAN FLUTE", "PAN FLUTE", "WHISTLE", "PAN FLUTE")] +
      [g(x) for x in ("SQUARE LEAD", "SYNTH LEAD", "SOFT LEAD", "SYNTH LEAD", "LEAD GTR", "SOLO VOICE", "SUPERSAW", "SYNTH LEAD")] +
      [g(x) for x in ("AIR PAD", "WARM PAD", "SUPER PAD", "CHOIR PAD", "GLASS PAD", "GLASS PAD", "AIR PAD", "SWEEP")] +
      [g(x) for x in ("NOISE RISE", "WARM PAD", "GLASS", "MOVING PAD", "GLASS PAD", "DARK PAD", "SPACE", "SPACE")] +
      [g(x) for x in ("SITAR", "STEEL GTR", "STEEL GTR", "HARP", "KALIMBA", "ACCORDION", "VIOLIN SOLO", "REED")] +
      [g(x) for x in ("BELL", "STEEL DRUM", "STEEL DRUM", "MARIMBA", "MARIMBA", "MARIMBA", "MARIMBA", "SWEEP")] + [g("NOISE RISE")] * 8)
assert len(GM) == 128
(ROOT / "app/gm.inc").write_text("/* made by tools/make_presets.py: General MIDI's programs */\nstatic const uint8_t GM_INST[128] = {" + ", ".join(map(str, GM)) + "};\n")
import json
(ROOT / "tools/insts.json").write_text(json.dumps({"names": names, "kit": nw, "gm": GM, "v1": [names.index(n) for n in old]}))
print(len(rows), "sounds,", len(names) - nw, "kits")
js = lambda x: json.dumps(x, separators=(", ", ": "))
back = [GM.index(i) if i in GM else 0 for i in range(len(names))]
for i, n in enumerate(names[:nw]):      # a sound no program names: its family's
    if i not in GM:
        f = max(a for _, a in fams if a <= i)
        back[i] = next((GM.index(k) for k in range(f, nw) if k in GM), 0)
(ROOT / "docs/midi/insts.js").write_text("// made by tools/make_presets.py\n" + "\n".join([f"const INST = {js(names)};", f"const FAMS = {js(fams)};", f"const KIT = {nw};",
    f"const GM = {js(GM)};", f"const TO_GM = {js(back)};", f"const V1 = {js([names.index(n) for n in old])};"]) + "\nexport { INST, FAMS, KIT, GM, TO_GM, V1 };\n")
