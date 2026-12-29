/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's own ear for the web page: a sound file through the same vocoder analysis (app/vocoder.c, app/voice.c).
 * tools/make_wasm.sh -> docs/midi/voicewasm.js */
#include "listen.h"
#define K __attribute__((used, visibility("default")))
static float in[4096];
K float *vin(void) { return in; }
K uint8_t *vout(void) { return (uint8_t *)&v; }
K void vmap(double sec, double tick) { if (nmap < NMAP) { msec[nmap] = sec; mtick[nmap++] = tick; } }
K void vclear(void) { nmap = 0; }
K void vstart(double rate) { l_start(rate); }
K int vfeed(uint32_t m) { uint32_t i; for (i = 0; i + 32 <= m && !full; i += 32) l_feed(in + i); return !full; }
K uint32_t vend(void) { return l_end(); }
K uint32_t vframes(void) { return v.nfr; }
