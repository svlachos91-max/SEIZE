/* SPDX-License-Identifier: GPL-3.0-only
 * SEIZE: a 16-track MIDI sequencer for the FM-1. Seven pages, a button each, four knobs a page (ENV again: inside the
 * sound; FX again: the voice); three knobs that are the same everywhere: SELECT the track, ALGO the bar, PRESET the sound. Part of fm1-base's unity build. */
#include "fastmath.h"
#include "song.h"
#include "synth.h"
#include "voice.h"
#include "demo.inc"
#include "demo_voice.inc"
#include "gm.inc"

enum { PG_SONG, PG_NOTES, PG_SOUND, PG_MIX, PG_TEMPO, PG_FX, PG_FILES, PG_WAVES, PG_COLOR, PG_FILTER, PG_SHAPE, PG_MOTION, PG_DRUM, PG_VOICE, PG_VEQ, PG_WEB, NPG };
static const char *const PG_NAME[NPG] = {"SONG", "NOTES", "SOUND", "MIX", "TEMPO", "EFFECTS", "SONGS", "WAVES", "COLOUR", "FILTER", "SHAPE", "MOTION",
    "DRUMS", "VOICE", "VOICE TONE", "WEB PAGE"};
static const uint8_t PG_BTN[NPG] = {B_HOME, B_EDIT, B_ENV, B_GLO, B_LFO, B_FX, B_SAVE, B_ENV, B_ENV, B_ENV, B_ENV, B_ENV, B_ENV, B_FX, B_FX, B_SAVE};
#define NDT 6u
static const char *const DT_NAME[NDT] = {"1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4."};
static const uint8_t DT_T[NDT] = {48, 64, 96, 144, 192, 255};   /* ticks (1/4. : 288, held under 255 by the line anyway) */

typedef struct {
    uint32_t magic;
    uint8_t slot;                       /* the song opened at power-on; NSLOT: the demo */
    uint8_t in16;                       /* MIDI in: 0 all to the selected track, 1 channel n to track n */
    uint8_t sync;                       /* 0 own clock, 1 follows MIDI clock, 2 own clock and sends it */
    int8_t oct;
} set_t;
#define SET_MAGIC 0x31535A53u
static set_t set;

static song_t song PLAT_POOL;
static uint8_t dirty;
static uint32_t sel;                    /* the selected track */
static uint32_t solo;                   /* tracks */
static volatile uint32_t song_t1;       /* the song's end */
static uint8_t any_tight;

/* the transport: the render owns pos while it runs */
static volatile uint8_t playing, recording, ended;
static volatile uint32_t pos;
static volatile int32_t count_in;       /* ticks left before a take starts */
static uint32_t acc;
static float tick_smp = 100.0f;         /* samples a tick */
static uint32_t clk_left, clk_ph, clk_inc;
static float clk_amp;

static struct {
    uint8_t page, zoom, sel_used, item, asked;
    int8_t knob;
    uint32_t knob_until, msg_until, btn, keys, sel_t, play_t, rec_t, seq_t, save_t, draw_ms, asked_ms;
    char msg[2][28];
    uint32_t cur_t;                     /* the note cursor */
    int32_t cur_n;
    uint32_t len;                       /* a new note's */
    uint8_t vel;
    int32_t top_n;                      /* the roll's highest note */
    uint8_t knote[NKEYS], ktrk[NKEYS];  /* what a held key plays */
    uint32_t keep_gen, hit_ms;
    uint8_t drum, drum_note;            /* the drum being changed: its lane, and the key that played it */
} ui;

/* ----------------------------------------------------------------- text --- */
static char *s_cat(char *d, const char *s) { while (*d) d++; while ((*d = *s++)) d++; return d; }
/* at most n characters more */
static void s_cut(char *d, const char *s, uint32_t n)
{
    while (*d) d++;
    while (s && *s && n--) *d++ = *s++;
    *d = 0;
}
static char *s_num(char *d, int32_t v)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    while (*d) d++;
    if (v < 0) *d++ = '-';
    do t[n++] = (char)('0' + u % 10u); while (u /= 10u);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}
static void s_note(char *d, int32_t n)
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    s_cat(d, N[n % 12]);
    s_num(d, n / 12 - 1);
}
static void s_pos(char *d, uint32_t t) { s_num(d, (int32_t)(t / BAR) + 1); s_cat(d, "."); s_num(d, (int32_t)(t % BAR / PPQ) + 1); }
static const char *trk_name(uint32_t t) { return song.trk[t].name[0] ? song.trk[t].name : inst_name(song.trk[t].inst); }
static int32_t key_base(uint32_t trk) { return (inst_kit(song.trk[trk].inst) ? 36 : 53) + 12 * set.oct; }      /* the lowest key: F, a kit's kick */

