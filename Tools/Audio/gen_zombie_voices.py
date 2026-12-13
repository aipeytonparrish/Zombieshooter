"""Synthesizes original zombie vocals (groans, attack snarls, sprinter screams, death rattles) - no recordings, our own
audio. A rough glottal source with a sub-harmonic "fry" (the growl), breath noise, three formant filters and soft
saturation. Pure standard library, so it runs on the engine's bundled Python.
Usage: python -I gen_zombie_voices.py <outDir>"""
import array, math, os, random, sys, wave

RATE = 22050


def biquad_bandpass(x, freq, q):
    w0 = 2 * math.pi * freq / RATE
    alpha = math.sin(w0) / (2 * q)
    b0, b1, b2 = alpha, 0.0, -alpha
    a0, a1, a2 = 1 + alpha, -2 * math.cos(w0), 1 - alpha
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    y = [0.0] * len(x)
    x1 = x2 = y1 = y2 = 0.0
    for i, s in enumerate(x):
        o = b0 * s + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, s, y1, o
        y[i] = o
    return y


def voice(rng, dur, f0a, f0b, noise, fry, forms, attack, release, drive=2.6):
    n = int(dur * RATE)
    phase = 0.0
    jitter = 0.0
    lp = 0.0
    src = [0.0] * n
    for i in range(n):
        t = i / n
        jitter += rng.uniform(-0.002, 0.002)
        jitter *= 0.995
        f0 = (f0a + (f0b - f0a) * t) * (1 + 0.03 * math.sin(2 * math.pi * 5.3 * i / RATE) + jitter)
        phase += f0 / RATE
        saw = 1.0 - 2.0 * (phase % 1.0)
        # Sub-harmonic every other cycle: the throaty growl.
        sub = 1.0 - fry * (0.5 + 0.5 * math.sin(math.pi * phase))
        lp += 0.35 * (rng.uniform(-1, 1) - lp)
        src[i] = (1 - noise) * saw * sub + noise * lp * 1.6
    out = [0.0] * n
    for (fa, fb), gain, q in forms:
        # Formant glides from fa to fb over the sound (approximated in 4 blocks).
        blocks = 4
        for b in range(blocks):
            s0, s1 = b * n // blocks, (b + 1) * n // blocks
            f = fa + (fb - fa) * (b + 0.5) / blocks
            seg = biquad_bandpass(src[max(0, s0 - 400):s1], f, q)[(s0 - max(0, s0 - 400)):]
            for j, v in enumerate(seg):
                out[s0 + j] += v * gain
    peak = max(1e-6, max(abs(v) for v in out))
    trem_rate = rng.uniform(3.5, 7.0)
    res = []
    for i, v in enumerate(out):
        t = i / RATE
        env = min(1.0, t / attack) * min(1.0, (dur - t) / release)
        env *= 0.82 + 0.18 * math.sin(2 * math.pi * trem_rate * t + 1.3)
        res.append(math.tanh(drive * v / peak) * env)
    peak = max(1e-6, max(abs(v) for v in res))
    return [0.85 * v / peak for v in res]


def write(path, samples):
    data = array.array("h", [max(-32767, min(32767, int(s * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


def main(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    rng = random.Random(1337)
    uh = [((620, 470), 1.0, 5.0), ((1050, 880), 0.55, 6.0), ((2450, 2300), 0.22, 7.0)]
    ah = [((780, 700), 1.0, 4.5), ((1250, 1150), 0.6, 5.5), ((2650, 2500), 0.25, 7.0)]
    ee = [((520, 820), 1.0, 4.0), ((1900, 1350), 0.7, 5.0), ((2900, 2700), 0.3, 6.0)]
    made = []
    for k in range(6):
        made.append(("ZV_Groan_%d" % (k + 1), voice(rng, rng.uniform(1.4, 2.4), rng.uniform(78, 118), rng.uniform(58, 92),
                                                      rng.uniform(0.2, 0.32), rng.uniform(0.45, 0.7), uh, 0.18, 0.5)))
    for k in range(4):
        made.append(("ZV_Snarl_%d" % (k + 1), voice(rng, rng.uniform(0.45, 0.7), rng.uniform(135, 170), rng.uniform(95, 120),
                                                      rng.uniform(0.38, 0.5), 0.4, ah, 0.03, 0.2, drive=3.4)))
    for k in range(3):
        made.append(("ZV_Scream_%d" % (k + 1), voice(rng, rng.uniform(0.9, 1.3), rng.uniform(250, 300), rng.uniform(170, 210),
                                                       rng.uniform(0.45, 0.55), 0.25, ee, 0.05, 0.35, drive=3.8)))
    for k in range(3):
        made.append(("ZV_Death_%d" % (k + 1), voice(rng, rng.uniform(0.7, 1.0), rng.uniform(120, 140), rng.uniform(50, 62),
                                                      0.35, 0.6, uh, 0.04, 0.45)))
    for name, s in made:
        write(os.path.join(out_dir, name + ".wav"), s)
        print(name, len(s) / RATE)


if __name__ == "__main__":
    main(sys.argv[1])
