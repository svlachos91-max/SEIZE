/* SPDX-License-Identifier: GPL-3.0-only
 * A song with its voice into a WAV, through the app's own words(): sing SONG.bin VOICE.vce OUT.wav [track, 0 = all] [from s] [to s] */
#define PLAT_POOL

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "fastmath.h"
#include "song.h"
#include "synth.h"
#include "voice.h"
static song_t song; static uint8_t b[200000]; static uint32_t pos, acc; static int playing = 1, count_in; static uint8_t dirty;
static struct { int page; } ui; enum { PG_VOICE = 99 };
static uint32_t plat_lock(void) { return 0; } static void plat_unlock(uint32_t f) { (void)f; } static void app_say(const char *a, const char *c) { (void)a; (void)c; }
static const int32_t *plat_usb_audio_in(void) { return 0; } static void plat_usb_audio_route(int on) { (void)on; }
#include "words.inc"
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"); uint32_t n = (uint32_t)fread(b, 1, sizeof b, f), i = 0, p, only = c > 4 ? (uint32_t)atoi(v[4]) : 0, k; int32_t lr[512]; float pk = 0, vp = 0; double e = 0, tb; uint32_t from, to, m = 0;
    fclose(f); if (!song_unpack(&song, b, n)) return printf("bad song\n"), 1;
    words_init(); f = fopen(v[2], "rb"); if (f) { fread(&vce, 1, sizeof vce, f); fclose(f); } printf("voix bonne %d\n", vce_ok(&vce));
    tb = 44100.0 * 600 / song.bpm10 / PPQ; from = c > 5 ? (uint32_t)(atof(v[5]) * 44100) : 0; to = c > 6 ? (uint32_t)(atof(v[6]) * 44100) : (uint32_t)(song_end(&song) * tb);
    synth_init(song.trk); synth_fx(song.room, (uint32_t)(144 * tb), song.dfb);
    f = fopen(v[3], "wb"); { uint32_t L = (to - from) / 256 * 256 * 4, h[11] = {0x46464952, 36 + L, 0x45564157, 0x20746d66, 16, 0x20001, 44100, 176400, 0x100004, 0x61746164, L}; fwrite(h, 4, 11, f);
    for (i = song_find(&song, (uint32_t)(from / tb)), p = from; p + 256 <= to; p += 256) {
        double fr = (double)(p + 256) / tb; pos = (uint32_t)(p / tb); acc = (uint32_t)((p / tb - pos) * (SR * 600));
        for (; i < song.n && EV_T(&song.ev[i]) < fr; i++) if (!only || EV_TRK(&song.ev[i]) == only - 1) synth_on(EV_TRK(&song.ev[i]), song.ev[i].note, EV_VEL(&song.ev[i]), (uint32_t)(song.ev[i].len * tb) + 1);
        words_in(256); synth_voices(0, 256); synth_voices(1, 256); words(256); synth_mix(lr, 256, 1);
        for (k = 0; k < 256; k++) if (fabsf(synth_voc[k]) > vp) vp = fabsf(synth_voc[k]); else if (synth_voc[k] != synth_voc[k]) { printf("NaN a %.2f s\n", p / 44100.); return 1; }
        for (k = 0; k < 512; k++) { float x = (float)lr[k] / 8388608.f; int16_t q = (int16_t)(x * 32767); if (fabsf(x) > pk) pk = fabsf(x); e += x * x; m++; fwrite(&q, 2, 1, f); }
    } }
    printf("pic %.2f, %.1f dB, voix %.3f\n", pk, 10 * log10(e / m), vp); fclose(f); return 0;
}
