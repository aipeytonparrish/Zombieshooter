"""The sounds of a city's street, made from nothing (no recordings, no credits, no words in any tongue): a crowd's murmur, the same
crowd running and crying out, traffic streets away, a small petrol engine, and horns. The four loops run round without a seam.
  <python with numpy, scipy> Tools/Audio/gen_city.py  ->  SourceArt/Generated/Expedition/ZS_City*.wav
  then ZS_ONLY=ZS_City with Tools/Import/import_expedition_audio.py (whatever has Loop or Engine in its name loops)"""
import os, wave
import numpy as np
RATE = 44100; rng = np.random.default_rng(11); OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../SourceArt/Generated/Expedition"); os.makedirs(OUT, exist_ok=True)
VOWELS = np.array([[730, 1150, 2500], [570, 900, 2450], [320, 2250, 2950], [520, 1800, 2500], [340, 900, 2300], [640, 1600, 2450]], float)

def shape(x, gain):
    """A filter given as a gain over frequency, round the loop."""
    f = np.fft.rfftfreq(len(x), 1 / RATE); return np.fft.irfft(np.fft.rfft(x) * gain(f), len(x))
def band(lo, hi, n=2): return lambda f: 1 / np.sqrt(1 + (lo / np.maximum(f, 1)) ** (2 * n)) / np.sqrt(1 + (f / hi) ** (2 * n))
def room(x, sec, wet, lo=250, hi=3200):
    """The street's answer: a tail of noise that dies away."""
    m = int(sec * 3 * RATE) % len(x) or len(x); h = np.zeros(len(x)); h[:m] = rng.normal(0, 1, m) * np.exp(-np.arange(m) / (sec * RATE / 2.3)); h = shape(h, band(lo, hi, 1)); h /= np.sqrt((h ** 2).sum())
    return x * (1 - wet) + wet * np.fft.irfft(np.fft.rfft(x) * np.fft.rfft(h), len(x))
