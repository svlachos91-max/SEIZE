/* SPDX-License-Identifier: GPL-3.0-only */
#include "fastmath.h"
#include "synth.h"

#ifdef PLAT_HOST
#define POOL
#else
#define POOL __attribute__((section(".pool")))
#endif
#ifdef __wasm__
#define q_sqrtf(x) __builtin_sqrtf(x)
#else
#define q_sqrtf fm_sqrtf
#endif

typedef struct { uint32_t at, n, ls; int16_t pred; uint8_t idx, root, lo, hi; float rate; } zone_t;
#include "samples.inc"
#include "drums.inc"
#include "presets.inc"

/* ------------------------------------------------------------ wavetables --- */
#define MIPS 8u
#define WLEN 256u
static int16_t wt[NW][MIPS][WLEN + 1u] POOL;    /* mip m: up to 128 >> m harmonics, for notes of about 110 << m Hz */

static float bump(float f, float c, float w) { const float d = (f - c) / w; return 1.0f / (1.0f + d * d); }

static float harm(uint32_t w, uint32_t h, float f)      /* harmonic h of a note whose h-th partial is at f Hz */
{
    const float n = (float)h;
    static const float ORG[10] = {0.0f, 1.0f, 0.8f, 0.5f, 0.35f, 0.0f, 0.28f, 0.0f, 0.2f, 0.0f};
    switch (w) {
    case W_SAW: return 1.0f / n;
    case W_SQUARE: return h & 1u ? 1.0f / n : 0.0f;
    case W_PULSE: return fm_sin_turns(n * 0.18f) / n;
    case W_SINE: return h == 1u ? 1.0f : 0.0f;
    case W_ORGAN: return h < 10u ? ORG[h] : 0.0f;
    case W_TINE: return h == 1u ? 1.0f : h == 2u ? 0.18f : h == 4u ? 0.10f : h == 7u ? 0.05f : h == 14u ? 0.035f : 0.0f;
    case W_STRING: return fm_sin_turns(n * 0.14f) / (n * (1.0f + 0.05f * n)) * 1.5f;
    case W_AH: return (bump(f, 750.0f, 170.0f) + 0.6f * bump(f, 1180.0f, 150.0f) + 0.35f * bump(f, 2650.0f, 260.0f) + 0.10f) / q_sqrtf(n);
    case W_OH: return (bump(f, 440.0f, 140.0f) + 0.5f * bump(f, 860.0f, 130.0f) + 0.16f * bump(f, 2500.0f, 250.0f) + 0.05f) / q_sqrtf(n);
    case W_TRIANGLE: return h & 1u ? (h & 2u ? -1.0f : 1.0f) / (n * n) : 0.0f;
    case W_EE: return (bump(f, 300.0f, 110.0f) + 0.45f * bump(f, 2250.0f, 220.0f) + 0.35f * bump(f, 3000.0f, 260.0f) + 0.05f) / q_sqrtf(n);
    case W_OO: return (bump(f, 330.0f, 120.0f) + 0.22f * bump(f, 780.0f, 130.0f) + 0.05f * bump(f, 2300.0f, 250.0f) + 0.03f) / q_sqrtf(n);
    case W_DIGITAL: return h == 1u ? 1.0f : h == 3u || h == 5u ? 0.35f : h == 8u || h == 11u || h == 16u ? 0.22f : h == 21u ? 0.12f : 0.0f;
    default: return (0.35f + bump(f, 1300.0f, 900.0f)) / n;     /* brass */
    }
}

static void waves(void)
{
    static float x[WLEN];
    uint32_t w, m, h, i;
    for (w = 0u; w < NW; w++)
        for (m = 0u; m < MIPS; m++) {
            const uint32_t top = 128u >> m;
            const float f0 = 110.0f * (float)(1u << m);
            float pk = 1e-6f, g;
            for (i = 0u; i < WLEN; i++) x[i] = 0.0f;
            for (h = 1u; h <= top; h++) {
                const float a = harm(w, h, (float)h * f0) * (h * 2u > top ? 1.5f - (float)h / (float)top : 1.0f);
                const float c = fm_sin_turns((float)h / 256.0f + 0.25f) * 2.0f;
                float y1 = 0.0f, y0 = -fm_sin_turns((float)h / 256.0f);
                if (fm_fabsf(a) < 1e-4f) continue;
                for (i = 0u; i < WLEN; i++) {   /* sin(2 pi h i / 256), by its recurrence */
                    const float y = i ? c * y1 - y0 : 0.0f;
                    if (i) y0 = y1;
                    y1 = y;
                    x[i] += a * y;
                }
            }
            for (i = 0u; i < WLEN; i++) if (fm_fabsf(x[i]) > pk) pk = fm_fabsf(x[i]);
            g = 30000.0f / pk;
            for (i = 0u; i < WLEN; i++) wt[w][m][i] = (int16_t)(x[i] * g);
            wt[w][m][WLEN] = wt[w][m][0];
        }
}

