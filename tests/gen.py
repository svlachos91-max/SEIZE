#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""tests/out/speech.wav: something like speech (syllables of moving formants, pauses, a little noise), and tests/out/monkey.txt:
2500 random actions on every page."""
import math
import random
import struct
import wave
from pathlib import Path

out = Path(__file__).parent / "out"
random.seed(7)
SR = 44100
w = wave.open(str(out / "speech.wav"), "wb")
w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
data, ph = bytearray(), 0.0
for syl in range(48):
    f1, f2, talk = random.choice([300, 450, 700]), random.choice([900, 1400, 2200]), syl % 12 < 8
    for i in range(SR // 4):
        t = i / (SR / 4)
        ph += 130 / SR
        x = random.gauss(0, 0.0006)
        if talk:
            p = (ph % 1) / 130
            x += 0.3 * math.sin(math.pi * t) * (math.sin(2 * math.pi * f1 * p) * math.exp(-p * 300) + 0.6 * math.sin(2 * math.pi * f2 * p) * math.exp(-p * 400))
        v = int(max(-1, min(1, x)) * 32000)
        data += struct.pack("<hh", v, v)
w.writeframes(bytes(data))
btn = ["HOME", "EDIT", "ENV", "ENV", "ENV", "GLO", "LFO", "FX", "FX", "FX", "SEQ", "ARP", "SEL", "PLAY", "REC", "OCT-", "OCT+"]
l = ["wait 900", "usb_play speech.wav"]
for _ in range(2500):
    r = random.random()
    if r < 0.45: l.append(f"turn {random.choice(['K1', 'K2', 'K3', 'K4', 'SELECT', 'ALGO', 'PRESET'])} {random.choice([-5, -2, -1, 1, 2, 5])} 5")
    elif r < 0.7: k = random.randrange(27); l += [f"key {k} down 100 40", f"wait {random.randrange(5, 60)}", f"key {k} up"]
    elif r < 0.97: l.append(f"tap {random.choice(btn)}")
    else: b = random.choice(["REC", "SEL", "SEQ", "PLAY"]); l += [f"press {b}", "wait 1100", f"release {b}"]
    l.append(f"wait {random.randrange(1, 50)}")
l += ["press PLAY", "wait 800", "release PLAY", "wait 500", "expect playing 0"]
(out / "monkey.txt").write_text("\n".join(l) + "\n")
