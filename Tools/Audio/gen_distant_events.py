"""Synthesizes the open world's far-off happenings (our own audio, no recordings), each a one-shot the game plays from a
real direction 60-160 m away so the dead city sounds inhabited beyond what the player can see:

  dist_siren_1/2      - a civil-defence siren winding up and down, smeared by distance and echo
  dist_caralarm_1/2   - a car alarm's whoop and chirp cycle, then it gives up
  dist_gunfire_1/2/3  - a far-off volley (someone else is still fighting), each crack with its slap-back off buildings
  dist_collapse_1/2   - something heavy giving way: a deep crack, a rumble, debris settling
  dist_glass          - a window going, then shards ringing down
  dist_boom           - a far explosion: low thump and a long rolling tail
  dist_crows_1/2      - crows calling (harsh, falling caws)

Pure standard library. Usage: python -I gen_distant_events.py <outDir>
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
        self.set(cutoff_hz)
        self.y = 0.0

    def set(self, cutoff_hz):
        self.a = 1.0 - math.exp(-TAU * max(10.0, cutoff_hz) / RATE)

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


def echo(samples, delays, gains, tail_s=1.5):
    """Slap-backs off far buildings: a few delayed, darker copies."""
    out = samples + [0.0] * int(tail_s * RATE)
    for d, g in zip(delays, gains):
        off = int(d * RATE)
        dark = lowpass(samples, 1800.0, 1)
        for i, s in enumerate(dark):
            if i + off < len(out):
                out[i + off] += s * g
    return out


def distance(samples, cutoff=2200.0):
    """Far away: the air takes the top off, the low end stays."""
    return lowpass(highpass(samples, 60.0), cutoff, 2)


def fade(samples, fin=0.05, fout=0.6):
    n = len(samples)
    a, b = int(fin * RATE), int(fout * RATE)
    for i in range(min(a, n)):
        samples[i] *= i / a
    for i in range(min(b, n)):
        samples[n - 1 - i] *= i / b
    return samples


def siren(seed, dur=9.0):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    ph = 0.0
    lo, hi = 380.0 + rnd.uniform(-20, 20), 820.0 + rnd.uniform(-30, 30)
    cycle = rnd.uniform(3.6, 4.4)
    for i in range(n):
        t = i / RATE
        # Wind up, slow rise and fall, wind down at the end.
        env_f = 0.5 - 0.5 * math.cos(TAU * t / cycle)
        spin = min(1.0, t / 1.2) * min(1.0, (dur - t) / 1.8)
        f = lo + (hi - lo) * env_f * spin
        ph += TAU * f / RATE
        # A rotor siren is rich in odd harmonics with a little roughness.
        s = math.sin(ph) + 0.35 * math.sin(3 * ph) + 0.18 * math.sin(5 * ph)
        s *= (0.25 + 0.75 * spin) * (0.85 + 0.15 * math.sin(TAU * 7.0 * t))
        out[i] = s
    out = distance(out, 1600.0)
    return fade(echo(out, [0.42, 0.9], [0.35, 0.18], 1.6), 0.4, 1.2)


def car_alarm(seed, dur=7.5):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    ph = 0.0
    pattern = rnd.choice(["whoop", "chirp"])
    for i in range(n):
        t = i / RATE
        if pattern == "whoop":
            k = (t % 0.55) / 0.55
            f = 700 + 900 * k
        else:
            k = int(t / 0.12) % 2
            f = 1500 if k else 1150
        ph += TAU * f / RATE
        s = 1.0 if math.sin(ph) > 0 else -1.0   # a cheap square-wave horn
        gate = 1.0 if (t % 2.6) < 2.1 else 0.0  # its cycles
        out[i] = s * gate * min(1.0, (dur - t) / 0.4)
    out = distance(out, 2400.0)
    return fade(echo(out, [0.31, 0.74], [0.3, 0.15], 1.2), 0.02, 0.5)


def crack(n, rnd, bright):
    """One far shot: a sharp noise burst into a low thump."""
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        env = math.exp(-t * (55.0 if bright else 35.0))
        thump = math.sin(TAU * (90 + 40 * math.exp(-t * 30)) * t) * math.exp(-t * 18.0)
        out[i] = (rnd.uniform(-1, 1) * env) * 0.9 + thump * 0.7
    return out


def gunfire(seed, dur=4.5):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    t = rnd.uniform(0.05, 0.2)
    auto = rnd.random() < 0.6
    shots = rnd.randint(6, 14) if auto else rnd.randint(2, 5)
    for k in range(shots):
        start = int(t * RATE)
        c = crack(int(0.5 * RATE), rnd, rnd.random() < 0.5)
        g = rnd.uniform(0.6, 1.0)
        for i, s in enumerate(c):
            if start + i < n:
                out[start + i] += s * g
        t += rnd.uniform(0.08, 0.13) if auto else rnd.uniform(0.35, 0.9)
        if auto and rnd.random() < 0.15:
            t += rnd.uniform(0.3, 0.7)   # a pause in the burst
        if t > dur - 1.2:
            break
    out = distance(out, 1500.0)
    return fade(echo(out, [0.28, 0.61, 1.05], [0.45, 0.28, 0.14], 1.8), 0.01, 0.8)


def collapse(seed, dur=6.5):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    br = 0.0
    for i in range(n):
        t = i / RATE
        # The crack, then the rumble swelling and settling, debris in the tail.
        crack_ = rnd.uniform(-1, 1) * math.exp(-t * 20.0) * 1.2
        br = 0.995 * br + rnd.uniform(-1, 1) * 0.06
        swell = min(1.0, t / 0.6) * math.exp(-max(0.0, t - 0.8) * 0.9)
        rumble = br * swell * 3.0
        out[i] = crack_ + rumble
    # Debris: small knocks scattered over the tail.
    for _ in range(rnd.randint(25, 45)):
        at = int(rnd.uniform(0.8, dur - 0.8) * RATE)
        f = rnd.uniform(160, 600)
        for j in range(int(0.12 * RATE)):
            if at + j < n:
                tt = j / RATE
                out[at + j] += math.sin(TAU * f * tt) * math.exp(-tt * 45.0) * rnd.uniform(0.1, 0.35) * math.exp(-(at / RATE) * 0.3)
    out = distance(out, 900.0)
    return fade(echo(out, [0.5, 1.1], [0.3, 0.15], 1.5), 0.01, 1.4)


def glass(seed, dur=3.0):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        out[i] = rnd.uniform(-1, 1) * math.exp(-t * 14.0) * 0.9
    for _ in range(rnd.randint(30, 50)):
        at = int(rnd.uniform(0.05, 2.2) * RATE)
        f = rnd.uniform(2500, 6500)
        a = rnd.uniform(0.05, 0.25)
        for j in range(int(0.08 * RATE)):
            if at + j < n:
                tt = j / RATE
                out[at + j] += math.sin(TAU * f * tt) * math.exp(-tt * 60.0) * a
    out = lowpass(highpass(out, 400.0), 5200.0, 1)
    return fade(echo(out, [0.24, 0.55], [0.3, 0.14], 1.0), 0.005, 0.6)


def boom(seed, dur=7.0):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    br = 0.0
    for i in range(n):
        t = i / RATE
        thump = math.sin(TAU * (48 + 30 * math.exp(-t * 6)) * t) * math.exp(-t * 2.2)
        br = 0.997 * br + rnd.uniform(-1, 1) * 0.05
        roll = br * math.exp(-t * 0.55) * 2.5
        out[i] = thump * 1.3 + roll + rnd.uniform(-1, 1) * math.exp(-t * 25.0) * 0.5
    out = distance(out, 700.0)
    return fade(echo(out, [0.7, 1.6], [0.35, 0.2], 2.0), 0.005, 2.0)


def caw(n, rnd):
    """One crow call: a harsh, buzzy, falling note."""
    out = [0.0] * n
    ph = 0.0
    f0 = rnd.uniform(520, 680)
    for i in range(n):
        t = i / RATE
        f = f0 * (1.0 - 0.35 * (t / (n / RATE)))
        ph += TAU * f / RATE
        saw = 2.0 * ((ph / TAU) % 1.0) - 1.0
        rough = 1.0 + 0.6 * math.sin(TAU * 70.0 * t)   # the rasp
        env = min(1.0, t / 0.02) * min(1.0, (n / RATE - t) / 0.06)
        out[i] = saw * rough * env
    return out


def crows(seed, dur=4.5):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out = [0.0] * n
    t = 0.1
    while t < dur - 0.6:
        c = caw(int(rnd.uniform(0.22, 0.38) * RATE), rnd)
        g = rnd.uniform(0.5, 1.0)
        start = int(t * RATE)
        for i, s in enumerate(c):
            if start + i < n:
                out[start + i] += s * g
        t += rnd.uniform(0.32, 0.6) if rnd.random() < 0.7 else rnd.uniform(0.8, 1.4)
    # A vocal tract: band it into the caw's body.
    out = lowpass(highpass(out, 450.0), 2600.0, 2)
    return fade(echo(out, [0.2], [0.2], 0.8), 0.01, 0.4)


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out_dir, exist_ok=True)
    jobs = {
        "dist_siren_1": lambda: siren(1), "dist_siren_2": lambda: siren(2, 10.5),
        "dist_caralarm_1": lambda: car_alarm(3), "dist_caralarm_2": lambda: car_alarm(8, 8.0),
        "dist_gunfire_1": lambda: gunfire(4), "dist_gunfire_2": lambda: gunfire(5), "dist_gunfire_3": lambda: gunfire(9, 5.5),
        "dist_collapse_1": lambda: collapse(6), "dist_collapse_2": lambda: collapse(7, 7.5),
        "dist_glass": lambda: glass(10), "dist_boom": lambda: boom(11),
        "dist_crows_1": lambda: crows(12), "dist_crows_2": lambda: crows(13, 5.5),
    }
    for name, make in jobs.items():
        write(os.path.join(out_dir, name + ".wav"), make())
        print("wrote", name)


if __name__ == "__main__":
    main()
