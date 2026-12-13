/* SPDX-License-Identifier: LGPL-2.1-or-later
 * fdv_core - FreeDV voice engine for ICAP apps, independent of the radio.
 * Wraps codec2's freedv_api: one mode at a time, all memory from one arena. */
#ifndef FDV_CORE_H
#define FDV_CORE_H
#include <stddef.h>
#include <stdint.h>

enum { FDV_700D = 0, FDV_700E = 1, FDV_1600 = 2 };

struct fdv_status {
    int      sync;        /* 1 = modem in sync                       */
    float    snr_db;      /* SNR estimate, dB in 3 kHz              */
    float    foff_hz;     /* frequency offset estimate, Hz          */
    uint32_t frames;      /* modem frames processed                 */
    uint32_t speech_frames; /* frames with decoded speech           */
    char     call[16];    /* last call sign from reliable text, "" = none */
    uint32_t call_gen;    /* increments when call[] changes          */
};

const char *fdv_mode_name(int mode);
int  fdv_mode_from_name(const char *s);                 /* -1 if unknown */

/* arena: all codec2 allocations come from here; returns 0 or <0 (no memory / bad mode) */
int  fdv_open(int mode, void *arena, size_t arena_size);
void fdv_close(void);
size_t fdv_arena_used(void);

/* receive: feed exactly fdv_rx_nin() samples, get up to fdv_speech_max() samples back */
int  fdv_rx_nin(void);
int  fdv_modem_max(void);
int  fdv_speech_max(void);
int  fdv_rx(const int16_t *modem_in, int16_t *speech_out);    /* returns speech samples */
const struct fdv_status *fdv_status(void);
void fdv_set_squelch(int on, float thresh_db);

/* transmit (needs mic + PTT services from the firmware, phase 2) */
int  fdv_tx_speech_n(void);                                    /* speech samples per frame */
int  fdv_tx_modem_n(void);                                     /* modem samples per frame  */
void fdv_tx(const int16_t *speech_in, int16_t *modem_out);
void fdv_set_clip(int on);  /* TX clipper: lower PAPR, more average power (default off) */
void fdv_set_call(const char *call);                           /* sent via reliable text */

#endif
