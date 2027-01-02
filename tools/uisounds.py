# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# From sounds/tones.py of Etesian for LineageOS (https://github.com/Etesian-design/android_vendor_etesian): the sounds the home screen uses.
"""Etesian's interface sounds: wind and breath, made from scratch (filtered noise and blown tones). 48 kHz mono.

    uisounds.py DIRECTORY      writes popup.wav (edit mode), close.wav, close_multiple.wav, volume_max.wav (a volume key at the top of the scale)
"""
import os
import sys
import wave

import numpy as np

SR = 48000
# Every sound sits this far under full scale: present, never loud.
QUIET = 0.6


def hz(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def t_of(dur):
    return np.arange(int(SR * dur)) / SR


def wind(t, start, dur, f0, f1, width=0.35, gain=1.0, seed=1, attack=None):
    """A breath of wind: noise through a soft band that glides from f0 to f1 Hz (a gust, a whoosh).

    Filtered block by block in the frequency domain (overlapping Hann windows), so the band can move."""
    n = len(t)
    rng = np.random.default_rng(seed)
    noise = rng.standard_normal(n)
    out = np.zeros(n)
    blk, hop = 2048, 128
    win = np.hanning(blk)
    norm = np.zeros(n + blk)
    freqs = np.fft.rfftfreq(blk, 1 / SR)
    pink = 1.0   # white: the noise reaches the top of the band
    for a in range(0, n, hop):
        seg = noise[a:a + blk]
        if len(seg) < blk:
            seg = np.pad(seg, (0, blk - len(seg)))
        x = np.clip((a / SR - start) / dur, 0, 1)
        fc = f0 * (f1 / f0) ** x          # glides evenly in pitch
        lf = np.log2(np.maximum(freqs, 1) / fc)
        # The gust's band, and a faint airy hiss above it (what makes wind sound open, not muffled).
        band = (np.exp(-0.5 * (lf / width) ** 2) + 0.3 * np.exp(-0.5 * ((lf - 2.6) / 1.2) ** 2)) * pink
        y = np.fft.irfft(np.fft.rfft(seg * win) * band, blk) * win
        m = min(blk, n - a)
        out[a:a + m] += y[:m]
        norm[a:a + blk] += win ** 2
    out /= np.maximum(norm[:n], 1e-3)
    out /= np.max(np.abs(out)) or 1
    a = attack if attack is not None else dur * 0.35
    x = t - start
    shape = np.where((x < 0) | (x > dur), 0.0,
                     np.sin(np.pi / 2 * np.clip(x / a, 0, 1)) ** 2 * np.clip((dur - x) / max(dur - a, 1e-3), 0, 1) ** 1.5)
    return gain * out * shape


def air(t, start, midi, dur, gain=1.0, breath=0.25, seed=3, vibrato=0.002):
    """A tone blown across a bottle: a soft sine with a slow sway and a band of breath around its pitch."""
    f = hz(midi)
    x = np.clip(t - start, 0, None)
    ph = 2 * np.pi * np.cumsum(f * (1 + vibrato * np.sin(2 * np.pi * 4.5 * x))) / SR
    a = min(0.08, dur * 0.3)
    shape = np.where((t < start) | (x > dur), 0.0,
                     np.sin(np.pi / 2 * np.clip(x / a, 0, 1)) ** 2 * np.exp(-np.maximum(x - a, 0) / (dur * 0.45)))
    sparkle = np.exp(-x / 0.05)
    tone = (np.sin(ph) + 0.06 * np.sin(2 * ph) + sparkle * (0.05 * np.sin(3 * ph) + 0.03 * np.sin(5 * ph))) * shape
    # The breath: a narrow band at the pitch, and the lip's airy hiss high above it.
    return gain * (tone + breath * 0.6 * wind(t, start, dur, f * 0.98, f * 1.02, 0.12, seed=seed, attack=a)
                   + breath * 0.7 * wind(t, start, dur * 0.6, 9000, 14000, 0.8, seed=seed + 50, attack=a))


def soften(s, room=0.16):
    """Delicate: a short soft room (decaying noise) so nothing ends dry. Full range: nothing is filtered away."""
    n = len(s)
    rng = np.random.default_rng(99)
    ir_len = int(SR * 0.35)
    ir = rng.standard_normal(ir_len) * np.exp(-np.arange(ir_len) / (SR * 0.07))
    ir[0] = 0
    size = 1 << int(np.ceil(np.log2(n + ir_len)))
    f = np.fft.rfftfreq(size, 1 / SR)
    lp = 1.0   # no filtering: the full 48 kHz band (to 24 kHz) is kept
    S = np.fft.rfft(s, size)
    wet = np.fft.irfft(S * np.fft.rfft(ir, size) * lp * lp, size)[:n]
    dry = np.fft.irfft(S * lp, size)[:n]
    return dry + room * wet / (np.max(np.abs(wet)) or 1) * (np.max(np.abs(dry)) or 1)


def finish(s, peak=0.7, fade=0.01):
    # Room for the soft tail to die away, instead of being cut at the sound's end.
    s = soften(np.concatenate([s, np.zeros(int(SR * 0.12))]))
    s = s / (np.max(np.abs(s)) or 1) * peak * QUIET
    n = int(SR * fade)
    if n and len(s) > n and np.any(s):
        s[-n:] *= np.linspace(1, 0, n)
    return s


def write(path, s):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        rng = np.random.default_rng(0)
        dither = (rng.random(len(s)) - rng.random(len(s))) / 32767   # TPDF: smooth quiet tails, no grit
        w.writeframes(np.round(np.clip(s + dither, -1, 1) * 32767).astype("<i2").tobytes())


def ui():
    out = {}
    # Long press, edit mode: a gust that rises, with a faint blown note at its top.
    t = t_of(0.35)
    out["popup"] = finish(wind(t, 0, 0.26, 900, 2800, 0.45, seed=5, attack=0.12) + 0.35 * air(t, 0.12, 86, 0.2, breath=0.3), 0.55)
    # Closing: the gust falls away; a ripple of three for closing all.
    t = t_of(0.32); out["close"] = finish(wind(t, 0, 0.3, 3000, 700, 0.4, seed=6, attack=0.05), 0.5)
    t = t_of(0.5); out["close_multiple"] = finish(sum((1 - 0.2 * i) * wind(t, i * 0.08, 0.3, 3200 - 300 * i, 650, 0.4,
                                                                             seed=7 + i, attack=0.05) for i in range(3)), 0.5)
    # The volume cannot go higher.
    t = t_of(0.22); out["volume_max"] = finish(air(t, 0, 88, 0.18, breath=0.3), 0.5)
    return out


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, s in ui().items():
        write(os.path.join(sys.argv[1], name + ".wav"), s)
