"""Synthesizes the dread set (our own audio, no recordings): what you hear when the infected are on top of you.

  dread_drone        - a 10 s seamless loop: low detuned tones beating against each other under a dark wind. It fades up
                       with the number of infected hunting you close by and sits under the map's ambience.
  dread_behind_1..3  - a wet, rasping breath drawn in right behind your ear (played when one reaches you unseen)
  dread_runner_1..2  - a rising, tearing swell that ends on a low hit: a runner has broken from the pack toward you

Pure standard library. Usage: python -I gen_dread.py <outDir>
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


class OnePole:
    def __init__(self, cutoff_hz):
        self.a = 1.0 - math.exp(-TAU * max(10.0, cutoff_hz) / RATE)
        self.y = 0.0

    def __call__(self, x):
        self.y += self.a * (x - self.y)
        return self.y


class BandPass:
    """A two-pole resonator (state variable), enough for a breathy formant."""

    def __init__(self, freq, q):
        self.f = 2.0 * math.sin(math.pi * min(freq, RATE * 0.24) / RATE)
        self.q = 1.0 / max(q, 0.5)
        self.low = 0.0
        self.band = 0.0

    def set(self, freq):
        self.f = 2.0 * math.sin(math.pi * min(freq, RATE * 0.24) / RATE)

    def __call__(self, x):
        self.low += self.f * self.band
        high = x - self.low - self.q * self.band
        self.band += self.f * high
        return self.band


def lowpass(samples, cutoff, passes=2):
    for _ in range(passes):
        f = OnePole(cutoff)
        samples = [f(s) for s in samples]
    return samples


def highpass(samples, cutoff):
    f = OnePole(cutoff)
    return [s - f(s) for s in samples]


def drone(rng, seconds=10.0):
    n = int(seconds * RATE)
    # Every partial completes a whole number of cycles in the loop, and every slow wobble a whole number of periods:
    # the end meets the start with no seam.
    def whole(freq):
        return round(freq * seconds) / seconds
    partials = [(whole(41.2), 1.0), (whole(41.9), 0.8), (whole(55.3), 0.55), (whole(61.7), 0.4), (whole(82.6), 0.3), (whole(110.4), 0.12)]
    wob = [(whole(0.1), rng.random() * TAU), (whole(0.2), rng.random() * TAU), (whole(0.3), rng.random() * TAU)]
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        s = 0.0
        for k, (f, a) in enumerate(partials):
            am = 0.65 + 0.35 * math.sin(TAU * wob[k % 3][0] * t + wob[k % 3][1] + k)
            s += a * am * math.sin(TAU * f * t + 0.3 * math.sin(TAU * wob[(k + 1) % 3][0] * t))
        out[i] = s
    # Dark wind: low-passed noise, its level swelling on the same whole-period wobbles, crossfaded over the seam.
    noise = [rng.uniform(-1.0, 1.0) for _ in range(n + RATE)]
    noise = lowpass(noise, 260.0, 3)
    fade = RATE
    wind = [0.0] * n
    for i in range(n):
        w = noise[i]
        if i < fade:
            x = i / fade
            w = w * x + noise[n + i] * (1.0 - x)
        wind[i] = w * (0.5 + 0.5 * math.sin(TAU * wob[0][0] * (i / RATE) + 1.3))
    peak_w = max(1e-6, max(abs(s) for s in wind))
    peak_o = max(1e-6, max(abs(s) for s in out))
    return [o / peak_o + 0.55 * w / peak_w for o, w in zip(out, wind)]


def breath(rng, seconds):
    n = int(seconds * RATE)
    f1 = BandPass(rng.uniform(520.0, 680.0), 5.0)
    f2 = BandPass(rng.uniform(1350.0, 1700.0), 6.0)
    f3 = BandPass(rng.uniform(2500.0, 3100.0), 5.0)
    rasp_rate = rng.uniform(34.0, 46.0)
    out = []
    for i in range(n):
        x = i / n
        t = i / RATE
        # Drawn in: swells, then cuts off wet.
        env = (x ** 1.6) * (1.0 - max(0.0, (x - 0.9) / 0.1)) if x < 1.0 else 0.0
        rasp = 0.55 + 0.45 * (1.0 if math.sin(TAU * rasp_rate * t + 2.0 * math.sin(TAU * 3.1 * t)) > -0.2 else 0.15)
        f1.set(600.0 + 260.0 * x)
        f2.set(1500.0 + 500.0 * x)
        nz = rng.uniform(-1.0, 1.0)
        out.append(env * rasp * (f1(nz) + 0.7 * f2(nz) + 0.35 * f3(nz)))
    # A click of spit at the end.
    k = int(0.9 * n)
    for j in range(int(0.012 * RATE)):
        if k + j < n:
            out[k + j] += 0.5 * rng.uniform(-1.0, 1.0) * (1.0 - j / (0.012 * RATE))
    return highpass(out, 180.0)


def runner_sting(rng, seconds=1.1):
    n = int(seconds * RATE)
    swell = int(0.78 * n)
    bp = BandPass(900.0, 3.0)
    out = [0.0] * n
    for i in range(swell):
        x = i / swell
        bp.set(700.0 + 3200.0 * x * x)
        tear = 0.6 + 0.4 * math.sin(TAU * (28.0 + 40.0 * x) * (i / RATE))
        out[i] = (x ** 3) * tear * bp(rng.uniform(-1.0, 1.0)) * 1.4
    # The hit: a low thud with a short noisy crack on top.
    f0 = rng.uniform(52.0, 60.0)
    for i in range(swell, n):
        t = (i - swell) / RATE
        thud = math.sin(TAU * (f0 + 60.0 * math.exp(-t * 30.0)) * t) * math.exp(-t * 9.0)
        crack = rng.uniform(-1.0, 1.0) * math.exp(-t * 60.0) * 0.5
        out[i] = 1.6 * thud + crack
    return out


def main():
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    rng = random.Random(4127)
    write(os.path.join(out_dir, "dread_drone.wav"), drone(rng), 0.8)
    for i in range(3):
        write(os.path.join(out_dir, "dread_behind_%d.wav" % (i + 1)), breath(rng, rng.uniform(0.9, 1.25)), 0.9)
    for i in range(2):
        write(os.path.join(out_dir, "dread_runner_%d.wav" % (i + 1)), runner_sting(rng, rng.uniform(1.0, 1.2)), 0.9)
    print("dread: 6 sounds written to", out_dir)


if __name__ == "__main__":
    main()
