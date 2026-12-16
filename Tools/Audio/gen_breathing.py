"""Synthesizes the survivor's own breath (our own audio, no recordings):

  breath_winded   - a 4.2 s seamless loop of hard breathing through a mask filter: three in-out cycles. Its volume and
                    pitch follow how winded you are (UZSMovementComponent::GetExertion).

Pure standard library. Usage: python -I gen_breathing.py <outDir>
"""
import array
import math
import os
import random
import sys
import wave

RATE = 32000
TAU = 2.0 * math.pi


def write(path, samples, level=0.9):
    peak = max(1e-6, max(abs(s) for s in samples))
    data = array.array("h", [max(-32767, min(32767, int(level * s / peak * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


class BandPass:
    def __init__(self, freq, q):
        self.q = 1.0 / max(q, 0.5)
        self.low = 0.0
        self.band = 0.0
        self.set(freq)

    def set(self, freq):
        self.f = 2.0 * math.sin(math.pi * min(freq, RATE * 0.24) / RATE)

    def __call__(self, x):
        self.low += self.f * self.band
        high = x - self.low - self.q * self.band
        self.band += self.f * high
        return self.band


def winded(rng, seconds=4.2, cycles=3):
    n = int(seconds * RATE)
    cyc = n // cycles
    f1 = BandPass(700.0, 2.2)
    f2 = BandPass(1900.0, 3.0)
    out = [0.0] * n
    for c in range(cycles):
        inhale = int(cyc * rng.uniform(0.38, 0.42))
        gap = int(cyc * 0.06)
        exhale = cyc - inhale - 2 * gap
        base = c * cyc
        for i in range(inhale):
            x = i / inhale
            env = math.sin(math.pi * x) ** 0.8
            f1.set(900.0 + 500.0 * x)      # drawn in: brighter, rising
            f2.set(2300.0 + 600.0 * x)
            nz = rng.uniform(-1.0, 1.0)
            out[base + i] = 0.8 * env * (f1(nz) + 0.6 * f2(nz))
        for i in range(exhale):
            x = i / exhale
            env = (1.0 - x) ** 1.3 * min(1.0, x / 0.06)
            f1.set(620.0 - 180.0 * x)      # let out: lower, falling, a little longer
            f2.set(1500.0 - 300.0 * x)
            nz = rng.uniform(-1.0, 1.0)
            out[base + inhale + gap + i] = env * (f1(nz) + 0.45 * f2(nz))
    return out


def main():
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    rng = random.Random(5519)
    write(os.path.join(out_dir, "breath_winded.wav"), winded(rng), 0.85)
    print("breathing: 1 sound written to", out_dir)


if __name__ == "__main__":
    main()
