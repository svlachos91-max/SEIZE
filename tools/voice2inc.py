#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A voice track's bytes as C: voice2inc.py IN.vce OUT.inc"""
import sys
d = open(sys.argv[1], "rb").read()
with open(sys.argv[2], "w") as f:
    f.write("/* The words of the demo song: the vocal of Just to be (Stephane Vlachos), as levels of 16 bands. tools/make_demo.sh */\n")
    f.write(f"static const uint8_t DEMO_VOICE[{len(d)}] = {{\n" + "\n".join(",".join(map(str, d[i:i + 40])) + "," for i in range(0, len(d), 40)) + "\n};\n")
