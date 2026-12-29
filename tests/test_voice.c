/* SPDX-License-Identifier: GPL-3.0-only
 * The voice track: takes over takes, erasing, order, against a plain model (which frame is heard at every moment). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "voice.h"
static vce_t v; static voc_t voc; static int fails;
#define OK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
#define N 40000
static int want[N];
static int at(uint32_t t) { const uint8_t *a, *b; float x; return vce_at(&v, (float)t + 0.5f, &a, &b, &x) ? a[1] | a[2] << 8 : -1; }
int main(void)
{
    uint32_t r, i, k, id = 1;
    voc_init(&voc); voc.level = 1.0f; voc.gate = 1.0f;
    srand(3);
    for (r = 0; r < 400; r++) {
        if (r % 25 == 0) { vce_new(&v); for (i = 0; i < N; i++) want[i] = -1; }
        if (rand() % 4) {               /* a take */
            vtake_t t; uint32_t a = (uint32_t)rand() % (N - 3000), n = 5 + (uint32_t)rand() % 250;
            vce_take(&t);
            for (k = 0; k < n; k++) {
                const uint32_t f = v.nfr;
                if (!vce_put(&v, &t, a + k * 640 / 64, 640, &voc)) break;
                v.f[f * 9 + 1] = (uint8_t)id; v.f[f * 9 + 2] = (uint8_t)(id >> 8);
                for (i = 0; i < 10; i++) want[a + k * 10 + i] = (int)id;
                id = id % 60000 + 1;
            }
            vce_done(&v);
        } else { uint32_t a = (uint32_t)rand() % N, b = a + (uint32_t)rand() % 6000; vce_erase(&v, a, b); vce_done(&v); for (i = a; i < b && i < N; i++) want[i] = -1; }
        v.sum = vce_sum(&v); OK(vce_ok(&v) && vce_bytes(&v) <= sizeof v);
        { uint32_t bad = 0; for (i = 0; i < N; i += 7) bad += at(i) != want[i]; if (bad > N / 7 / 100) { printf("tour %u: %u moments faux sur %u (morceaux %u)\n", r, bad, N / 7, v.nseg); fails++; } }
        for (i = 1; i < v.nseg; i++) OK(v.seg[i].t >= v.seg[i - 1].t);
        if (fails > 5) break;
    }
    printf(fails ? "voice: %d FAILED\n" : "voice: all ok\n", fails);
    return fails != 0;
}