/* ----------------------------------------------------------- instruments --- */
/* A track's sound as it is played: its 20 settings (presets.inc, or the track's own) in the units of the sound. */
typedef struct {
    uint8_t kind;                       /* 0 waves, 1 a recording, 2 a kit of recordings, 3 a synthesised kit */
    uint8_t w1, w2, open;               /* waves; w1 the recordings' set; open: no filter at all */
    uint8_t inst, own;                  /* what it was made of */
    float mix2, det, uni, uinc;         /* the second wave: level, ratio; two more copies: level, how far apart */
    float a, d, s, r;                   /* seconds, level */
    float cut, env, fk, q;              /* Hz, octaves the envelope opens it, its fall a chunk, damping (2 = none) */
    float vib, rate, lf, gld;           /* semitones, turns a chunk, octaves, what is left of a glide after a chunk */
    float fm, drive, noise, gain;
} inst_t;
#define SM 1u
static inst_t ti[NTRK];

const char *inst_name(uint32_t i) { return INST_NAMES[i < NINST ? i : 0u]; }
const char *inst_family(uint32_t i, uint32_t *first)
{
    uint32_t k = sizeof FAMS / sizeof FAMS[0] - 1u;
    while (k && FAMS[k].at > i) k--;
    if (first) *first = FAMS[k].at;
    return FAMS[k].name;
}
const char *wave_name(uint32_t w) { return WAVE_NAMES[w < NW + NSETS ? w : 0u]; }
uint32_t inst_sings(uint32_t i) { return i < NPRE ? PRE[i][NPAR + 1u] : 0u; }
uint32_t inst_v1(uint32_t i) { return INST_V1[i < 27u ? i : 0u]; }
void inst_params(uint32_t i, uint8_t p[NPAR])
{
    uint32_t k;
    for (k = 0u; k < NPAR; k++) p[k] = PRE[i < NPRE ? i : 0u][k];
}

const char *drum_name(uint32_t n)
{
    static const char *const D[47] = {"KICK 2", "KICK", "RIM", "SNARE", "CLAP", "SNARE 2", "TOM 1", "HAT", "TOM 2", "PEDAL HAT",
        "TOM 3", "OPEN HAT", "TOM 4", "TOM 5", "CRASH", "TOM 6", "RIDE", "CHINA", "RIDE BELL", "TAMB", "SPLASH", "COWBELL",
        "CRASH 2", "VIBRASLAP", "RIDE 2", "BONGO 1", "BONGO 2", "CONGA 1", "CONGA 2", "CONGA 3", "TIMBALE 1", "TIMBALE 2",
        "AGOGO 1", "AGOGO 2", "CABASA", "MARACAS", "WHISTLE 1", "WHISTLE 2", "GUIRO 1", "GUIRO 2", "CLAVES", "WOOD 1", "WOOD 2",
        "CUICA 1", "CUICA 2", "TRIANGLE 1", "TRIANGLE 2"};
    return n >= 35u && n < 82u ? D[n - 35u] : "";
}

const char *const DRUM_LANE[NDRM] = {"KICK", "SNARE", "CLAP", "HAT", "OPEN HAT", "LOW TOM", "HIGH TOM", "CRASH", "RIDE", "SHAKER",
    "CONGA", "RIM", "COWBELL", "CLAVE", "KICK 2", "SNARE 2"};
uint32_t drum_lane(uint32_t note) { int32_t s; return ds_lane(note, &s); }

/* ---------------------------------------------------------------- voices --- */
enum { V_OFF, V_ATK, V_DEC, V_REL, V_CUT };
typedef struct {
    volatile uint8_t st;
    uint8_t trk, note, held;            /* held: until synth_off */
    uint8_t ped;                        /* let go, but the pedal holds it */
    const inst_t *in;
    const zone_t *z;
    dsv_t *ds;                          /* a synthesised drum */
    float freq, vel, env, ea, ed, es, er;
    uint32_t left, age;
    uint32_t p1, p2;
    uint32_t p3, p4, c1, c2;            /* the copies; the vocoder's two saws */
    float fe, lp, bp, f;                /* filter envelope and state */
    float vph, vt, fnow;                /* fnow: the pitch on its way (glide) */
    
    /* a sample */
    uint32_t pos;
    int32_t pred, prev;
    int32_t idx;
    float fr;
} vox_t;
static vox_t vox[NVOX];
static uint32_t age;
static uint32_t limit = NVOX;
static const trk_t *trks;
#define NDSV 14u
static dsv_t dsv[NDSV] POOL;
static float last_f[NTRK];
static float bend[NTRK], expr[NTRK];
static uint8_t ped[NTRK];
volatile float synth_level[NTRK];

#define CHUNK 32u
#define NMAX SYNTH_NMAX
typedef struct { float l[NMAX], r[NMAX], rev[NMAX], dly[NMAX], cho[NMAX], car[NMAX]; } bus_t;
float synth_car[NMAX], synth_voc[NMAX], synth_voc_rev;
volatile uint8_t synth_singing;
static bus_t bus[2];
static uint32_t rng[2] = {0x1234567u, 0x7654321u};

static float note_hz(float n) { return 440.0f * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }
static float per_chunk(float sec) { return fm_exp2f(-(float)CHUNK / (44100.0f * 0.2f * (sec + 0.0004f))); }  /* -30 dB in sec */
static const zone_t *zone(uint32_t set, uint32_t note)
{
    const uint8_t *st = SET_AT[set];
    const zone_t *z = 0;
    int32_t best = 1000;
    uint32_t i;
    for (i = st[0]; i < (uint32_t)st[0] + st[1]; i++) {
        const int32_t d = note < ZONES[i].lo ? ZONES[i].lo - (int32_t)note : note > ZONES[i].hi ? (int32_t)note - ZONES[i].hi : 0;
        if (d < best) { best = d; z = &ZONES[i]; }
    }
    return z;
}

