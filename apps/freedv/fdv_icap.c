/* SPDX-License-Identifier: LGPL-2.1-or-later
 * FDV.APP - FreeDV 700D / 700E receiver as an ICAP decoder mode for the custom IC-705 firmware.
 *
 * Selecting the decoder mode "700D" or "700E" (RTTY button on the MODE screen) puts the radio in
 * USB-D and starts this app. It demodulates the 8 kHz receive audio, shows sync / SNR / offset and
 * the received call sign (FreeDV reliable text), writes one line per heard station to the DECODE
 * screen, optionally spots to PSKReporter (@SPOT, mode FREEDV) and optionally records the decoded
 * speech to FDVRX.PCM (8 kHz s16 mono) on the SD card.
 *
 * Transmit and speech to the speaker need firmware services that ICAP v1rc does not have yet
 * (mic audio, speaker audio, PTT-driven TX); fdv_core already contains the TX side.
 *
 * FDV.CFG (optional, key=value):  mode=700D|700E  (when started from the Apps menu)
 *                                 rec=1           (record decoded speech to FDVRX.PCM)
 *                                 squelch=<dB>    (SNR squelch for the recording, default 2) */
#include "icap.h"
#include "fdv_core.h"

typedef unsigned int u32;

/* ---- tiny text helpers (no libc printf in the app) -------------------- */
static char *s_cpy(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *s_int(char *d, int v)
{
    char t[12]; int n = 0; u32 u = v < 0 ? (u32)-v : (u32)v;
    if (v < 0) *d++ = '-';
    do { t[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *d++ = t[--n];
    *d = 0; return d;
}
static char *s_fix1(char *d, float f)                /* one decimal */
{
    int v = (int)(f * 10.0f + (f < 0 ? -0.5f : 0.5f));
    if (v < 0) { *d++ = '-'; v = -v; }
    d = s_int(d, v / 10); *d++ = '.'; *d++ = (char)('0' + v % 10); *d = 0; return d;
}
static char *s_2(char *d, int v) { *d++ = (char)('0' + v / 10 % 10); *d++ = (char)('0' + v % 10); *d = 0; return d; }
static int s_eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static int s_atoi(const char *s) { int v = 0, n = *s == '-'; if (n) s++; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return n ? -v : v; }

/* ---- config --------------------------------------------------------- */
static int cfg_mode = FDV_700D, cfg_rec = 0, cfg_sq = 2;

static void cfg_kv(const char *k, const char *v)
{
    if (s_eq(k, "mode")) { int m = fdv_mode_from_name(v); if (m == FDV_700D || m == FDV_700E) cfg_mode = m; }
    else if (s_eq(k, "rec")) cfg_rec = s_atoi(v) != 0;
    else if (s_eq(k, "squelch")) cfg_sq = s_atoi(v);
}
static void cfg_load(void)
{
    static char b[512]; char k[16], v[24];
    int fd = icap_open("FDV.CFG", ICAP_O_READ);
    if (fd < 0) return;
    int n = icap_read(fd, b, sizeof b - 1); icap_close(fd);
    if (n <= 0) return;
    b[n] = 0;
    for (char *p = b; *p; ) {
        int i = 0, j = 0;
        while (*p == ' ' || *p == '\r' || *p == '\n' || *p == '\t') p++;
        if (*p == '#') { while (*p && *p != '\n') p++; continue; }
        while (*p && *p != '=' && *p != '\n' && i < 15) k[i++] = *p++;
        k[i] = 0;
        if (*p != '=') { while (*p && *p != '\n') p++; continue; }
        p++;
        while (*p && *p != '\r' && *p != '\n' && j < 23) v[j++] = *p++;
        v[j] = 0;
        while (*p && *p != '\n') p++;
        cfg_kv(k, v);
    }
}

/* ---- PSKReporter spot (firmware adds frequency, time, own station) ---- */
static void spot(const char *call, int snr)
{
    char l[48], *p = l;
    int fd = icap_open("@SPOT", ICAP_O_WRITE);
    if (fd < 0) return;                               /* no spotting in this loader */
    p = s_cpy(p, call); p = s_cpy(p, " - 1500 FREEDV "); p = s_int(p, snr); p = s_cpy(p, "\n");
    icap_write(fd, l, (uint32_t)(p - l)); icap_close(fd);
}

/* ---- audio ----------------------------------------------------------- */
#define RING 4096u                                    /* > 2 x nin_max (1320 for 700D) */
static int16_t *ring;                                 /* buffers live in the heap: the app window is small */
static u32 r_wr, r_rd;
static int16_t *modem_in, *speech, chunk[256];
void *codec2_malloc(size_t n);

static int pump_audio(u32 *overruns)
{
    for (;;) {
        u32 room = RING - (r_wr - r_rd);
        if (room < 256u) return 0;
        int n = icap_audio_read(chunk, 256);
        if (n == ICAP_E_OVERRUN) { (*overruns)++; continue; }
        if (n <= 0) return n;
        for (int i = 0; i < n; i++) ring[(r_wr++) & (RING - 1u)] = chunk[i];
    }
}

static void line_hdr(char *b, const char *call, float snr)
{
    struct icap_time t; char *p = b;
    if (icap_clock_now(&t) == 0) { p = s_2(p, t.hour); p = s_2(p, t.min); p = s_cpy(p, " "); }
    p = s_cpy(p, fdv_mode_name(cfg_mode)); p = s_cpy(p, " ");
    p = s_int(p, (int)(snr + (snr < 0 ? -0.5f : 0.5f))); p = s_cpy(p, " dB  ");
    s_cpy(p, call);
}

int app_main(const struct icap_svc *svc)
{
    icap_use(svc);
    icap_clear();
    if (!ICAP_HAS(audio_read) || icap_audio_rate() != 8000 || !icap_heap_size()) {
        icap_print("FDV: firmware without 8 kHz audio / heap");
        while (!icap_should_stop()) icap_sleep_ms(200);
        return 1;
    }
    cfg_load();
    if (ICAP_HAS(mode)) {                            /* started as decoder mode: its name wins */
        char m[8];
        if (icap_mode(m, sizeof m) > 0) { int k = fdv_mode_from_name(m); if (k >= 0) cfg_mode = k; }
    }
    if (fdv_open(cfg_mode, icap_heap(), icap_heap_size()) != 0) {
        icap_print("FDV: not enough memory for the modem");
        while (!icap_should_stop()) icap_sleep_ms(200);
        return 1;
    }

    ring = codec2_malloc(RING * sizeof *ring);
    modem_in = codec2_malloc((size_t)fdv_modem_max() * sizeof *modem_in);
    speech = codec2_malloc((size_t)fdv_speech_max() * sizeof *speech);
    if (!ring || !modem_in || !speech) {
        icap_print("FDV: not enough memory for buffers");
        while (!icap_should_stop()) icap_sleep_ms(200);
        return 1;
    }

    char l[64], *p;
    p = s_cpy(l, "FreeDV "); p = s_cpy(p, fdv_mode_name(cfg_mode)); s_cpy(p, " RX");
    icap_set_line(0, l);
    p = s_cpy(l, "heap "); p = s_int(p, (int)(fdv_arena_used() / 1024u)); p = s_cpy(p, " of ");
    p = s_int(p, (int)(icap_heap_size() / 1024u)); s_cpy(p, " KiB");
    icap_set_line(6, l);
    icap_set_line(7, cfg_rec ? "recording speech to FDVRX.PCM" : "TX: needs firmware support");

    int rec = -1;
    if (cfg_rec) rec = icap_open("FDVRX.PCM", ICAP_O_WRITE);

    u32 overruns = 0, gen = 0, last_ui = 0, recorded = 0;
    int last_sync = -1;
    icap_audio_read(chunk, 1);                       /* first read starts the loader's capture */

    while (!icap_should_stop()) {
        if (pump_audio(&overruns) < 0) { icap_sleep_ms(20); continue; }
        int nin = fdv_rx_nin();
        if ((int)(r_wr - r_rd) < nin) { icap_sleep_ms(10); continue; }
        for (int i = 0; i < nin; i++) modem_in[i] = ring[(r_rd++) & (RING - 1u)];
        int ns = fdv_rx(modem_in, speech);
        const struct fdv_status *st = fdv_status();

        if (rec >= 0 && ns > 0 && st->sync && st->snr_db >= (float)cfg_sq) {
            if (icap_write(rec, speech, (uint32_t)ns * 2u) == ns * 2) recorded += (u32)ns;
        }
        if (st->call_gen != gen) {                    /* a station identified itself */
            gen = st->call_gen;
            line_hdr(l, st->call, st->snr_db);
            icap_decode_out(l);
            p = s_cpy(l, "heard: "); s_cpy(p, st->call); icap_set_line(2, l);
            spot(st->call, (int)st->snr_db);
        }
        if (st->sync != last_sync || icap_ticks() - last_ui > 500u) {
            last_sync = st->sync; last_ui = icap_ticks();
            p = s_cpy(l, st->sync ? "SYNC  SNR " : "no sync  SNR ");
            p = s_fix1(p, st->snr_db); p = s_cpy(p, " dB  off "); p = s_fix1(p, st->foff_hz); s_cpy(p, " Hz");
            icap_set_line(1, l);
            p = s_cpy(l, "frames "); p = s_int(p, (int)st->frames); p = s_cpy(p, "  voice ");
            p = s_int(p, (int)st->speech_frames); p = s_cpy(p, "  overrun "); s_int(p, (int)overruns);
            icap_set_line(3, l);
            if (rec >= 0) { p = s_cpy(l, "recorded "); p = s_int(p, (int)(recorded / 8000u)); s_cpy(p, " s"); icap_set_line(4, l); }
        }
        icap_yield();
    }
    if (rec >= 0) icap_close(rec);
    fdv_close();
    return 0;
}