void app_say(const char *a, const char *b)
{
    ui.msg[0][0] = ui.msg[1][0] = 0;
    s_cut(ui.msg[0], a, 27u);
    s_cut(ui.msg[1], b, 27u);
    ui.msg_until = plat_ms() + 1500u;
    if (ann_on()) {
        char t[60];
        t[0] = 0;
        s_cat(t, ui.msg[0]);
        s_cat(t, " ");
        s_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

/* ------------------------------------------------------------ MIDI out --- */
static struct { float left; uint8_t ch, note, on; } mo[64];
static void out_note(uint32_t ch, uint32_t note, uint32_t vel, float smp)
{
    uint32_t i, k = 0u;
    float m = 1e12f;
    for (i = 0u; i < 64u; i++) {
        if (!mo[i].on) { k = i; break; }
        if (mo[i].left < m) { m = mo[i].left; k = i; }
    }
    if (mo[k].on) plat_midi_send(0x08u | (0x80u | mo[k].ch) << 8 | (uint32_t)mo[k].note << 16, TO_USB);
    plat_midi_send(0x09u | (0x90u | ch) << 8 | note << 16 | vel << 24, TO_USB);
    mo[k].ch = (uint8_t)ch; mo[k].note = (uint8_t)note; mo[k].left = smp; mo[k].on = 1u;
}
static void out_run(float smp)          /* smp < 0: all off now */
{
    uint32_t i;
    for (i = 0u; i < 64u; i++)
        if (mo[i].on && (smp < 0.0f || (mo[i].left -= smp) <= 0.0f)) {
            mo[i].on = 0u;
            plat_midi_send(0x08u | (0x80u | mo[i].ch) << 8 | (uint32_t)mo[i].note << 16, TO_USB);
        }
}
static void out_rt(uint32_t st) { if (set.sync == 2u) plat_midi_send(0x0Fu | st << 8, TO_USB); }

/* ------------------------------------------------------- the audio render --- */
static int heard(uint32_t trk) { return !song.trk[trk].mute && (!solo || (solo >> trk & 1u)); }

static void fire(uint32_t a, uint32_t b)        /* the events played in [a, b) */
{
    const uint32_t w = any_tight ? 384u : 0u;
    uint32_t i;
    for (i = song_find(&song, a > w ? a - w : 0u); i < song.n && EV_T(&song.ev[i]) < b + w; i++) {
        const ev_t *e = &song.ev[i];
        const uint32_t t = song_eff(&song, e), trk = EV_TRK(e), out = song.trk[trk].out;
        if (t < a || t >= b || !heard(trk)) continue;
        if (e->kind == EV_NOTE) {
            const float smp = (float)e->len * tick_smp;
            synth_on(trk, e->note, EV_VEL(e), (uint32_t)smp + 1u);
            if (out) out_note(out - 1u, e->note, EV_VEL(e), smp);
        } else if (e->kind == EV_CC) {
            synth_cc(trk, e->note, EV_VEL(e));
            if (out) plat_midi_send(0x0Bu | (0xB0u | (out - 1u)) << 8 | (uint32_t)e->note << 16 | EV_VEL(e) << 24, TO_USB);
        } else {
            synth_bend(trk, e->len);
            if (out) plat_midi_send(0x0Eu | (0xE0u | (out - 1u)) << 8 | (e->len & 127u) << 16 | (uint32_t)(e->len >> 7) << 24, TO_USB);
        }
    }
}

static void clicks(uint32_t a, uint32_t b)
{
    const uint32_t q = (a + PPQ - 1u) / PPQ * PPQ;
    if (q >= a && q < b) {
        clk_left = 1400u;
        clk_ph = 0u;
        clk_inc = (uint32_t)((q % BAR ? 1100.0f : 1650.0f) * (4294967296.0f / 44100.0f));
        clk_amp = q % BAR ? 0.18f : 0.28f;
    }
}

#include "words.inc"

static volatile int32_t ext_ticks;      /* ticks the MIDI clock allows beyond pos */
static void advance(uint32_t n)
{
    uint32_t t, a, b, le;
    acc += n * song.bpm10 * PPQ;
    t = acc / (SR * 600u);
    acc %= SR * 600u;
    if (!playing || !t) return;
    if (count_in > 0) {
        const uint32_t c = (uint32_t)(BAR - (uint32_t)count_in);
        clicks(c, c + t);
        count_in -= (int32_t)t;
        if (count_in > 0) return;
        t = (uint32_t)-count_in;
        count_in = 0;
        out_rt(0xFAu);
        if (!t) return;
    }
    if (set.sync == 1u) {               /* follows: never past the clock, and it catches up */
        if (ext_ticks <= 0) return;
        if ((int32_t)t > ext_ticks) t = (uint32_t)ext_ticks;
        else if (ext_ticks > 24) t += (uint32_t)(ext_ticks - 16);
        ext_ticks -= (int32_t)t;
    }
    a = pos;
    b = a + t;
    if (set.sync == 2u)
        for (le = (a + 7u) / 8u * 8u; le < b; le += 8u) out_rt(0xF8u);
    if ((recording || vrec) && song.click) clicks(a, b);
    le = song.loop_a + song.loop_n;
    if (song.loop && a < le && b >= le) {
        fire(a, le);
        b = song.loop_a + (b - le) % song.loop_n;
        fire(song.loop_a, b);
    } else {
        fire(a, b);
        if (!song.loop && !recording && !vrec && b >= song_t1) { ended = 1u; playing = 0u; }
    }
    pos = b > MAX_TICK ? MAX_TICK : b;
}

static void half_job(uint32_t n) { synth_voices(1u, n); words(n); }
static uint32_t load_pct;
static uint8_t cut_req;
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static uint32_t vmax = NVOX, calm;
    const uint32_t t0 = plat_ticks24();
    uint32_t i, us;
    int on2;
    if (cut_req) { cut_req = 0u; synth_cut(); out_run(-1.0f); }
    advance(n);
    out_run((float)n);
    words_in(n);
    on2 = plat_cpu2_on() && plat_cpu2_run(half_job, n);
    synth_voices(0u, n);
    if (!on2 || plat_cpu2_wait() != 0) half_job(n);
    synth_mix(lr, n, (float)master_q12 * (1.0f / 4096.0f));
    for (i = 0u; i < n && clk_left; i++, clk_left--) {
        const float s = (clk_ph >> 31 ? 1.0f : -1.0f) * clk_amp * (float)clk_left * (1.0f / 1400.0f) * (float)master_q12 * (4000000.0f / 4096.0f);
        clk_ph += clk_inc;
        lr[2u * i] = clamp(lr[2u * i] + (int32_t)s, -8388608, 8388607);
        lr[2u * i + 1u] = clamp(lr[2u * i + 1u] + (int32_t)s, -8388608, 8388607);
    }
    /* A chip that cannot keep up plays fewer notes at once, rather than crackle. */
    us = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
    us = us * 44u / (n ? n : 1u) / 10u; /* % of the time there is (128 frames: 2.9 ms) */
    load_pct = us > load_pct ? us : load_pct - (load_pct - us + 63u) / 64u;
#ifndef PLAT_HOST
    if (us > 82u) { calm = 0u; if (vmax > 10u) synth_limit(--vmax); }
    else if (us < 62u && vmax < NVOX && ++calm > 400u) { calm = 0u; synth_limit(++vmax); }
#else
    (void)vmax; (void)calm;
#endif
}

void app_panic(void) { playing = recording = vrec = 0u; cut_req = 1u; }

/* ------------------------------------------------------------- the song --- */
static void tempo_set(void)
{
    static const uint16_t T[NDT] = {48, 64, 96, 144, 192, 288};
    tick_smp = (float)(SR * 600u) / ((float)song.bpm10 * (float)PPQ);
    synth_fx(song.room, (uint32_t)((float)T[song.dtime % NDT] * tick_smp), song.dfb);
    (void)DT_T;
}
static void changed(void) { dirty = 1u; }
static void refresh(void)               /* what follows from the notes and the tracks */
{
    static uint32_t gen = 0xFFFFFFFFu;
    uint32_t i, t = 0u;
    if (gen != song.gen) {
        gen = song.gen;
        song_t1 = song_end(&song);
    }
    for (i = 0u; i < NTRK; i++) t |= song.trk[i].tight;
    any_tight = t != 0u;
}

static void stop(void)
{
    const uint8_t was = playing;
    playing = 0u;
    recording = 0u;
    vrec = 0u;
    count_in = 0;
    ended = 0u;
    synth_quiet(NTRK);
    synth_ctl_reset();
    if (was) out_rt(0xFCu);
    { uint32_t f = plat_lock(); out_run(-1.0f); plat_unlock(f); }
}

static void play(void)
{
    refresh();
    if (!song.loop && pos >= song_t1) pos = 0u;
    if (song.loop && (pos < song.loop_a || pos >= song.loop_a + song.loop_n)) pos = song.loop_a;
    acc = 0u;
    ended = 0u;
    ext_ticks = 0;
    out_rt(pos ? 0xFBu : 0xFAu);
    playing = 1u;
}

static int song_from(const uint8_t *p, uint32_t n)
{
    int ok;
    uint32_t f;
    stop();
    cut_req = 1u;
    f = plat_lock();
    song.n = 0u;
    plat_unlock(f);
    ok = p ? song_unpack(&song, p, n) : 1;
    if (!p) song_new(&song);
    pos = song.loop ? song.loop_a : 0u;
    solo = 0u;
    dirty = 0u;
    ui.cur_t = pos;
    tempo_set();
    refresh();
    return ok;
}

static struct { uint32_t at, n, base, end; uint8_t b[256], bank; int bad; } wr;
static void wr_open(uint32_t base, uint32_t bytes, int bank)
{
    wr.at = wr.n = 0u; wr.bad = 0;
    wr.base = base; wr.end = bytes; wr.bank = (uint8_t)bank;
}
static void wr_put(void *c, uint8_t x)
{
    (void)c;
    if (wr.at + wr.n >= wr.end) { wr.bad = 1; return; }
    wr.b[wr.n++] = x;
    if (wr.n == 256u) {
        if (!(wr.at & 0xFFFu) && plat_data_erase(wr.base + wr.at)) wr.bad = 1;
        if (plat_data_write(wr.base + wr.at, wr.b, 256u)) wr.bad = 1;
        wr.at += 256u;
        if (wr.bank && (wr.at & 0xFFFu) == 0xF00u) wr.at += 256u;   /* (the loader's own, at the end of these sectors) */
        wr.n = 0u;
    }
}
static int wr_close(void) { while (wr.n && !wr.bad) wr_put(0, 0xFFu); return !wr.bad; }

/* The voice is kept behind its song if the 64 KiB have room for both, else in one of two banks of their own. Its tag is
 * the song's checksum: the one that a song has now is its voice, any other is an old one. */
static uint32_t tag_at(uint32_t slot) { uint32_t t = 0u; return song_scan(plat_data(SLOT_AT(slot)), SLOT_BYTES - 16u, &t) ? t : 0u; }
static const vce_t *vce_bank(uint32_t i) { return (const vce_t *)plat_data(BANK_AT(i)); }
static int voice_save(uint32_t slot, uint32_t bytes, uint32_t tag)
{
    const uint32_t n = vce_bytes(&vce), at = (bytes + 4095u) & ~4095u;
    uint32_t i, k, own = NBANK;
    vce.tag = tag;
    vce.sum = vce_sum(&vce);
    if (at + n <= SLOT_BYTES) wr_open(SLOT_AT(slot) + at, SLOT_BYTES - at, 0);
    else {
        for (i = 0u; i < NBANK && own == NBANK; i++) {          /* one that no song needs */
            const vce_t *q = vce_bank(i);
            for (k = 0u; k < NSLOT; k++) if (q && k != slot && q->magic == VCE_MAGIC && tag_at(k) == q->tag) break;
            if (k == NSLOT) own = i;
        }
        if (own == NBANK) return 0;
        wr_open(BANK_AT(own), BANK_BYTES, 1);
    }
    for (i = 0u; i < n; i++) wr_put(0, ((const uint8_t *)&vce)[i]);
    return wr_close();
}
static void voice_load(uint32_t slot)   /* with the audio stopped */
{
    uint32_t tag = 0u, i, k, bytes = song_scan(plat_data(SLOT_AT(slot)), SLOT_BYTES - 16u, &tag), at = (bytes + 4095u) & ~4095u;
    vce_new(&vce);
    if (!bytes) return;
    for (i = 0u; i <= NBANK; i++) {
        const uint32_t base = i ? BANK_AT(i - 1u) : SLOT_AT(slot) + at, room = i ? sizeof vce : SLOT_BYTES - at;
        const uint8_t *q = !i && at + VCE_HEAD > SLOT_BYTES ? 0 : plat_data(base);
        uint32_t n;
        if (!q || ((const vce_t *)q)->magic != VCE_MAGIC || ((const vce_t *)q)->tag != tag) continue;
        for (k = 0u; k < VCE_HEAD; k++) ((uint8_t *)&vce)[k] = q[k];
        n = vce_bytes(&vce);
        if (vce_head_ok(&vce) && n <= room) {
            for (; k < n; k++) ((uint8_t *)&vce)[k] = q[i ? k / 3840u * 4096u + k % 3840u : k];
            if (vce_ok(&vce)) return;
        }
        vce_new(&vce);
    }
}
static int song_save(uint32_t slot)
{
    uint32_t n = song_bytes(&song), tag;
    int voice = 1;
    if (n > SLOT_BYTES - 16u) { app_say("SONG TOO BIG", "TO SAVE"); return 0; }
    stop();
    words_done();
    wr_open(SLOT_AT(slot), SLOT_BYTES, 0);
    song_pack(&song, wr_put, 0);
    if (!wr_close() || !(tag = tag_at(slot))) { app_say("SAVE", "FAILED"); return 0; }
    if (vce.nfr) voice = voice_save(slot, n, tag);
    set.slot = (uint8_t)slot;
    dirty = 0u;
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set)) { app_say("SAVE", "FAILED"); return 0; }
    if (!voice) { dirty = 1u; app_say("NO ROOM FOR", "THE VOICE"); return 0; }
    return 1;
}
static uint8_t is_new;                  /* the open song is NEW SONG, not the demo */
static int slot_open(uint32_t i)        /* 0..3, NSLOT the demo, NSLOT + 1 a new song */
{
    char t[17];
    const uint8_t *p;
    if (i < NSLOT) {
        p = plat_data(SLOT_AT(i));
        if (!song_peek(p, t)) return 0;
        words_off();
        if (!song_from(p, SLOT_BYTES - 16u)) return 0;
        voice_load(i);
        return 1;
    }
    words_off();
    is_new = i > NSLOT;
    if (i > NSLOT) return song_from(0, 0u);
    if (!song_from(DEMO, sizeof DEMO)) return 0;
    for (uint32_t k = 0u; k < sizeof DEMO_VOICE; k++) ((uint8_t *)&vce)[k] = DEMO_VOICE[k];
    if (!vce_ok(&vce)) vce_new(&vce);
    return 1;
}

