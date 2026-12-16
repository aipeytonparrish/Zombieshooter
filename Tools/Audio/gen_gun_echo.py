"""Synthesizes what a shot does to the place it is fired in (our own audio, no recordings). One of these plays under
the gun's own report, picked by what is around the shooter:

  echo_open_1..3    - open ground: the crack comes back late off far walls, low and long, rolling away
  echo_street_1..3  - a street between buildings: quick slap-backs fluttering between the facades
  echo_room_1..3    - indoors: one tight, boomy thump of the room loading up, gone in half a second

Pure standard library. Usage: python -I gen_gun_echo.py <outDir>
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


def lowpass(samples, cutoff, passes=2):
    for _ in range(passes):
        f = OnePole(cutoff)
        samples = [f(s) for s in samples]
    return samples


def highpass(samples, cutoff):
    f = OnePole(cutoff)
    return [s - f(s) for s in samples]


def crack(rng, seconds, tone):
    """The report itself as it would arrive off a wall: a burst of noise with a falling low thump under it."""
    n = int(seconds * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        env = math.exp(-t * 26.0)
        thump = math.sin(TAU * (tone + 90.0 * math.exp(-t * 40.0)) * t) * math.exp(-t * 14.0)
        out.append(env * rng.uniform(-1.0, 1.0) + 0.9 * thump)
    return out


def add(dst, src, at, gain):
    start = int(at * RATE)
    for i, s in enumerate(src):
        j = start + i
        if j >= len(dst):
            break
        dst[j] += gain * s


def open_ground(rng):
    n = int(2.1 * RATE)
    out = [0.0] * n
    # Two or three far returns, each duller than the last, then a low roll.
    t = rng.uniform(0.16, 0.24)
    gain = 1.0
    cut = 1500.0
    for _ in range(rng.randint(2, 3)):
        add(out, lowpass(crack(rng, 0.5, rng.uniform(55.0, 75.0)), cut, 2), t, gain)
        t += rng.uniform(0.19, 0.34)
        gain *= 0.55
        cut *= 0.6
    roll = lowpass([rng.uniform(-1.0, 1.0) for _ in range(n)], 170.0, 3)
    for i in range(n):
        x = i / RATE
        out[i] += 2.2 * roll[i] * min(1.0, x / 0.25) * math.exp(-x * 2.3)
    return highpass(out, 35.0)


def street(rng):
    n = int(1.5 * RATE)
    out = [0.0] * n
    # Flutter between two facades: evenly spaced slaps dying quickly, a touch brighter than the open returns.
    gap = rng.uniform(0.055, 0.085)
    t = rng.uniform(0.05, 0.08)
    gain = 1.0
    cut = 3200.0
    for _ in range(7):
        add(out, lowpass(crack(rng, 0.22, rng.uniform(80.0, 110.0)), cut, 2), t, gain)
        t += gap * rng.uniform(0.92, 1.1)
        gain *= 0.62
        cut *= 0.8
    tail = lowpass([rng.uniform(-1.0, 1.0) for _ in range(n)], 420.0, 2)
    for i in range(n):
        x = i / RATE
        out[i] += 1.3 * tail[i] * math.exp(-x * 4.2) * min(1.0, x / 0.05)
    return highpass(out, 50.0)


def room(rng):
    n = int(0.62 * RATE)
    f1 = rng.uniform(58.0, 74.0)
    f2 = f1 * rng.uniform(1.45, 1.6)
    noise = lowpass([rng.uniform(-1.0, 1.0) for _ in range(n)], 900.0, 2)
    out = []
    for i in range(n):
        t = i / RATE
        modes = math.sin(TAU * f1 * t) * math.exp(-t * 9.0) + 0.6 * math.sin(TAU * f2 * t + 0.7) * math.exp(-t * 12.0)
        out.append(1.4 * modes + 1.1 * noise[i] * math.exp(-t * 11.0) * min(1.0, t / 0.008))
    return out


def main():
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    rng = random.Random(9031)
    for i in range(3):
        write(os.path.join(out_dir, "echo_open_%d.wav" % (i + 1)), open_ground(rng), 0.85)
        write(os.path.join(out_dir, "echo_street_%d.wav" % (i + 1)), street(rng), 0.85)
        write(os.path.join(out_dir, "echo_room_%d.wav" % (i + 1)), room(rng), 0.9)
    print("gun echo: 9 sounds written to", out_dir)


if __name__ == "__main__":
    main()
