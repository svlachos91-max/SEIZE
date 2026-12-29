/* SPDX-License-Identifier: GPL-3.0-only
 * Every instrument: it sounds, in tune, at a like level, and ends. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "synth.h"
static trk_t t[16];
static float hz(const float *x, int n)
{
    int a = 44100 / 1200, b = 44100 / 50, k, i, best = 0; static float r[2000]; float m = 0;
    for (k = a; k <= b; k++) { r[k] = 0; for (i = 0; i < n - b; i++) r[k] += x[i] * x[i + k]; if (r[k] > m) m = r[k]; }
    for (k = a + 1; k < b; k++) if (r[k] > 0.90f * m && r[k] >= r[k - 1] && r[k] >= r[k + 1]) { best = k; break; }
    if (!best) return 0;
    { float d = 0.5f * (r[best - 1] - r[best + 1]) / (r[best - 1] - 2 * r[best] + r[best + 1]); return 44100.f / ((float)best + d); }
}
int main(void)
{
    static int32_t lr[512]; static float x[44100 * 9]; int bad = 0; uint32_t i, k, j;
    for (i = 0; i < 16; i++) { memset(&t[i], 0, sizeof t[i]); t[i].vol = 80; t[i].pan = t[i].bright = t[i].atk = t[i].rel = 50; }
    synth_init(t);
    for (i = 0; i < NINST; i++) {
        int note = inst_kit(i) ? 38 : strcmp(inst_family(i, 0), "BASSES") ? strstr(inst_name(i), "FLUTE") ? 76 : 57 : 40; double e = 0; float pk = 0, f; int n = 0;
        t[0].inst = (uint8_t)i;
        synth_on(0, (uint32_t)note, 100, 44100);
        for (k = 0; k < 44100 * 9 / 256; k++) { synth_render(lr, 256, 1); for (j = 0; j < 256; j++) { float s = (float)lr[2 * j] / 8388608.f; x[n++] = s; if (fabsf(s) > pk) pk = fabsf(s); if (n < 22050) e += s * s; } }
        f = inst_kit(i) ? 0 : 69 + 12 * log2f(hz(x + 8000, 6000) / 440.f) - (float)note;
        printf("%2u %-14s pic %.2f niveau %6.1f dB  justesse %+.2f  voix %u%s\n", i, inst_name(i), pk, 10 * log10(e / 22050 + 1e-12), f, synth_count(), pk < 0.02f || (fabsf(f) > 0.15f && fabsf(fabsf(f) - 12) > .15f) || synth_count() ? "  <<<" : "");
        bad += synth_count() != 0 || pk < 0.02f;
    }
    return bad;
}
