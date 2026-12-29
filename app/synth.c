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

/* ------------------------------------------------------------ wavetables --- */
enum { W_SAW, W_SQR, W_PUL, W_SIN, W_ORG, W_EPN, W_GTR, W_AH, W_OH, W_BRS, NW };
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
    case W_SQR: return h & 1u ? 1.0f / n : 0.0f;
    case W_PUL: return fm_sin_turns(n * 0.18f) / n;
    case W_SIN: return h == 1u ? 1.0f : 0.0f;
    case W_ORG: return h < 10u ? ORG[h] : 0.0f;
    case W_EPN: return h == 1u ? 1.0f : h == 2u ? 0.18f : h == 4u ? 0.10f : h == 7u ? 0.05f : h == 14u ? 0.035f : 0.0f;
    case W_GTR: return fm_sin_turns(n * 0.14f) / (n * (1.0f + 0.05f * n)) * 1.5f;
    case W_AH: return (bump(f, 750.0f, 170.0f) + 0.6f * bump(f, 1180.0f, 150.0f) + 0.35f * bump(f, 2650.0f, 260.0f) + 0.10f) / q_sqrtf(n);
    case W_OH: return (bump(f, 440.0f, 140.0f) + 0.5f * bump(f, 860.0f, 130.0f) + 0.16f * bump(f, 2500.0f, 250.0f) + 0.05f) / q_sqrtf(n);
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
typedef struct {
    uint8_t kind;                       /* 0 waves, 1 a sample set, 2 / 3 the kits */
    uint8_t w1, w2;                     /* waves; w1 the set */
    float mix2, det;                    /* the second wave: level, cents above */
    float a, d, s, r;                   /* seconds, level */
    float cut, env, fd, q;              /* Hz, octaves the envelope opens it, its fall in seconds, damping (2 = none) */
    float vib, drive, noise, gain;
} inst_t;
#define WV 0u
#define SM 1u
static const inst_t INST[NINST] = {
    {SM, SET_PIANO, 0, 0, 0, 0.001f, 1.6f, 0.0f, 0.18f, 9000, 0, 1, 1.4f, 0, 0, 0, 0.95f},
    {WV, W_EPN, W_SIN, 0.35f, 4, 0.002f, 1.4f, 0.0f, 0.15f, 3200, 1.0f, 0.3f, 1.4f, 0, 0, 0, 0.90f},
    {WV, W_ORG, W_ORG, 0.55f, 1203, 0.006f, 0.1f, 1.0f, 0.05f, 5500, 0, 1, 1.4f, 5, 0, 0, 0.50f},
    {SM, SET_VIBES, 0, 0, 0, 0.001f, 2.5f, 0.0f, 0.5f, 9000, 0, 1, 1.4f, 0, 0, 0, 0.85f},
    {WV, W_GTR, W_GTR, 0.3f, 5, 0.001f, 0.9f, 0.0f, 0.12f, 1300, 1.9f, 0.16f, 1.2f, 0, 0, 0, 1.0f},
    {WV, W_SAW, W_SQR, 0.7f, 9, 0.003f, 2.5f, 0.55f, 0.09f, 2400, 0.7f, 0.25f, 1.0f, 6, 2.2f, 0, 0.42f},
    {SM, SET_BASS, 0, 0, 0, 0.001f, 1.2f, 0.0f, 0.10f, 6000, 0, 1, 1.4f, 0, 0, 0, 1.25f},
    {WV, W_GTR, W_SIN, 0.8f, 0, 0.003f, 1.8f, 0.25f, 0.08f, 750, 1.6f, 0.18f, 1.2f, 0, 0, 0, 1.35f},
    {WV, W_SAW, W_SQR, 0.8f, -1200, 0.002f, 0.8f, 0.45f, 0.07f, 480, 2.4f, 0.22f, 0.7f, 0, 0.6f, 0, 0.90f},
    {WV, W_SAW, W_SAW, 1.0f, 13, 0.090f, 1.0f, 0.85f, 0.35f, 2600, 0.3f, 0.6f, 1.4f, 7, 0, 0, 0.42f},
    {SM, SET_STRGS, 0, 0, 0, 0.001f, 1.5f, 0.0f, 0.15f, 9000, 0, 1, 1.4f, 0, 0, 0, 0.80f},
    {WV, W_GTR, W_SIN, 0.6f, 3, 0.001f, 1.1f, 0.0f, 0.4f, 2300, 1.4f, 0.12f, 1.4f, 0, 0, 0, 0.90f},
    {WV, W_AH, W_AH, 0.9f, 11, 0.070f, 1.0f, 0.9f, 0.25f, 5000, 0, 1, 1.4f, 12, 0, 0.02f, 0.72f},
    {WV, W_OH, W_OH, 0.9f, 9, 0.090f, 1.0f, 0.9f, 0.30f, 4200, 0, 1, 1.4f, 11, 0, 0.015f, 0.75f},
    {WV, W_BRS, W_BRS, 0.8f, 8, 0.035f, 0.5f, 0.75f, 0.12f, 1300, 1.5f, 0.35f, 1.2f, 5, 0, 0, 0.62f},
    {SM, SET_HORNS, 0, 0, 0, 0.001f, 1.5f, 0.0f, 0.15f, 9000, 0, 1, 1.4f, 0, 0, 0, 0.80f},
    {SM, SET_FLUTE, 0, 0, 0, 0.030f, 1.0f, 0.9f, 0.12f, 9000, 0, 1, 1.4f, 9, 0, 0, 0.70f},
    {WV, W_SQR, W_PUL, 0.5f, 3, 0.030f, 0.5f, 0.85f, 0.10f, 1900, 0.4f, 0.3f, 1.2f, 8, 0, 0.01f, 0.50f},
    {WV, W_SAW, W_SQR, 0.8f, 10, 0.003f, 0.6f, 0.7f, 0.12f, 2800, 1.2f, 0.25f, 0.8f, 8, 0, 0, 0.42f},
    {WV, W_SIN, W_PUL, 0.35f, 5, 0.020f, 0.6f, 0.85f, 0.18f, 2600, 0.4f, 0.3f, 1.4f, 9, 0, 0, 0.70f},
    {WV, W_SAW, W_PUL, 0.8f, 16, 0.350f, 1.5f, 0.85f, 0.9f, 1050, 0.7f, 1.6f, 1.3f, 5, 0, 0, 0.45f},
    {WV, W_AH, W_SAW, 0.45f, 14, 0.500f, 2.0f, 0.85f, 1.2f, 3000, 0.4f, 2.0f, 1.4f, 6, 0, 0.05f, 0.55f},
    {WV, W_SAW, W_PUL, 0.8f, 12, 0.001f, 0.35f, 0.0f, 0.20f, 900, 2.8f, 0.12f, 0.8f, 0, 0, 0, 0.70f},
    {WV, W_SIN, W_EPN, 0.5f, 1902, 0.001f, 1.8f, 0.0f, 0.8f, 8000, 0, 1, 1.4f, 0, 0, 0, 0.62f},
    {WV, W_SAW, W_SQR, 0.9f, 20, 0.600f, 2.0f, 0.8f, 1.2f, 500, 3.0f, 2.5f, 0.6f, 10, 0, 0.18f, 0.40f},
    {2u, 0, 0, 0, 0, 0.0005f, 9.0f, 0.0f, 0.10f, 9000, 0, 1, 1.4f, 0, 0, 0, 2.2f},
    {3u, 0, 0, 0, 0, 0.0005f, 9.0f, 0.0f, 0.10f, 9000, 0, 1, 1.4f, 0, 0, 0, 1.5f},
};
const char *const INST_NAME[NINST] = {
    "GRAND PIANO", "E PIANO", "ORGAN", "VIBES", "NYLON GTR", "DRIVE GTR", "UPRIGHT BASS", "FINGER BASS", "SYNTH BASS",
    "STRINGS", "STRING STAB", "HARP", "CHOIR AH", "CHOIR OH", "BRASS", "HORN STAB", "FLUTE", "REED", "SYNTH LEAD",
    "SOFT LEAD", "WARM PAD", "AIR PAD", "SYNTH PLUCK", "BELL", "SWEEP", "LIVE KIT", "808 KIT"};

