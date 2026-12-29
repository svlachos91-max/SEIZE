/* SPDX-License-Identifier: GPL-3.0-only
 * The FM-1's own ear for the web page: a sound file through the same vocoder analysis (app/vocoder.c, app/voice.c).
 * tools/make_wasm.sh -> docs/midi/voicewasm.js */
#include "voice.h"
#define K __attribute__((used, visibility("default")))
static vce_t v; static voc_t voc; static vtake_t k; static float in[4096]; static double tps, off; static uint32_t n, fr; static uint16_t step; static int full;
K float *vin(void) { return in; }
K uint8_t *vout(void) { return (uint8_t *)&v; }
K void vstart(double bpm, double sec)
{
    uint32_t i;
    for (i = 0; i < sizeof v; i++) ((uint8_t *)&v)[i] = 0;
    tps = bpm * 192 / 60; off = sec * tps; n = fr = 0; full = 0; step = (uint16_t)(tps / VCE_HZ * 64 + .5);
    vce_new(&v); voc_init(&voc); vce_take(&k);
}
K int vfeed(uint32_t m)                 /* samples at 44100 Hz, a multiple of 32; 0 = full */
{
    static float car[32], out[32];
    uint32_t i;
    for (i = 0; i + 32 <= m && !full; i += 32) {
        double t;
        voc_process(&voc, car, in + i, out, 32, 1, 4);
        n += 32;
        t = (double)fr * step / 64;
        if (n / 44100.0 * tps < t) continue;
        fr++;
        t += off;
        if (t >= 0 && !vce_put(&v, &k, (uint32_t)t, step, &voc)) full = 1;
    }
    return !full;
}
K uint32_t vend(void) { vce_done(&v); v.sum = vce_sum(&v); return v.nfr ? vce_bytes(&v) : 0; }
K uint32_t vframes(void) { return v.nfr; }