/* ----------------------------------------------------------- live notes --- */
static struct { uint32_t t; uint8_t trk, note, vel, on; } pend[24];
static void live_on(uint32_t trk, uint32_t note, uint32_t vel)
{
    uint32_t i, f = plat_lock();
    synth_on(trk, note, vel, 0u);
    plat_unlock(f);
    if (song.trk[trk].out) plat_midi_send(0x09u | (0x90u | (song.trk[trk].out - 1u)) << 8 | note << 16 | vel << 24, TO_USB);
    if (recording && count_in < (int32_t)PPQ / 4)
        for (i = 0u; i < 24u; i++)
            if (!pend[i].on) {
                pend[i].on = 1u; pend[i].trk = (uint8_t)trk; pend[i].note = (uint8_t)note; pend[i].vel = (uint8_t)vel; pend[i].t = pos;
                break;
            }
}
static void rec_end(uint32_t i)
{
    uint32_t f, len = pos >= pend[i].t ? pos - pend[i].t : song.loop ? song.loop_a + song.loop_n - pend[i].t + (pos - song.loop_a) : 24u;
    int r;
    pend[i].on = 0u;
    if (len < 6u) len = 6u;
    f = plat_lock();
    r = song_add(&song, pend[i].t, pend[i].trk, EV_NOTE, pend[i].note, pend[i].vel, len);
    plat_unlock(f);
    if (r < 0) app_say("SONG FULL", "12000 NOTES");
    changed();
}
static void live_off(uint32_t trk, uint32_t note)
{
    uint32_t i, f = plat_lock();
    synth_off(trk, note);
    plat_unlock(f);
    if (song.trk[trk].out) plat_midi_send(0x08u | (0x80u | (song.trk[trk].out - 1u)) << 8 | note << 16, TO_USB);
    for (i = 0u; i < 24u; i++)
        if (pend[i].on && pend[i].trk == trk && pend[i].note == note) rec_end(i);
}
static void live_ctl(uint32_t trk, uint32_t kind, uint32_t a, uint32_t b)
{
    uint32_t f = plat_lock();
    if (kind == EV_CC) synth_cc(trk, a, b); else synth_bend(trk, a | b << 7);
    if (recording && count_in <= 0) {
        (void)song_add(&song, pos, trk, (uint8_t)kind, (uint8_t)(kind == EV_CC ? a : 0u), (uint8_t)(kind == EV_CC ? b : 0u), kind == EV_CC ? 0u : a | b << 7);
        dirty = 1u;
    }
    plat_unlock(f);
    if (song.trk[trk].out) plat_midi_send((kind == EV_CC ? 0x0Bu : 0x0Eu) | ((kind == EV_CC ? 0xB0u : 0xE0u) | (song.trk[trk].out - 1u)) << 8 | a << 16 | b << 24, TO_USB);
}

static void rec_stop(void)
{
    uint32_t i;
    for (i = 0u; i < 24u; i++) if (pend[i].on) rec_end(i);
    recording = 0u;
    words_done();
}

static void set_inst(uint32_t trk, uint32_t i)
{
    trk_t *t = &song.trk[trk];
    if (inst_sings(i)) t->sing = (uint8_t)inst_sings(i);
    else if (inst_sings(t->inst)) t->sing = 0u;
    t->inst = (uint8_t)i;
    t->own = 0u;
    synth_patch(trk);
    changed();
}
static void own_it(void)                /* the track's sound becomes its own, to be changed */
{
    trk_t *t = &song.trk[sel];
    if (!t->own) { inst_params(t->inst, t->p); t->own = 1u; }
}

static void midi_poll(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        const uint32_t st = pkt >> 8 & 0xFFu, d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, ch = st & 15u, trk = set.in16 ? ch : sel;
        static uint32_t last, mean;
        if (st == 0xF8u && set.sync == 1u) {
            const uint32_t now = plat_midi_in_t24(), d = now - last;
            last = now;
            if (d > 100000u && d < 2400000u) {          /* 25..600 bpm */
                mean = mean ? mean + (uint32_t)((int32_t)(d - mean) / 8) : d;
                { uint32_t b = (uint32_t)(600000000.0f / 24.0f * 24.0f / (float)mean); if (b >= 300u && b <= 3000u && (b > song.bpm10 + 3u || b + 3u < song.bpm10)) { song.bpm10 = (uint16_t)b; tempo_set(); } }
            }
            if (playing) { uint32_t f = plat_lock(); ext_ticks += 8; plat_unlock(f); }
        } else if (st == 0xFAu && set.sync == 1u) { pos = 0u; play(); }
        else if (st == 0xFBu && set.sync == 1u) play();
        else if (st == 0xFCu && set.sync == 1u) { rec_stop(); stop(); }
        else if ((st & 0xF0u) == 0x90u && d2) live_on(trk, d1, d2);
        else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) live_off(trk, d1);
        else if ((st & 0xF0u) == 0xB0u) live_ctl(trk, EV_CC, d1, d2);
        else if ((st & 0xF0u) == 0xE0u) live_ctl(trk, EV_BEND, d1, d2);
        else if ((st & 0xF0u) == 0xC0u && set.in16) set_inst(ch, ch == 9u ? INST_KIT : GM_INST[d1]);
    }
}

