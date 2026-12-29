/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "song.h"
#include "synth.h"
static song_t a, b;
static uint8_t buf[200000];
static uint32_t bn;
static void put(void *c, uint8_t x) { (void)c; buf[bn++] = x; }
static int fails;
#define OK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static int sorted(const song_t *s) { for (uint32_t i = 1; i < s->n; i++) if (EV_T(&s->ev[i]) < EV_T(&s->ev[i - 1])) return 0; return 1; }
int main(void)
{
    uint32_t i, n0;
    _Static_assert(sizeof(trk_t) == TRK_V2 + 4 * NDRM, "trk_t");
    song_new(&a);
    OK(song_end(&a) == 0 && a.n == 0);
    srand(1);
    for (i = 0; i < 9000; i++)
        OK(song_add(&a, (uint32_t)rand() % 120000u, (uint32_t)rand() % 16u, i % 50 ? EV_NOTE : EV_CC, (uint8_t)(rand() % 128), (uint8_t)(1 + rand() % 127), 1u + (uint32_t)rand() % 900u) >= 0);
    OK(sorted(&a) && a.n == 9000);
    strcpy(a.trk[3].name, "BASS"); strcpy(a.name, "TEST"); a.trk[3].out = 16; a.bpm10 = 1319;
    song_pack(&a, put, 0);
    OK(bn == song_bytes(&a));
    OK(song_unpack(&b, buf, bn) && b.n == a.n && !memcmp(a.ev, b.ev, a.n * sizeof(ev_t)) && !strcmp(b.trk[3].name, "BASS") && b.bpm10 == 1319);
    OK(!song_unpack(&b, buf, bn - 1) && b.n == 0);
    for (i = 0; i < 300; i++) { uint32_t k = (uint32_t)rand() % bn; buf[k] ^= 0x41; OK(!song_unpack(&b, buf, bn)); buf[k] ^= 0x41; }
    /* undo, redo */
    song_unpack(&b, buf, bn);
    n0 = song_count(&a, 5);
    undo_keep(&a, 5);
    OK(song_clear(&a, 5, 0, 0xFFFFFFFFu) == n0 && song_count(&a, 5) == 0);
    song_add(&a, 777, 5, EV_NOTE, 60, 100, 48);
    OK(undo_swap(&a) == 5 && song_count(&a, 5) == n0 && sorted(&a));
    OK(undo_swap(&a) == 5 && song_count(&a, 5) == 1 && a.n == 9000 - n0 + 1 && sorted(&a));
    /* find, at, tight */
    song_new(&a);
    song_add(&a, 100, 2, EV_NOTE, 64, 90, 200);
    song_add(&a, 50, 1, EV_NOTE, 64, 90, 5000);
    OK(song_at(&a, 2, 96, 48, 64) == 1 && song_at(&a, 2, 240, 48, -1) == 1 && song_at(&a, 2, 288, 48, -1) == -1 && song_at(&a, 2, 96, 48, 65) == -1);
    OK(song_next(&a, 2, 0, 1) == 1 && song_next(&a, 2, 100, 1) == -1 && song_next(&a, 1, 100, -1) == 0);
    OK(song_eff(&a, &a.ev[1]) == 100); a.trk[2].tight = 100; OK(song_eff(&a, &a.ev[1]) == 96); a.trk[2].tight = 50; OK(song_eff(&a, &a.ev[1]) == 98);
    OK(song_end(&a) == 7 * BAR);
    /* a track's own sound, a kit's drums, the voice's settings; the length of a song in a bigger space */
    song_new(&a); a.trk[4].own = 1; a.trk[4].p[P_CUT] = 33; a.trk[4].sing = 70; a.trk[9].inst = INST_KIT + 5; a.trk[9].drm[3].kit = 7; a.trk[9].drm[3].tune = -5; a.trk[9].drm[15].level = 40;
    a.vsrc = 1; a.vshift = 20; a.veq[2] = -7; song_add(&a, 5000, 4, EV_NOTE, 60, 100, 48);
    bn = 0; song_pack(&a, put, 0); memset(buf + bn, 0xFF, 5000);
    { uint32_t tag = 0; OK(song_scan(buf, 65000, &tag) == bn && !memcmp(&tag, buf + bn - 4, 4)); buf[90] ^= 1; OK(!song_scan(buf, 65000, &tag)); buf[90] ^= 1; }
    OK(song_unpack(&b, buf, 65000) && !memcmp(a.trk, b.trk, sizeof a.trk) && b.vsrc == 1 && b.vshift == 20 && b.veq[2] == -7);
    /* a song of 0.1 */
    { FILE *f = fopen("tests/demo_v1.bin", "rb"); bn = (uint32_t)fread(buf, 1, sizeof buf, f); fclose(f); }
    OK(song_unpack(&b, buf, bn) && b.n == 8002 && !strcmp(inst_name(b.trk[0].inst), "LIVE KIT") && !strcmp(inst_name(b.trk[8].inst), "STRINGS") && b.vlev == 60 && !b.trk[3].own);
    OK(song_scan(buf, sizeof buf, 0) == bn);
    printf(fails ? "song: %d FAILED\n" : "song: all ok\n", fails);
    return fails != 0;
}
