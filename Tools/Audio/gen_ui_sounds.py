"""Synthesizes the menu sounds (our own audio, no recordings): short, gritty and metallic, to sit with the brush-stroke
menus.

  ZS_UI_Move    - a dry tick as the highlight moves
  ZS_UI_Select  - a metal latch: a click and a low thump
  ZS_UI_Back    - a softer, lower click
  ZS_UI_Open    - a brush whoosh as a menu slides in
  ZS_UI_Denied  - a low buzz for a locked or unaffordable item

Pure standard library. Usage: python -I gen_ui_sounds.py <outDir>
"""
import array
import math
import os
import random
import sys
import wave

RATE = 44100
TAU = 2.0 * math.pi


def write(path, samples, level=0.8):
    peak = max(1e-6, max(abs(s) for s in samples))
    data = array.array("h", [max(-32767, min(32767, int(level * s / peak * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


class OnePole:
    def __init__(self, cutoff_hz):
        self.set(cutoff_hz)
        self.y = 0.0

    def set(self, cutoff_hz):
        self.a = 1.0 - math.exp(-TAU * cutoff_hz / RATE)

    def __call__(self, x):
        self.y += self.a * (x - self.y)
        return self.y


def tick(rnd, f=2600.0, dur=0.05, noise=0.6, decay=0.009):
    n = int(dur * RATE)
    hp = OnePole(1500.0)
    out = []
    for i in range(n):
        t = i / RATE
        e = math.exp(-t / decay)
        x = noise * rnd.uniform(-1, 1) * e
        x -= hp(x)                                   # keep only the bright part of the noise
        x += math.sin(TAU * f * t) * e * 0.8 + math.sin(TAU * f * 1.51 * t) * e * 0.35
        out.append(x)
    return out


def thump(f0=90.0, dur=0.16, decay=0.045):
    n = int(dur * RATE)
    out = []
    ph = 0.0
    for i in range(n):
        t = i / RATE
        f = f0 * (1.0 + 1.2 * math.exp(-t * 60.0))
        ph += f / RATE
        out.append(math.sin(TAU * ph) * math.exp(-t / decay) * min(1.0, t * 2000.0))
    return out


def mix(*parts):
    n = max(len(p) for p, _, _ in parts)
    out = [0.0] * n
    for p, gain, offset in parts:
        o = int(offset * RATE)
        for i, s in enumerate(p):
            if o + i < n + o and o + i < len(out):
                out[o + i] += gain * s
            elif o + i >= len(out):
                out.append(gain * s)
    return out


def whoosh(rnd, dur=0.32):
    n = int(dur * RATE)
    lp = OnePole(400.0)
    hp = OnePole(150.0)
    out = []
    for i in range(n):
        t = i / RATE
        x = t / dur
        lp.set(400.0 + 5200.0 * math.sin(math.pi * min(1.0, x * 1.1)) ** 2)   # sweep up then down: a stroke of a brush
        env = math.sin(math.pi * x) ** 1.4
        y = lp(rnd.uniform(-1, 1))
        y -= hp(y)
        out.append(y * env)
    return out


def buzz(dur=0.18, f=92.0):
    n = int(dur * RATE)
    lp = OnePole(900.0)
    out = []
    for i in range(n):
        t = i / RATE
        saw = 2.0 * ((f * t) % 1.0) - 1.0
        env = min(1.0, t * 400.0) * (1.0 if t < dur - 0.04 else (dur - t) / 0.04)
        out.append(lp(saw) * env)
    return out


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out_dir, exist_ok=True)
    rnd = random.Random(17)
    sounds = {
        "ZS_UI_Move": (tick(rnd), 0.6),
        "ZS_UI_Select": (mix((tick(rnd, 1900.0, 0.06, 0.9, 0.012), 1.0, 0.0), (thump(), 0.9, 0.004), (tick(rnd, 3100.0, 0.04, 0.5, 0.006), 0.4, 0.045)), 0.8),
        "ZS_UI_Back": (mix((tick(rnd, 1400.0, 0.05, 0.5, 0.01), 1.0, 0.0), (thump(70.0, 0.12, 0.03), 0.5, 0.0)), 0.65),
        "ZS_UI_Open": (whoosh(rnd), 0.7),
        "ZS_UI_Denied": (mix((buzz(), 1.0, 0.0), (buzz(0.12, 69.0), 0.8, 0.0)), 0.6),
    }
    for name, (samples, level) in sounds.items():
        write(os.path.join(out_dir, name + ".wav"), samples, level)
        print("wrote %s (%.0f ms)" % (name, 1000.0 * len(samples) / RATE))


if __name__ == "__main__":
    main()