static float sec(uint32_t b) { return 0.001f * fm_exp2f((float)b * (13.28771f / 100.0f)); }     /* 1 ms .. 10 s */

void synth_patch(uint32_t trk)
{
    const trk_t *t = &trks[trk & 15u];
    inst_t *o = &ti[trk & 15u];
    const uint32_t n = t->inst < NINST ? t->inst : 0u;
    if (n >= INST_KIT) {
        o->kind = n - INST_KIT < 2u ? 2u : 3u;
        o->w1 = (uint8_t)(n - INST_KIT);
        o->a = 0.0005f; o->d = 9.0f; o->s = 0.0f; o->r = 0.1f;
        o->cut = 9000.0f; o->env = o->lf = o->vib = o->drive = o->noise = o->fm = o->uni = o->gld = 0.0f;
        o->fk = 1.0f; o->q = 1.4f; o->rate = 0.004f;
        o->gain = o->kind == 2u ? 2.2f : 1.9f;
        o->open = 1u;
    } else {
        const uint8_t *p = t->own ? t->p : PRE[n];
        const float u = (float)p[P_UNI];
        o->kind = p[P_W1] >= NW;
        o->w1 = o->kind ? (uint8_t)(p[P_W1] - NW < NSETS ? p[P_W1] - NW : 0u) : p[P_W1];
        o->w2 = p[P_W2] < NW ? p[P_W2] : 0u;
        o->mix2 = (float)p[P_MIX] * 0.01f;
        o->det = fm_exp2f(((float)p[P_ST] - 24.0f + 0.03f + u * 0.0022f) * (1.0f / 12.0f));
        o->uni = u * 0.0085f;
        o->uinc = 0.0016f + u * 0.00011f;
        o->a = sec(p[P_A]); o->d = sec(p[P_D]); o->s = (float)p[P_S] * 0.01f; o->r = sec(p[P_R]);
        o->cut = 60.0f * fm_exp2f((float)p[P_CUT] * (7.05528f / 100.0f));
        o->env = (float)p[P_ENV] * 0.05f;
        o->fk = per_chunk(2.0f * sec(p[P_FD]));
        o->q = 2.0f - (float)p[P_RES] * 0.0185f;
        o->vib = (float)p[P_VIB] * 0.005f;
        o->rate = 0.1f * fm_exp2f((float)p[P_RATE] * (6.90689f / 100.0f)) * (float)CHUNK / 44100.0f;
        o->lf = (float)p[P_LF] * 0.025f;
        o->gld = p[P_GLD] ? per_chunk(0.004f * fm_exp2f((float)p[P_GLD] * 0.07f)) : 0.0f;
        o->fm = (float)p[P_FM] * (float)p[P_FM] * 1.3e-4f;
        o->noise = (float)p[P_NOISE] * (float)p[P_NOISE] * 0.5e-4f;
        o->drive = (float)p[P_DRV] * 0.04f;
        o->gain = (float)PRE[n][NPAR] * 0.01f / q_sqrtf(1.0f + 1.6f * o->uni * o->uni) * (o->drive > 0.0f && o->drive < 1.0f ? 1.0f + 0.6f * (1.0f - o->drive) : 1.0f);
        o->open = p[P_CUT] >= 100u && !p[P_LF];
    }
    o->inst = t->inst;
    o->own = t->own;
}

static void ds_start(vox_t *v, const dsnd_t *d, uint32_t crush, int32_t semi, uint32_t vel, const dedit_t *e)
{
    uint32_t i, k, old = 0u;
    dsv_t *s = 0;
    vox_t *w = 0;
    for (k = 0u; k < NDSV && !s; k++) {         /* one that no note uses, or the oldest */
        for (i = 0u; i < NVOX; i++) if (vox[i].st != V_OFF && vox[i].ds == &dsv[k]) break;
        if (i >= NVOX) s = &dsv[k];
        else if (!w || age - vox[i].age > old) { w = &vox[i]; old = age - vox[i].age; }
    }
    if (!s) { w->st = V_OFF; s = w->ds; }
    ds_on(s, d, crush, semi, vel, e->tune * 16, e->decay / 2);
    v->ds = s;
}

