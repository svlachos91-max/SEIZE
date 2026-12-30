#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""app/qr.inc: the web page's address as a QR code (needs segno)."""
from pathlib import Path
import segno
URL = "HTTPS://SVLACHOS91-MAX.GITHUB.IO/SEIZE/"         # capitals: a smaller code
q = segno.make(URL, error="l", boost_error=False, micro=False)
m = [list(r) for r in q.matrix]
n = len(m)
(Path(__file__).resolve().parents[1] / "app/qr.inc").write_text(f"/* made by tools/make_qr.py: {URL} */\n#define QR_N {n}\nstatic const uint32_t QR[QR_N] = {{" + ", ".join(f"0x{sum(v << i for i, v in enumerate(r)):X}u" for r in m) + "};\n")
print(n, q.designator)
