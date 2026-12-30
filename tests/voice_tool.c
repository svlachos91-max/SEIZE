/* SPDX-License-Identifier: GPL-3.0-only
 * A recorded vocal (mono 16-bit 44100 Hz, raw) into a voice track: voice_tool IN.raw OUT.vce BPM | MAP (lines: second tick) [the most moments a second to try] */
#include <stdio.h>
#include <stdlib.h>
#include "../tools/listen.h"
int main(int c, char **a)
{
    FILE *f = fopen(a[3], "r"); double rate; uint32_t z;
    (void)c;
    if (f) { while (nmap < NMAP && fscanf(f, "%lf %lf", &msec[nmap], &mtick[nmap]) == 2) nmap++; fclose(f); }
    else { nmap = 2; msec[1] = 1; mtick[1] = atof(a[3]) * 192 / 60; }
    for (rate = c > 4 ? atof(a[4]) : 46; rate >= 21; rate -= rate > 26 ? 2 : .5) {
        int16_t s[32]; float x[32];
        f = fopen(a[1], "rb"); l_start(rate);
        while (!full && fread(s, 2, 32, f) == 32) { for (int i = 0; i < 32; i++) x[i] = s[i] / 32768.f; l_feed(x); }
        fclose(f);
        if (!full) break;
    }
    z = l_end();
    printf("%u morceaux, %u moments a %.1f/s (%.1f s), %u octets, plein %d\n", v.nseg, v.nfr, rate, v.nfr / rate, z, full);
    f = fopen(a[2], "wb"); fwrite(&v, 1, z, f); fclose(f); return 0;
}
