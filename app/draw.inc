/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE's screens. A line on top (where we are), the page, and the four knobs at the foot, always. Drawn in two strips. */
static const uint16_t TC[NTRK] = {RGB(255, 112, 96), RGB(255, 152, 72), RGB(255, 196, 64), RGB(224, 224, 80), RGB(160, 226, 88), RGB(96, 222, 120),
    RGB(72, 218, 168), RGB(72, 210, 214), RGB(84, 184, 246), RGB(104, 152, 255), RGB(140, 128, 255), RGB(176, 120, 255), RGB(214, 116, 246),
    RGB(244, 116, 210), RGB(255, 116, 170), RGB(255, 128, 136)};
#define C_BG RGB(14, 16, 22)
#define C_ROW RGB(24, 27, 36)
#define C_SEL RGB(44, 50, 66)
#define C_SOFT RGB(136, 144, 160)
#define C_TEXT RGB(226, 230, 238)
#define C_REC RGB(255, 72, 72)
#define C_GO RGB(96, 226, 128)
#define TOP 18
#define FOOT 206

static uint16_t dim(uint16_t c, int32_t q)      /* q / 8 of a colour */
{
    const int32_t r = (c >> 11) * q >> 3, g = (c >> 5 & 63) * q >> 3, b = (c & 31) * q >> 3;
    return (uint16_t)(r << 11 | g << 5 | b);
}

/* The song's picture: a track's row is 10 dots high, by pitch, a column 1 / 180 of what is shown. */
#define OVW 180
static uint16_t ov[NTRK][OVW] PLAT_POOL;
static uint32_t ov_a, ov_n;             /* ticks shown */
static void overview(void)
{
    static uint32_t gen = 0xFFFFFFFFu, a0, n0;
    static const uint8_t ZB[5] = {0, 64, 32, 16, 8};
    uint8_t lo[NTRK], hi[NTRK];
    uint32_t i, k;
    ov_n = ui.zoom ? ZB[ui.zoom] * BAR : song_t1 < 8u * BAR ? 8u * BAR : song_t1;
    ov_a = ui.zoom ? pos / ov_n * ov_n : 0u;
    if (!ui.zoom && song.loop && song.loop_a + song.loop_n > ov_n) ov_n = song.loop_a + song.loop_n;
    if (gen == song.gen && a0 == ov_a && n0 == ov_n) return;
    gen = song.gen; a0 = ov_a; n0 = ov_n;
    for (k = 0u; k < NTRK; k++) {
        lo[k] = 127u; hi[k] = 0u;
        for (i = 0u; i < OVW; i++) ov[k][i] = 0u;
    }
    for (i = 0u; i < song.n; i++) {
        const uint32_t t = EV_TRK(&song.ev[i]);
        if (song.ev[i].kind != EV_NOTE) continue;
        if (song.ev[i].note < lo[t]) lo[t] = song.ev[i].note;
        if (song.ev[i].note > hi[t]) hi[t] = song.ev[i].note;
    }
    for (k = 0u; k < NTRK; k++) while (hi[k] < lo[k] + 9 && hi[k] < 127u) { hi[k]++; if (lo[k]) lo[k]--; }
    for (i = 0u; i < song.n; i++) {
        const ev_t *e = &song.ev[i];
        const uint32_t t = EV_T(e), n = EV_TRK(e);
        int32_t x, x1, y;
        if (t >= ov_a + ov_n) break;
        if (e->kind != EV_NOTE || t + e->len < ov_a) continue;
        x = t < ov_a ? 0 : (int32_t)((float)(t - ov_a) * OVW / (float)ov_n);
        x1 = (int32_t)((float)(t + e->len - ov_a) * OVW / (float)ov_n);
        y = (e->note - lo[n]) * 9 / (hi[n] - lo[n]);
        if (x1 > OVW - 1) x1 = OVW - 1;
        if (x1 > x) x1--;
        for (; x <= x1; x++) ov[n][x] |= (uint16_t)(1u << y);
    }
}

static void text_r(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s), y, f, s, c); }
static void text_fit(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, int32_t w)
{
    char t[24];
    uint32_t i;
    for (i = 0u; i < 23u && s[i]; i++) t[i] = s[i];
    t[i] = 0;
    while (i && text_w(f, t) > w) t[--i] = 0;
    cv_text(x, y, f, t, c);
}

