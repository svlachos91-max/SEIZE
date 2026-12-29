/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE: a song of 16 MIDI tracks, kept as one time-ordered list of events. Integer only, no platform calls: the caller
 * holds the audio interrupt out while it changes a song that plays. */
#pragma once
#include <stdint.h>

#define PPQ 192u                        /* ticks a quarter note */
#define BAR (PPQ * 4u)
#define NTRK 16u
#define MAX_EV 12000u
#define MAX_TICK 0xFFFFFu               /* 1365 bars */
#define UNDO_EV 2400u
#define SR 44100u

enum { EV_NOTE = 0, EV_CC, EV_BEND };   /* CC: note = its number, vel = its value; BEND: len = 0..16383 */
typedef struct {
    uint32_t a;                         /* tick << 12 | track << 8 | velocity */
    uint16_t len;                       /* ticks */
    uint8_t note, kind;
} ev_t;
#define EV_T(e) ((e)->a >> 12)
#define EV_TRK(e) (((e)->a >> 8) & 15u)
#define EV_VEL(e) ((e)->a & 127u)
#define EV_A(t, trk, vel) (((uint32_t)(t) << 12) | ((uint32_t)(trk) << 8) | (uint32_t)(vel))

/* A track's own sound: 20 settings of 0..100 (the waves, the second one's semitones: plain numbers), made of a sound of the
 * library as soon as one is turned. */
enum { P_W1, P_W2, P_MIX, P_ST, P_UNI, P_FM, P_NOISE, P_DRV, P_CUT, P_RES, P_ENV, P_FD, P_A, P_D, P_S, P_R, P_VIB, P_RATE, P_LF, P_GLD, NPAR };
#define NDRM 16u                        /* the sounds of a kit: kick snare clap hat .. */
typedef struct { uint8_t kit; int8_t tune, decay, level; } dedit_t;    /* kit 0: the track's, k + 1: kit k's; -12..12, -50..50 */
typedef struct {
    char name[9];
    uint8_t inst;                       /* synth.h */
    uint8_t vol, pan, rev, dly, cho;    /* 0..100; pan 50 = middle */
    uint8_t bright, atk, rel;           /* 0..100, 50 = as the sound is */
    uint8_t out;                        /* MIDI out: 0 off, 1..16 */
    uint8_t tight;                      /* 0..100 %: how far its notes are pulled to the grid when played */
    uint8_t mute;
    uint8_t sing;                       /* 0..100: how much of it says the words (the vocoder) */
    uint8_t own;                        /* p is its sound, not the library's */
    uint8_t p[NPAR];
    dedit_t drm[NDRM];
} trk_t;
#define TRK_V1 21u                      /* bytes a track, in a song of 0.1 */
#define TRK_V2 (TRK_V1 + 2u + NPAR)     /* then the drums that were changed */

typedef struct {
    char name[17];
    uint16_t bpm10;                     /* tenths */
    uint8_t loop, grid, click;
    uint8_t room, dtime, dfb;           /* 0..100, 0..DT_N-1, 0..100 */
    uint8_t vsrc, vlev, vshift;         /* the voice: VS_*, 0..100, semitones + 12 */
    int8_t veq[4];                      /* dB */
    uint32_t loop_a, loop_n;            /* ticks */
    trk_t trk[NTRK];
    uint32_t n;
    uint32_t gen;                       /* changes with the notes: what draws them keeps a picture until then */
    ev_t ev[MAX_EV];
} song_t;

enum { VS_REC, VS_LIVE, VS_ROBOT, NVS };
enum { GRID_N = 7 };
extern const uint16_t GRID_T[GRID_N];   /* ticks */
extern const char *const GRID_NAME[GRID_N];

void song_new(song_t *s);
uint32_t song_find(const song_t *s, uint32_t t);        /* the first event at or after tick t */
uint32_t song_end(const song_t *s);                     /* the last note's end, up to a whole bar; 0 = empty */
int song_add(song_t *s, uint32_t t, uint32_t trk, uint8_t kind, uint8_t note, uint8_t vel, uint32_t len);   /* its index, -1 full */
void song_del(song_t *s, uint32_t i);
int32_t song_at(const song_t *s, uint32_t trk, uint32_t t, uint32_t w, int32_t note);   /* the note sounding in [t, t + w); note -1: any */
int32_t song_next(const song_t *s, uint32_t trk, uint32_t t, int dir);
uint32_t song_clear(song_t *s, uint32_t trk, uint32_t t0, uint32_t t1);  /* a track's events that start in [t0, t1) */
uint32_t song_count(const song_t *s, uint32_t trk);
uint32_t song_eff(const song_t *s, const ev_t *e);      /* when it is played */

/* One track's notes, kept before a change; undo puts them back, and again is redo. */
void undo_keep(song_t *s, uint32_t trk);
int undo_swap(song_t *s);                               /* the track, -1 nothing to undo */
void undo_none(void);

/* A song as bytes, for the flash and the computer. put gets them in order. */
typedef void (*song_put_t)(void *ctx, uint8_t b);
void song_pack(const song_t *s, song_put_t put, void *ctx);
int song_unpack(song_t *s, const uint8_t *p, uint32_t n);       /* 1 = a whole, sane song; else s is a new one */
int song_peek(const uint8_t *p, char name[17]);                 /* 1 = a song is there */
uint32_t song_bytes(const song_t *s);
uint32_t song_scan(const uint8_t *p, uint32_t cap, uint32_t *tag);      /* its length, 0 = no whole song; tag: its checksum */
