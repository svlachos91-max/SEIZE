/* SPDX-License-Identifier: GPL-3.0-only
 * A recorded vocal (mono 16-bit 44100 Hz, raw) into a voice track: voice_tool IN.raw OUT.vce BPM [seconds before it] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice.h"
static vce_t v; static voc_t voc; static vtake_t k;
int main(int c, char **a)
{
    FILE *f = fopen(a[1], "rb"); int16_t s[32]; float x[32], car[32] = {0}, out[32]; double bpm = atof(a[3]), tpS = bpm * 192 / 60, off = c > 4 ? atof(a[4]) : 0; uint32_t n = 0, fr = 0;
    const uint16_t step = (uint16_t)(tpS / VCE_HZ * 64 + .5);
    vce_new(&v); voc_init(&voc); vce_take(&k);
    while (fread(s, 2, 32, f) == 32) {
        for (int i = 0; i < 32; i++) x[i] = s[i] / 32768.f;
        voc_process(&voc, car, x, out, 32, 1, 4); n += 32;
        if ((n / 44100.0) * tpS >= (double)fr * step / 64) { double t = (double)fr * step / 64 + off * tpS; fr++; if (t >= 0 && !vce_put(&v, &k, (uint32_t)t, step, &voc)) { printf("plein a %.1f s\n", n / 44100.0); break; } }
    }
    vce_done(&v); v.sum = vce_sum(&v);
    printf("%u morceaux, %u moments (%.1f s), %u octets, bon %d\n", v.nseg, v.nfr, v.nfr / VCE_HZ, vce_bytes(&v), vce_ok(&v));
    f = fopen(a[2], "wb"); fwrite(&v, 1, vce_bytes(&v), f); fclose(f); return 0;
}
