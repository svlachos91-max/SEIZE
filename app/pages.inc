/* SPDX-License-Identifier: GPL-3.0-only
 * The pages inside the sound (ENV again), a kit's drums, and the voice (FX again). */
#define C_WORD RGB(255, 214, 236)
#define C_NEW RGB(255, 196, 64)

/* The take over ticks a .. a + n: its loudness, w dots wide and h high. */
static void voice_strip(int32_t x0, int32_t y, int32_t w, int32_t h, uint32_t a, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < vce.nseg; i++) {
        const vseg_t *s = &vce.seg[i];
        const float k = (float)w / (float)n, f0 = ((float)s->t - (float)a) * k, fd = (float)s->step * (1.0f / 64.0f) * k;
        int32_t x = (int32_t)f0;
        const int32_t e = (int32_t)(f0 + fd * (float)s->n) + 1;
        if (e < 0 || x >= w || !s->n) continue;
        if (x < 0) x = 0;
        for (; x < e && x < w; x++) {
            uint32_t j = fd > 0.0f ? (uint32_t)fm_maxf(((float)x - f0) / fd, 0.0f) : 0u;
            int32_t v;
            if (j >= s->n) j = s->n - 1u;
            v = clamp((int32_t)(vce.f[(s->at + j) * VCE_FB] & 63u) - 14, 2, 30) * h / 30;
            if (v < 1) v = 1;
            cv_rect(x0 + x, y + h - v, 1, v, C_WORD);
        }
    }
}

static void sub_dots(uint32_t a, uint32_t n, uint32_t first)    /* where we are inside a button's pages */
{
    uint32_t i;
    for (i = 0u; i <= n; i++) cv_rect(230 - (int32_t)(n - i) * 9, TOP + 4, 6, 3, (i ? first + i - 1u : a) == ui.page ? C_WHITE : C_SEL);
}
static void sound_dots(void)
{
    if (inst_kit(song.trk[sel].inst)) sub_dots(PG_SOUND, 1u, PG_DRUM);
    else sub_dots(PG_SOUND, 5u, PG_WAVES);
}

static void d_sound(void)
{
    const trk_t *t = &song.trk[sel];
    const uint16_t c = TC[sel];
    uint32_t f0, f;
    int32_t i, y = TOP + 28;
    char s[24] = "";
    const char *fam = inst_family(t->inst, &f0);
    sound_dots();
    cv_text(8, TOP + 6, &FONT_XS, fam, c);
    if (t->sing) { s_cat(s, "SAYS THE WORDS "); s_num(s, t->sing); s_cat(s, "%"); text_r(236, TOP + 12, &FONT_T, s, C_WORD); }
    for (i = -2; i <= 2; i++, y += 20) {
        const int32_t k = t->inst + i;
        if (!i) cv_rect(8, y, 224, 19, C_SEL);
        if (k < 0 || k >= (int32_t)NINST) continue;
        if (!i) cv_rect(8, y, 4, 19, c);
        (void)inst_family((uint32_t)k, &f);
        cv_text(20, y + (i ? 3 : 1), i ? &FONT_XS : &FONT_B, inst_name((uint32_t)k), i ? f != f0 ? dim(C_SOFT, 4) : C_SOFT : C_WHITE);
        if (!i && t->own) text_r(226, y + 3, &FONT_XS, "CHANGED", C_NEW);
    }
    {   /* the shape of a note, and how bright */
        const int32_t x0 = 12, b = 188, h = 34, xa = 6 + t->atk * 60 / 100, xr = 10 + t->rel * 80 / 100, s1 = h * 7 / 10;
        const uint16_t g = dim(c, 2 + t->bright * 6 / 100);
        int32_t x;
        for (x = 0; x < xa; x++) { const int32_t q = h * x / xa; cv_rect(x0 + x, b - q, 1, q, g); }
        for (; x < 120; x++) { const int32_t d = x - xa, q = d < 24 ? h - (h - s1) * d / 24 : s1; cv_rect(x0 + x, b - q, 1, q, g); }
        for (x = 0; x < xr; x++) { const int32_t q = s1 * (xr - x) * (xr - x) / (xr * xr); cv_rect(x0 + 120 + x, b - q, 1, q, dim(g, 5)); }
    }
    cv_text(8, TOP + 172, &FONT_T, "HOLD SEL + SOUND: NEXT FAMILY", C_SOFT);
    text_r(232, TOP + 172, &FONT_T, "ENV: INSIDE IT", C_SOFT);
}

