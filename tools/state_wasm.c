/* SPDX-License-Identifier: GPL-3.0-only
 * LZFSE (Apple, BSD-3-Clause, tools/lzfse) for the web page: the RemoteFM1 app's states are packed with it.
 * tools/make_wasm.sh -> docs/midi/statewasm.js */
#include "lzfse/lzfse.h"
#define K __attribute__((used, visibility("default")))
static unsigned char a[0x100000], b[0x110000], w[0x100000];
K unsigned char *za(void) { return a; }
K unsigned char *zb(void) { return b; }
K unsigned zpack(unsigned n) { return lzfse_encode_scratch_size() > sizeof w ? 0 : (unsigned)lzfse_encode_buffer(b, sizeof b, a, n, w); }
K unsigned zopen(unsigned n) { return lzfse_decode_scratch_size() > sizeof w ? 0 : (unsigned)lzfse_decode_buffer(a, sizeof a, b, n, w); }