/* ------------------------------------------------------------ MIDI files --- */
/* A web page (docs/midi) sends and fetches songs: F0 7D 53 5A cmd .. F7, bytes in sevens with their top bits first. */
static uint32_t sx7(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 7 | (uint32_t)p[2] << 14; }
static void sx_send(uint32_t cmd, uint32_t v, const uint8_t *d, uint32_t n)
{
    uint8_t f[320];
    uint32_t k = 0u, i, j;
    f[k++] = 0xF0u; f[k++] = 0x7Du; f[k++] = 0x53u; f[k++] = 0x5Au; f[k++] = (uint8_t)cmd;
    f[k++] = v & 127u; f[k++] = v >> 7 & 127u; f[k++] = v >> 14 & 127u;
    for (i = 0u; i < n; i += 7u) {
        uint8_t h = 0u;
        for (j = 0u; j < 7u && i + j < n; j++) h |= (uint8_t)((d[i + j] >> 7) << j);
        f[k++] = h;
        for (j = 0u; j < 7u && i + j < n; j++) f[k++] = d[i + j] & 127u;
    }
    f[k++] = 0xF7u;
    (void)plat_sysex_send(f, k);
}
static uint32_t sx_slot, sx_len;
int app_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t b[256];
    uint32_t i, j, k = 0u, v;
    if (n < 7u || p[0] != 0x7Du || p[1] != 0x53u || p[2] != 0x5Au) return 0;
    v = sx7(p + 4);
    switch (p[3]) {
    case 1: {                           /* who is there: the four songs' names */
        for (i = 0u; i < NSLOT; i++) {
            char t[17];
            for (j = 0u; j < 17u; j++) t[j] = 0;
            b[k++] = (uint8_t)song_peek(plat_data(SLOT_AT(i)), t);
            for (j = 0u; j < 16u; j++) b[k++] = (uint8_t)t[j];
        }
        sx_send(0x41u, song.bpm10, b, k);           /* (a voice is measured in its ticks) */
        break;
    }
    case 2:                             /* a song comes: v its bytes, then the slot */
        sx_len = v;
        sx_slot = n > 7u ? p[7] : NSLOT;
        if (sx_slot >= NSLOT || v > SLOT_BYTES - 16u) { sx_send(0x42u, 0u, 0, 0u); break; }
        rec_stop();
        stop();
        cut_req = 1u;
        for (i = 0u; i < v; i += 0x1000u) if (plat_data_erase(SLOT_AT(sx_slot) + i)) break;
        sx_send(0x42u, i >= v ? 1u : 0u, 0, 0u);
        app_say("RECEIVING", "A SONG");
        break;
    case 3:                             /* 224 bytes at v * 224 */
        for (i = 7u; i < n; i += 8u)
            for (j = 0u; j < 7u && i + 1u + j < n && k < 224u; j++) b[k++] = (uint8_t)(p[i + 1u + j] | (p[i] >> j & 1u) << 7);
        while (k & 3u) b[k++] = 0xFFu;
        if (sx_slot >= NSLOT || v * 224u + k > SLOT_BYTES || plat_data_write(SLOT_AT(sx_slot) + v * 224u, b, k)) sx_send(0x43u, 0x1FFFFFu, 0, 0u);
        else sx_send(0x43u, v, 0, 0u);
        break;
    case 4:                             /* the end: open it */
        i = sx_slot < NSLOT && slot_open(sx_slot);
        if (i) { set.slot = (uint8_t)sx_slot; (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set); app_say("SONG RECEIVED", song.name); ui.page = PG_SONG; }
        else app_say("SONG", "DAMAGED");
        sx_send(0x44u, i, 0, 0u);
        break;
    case 5: {                           /* 224 bytes of slot (v & 3) at (v >> 2) * 224 */
        const uint32_t at = (v >> 2) * 224u;
        const uint8_t *q = plat_data(SLOT_AT(v & 3u));
        if (!q || at + 224u > SLOT_BYTES) sx_send(0x45u, 0x1FFFFFu, 0, 0u);
        else sx_send(0x45u, v, q + at, 224u);
        break;
    }
    case 6:                             /* a voice comes, for the song that is open: v its bytes */
        rec_stop();
        stop();
        words_off();
        sx_len = v;
        sx_send(0x46u, v <= sizeof vce && v >= VCE_HEAD, 0, 0u);
        app_say("RECEIVING", "A VOICE");
        break;
    case 7:
        for (i = 7u; i < n; i += 8u)
            for (j = 0u; j < 7u && i + 1u + j < n && k < 224u; j++) b[k++] = (uint8_t)(p[i + 1u + j] | (p[i] >> j & 1u) << 7);
        if (v * 224u + k > sizeof vce) sx_send(0x47u, 0x1FFFFFu, 0, 0u);
        else { for (i = 0u; i < k; i++) ((uint8_t *)&vce)[v * 224u + i] = b[i]; sx_send(0x47u, v, 0, 0u); }
        break;
    case 8:                             /* the end: 1 in the song and saved, 2 in the song */
        i = vce_head_ok(&vce) && vce_bytes(&vce) == sx_len && vce_ok(&vce);
        if (!i) vce_new(&vce);
        else { song.vsrc = VS_REC; changed(); if (set.slot >= NSLOT || !song_save(set.slot)) i = 2u; app_say("VOICE RECEIVED", ""); ui.page = PG_VOICE; }
        sx_send(0x48u, i, 0, 0u);
        break;
    default: return 0;
    }
    return 1;
}

/* --------------------------------------------------------------- knobs --- */
static uint8_t st8(uint8_t v, int32_t d, int32_t lo, int32_t hi) { return (uint8_t)clamp((int32_t)v + d, lo, hi); }
static uint32_t grid(void) { return GRID_T[song.grid]; }
static int32_t cur_ev(void) { return song_at(&song, sel, ui.cur_t, grid(), ui.cur_n); }

static void keep(void)                  /* before an edit of the selected track: once for a run of them */
{
    if (ui.keep_gen != song.gen) undo_keep(&song, sel);
}
static void kept(void) { ui.keep_gen = song.gen; changed(); }

static void go(uint32_t t)
{
    uint32_t f = plat_lock();
    pos = t > MAX_TICK ? MAX_TICK : t;
    synth_quiet(NTRK);
    out_run(-1.0f);
    plat_unlock(f);
}

static void note_move(int32_t dt, int32_t dn)
{
    int32_t i = cur_ev();
    if (i >= 0) {
        ev_t e = song.ev[i];
        const int32_t t = clamp((int32_t)EV_T(&e) + dt, 0, (int32_t)MAX_TICK), n = clamp(e.note + dn, 0, 127);
        uint32_t f;
        keep();
        f = plat_lock();
        song_del(&song, (uint32_t)i);
        (void)song_add(&song, (uint32_t)t, sel, EV_NOTE, (uint8_t)n, (uint8_t)EV_VEL(&e), e.len);
        plat_unlock(f);
        kept();
    }
    ui.cur_t = (uint32_t)clamp((int32_t)ui.cur_t + dt, 0, (int32_t)MAX_TICK);
    ui.cur_n = clamp(ui.cur_n + dn, 0, 127);
}

