"""Synthesizes the round-change ritual (our own audio, no recordings): a deep bell toll with a low choir-ish hum for the
end of a round, and a rising detuned drone that lands on a hit for the start of the next. Pure standard library.
Usage: python -I gen_round_stings.py <outDir>"""
import array, math, os, random, sys, wave

RATE = 32000


def write(path, samples):
    peak = max(1e-6, max(abs(s) for s in samples))
    data = array.array("h", [max(-32767, min(32767, int(0.9 * s / peak * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


def toll(dur=5.5, f=73.0):
    # Inharmonic bell partials (hum, prime, tierce, quint, nominal...) each with its own decay.
    partials = [(0.5, 1.0, 3.8), (1.0, 0.9, 3.0), (1.19, 0.5, 2.2), (1.5, 0.35, 1.8), (2.0, 0.6, 1.5), (2.74, 0.3, 0.9),
                (3.76, 0.18, 0.6), (5.2, 0.1, 0.35)]
    n = int(dur * RATE)
    out = [0.0] * n
    for i in range(n):
        t = i / RATE
        s = 0.0
        for ratio, amp, decay in partials:
            s += amp * math.exp(-t / decay) * math.sin(2 * math.pi * f * ratio * t + ratio)
        strike = math.exp(-t * 40.0) * (random.uniform(-1, 1) * 0.4)
        # A low hum underneath, swelling and fading (the "silence" after the bell is not quite silent).
        hum = 0.18 * math.sin(math.pi * min(1.0, t / dur)) * (math.sin(2 * math.pi * 55.0 * t) + 0.5 * math.sin(2 * math.pi * 82.4 * t))
        out[i] = math.tanh(1.4 * (s + strike + hum))
    # Second, quieter strike a beat later.
    d = int(1.6 * RATE)
    for i in range(n - d):
        out[i + d] += 0.45 * out[i]
    fade = int(0.4 * RATE)
    for i in range(fade):
        out[n - 1 - i] *= i / fade
    return out


def drone(dur=3.2):
    n = int(dur * RATE)
    out = [0.0] * n
    lp = 0.0
    voices = [55.0, 55.4, 82.6, 110.3, 109.6]
    phases = [random.random() for _ in voices]
    for i in range(n):
        t = i / RATE
        x = t / dur
        rise = 1.0 + 0.06 * x * x                     # pitch creeps up
        s = 0.0
        for k, f in enumerate(voices):
            phases[k] += f * rise / RATE
            s += 1.0 - 2.0 * (phases[k] % 1.0)
        s /= len(voices)
        cutoff = 0.02 + 0.25 * x ** 2                  # filter opens as it swells
        lp += cutoff * (s - lp)
        env = (x ** 1.6) * (1.0 if x < 0.93 else max(0.0, 1.0 - (x - 0.93) / 0.07))
        out[i] = lp * env * 2.2
    # Land on a hit: a low boom with a noise crack.
    hit = [0.0] * int(1.6 * RATE)
    for i in range(len(hit)):
        t = i / RATE
        f = 48.0 + 60.0 * math.exp(-t * 18.0)
        hit[i] = math.exp(-t * 3.2) * math.sin(2 * math.pi * f * t) + math.exp(-t * 30.0) * random.uniform(-1, 1) * 0.5
    start = int((dur - 0.12) * RATE)
    out += [0.0] * (start + len(hit) - len(out))
    for i, v in enumerate(hit):
        out[start + i] += v * 1.2
    return [math.tanh(1.3 * v) for v in out]


def main(out_dir):
    random.seed(9)
    os.makedirs(out_dir, exist_ok=True)
    write(os.path.join(out_dir, "ZS_RoundEnd.wav"), toll())
    write(os.path.join(out_dir, "ZS_RoundStart.wav"), drone())
    print("ok")


if __name__ == "__main__":
    main(sys.argv[1])
