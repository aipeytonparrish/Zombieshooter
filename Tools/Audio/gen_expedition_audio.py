"""Synthesizes the expedition's sounds (our own audio, no recordings).

  ZS_Helicopter - a seamless loop of a utility helicopter at a hover: the two-blade rotor's slap (~10.5 Hz), the
                  turbine whine over it and a low airframe rumble. Played as it drops you off and while the exfil comes in.
  ZS_Pickup_*   - pick-up sounds for valuables by tier: cheap (a soft cloth rustle), medium (a satisfying clink),
                  rare (a bright two-note chime over a clink).

Pure standard library. Usage: python -I gen_expedition_audio.py <outDir>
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


class OnePole:
    def __init__(self, cutoff_hz):
        self.a = 1.0 - math.exp(-TAU * cutoff_hz / RATE)
        self.y = 0.0

    def __call__(self, x):
        self.y += self.a * (x - self.y)
        return self.y


def helicopter(seconds=8.0, seed=7):
    rnd = random.Random(seed)
    n = int(seconds * RATE)
    blade = 10.5          # blade passes per second; 10.5 * 8 s = 84 whole cycles, so the loop is seamless
    lp_slap = OnePole(900.0)
    lp_body = OnePole(160.0)
    lp_air = OnePole(2500.0)
    hp_prev = 0.0
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        ph = (t * blade) % 1.0
        # The slap: a sharp attack and fast decay at each blade pass, filtered noise for the body of it.
        env = math.exp(-ph * 9.0) * (1.0 - math.exp(-ph * 600.0))
        noise = rnd.uniform(-1.0, 1.0)
        slap = lp_slap(noise) * env * 3.2
        thump = math.sin(TAU * 42.0 * t) * env * 0.9   # the chest thump under each slap
        # Rotor wash: a steady band of air noise, swelling slightly with the blades.
        air = (lp_air(noise) - hp_prev) * (0.18 + 0.08 * env)
        hp_prev = hp_prev + 0.02 * (lp_air.y - hp_prev)
        # Airframe rumble and the turbine whine (two partials with a slow wobble that also has whole cycles in 8 s).
        body = lp_body(rnd.uniform(-1.0, 1.0)) * 1.4
        wob = 1.0 + 0.004 * math.sin(TAU * 0.25 * t)
        whine = 0.05 * math.sin(TAU * 1125.0 * wob * t) + 0.03 * math.sin(TAU * 2250.0 * wob * t)
        out[i] = slap + thump + air + body + whine
    # The filters' warm-up: crossfade the first 0.5 s with the last 0.5 s computed again is overkill; a short fade
    # across the seam is enough because the blade cycle already lines up.
    f = int(0.25 * RATE)
    for i in range(f):
        a = i / f
        out[i] = out[i] * a + out[n - f + i] * (1.0 - a)
    return out[: n - f]


def pickup(tier, seed=3):
    rnd = random.Random(seed + tier)
    n = int((0.35 if tier == 0 else 0.6 if tier == 1 else 1.1) * RATE)
    out = [0.0] * n
    lp = OnePole(1800.0 if tier == 0 else 5000.0)
    for i in range(n):
        t = i / RATE
        noise = lp(rnd.uniform(-1.0, 1.0))
        if tier == 0:
            # Cloth and paper: a rustle with two soft bumps.
            env = math.exp(-t * 14.0) + 0.6 * math.exp(-max(0.0, t - 0.09) * 20.0) * (t > 0.09)
            out[i] = noise * env
        else:
            # A clink: inharmonic metal partials with a hard attack, plus a short rattle.
            env = math.exp(-t * (9.0 if tier == 1 else 6.0))
            metal = sum(a * math.sin(TAU * f * t) for f, a in ((1870.0, 0.5), (2630.0, 0.35), (4110.0, 0.2), (5340.0, 0.12)))
            out[i] = metal * env * 0.6 + noise * math.exp(-t * 40.0) * 0.5
            if tier == 2:
                # The bright two-note chime of something valuable (a fifth: E6 then B6).
                for start, f in ((0.05, 1318.5), (0.17, 1975.5)):
                    if t >= start:
                        tt = t - start
                        out[i] += 0.55 * math.exp(-tt * 3.2) * (math.sin(TAU * f * tt) + 0.3 * math.sin(TAU * 2 * f * tt))
    return out


def main():
    out_dir = sys.argv[1]
    os.makedirs(out_dir, exist_ok=True)
    write(os.path.join(out_dir, "ZS_Helicopter.wav"), helicopter(), 0.8)
    for tier, name in enumerate(("Cheap", "Medium", "Rare")):
        write(os.path.join(out_dir, "ZS_Pickup_%s.wav" % name), pickup(tier), 0.75)
    print("wrote expedition audio to", out_dir)


if __name__ == "__main__":
    main()
