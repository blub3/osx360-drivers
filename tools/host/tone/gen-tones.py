#!/usr/bin/env python3
"""Test sounds for the owner's ear (audio thread): 16-bit stereo PCM WAV, standard library only.
Usage: gen-tones.py OUTDIR. Writes p1..p5 at 48 kHz, p1 and p3 again at 44.1 kHz, and z48/z44
(2 s of digital silence, to try the player on the G5 without a sound)."""
import math, struct, sys, wave, os

def db(x):
    return 10 ** (x / 20.0)

def tone(rate, f, secs, amp, left=True, right=True, fade_in=0.0, fade_out=0.010):
    n = int(round(rate * secs)); fi = int(rate * fade_in); fo = int(rate * fade_out); out = []
    for i in range(n):
        g = 1.0
        if fi and i < fi: g = i / fi
        if fo and i >= n - fo: g = min(g, (n - 1 - i) / fo)
        s = amp * g * math.sin(2 * math.pi * f * i / rate)
        out.append((s if left else 0.0, s if right else 0.0))
    return out

def sweep(rate, f0, f1, secs, amp, fade=0.010):
    n = int(round(rate * secs)); k = math.log(f1 / f0); fo = int(rate * fade); out = []
    for i in range(n):
        t = i / rate
        ph = 2 * math.pi * f0 * secs / k * (math.exp(k * t / secs) - 1)   # exponential sweep
        g = 1.0
        if i < fo: g = i / fo
        if i >= n - fo: g = min(g, (n - 1 - i) / fo)
        s = amp * g * math.sin(ph)
        out.append((s, s))
    return out

def silence(rate, secs):
    return [(0.0, 0.0)] * int(round(rate * secs))

def write(path, rate, frames):
    w = wave.open(path, 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate)
    data = bytearray()
    for l, r in frames:
        data += struct.pack('<hh', int(round(l * 32767)), int(round(r * 32767)))
    w.writeframes(bytes(data)); w.close()

def parts(rate):
    a = db(-12)
    return {
        'p1': silence(rate, 1.0) + tone(rate, 1000, 5.0, a),                       # starts at once, phase 0
        'p2': tone(rate, 440, 3.0, a, right=False, fade_in=0.010) + tone(rate, 660, 3.0, a, left=False, fade_in=0.010),
        'p3': sweep(rate, 100, 10000, 10.0, a),
        'p4': tone(rate, 1000, 2.0, a, fade_in=0.005, fade_out=0.005) + silence(rate, 1.0) + tone(rate, 1000, 2.0, a, fade_in=0.005),
        'p5': tone(rate, 1000, 4.0, db(-40), fade_in=0.010),
    }

out = sys.argv[1]
for name, fr in parts(48000).items():
    write(os.path.join(out, name + '-48.wav'), 48000, fr)
p44 = parts(44100)
for name in ('p1', 'p3'):
    write(os.path.join(out, name + '-44.wav'), 44100, p44[name])
write(os.path.join(out, 'z48.wav'), 48000, silence(48000, 2.0))
write(os.path.join(out, 'z44.wav'), 44100, silence(44100, 2.0))