static void d_song(void)
{
    const int32_t rh = 11, x0 = 58;
    uint32_t k;
    int32_t x, y;
    overview();
    for (k = 0u; k < NTRK; k++) {
        const int on = heard(k), me = k == sel;
        const uint16_t c = on ? TC[k] : RGB(70, 74, 84);
        const float lv = synth_level[k];
        char n[4] = "";
        y = TOP + 4 + (int32_t)k * rh;
        cv_rect(0, y, 240, rh - 1, me ? C_SEL : k & 1u ? C_BG : C_ROW);
        cv_rect(0, y, me ? 4 : 2, rh - 1, c);
        s_num(n, (int32_t)k + 1);
        text_fit(7, y - 1, &FONT_T, trk_name(k), me ? C_WHITE : on ? C_TEXT : C_SOFT, 47);
        x = clamp((int32_t)(lv * 10.0f), 0, rh - 1);
        if (x > 0) cv_rect(54, y + rh - 1 - x, 2, x, c);
        for (x = 0; x < OVW; x++) {
            uint32_t m = ov[k][x];
            int32_t b = 0;
            for (; m; m >>= 1, b++) if (m & 1u) cv_pset(x0 + x, y + 9 - b, c);
        }
    }
    if (song.loop && song.loop_a < ov_a + ov_n && song.loop_a + song.loop_n > ov_a) {
        const int32_t a = song.loop_a <= ov_a ? 0 : (int32_t)((float)(song.loop_a - ov_a) * OVW / (float)ov_n);
        int32_t b = (int32_t)((float)(song.loop_a + song.loop_n - ov_a) * OVW / (float)ov_n);
        if (b > OVW) b = OVW;
        cv_rect(x0 + a, TOP + 1, b - a < 2 ? 2 : b - a, 3, C_GO);
        cv_rect(x0 + a, TOP + 4, 1, 16 * rh, dim(C_GO, 5));
        if (b < OVW) cv_rect(x0 + b, TOP + 4, 1, 16 * rh, dim(C_GO, 5));
    }
    if (pos >= ov_a && pos < ov_a + ov_n) cv_rect(x0 + (int32_t)((float)(pos - ov_a) * OVW / (float)ov_n), TOP + 1, 1, 3 + 16 * rh, recording ? C_REC : C_WHITE);
}

