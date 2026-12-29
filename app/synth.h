/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE's sound: 32 voices shared by 16 tracks, wavetables and small CC0 samples, two drum kits, chorus, delay, reverb. */
#pragma once
#include <stdint.h>
#include "song.h"

#define NVOX 32u
#define INST_KIT 25u                    /* this one and the next are drum kits */
#define NINST 27u
extern const char *const INST_NAME[NINST];
static inline int inst_kit(uint32_t i) { return i >= INST_KIT; }
const char *drum_name(uint32_t note);

void synth_init(const trk_t *tracks);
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
void synth_limit(uint32_t voices);                      /* fewer voices when the chip cannot keep up */
extern volatile float synth_level[NTRK];                /* a peak for the meters; the screen lets it fall */
uint32_t synth_count(void);
uint32_t synth_keys(uint32_t trk, int32_t base);        /* a track's sounding notes as the 27 keys from note base */
