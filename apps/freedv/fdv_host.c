/* SPDX-License-Identifier: LGPL-2.1-or-later
 * PC test harness: runs fdv_core exactly as the ICAP app does, on raw 8 kHz s16 files.
 *   fdv_host rx <700D|700E|1600> modem.raw speech.raw
 *   fdv_host tx <700D|700E|1600> speech.raw modem.raw [CALL] */
#include "fdv_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char arena[240 * 1024];
static size_t arena_sz = sizeof arena;
static char vb1[BUFSIZ], vb2[BUFSIZ];
static int16_t b1[4096], b2[4096];

int main(int argc, char **argv)
{
    if (argc < 5) { fprintf(stderr, "usage: %s rx|tx MODE in out [CALL]\n", argv[0]); return 2; }
    int mode = fdv_mode_from_name(argv[2]);
    if (mode < 0 || (getenv("FDV_ARENA") && (arena_sz = (size_t)atoi(getenv("FDV_ARENA")))), fdv_open(mode, arena, arena_sz)) { fprintf(stderr, "open failed\n"); return 1; }
    FILE *fi = fopen(argv[3], "rb"), *fo = fopen(argv[4], "wb");
    if (!fi || !fo) { perror("file"); return 1; }
    setvbuf(fi, vb1, _IOFBF, sizeof vb1); setvbuf(fo, vb2, _IOFBF, sizeof vb2);
    if (!strcmp(argv[1], "tx")) {
        if (argc > 5) fdv_set_call(argv[5]);
        int ns = fdv_tx_speech_n(), nm = fdv_tx_modem_n();
        int16_t *sp = b1, *mo = b2;
        while (fread(sp, 2, ns, fi) == (size_t)ns) { fdv_tx(sp, mo); fwrite(mo, 2, nm, fo); }
    } else {
        int16_t *in = b1, *sp = b2;
        int nin, last_sync = -1; uint32_t gen = 0;
        while ((nin = fdv_rx_nin()) > 0 && fread(in, 2, nin, fi) == (size_t)nin) {
            int n = fdv_rx(in, sp);
            fwrite(sp, 2, n, fo);
            const struct fdv_status *s = fdv_status();
            if (s->sync != last_sync) { printf("frame %u sync=%d snr=%.1f foff=%.1f\n", s->frames, s->sync, s->snr_db, s->foff_hz); last_sync = s->sync; }
            if (s->call_gen != gen) { gen = s->call_gen; printf("frame %u call=%s\n", s->frames, s->call); }
        }
        const struct fdv_status *s = fdv_status();
        printf("frames=%u speech_frames=%u last_snr=%.1f\n", s->frames, s->speech_frames, s->snr_db);
    }
    printf("arena_peak=%zu\n", fdv_arena_used());
    return 0;
}