static void d_notes(void)
{
    const uint32_t g = grid(), span = 32u * g < BAR ? BAR : 32u * g > 8u * BAR ? 8u * BAR : 32u * g, at = playing ? pos : ui.cur_t, a = at / span * span;
    const int32_t x0 = 30, w = 208, rh = 8, rows = 21, y0 = TOP + 2;
    const int kit = inst_kit(song.trk[sel].inst);
    const uint16_t c = TC[sel];
    int32_t i, r, x, y, hi = ui.top_n;
    uint32_t t;
    if (ui.cur_n > hi - 1) hi = ui.cur_n + 2;
    if (ui.cur_n < hi - rows + 2) hi = ui.cur_n + rows - 2;
    ui.top_n = hi = clamp(hi, rows - 1, 127);
    for (r = 0; r < rows; r++) {
        const int32_t n = hi - r, p = n % 12, black = p == 1 || p == 3 || p == 6 || p == 8 || p == 10;
        y = y0 + r * rh;
        cv_rect(x0, y, w, rh - 1, n == ui.cur_n ? C_SEL : black ? C_BG : C_ROW);
        cv_rect(0, y, x0 - 2, rh - 1, kit ? C_ROW : black ? RGB(40, 44, 54) : RGB(150, 156, 170));
        if (n == ui.cur_n || (!kit && !p)) {
            char s[6] = "";
            if (kit) s_num(s, n); else s_note(s, n);
            cv_rect(0, y, x0 - 2, rh - 1, n == ui.cur_n ? c : RGB(200, 206, 218));
            cv_text(3, y - 2, &FONT_T, s, C_BLACK);
        }
    }
    for (t = a; t < a + span; t += g < PPQ ? PPQ : g) {
        x = x0 + (int32_t)((t - a) * (uint32_t)w / span);
        cv_rect(x, y0, 1, rows * rh, t % BAR ? RGB(38, 42, 54) : RGB(84, 92, 112));
    }
    for (i = (int32_t)song_find(&song, a > 32u * BAR ? a - 32u * BAR : 0u); i < (int32_t)song.n && EV_T(&song.ev[i]) < a + span; i++) {
        const ev_t *e = &song.ev[i];
        const uint32_t s = EV_T(e), en = s + e->len;
        int32_t x1;
        if (e->kind != EV_NOTE || EV_TRK(e) != sel || en <= a) continue;
        x = s < a ? x0 : x0 + (int32_t)((s - a) * (uint32_t)w / span);
        x1 = en > a + span ? x0 + w : x0 + (int32_t)((en - a) * (uint32_t)w / span);
        if (kit && x1 > x + 5) x1 = x + 5;
        r = hi - e->note;
        if (r < 0) cv_rect(x, y0, 3, 2, c);                     /* there are notes above, below */
        else if (r >= rows) cv_rect(x, y0 + rows * rh - 3, 3, 2, c);
        else cv_rect(x, y0 + r * rh, x1 - x < 3 ? 2 : x1 - x - 1, rh - 1, dim(c, 4 + (int32_t)EV_VEL(e) / 32));
    }
    if (ui.cur_t >= a && ui.cur_t < a + span) {
        const int32_t cw = (int32_t)(g * (uint32_t)w / span);
        x = x0 + (int32_t)((ui.cur_t - a) * (uint32_t)w / span);
        y = y0 + (hi - ui.cur_n) * rh;
        cv_rect(x, y - 1, cw, 1, C_WHITE); cv_rect(x, y + rh - 1, cw, 1, C_WHITE);
        cv_rect(x, y - 1, 1, rh + 1, C_WHITE); cv_rect(x + cw - 1, y - 1, 1, rh + 1, C_WHITE);
    }
    if (pos >= a && pos < a + span) cv_rect(x0 + (int32_t)((pos - a) * (uint32_t)w / span), y0, 1, rows * rh, recording ? C_REC : C_GO);
}

static void d_sound(void)
{
    const trk_t *t = &song.trk[sel];
    const uint16_t c = TC[sel];
    int32_t i, y = TOP + 6;
    for (i = -2; i <= 2; i++, y += 20) {
        const int32_t k = t->inst + i;
        if (!i) cv_rect(8, y, 224, 19, C_SEL);
        if (k < 0 || k >= (int32_t)NINST) continue;
        if (!i) cv_rect(8, y, 4, 19, c);
        cv_text(20, y + (i ? 3 : 1), i ? &FONT_XS : &FONT_B, INST_NAME[k], i ? i == 1 || i == -1 ? C_SOFT : dim(C_SOFT, 5) : C_WHITE);
    }
    {   /* the shape of a note, and how bright */
        const int32_t x0 = 12, b = 196, h = 62, xa = 6 + t->atk * 60 / 100, xr = 10 + t->rel * 80 / 100, s = b - h * 7 / 10;
        const uint16_t f = dim(c, 2 + t->bright * 6 / 100);
        int32_t x;
        for (x = 0; x < xa; x++) { const int32_t q = h * x / xa; cv_rect(x0 + x, b - q, 1, q, f); }
        for (; x < 120; x++) { const int32_t d = x - xa, q = d < 24 ? h - (h * 3 / 10) * d / 24 : b - s; cv_rect(x0 + x, b - q, 1, q, f); }
        for (x = 0; x < xr; x++) { const int32_t q = (b - s) * (xr - x) * (xr - x) / (xr * xr); cv_rect(x0 + 120 + x, b - q, 1, q, dim(f, 5)); }
        cv_rect(x0, b, 216, 1, C_SEL);
    }
}

