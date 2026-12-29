/* SPDX-License-Identifier: GPL-3.0-only */
#include "song.h"
#include "synth.h"

const uint16_t GRID_T[GRID_N] = {768u, 384u, 192u, 96u, 64u, 48u, 32u};
const char *const GRID_NAME[GRID_N] = {"1 BAR", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T"};
#define TIGHT_W 384u                    /* no note is pulled further than half the widest grid */

#ifdef PLAT_HOST
#define POOL
#else
#define POOL __attribute__((section(".pool")))
#endif
static ev_t ua[UNDO_EV] POOL, ub[UNDO_EV] POOL;
static ev_t *undo = ua, *redo = ub;
static uint32_t undo_n;
static int32_t undo_trk = -1;

static void zero(void *p, uint32_t n) { uint8_t *b = p; while (n--) *b++ = 0u; }

void song_new(song_t *s)
{
    uint32_t i, gen = s->gen;
    zero(s, (uint32_t)((uint8_t *)s->ev - (uint8_t *)s));
    s->gen = gen + 1u;
    s->bpm10 = 1200u;
    s->grid = 5u;
    s->click = 1u;
    s->room = 55u;
    s->dtime = 3u;
    s->dfb = 35u;
    s->loop_n = 4u * BAR;
    s->vlev = 60u;
    s->vshift = 12u;
    for (i = 0u; i < NTRK; i++) {
        trk_t *t = &s->trk[i];
        t->vol = 75u;
        t->pan = 50u;
        t->rev = 20u;
        t->bright = t->atk = t->rel = 50u;
    }
    undo_none();
}

uint32_t song_find(const song_t *s, uint32_t t)
{
    uint32_t lo = 0u, hi = s->n;
    while (lo < hi) {
        uint32_t m = (lo + hi) >> 1;
        if (EV_T(&s->ev[m]) < t) lo = m + 1u; else hi = m;
    }
    return lo;
}

uint32_t song_end(const song_t *s)
{
    uint32_t i, e = 0u;
    for (i = 0u; i < s->n; i++) {
        uint32_t x = EV_T(&s->ev[i]) + (s->ev[i].kind == EV_NOTE ? s->ev[i].len : 0u);
        if (x > e) e = x;
    }
    return (e + BAR - 1u) / BAR * BAR;
}

int song_add(song_t *s, uint32_t t, uint32_t trk, uint8_t kind, uint8_t note, uint8_t vel, uint32_t len)
{
    uint32_t i, k;
    if (s->n >= MAX_EV || t > MAX_TICK)
        return -1;
    i = song_find(s, t + 1u);
    for (k = s->n; k > i; k--) s->ev[k] = s->ev[k - 1u];
    s->ev[i].a = EV_A(t, trk & 15u, vel & 127u);
    s->ev[i].len = (uint16_t)(len > 65535u ? 65535u : len);
    s->ev[i].note = note & 127u;
    s->ev[i].kind = kind;
    s->n++;
    s->gen++;
    return (int)i;
}

void song_del(song_t *s, uint32_t i)
{
    if (i >= s->n) return;
    for (s->n--; i < s->n; i++) s->ev[i] = s->ev[i + 1u];
    s->gen++;
}

int32_t song_at(const song_t *s, uint32_t trk, uint32_t t, uint32_t w, int32_t note)
{
    int32_t i, best = -1;
    /* (from the end of the window back: the latest note that is still there) */
    for (i = (int32_t)song_find(s, t + w) - 1; i >= 0; i--) {
        const ev_t *e = &s->ev[i];
        if (EV_T(e) + 65535u < t) break;
        if (e->kind != EV_NOTE || EV_TRK(e) != trk || (note >= 0 && e->note != note)) continue;
        if (EV_T(e) >= t || EV_T(e) + e->len > t + w / 4u) { best = i; break; }
    }
    return best;
}

int32_t song_next(const song_t *s, uint32_t trk, uint32_t t, int dir)
{
    int32_t i = (int32_t)song_find(s, dir > 0 ? t + 1u : t) - (dir > 0 ? 0 : 1);
    for (; i >= 0 && i < (int32_t)s->n; i += dir)
        if (EV_TRK(&s->ev[i]) == trk && s->ev[i].kind == EV_NOTE) return i;
    return -1;
}

uint32_t song_clear(song_t *s, uint32_t trk, uint32_t t0, uint32_t t1)
{
    uint32_t i, k = 0u, n = s->n;
    for (i = 0u; i < n; i++) {
        const uint32_t t = EV_T(&s->ev[i]);
        if (EV_TRK(&s->ev[i]) == trk && t >= t0 && t < t1) continue;
        if (k != i) s->ev[k] = s->ev[i];
        k++;
    }
    s->n = k;
    s->gen++;
    return n - k;
}

uint32_t song_count(const song_t *s, uint32_t trk)
{
    uint32_t i, k = 0u;
    for (i = 0u; i < s->n; i++) k += EV_TRK(&s->ev[i]) == trk;
    return k;
}

uint32_t song_eff(const song_t *s, const ev_t *e)
{
    const uint32_t t = EV_T(e), k = s->trk[EV_TRK(e)].tight, g = GRID_T[s->grid];
    int32_t q;
    if (!k || e->kind != EV_NOTE) return t;
    q = (int32_t)((t + g / 2u) / g * g) - (int32_t)t;
    return (uint32_t)((int32_t)t + q * (int32_t)k / 100);
}

/* ------------------------------------------------------------------ undo --- */
static uint32_t take(const song_t *s, uint32_t trk, ev_t *to)   /* the track's events; UNDO_EV + 1 = too many */
{
    uint32_t i, k = 0u;
    for (i = 0u; i < s->n; i++)
        if (EV_TRK(&s->ev[i]) == trk) {
            if (k >= UNDO_EV) return UNDO_EV + 1u;
            to[k++] = s->ev[i];
        }
    return k;
}

void undo_none(void) { undo_trk = -1; }

void undo_keep(song_t *s, uint32_t trk)
{
    undo_n = take(s, trk, undo);
    undo_trk = undo_n > UNDO_EV ? -1 : (int32_t)trk;
}

int undo_swap(song_t *s)
{
    uint32_t rn, i, k;
    ev_t *x;
    const uint32_t trk = (uint32_t)undo_trk;
    if (undo_trk < 0) return -1;
    rn = take(s, trk, redo);
    if (rn > UNDO_EV || s->n - rn + undo_n > MAX_EV) return -1;
    song_clear(s, trk, 0u, 0xFFFFFFFFu);
    i = s->n;                           /* merged from the end */
    k = undo_n;
    s->n += undo_n;
    while (k) {
        const uint32_t w = i + k - 1u;
        if (i && s->ev[i - 1u].a >> 12 > undo[k - 1u].a >> 12) { s->ev[w] = s->ev[i - 1u]; i--; }
        else { s->ev[w] = undo[k - 1u]; k--; }
    }
    x = undo; undo = redo; redo = x;
    undo_n = rn;
    s->gen++;
    return (int)trk;
}

/* --------------------------------------------------------------- storage --- */
#define MAGIC 0x31455A53u               /* "SZE1" */
#define HEAD1 (4u + 1u + 16u + 2u + 6u + 8u + NTRK * TRK_V1 + 4u)       /* version 1 */
typedef struct { song_put_t put; void *ctx; uint32_t sum; } out_t;

static void o8(out_t *o, uint32_t b)
{
    b &= 255u;
    o->sum = (o->sum ^ b) * 16777619u;
    if (o->put) o->put(o->ctx, (uint8_t)b);
}
static void o32(out_t *o, uint32_t v) { o8(o, v); o8(o, v >> 8); o8(o, v >> 16); o8(o, v >> 24); }
static void ovar(out_t *o, uint32_t v)
{
    while (v >= 128u) { o8(o, v | 128u); v >>= 7; }
    o8(o, v);
}

/* An event: track | kind << 4, the ticks since the one before, note, velocity, length. */
void song_pack(const song_t *s, song_put_t put, void *ctx)
{
    out_t o;
    uint32_t i, k, t = 0u;
    o.put = put; o.ctx = ctx; o.sum = 2166136261u;
    o32(&o, MAGIC);
    o8(&o, 2u);
    for (i = 0u; i < 16u; i++) o8(&o, (uint8_t)s->name[i]);
    o8(&o, s->bpm10); o8(&o, s->bpm10 >> 8);
    o8(&o, s->loop); o8(&o, s->grid); o8(&o, s->click); o8(&o, s->room); o8(&o, s->dtime); o8(&o, s->dfb);
    o32(&o, s->loop_a); o32(&o, s->loop_n);
    o8(&o, s->vsrc); o8(&o, s->vlev); o8(&o, s->vshift);
    for (i = 0u; i < 4u; i++) o8(&o, (uint8_t)s->veq[i]);
    for (i = 0u; i < NTRK; i++)
    {
        const trk_t *q = &s->trk[i];
        uint32_t m = 0u;
        for (k = 0u; k < TRK_V2; k++) o8(&o, ((const uint8_t *)q)[k]);
        for (k = 0u; k < NDRM; k++) if (q->drm[k].kit || q->drm[k].tune || q->drm[k].decay || q->drm[k].level) m |= 1u << k;
        o8(&o, m); o8(&o, m >> 8);
        for (k = 0u; k < NDRM; k++)
            if (m >> k & 1u) { o8(&o, q->drm[k].kit); o8(&o, (uint8_t)q->drm[k].tune); o8(&o, (uint8_t)q->drm[k].decay); o8(&o, (uint8_t)q->drm[k].level); }
    }
    o32(&o, s->n);
    for (i = 0u; i < s->n; i++) {
        const ev_t *e = &s->ev[i];
        o8(&o, EV_TRK(e) | (uint32_t)e->kind << 4);
        ovar(&o, EV_T(e) - t);
        t = EV_T(e);
        o8(&o, e->note); o8(&o, EV_VEL(e));
        ovar(&o, e->len);
    }
    k = o.sum;
    o32(&o, k);
}

static void count(void *c, uint8_t b) { (void)b; ++*(uint32_t *)c; }
uint32_t song_bytes(const song_t *s) { uint32_t n = 0u; song_pack(s, count, &n); return n; }

static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

int song_peek(const uint8_t *p, char name[17])
{
    uint32_t i;
    if (!p || r32(p) != MAGIC || (p[4] != 1u && p[4] != 2u)) return 0;
    for (i = 0u; i < 16u; i++) name[i] = (char)p[5u + i];
    name[16] = 0;
    return 1;
}

static int in(int8_t v, int32_t m) { return v >= -m && v <= m; }

int song_unpack(song_t *s, const uint8_t *p, uint32_t cap)
{
    uint32_t i, k, n, at = 21u, t = 0u, sum = 2166136261u, v2;
    song_new(s);
    if (cap < HEAD1 + 4u || !song_peek(p, s->name)) goto bad;
    v2 = p[4] == 2u;
    if (v2 && cap < HEAD1 + 7u + NTRK * (TRK_V2 - TRK_V1 + 2u + NDRM * 4u)) goto bad;
    s->bpm10 = (uint16_t)(p[at] | p[at + 1u] << 8); at += 2u;
    s->loop = p[at++]; s->grid = p[at++]; s->click = p[at++]; s->room = p[at++]; s->dtime = p[at++]; s->dfb = p[at++];
    s->loop_a = r32(p + at); s->loop_n = r32(p + at + 4u); at += 8u;
    if (v2) {
        s->vsrc = p[at++]; s->vlev = p[at++]; s->vshift = p[at++];
        for (i = 0u; i < 4u; i++) { s->veq[i] = (int8_t)p[at++]; if (!in(s->veq[i], 12)) goto bad; }
        if (s->vsrc >= NVS || s->vlev > 100u || s->vshift > 24u) goto bad;
    }
    for (i = 0u; i < NTRK; i++) {
        trk_t *q = &s->trk[i];
        for (k = 0u; k < (v2 ? TRK_V2 : TRK_V1); k++) ((uint8_t *)q)[k] = p[at++];
        q->name[8] = 0;
        if (q->vol > 100u || q->pan > 100u || q->rev > 100u || q->dly > 100u || q->cho > 100u || q->bright > 100u ||
            q->atk > 100u || q->rel > 100u || q->out > 16u || q->tight > 100u || q->mute > 1u || q->sing > 100u || q->own > 1u) goto bad;
        if (!v2) { q->inst = (uint8_t)inst_v1(q->inst); continue; }
        for (k = 0u; k < NPAR; k++) if (q->p[k] > 100u) goto bad;
        n = p[at] | (uint32_t)p[at + 1u] << 8; at += 2u;
        for (k = 0u; k < NDRM; k++)
            if (n >> k & 1u) {
                dedit_t *e = &q->drm[k];
                e->kit = p[at++]; e->tune = (int8_t)p[at++]; e->decay = (int8_t)p[at++]; e->level = (int8_t)p[at++];
                if (!in(e->tune, 24) || !in(e->decay, 50) || !in(e->level, 50)) goto bad;
            }
    }
    n = r32(p + at); at += 4u;
    if (n > MAX_EV || s->bpm10 < 300u || s->bpm10 > 3000u || s->loop > 1u || s->grid >= GRID_N || s->click > 1u ||
        s->room > 100u || s->dfb > 100u || s->loop_a > MAX_TICK || !s->loop_n || s->loop_n > MAX_TICK) goto bad;
    for (i = 0u; i < n; i++) {
        uint32_t v[2], h, w;
        uint8_t nt = 0u, vl = 0u;
        if (at + 9u > cap) goto bad;             /* (the smallest event and the sum) */
        h = p[at++];
        for (w = 0u; w < 2u; w++) {
            uint32_t sh = 0u;
            v[w] = 0u;
            do v[w] |= (uint32_t)(p[at] & 127u) << sh, sh += 7u; while (p[at++] & 128u && sh < 28u);
            if (!w) { nt = p[at++]; vl = p[at++]; }
        }
        t += v[0];
        if (t > MAX_TICK || nt > 127u || vl > 127u || v[1] > 65535u || h >> 4 > EV_BEND) goto bad;
        s->ev[i].a = EV_A(t, h & 15u, vl);
        s->ev[i].note = nt;
        s->ev[i].kind = (uint8_t)(h >> 4);
        s->ev[i].len = (uint16_t)v[1];
    }
    if (at + 4u > cap) goto bad;
    for (i = 0u; i < at; i++) sum = (sum ^ p[i]) * 16777619u;
    if (sum != r32(p + at)) goto bad;
    s->n = n;
    s->gen++;
    return 1;
bad:
    song_new(s);
    return 0;
}

uint32_t song_scan(const uint8_t *p, uint32_t cap, uint32_t *tag)
{
    char nm[17];
    uint32_t i, k, n, at, sum = 2166136261u;
    if (cap < HEAD1 + 4u || !song_peek(p, nm)) return 0u;
    at = 21u + 2u + 6u + 8u + (p[4] == 2u ? 7u : 0u);
    for (i = 0u; i < NTRK; i++) {
        at += p[4] == 2u ? TRK_V2 + 2u : TRK_V1;
        if (at + 4u > cap) return 0u;
        if (p[4] == 2u) for (k = p[at - 2u] | (uint32_t)p[at - 1u] << 8; k; k &= k - 1u) at += 4u;
    }
    if (at + 8u > cap) return 0u;
    n = r32(p + at); at += 4u;
    if (n > MAX_EV) return 0u;
    for (i = 0u; i < n; i++) {
        if (at + 9u > cap) return 0u;
        at++;
        for (k = 0u; k < 4u && p[at++] & 128u; k++) {}
        at += 2u;
        for (k = 0u; k < 4u && p[at++] & 128u; k++) {}
    }
    if (at + 4u > cap) return 0u;
    for (i = 0u; i < at; i++) sum = (sum ^ p[i]) * 16777619u;
    if (sum != r32(p + at)) return 0u;
    if (tag) *tag = sum;
    return at + 4u;
}