/* The 808 kit: a sine that falls, and noise through a band. */
typedef struct { uint8_t lo, hi; float f0, f1, fd, td, tone, nf, nd, noise; } drm_t;
static const drm_t DRM[] = {
    {35, 36, 150, 48, 0.045f, 0.45f, 1.1f, 1500, 0.006f, 0.25f}, {37, 37, 1700, 1650, 0.01f, 0.03f, 0.6f, 3000, 0.02f, 0.3f},
    {38, 38, 240, 185, 0.03f, 0.12f, 0.6f, 4200, 0.17f, 0.8f}, {39, 39, 0, 0, 1, 0.01f, 0.0f, 1500, 0.16f, 1.2f},
    {40, 40, 300, 220, 0.03f, 0.10f, 0.6f, 5200, 0.14f, 0.8f}, {42, 42, 0, 0, 1, 0.01f, 0.0f, 7300, 0.035f, 0.7f},
    {44, 44, 0, 0, 1, 0.01f, 0.0f, 7000, 0.05f, 0.6f}, {46, 46, 0, 0, 1, 0.01f, 0.0f, 7200, 0.28f, 0.7f},
    {41, 43, 150, 88, 0.09f, 0.35f, 0.9f, 1000, 0.01f, 0.1f}, {45, 47, 200, 125, 0.09f, 0.30f, 0.9f, 1000, 0.01f, 0.1f},
    {48, 50, 270, 175, 0.09f, 0.26f, 0.9f, 1000, 0.01f, 0.1f}, {49, 49, 0, 0, 1, 0.01f, 0.0f, 6000, 0.9f, 0.6f},
    {51, 51, 0, 0, 1, 0.01f, 0.0f, 7300, 0.45f, 0.4f}, {54, 54, 0, 0, 1, 0.01f, 0.0f, 6800, 0.10f, 0.6f},
    {56, 56, 820, 800, 0.02f, 0.12f, 0.6f, 2500, 0.02f, 0.2f}, {52, 59, 0, 0, 1, 0.01f, 0.0f, 6400, 0.7f, 0.5f},
    {60, 68, 330, 280, 0.04f, 0.16f, 0.8f, 1500, 0.01f, 0.1f}, {69, 74, 0, 0, 1, 0.01f, 0.0f, 6500, 0.06f, 0.5f},
    {75, 77, 1850, 1800, 0.01f, 0.05f, 0.7f, 3000, 0.01f, 0.1f}, {0, 127, 0, 0, 1, 0.01f, 0.0f, 6000, 0.07f, 0.4f}};