static void d_mix(void)
{
    uint32_t k;
    for (k = 0u; k < NTRK; k++) {
        const trk_t *t = &song.trk[k];
        const int32_t x = 1 + (int32_t)k * 15, b = TOP + 142, h = 124, v = t->vol * h / 100, l = clamp((int32_t)(synth_level[k] * 170.0f), 0, h);
        const uint16_t c = heard(k) ? TC[k] : RGB(70, 74, 84);
        char n[4] = "";
        if (k == sel) cv_rect(x - 1, TOP + 2, 15, 184, C_SEL);
        cv_rect(x + 5, b - h, 3, h, RGB(46, 50, 62));
        if (l) cv_rect(x + 5, b - l, 3, l, c);
        cv_rect(x + 1, b - v - 2, 11, 5, k == sel ? C_WHITE : c);
        cv_rect(x + 1, b + 8, 11, 3, RGB(46, 50, 62));          /* pan */
        cv_rect(x + 1 + t->pan * 9 / 100, b + 7, 2, 5, c);
        s_num(n, (int32_t)k + 1);
        cv_text(x + (13 - text_w(&FONT_T, n)) / 2, b + 13, &FONT_T, n, k == sel ? C_WHITE : C_SOFT);
        if (t->out) cv_rect(x + 3, b + 28, 7, 7, RGB(96, 180, 255));
        if (t->mute) cv_rect(x + 3, b + 37, 7, 3, C_REC);
    }
}

static void line(int32_t y, const char *a, const char *b, uint16_t c)
{
    cv_text(12, y, &FONT_XS, a, C_SOFT);
    text_r(228, y, &FONT_XS, b, c);
}

static void d_tempo(void)
{
    char t[16] = "";
    const uint32_t b = playing ? pos % BAR / PPQ : 0u;
    uint32_t i;
    s_num(t, song.bpm10 / 10); s_cat(t, "."); s_num(t, song.bpm10 % 10);
    cv_text(12, TOP + 8, &FONT_L, t, C_WHITE);
    text_r(228, TOP + 18, &FONT_XS, "BEATS A MINUTE", C_SOFT);
    for (i = 0u; i < 4u; i++) cv_rect(12 + (int32_t)i * 55, TOP + 52, 50, 10, playing && b == i ? i ? C_TEXT : C_GO : C_SEL);
    line(TOP + 78, "GRID", GRID_NAME[song.grid], C_TEXT);
    t[0] = 0; s_num(t, song.trk[sel].tight); s_cat(t, "%");
    line(TOP + 98, "THIS TRACK, PULLED TO THE GRID", t, TC[sel]);
    line(TOP + 118, "CLICK WHILE RECORDING", song.click ? "ON" : "OFF", C_TEXT);
    line(TOP + 148, "THE NOTES THEMSELVES", "STAY AS PLAYED", C_SOFT);
}

static void d_fx(void)
{
    const trk_t *t = &song.trk[sel];
    char s[12];
    int32_t i;
    line(TOP + 8, "THE ROOM, FOR ALL", "", C_TEXT);
    for (i = 0; i < 36; i++) { const int32_t h = 40 - 40 * i * (110 - song.room) / 3600; if (h > 0) cv_rect(12 + i * 6, TOP + 70 - h, 4, h, dim(RGB(120, 170, 255), 7 - i / 6)); }
    line(TOP + 80, "THIS TRACK", trk_name(sel), TC[sel]);
    s[0] = 0; s_num(s, t->rev); line(TOP + 100, "REVERB (PAGE MIX)", s, C_TEXT);
    s[0] = 0; s_num(s, t->dly); line(TOP + 120, "DELAY", s, C_TEXT);
    line(TOP + 140, "DELAY TIME, FOR ALL", DT_NAME[song.dtime % NDT], C_TEXT);
    s[0] = 0; s_num(s, t->cho); line(TOP + 160, "CHORUS", s, C_TEXT);
}