static void note_toggle(void)
{
    const int32_t i = cur_ev();
    uint32_t f;
    undo_keep(&song, sel);              /* (each its own undo; turns of a knob are one) */
    f = plat_lock();
    if (i >= 0) song_del(&song, (uint32_t)i);
    else (void)song_add(&song, ui.cur_t, sel, EV_NOTE, (uint8_t)ui.cur_n, ui.vel, ui.len);
    if (i < 0 && !playing) synth_on(sel, (uint32_t)ui.cur_n, ui.vel, 9000u);
    plat_unlock(f);
    changed();
    ui.keep_gen = 0xFFFFFFFFu;
}

static void sel_track(int32_t d)
{
    const uint32_t was = sel;
    sel = (uint32_t)clamp((int32_t)sel + d, 0, (int32_t)NTRK - 1);
    if (sel != was) {
        const int32_t i = song_next(&song, sel, ui.cur_t ? ui.cur_t - 1u : 0u, 1);
        const int kit = inst_kit(song.trk[sel].inst);
        ui.keep_gen = 0xFFFFFFFFu;
        if (i >= 0) ui.cur_n = song.ev[i].note;
        if (kit ? ui.page >= PG_WAVES && ui.page <= PG_MOTION : ui.page == PG_DRUM) ui.page = PG_SOUND;
    }
}

static void loop_set(int32_t a, int32_t n)
{
    uint32_t f = plat_lock();
    song.loop_n = (uint32_t)clamp(n, 1, 512) * BAR;
    song.loop_a = (uint32_t)clamp(a, 0, 1365 - n) * BAR;
    song.loop = 1u;
    plat_unlock(f);
    changed();
}

