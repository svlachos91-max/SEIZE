/* SPDX-License-Identifier: GPL-3.0-only */
#include "voice.h"
#include "fastmath.h"

void vce_new(vce_t *v) { v->magic = VCE_MAGIC; v->tag = v->sum = 0u; v->nseg = v->nfr = 0u; }

uint32_t vce_sum(const vce_t *v)
{
    const uint8_t *p = (const uint8_t *)&v->nseg;
    const uint32_t n = vce_bytes(v) - 12u;
    uint32_t i, s = 2166136261u;
    for (i = 0u; i < n; i++) s = (s ^ p[i]) * 16777619u;
    return s;
}

int vce_head_ok(const vce_t *v)
{
    uint32_t i;
    if (v->magic != VCE_MAGIC || v->nseg > VCE_SEG || v->nfr > VCE_FRAMES) return 0;
    for (i = 0u; i < v->nseg; i++)
        if (!v->seg[i].step || (uint32_t)v->seg[i].at + v->seg[i].n > v->nfr) return 0;
    return 1;
}
int vce_ok(const vce_t *v) { return vce_head_ok(v) && v->sum == vce_sum(v); }

static float seg_end(const vseg_t *s) { return (float)s->t + (float)((uint32_t)s->n * s->step) * (1.0f / 64.0f); }

int vce_at(const vce_t *v, float tick, const uint8_t **a, const uint8_t **b, float *t)
{
    uint32_t i;
    for (i = v->nseg; i-- > 0u;) {      /* (the newest first: a take over another, until vce_done) */
        const vseg_t *s = &v->seg[i];
        float x;
        uint32_t k;
        if (tick < (float)s->t || !s->n || tick >= seg_end(s)) continue;
        x = (tick - (float)s->t) * 64.0f / (float)s->step;
        k = (uint32_t)x;
        if (k >= s->n) k = s->n - 1u;
        *a = v->f + (s->at + k) * VCE_FB;
        *b = k + 1u < s->n ? *a + VCE_FB : 0;
        *t = fm_clampf(x - (float)k, 0.0f, 1.0f);
        return 1;
    }
    return 0;
}

/* ticks [t0, t1) out of s; 1: something of it stays after them, in *e */
static int cut(vseg_t *s, uint32_t t0, uint32_t t1, vseg_t *e)
{
    const uint32_t k0 = t0 <= s->t ? 0u : t0 - s->t > 0x3FFFFFu ? s->n : ((t0 - s->t) * 64u + s->step - 1u) / s->step;
    const uint32_t k1 = t1 <= s->t ? 0u : t1 - s->t > 0x3FFFFFu ? s->n : ((t1 - s->t) * 64u + s->step - 1u) / s->step;
    int more = 0;
    if (!s->n || k0 >= s->n || k1 <= k0) return 0;
    if (k1 < s->n) {
        *e = *s;
        e->t += k1 * s->step / 64u;
        e->at = (uint16_t)(s->at + k1);
        e->n = (uint16_t)(s->n - k1);
        more = 1;
    }
    s->n = (uint16_t)k0;
    return more;
}

void vce_erase(vce_t *v, uint32_t t0, uint32_t t1)
{
    uint32_t i, n = v->nseg;
    vseg_t e;
    for (i = 0u; i < n; i++)
        if (cut(&v->seg[i], t0, t1, &e)) {
            if (!v->seg[i].n) v->seg[i] = e;
            else if (v->nseg < VCE_SEG) v->seg[v->nseg++] = e;
        }
}

void vce_take(vtake_t *k) { k->seg = 0u; k->quiet = 0u; k->open = 0u; }

int vce_put(vce_t *v, vtake_t *k, uint32_t tick, uint16_t step, const voc_t *voc)
{
    const int silent = voc->level < 0.05f;
    vseg_t *s;
    if (silent) {
        if (!k->open || ++k->quiet < 6u) { if (!k->open) return 1; }
        else { k->open = 0u; return 1; }
    } else k->quiet = 0u;
    if (k->open) {                      /* (the song jumped back, its loop: another piece) */
        const uint32_t due = v->seg[k->seg].t + (uint32_t)v->seg[k->seg].n * v->seg[k->seg].step / 64u;
        if (tick + 24u < due || tick > due + 24u) k->open = 0u;
    }
    if (v->nfr >= VCE_FRAMES) return 0;
    if (!k->open) {
        if (v->nseg >= VCE_SEG) return 0;
        k->seg = v->nseg;
        s = &v->seg[k->seg];
        s->t = tick; s->at = v->nfr; s->n = 0u; s->step = step; s->zero = 0u;
        v->nseg++;
        k->open = 1u;
    }
    s = &v->seg[k->seg];
    vce_pack(voc, v->f + (uint32_t)v->nfr * VCE_FB);
    v->nfr++;
    s->n++;
    return 1;
}