static void d_files(void)
{
    uint32_t i;
    for (i = 0u; i < NSLOT + 2u; i++) {
        const int32_t y = TOP + 4 + (int32_t)i * 23;
        char t[17] = "", n[4] = "";
        const int there = i >= NSLOT || song_peek(plat_data(SLOT_AT(i)), t);
        cv_rect(6, y, 228, 21, i == ui.item ? C_SEL : C_ROW);
        if (i == ui.item) cv_rect(6, y, 4, 21, C_GO);
        if (i < NSLOT) { s_num(n, (int32_t)i + 1); cv_text(18, y + 4, &FONT_XS, n, C_SOFT); }
        cv_text(36, y + 4, &FONT_XS, i == NSLOT ? "DEMO: JUST TO BE" : i > NSLOT ? "NEW SONG" : there ? t[0] ? t : "SONG" : "FREE", there ? C_TEXT : C_SOFT);
        if (i == set.slot) text_r(228, y + 4, &FONT_XS, dirty ? "OPEN, CHANGED" : "OPEN", dirty ? RGB(255, 196, 64) : C_GO);
    }
    cv_text(12, TOP + 146, &FONT_XS, "SEL: OPEN IT", C_TEXT);
    text_r(228, TOP + 146, &FONT_XS, "SAVE: SAVE IN IT", C_TEXT);
    cv_text(12, TOP + 166, &FONT_T, "MIDI FILES: FROM THE WEB PAGE, OVER USB", C_SOFT);
}

static void d_top(uint32_t now)
{
    char t[40] = "";
    const uint16_t c = TC[sel];
    cv_rect(0, 0, 240, TOP, RGB(26, 30, 40));
    if (ui.msg_until && now < ui.msg_until) {
        cv_rect(0, 0, 240, TOP, RGB(52, 60, 80));
        s_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { s_cat(t, "  "); __builtin_strncat(t, ui.msg[1], 39u - __builtin_strlen(t)); }
        cv_text((240 - text_w(&FONT_XS, t)) / 2, 1, &FONT_XS, t, C_WHITE);
        return;
    }
    if (recording) cv_rect(6, 5, 8, 8, C_REC);
    else if (playing) { int32_t i; for (i = 0; i < 5; i++) cv_rect(6 + 2 * i, 4 + i, 2, 10 - 2 * i, C_GO); }
    else cv_rect(6, 5, 8, 8, C_SOFT);
    if (count_in > 0) { s_cat(t, "IN "); s_num(t, (count_in + (int32_t)PPQ - 1) / (int32_t)PPQ); } else s_pos(t, pos);
    cv_text(20, 1, &FONT_XS, t, count_in > 0 ? C_REC : C_WHITE);
    t[0] = 0;
    s_num(t, (int32_t)sel + 1); s_cat(t, " "); s_cat(t, trk_name(sel));
    cv_text(66, 1, &FONT_XS, t, c);
    if (song.trk[sel].mute || solo) text_r(236, 1, &FONT_XS, solo ? "SOLO" : "MUTED", C_REC);
    else text_r(236, 1, &FONT_XS, ui.page == PG_SONG ? song.name[0] ? song.name : "NEW SONG" : PG_NAME[ui.page], C_SOFT);
}

static void d_foot(uint32_t now)
{
    int k;
    cv_rect(0, FOOT - 1, 240, 35, RGB(20, 23, 31));
    for (k = 0; k < 4; k++) {
        const char *l;
        char v[16];
        int32_t p, x = k * 60;
        const int me = ui.knob == k && now < ui.knob_until;
        knob_text(k, &l, v, &p);
        if (k) cv_rect(x, FOOT + 3, 1, 28, C_SEL);
        cv_text(x + (60 - text_w(&FONT_T, l)) / 2, FOOT, &FONT_T, l, me ? C_WHITE : C_SOFT);
        text_fit(x + clamp((60 - text_w(&FONT_XS, v)) / 2, 2, 60), FOOT + 13, &FONT_XS, v, me ? TC[sel] : C_TEXT, 57);
        if (p >= 0) {
            cv_rect(x + 6, FOOT + 30, 48, 3, C_SEL);
            cv_rect(x + 6, FOOT + 30, clamp(p, 0, 100) * 48 / 100, 3, me ? C_WHITE : TC[sel]);
        }
    }
}

static void draw(void)
{
    static void (*const PAGE[NPG])(void) = {d_song, d_notes, d_sound, d_mix, d_tempo, d_fx, d_files};
    const uint32_t now = plat_ms();
    uint32_t k;
    int s;
    for (s = 0; s < 2; s++) {
        cv_begin(240u, 120u, C_BG);
        cv_oy = -120 * s;
        PAGE[ui.page]();
        if (!s) d_top(now); else d_foot(now);
        cv_blit(0, (uint32_t)(120 * s));
    }
    for (k = 0u; k < NTRK; k++) synth_level[k] *= 0.80f;
}
