# FDV.APP – FreeDV 700D/700E for the custom IC-705 firmware (ICAP)

Status: **receive only, not yet tested on the radio.** Built for SQ6EMM release 20261204v17 (IC-705 E, Icom 1.41).

## What it does
- Registers the decoder modes **700D** and **700E** (MODE screen, RTTY button). Selecting one sets USB-D and starts the app.
- Demodulates the 8 kHz receive audio with codec2 (unchanged upstream code, compile-time trimmed to 700D/700E and the 700C vocoder).
- Shows sync, SNR, frequency offset, frame counters and heap use in the app window.
- Prints one line per identified station (FreeDV reliable text) on the DECODE screen and spots it to PSKReporter via `@SPOT` (mode `FREEDV`), when spotting is enabled for the mode.
- Optional: records the decoded speech to `FDVRX.PCM` (8 kHz, 16 bit, mono, raw) when `rec=1` is set in `FDV.CFG`.

Speech to the speaker and transmit need firmware services ICAP does not offer yet (mic audio, speaker audio, PTT-driven TX). `fdv_core` already contains and tests the TX side.

## Memory (IC-705, split image)
| Part | Size | Limit |
|---|---|---|
| Code + data + BSS (app window) | ~60 KB | 80 KiB |
| Tables (.rodata, data region) | ~100 KB | 240 KiB region |
| Heap peak 700D / 700E (measured on 32-bit ARM under qemu) | ~98 KB / ~71 KB | ~145 KB left in the region |

## Tests (PC and qemu-arm, same code as on the radio)
- Reference `freedv_tx` (codec2) → our RX: sync, speech and call sign decoded for 700D, 700E.
- Our TX → reference `freedv_rx`: decodes; our TX → our RX on ARM: call sign decoded.
- AWGN (codec2 `ch`): 700D decodes the call sign down to about 0 dB SNR (3 kHz).

## Build
```sh
git clone https://github.com/drowe67/codec2 && (cd codec2 && mkdir build_host && cd build_host && cmake .. && make)
CODEC2=$PWD/codec2 sh build.sh                       # in apps/freedv/   # -> build/705/FDV.APP, build/host/fdv_host[_arm]
```
Needs arm-none-eabi-gcc; optional arm-linux-gnueabihf-gcc + qemu-user for the ARM harness.

## Install
Copy `FDV.APP` (and optionally `FDV.CFG`) into `\IC-705\Apps\` on the SD card next to the runtime files of release 20261204v17.

## License
LGPL-2.1-or-later ([`LICENSE`](LICENSE); codec2 is LGPL-2.1, (c) David Rowe VK5DGR and contributors). Uses `../../icap.h` (MIT) and `../q65/mkapp_split.py` (MIT) of this SDK.
