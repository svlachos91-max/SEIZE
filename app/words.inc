/* SPDX-License-Identifier: GPL-3.0-only
 * The voice in the song: the vocoder between the synth's voices (what the singing tracks play) and its mix, fed by the take,
 * a live input or a robot; and the recording of a take. words() runs on the second core, a block behind the notes. */
static voc_t voc PLAT_POOL;
static vce_t vce;
static volatile uint8_t vrec;           /* a take is being made */
static uint8_t vtook, vfull;
static vtake_t vtake;
static uint32_t vdue;                   /* the next frame's time, 1 / 64 ticks */
static float vin[SYNTH_NMAX];
static volatile uint8_t vin_live;       /* there is an input */
static float words_peak;
#define VOC_OUT 0.80f

/* RemoteFM1 hands the visitor's audio input over (host/rfm1.c: rfm1_audio_in); on an FM-1, which has no microphone, it is
 * what the computer plays to it over USB. */
#ifdef PLAT_HOST
#define VIN_HELP "ALLOW THE MIC"
#else
#define VIN_HELP "PLAY TO IT BY USB"
#endif
#ifdef PLAT_RFM1
#define VFIFO 2048u
static float vfifo[VFIFO];
static uint32_t vfw, vfr;
void app_audio_in(const int16_t *lr, uint32_t n)
{
    while (n--) { vfifo[vfw++ % VFIFO] = ((float)lr[0] + (float)lr[1]) * (0.5f / 32768.0f); lr += 2; }
    if (vfw - vfr > 1024u) vfr = vfw - 256u;            /* fell behind: back to the shortest delay */
}
void app_audio_in_info(uint32_t state, uint32_t latency) { (void)latency; vin_live = state ? 1u : 0u; vfr = vfw; }
static void words_in(uint32_t n)
{
    const int there = vin_live && vfw - vfr >= n;
    uint32_t i;
    for (i = 0u; i < n; i++) vin[i] = there ? vfifo[vfr++ % VFIFO] : 0.0f;
}
#else
static void words_in(uint32_t n)
{
    static uint32_t quiet = SR;
    const int32_t *in = plat_usb_audio_in();
    uint32_t i, any = 0u;
    for (i = 0u; i < n; i++) {
        if (in) any |= (uint32_t)in[2u * i] | (uint32_t)in[2u * i + 1u];
        vin[i] = in ? ((float)in[2u * i] + (float)in[2u * i + 1u]) * (0.5f / 8388608.0f) : 0.0f;
    }
    quiet = any ? 0u : quiet < SR ? quiet + n : quiet;  /* (nothing played: plain zeros) */
    vin_live = in && quiet < SR ? 1u : 0u;
}
#endif

static float words_tick(void) { return (float)pos + (float)acc * (1.0f / (float)(SR * 600u)); }

static void words(uint32_t n)
{
    static const uint8_t AH[VCE_FB] = {36, 0xA9, 0xBB, 0xDC, 0xEF, 0xBE, 0xB9, 0x79, 0x35};
    static uint8_t was;
    const uint32_t src = vrec ? VS_LIVE : song.vsrc;
    const int run = synth_singing || vrec;
    const float drive = (float)song.vlev * (float)song.vlev * (1.0f / 3600.0f), rate = (float)song.bpm10 * (1.0f / 300.0f);
    uint32_t i, at;
    float pk = 0.0f;
    if (!run) {
        if (was) for (i = 0u; i < SYNTH_NMAX; i++) synth_voc[i] = 0.0f;
        was = 0u;
        words_peak = 0.0f;
        return;
    }
    was = 1u;
    voc_set_shift(&voc, (int32_t)song.vshift - 12);
    voc_set_eq(&voc, song.veq);
    if (src == VS_REC) {
        const uint8_t *a = 0, *b = 0;
        float t = 0.0f;
        if (!playing || !vce.nfr) a = b = AH;           /* the keys alone, or no words yet: ah */
        else if (count_in > 0 || !vce_at(&vce, words_tick(), &a, &b, &t)) a = b = 0;
        vce_play(&voc, a, b, t);
    } else voc_live(&voc);
    {   /* the hiss of an s as loud as the notes, and gone soon after them */
        float e = 0.0f;
        for (i = 0u; i < n; i++) { synth_car[i] *= 3.2f; e += synth_car[i] * synth_car[i]; }
        e = fm_sqrtf(e / (float)n) * 1.6f;
        voc.breath = e > voc.breath ? e : voc.breath + (e - voc.breath) * 0.03f;
        if (voc.breath > 1.0f) voc.breath = 1.0f;
    }
    for (at = 0u; at < n; at += VOC_CHUNK) {
        const uint32_t m = n - at < VOC_CHUNK ? n - at : VOC_CHUNK;
        voc_process(&voc, synth_car + at, src == VS_LIVE ? vin + at : 0, synth_voc + at, m, src == VS_LIVE && vrec ? 1.0f : drive, rate);
    }
    if (vrec) { const float g = drive; for (i = 0u; i < n; i++) synth_voc[i] *= g; }
    for (i = 0u; i < n; i++) { synth_voc[i] *= VOC_OUT; if (fm_fabsf(synth_voc[i]) > pk) pk = fm_fabsf(synth_voc[i]); }
    words_peak = pk > words_peak ? pk : words_peak * 0.98f;
    if (vrec && playing && count_in <= 0) {
        const float now = words_tick() * 64.0f;
        const uint32_t step = (uint32_t)((float)song.bpm10 * ((float)PPQ * 64.0f / 600.0f / VCE_HZ) + 0.5f), t = (uint32_t)now;
        if (t >= vdue || t + 4u * step < vdue) {
            if (t > vdue + 4u * step || t + 4u * step < vdue) vdue = t;     /* the start, or the song jumped */
            if (!vce_put(&vce, &vtake, vdue / 64u, (uint16_t)step, &voc)) { vfull = 1u; vrec = 0u; }
            vdue += step;
        }
    }
}

static void words_rec(void)
{
    uint32_t f = plat_lock();
    vce_take(&vtake);
    vdue = 0u;
    vtook = 1u;
    vrec = 1u;
    plat_unlock(f);
}
static void words_done(void)            /* a take ends: put in order, heard from now on */
{
    uint32_t f;
    if (!vtook) return;
    f = plat_lock();
    vrec = 0u;
    vtook = 0u;
    vce_done(&vce);
    song.vsrc = VS_REC;
    plat_unlock(f);
    dirty = 1u;
}
static void words_off(void)
{
    uint32_t f = plat_lock();
    vrec = vtook = 0u;
    vce_new(&vce);
    plat_unlock(f);
}
static void words_init(void) { voc_init(&voc); vce_new(&vce); }
static void words_look(void)            /* the main loop's */
{
    static uint8_t route;
    const uint8_t want = vrec || ui.page == PG_VOICE || (song.vsrc == VS_LIVE && synth_singing);
    if (vfull) { vfull = 0u; words_done(); app_say("THE VOICE IS FULL", "98 SECONDS"); }
    if (vtook && !vrec) words_done();
#ifndef PLAT_RFM1
    if (want != route) { route = want; plat_usb_audio_route(want); }    /* the computer's sound is ours while it is listened to */
#else
    (void)want; (void)route;
#endif
}
