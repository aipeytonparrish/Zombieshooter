"""Synthesizes the game's ambience beds and the hub's music bed (our own audio, no recordings), as seamless loops.

  amb_bunker  - ventilation hum, moving air, far-off metal knocks and a sub rumble under a concrete bunker
  amb_streets - gusting wind through a dead city, a distant low rumble, the odd creak of metal
  amb_hub     - high rooftop wind and a far city drone
  music_hub   - a slow, dark pad (D minor: Dm - Bb - Gm - A) with a sparse music-box line over it
  heartbeat   - a low lub-dub loop the player hears when close to death

Pure standard library. Usage: python -I gen_ambience.py <outDir>
"""
import array
import math
import os
import random
import sys
import wave

RATE = 32000
TAU = 2.0 * math.pi


def write(path, samples, level=0.85):
    peak = max(1e-6, max(abs(s) for s in samples))
    data = array.array("h", [max(-32767, min(32767, int(level * s / peak * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


def make_loop(samples, fade_s=2.0):
    """Crossfade the tail into the head so the file loops without a click or a seam."""
    f = int(fade_s * RATE)
    body = samples[:-f]
    tail = samples[-f:]
    for i in range(f):
        a = i / f
        # equal-power crossfade
        body[i] = body[i] * math.sin(0.5 * math.pi * a) + tail[i] * math.cos(0.5 * math.pi * a)
    return body


class OnePole:
    def __init__(self, cutoff_hz):
        self.a = 1.0 - math.exp(-TAU * cutoff_hz / RATE)
        self.y = 0.0

    def __call__(self, x):
        self.y += self.a * (x - self.y)
        return self.y


def brown(n, rnd, leak=0.997):
    out = [0.0] * n
    y = 0.0
    for i in range(n):
        y = y * leak + rnd.uniform(-1.0, 1.0) * 0.06
        out[i] = y
    return out


def knock(out, at, f, decay, amp, rnd):
    """A distant resonant metal hit: a few inharmonic partials, dull attack."""
    partials = [(1.0, 1.0), (2.32, 0.45), (3.9, 0.22), (5.4, 0.1)]
    n = min(len(out) - at, int(decay * 5 * RATE))
    lp = OnePole(1800.0)
    for i in range(n):
        t = i / RATE
        s = 0.0
        for r, a in partials:
            s += a * math.exp(-t / (decay / r ** 0.5)) * math.sin(TAU * f * r * t)
        s += math.exp(-t * 90.0) * rnd.uniform(-1, 1) * 0.5
        out[at + i] += amp * lp(s)


def amb_bunker(dur=34.0, seed=7):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    air = brown(n, rnd)
    lp_air = OnePole(380.0)
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        wob = 1.0 + 0.004 * math.sin(TAU * 0.13 * t)
        hum = 0.22 * math.sin(TAU * 50.0 * wob * t) + 0.12 * math.sin(TAU * 100.0 * wob * t + 0.4) + 0.05 * math.sin(TAU * 150.0 * t)
        breath = 0.75 + 0.25 * math.sin(TAU * 0.07 * t) * math.sin(TAU * 0.023 * t + 1.0)
        sub = 0.25 * math.sin(TAU * 31.0 * t) * (0.6 + 0.4 * math.sin(TAU * 0.05 * t))
        out[i] = hum + 1.8 * lp_air(air[i]) * breath + sub
    for _ in range(6):
        knock(out, int(rnd.uniform(1.0, dur - 4.0) * RATE), rnd.uniform(70.0, 160.0), rnd.uniform(0.5, 1.1), rnd.uniform(0.25, 0.5), rnd)
    return make_loop(out)


def wind(n, rnd, base_cut, gust_rate, gust_depth, seed_phase):
    noise = [rnd.uniform(-1.0, 1.0) for _ in range(n)]
    lp1, lp2 = OnePole(base_cut), OnePole(base_cut)
    hp = OnePole(60.0)
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        g = 0.55 + gust_depth * (0.5 * math.sin(TAU * gust_rate * t + seed_phase) + 0.3 * math.sin(TAU * gust_rate * 2.7 * t + 1.3)
                                 + 0.2 * math.sin(TAU * gust_rate * 0.37 * t + 2.1))
        # The filter opens a little as a gust builds: a whistle more than a hiss.
        lp1.a = 1.0 - math.exp(-TAU * base_cut * (0.6 + 0.8 * max(0.0, g)) / RATE)
        x = lp2(lp1(noise[i]))
        out[i] = (x - hp(x)) * max(0.05, g)
    return out


def amb_streets(dur=36.0, seed=11):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    w = wind(n, rnd, 520.0, 0.06, 0.55, 0.3)
    rum = brown(n, rnd, 0.9995)
    lp = OnePole(70.0)
    out = [0.0] * n
    for i in range(n):
        out[i] = 3.0 * w[i] + 1.2 * lp(rum[i])
    for _ in range(4):
        knock(out, int(rnd.uniform(1.0, dur - 4.0) * RATE), rnd.uniform(180.0, 320.0), rnd.uniform(0.3, 0.6), rnd.uniform(0.04, 0.09), rnd)
    return make_loop(out)


def amb_hub(dur=36.0, seed=23):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    w = wind(n, rnd, 900.0, 0.09, 0.65, 1.7)
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        city = 0.05 * (math.sin(TAU * 41.0 * t) + 0.6 * math.sin(TAU * 61.5 * t + 0.7)) * (0.7 + 0.3 * math.sin(TAU * 0.04 * t))
        out[i] = 3.2 * w[i] + city
    return make_loop(out)


def note_hz(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)


def music_hub(seed=5):
    """Four chords, 12 s each (48 s loop): a dark detuned pad with a slow filter, and a music-box line on top."""
    rnd = random.Random(seed)
    bar = 12.0
    chords = [[38, 50, 53, 57, 64],    # Dm(add9):   D2 D3 F3 A3 E4
              [34, 50, 53, 58, 62],    # Bb:         Bb1 D3 F3 Bb3 D4
              [31, 50, 55, 58, 62],    # Gm:         G1 D3 G3 Bb3 D4
              [33, 49, 52, 57, 61]]    # A:          A1 C#3 E3 A3 C#4
    dur = bar * len(chords) + 2.5   # extra tail for the loop crossfade
    n = int(dur * RATE)
    out = [0.0] * n
    # Pad: three slightly detuned saws per note, each chord swelling in and out, overlapping the next.
    for ci, chord in enumerate(chords):
        start = ci * bar - 2.0
        length = bar + 4.0
        i0 = max(0, int(start * RATE))
        i1 = min(n, int((start + length) * RATE))
        voices = []
        for m in chord:
            for det in (-0.06, 0.0, 0.07):
                voices.append([note_hz(m + det), rnd.random(), 1.0 if m < 45 else 0.55])
        lp = OnePole(500.0)
        for i in range(i0, i1):
            t = (i / RATE) - start
            env = math.sin(math.pi * min(1.0, max(0.0, t / length))) ** 1.5
            s = 0.0
            for v in voices:
                v[1] += v[0] / RATE
                s += v[2] * (1.0 - 2.0 * (v[1] % 1.0))
            lp.a = 1.0 - math.exp(-TAU * (260.0 + 380.0 * env) / RATE)
            out[i] += 0.05 * env * lp(s)
    # Music box: a sparse line in D minor, one note every 1.5 s or so, some rests.
    scale = [62, 64, 65, 67, 69, 70, 72, 74, 76, 77]
    line_rnd = random.Random(seed + 1)
    t = 1.0
    idx = 4
    while t < bar * len(chords) - 1.0:
        if line_rnd.random() < 0.78:
            idx = max(0, min(len(scale) - 1, idx + line_rnd.choice([-2, -1, -1, 1, 1, 2, 0])))
            f = note_hz(scale[idx] + 12)
            i0 = int(t * RATE)
            ln = min(n - i0, int(2.6 * RATE))
            for i in range(ln):
                tt = i / RATE
                e = math.exp(-tt * 2.2) * min(1.0, tt * 400.0)
                s = math.sin(TAU * f * tt) + 0.35 * math.sin(TAU * f * 2.0 * tt) * math.exp(-tt * 3.0) + 0.12 * math.sin(TAU * f * 4.18 * tt) * math.exp(-tt * 6.0)
                out[i0 + i] += 0.16 * e * s
        t += line_rnd.choice([1.5, 1.5, 1.5, 3.0, 0.75])
    # A soft heartbeat-like low pulse under the last chord, so the loop leans back into the first.
    return make_loop(out, 2.5)


def heartbeat(bpm=78.0, beats=8, seed=3):
    """Lub-dub, low and close: two pitched-down thumps per beat. Loops seamlessly (a whole number of beats)."""
    rnd = random.Random(seed)
    period = 60.0 / bpm
    n = int(period * beats * RATE)
    out = [0.0] * n

    def thump(at, f0, amp, decay):
        ph = 0.0
        ln = min(n - at, int(decay * 6 * RATE))
        for i in range(ln):
            t = i / RATE
            f = f0 * (1.0 + 0.9 * math.exp(-t * 40.0))   # a quick downward pitch sweep gives it the "thud"
            ph += f / RATE
            out[at + i] += amp * math.exp(-t / decay) * min(1.0, t * 300.0) * math.sin(TAU * ph)

    for b in range(beats):
        at = int(b * period * RATE)
        thump(at, 52.0, 1.0, 0.07)
        thump(at + int(0.27 * RATE), 46.0, 0.7 + rnd.uniform(-0.05, 0.05), 0.08)
    return out


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out_dir, exist_ok=True)
    for name, fn, level in (("ZS_Amb_Bunker", amb_bunker, 0.8), ("ZS_Amb_Streets", amb_streets, 0.8),
                            ("ZS_Amb_Hub", amb_hub, 0.8), ("ZS_Music_Hub", music_hub, 0.85), ("ZS_Heartbeat", heartbeat, 0.9)):
        samples = fn()
        write(os.path.join(out_dir, name + ".wav"), samples, level)
        print("wrote %s (%.1f s)" % (name, len(samples) / RATE))


if __name__ == "__main__":
    main()
