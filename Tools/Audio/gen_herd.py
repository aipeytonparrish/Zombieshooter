"""The village's animals, made from nothing (no recordings, no credits): beaten-iron goat bells (five little shakes of one),
goats' bleats (a throat's buzz through a goat's mouth, broken up nine times a second) and a dog's far bark.
  <python with numpy, scipy> Tools/Audio/gen_herd.py  ->  SourceArt/Generated/Expedition/ZS_HerdBell0-4, ZS_HerdBleat0-3, ZS_HerdBark0-1.wav"""
import os, wave
import numpy as np
from scipy.signal import butter, sosfilt, iirpeak, lfilter
RATE = 44100; rng = np.random.default_rng(11)
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../SourceArt/Generated/Expedition"); os.makedirs(OUT, exist_ok=True)
def low(x, f, o=2): return sosfilt(butter(o, f, fs=RATE, output="sos"), x)
def high(x, f, o=2): return sosfilt(butter(o, f, "highpass", fs=RATE, output="sos"), x)
def save(name, x, peak):
    f = int(0.004 * RATE); x = x.copy(); x[:f] *= np.linspace(0, 1, f); g = int(0.03 * RATE); x[-g:] *= np.linspace(1, 0, g); x = x / np.abs(x).max() * peak
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes((x * 32767).astype("<i2").tobytes())
    print("%s %.2f s rms %.3f" % (name, len(x) / RATE, x.std()))
# A folded iron bell: a handful of partials that do not agree with each other, each dying at its own rate; the clapper is a dull knock.
def bell(shakes, f0):
    N = int(RATE * (max(t for t, _ in shakes) + 0.9)); x = np.zeros(N); part = [(1.0, 1.0, 9), (1.47, 0.75, 11), (2.09, 0.6, 14), (2.56, 0.42, 17), (3.36, 0.32, 24), (4.61, 0.2, 34), (5.9, 0.1, 48)]
    for at, hard in shakes:
        i = int(at * RATE); u = np.arange(N - i) / RATE; y = np.zeros(N - i)
        for r, a, d in part: y += a * hard ** (0.6 + 0.35 * r) * rng.uniform(0.6, 1.1) * np.sin(2 * np.pi * f0 * r * u + rng.uniform(0, 6.28)) * np.exp(-u * d)
        k = low(rng.normal(0, 1, len(u)), 2400) * np.exp(-u * 260); x[i:] += y + 1.6 * hard * k
    return high(low(x, 6500), 350)
for n, f0 in enumerate((742, 815, 690, 905, 778)):
    t, shakes = 0.02, []
    for _ in range(int(rng.integers(2, 6))): shakes.append((t, float(rng.uniform(0.35, 1.0)))); t += float(rng.choice([0.13, 0.19, 0.31, 0.46]) * rng.uniform(0.85, 1.2))
    save("ZS_HerdBell%d" % n, bell(shakes, f0), 0.5)
# A throat: pulses at the pitch, through the mouth's resonances; the goat's tremor breaks the pitch and the loudness together.
def throat(sec, pitch, form, env, breath, rough):
    N = int(sec * RATE); u = np.arange(N) / RATE; f = pitch(u) * (1 + low(rng.normal(0, 1, N), 40) * rough); ph = np.cumsum(f) / RATE; saw = 1 - 2 * (ph % 1.0); src = np.diff(np.r_[0, np.where((ph % 1.0) < 0.55, np.sin(np.pi * (ph % 1.0) / 0.55) ** 2, 0)])
    src = src / src.std() + 0.12 * saw + breath * rng.normal(0, 1, N); y = np.zeros(N)
    for fr, q, a in form: b, c = iirpeak(fr, q, fs=RATE); z = lfilter(b, c, src); y += a * z / z.std()
    return y * env(u)
for n, (sec, p0) in enumerate(((0.85, 330), (1.1, 285), (0.6, 410), (0.95, 250))):
    rate = rng.uniform(8.0, 10.5); trem = lambda u, r=rate: 0.5 + 0.5 * np.sin(2 * np.pi * r * u - 1.2)
    env = lambda u, s=sec: np.clip(u / 0.05, 0, 1) * np.clip((s - u) / 0.22, 0, 1) * (0.32 + 0.68 * trem(u))
    pitch = lambda u, s=sec, p=p0: p * (1 + 0.10 * np.sin(np.pi * u / s) - 0.12 * (u / s) ** 2 + 0.05 * trem(u))
    y = throat(sec, pitch, [(640, 5, 1.0), (1150, 6, 0.8), (2350, 7, 0.45), (3500, 8, 0.2)], env, 0.10, 0.25); save("ZS_HerdBleat%d" % n, high(low(np.tanh(y / y.std() * 0.7), 6000), 220), 0.6)
for n, p0 in enumerate((210, 185)):
    N = int(1.5 * RATE); x = np.zeros(N)
    for at, g in (((0.02, 1.0), (0.42, 0.85)) if n == 0 else ((0.02, 0.9), (0.33, 1.0), (0.78, 0.8))):
        s = 0.19; b = throat(s, lambda u, p=p0: p * (1.0 + 1.1 * np.exp(-((u - 0.05) / 0.045) ** 2)), [(520, 3, 1.0), (980, 4, 0.8), (1900, 5, 0.35)], lambda u: np.clip(u / 0.012, 0, 1) * np.exp(-np.clip(u - 0.05, 0, 1) * 26), 0.35, 0.6)
        i = int(at * RATE); x[i:i + len(b)] += g * b
    save("ZS_HerdBark%d" % n, high(low(np.tanh(x / np.abs(x).max() * 1.6), 4200), 180), 0.7)
# A hen talking to herself: a few short soft clucks, the last a little longer and higher; and the squawk of one that is chased.
def cluck(p0, sec=0.075, up=0.25): return throat(sec, lambda u: p0 * (1 + up * np.sin(np.pi * np.clip(u / sec, 0, 1)) - 0.2 * u / sec), [(980, 4, 1.0), (1750, 5, 0.6), (3100, 6, 0.22)], lambda u: np.clip(u / 0.006, 0, 1) * np.exp(-u / (sec * 0.42)), 0.12, 0.15)
for n, p0 in enumerate((430, 395, 465)):
    x = np.zeros(int(2.0 * RATE)); t = 0.02
    for k in range(int(rng.integers(3, 6))): y = cluck(p0 * rng.uniform(0.93, 1.07)); i = int(t * RATE); x[i:i + len(y)] += y * rng.uniform(0.45, 1.0); t += rng.uniform(0.17, 0.34)
    y = cluck(p0 * 1.12, 0.2, 0.45); i = int(t * RATE); x[i:i + len(y)] += 0.9 * y; save("ZS_HerdHen%d" % n, high(low(np.tanh(x / np.abs(x).max() * 1.3), 6500), 300), 0.45)
for n, p0 in enumerate((620, 560)):
    x = np.zeros(int(1.5 * RATE)); t = 0.01
    for k in range(5): y = cluck(p0 * rng.uniform(0.9, 1.15), rng.uniform(0.1, 0.2), 0.6); i = int(t * RATE); x[i:i + len(y)] += y; t += rng.uniform(0.13, 0.22)
    save("ZS_HerdSquawk%d" % n, high(low(np.tanh(x / np.abs(x).max() * 2.0), 7000), 350), 0.6)