static void knob(int k, int32_t d)
{
    trk_t *t = &song.trk[sel];
    ui.knob = (int8_t)k;
    ui.knob_until = plat_ms() + 900u;
    switch (ui.page) {
    case PG_SONG:
        if (k == 0) go((uint32_t)clamp((int32_t)(pos / BAR) + d, 0, 1364) * BAR);
        else if (k == 1) { ui.zoom = st8(ui.zoom, d > 0 ? 1 : -1, 0, 4); song.gen++; }
        else if (k == 2) loop_set((int32_t)(song.loop_a / BAR) + d, (int32_t)(song.loop_n / BAR));
        else loop_set((int32_t)(song.loop_a / BAR), (int32_t)(song.loop_n / BAR) + d);
        return;
    case PG_NOTES: {
        const int hold = (ui.btn >> B_SEL & 1u) != 0u;
        const int32_t g = (int32_t)grid();
        if (hold) ui.sel_used = 1u;
        if (k == 0) {
            if (hold) note_move(d * g, 0);
            else ui.cur_t = (uint32_t)clamp(((int32_t)ui.cur_t / g + d) * g, 0, (int32_t)MAX_TICK);
        } else if (k == 1) {
            if (hold) note_move(0, d);
            else ui.cur_n = clamp(ui.cur_n + d, 0, 127);
        } else {
            const int32_t i = cur_ev();
            if (i >= 0) keep();
            if (k == 2) {
                const int32_t s = g / 2;
                if (i >= 0) { song.ev[i].len = (uint16_t)clamp((song.ev[i].len / s + d) * s, s, 65535 / s * s); ui.len = song.ev[i].len; }
                else ui.len = (uint32_t)clamp(((int32_t)ui.len / s + d) * s, s, 32 * (int32_t)BAR);
            } else {
                if (i >= 0) { const int32_t v = clamp((int32_t)EV_VEL(&song.ev[i]) + d * 4, 1, 127); song.ev[i].a = (song.ev[i].a & ~127u) | (uint32_t)v; ui.vel = (uint8_t)v; }
                else ui.vel = st8(ui.vel, d * 4, 1, 127);
            }
            if (i >= 0) { song.gen++; kept(); }
        }
        return;
    }
    case PG_SOUND:
        if (k == 0) {
            uint32_t a = t->inst, f;
            if (ui.btn >> B_SEL & 1u) {                         /* with SEL: the next family */
                ui.sel_used = 1u;
                (void)inst_family(a, &f);
                if (d > 0) { while (a < NINST && inst_family(a, 0) == inst_family(f, 0)) a++; if (a >= NINST) a = f; }
                else { a = f; if (a) (void)inst_family(a - 1u, &a); }
            } else a = st8((uint8_t)a, d, 0, NINST - 1);
            set_inst(sel, a);
        }
        else if (k == 1) t->bright = st8(t->bright, d * 2, 0, 100);
        else if (k == 2) t->atk = st8(t->atk, d * 2, 0, 100);
        else t->rel = st8(t->rel, d * 2, 0, 100);
        break;
    case PG_MIX:
        if (k == 0) t->vol = st8(t->vol, d * 2, 0, 100);
        else if (k == 1) t->pan = st8(t->pan, d * 2, 0, 100);
        else if (k == 2) t->rev = st8(t->rev, d * 2, 0, 100);
        else { uint32_t f = plat_lock(); out_run(-1.0f); t->out = st8(t->out, d > 0 ? 1 : -1, 0, 16); plat_unlock(f); }
        break;
    case PG_TEMPO:
        if (k == 0) { song.bpm10 = (uint16_t)clamp(((int32_t)song.bpm10 + 5) / 10 * 10 + d * 10, 300, 3000); tempo_set(); }
        else if (k == 1) song.grid = st8(song.grid, d > 0 ? 1 : -1, 0, GRID_N - 1);
        else if (k == 2) { t->tight = st8(t->tight, d * 5, 0, 100); refresh(); }
        else song.click = d > 0 ? 1u : 0u;
        break;
    case PG_FX:
        if (k == 0) song.room = st8(song.room, d * 2, 0, 100);
        else if (k == 1) t->dly = st8(t->dly, d * 2, 0, 100);
        else if (k == 2) song.dtime = st8(song.dtime, d > 0 ? 1 : -1, 0, NDT - 1);
        else t->cho = st8(t->cho, d * 2, 0, 100);
        tempo_set();
        break;
    case PG_WAVES: case PG_COLOR: case PG_FILTER: case PG_SHAPE: case PG_MOTION: {
        const uint32_t i = (uint32_t)(ui.page - PG_WAVES) * 4u + (uint32_t)k;
        if (ui.page == PG_WAVES && k != 2) { own_it(); t->p[i] = st8(t->p[i], k == 3 ? d : d > 0 ? 1 : -1, 0, k == 3 ? 48 : k ? NOSC - 1 : NWAVES - 1); }
        else { own_it(); t->p[i] = st8(t->p[i], d * 2, 0, 100); }
        synth_patch(sel);
        break;
    }
    case PG_DRUM: {
        dedit_t *e = &t->drm[ui.drum];
        if (k == 0) e->kit = st8(e->kit, d > 0 ? 1 : -1, 0, NKIT);
        else if (k == 1) e->tune = (int8_t)clamp(e->tune + d, -24, 24);
        else if (k == 2) e->decay = (int8_t)clamp(e->decay + d * 2, -50, 50);
        else e->level = (int8_t)clamp(e->level + d * 2, -50, 50);
        if (!playing && plat_ms() - ui.hit_ms > 110u) { uint32_t f = plat_lock(); ui.hit_ms = plat_ms(); synth_on(sel, ui.drum_note, 105u, 0u); plat_unlock(f); }
        break;
    }
    case PG_VOICE:
        if (k == 0) t->sing = st8(t->sing, d * 5, 0, 100);
        else if (k == 1) song.vsrc = st8(song.vsrc, d > 0 ? 1 : -1, 0, NVS - 1);
        else if (k == 2) song.vlev = st8(song.vlev, d * 2, 0, 100);
        else song.vshift = st8(song.vshift, d, 0, 24);
        break;
    case PG_WEB: ui.page = PG_FILES; return;
    case PG_VEQ: song.veq[k] = (int8_t)clamp(song.veq[k] + d, -12, 12); break;
    default:
        ui.asked = 0u;
        if (k == 0) { ui.item = st8(ui.item, d > 0 ? 1 : -1, 0, NSLOT + 2); return; }
        if (k == 1) set.in16 = d > 0 ? 1u : 0u;
        else if (k == 2) set.sync = st8(set.sync, d > 0 ? 1 : -1, 0, 2);
        else {                          /* MIDI out for the whole song at once */
            uint32_t i, f = plat_lock();
            out_run(-1.0f);
            for (i = 0u; i < NTRK; i++) song.trk[i].out = d > 0 ? (uint8_t)(i + 1u) : 0u;
            plat_unlock(f);
            changed();
        }
        (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
        return;
    }
    changed();
}

static void knob_text(int k, const char **l, char *v, int32_t *pct)
{
    static const char *const L[NPG][4] = {{"BAR", "ZOOM", "LOOP FROM", "LOOP BARS"}, {"TIME", "PITCH", "LENGTH", "VELOCITY"},
        {"SOUND", "BRIGHT", "ATTACK", "RELEASE"}, {"LEVEL", "PAN", "REVERB", "MIDI OUT"}, {"TEMPO", "GRID", "TIGHTEN", "CLICK"},
        {"ROOM", "DELAY", "DELAY TIME", "CHORUS"}, {"SONG", "MIDI IN", "CLOCK", "ALL OUT"},
        {"WAVE 1", "WAVE 2", "WAVE 2 MIX", "WAVE 2 PITCH"}, {"UNISON", "FM", "NOISE", "DRIVE"}, {"CUTOFF", "RESONANCE", "ENVELOPE", "ENV TIME"},
        {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"}, {"VIBRATO", "SPEED", "FILTER MOVE", "GLIDE"}, {"FROM KIT", "TUNE", "DECAY", "LEVEL"},
        {"TRACK SINGS", "WORDS FROM", "LEVEL", "SIZE"}, {"LOW", "LOW MID", "HIGH MID", "HIGH"}, {"", "", "", ""}};
    static const char *const VS[NVS] = {"TAKE", "LIVE", "ROBOT"};
    static const char *const Z[5] = {"ALL", "64", "32", "16", "8"};
    static const char *const SY[3] = {"OWN", "FOLLOW", "SEND"};
    const trk_t *t = &song.trk[sel];
    int32_t p = -1;
    *l = L[ui.page][k];
    v[0] = 0;
    if (ui.page >= PG_WAVES && ui.page <= PG_MOTION) {
        uint8_t q[NPAR];
        const uint32_t i = (uint32_t)(ui.page - PG_WAVES) * 4u + (uint32_t)k;
        if (t->own) p = t->p[i]; else { inst_params(t->inst, q); p = q[i]; }
        if (i == P_W1 || i == P_W2) { s_cat(v, wave_name((uint32_t)p)); p = -1; }
        else if (i == P_ST) { if (p > 24) s_cat(v, "+"); s_num(v, p - 24); p = -1; }
        else s_num(v, p);
        *pct = p;
        return;
    }
    if (ui.page == PG_DRUM) {
        const dedit_t *e = &t->drm[ui.drum];
        const int32_t x = k == 1 ? e->tune : k == 2 ? e->decay : e->level;
        if (!k) s_cat(v, e->kit ? KIT_NAME(e->kit - 1u) : "TRACK'S");
        else { if (x > 0) s_cat(v, "+"); s_num(v, x); p = k == 1 ? (x + 24) * 100 / 48 : x + 50; }
        *pct = p;
        return;
    }
    if (ui.page == PG_VEQ) { if (song.veq[k] > 0) s_cat(v, "+"); s_num(v, song.veq[k]); s_cat(v, " DB"); *pct = (song.veq[k] + 12) * 100 / 24; return; }
    switch (ui.page * 4 + k) {
    case PG_SONG * 4 + 0: s_num(v, (int32_t)(pos / BAR) + 1); break;
    case PG_SONG * 4 + 1: s_cat(v, Z[ui.zoom]); break;
    case PG_SONG * 4 + 2: s_num(v, (int32_t)(song.loop_a / BAR) + 1); break;
    case PG_SONG * 4 + 3: if (song.loop) s_num(v, (int32_t)(song.loop_n / BAR)); else s_cat(v, "OFF"); break;
    case PG_NOTES * 4 + 0: s_pos(v, ui.cur_t); break;
    case PG_NOTES * 4 + 1: if (inst_kit(t->inst) && drum_name((uint32_t)ui.cur_n)[0]) s_cat(v, drum_name((uint32_t)ui.cur_n)); else s_note(v, ui.cur_n); break;
    case PG_NOTES * 4 + 2: { const int32_t i = cur_ev(); const uint32_t n = (i >= 0 ? song.ev[i].len : ui.len) * 100u / PPQ; s_num(v, (int32_t)(n / 100u)); s_cat(v, "."); s_num(v, (int32_t)(n / 10u % 10u)); s_num(v, (int32_t)(n % 10u)); break; }
    case PG_NOTES * 4 + 3: { const int32_t i = cur_ev(); s_num(v, p = i >= 0 ? (int32_t)EV_VEL(&song.ev[i]) : ui.vel); p = p * 100 / 127; break; }
    case PG_SOUND * 4 + 0: s_num(v, t->inst + 1); s_cat(v, "/"); s_num(v, (int32_t)NINST); break;
    case PG_SOUND * 4 + 1: s_num(v, p = t->bright); break;
    case PG_SOUND * 4 + 2: s_num(v, p = t->atk); break;
    case PG_SOUND * 4 + 3: s_num(v, p = t->rel); break;
    case PG_MIX * 4 + 0: s_num(v, p = t->vol); break;
    case PG_MIX * 4 + 1: p = t->pan; if (p == 50) s_cat(v, "MID"); else { s_cat(v, p < 50 ? "L" : "R"); s_num(v, p < 50 ? 50 - p : p - 50); } break;
    case PG_MIX * 4 + 2: s_num(v, p = t->rev); break;
    case PG_MIX * 4 + 3: if (t->out) { s_cat(v, "CH "); s_num(v, t->out); } else s_cat(v, "OFF"); break;
    case PG_TEMPO * 4 + 0: s_num(v, song.bpm10 / 10); s_cat(v, "."); s_num(v, song.bpm10 % 10); break;
    case PG_TEMPO * 4 + 1: s_cat(v, GRID_NAME[song.grid]); break;
    case PG_TEMPO * 4 + 2: s_num(v, p = t->tight); s_cat(v, "%"); break;
    case PG_TEMPO * 4 + 3: s_cat(v, song.click ? "ON" : "OFF"); break;
    case PG_FX * 4 + 0: s_num(v, p = song.room); break;
    case PG_FX * 4 + 1: s_num(v, p = t->dly); break;
    case PG_FX * 4 + 2: s_cat(v, DT_NAME[song.dtime % NDT]); break;
    case PG_FX * 4 + 3: s_num(v, p = t->cho); break;
    case PG_VOICE * 4 + 0: s_num(v, p = t->sing); break;
    case PG_VOICE * 4 + 1: s_cat(v, VS[song.vsrc < NVS ? song.vsrc : 0]); break;
    case PG_VOICE * 4 + 2: s_num(v, p = song.vlev); break;
    case PG_VOICE * 4 + 3: if (song.vshift > 12u) s_cat(v, "+"); s_num(v, song.vshift - 12); p = song.vshift * 100 / 24; break;
    case PG_FILES * 4 + 0: s_cat(v, ui.item == NSLOT ? "DEMO" : ui.item > NSLOT + 1u ? "WEB" : ui.item > NSLOT ? "NEW" : ""); if (ui.item < NSLOT) s_num(v, ui.item + 1); break;
    case PG_FILES * 4 + 1: s_cat(v, set.in16 ? "16 CH" : "TRACK"); break;
    case PG_FILES * 4 + 2: s_cat(v, SY[set.sync]); break;
    default: { uint32_t i, n = 0u; for (i = 0u; i < NTRK; i++) n += song.trk[i].out != 0u; s_cat(v, n == NTRK ? "ON" : n ? "SOME" : "OFF"); break; }
    }
    *pct = p;
}

/* ------------------------------------------------------------- buttons --- */
static void page_set(uint32_t p)
{
    ui.page = (uint8_t)p;
    ui.knob = -1;
    ui.asked = 0u;
    if (p == PG_NOTES) ui.cur_t = pos / grid() * grid();
    if (p == PG_FILES) ui.item = set.slot;
    if (ann_on()) ann_say(PG_NAME[p], 0, ANN_NOW);
}

static void page_btn(uint32_t p)        /* the same button again goes on inside: the sound's settings, the voice */
{
    const int kit = inst_kit(song.trk[sel].inst);
    if (PG_BTN[ui.page] != PG_BTN[p]) { page_set(p); return; }
    if (p == PG_SOUND) page_set(ui.page == PG_SOUND ? kit ? PG_DRUM : PG_WAVES : ui.page >= PG_WAVES && ui.page < PG_MOTION ? ui.page + 1u : PG_SOUND);
    else if (p == PG_FX) page_set(ui.page == PG_FX ? PG_VOICE : ui.page == PG_VOICE ? PG_VEQ : PG_FX);
    else page_set(p);
}

static int sure(uint32_t now, const char *a)    /* the second press within 3 s */
{
    if (ui.asked == 1u && now - ui.asked_ms < 3000u) { ui.asked = 0u; return 1; }
    ui.asked = 1u;
    ui.asked_ms = now;
    app_say(a, "PRESS AGAIN");
    return 0;
}

/* SONGS, REC held: the whole song that is chosen goes, its voice too. Held twice, to be sure. */
static void song_erase(uint32_t now)
{
    char t[17], q[17] = "ERASE SONG ";
    uint32_t i;
    int bad = 0;
    if (ui.item >= NSLOT) { app_say("PICK A SONG 1-4", "TO ERASE"); return; }
    if (!song_peek(plat_data(SLOT_AT(ui.item)), t)) { app_say("NOTHING HERE", "IT IS FREE"); return; }
    if (ui.asked != 2u || now - ui.asked_ms > 6000u) {
        s_num(q, ui.item + 1);
        s_cat(q, "?");
        ui.asked = 2u;
        ui.asked_ms = now;
        app_say(q, "HOLD REC AGAIN");
        return;
    }
    ui.asked = 0u;
    rec_stop();
    stop();
    for (i = 0u; i < SLOT_BYTES; i += 4096u) if (plat_data_erase(SLOT_AT(ui.item) + i)) bad = 1;
    if (ui.item == set.slot) {          /* it was open: an empty one instead */
        (void)slot_open(NSLOT + 1u);
        set.slot = NSLOT;
        (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    }
    app_say(bad ? "ERASE" : "SONG ERASED", bad ? "FAILED" : t);
}

static void save_tap(uint32_t now)
{
    char t[17];
    if (ui.page != PG_FILES) {
        if (set.slot < NSLOT) { if (song_save(set.slot)) app_say("SAVED", song.name[0] ? song.name : "SONG"); return; }
        page_set(PG_FILES);
        ui.item = 0u;
        app_say("PICK A SONG 1-4", "THEN SAVE");
        return;
    }
    if (ui.item >= NSLOT) { app_say("PICK A SONG 1-4", "TO SAVE IN"); return; }
    if (ui.item != set.slot && song_peek(plat_data(SLOT_AT(ui.item)), t) && !sure(now, "REPLACE IT?")) return;
    if (!song.name[0]) { s_cat(song.name, "SONG "); s_num(song.name, ui.item + 1); }
    if (song_save(ui.item)) app_say("SAVED", song.name);
}

static void sel_tap(uint32_t now)
{
    if (ui.page == PG_NOTES) note_toggle();
    else if (ui.page == PG_WEB) ui.page = PG_FILES;
    else if (ui.page == PG_FILES && ui.item > NSLOT + 1u) page_set(PG_WEB);
    else if (ui.page == PG_FILES) {
        if (dirty && !sure(now, "UNSAVED CHANGES")) return;
        rec_stop();
        if (slot_open(ui.item)) {
            set.slot = ui.item > NSLOT ? (uint8_t)NSLOT : ui.item;
            (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
            app_say(ui.item > NSLOT ? "NEW SONG" : "OPENED", song.name);
            page_set(PG_SONG);
        } else app_say("NOTHING", "SAVED HERE");
    } else {
        song.trk[sel].mute ^= 1u;
        if (song.trk[sel].mute) synth_quiet(sel);
        app_say(trk_name(sel), song.trk[sel].mute ? "MUTED" : "ON");
        changed();
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), now = plat_ms(), k, down, up;
    int32_t e;
    midi_poll();
    words_look();
    if (ended) { ended = 0u; stop(); pos = 0u; }
    touch_poll();
    keys = touch_keys();
    for (k = 0u; k < NKEYS; k++) {
        const uint32_t b = 1u << k;
        if ((keys & b) && !(ui.keys & b)) {
            const uint32_t v = touch_vel(k);
            ui.knote[k] = (uint8_t)clamp(key_base(sel) + (int32_t)k, 0, 127);
            ui.ktrk[k] = (uint8_t)sel;
            if (ui.page == PG_NOTES && !recording) ui.cur_n = ui.knote[k];
            if (inst_kit(song.trk[sel].inst)) { ui.drum_note = ui.knote[k]; ui.drum = (uint8_t)drum_lane(ui.drum_note); }
            live_on(sel, ui.knote[k], v ? v : 96u);
        } else if (!(keys & b) && (ui.keys & b)) live_off(ui.ktrk[k], ui.knote[k]);
    }
    ui.keys = keys;
    down = btn & ~ui.btn;
    up = ui.btn & ~btn;
    ui.btn = btn;
    for (k = 0u; k < PG_FILES; k++) if (down >> PG_BTN[k] & 1u) page_btn(k);
    if (down >> B_OCTDN & 1u || down >> B_OCTUP & 1u) {
        char t[8] = "";
        set.oct = (int8_t)clamp(set.oct + (down >> B_OCTUP & 1u ? 1 : -1), -4, 4);
        s_num(t, set.oct);
        app_say("OCTAVE", t);
    }
    if (down >> B_PLAY & 1u) {
        ui.play_t = now ? now : 1u;
        if (playing) { rec_stop(); stop(); }
        else play();
    }
    if (ui.play_t) {
        if (!(btn >> B_PLAY & 1u)) ui.play_t = 0u;
        else if (now - ui.play_t > 600u) {
            ui.play_t = 0u;
            rec_stop();
            stop();
            pos = 0u;
            ui.cur_t = 0u;
            app_say("BACK TO", "BAR 1");
        }
    }
    if (down >> B_REC & 1u) ui.rec_t = now ? now : 1u;
    if (ui.rec_t) {
        const int vp = ui.page == PG_VOICE || ui.page == PG_VEQ;
        if (ui.page == PG_FILES) {
            if (now - ui.rec_t > 1000u) { ui.rec_t = 0u; song_erase(now); }
            else if (!(btn >> B_REC & 1u)) { ui.rec_t = 0u; if (recording) { rec_stop(); app_say("RECORDING", "OFF"); } else app_say("HOLD REC", "TO ERASE A SONG"); }
        } else if (vp && now - ui.rec_t > 1000u) {
            ui.rec_t = 0u;
            words_done();
            if (!vce.nfr) app_say("NOTHING", "RECORDED");
            else if (sure(now, "ERASE THE VOICE?")) {
                uint32_t f = plat_lock();
                if (song.loop) { vce_erase(&vce, song.loop_a, song.loop_a + song.loop_n); vce_done(&vce); }
                else vce_new(&vce);
                plat_unlock(f);
                changed();
                app_say(song.loop ? "ERASED" : "VOICE ERASED", song.loop ? "IN THE LOOP" : "");
            }
        } else if (vp && !(btn >> B_REC & 1u)) {
            ui.rec_t = 0u;
            if (vrec) { words_done(); app_say("VOICE KEPT", "KNOB 1: WHO SINGS"); }
            else if (!vin_live) app_say("NO SOUND IN", VIN_HELP);
            else if (vce.nfr >= VCE_FRAMES - 20u) app_say("THE VOICE IS FULL", "");
            else {
                rec_stop();
                if (!playing) {
                    refresh();
                    if (song.loop && (pos < song.loop_a || pos >= song.loop_a + song.loop_n)) pos = song.loop_a;
                    pos = pos / BAR * BAR;
                    acc = 0u;
                    count_in = set.sync == 1u ? 0 : (int32_t)BAR;
                    playing = 1u;
                }
                words_rec();
                app_say("RECORDING", "YOUR VOICE");
            }
        } else if (now - ui.rec_t > 1000u) {
            const uint32_t a = song.loop ? song.loop_a : 0u, b = song.loop ? song.loop_a + song.loop_n : 0xFFFFFFFFu;
            uint32_t f, n;
            ui.rec_t = 0u;
            rec_stop();
            undo_keep(&song, sel);
            f = plat_lock();
            n = song_clear(&song, sel, a, b);
            plat_unlock(f);
            synth_quiet(sel);
            kept();
            app_say(n ? song.loop ? "LOOP CLEARED" : "TRACK CLEARED" : "NOTHING TO CLEAR", n ? "ARP: UNDO" : "");
        } else if (!(btn >> B_REC & 1u)) {
            ui.rec_t = 0u;
            if (recording) { rec_stop(); app_say("RECORDING", "OFF"); }
            else {
                undo_keep(&song, sel);
                ui.keep_gen = 0xFFFFFFFFu;
                if (!playing) {
                    refresh();
                    if (song.loop && (pos < song.loop_a || pos >= song.loop_a + song.loop_n)) pos = song.loop_a;
                    pos = pos / BAR * BAR;
                    acc = 0u;
                    count_in = set.sync == 1u ? 0 : (int32_t)BAR;
                    recording = 1u;
                    playing = 1u;
                } else recording = 1u;
                app_say("RECORDING", trk_name(sel));
            }
        }
    }
    if (down >> B_SEQ & 1u) ui.seq_t = now ? now : 1u;
    if (ui.seq_t) {
        if (now - ui.seq_t > 600u) { ui.seq_t = 0u; loop_set((int32_t)(pos / BAR), (int32_t)(song.loop_n / BAR)); app_say("LOOP", "FROM HERE"); }
        else if (!(btn >> B_SEQ & 1u)) { ui.seq_t = 0u; song.loop ^= 1u; changed(); app_say("LOOP", song.loop ? "ON" : "OFF"); }
    }
    if (down >> B_ARP & 1u) {
        uint32_t f = plat_lock();
        const int t = undo_swap(&song);
        plat_unlock(f);
        ui.keep_gen = song.gen;
        app_say(t < 0 ? "NOTHING" : "UNDO", t < 0 ? "TO UNDO" : trk_name((uint32_t)t));
        if (t >= 0) changed();
    }
    if (down >> B_SAVE & 1u) ui.save_t = now ? now : 1u;
    if (ui.save_t) {
        if (now - ui.save_t > 600u) { ui.save_t = 0u; page_set(PG_FILES); }
        else if (!(btn >> B_SAVE & 1u)) { ui.save_t = 0u; rec_stop(); save_tap(now); }
    }
    if ((e = plat_enc(EN_SELECT)) != 0) sel_track(e);
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (ui.page == PG_NOTES) ui.cur_t = (uint32_t)clamp((int32_t)ui.cur_t + e * (int32_t)BAR, 0, (int32_t)MAX_TICK);
        else go((uint32_t)clamp((int32_t)(pos / BAR) + e, 0, 1364) * BAR);
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        set_inst(sel, st8(song.trk[sel].inst, e, 0, NINST - 1));
        app_say(inst_name(song.trk[sel].inst), "");
    }
    for (k = 0u; k < 4u; k++) if ((e = plat_enc((int)(EN_K1 + k))) != 0) knob((int)k, e);
    /* (after the knobs: SEL held with a knob moves a note) */
    if (down >> B_SEL & 1u) { ui.sel_t = now ? now : 1u; ui.sel_used = 0u; }
    if (up >> B_SEL & 1u && ui.sel_t) { ui.sel_t = 0u; if (!ui.sel_used) sel_tap(now); }
    if (ui.sel_t && !ui.sel_used && ui.page != PG_NOTES && ui.page != PG_FILES && ui.page != PG_SOUND && now - ui.sel_t > 500u) {
        ui.sel_t = 0u;
        solo = solo == 1u << sel ? 0u : 1u << sel;
        synth_quiet(NTRK);
        app_say(solo ? "SOLO" : "ALL TRACKS", solo ? trk_name(sel) : "");
    }
    {
        uint32_t l = 1u << PG_BTN[ui.page];
        const uint32_t live = synth_keys(sel, key_base(sel));
        if (playing) l |= LED_PLAY_GREEN;
        if ((recording || vrec) && (count_in <= 0 || now & 128u)) l |= 1u << B_REC;
        if (song.loop) l |= 1u << B_SEQ;
        if (dirty) l |= 1u << B_SAVE;
        if (song.trk[sel].mute || solo) l |= 1u << B_SEL;
        l |= btn & ((1u << NB) - 1u);
        plat_lights(l, keys | live, ((1u << NB) - 1u) & ~l, 0u, 2);
    }
}

#include "draw.inc"

/* --------------------------------------------------------- the contract --- */
void app_init(void)
{
    int fresh = 0;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.slot > NSLOT || set.in16 > 1u ||
        set.sync > 2u || set.oct < -4 || set.oct > 4) {
        fresh = 1;                      /* (the first time) */
        set.magic = SET_MAGIC;
        for (set.slot = 0u; set.slot < NSLOT && !song_peek(plat_data(SLOT_AT(set.slot)), song.name); set.slot++) {}  /* (a save from the web page: its song) */
        set.in16 = set.sync = 0u;
        set.oct = 0;
    }
    ui.vel = 100u;
    ui.len = 48u;
    ui.cur_n = 60;
    ui.top_n = 72;
    ui.drum_note = 36u;
    song_new(&song);
    words_init();
    synth_init(song.trk);
    if (fresh && set.slot == NSLOT) app_say("MIDI FILES, VOICES:", "HOLD SAVE");
    if (!slot_open(set.slot)) { set.slot = NSLOT; (void)slot_open(NSLOT); }
    (void)plat_cpu2_set(1);
}
void app_ui_init(void)
{
    touch_on(1);
    ui.knob = -1;
    ui.btn = plat_buttons();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw();
}
void app_input_only(void) { input(); }
void app_frame(void)
{
    const uint32_t now = plat_ms();
    input();
    ann_tick(now);
    if (now - ui.draw_ms >= 33u) {
        ui.draw_ms = now;
        refresh();
        draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *w, int *g)
{
    static const struct { const char *n; int k; } T[] = {{"page", 0}, {"notes", 1}, {"bar", 2}, {"playing", 3}, {"recording", 4}, {"track", 5},
        {"on_track", 6}, {"voices", 7}, {"loop", 8}, {"bpm", 9}, {"dirty", 10}, {"inst", 11}, {"mute", 12}, {"slot", 13}, {"end_bar", 14},
        {"cur_n", 15}, {"at_cur", 16}, {"tracks", 17}, {"vol", 18}, {"pos", 19}, {"sing", 20}, {"voice", 21}, {"pieces", 22}, {"own", 23}, {"drum", 24}, {"vrec", 25}, {"words", 26}};
    uint32_t i;
    for (i = 0u; i < sizeof T / sizeof T[0]; i++) {
        uint32_t k, n = 0u;
        if (__builtin_strcmp(w, T[i].n)) continue;
        for (k = 0u; k < NTRK; k++) n += song_count(&song, k) != 0u;
        { const int V[] = {ui.page, (int)song.n, (int)(pos / BAR) + 1, playing, recording, (int)sel + 1, (int)song_count(&song, sel), (int)synth_count(),
            song.loop, song.bpm10 / 10, dirty, song.trk[sel].inst, song.trk[sel].mute, set.slot, (int)(song_t1 / BAR), (int)ui.cur_n, cur_ev() >= 0, (int)n,
            song.trk[sel].vol, (int)pos, song.trk[sel].sing, vce.nfr, vce.nseg, song.trk[sel].own, ui.drum, vrec, (int)(words_peak * 1000.0f)}; *g = V[T[i].k]; }
        return 1;
    }
    return 0;
}
#endif
