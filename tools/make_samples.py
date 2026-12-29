#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""app/samples.inc from assets/samples-cc0, with SLOOP's own preparation of them (tools/sloop_samples.py)."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
import sloop_samples as S
from sampleio import ima_encode, onset, peak, read_any_wav, resample

ROOT = Path(__file__).resolve().parents[1]
data, zones, sets = bytearray(), [], []

def add(smp, loop, root, lo, hi, rate=S.TR):
    ls = loop[0] & ~1 if loop else 0
    n = loop[1] if loop else len(smp)
    code, st = ima_encode(smp[:n], ls if loop else -1)
    zones.append((len(data), n, ls if loop else n, st[0], st[1], root, lo, hi, rate))
    data.extend(code)

for name, kind in (("PIANO", "piano"), ("BASS", "oneshot"), ("VIBES", "oneshot"), ("HORNS", "oneshot"), ("STRGS", "oneshot"), ("FLUTE", "sus")):
    # (SLOOP writes its bass two octaves above what it sounds, for its small keyboard; here a note is a note)
    e = sorted(S.cc0_entries(name, kind), key=lambda x: x[3])
    if name == "BASS":
        e = [(f, x, l, r - 24) for f, x, l, r in e]
    first = len(zones)
    for i, (_, smp, loop, root) in enumerate(e):
        lo = 0 if i == 0 else int((e[i - 1][3] + root) // 2) + 1
        hi = 127 if i == len(e) - 1 else int((root + e[i + 1][3]) // 2)
        add(smp, loop, root, lo, hi)
    sets.append((name, first, len(zones) - first))
# STAB is SLOOP's name for its short strings here; SECTION: string sections held, looped
sets = [("STAB" if n == "STRGS" else n, a, c) for n, a, c in sets]
order = ["PIANO", "BASS", "VIBES", "HORNS", "STAB", "FLUTE"]            # as tools/make_presets.py numbers them
sets.sort(key=lambda x: order.index(x[0]))
CC0 = ROOT / "assets/samples-cc0"
first = len(zones)
sus = sorted((CC0 / "SUSTR").glob("*.wav"))
roots = [int(p.stem.split("_m")[1]) for p in sus]
for i, p in enumerate(sus):
    sr, x = read_any_wav(p)
    x = resample(x[onset(x) + int(0.9 * sr):][:int(1.4 * sr)], sr, S.TR)
    n, w = int(0.78 * S.TR), int(0.05 * S.TR)
    env = [sum(v * v for v in x[max(0, k - w):k + w]) ** 0.5 + 1e-9 for k in range(0, len(x), 64)]
    x = [v / env[k // 64] for k, v in enumerate(x)]             # an even level: the loop does not beat
    xf = int(0.22 * S.TR)
    ls = S.best_loop_start(x, n, xf, xf, xf + 400) & ~1
    for k in range(xf):                                         # many players: equal power
        a = k / xf
        x[n - xf + k] = x[n - xf + k] * (1 - a) ** 0.5 + x[ls - xf + k] * a ** 0.5
    pk = peak(x[:n])
    add([int(v * 28000 / pk) for v in x[:n]], (ls, n), roots[i], 0 if not i else (roots[i - 1] + roots[i]) // 2 + 1,
        127 if i == len(sus) - 1 else (roots[i] + roots[i + 1]) // 2)
sets.append(("SECTION", first, len(zones) - first))

# the drums: each recording once, then the two kits as lists of (keys, recording, its key)
rec = {}
def drum(name, smp, rate):
    at = len(zones)
    add(smp, None, 60, 0, 0, rate)
    rec[name] = zones.pop(at)
src = S.gm_kit_sources(True)
for role, path in src.items():
    if path.parent.name == "KIT" and role in S.GM_KIT:
        rate = S.GM_RATE.get(role, S.TR)
        drum(role, S.gm_kit_entry(role, path, rate), rate)
for name, keep, db in (("bongoh", .28, -6), ("bongol", .28, -6), ("agogoh", .28, -10), ("agogol", .34, -10), ("cabasa", .11, -9), ("guiro1", .15, -10),
                       ("guiro2", .34, -10), ("triangle", .62, -13), ("cajon1", .22, -1), ("cajon2", .19, -2), ("darb1", .38, -3), ("darb2", .13, -4),
                       ("darb3", .12, -5), ("frame", .38, -1)):
    sr, x = read_any_wav(CC0 / "PERC" / (name + ".wav"))
    x = resample(x[max(0, onset(x) - 16):][:int((keep + .05) * sr)], sr, S.TR)[:int(keep * S.TR)]
    f = int(0.45 * len(x))
    x = [v * (1.0 if k < len(x) - f else ((len(x) - k) / f) ** 1.5) for k, v in enumerate(x)]
    g = 30000 / peak(x) * 10 ** (db / 20)
    drum(name, [int(v * g) for v in x], S.TR)
def kit(name, rows):
    first = len(zones)
    for lo, hi, r, root in rows:
        zones.append(rec[r][:5] + (root, lo, hi, rec[r][8]))
    sets.append((name, first, len(zones) - first))
live = [(lo, hi, role, root) for role in rec if role in S.GM_KIT for lo, hi, root in S.GM_KIT[role]]
kit("LIVE", live + [(60, 60, "bongoh", 60), (61, 61, "bongol", 61), (65, 65, "darb1", 63), (66, 66, "darb1", 68), (67, 67, "agogoh", 67), (68, 68, "agogol", 68),
                    (73, 73, "guiro1", 73), (74, 74, "guiro2", 74), (80, 80, "triangle", 72), (81, 81, "triangle", 81)])
kit("WORLD", [(35, 35, "frame", 38), (36, 36, "cajon1", 36), (37, 37, "darb3", 37), (38, 38, "cajon2", 38), (39, 39, "clap", 39), (40, 40, "darb2", 40),
              (41, 41, "frame", 41), (43, 43, "frame", 36), (42, 42, "cabasa", 42), (44, 44, "shaker", 44), (46, 46, "tamb", 46), (45, 45, "darb1", 50),
              (47, 48, "darb1", 50), (50, 50, "darb1", 50), (49, 49, "triangle", 49), (52, 52, "triangle", 57), (51, 51, "agogoh", 51), (53, 53, "agogol", 53),
              (54, 54, "tamb", 54), (55, 55, "crash", 57), (56, 56, "cowbell", 56), (57, 57, "crash", 57), (58, 58, "guiro2", 58), (59, 59, "ride", 59)] +
             [x for x in live if x[0] >= 60] +
             [(60, 60, "bongoh", 60), (61, 61, "bongol", 61), (65, 65, "darb1", 63), (66, 66, "darb1", 68), (67, 67, "agogoh", 67), (68, 68, "agogol", 68),
              (73, 73, "guiro1", 73), (74, 74, "guiro2", 74), (80, 80, "triangle", 72), (81, 81, "triangle", 81)])
out = ["/* made by tools/make_samples.py: CC0 recordings (assets/samples-cc0/ATTRIBUTION.txt), IMA ADPCM */"]
for i, (n, a, c) in enumerate(sets):
    out.append(f"#define SET_{n} {i}u")
out.append("static const uint8_t SET_AT[][2] = {" + ", ".join(f"{{{a}, {c}}}" for _, a, c in sets) + "};")
out.append("static const zone_t ZONES[] = {")
for z in zones:
    out.append("    {%du, %du, %du, %d, %d, %d, %d, %d, %.6ff}," % (z[0], z[1], z[2], z[3], z[4], z[5], z[6], z[7], z[8] / 44100))
out.append("};")
out.append(f"static const uint8_t SMP[{len(data)}] = {{")
for i in range(0, len(data), 40):
    out.append(",".join(map(str, data[i:i + 40])) + ",")
out.append("};")
(ROOT / "app" / "samples.inc").write_text("\n".join(out) + "\n")
print("samples:", len(data), "bytes,", len(zones), "zones", sets)
