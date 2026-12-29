/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE's voice track: what somebody said or sang, as the vocoder heard it (its bands' levels, 9 bytes a moment, some 46 a
 * second), kept against the song's bars; silence takes no room. The notes of the tracks that sing give it its pitch. */
#pragma once
#include <stdint.h>
#include "vocoder.h"

#define VCE_MAGIC 0x31565A53u           /* "SZV1" */
#define VCE_SEG 64u
#define VCE_FRAMES 4500u                /* 98 seconds of voice */
#define VCE_FB 9u
#define VCE_HZ 46.0f
typedef struct { uint32_t t; uint16_t at, n, step, zero; } vseg_t;      /* from tick t: n frames, step / 64 ticks apart */
typedef struct {
    uint32_t magic, tag, sum;           /* tag: the checksum of the song it belongs to */
    uint16_t nseg, nfr;
    vseg_t seg[VCE_SEG];                /* in time order, none over another */
    uint8_t f[VCE_FRAMES * VCE_FB];
} vce_t;
#define VCE_HEAD (16u + VCE_SEG * 12u)
static inline uint32_t vce_bytes(const vce_t *v) { return VCE_HEAD + ((uint32_t)v->nfr * VCE_FB + 3u) / 4u * 4u; }

void vce_new(vce_t *v);
uint32_t vce_sum(const vce_t *v);
int vce_ok(const vce_t *v);             /* whole and sane; (only what is really there is read) */
int vce_head_ok(const vce_t *v);        /* its first VCE_HEAD bytes alone */
/* Two frames around a moment and how far between them; 0 = silence then. */
int vce_at(const vce_t *v, float tick, const uint8_t **a, const uint8_t **b, float *t);
void vce_erase(vce_t *v, uint32_t t0, uint32_t t1);     /* what is said in [t0, t1); the caller keeps the audio out */
/* A take: vce_put at every frame's time, in order (silent ones too). 0 = no room. */
typedef struct { uint32_t seg; uint32_t quiet; uint8_t open; } vtake_t;
void vce_take(vtake_t *k);
int vce_put(vce_t *v, vtake_t *k, uint32_t tick, uint16_t step, const voc_t *voc);
void vce_done(vce_t *v);                /* sorts it and frees what was erased */
void vce_pack(const voc_t *voc, uint8_t f[VCE_FB]);
void vce_play(voc_t *voc, const uint8_t *a, const uint8_t *b, float t);
