/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE's sound: 32 voices shared by 16 tracks, wavetables and small CC0 samples, two drum kits, chorus, delay, reverb. */
#pragma once
#include <stdint.h>
#include "song.h"
#include "insts.h"                      /* INST_KIT: this one and the next are drum kits */

#define NVOX 32u
const char *inst_name(uint32_t i);
const char *inst_family(uint32_t i, uint32_t *first);   /* first: the family's first sound */
const char *wave_name(uint32_t w);
int32_t wave_at(uint32_t w, uint32_t i);         /* its shape, 0..255 */
#define NWAVES 21u                      /* what WAVE 1 can be: waves, then recordings; WAVE 2: the first 14 */
#define NOSC 14u
static inline int inst_kit(uint32_t i) { return i >= INST_KIT; }
uint32_t inst_sings(uint32_t i);        /* a vocoder's sound: what SING is for it */
uint32_t inst_v1(uint32_t i);           /* a sound's number in a song of 0.1 -> now */
void inst_params(uint32_t i, uint8_t p[NPAR]);
const char *drum_name(uint32_t note);
uint32_t drum_lane(uint32_t note);      /* 0..15, song.h's drm[] */
extern const char *const DRUM_LANE[NDRM];
#define KIT_NAME(k) inst_name(INST_KIT + (k))

void synth_init(const trk_t *tracks);
void synth_patch(uint32_t trk);          /* its sound was changed: heard at once, by the notes that sound too */
void synth_fx(uint32_t room, uint32_t delay_samples, uint32_t fb);      /* 0..100, samples, 0..100 */
/* len: samples until it is let go; 0 = until synth_off */
void synth_on(uint32_t trk, uint32_t note, uint32_t vel, uint32_t len);
void synth_off(uint32_t trk, uint32_t note);            /* the ones without a length */
void synth_quiet(uint32_t trk);                         /* a track's voices let go; NTRK: all */
void synth_cut(void);                                   /* all silent now */
void synth_cc(uint32_t trk, uint32_t cc, uint32_t val);
void synth_bend(uint32_t trk, uint32_t v14);
void synth_ctl_reset(void);
void synth_render(int32_t *lr, uint32_t n, float gain); /* n <= 256; the audio interrupt */
/* For two cores: the voices in two halves, each into its own mix. */
void synth_voices(uint32_t half, uint32_t n);
void synth_mix(int32_t *lr, uint32_t n, float gain);
/* The vocoder's two ends: what the singing tracks play (the last block), and the words made of it, for the next mix. */
#ifdef PLAT_HOST
#define SYNTH_NMAX 256u
#else
#define SYNTH_NMAX 128u
#endif
extern float synth_car[SYNTH_NMAX], synth_voc[SYNTH_NMAX];
extern volatile uint8_t synth_singing;  /* a track sings */
extern float synth_voc_rev;
void synth_limit(uint32_t voices);                      /* fewer voices when the chip cannot keep up */
extern volatile float synth_level[NTRK];                /* a peak for the meters; the screen lets it fall */
uint32_t synth_count(void);
uint32_t synth_keys(uint32_t trk, int32_t base);        /* a track's sounding notes as the 27 keys from note base */