void synth_on(uint32_t trk, uint32_t note, uint32_t vel, uint32_t len)
{
    const trk_t *t = &trks[trk & 15u];
    const inst_t *in = &ti[trk & 15u];
    vox_t *v = 0;
    uint32_t i, busy = 0u;
    float worst = 1e9f;
    const float atk = fm_exp2f(((float)t->atk - 50.0f) * 0.12f), rel = fm_exp2f(((float)t->rel - 50.0f) * 0.09f);
    if (!vel) return;
    if (in->inst != t->inst || in->own != t->own) synth_patch(trk & 15u);
    for (i = 0u; i < NVOX; i++) {
        if (vox[i].st == V_OFF) { if (!v) v = &vox[i]; }
        else busy++;
        /* the same note again on a track: the old one goes, quickly */
        if (vox[i].st != V_OFF && vox[i].st != V_CUT && vox[i].trk == trk && vox[i].note == note) {
            vox[i].st = V_CUT;
            busy--;
        }
        if (in->kind >= 2u && vox[i].st != V_OFF && vox[i].trk == trk && vox[i].note == 46u && (note == 42u || note == 44u))
            vox[i].st = V_CUT;                  /* a hat closes */
    }
    if (!v || busy >= limit) {                  /* the one that will be missed least: let go, then quiet, then old */
        vox_t *w = 0;
        for (i = 0u; i < NVOX; i++) {
            float m;
            if (vox[i].st == V_OFF) continue;
            m = vox[i].env * vox[i].vel * (vox[i].st == V_REL || vox[i].st == V_CUT ? 0.15f : 1.0f)
                * (inst_kit(trks[vox[i].trk].inst) ? 1.6f : 1.0f) + 0.0001f / (float)(1u + age - vox[i].age);
            if (vox[i].st == V_ATK) m += 0.3f;
            if (m < worst) { worst = m; w = &vox[i]; }
        }
        if (!v) v = w;
        else if (w) w->st = V_CUT;
    }
    if (!v) return;
    v->st = V_OFF;
    v->trk = (uint8_t)trk;
    v->note = (uint8_t)note;
    v->held = len ? 0u : 1u;
    v->ped = 0u;
    v->left = len ? len : 0xFFFFFFFFu;
    v->age = ++age;
    v->in = in;
    v->z = 0;
    v->ds = 0;
    v->vel = (0.25f + 0.75f * (float)vel * (1.0f / 127.0f)) * (float)vel * (1.0f / 127.0f);
    v->env = 0.0f;
    v->fe = 1.0f;
    v->lp = v->bp = 0.0f;
    v->f = 0.0f;
    v->vph = in->rate < 0.0018f ? 0.0f : (float)(age & 7u) * 0.125f;    /* (slow filter moves start together) */
    v->vt = 0.0f;
    v->p1 = 0u;
    v->p2 = age * 0x2B3C4D5Fu;
    v->p3 = age * 0x51ED270Bu;
    v->p4 = age * 0x9E3779B9u;
    v->c1 = 0u;
    v->c2 = v->p3;
    v->ea = in->kind >= 2u ? 1.0f : fm_minf((float)CHUNK / (44100.0f * (in->a * atk + 0.0003f)), 1.0f);
    v->ed = per_chunk(in->d * (0.4f + 0.6f * rel));
    v->es = in->s;
    v->er = per_chunk(in->r * rel);
    v->freq = (float)note;
    if (in->kind >= 2u) {
        int32_t semi;
        const uint32_t lane = ds_lane(note, &semi);
        const dedit_t *e = &t->drm[lane];
        const uint32_t kit = e->kit && e->kit <= NKIT ? e->kit - 1u : in->w1;
        v->vel *= fm_exp2f((float)e->level * 0.0665f);          /* +-20 dB */
        v->left = 0xFFFFFFFFu;                  /* a drum rings out */
        v->held = 0u;
        if (kit < 2u) {
            v->z = zone(kit ? SET_WORLD : SET_LIVE, note);
            v->freq = (float)(note < v->z->lo || note > v->z->hi ? v->z->root : note) + (float)e->tune;
            if (e->decay < 0) v->ed = per_chunk(1.6f * fm_exp2f((float)e->decay * 0.11f));
            if (in->kind == 3u) v->vel *= 2.2f / 1.9f;         /* one kit's sound in another's place */
        } else {
            const dkit_t *k = &DS_KITS[kit - 2u];
            v->vel *= in->kind == 2u ? 1.9f / 2.2f : 1.0f;
            v->ed = 1.0f;
            ds_start(v, &k->s[lane], k->crush, semi, vel, e);
        }
    } else if (in->kind == SM) {
        v->z = zone(in->w1, note);
        if (v->z->ls >= v->z->n && in->a < 0.02f) v->es = 0.0f;
    }
    if (v->z) {
        v->pos = 0u;
        v->pred = v->prev = 0;
        v->idx = 0;
        v->fr = 1.0f;
    }
    v->fnow = in->gld > 0.0f && last_f[trk & 15u] > 0.0f ? last_f[trk & 15u] : v->freq;
    last_f[trk & 15u] = v->freq;
    __asm__ volatile("" ::: "memory");
    v->st = V_ATK;
}

static void let_go(vox_t *v)
{
    if (v->st == V_ATK || v->st == V_DEC) {
        if (ped[v->trk]) v->ped = 1u;
        else v->st = V_REL;
    }
}
void synth_off(uint32_t trk, uint32_t note)
{
    uint32_t i;
    for (i = 0u; i < NVOX; i++)
        if (vox[i].st != V_OFF && vox[i].held && vox[i].trk == trk && vox[i].note == note) let_go(&vox[i]);
}
void synth_quiet(uint32_t trk)
{
    uint32_t i;
    for (i = 0u; i < NVOX; i++)
        if ((trk >= NTRK || vox[i].trk == trk) && (vox[i].st == V_ATK || vox[i].st == V_DEC)) vox[i].st = V_REL;
}
void synth_cut(void) { uint32_t i; for (i = 0u; i < NVOX; i++) if (vox[i].st != V_OFF) vox[i].st = V_CUT; }
void synth_cc(uint32_t trk, uint32_t cc, uint32_t val)
{
    uint32_t i;
    trk &= 15u;
    if (cc == 11u) expr[trk] = (float)val * (1.0f / 127.0f);
    else if (cc == 64u) {
        ped[trk] = val >= 64u;
        if (!ped[trk])
            for (i = 0u; i < NVOX; i++)
                if (vox[i].trk == trk && vox[i].ped) { vox[i].ped = 0u; let_go(&vox[i]); }
    } else if (cc == 120u || cc == 123u) synth_quiet(trk);
}
void synth_bend(uint32_t trk, uint32_t v14) { bend[trk & 15u] = ((float)v14 - 8192.0f) * (2.0f / 8192.0f); }
void synth_ctl_reset(void) { uint32_t i; for (i = 0u; i < NTRK; i++) { bend[i] = 0.0f; expr[i] = 1.0f; if (ped[i]) synth_cc(i, 64u, 0u); } }
void synth_limit(uint32_t n) { limit = n < 8u ? 8u : n > NVOX ? NVOX : n; }
uint32_t synth_count(void) { uint32_t i, n = 0u; for (i = 0u; i < NVOX; i++) n += vox[i].st != V_OFF; return n; }