void vce_done(vce_t *v)
{
    uint32_t i, k, at = 0u;
    /* the later take wins where two were made over the same bars */
    for (i = 1u; i < v->nseg; i++) {
        const uint32_t a = v->seg[i].t, b = (uint32_t)(seg_end(&v->seg[i]) + 0.5f);
        uint32_t j;
        vseg_t e;
        if (!v->seg[i].n) continue;
        for (j = 0u; j < i; j++)
            if (cut(&v->seg[j], a, b, &e)) {
                if (!v->seg[j].n) v->seg[j] = e;
                else if (v->nseg < VCE_SEG) {   /* (it stays older than the takes after it) */
                    for (k = v->nseg; k > j + 1u; k--) v->seg[k] = v->seg[k - 1u];
                    v->seg[j + 1u] = e;
                    v->nseg++; i++; j++;
                }
            }
    }
    /* gone ones out, then by where their frames are: the frames close up in place */
    for (i = k = 0u; i < v->nseg; i++) if (v->seg[i].n) v->seg[k++] = v->seg[i];
    v->nseg = (uint16_t)k;
    for (i = 1u; i < k; i++) {
        const vseg_t x = v->seg[i];
        uint32_t j = i;
        for (; j && v->seg[j - 1u].at > x.at; j--) v->seg[j] = v->seg[j - 1u];
        v->seg[j] = x;
    }
    for (i = 0u; i < k; i++) {
        vseg_t *s = &v->seg[i];
        uint32_t j;
        for (j = 0u; s->at != at && j < (uint32_t)s->n * VCE_FB; j++) v->f[at * VCE_FB + j] = v->f[(uint32_t)s->at * VCE_FB + j];
        s->at = (uint16_t)at;
        at += s->n;
    }
    v->nfr = (uint16_t)at;
    for (i = 1u; i < k; i++) {          /* and by time */
        const vseg_t x = v->seg[i];
        uint32_t j = i;
        for (; j && v->seg[j - 1u].t > x.t; j--) v->seg[j] = v->seg[j - 1u];
        v->seg[j] = x;
    }
    for (; k < VCE_SEG; k++) { v->seg[k].t = 0u; v->seg[k].at = v->seg[k].n = v->seg[k].step = v->seg[k].zero = 0u; }
}

/* A frame: the loudest band (64 steps of 4/3 dB), how much of it hisses (4), then each band 0..15, 3 dB apart, under it. */
void vce_pack(const voc_t *voc, uint8_t f[VCE_FB])
{
    uint8_t w[VOC_FRAME];
    uint32_t b, top = 0u;
    voc_store(voc, w);
    for (b = 0u; b < VOC_BANDS; b++) if (w[b] > top) top = w[b];
    f[0] = (uint8_t)((top + 2u) / 4u > 63u ? 63u : (top + 2u) / 4u);
    top = f[0] * 4u;
    f[0] |= (uint8_t)(((uint32_t)w[VOC_BANDS] * 3u + 127u) / 255u << 6);
    for (b = 0u; b < VOC_BANDS; b++) {
        const uint32_t d = w[b] >= top ? 0u : (top - w[b] + 4u) / 9u, q = !top || d > 14u ? 0u : 15u - d;
        if (b & 1u) f[1u + b / 2u] |= (uint8_t)(q << 4); else f[1u + b / 2u] = (uint8_t)q;
    }
}

static void unpack(const uint8_t *f, uint8_t w[VOC_FRAME])
{
    const uint32_t top = (f[0] & 63u) * 4u;
    uint32_t b;
    for (b = 0u; b < VOC_BANDS; b++) {
        const uint32_t q = f[1u + b / 2u] >> (b & 1u ? 4 : 0) & 15u, d = (15u - q) * 9u;
        w[b] = (uint8_t)(q && top > d ? top - d : 0u);
    }
    w[VOC_BANDS] = (uint8_t)((f[0] >> 6) * 85u);
    w[VOC_BANDS + 1u] = (uint8_t)(top > 90u ? top > 216u ? 255u : (top - 90u) * 2u : 0u);
}

void vce_play(voc_t *voc, const uint8_t *a, const uint8_t *b, float t)
{
    uint8_t x[VOC_FRAME], y[VOC_FRAME];
    if (a) unpack(a, x);
    if (b) unpack(b, y);
    voc_play(voc, a ? x : 0, b ? y : 0, t);
}
