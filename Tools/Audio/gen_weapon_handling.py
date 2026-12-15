"""Synthesizes the reload handling sounds (our own audio, no recordings): short metallic clicks, scrapes and clatters
that play on top of each gun's own reload, timed to the first-person reload motion.

  ZS_Mag_Out    - the release button and the magazine sliding out of the well
  ZS_Mag_In     - a short scrape and a heavy latch as the new magazine seats
  ZS_Mag_Drop   - the spent magazine hitting concrete and skittering (played by the dropped mag on impact)
  ZS_Bolt_Rack  - the charging handle pulled back and slammed home (empty reloads)

Pure standard library. Usage: python -I gen_weapon_handling.py <outDir>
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


def click(rnd, f=2400.0, dur=0.05, noise=0.8, decay=0.006, partials=(1.0, 1.51, 2.27)):
    """A metal click: a burst of bright noise and a few inharmonic partials ringing out fast."""
    n = int(dur * RATE)
    hp = OnePole(1800.0)
    out = []
    for i in range(n):
        t = i / RATE
        e = math.exp(-t / decay)
        x = noise * rnd.uniform(-1, 1) * e
        x -= hp(x)
        for k, p in enumerate(partials):
            x += math.sin(TAU * f * p * t) * math.exp(-t / (decay * (1.6 - 0.3 * k))) * (0.7 / (k + 1))
        out.append(x)
    return out


def thump(f0=110.0, dur=0.14, decay=0.035):
    n = int(dur * RATE)
    out = []
    ph = 0.0
    for i in range(n):
        t = i / RATE
        f = f0 * (1.0 + 1.4 * math.exp(-t * 70.0))
        ph += f / RATE
        out.append(math.sin(TAU * ph) * math.exp(-t / decay) * min(1.0, t * 3000.0))
    return out


def scrape(rnd, dur=0.12, lo=900.0, hi=3800.0, rise=True):
    """Metal sliding on metal: band-limited noise with a rough, grainy envelope."""
    n = int(dur * RATE)
    lp = OnePole(hi)
    hp = OnePole(lo)
    out = []
    grain = 0.0
    for i in range(n):
        t = i / RATE
        x = t / dur
        if i % 90 == 0:
            grain = rnd.uniform(0.4, 1.0)
        env = (math.sin(math.pi * x) ** 0.8) * grain * (0.6 + 0.4 * (x if rise else 1.0 - x))
        y = lp(rnd.uniform(-1, 1))
        y -= hp(y)
        out.append(y * env)
    return out


def ring(freqs, dur=0.35, decay=0.07):
    """A struck hollow metal body: a few modes with their own decays."""
    n = int(dur * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        x = 0.0
        for k, f in enumerate(freqs):
            x += math.sin(TAU * f * t) * math.exp(-t / (decay / (1.0 + 0.5 * k))) / (k + 1)
        out.append(x * min(1.0, t * 4000.0))
    return out


def mix(*parts):
    n = 0
    for p, _, off in parts:
        n = max(n, int(off * RATE) + len(p))
    out = [0.0] * n
    for p, gain, off in parts:
        o = int(off * RATE)
        for i, s in enumerate(p):
            out[o + i] += gain * s
    return out


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out_dir, exist_ok=True)
    rnd = random.Random(23)
    sounds = {
        # Button click, then the mag scraping out of the well, a little rattle as it clears.
        "ZS_Mag_Out": (mix((click(rnd, 2900.0, 0.04, 0.7, 0.004), 1.0, 0.0),
                           (scrape(rnd, 0.11, 1200.0, 4200.0, True), 0.55, 0.025),
                           (click(rnd, 1700.0, 0.05, 0.4, 0.008), 0.45, 0.13)), 0.75),
        # A short scrape as it lines up, then the latch: a heavy clack with a low body thump.
        "ZS_Mag_In": (mix((scrape(rnd, 0.07, 1000.0, 3200.0, True), 0.45, 0.0),
                          (click(rnd, 1900.0, 0.07, 1.0, 0.01), 1.0, 0.065),
                          (thump(120.0, 0.12, 0.03), 0.9, 0.066),
                          (click(rnd, 3300.0, 0.03, 0.4, 0.004), 0.35, 0.1)), 0.85),
        # Concrete: a dull knock with a hollow metal ring, two smaller bounces and a skitter.
        "ZS_Mag_Drop": (mix((thump(160.0, 0.1, 0.02), 0.9, 0.0),
                            (ring((1180.0, 2870.0, 4320.0), 0.3, 0.06), 0.6, 0.0),
                            (click(rnd, 2100.0, 0.04, 0.9, 0.005), 0.6, 0.0),
                            (ring((1210.0, 2930.0), 0.2, 0.04), 0.35, 0.15),
                            (click(rnd, 2500.0, 0.03, 0.8, 0.004), 0.35, 0.15),
                            (scrape(rnd, 0.09, 1500.0, 5000.0, False), 0.25, 0.22),
                            (click(rnd, 2800.0, 0.02, 0.6, 0.003), 0.2, 0.29)), 0.8),
        # Charging handle back (click + scrape), then forward hard (clack + thump).
        "ZS_Bolt_Rack": (mix((click(rnd, 2200.0, 0.04, 0.8, 0.006), 0.8, 0.0),
                             (scrape(rnd, 0.08, 900.0, 3600.0, True), 0.5, 0.015),
                             (click(rnd, 1600.0, 0.07, 1.0, 0.011), 1.0, 0.14),
                             (thump(100.0, 0.12, 0.03), 0.8, 0.141)), 0.85),
    }
    for name, (samples, level) in sounds.items():
        write(os.path.join(out_dir, name + ".wav"), samples, level)
        print("wrote %s (%.0f ms)" % (name, 1000.0 * len(samples) / RATE))


if __name__ == "__main__":
    main()