static const int8_t IDXT[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static const int16_t STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166,
    1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493,
    10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

/* n <= CHUNK samples of one voice into x; car, if there: the vocoder's saws at its pitch. 0 = it has ended. */
static int voice(vox_t *v, float *x, float *car, uint32_t n, uint32_t half)
{
    const inst_t *in = v->in;
    const trk_t *t = &trks[v->trk];
    float lfo, pitch;
    uint32_t i;
    if (v->ds) {
        int32_t o[CHUNK];
        const int on = ds_render(v->ds, o, n);
        for (i = 0u; i < n; i++) x[i] = (float)o[i] * (1.0f / 32768.0f);
        if (car) for (i = 0u; i < n; i++) car[i] = 0.0f;
        return on;
    }
    v->vph += in->rate;
    if (v->vph >= 1.0f) v->vph -= 1.0f;
    lfo = fm_sin_turns(v->vph);
    if (in->gld > 0.0f) v->fnow = v->freq + (v->fnow - v->freq) * in->gld;
    else v->fnow = v->freq;
    pitch = v->fnow + bend[v->trk];
    if (in->vib > 0.0f) {
        if (v->vt < 1.0f) v->vt += (float)CHUNK / (44100.0f * 0.7f);
        pitch += lfo * in->vib * v->vt * v->vt;
    }
    if (car) {
        const float hz = note_hz(pitch), k = hz * (4294967296.0f / 44100.0f), w = in->uinc + 0.0012f;
        const uint32_t a = (uint32_t)(k * (1.0f - w)), b = (uint32_t)(k * (1.0f + w));
        uint32_t m = 0u, c1 = v->c1, c2 = v->c2;
        float h = hz;
        const int16_t *s;
        while (h > 156.0f && m < MIPS - 1u) { h *= 0.5f; m++; }
        s = wt[W_SAW][m];
        for (i = 0u; i < n; i++) { car[i] = (float)(s[c1 >> 24] + s[c2 >> 24]) * (1.0f / 65536.0f); c1 += a; c2 += b; }
        v->c1 = c1; v->c2 = c2;
        if (t->sing >= 100u) { for (i = 0u; i < n; i++) x[i] = 0.0f; return 1; }       /* it only sings */
    }
    if (v->z) {
        const zone_t *z = v->z;
        const uint8_t *src = SMP + z->at;
        const float rate = z->rate * fm_exp2f((pitch - (float)z->root) * (1.0f / 12.0f));
        const uint32_t end = z->ls < z->n ? 0u : 1u;
        float fr = v->fr;
        int32_t pred = v->pred, prev = v->prev, idx = v->idx;
        uint32_t pos = v->pos;
        for (i = 0u; i < n; i++) {
            while (fr >= 1.0f) {
                uint32_t c;
                int32_t st, d;
                if (pos >= z->n) {
                    if (end) { for (; i < n; i++) x[i] = 0.0f; return 0; }
                    pos = z->ls;
                    pred = z->pred;
                    idx = z->idx;
                }
                c = (uint32_t)(src[pos >> 1] >> ((pos & 1u) * 4u)) & 15u;
                st = STEP[idx];
                d = st >> 3;
                if (c & 4u) d += st;
                if (c & 2u) d += st >> 1;
                if (c & 1u) d += st >> 2;
                prev = pred;
                pred += c & 8u ? -d : d;
                if (pred > 32767) pred = 32767; else if (pred < -32768) pred = -32768;
                idx += IDXT[c & 7u];
                if (idx < 0) idx = 0; else if (idx > 88) idx = 88;
                pos++;
                fr -= 1.0f;
            }
            x[i] = ((float)prev + (float)(pred - prev) * fr) * (1.0f / 32768.0f);
            fr += rate;
        }
        v->fr = fr; v->pred = pred; v->prev = prev; v->idx = idx; v->pos = pos;
    } else {
        const float hz = note_hz(pitch), k = hz * (4294967296.0f / 44100.0f);
        const uint32_t i1 = (uint32_t)k, i2 = (uint32_t)(k * in->det);
        uint32_t m = 0u, p1 = v->p1, p2 = v->p2;
        const int16_t *a, *b;
        const float g1 = 1.0f / 32768.0f, g2 = in->mix2 / 32768.0f;
        float h = hz;
        while (h > 156.0f && m < MIPS - 1u) { h *= 0.5f; m++; }
        a = wt[in->w1][m];
        if (in->uni > 0.0f) {                   /* two more of the first wave, a little lower and higher */
            const uint32_t i3 = (uint32_t)(k * (1.0f - in->uinc)), i4 = (uint32_t)(k * (1.0f + in->uinc * 1.13f));
            const float gu = in->uni / 32768.0f;
            uint32_t p3 = v->p3, p4 = v->p4;
            for (i = 0u; i < n; i++) {
                const uint32_t j = p3 >> 24, l = p4 >> 24;
                const float fa = (float)((p3 >> 9) & 0x7FFFu) * (1.0f / 32768.0f), fb = (float)((p4 >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
                x[i] = ((float)(a[j] + a[l]) + (float)(a[j + 1u] - a[j]) * fa + (float)(a[l + 1u] - a[l]) * fb) * gu;
                p3 += i3;
                p4 += i4;
            }
            v->p3 = p3; v->p4 = p4;
        } else for (i = 0u; i < n; i++) x[i] = 0.0f;
        while (h * in->det > 156.0f && m < MIPS - 1u) { h *= 0.5f; m++; }
        while (h * in->det < 78.0f && m) { h *= 2.0f; m--; }
        b = wt[in->w2][m];
        if (in->fm > 0.0f) {                    /* the second wave bends the first one's phase */
            const float fm = in->fm * (0.35f + 0.65f * v->env) * (0.5f + 0.5f * v->vel) * 32768.0f;
            for (i = 0u; i < n; i++) {
                const uint32_t l = p2 >> 24, q = p1 + ((uint32_t)(int32_t)((float)b[l] * fm) << 1), j = q >> 24;
                x[i] += ((float)a[j] + (float)(a[j + 1u] - a[j]) * (float)((q >> 9) & 0x7FFFu) * (1.0f / 32768.0f)) * g1 + (float)b[l] * g2;
                p1 += i1;
                p2 += i2;
            }
        } else
            for (i = 0u; i < n; i++) {
                const uint32_t j = p1 >> 24, l = p2 >> 24;
                const float fa = (float)((p1 >> 9) & 0x7FFFu) * (1.0f / 32768.0f), fb = (float)((p2 >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
                x[i] += ((float)a[j] + (float)(a[j + 1u] - a[j]) * fa) * g1 + ((float)b[l] + (float)(b[l + 1u] - b[l]) * fb) * g2;
                p1 += i1;
                p2 += i2;
            }
        v->p1 = p1; v->p2 = p2;
    }
    if (in->noise > 0.0f) {
        uint32_t r = rng[half];
        for (i = 0u; i < n; i++) { r = r * 1664525u + 1013904223u; x[i] += (float)(int32_t)r * (1.0f / 2147483648.0f) * in->noise; }
        rng[half] = r;
    }
    if (in->drive > 0.0f)
        for (i = 0u; i < n; i++) { const float y = x[i] * in->drive * 1.6f; x[i] = y / (1.0f + fm_fabsf(y)); }
    if (in->open && t->bright >= 48u) return 1;         /* as it is */
    {   /* a two-pole low-pass, its envelope, the velocity, the key, the slow wave and BRIGHT opening it */
        const float oct = in->env * v->fe * (0.4f + 0.6f * v->vel) + ((float)t->bright - 50.0f) * 0.07f + (v->freq - 60.0f) * (0.4f / 12.0f) + in->lf * lfo;
        const float fc = fm_clampf(in->cut * fm_exp2f(oct), 60.0f, 7600.0f), f1 = 2.0f * fm_sin_turns(fc * (0.5f / 44100.0f)), q = fm_minf(in->q, 2.0f - 0.9f * f1);
        float f = v->f > 0.0f ? v->f : f1, lp = v->lp, bp = v->bp;
        const float df = (f1 - f) / (float)n;
        for (i = 0u; i < n; i++) {
            f += df;
            lp += f * bp;
            bp += f * (x[i] - lp - q * bp);
            x[i] = lp;
        }
        v->f = f1;
        v->lp = fm_flush(lp);
        v->bp = fm_flush(bp);
        v->fe *= in->fk;
    }
    return 1;
}

void synth_voices(uint32_t half, uint32_t n)
{
    bus_t *o = &bus[half];
    uint32_t i, k, at;
    float x[CHUNK], cr[CHUNK];
    for (i = 0u; i < n; i++) o->car[i] = o->l[i] = o->r[i] = o->rev[i] = o->dly[i] = o->cho[i] = 0.0f;
    for (k = half; k < NVOX; k += 2u) {
        vox_t *v = &vox[k];
        const trk_t *t;
        float g, gc, pl, pr, sr, sd, sc, pk = 0.0f;
        if (v->st == V_OFF) continue;
        t = &trks[v->trk];
        g = (float)t->vol * (1.0f / 100.0f);
        g = g * g * v->vel * expr[v->trk] * (t->mute ? 0.0f : 1.0f) * 0.85f;
        gc = g * (float)t->sing * 0.01f;
        g *= v->in->gain * (1.0f - (float)t->sing * 0.01f);
        pl = fm_minf(1.0f, 2.0f - (float)t->pan * 0.02f);
        pr = fm_minf(1.0f, (float)t->pan * 0.02f);
        sr = (float)t->rev * 0.01f; sr *= sr * 1.2f;
        sd = (float)t->dly * 0.01f; sd *= sd;
        sc = (float)t->cho * 0.01f;
        for (at = 0u; at < n && v->st != V_OFF; at += CHUNK) {
            const uint32_t m = n - at < CHUNK ? n - at : CHUNK;
            const float e0 = v->env;
            float e1, y, dy, dl, dr;
            float *L = o->l + at, *R = o->r + at;
            const int alive = voice(v, x, t->sing ? cr : 0, m, half);
            if (v->left != 0xFFFFFFFFu) {
                if (v->left <= m) { v->left = 0xFFFFFFFFu; let_go(v); }
                else v->left -= m;
            }
            switch (v->st) {
            case V_ATK: v->env += v->ea; if (v->env >= 1.0f) { v->env = 1.0f; v->st = V_DEC; } break;
            case V_DEC: v->env = v->es + (v->env - v->es) * v->ed; if (v->env < 0.0006f) v->st = V_CUT; break;
            case V_REL: v->env *= v->er; if (v->env < 0.0006f) v->st = V_CUT; break;
            default: v->env -= 0.12f; if (v->env <= 0.0f) { v->env = 0.0f; v->st = V_OFF; } break;     /* 6 ms */
            }
            if (!alive) { v->st = V_OFF; v->env = 0.0f; }
            e1 = v->env;
            y = e0 * g;
            dy = (e1 * g - y) / (float)m;
            if (e1 * (g + gc * 0.4f) > pk) pk = e1 * (g + gc * 0.4f);
            if (gc > 0.0f) {
                float c = e0 * gc;
                const float dc = (e1 - e0) * gc / (float)m;
                for (i = 0u; i < m; i++) { o->car[at + i] += cr[i] * c; c += dc; }
            }
            dl = pl * (1.0f - 0.5f * sc);
            dr = pr * (1.0f - 0.5f * sc);
            for (i = 0u; i < m; i++) { const float s = x[i] * y; x[i] = s; L[i] += s * dl; R[i] += s * dr; y += dy; }
            if (sr > 0.0f) for (i = 0u; i < m; i++) o->rev[at + i] += x[i] * sr;
            if (sd > 0.0f) for (i = 0u; i < m; i++) o->dly[at + i] += x[i] * sd;
            if (sc > 0.0f) for (i = 0u; i < m; i++) o->cho[at + i] += x[i] * sc;
        }
        if (pk > synth_level[v->trk]) synth_level[v->trk] = pk;
    }
}

/* --------------------------------------------------------------- effects --- */
#define R0 1693u
#define R1 1949u
#define R2 2251u
#define R3 2579u
static float rl[R0 + R1 + R2 + R3] POOL;
static float ap1[353], ap2[557];
#define DLEN 16000u
static int16_t dl[DLEN] POOL;           /* at half the rate: 0.72 s */
#define CLEN 2048u
static int16_t ch[CLEN] POOL;
static struct {
    uint32_t p0, p1, p2, p3, a1, a2, dp, cp, dt;
    float l0, l1, l2, l3, g, dfb, dlp, dh, dy, dy1, cph, lim;
    uint8_t odd;
} fx;

void synth_fx(uint32_t room, uint32_t d, uint32_t fb)
{
    fx.g = 0.62f + 0.0034f * (float)room;
    d /= 2u;
    fx.dt = d < 200u ? 200u : d > DLEN - 1u ? DLEN - 1u : d;
    fx.dfb = (float)fb * 0.0085f;
}

void synth_init(const trk_t *t)
{
    uint32_t i;
    trks = t;
    waves();
    ds_tables();
    for (i = 0u; i < NTRK; i++) synth_patch(i);
    for (i = 0u; i < NTRK; i++) expr[i] = 1.0f;
    for (i = 0u; i < sizeof rl / sizeof rl[0]; i++) rl[i] = 0.0f;
    for (i = 0u; i < DLEN; i++) dl[i] = 0;
    for (i = 0u; i < CLEN; i++) ch[i] = 0;
    for (i = 0u; i < NVOX; i++) vox[i].st = V_OFF;
    fx.lim = 1.0f;
    synth_fx(55u, 16000u, 35u);
}

static inline int16_t s16(float x) { return (int16_t)(x > 0.999f ? 32735 : x < -0.999f ? -32735 : (int32_t)(x * 32767.0f)); }

void synth_mix(int32_t *lr, uint32_t n, float gain)
{
    bus_t *a = &bus[0], *b = &bus[1];
    uint32_t i, sing = 0u, rv = 0u;
    float pk = 0.0f, l0 = fx.lim, t, step;
    for (i = 0u; i < NTRK; i++) if (trks[i].sing) { sing++; if (trks[i].rev > rv) rv = trks[i].rev; }
    synth_singing = sing != 0u;
    synth_voc_rev = (float)rv * (float)rv * 1.2e-4f;
    for (i = 0u; i < n; i++) {
        const float w = synth_voc[i];
        float L = a->l[i] + b->l[i] + w, R = a->r[i] + b->r[i] + w, c = a->cho[i] + b->cho[i], d = a->dly[i] + b->dly[i], r = a->rev[i] + b->rev[i] + w * synth_voc_rev;
        synth_car[i] = a->car[i] + b->car[i];
        c += w * 0.5f;                          /* (the words a little wide) */
        /* chorus: two taps that drift apart */
        {
            float m, x0, x1;
            uint32_t j, k;
            ch[fx.cp & (CLEN - 1u)] = s16(c * 0.7f);
            if (!(i & 15u)) { fx.cph += 16.0f * 0.55f / 44100.0f; if (fx.cph >= 1.0f) fx.cph -= 1.0f; }
            m = fx.cph < 0.5f ? 4.0f * fx.cph - 1.0f : 3.0f - 4.0f * fx.cph;
            x0 = 620.0f + 200.0f * m + 200.0f * (fx.cph < 0.5f ? 1.0f : -1.0f) * (float)(i & 15u) * (4.0f * 0.55f / 44100.0f);
            x1 = 1240.0f - x0 + 180.0f;
            j = (uint32_t)x0; k = (uint32_t)x1;
            m = x0 - (float)j;
            L += ((float)ch[(fx.cp - j) & (CLEN - 1u)] * (1.0f - m) + (float)ch[(fx.cp - j - 1u) & (CLEN - 1u)] * m) * (1.0f / 24000.0f);
            m = x1 - (float)k;
            R += ((float)ch[(fx.cp - k) & (CLEN - 1u)] * (1.0f - m) + (float)ch[(fx.cp - k - 1u) & (CLEN - 1u)] * m) * (1.0f / 24000.0f);
            fx.cp++;
        }
        /* delay, at half the rate */
        if (fx.odd) {
            const uint32_t q = fx.dp >= fx.dt ? fx.dp - fx.dt : fx.dp + DLEN - fx.dt;
            fx.dy1 = fx.dy;
            fx.dy = (float)dl[q] * (1.0f / 32767.0f);
            fx.dlp += (fx.dy - fx.dlp) * 0.55f;
            dl[fx.dp] = s16((d + fx.dh) * 0.5f + fx.dlp * fx.dfb);
            if (++fx.dp >= DLEN) fx.dp = 0u;
            t = fx.dy1;
        } else {
            t = (fx.dy1 + fx.dy) * 0.5f;
        }
        fx.odd ^= 1u;
        fx.dh = d;
        L += t * 0.75f; R += t * 0.95f;
        r += t * 0.18f;
        /* reverb: two all-passes and four lines */
        {
            float y, o0, o1, o2, o3, s;
            float *q0 = rl, *q1 = rl + R0, *q2 = q1 + R1, *q3 = q2 + R2;
            r *= 0.5f;
            y = ap1[fx.a1]; s = r - 0.6f * y; ap1[fx.a1] = s; r = y + 0.6f * s; if (++fx.a1 >= 353u) fx.a1 = 0u;
            y = ap2[fx.a2]; s = r - 0.6f * y; ap2[fx.a2] = s; r = y + 0.6f * s; if (++fx.a2 >= 557u) fx.a2 = 0u;
            o0 = q0[fx.p0]; o1 = q1[fx.p1]; o2 = q2[fx.p2]; o3 = q3[fx.p3];
            fx.l0 += (o0 - fx.l0) * 0.45f; fx.l1 += (o1 - fx.l1) * 0.45f; fx.l2 += (o2 - fx.l2) * 0.45f; fx.l3 += (o3 - fx.l3) * 0.45f;
            s = (fx.l0 + fx.l1 + fx.l2 + fx.l3) * 0.5f;
            q0[fx.p0] = r + (fx.l0 - s) * fx.g + 1e-12f; q1[fx.p1] = r + (fx.l1 - s) * fx.g; q2[fx.p2] = r + (fx.l2 - s) * fx.g; q3[fx.p3] = r + (fx.l3 - s) * fx.g;
            if (++fx.p0 >= R0) fx.p0 = 0u;
            if (++fx.p1 >= R1) fx.p1 = 0u;
            if (++fx.p2 >= R2) fx.p2 = 0u;
            if (++fx.p3 >= R3) fx.p3 = 0u;
            L += (o0 + o2) * 0.9f;
            R += (o1 + o3) * 0.9f;
        }
        a->l[i] = L;
        a->r[i] = R;
        L = fm_fabsf(L); R = fm_fabsf(R);
        if (L > pk) pk = L;
        if (R > pk) pk = R;
    }
    /* the limiter: this block's peak is known before it goes out */
    t = pk > 0.89f ? 0.89f / pk : 1.0f;
    fx.lim = t < l0 ? t : l0 + (t - l0) * 0.05f;
    step = 1.0f / (float)n;
    for (i = 0u; i < n; i++) {
        const float k = t < l0 ? (i < 48u ? l0 + (t - l0) * (float)i * (1.0f / 48.0f) : t) : l0 + (fx.lim - l0) * (float)i * step;
        const float L = fm_clampf(a->l[i] * k, -0.98f, 0.98f), R = fm_clampf(a->r[i] * k, -0.98f, 0.98f);
        lr[2u * i] = (int32_t)(L * gain * 8388607.0f);
        lr[2u * i + 1u] = (int32_t)(R * gain * 8388607.0f);
    }
}

void synth_render(int32_t *lr, uint32_t n, float gain)
{
    synth_voices(0u, n);
    synth_voices(1u, n);
    synth_mix(lr, n, gain);
}

uint32_t synth_keys(uint32_t trk, int32_t base)
{
    uint32_t i, m = 0u;
    for (i = 0u; i < NVOX; i++) {
        const int32_t k = (int32_t)vox[i].note - base;
        if ((vox[i].st == V_ATK || vox[i].st == V_DEC) && vox[i].trk == trk && k >= 0 && k < 27 && vox[i].env > 0.05f) m |= 1u << k;
    }
    return m;
}

int32_t wave_at(uint32_t w, uint32_t i) { return w < NW ? wt[w][1][i & 255u] : 0; }