static const uint8_t *snd(void)         /* the selected track's 20 settings */
{
    static uint8_t q[NPAR];
    const trk_t *t = &song.trk[sel];
    if (t->own) return t->p;
    inst_params(t->inst, q);
    return q;
}
static void plot(int32_t x, int32_t y, int32_t *was, uint16_t c)        /* the next dot of a curve, joined to the last */
{
    const int32_t a = *was < y ? *was : y, b = *was < y ? y : *was;
    cv_rect(x, a, 1, b - a + 2, c);
    *was = y;
}
static void wave_pic(uint32_t w, int32_t x0, int32_t y, int32_t wd, int32_t h, uint16_t c)
{
    int32_t x, was;
    cv_rect(x0, y - h - 4, wd, 2 * h + 9, C_ROW);
    if (w >= NOSC) {                    /* a recording */
        for (x = 6; x < wd - 6; x += 3) {
            const int32_t v = 2 + (int32_t)((uint32_t)(x * 7919) % 97u) * h * (wd - x) / (97 * wd);
            cv_rect(x0 + x, y - v, 2, 2 * v, c);
        }
        return;
    }
    was = y - wave_at(w, 0u) * h / 32768;
    for (x = 0; x < wd; x++) plot(x0 + x, y - wave_at(w, (uint32_t)x * 512u / (uint32_t)wd) * h / 32768, &was, c);
}

static void d_waves(void)
{
    const uint8_t *q = snd();
    char s[24] = "";
    sound_dots();
    cv_text(12, TOP + 10, &FONT_XS, wave_name(q[P_W1]), C_WHITE);
    wave_pic(q[P_W1], 12, TOP + 60, 216, 26, TC[sel]);
    if (q[P_W1] >= NOSC) {
        cv_text(12, TOP + 116, &FONT_XS, "A RECORDING: IT PLAYS ALONE,", C_SOFT);
        cv_text(12, TOP + 132, &FONT_XS, "THROUGH THE FILTER", C_SOFT);
        return;
    }
    cv_text(12, TOP + 98, &FONT_XS, wave_name(q[P_W2]), C_WHITE);
    if (q[P_ST] > 24) s_cat(s, "+");
    s_num(s, q[P_ST] - 24);
    s_cat(s, " SEMITONES");
    text_r(228, TOP + 98, &FONT_XS, s, C_SOFT);
    wave_pic(q[P_W2], 12, TOP + 148, 216, 26, dim(TC[sel], 2 + q[P_MIX] * 5 / 100));
}

static void d_color(void)
{
    static const char *const N[4] = {"UNISON", "FM", "NOISE", "DRIVE"};
    static const char *const W[4] = {"MORE VOICES, A LITTLE APART", "WAVE 2 BENDS WAVE 1: BELLS", "BREATH, WIND", "WARM TO TORN"};
    const uint8_t *q = snd();
    uint32_t k;
    sound_dots();
    for (k = 0u; k < 4u; k++) {
        const int32_t y = TOP + 14 + (int32_t)k * 43, v = q[P_UNI + k];
        cv_text(12, y, &FONT_XS, N[k], C_WHITE);
        cv_text(78, y + 2, &FONT_T, W[k], C_SOFT);
        cv_rect(12, y + 20, 216, 12, C_ROW);
        cv_rect(12, y + 20, v * 216 / 100, 12, TC[sel]);
    }
}

