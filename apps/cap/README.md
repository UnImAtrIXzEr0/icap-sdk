# CAP.APP – receive-audio recorder (measurement tool)

Records the ICAP receive audio (8 kHz, 16 bit, mono, raw) to `CAPnn.PCM` in the app folder, for offline
analysis of the radio's audio path. Start it from MENU › SET › Apps; it stops after `secs=` seconds from
`CAP.CFG` (default 30) or on STOP. The window shows elapsed time, peak level, clipped samples and gaps.

First use: check whether the IC-705's FM / FM-D receive audio can carry M17 (4FSK, 4800 Bd).
[`m17rx8k.py`](m17rx8k.py) (numpy/scipy) turns a capture into symbols for libm17's decoders:
matched filter, sync search and an adaptive equaliser trained on the M17 preamble.

```sh
sh build.sh                                   # -> build/CAP.APP
python3 m17rx8k.py CAP00.PCM cap.sym          # then: m17-packet-decode -c < cap.sym
```

Simulation result (codec2-free, libm17 packets): 8 kHz sampling and a 3 kHz low-pass do not hurt;
a flat response down to ~100 Hz decodes with the equaliser; a steep 300 Hz high-pass (CTCSS filter)
does not. Captures from the radio decide which case the IC-705 is.

License: LGPL-2.1-or-later.
