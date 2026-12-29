/* SPDX-License-Identifier: GPL-3.0-only
 * A song through the engine alone, into a WAV: play SONG.bin OUT.wav [track, 0 = all] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "synth.h"
static song_t s; static uint8_t b[200000];
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"); uint32_t n = (uint32_t)fread(b, 1, sizeof b, f), i = 0, pos, only = c > 3 ? (uint32_t)atoi(v[3]) : 0, k, mxv = 0, hist[33] = {0}, tot = 0; double fr = 0; int32_t lr[512]; float pk = 0; double e = 0, tb;
    fclose(f);
    if (!song_unpack(&s, b, n)) return printf("bad song\n"), 1;
    synth_init(s.trk); synth_fx(s.room, (uint32_t)(44100.0 * 600 / s.bpm10 * 0.75), s.dfb);
    tb = 44100.0 * 600 / s.bpm10 / PPQ;
    f = fopen(v[2], "wb"); { uint32_t L = (uint32_t)((double)song_end(&s) * tb) / 256 * 256 * 4, h[11] = {0x46464952, 36 + L, 0x45564157, 0x20746d66, 16, 0x20001, 44100, 176400, 0x100004, 0x61746164, L}; fwrite(h, 4, 11, f);
    for (pos = 0; pos < L / 4; pos += 256) {
        fr = (double)(pos + 256) / tb;
        for (; i < s.n && EV_T(&s.ev[i]) < fr; i++) if (!only || EV_TRK(&s.ev[i]) == only - 1) synth_on(EV_TRK(&s.ev[i]), s.ev[i].note, EV_VEL(&s.ev[i]), (uint32_t)(s.ev[i].len * tb) + 1);
        synth_render(lr, 256, 1); k = synth_count(); hist[k]++; tot++; if (k > mxv) mxv = k;
        for (k = 0; k < 512; k++) { float x = (float)lr[k] / 8388608.f; int16_t q = (int16_t)(x * 32767); if (fabsf(x) > pk) pk = fabsf(x); e += x * x; fwrite(&q, 2, 1, f); }
    } }
    printf("%-9s pic %.2f, %.1f dB, voix max %u, a 32 voix %.1f %% du temps\n", only ? s.trk[only - 1].name : "TOUT", pk, 10 * log10(e / (tot * 512.0)), mxv, 100.0 * hist[32] / tot);
    fclose(f); return 0;
}
