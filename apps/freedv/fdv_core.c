/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "fdv_core.h"
#include "freedv_api.h"
#include "modem_stats.h"
#include "reliable_text.h"
#include <string.h>

void fdv_arena_init(void *base, size_t size);

static struct freedv *F;
static reliable_text_t RT;
static struct fdv_status ST;
static struct MODEM_STATS MS;
static const int MODES[] = { FREEDV_MODE_700D, FREEDV_MODE_700E, FREEDV_MODE_1600 };
static const char *const NAMES[] = { "700D", "700E", "1600" };

const char *fdv_mode_name(int m) { return (m >= 0 && m < 3) ? NAMES[m] : "?"; }
int fdv_mode_from_name(const char *s)
{
    for (int i = 0; i < 3; i++) if (!strcmp(s, NAMES[i])) return i;
    return -1;
}

static void on_text(reliable_text_t rt, const char *txt, int len, void *st)
{
    (void)st;
    if (len < 0) len = 0;
    if (len > (int)sizeof ST.call - 1) len = sizeof ST.call - 1;
    memcpy(ST.call, txt, (size_t)len); ST.call[len] = 0;
    ST.call_gen++;
    reliable_text_reset(rt);
}

int fdv_open(int mode, void *arena, size_t arena_size)
{
    if (mode < 0 || mode > 2) return -2;
    fdv_close();
    fdv_arena_init(arena, arena_size);
    memset(&ST, 0, sizeof ST);
    F = freedv_open(MODES[mode]);
    if (!F) return -1;
    freedv_set_eq(F, true);            /* speech EQ for 700C/D/E, as FreeDV GUI */
    freedv_set_tx_bpf(F, 1);
    freedv_set_clip(F, 0);
    if (mode != FDV_1600) {            /* reliable text: 700D/E only */
        RT = reliable_text_create();
        if (RT) { reliable_text_set_string(RT, "", 0); reliable_text_use_with_freedv(RT, F, on_text, 0); }
    }
    return 0;
}
void fdv_close(void) { F = 0; RT = 0; }   /* arena is reset by the next fdv_open */

int fdv_rx_nin(void)     { return freedv_nin(F); }
int fdv_modem_max(void)  { return freedv_get_n_max_modem_samples(F); }
int fdv_speech_max(void) { return freedv_get_n_max_speech_samples(F); }
void fdv_set_squelch(int on, float th) { freedv_set_squelch_en(F, on != 0); freedv_set_snr_squelch_thresh(F, th); }

int fdv_rx(const int16_t *in, int16_t *out)
{
    int n = freedv_rx(F, out, (short *)in);
    freedv_get_modem_extended_stats(F, &MS);
    ST.sync = MS.sync; ST.snr_db = MS.snr_est; ST.foff_hz = MS.foff;
    ST.frames++;
    if (n > 0 && ST.sync) ST.speech_frames++;
    return n;
}
const struct fdv_status *fdv_status(void) { return &ST; }

int  fdv_tx_speech_n(void) { return freedv_get_n_speech_samples(F); }
int  fdv_tx_modem_n(void)  { return freedv_get_n_tx_modem_samples(F); }
void fdv_tx(const int16_t *sp, int16_t *mod) { freedv_tx(F, mod, (short *)sp); }
void fdv_set_clip(int on) { freedv_set_clip(F, on != 0); }
void fdv_set_call(const char *call) { if (RT) reliable_text_set_string(RT, call, (int)strlen(call)); }
