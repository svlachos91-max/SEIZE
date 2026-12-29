/* SPDX-License-Identifier: GPL-3.0-only
 * A recording into a voice track, shared by the web page (voice_wasm.c) and tests/voice_tool.c. The song's ticks come from a
 * list of (second, tick) points, so that the words stay on their notes when the tempo moves. Where the voice is too long
 * for 46 moments a second, fewer. */
#include "voice.h"
#define NMAP 4096
#define LATE 0.020                       /* seconds: what the analysis and the glides take, given back */
static double msec[NMAP], mtick[NMAP]; static int nmap;
static vce_t v; static voc_t voc; static vtake_t k; static double hz; static uint32_t n, fr; static int full;
static double to_tick(double s)
{
    int a = 0, b = nmap - 1;
    while (b - a > 1) { int m = (a + b) / 2; if (msec[m] <= s) a = m; else b = m; }
    return mtick[a] + (s - msec[a]) * (mtick[b] - mtick[a]) / (msec[b] - msec[a]);
}
static void l_start(double rate)
{
    uint32_t i;
    for (i = 0; i < sizeof v; i++) ((uint8_t *)&v)[i] = 0;
    hz = rate; n = fr = 0; full = 0;
    vce_new(&v); voc_init(&voc); vce_take(&k);
}
static void l_feed(const float *x)      /* 32 samples */
{
    static float car[32], out[32];
    double s, t;
    voc_process(&voc, car, x, out, 32, 1, 4);
    n += 32;
    s = n / 44100.0;
    if (full || s < fr / hz) return;
    t = to_tick(fr / hz - LATE);
    if (k.open) {                       /* the tempo moved: a new piece, before it is heard */
        const vseg_t *g = &v.seg[k.seg];
        const double due = g->t + (double)g->n * g->step / 64, d = t - due;
        if ((d > 9 || d < -9) && v.nseg < VCE_SEG - 8u) k.open = 0;
    }
    if (t >= 0 && !vce_put(&v, &k, (uint32_t)(t + .5), (uint16_t)((to_tick(fr / hz - LATE + 1) - t) / hz * 64 + .5), &voc)) full = 1;
    fr++;
}
static uint32_t l_end(void) { vce_done(&v); v.sum = vce_sum(&v); return v.nfr ? vce_bytes(&v) : 0; }