static void d_filter(void)
{
    const uint8_t *q = snd();
    const float r = 2.0f - (float)q[P_RES] * 0.0185f;
    const uint16_t c = TC[sel];
    int32_t e, x, was;
    sound_dots();
    cv_text(12, TOP + 8, &FONT_XS, "LOW", C_SOFT);
    cv_text(90, TOP + 8, &FONT_XS, "WHAT GOES THROUGH", C_SOFT);
    cv_rect(12, TOP + 26, 216, 120, C_ROW);
    for (e = q[P_ENV] ? 1 : 0; e >= 0; e--) {   /* as far as the envelope opens it, then where it rests */
        const float fc = (float)q[P_CUT] * 2.0f + (e ? (float)q[P_ENV] * (0.05f * 28.3f) : 0.0f);
        was = -1;
        for (x = 0; x < 216; x++) {
            const float w = fm_exp2f(((float)x - fc) * (1.0f / 28.3f)), d = (1.0f - w * w) * (1.0f - w * w) + r * r * w * w;
            const int32_t y = clamp(TOP + 80 + (int32_t)(fm_log2f(d + 1e-6f) * 8.5f), TOP + 28, TOP + 144);
            if (was < 0) was = y;
            if (!e) cv_rect(12 + x, y, 1, TOP + 146 - y, dim(c, 2));
            plot(12 + x, y, &was, e ? dim(c, 4) : c);
        }
    }
    cv_text(12, TOP + 154, &FONT_XS, q[P_ENV] ? "EACH NOTE FALLS TO THE FULL LINE" : "IT STAYS WHERE IT IS", C_SOFT);
}

static void d_shape(void)
{
    const uint8_t *q = snd();
    const uint16_t c = TC[sel];
    const int32_t b = TOP + 150, h = 118, xa = q[P_A] * 60 / 100, xd = q[P_D] * 60 / 100, s = q[P_S] * h / 100, xr = q[P_R] * 60 / 100;
    int32_t x, was = b;
    sound_dots();
    cv_rect(12, TOP + 26, 216, b - TOP - 25, C_ROW);
    for (x = 0; x < 216; x++) {
        int32_t v;
        if (x < xa) v = h * x / xa;
        else if (x < 150) v = s + (int32_t)((float)(h - s) * fm_exp2f(-5.0f * (float)(x - xa) / (float)(xd + 1)));
        else v = (int32_t)((float)(s ? s : 2) * fm_exp2f(-5.0f * (float)(x - 150) / (float)(xr + 1)));
        cv_rect(12 + x, b - v, 1, v, dim(c, 2));
        plot(12 + x, b - v, &was, c);
    }
    cv_rect(162, TOP + 26, 1, b - TOP - 25, C_SOFT);
    cv_text(12, TOP + 156, &FONT_XS, "KEY DOWN", C_SOFT);
    cv_text(166, TOP + 156, &FONT_XS, "LET GO", C_SOFT);
}

static void d_motion(void)
{
    const uint8_t *q = snd();
    int32_t k, x, was;
    sound_dots();
    for (k = 0; k < 2; k++) {
        const int32_t y = TOP + 48 + k * 76, v = q[k ? P_LF : P_VIB];
        cv_text(12, y - 38, &FONT_XS, k ? "THE FILTER MOVES" : "THE PITCH MOVES", C_WHITE);
        cv_rect(12, y - 22, 216, 45, C_ROW);
        was = y;
        for (x = 0; x < 216; x++)
            plot(12 + x, y - (int32_t)(fm_sin_turns((float)x * (0.004f + 0.0004f * (float)q[P_RATE])) * (float)v * 0.2f), &was, TC[sel]);
    }
    cv_text(12, TOP + 156, &FONT_XS, q[P_GLD] ? "NOTES SLIDE INTO THE NEXT" : "GLIDE: NOTES SLIDE", C_SOFT);
}

static void d_drum(void)
{
    const trk_t *t = &song.trk[sel];
    uint32_t k;
    sound_dots();
    cv_text(8, TOP + 5, &FONT_XS, "PLAY A KEY TO PICK A DRUM", C_SOFT);
    for (k = 0u; k < NDRM; k++) {
        const dedit_t *e = &t->drm[k];
        const int32_t x = 4 + (int32_t)(k & 1u) * 118, y = TOP + 24 + (int32_t)(k >> 1) * 20;
        const int me = k == ui.drum;
        cv_rect(x, y, 114, 18, me ? C_SEL : C_ROW);
        if (me) cv_rect(x, y, 4, 18, TC[sel]);
        cv_text(x + 8, y + 2, &FONT_XS, DRUM_LANE[k], me ? C_WHITE : C_TEXT);
        if (e->kit) { char s[12] = ""; s_cut(s, KIT_NAME(e->kit - 1u), 7u); text_r(x + 111, y + 4, &FONT_T, s, C_NEW); }
        else if (e->tune || e->decay || e->level) cv_rect(x + 104, y + 7, 5, 5, C_NEW);
    }
}

