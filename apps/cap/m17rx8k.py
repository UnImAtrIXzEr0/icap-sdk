#!/usr/bin/env python3
"""m17rx8k.py - M17 receive chain for 8 kHz audio captured by an ICAP app (or a simulation).
Upsamples to 48 kHz, optional de-emphasis compensation, RRC matched filter (alpha 0.5),
DC/level tracking, picks the best of 10 sampling phases via the M17 sync words, and writes one
float per symbol (+-1/+-3 scale) for m17-packet-decode / m17-decoder-sym.
   m17rx8k.py in.pcm out.sym [--deemph-us 0] [--invert]"""
import sys, argparse, numpy as np
from scipy import signal

def rrc(alpha=0.5, sps=10, span=8):
    t = np.arange(-span*sps//2, span*sps//2+1)/sps
    h = np.zeros_like(t)
    for i, x in enumerate(t):
        if abs(x) < 1e-9: h[i] = 1 - alpha + 4*alpha/np.pi
        elif abs(abs(4*alpha*x) - 1) < 1e-9:
            h[i] = alpha/np.sqrt(2)*((1+2/np.pi)*np.sin(np.pi/(4*alpha)) + (1-2/np.pi)*np.cos(np.pi/(4*alpha)))
        else:
            h[i] = (np.sin(np.pi*x*(1-alpha)) + 4*alpha*x*np.cos(np.pi*x*(1+alpha)))/(np.pi*x*(1-(4*alpha*x)**2))
    return h/np.sqrt(np.sum(h**2))

# M17 sync words as symbols (spec): LSF 0x55F7, STR 0xFF5D, PKT 0x75FF, preamble +3,-3
def sw(word):
    m = {0b01: 3, 0b00: 1, 0b10: -1, 0b11: -3}
    return np.array([m[(word >> (14-2*i)) & 3] for i in range(8)], float)
SYNCS = {'LSF': sw(0x55F7), 'STR': sw(0xFF5D), 'PKT': sw(0x75FF), 'BERT': sw(0xDF55)}

def level(s):
    a = np.abs(s); act = a > 0.2 * a.max()
    return np.sqrt(np.mean(s[act]**2)) / np.sqrt(5.0) if act.any() else 1.0

def demod(x8, deemph_us=0.0, invert=False):
    x = signal.resample_poly(x8.astype(float), 6, 1)          # 8k -> 48k
    if deemph_us > 0:                                         # undo a 1-pole de-emphasis
        a = np.exp(-1/(48000*deemph_us*1e-6))
        x = signal.lfilter([1, -a], [1-a], x)
    if invert: x = -x
    y = signal.lfilter(rrc(), 1, x)
    best = None
    for ph in range(10):
        s = y[ph::10]
        s = s - signal.medfilt(s, 191)                        # slow DC wander (FM HPF / offset)
        s = s / level(s)
        score = 0.0
        for k, p in SYNCS.items():
            c = np.correlate(s, p, 'valid') / (np.linalg.norm(p) * 1.0)
            score = max(score, c.max())
        if best is None or score > best[0]: best = (score, ph, s)
    return best

if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('inp'); ap.add_argument('out')
    ap.add_argument('--deemph-us', type=float, default=0.0); ap.add_argument('--invert', action='store_true')
    a = ap.parse_args()
    x8 = np.fromfile(a.inp, dtype='<i2')
    score, ph, s = demod(x8, a.deemph_us, a.invert)
    s.astype('<f4').tofile(a.out)
    print(f'phase {ph} sync score {score:.1f} (ideal ~25) symbols {len(s)}', file=sys.stderr)

def slicer(v):
    return np.clip(2*np.round((v+3)/2)-3, -3, 3)

def demod_eq(x8, ntaps=31, mu=0.001):
    """Matched filter, then a fractionally spaced (2 sps) LMS equaliser: trained on the M17
    preamble (+3/-3 alternating, 192 symbols), then decision-directed. It undoes linear distortion
    of the radio's audio path (de-emphasis, high-pass, low-pass, group delay)."""
    y = signal.lfilter(rrc(), 1, signal.resample_poly(x8.astype(float), 6, 1))
    best = None
    for ph in range(5):
        z = y[ph::5]
        z = z / (np.std(z) + 1e-9) * 2
        pre = np.tile([3.0, -3.0], 48)                      # 96 known preamble symbols
        for off in (0, 1):
            zs = z[off::2]
            c = np.correlate(zs, pre, 'valid')
            k = int(np.argmax(np.abs(c)))
            sign = 1.0 if c[k] > 0 else -1.0
            if best is not None and abs(c[k]) <= best[0]: continue
            best = (abs(c[k]), z, off, k, sign)
    _, z, off, k, sign = best
    w = np.zeros(ntaps); w[ntaps//2] = 1.0
    n0 = 2*k + off - ntaps//2
    nsym = (len(z) - n0 - ntaps) // 2
    out = np.zeros(max(nsym, 0))
    for n in range(len(out)):
        i = n0 + 2*n
        if i < 0: continue
        seg = z[i:i+ntaps]; v = w @ seg
        d = sign * (3.0 if n % 2 == 0 else -3.0) if n < 96 else slicer(np.array([v]))[0]
        w += mu * (d - v) * seg
        out[n] = v
    return np.concatenate([np.zeros(16), out])