const char *drum_name(uint32_t n)
{
    static const char *const D[47] = {"KICK 2", "KICK", "RIM", "SNARE", "CLAP", "SNARE 2", "TOM 1", "HAT", "TOM 2", "PEDAL HAT",
        "TOM 3", "OPEN HAT", "TOM 4", "TOM 5", "CRASH", "TOM 6", "RIDE", "CHINA", "RIDE BELL", "TAMB", "SPLASH", "COWBELL",
        "CRASH 2", "VIBRASLAP", "RIDE 2", "BONGO 1", "BONGO 2", "CONGA 1", "CONGA 2", "CONGA 3", "TIMBALE 1", "TIMBALE 2",
        "AGOGO 1", "AGOGO 2", "CABASA", "MARACAS", "WHISTLE 1", "WHISTLE 2", "GUIRO 1", "GUIRO 2", "CLAVES", "WOOD 1", "WOOD 2",
        "CUICA 1", "CUICA 2", "TRIANGLE 1", "TRIANGLE 2"};
    return n >= 35u && n < 82u ? D[n - 35u] : "";
}

/* ---------------------------------------------------------------- voices --- */
enum { V_OFF, V_ATK, V_DEC, V_REL, V_CUT };
typedef struct {
    volatile uint8_t st;
    uint8_t trk, note, held;            /* held: until synth_off */
    uint8_t ped;                        /* let go, but the pedal holds it */
    const inst_t *in;
    const zone_t *z;
    const drm_t *dr;
    float freq, vel, env, ea, ed, es, er;
    uint32_t left, age;
    uint32_t p1, p2;
    float fe, lp, bp, f, ne, pe;        /* filter envelope and state; the 808's noise and pitch envelopes */
    float vph, vt;
    float al, ar;                       /* the last gains */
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
static float bend[NTRK], expr[NTRK];
static uint8_t ped[NTRK];
volatile float synth_level[NTRK];

#define CHUNK 32u
#define NMAX 256u
typedef struct { float l[NMAX], r[NMAX], rev[NMAX], dly[NMAX], cho[NMAX]; } bus_t;
static bus_t bus[2];
static uint32_t rng[2] = {0x1234567u, 0x7654321u};

static float note_hz(float n) { return 440.0f * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }
static float per_chunk(float sec) { return fm_exp2f(-(float)CHUNK / (44100.0f * 0.2f * (sec + 0.0004f))); }  /* -30 dB in sec */

void synth_on(uint32_t trk, uint32_t note, uint32_t vel, uint32_t len)
{
    const trk_t *t = &trks[trk & 15u];
    const inst_t *in = &INST[t->inst < NINST ? t->inst : 0u];
    vox_t *v = 0;
    uint32_t i, busy = 0u;
    float worst = 1e9f;
    const float atk = fm_exp2f(((float)t->atk - 50.0f) * 0.12f), rel = fm_exp2f(((float)t->rel - 50.0f) * 0.09f);
    if (!vel) return;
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
    v->dr = 0;
    v->vel = (0.25f + 0.75f * (float)vel * (1.0f / 127.0f)) * (float)vel * (1.0f / 127.0f);
    v->env = 0.0f;
    v->fe = 1.0f;
    v->lp = v->bp = 0.0f;
    v->f = 0.0f;
    v->vph = (float)(age & 7u) * 0.125f;
    v->vt = 0.0f;
    v->al = v->ar = -1.0f;
    v->p1 = 0u;
    v->p2 = age * 0x2B3C4D5Fu;
    v->ea = in->kind >= 2u ? 1.0f : fm_minf((float)CHUNK / (44100.0f * (in->a * atk + 0.0003f)), 1.0f);
    v->ed = per_chunk(in->d * (0.4f + 0.6f * rel));
    v->es = in->s;
    v->er = per_chunk(in->r * rel);
    v->freq = (float)note;
    if (in->kind == SM || in->kind == 2u) {
        const uint8_t *st = SET_AT[in->kind == SM ? in->w1 : SET_KIT];
        const zone_t *z = 0;
        int32_t best = 1000;
        for (i = st[0]; i < (uint32_t)st[0] + st[1]; i++) {
            const int32_t d = (int32_t)note < ZONES[i].lo ? ZONES[i].lo - (int32_t)note : (int32_t)note > ZONES[i].hi ? (int32_t)note - ZONES[i].hi : 0;
            if (d < best) { best = d; z = &ZONES[i]; }
        }
        v->z = z;
        v->pos = 0u;
        v->pred = v->prev = 0;
        v->idx = 0;
        v->fr = 1.0f;
        if (in->kind == 2u) {
            v->freq = (float)(best ? z->root : (int32_t)note);
            v->left = 0xFFFFFFFFu;              /* a drum rings out */
            v->held = 0u;
        }
    } else if (in->kind == 3u) {
        const drm_t *d = DRM;
        while (note < d->lo || note > d->hi) d++;
        v->dr = d;
        v->ne = v->pe = v->fe = 1.0f;
        v->left = 0xFFFFFFFFu;
        v->held = 0u;
    }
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

/* n <= CHUNK samples of one voice into x. 0 = it has ended. */
static int voice(vox_t *v, float *x, uint32_t n, uint32_t half)
{
    const inst_t *in = v->in;
    uint32_t i;
    if (v->dr) {
        const drm_t *d = v->dr;
        const float hz = d->f1 + (d->f0 - d->f1) * v->pe;
        const uint32_t inc = (uint32_t)(hz * (4294967296.0f / 44100.0f) + 0.5f);
        const float f = fm_minf(2.0f * fm_sin_turns(d->nf * (0.5f / 44100.0f)), 1.0f), t0 = v->fe * d->tone, n0 = v->ne * d->noise * 1.6f;
        const int16_t *w = wt[W_SIN][0];
        const float dt = per_chunk(d->td), dn = per_chunk(d->nd), kt = t0 * (dt - 1.0f) / (float)CHUNK, kn = n0 * (dn - 1.0f) / (float)CHUNK;
        uint32_t r = rng[half];
        for (i = 0u; i < n; i++) {
            float s, hp;
            r = r * 1664525u + 1013904223u;
            s = (float)(int32_t)r * (1.0f / 2147483648.0f);
            v->lp += f * v->bp;
            hp = s - v->lp - 0.9f * v->bp;
            v->bp += f * hp;
            x[i] = (float)w[v->p1 >> 24] * (1.0f / 32768.0f) * (t0 + kt * (float)i) + (d->nf > 5500.0f ? hp : v->bp) * (n0 + kn * (float)i);
            v->p1 += inc;
        }
        rng[half] = r;
        v->fe *= dt;
        v->ne *= dn;
        v->pe *= per_chunk(d->fd);
        return v->fe * d->tone > 0.001f || v->ne * d->noise > 0.001f;
    }
    {
        float pitch = v->freq + bend[v->trk];
        if (in->vib > 0.0f) {
            v->vph += 5.3f * (float)CHUNK / 44100.0f;
            if (v->vph >= 1.0f) v->vph -= 1.0f;
            if (v->vt < 1.0f) v->vt += (float)CHUNK / (44100.0f * 0.7f);
            pitch += fm_sin_turns(v->vph) * in->vib * 0.01f * v->vt * v->vt;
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
            if (trks[v->trk].bright >= 48u) return 1;           /* (as recorded) */
        } else {
            const float hz = note_hz(pitch), k = hz * (4294967296.0f / 44100.0f);
            const uint32_t i1 = (uint32_t)k, i2 = (uint32_t)(k * fm_exp2f(in->det * (1.0f / 1200.0f)));
            uint32_t m = 0u, p1 = v->p1, p2 = v->p2;
            const int16_t *a, *b;
            const float g1 = 1.0f / 32768.0f, g2 = in->mix2 / 32768.0f;
            float h = hz;
            while (h > 156.0f && m < MIPS - 1u) { h *= 0.5f; m++; }
            a = wt[in->w1][m];
            if (in->det > 1000.0f && m < MIPS - 1u) m++;
            b = wt[in->w2][m];
            for (i = 0u; i < n; i++) {
                const uint32_t j = p1 >> 24, l = p2 >> 24;
                const float fa = (float)((p1 >> 9) & 0x7FFFu) * (1.0f / 32768.0f), fb = (float)((p2 >> 9) & 0x7FFFu) * (1.0f / 32768.0f);
                x[i] = ((float)a[j] + (float)(a[j + 1u] - a[j]) * fa) * g1 + ((float)b[l] + (float)(b[l + 1u] - b[l]) * fb) * g2;
                p1 += i1;
                p2 += i2;
            }
            v->p1 = p1; v->p2 = p2;
            if (in->noise > 0.0f) {
                uint32_t r = rng[half];
                for (i = 0u; i < n; i++) { r = r * 1664525u + 1013904223u; x[i] += (float)(int32_t)r * (1.0f / 2147483648.0f) * in->noise; }
                rng[half] = r;
            }
            if (in->drive > 0.0f)
                for (i = 0u; i < n; i++) { const float y = x[i] * in->drive; x[i] = y / (1.0f + fm_fabsf(y)); }
        }
    }
    {   /* a two-pole low-pass, its envelope, the velocity, the key and BRIGHT opening it */
        const float oct = in->env * v->fe * (0.4f + 0.6f * v->vel) + ((float)trks[v->trk].bright - 50.0f) * 0.07f + (v->freq - 60.0f) * (0.4f / 12.0f);
        const float fc = fm_clampf(in->cut * fm_exp2f(oct), 60.0f, 7600.0f), f1 = 2.0f * fm_sin_turns(fc * (0.5f / 44100.0f)), q = in->q;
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
        v->fe *= per_chunk(in->fd * 2.0f);
    }
    return 1;
}

void synth_voices(uint32_t half, uint32_t n)
{
    bus_t *o = &bus[half];
    uint32_t i, k, at;
    float x[CHUNK];
    for (i = 0u; i < n; i++) o->l[i] = o->r[i] = o->rev[i] = o->dly[i] = o->cho[i] = 0.0f;
    for (k = half; k < NVOX; k += 2u) {
        vox_t *v = &vox[k];
        const trk_t *t;
        float g, pl, pr, sr, sd, sc, pk = 0.0f;
        if (v->st == V_OFF) continue;
        t = &trks[v->trk];
        g = (float)t->vol * (1.0f / 100.0f);
        g = g * g * v->in->gain * v->vel * expr[v->trk] * (t->mute ? 0.0f : 1.0f) * 0.85f;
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
            const int alive = voice(v, x, m, half);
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
            if (e1 * g > pk) pk = e1 * g;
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
    uint32_t i;
    float pk = 0.0f, l0 = fx.lim, t, step;
    for (i = 0u; i < n; i++) {
        float L = a->l[i] + b->l[i], R = a->r[i] + b->r[i], c = a->cho[i] + b->cho[i], d = a->dly[i] + b->dly[i], r = a->rev[i] + b->rev[i];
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