static void d_voice(void)
{
    const uint32_t end = song_t1 < 8u * BAR ? 8u * BAR : song_t1;
    uint32_t k;
    char s[24] = "";
    sub_dots(PG_FX, 2u, PG_VOICE);
    cv_text(8, TOP + 5, &FONT_XS, vrec ? "RECORDING" : vce.nfr ? "THE TAKE" : "NO TAKE YET", vrec ? C_REC : C_WORD);
    s_num(s, (int32_t)(vce.nfr * 100u / VCE_FRAMES));
    s_cat(s, "% FULL");
    text_r(196, TOP + 5, &FONT_XS, s, C_SOFT);
    cv_rect(8, TOP + 24, 224, 30, C_ROW);
    voice_strip(8, TOP + 24, 224, 30, 0u, end);
    if (pos < end) cv_rect(8 + (int32_t)((float)pos * 224.0f / (float)end), TOP + 24, 1, 30, vrec ? C_REC : C_WHITE);
    for (k = 0u; k < VOC_BANDS; k++) {  /* what the vocoder hears now */
        const int32_t h = synth_singing || vrec ? clamp((int32_t)((voc_band_level(&voc, k) - 0.42f) * 75.0f), 0, 40) : 0;
        cv_rect(8 + (int32_t)k * 14, TOP + 100 - h, 12, h + 1, C_WORD);
    }
    cv_text(8, TOP + 104, &FONT_T, "WHO SINGS: SELECT A TRACK, KNOB 1", C_SOFT);
    for (k = 0u; k < NTRK; k++) {
        const int32_t x = 8 + (int32_t)k * 14, h = song.trk[k].sing * 20 / 100;
        cv_rect(x, TOP + 118, 12, 20, k == sel ? C_SEL : C_ROW);
        cv_rect(x, TOP + 138 - h, 12, h, TC[k]);
        if (k == sel) cv_rect(x, TOP + 140, 12, 2, C_WHITE);
    }
    cv_rect(8, TOP + 151, 7, 7, vin_live ? C_GO : C_SEL);
    cv_text(20, TOP + 146, &FONT_XS, vin_live ? "SOUND COMES IN" : "NO SOUND IN", vin_live ? C_GO : C_SOFT);
    if (!vin_live) text_r(232, TOP + 148, &FONT_T, VIN_HELP, C_SOFT);
    cv_text(8, TOP + 165, &FONT_XS, vrec ? "REC: STOP" : "REC: RECORD A VOICE", C_TEXT);
    if (vce.nfr && !vrec) text_r(232, TOP + 165, &FONT_XS, "HOLD: ERASE", C_TEXT);
}

static void d_veq(void)
{
    uint32_t k;
    sub_dots(PG_FX, 2u, PG_VOICE);
    cv_text(8, TOP + 5, &FONT_XS, "THE TONE OF THE WORDS", C_WORD);
    cv_rect(8, TOP + 90, 224, 1, C_SEL);
    for (k = 0u; k < 4u; k++) {
        const int32_t x = 20 + (int32_t)k * 60, h = song.veq[k] * 5;
        cv_rect(x + 8, TOP + 28, 4, 124, C_ROW);
        cv_rect(x + 6, h > 0 ? TOP + 90 - h : TOP + 90, 8, h > 0 ? h : -h, dim(C_WORD, 5));
        cv_rect(x, TOP + 87 - h, 20, 7, C_WORD);
    }
    cv_text(8, TOP + 162, &FONT_XS, "HEARD WHILE A TRACK SINGS", C_SOFT);
}
