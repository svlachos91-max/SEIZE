#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""app/samples.inc from assets/samples-cc0, with SLOOP's own preparation of them (tools/sloop_samples.py)."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
import sloop_samples as S
from sampleio import ima_encode, key_split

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
first = len(zones)
src = S.gm_kit_sources(True)
for role, path in src.items():
    if path.parent.name != "KIT" or role not in S.GM_KIT:
        continue
    rate = S.GM_RATE.get(role, S.TR)
    smp = S.gm_kit_entry(role, path, rate)
    at = len(zones)
    add(smp, None, 60, 0, 0, rate)
    base = zones.pop()
    for lo, hi, root in S.GM_KIT[role]:
        zones.append(base[:5] + (root, lo, hi, rate))
sets.append(("KIT", first, len(zones) - first))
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