def save(name, x, peak=0.8):
    x = x / np.abs(x).max() * peak; w = wave.open(os.path.join(OUT, name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes((x * 32767).astype("<i2").tobytes()); w.close()
    print("%-20s %.1f s  rms %.3f  seam %.4f" % (name, len(x) / RATE, x.std(), abs(x[0] - x[-1])))
def syllable(f0, f1, sec, vowel, size, breath, pressed):
    n = int(sec * RATE); t = np.arange(n) / n; pitch = (f0 + (f1 - f0) * t) * (1 + 0.012 * np.sin(2 * np.pi * 5.5 * t * sec + rng.uniform(0, 6))); ph = np.cumsum(pitch) / RATE
    src = sum(np.sin(2 * np.pi * k * ph) / k ** (1.0 if pressed else 1.5) for k in range(1, int(min(40, 5200 / max(f0, f1))) + 1)) + breath * rng.normal(0, 1, n)
    F = VOWELS[vowel] * size; BW = np.array([90, 120, 190]) * (1.5 if pressed else 1)
    g = lambda f: sum(a / np.sqrt(1 + ((f - c) / b) ** 2) for a, c, b in zip((1, 0.55, 0.28), F, BW)) + 0.02
    env = np.minimum(1, t / 0.16) * np.minimum(1, (1 - t) / 0.3); y = shape(src, g) * env
    c = int(rng.uniform(0.015, 0.05) * RATE)      # (the consonant before it)
    if c < n: y[:c] += shape(rng.normal(0, 1, c), band(1800, 6500)) * np.hanning(c) * y.std() * rng.uniform(0.2, 1.1)
    return y
def crowd(sec, voices, cry):
    N = int(sec * RATE); x = np.zeros(N)
    for v in range(voices):
        woman = v % 3 == 0; base = rng.uniform(175, 235) if woman else rng.uniform(95, 140); size = 1.16 if woman else rng.uniform(0.95, 1.05); near = rng.uniform(0.15, 1) ** 1.6; at = rng.uniform(0, sec); end = at + sec
        y = np.zeros(N)
        while at < end - 0.3:
            # A phrase: some syllables falling in pitch, then a breath (crying out: fewer, longer, higher).
            k = rng.integers(1, 4) if cry else rng.integers(4, 12); top = base * (rng.uniform(1.9, 2.9) if cry else rng.uniform(1.1, 1.45))
            for i in range(k):
                d = rng.uniform(0.22, 0.6) if cry else rng.uniform(0.09, 0.22)
                if at + d > end: break
                a = top * (1 - 0.3 * i / k) * rng.uniform(0.93, 1.07); s = syllable(a, a * rng.uniform(0.8, 1.06), d, rng.integers(0, 6), size, 0.25 if cry else 0.12, cry)
                j = (int(at * RATE) + np.arange(len(s))) % N; y[j] += s / (s.std() + 1e-9) * rng.uniform(0.6, 1); at += d * rng.uniform(0.85, 1.05)
            at += rng.uniform(0.15, 0.9) if cry else rng.uniform(0.4, 2.6)
        x += near * y
    return x
def steps(sec, count, lo, hi):
    N = int(sec * RATE); hit = np.zeros(N); hit[rng.integers(0, N, count)] = rng.uniform(0.2, 1, count); m = int(0.05 * RATE); h = np.zeros(N); h[:m] = rng.normal(0, 1, m) * np.exp(-np.arange(m) / (0.011 * RATE)); return shape(np.fft.irfft(np.fft.rfft(hit) * np.fft.rfft(h), N), band(lo, hi))
n = lambda x: x / x.std()

sec = 16.0; N = int(sec * RATE); t = np.arange(N) / RATE
save("ZS_CityMurmurLoop", np.tanh(0.4 * (n(room(shape(crowd(sec, 26, False), band(140, 3600, 1)), 0.5, 0.55)) + 0.16 * n(steps(sec, 620, 250, 2600)) + 0.05 * n(rng.normal(0, 1, N)))))
save("ZS_CityPanicLoop", np.tanh(0.45 * (n(room(shape(crowd(sec, 15, True), band(260, 4600, 1)), 0.7, 0.5)) + 0.5 * n(steps(sec, 2600, 300, 3800)))))
# Traffic streets away: a low wash that swells and falls with the lights, now and then one that stands out of it.
wash = shape(rng.normal(0, 1, N), lambda f: band(45, 300)(f) * (1 + 1.5 * np.exp(-((f - 95) / 45) ** 2))); wash = n(wash) * (1 + 0.28 * np.sin(2 * np.pi * t / sec) + 0.14 * np.sin(2 * np.pi * 3 * t / sec + 1))
for k in range(5):
    at = rng.uniform(0, sec); u = (t - at + sec / 2) % sec - sec / 2; f = rng.uniform(70, 130); wash += 0.55 * np.exp(-(u / 1.5) ** 2) * n(shape(rng.normal(0, 1, N), band(f, f * 4)))
save("ZS_CityFarLoop", np.tanh(0.35 * wash))
# A small petrol engine, four cylinders, worn: 30 firings a second at idle's pitch (the game raises it), its exhaust, its fan and its tyres.
sec = 5.0; N = int(sec * RATE); t = np.arange(N) / RATE; hit = np.zeros(N); beats = int(sec * 52); cyl = (1, 0.9, 0.97, 0.84)
for k in range(beats): hit[int((k + rng.normal(0, 0.008)) * N / beats) % N] += cyl[k % 4] * rng.normal(1, 0.05)
def ring(f, d): m = int(0.1 * RATE); u = np.arange(m) / RATE; h = np.zeros(N); h[:m] = np.sin(2 * np.pi * f * u) * np.exp(-u * d); return n(np.fft.irfft(np.fft.rfft(hit) * np.fft.rfft(h), N))
fan = n(shape(rng.normal(0, 1, N), band(500, 2400, 1))); tyre = n(shape(rng.normal(0, 1, N), band(300, 1300, 1)))
save("ZS_CityCarEngine", np.tanh(0.5 * n(ring(88, 34) + 0.6 * ring(176, 55) + 0.3 * ring(410, 95) + 0.2 * fan + 0.34 * tyre)))
# Horns: two reeds a third apart, pressed for as long as he is cross.
for i, (a, b, press) in enumerate((( 415, 510, (0.16, 0.1, 0.34)), (345, 430, (0.55,)), (480, 400, (0.12, 0.09, 0.12, 0.09, 0.2)))):
    L = int((sum(press) + 0.9) * RATE); gate = np.zeros(L); at = 0
    for k, p in enumerate(press): m = int(p * RATE); gate[at:at + m] = 1 if k % 2 == 0 else gate[at:at + m]; at += m
    gate = np.convolve(gate, np.hanning(260) / np.hanning(260).sum(), "same"); u = np.arange(L) / RATE
    x = sum(np.tanh(2.4 * np.sin(2 * np.pi * f * u + 0.25 * np.sin(2 * np.pi * 2 * f * u))) for f in (a, b)) * gate; x = shape(np.r_[x, np.zeros(L)], band(330, 3400, 1)); save("ZS_CityHorn_%d" % i, room(x, 0.35, 0.3)[:L] * np.minimum(1, (L - np.arange(L)) / 4000) * np.minimum(1, np.arange(L) / 120), 0.7)
