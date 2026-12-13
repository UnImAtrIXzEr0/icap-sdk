/* SPDX-License-Identifier: LGPL-2.1-or-later
 * CAP.APP - records the ICAP receive audio (8 kHz s16 mono) to the SD card for offline analysis.
 * Start from MENU > SET > Apps. Each start writes CAPnn.PCM (nn = 00..99, first free), up to
 * CAP.CFG secs=<n> seconds (default 30) or until STOP. Shows level, clipping and gaps. */
#include "icap.h"

typedef unsigned int u32;
static char *s_cpy(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *s_int(char *d, int v)
{
    char t[12]; int n = 0; u32 u = v < 0 ? (u32)-v : (u32)v;
    if (v < 0) *d++ = '-';
    do { t[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *d++ = t[--n];
    *d = 0; return d;
}
static int cfg_secs(void)
{
    char b[64]; int fd = icap_open("CAP.CFG", ICAP_O_READ), n, v = 0;
    if (fd < 0) return 30;
    n = icap_read(fd, b, sizeof b - 1); icap_close(fd);
    if (n <= 0) return 30;
    b[n] = 0;
    for (char *p = b; *p; p++)
        if (p[0] == 's' && p[1] == 'e' && p[2] == 'c' && p[3] == 's' && p[4] == '=') {
            for (p += 5; *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
            break;
        }
    return v > 0 && v <= 600 ? v : 30;
}

static int16_t buf[2048];

int app_main(const struct icap_svc *svc)
{
    icap_use(svc);
    icap_clear();
    if (!ICAP_HAS(audio_read) || icap_audio_rate() <= 0) { icap_print("CAP: no audio service"); while (!icap_should_stop()) icap_sleep_ms(200); return 1; }
    char name[12] = "CAP00.PCM", l[64], *p;
    int fd = -1;
    for (int i = 0; i < 100; i++) {                      /* first free CAPnn.PCM */
        name[3] = (char)('0' + i / 10); name[4] = (char)('0' + i % 10);
        int t = icap_open(name, ICAP_O_READ);
        if (t >= 0) { icap_close(t); continue; }
        fd = icap_open(name, ICAP_O_WRITE); break;
    }
    if (fd < 0) { icap_print("CAP: cannot create file"); while (!icap_should_stop()) icap_sleep_ms(200); return 1; }
    int rate = icap_audio_rate(), secs = cfg_secs();
    u32 total = 0, gaps = 0, clip = 0, limit = (u32)rate * (u32)secs, last = 0;
    int peak = 0;
    p = s_cpy(l, "CAP -> "); p = s_cpy(p, name); p = s_cpy(p, "  "); p = s_int(p, rate); s_cpy(p, " Hz");
    icap_set_line(0, l);
    icap_audio_read(buf, 1);                              /* starts the capture */
    while (!icap_should_stop() && total < limit) {
        int n = icap_audio_read(buf, 2048);
        if (n == ICAP_E_OVERRUN) { gaps++; continue; }
        if (n <= 0) { icap_sleep_ms(20); continue; }
        for (int i = 0; i < n; i++) { int a = buf[i] < 0 ? -buf[i] : buf[i]; if (a > peak) peak = a; if (a >= 32000) clip++; }
        if (icap_write(fd, buf, (uint32_t)n * 2u) != n * 2) { icap_print("CAP: SD write error"); break; }
        total += (u32)n;
        if (icap_ticks() - last > 500u) {
            last = icap_ticks();
            p = s_cpy(l, "time "); p = s_int(p, (int)(total / (u32)rate)); p = s_cpy(p, " / "); p = s_int(p, secs); s_cpy(p, " s");
            icap_set_line(1, l);
            p = s_cpy(l, "peak "); p = s_int(p, peak); p = s_cpy(p, "  clipped "); p = s_int(p, (int)clip); p = s_cpy(p, "  gaps "); s_int(p, (int)gaps);
            icap_set_line(2, l);
            peak = 0;
        }
    }
    icap_close(fd);
    icap_set_line(3, "done - file closed");
    while (!icap_should_stop()) icap_sleep_ms(200);
    return 0;
}
