"""The armed pickup's engine, made from nothing (no recordings, no credits): a four-cylinder diesel's firing beats with their
clatter, the exhaust's low note, gearbox whine and tyres on gravel. A 6-second loop at a steady working speed; the game
raises and lowers its pitch with the truck's speed.
  <python with numpy, scipy> Tools/Audio/gen_truck_engine.py  ->  SourceArt/Generated/Expedition/ZS_TruckEngine.wav"""
import os, wave
import numpy as np
from scipy.signal import butter, sosfilt
RATE, SEC = 44100, 6.0; N = int(RATE * SEC); rng = np.random.default_rng(5); t = np.arange(N) / RATE
def band(x, lo, hi, order=2):
    f = [v for v in (lo, hi) if v]; s = butter(order, f if len(f) == 2 else f[0], "bandpass" if len(f) == 2 else ("highpass" if lo else "lowpass"), fs=RATE, output="sos"); y = sosfilt(s, np.r_[x, x, x]); return y[N:2 * N]      # (round the loop, so its ends meet)
beats = 6 * 58; at = (np.arange(beats) + rng.normal(0, 0.012, beats)) * N / beats; cyl = np.array([1.0, 0.86, 0.95, 0.8]); hit = np.zeros(N); tick = np.zeros(N)
for k, a in enumerate(at):
    i = int(a) % N; hit[i] += cyl[k % 4] * rng.normal(1, 0.06); tick[(i + int(rng.normal(60, 8))) % N] += cyl[(k + 1) % 4] * rng.normal(1, 0.12)
def ring(x, f, decay, L=0.12):
    m = int(L * RATE); u = np.arange(m) / RATE; h = np.sin(2 * np.pi * f * u) * np.exp(-u * decay); return np.fft.irfft(np.fft.rfft(x) * np.fft.rfft(np.r_[h, np.zeros(N - m)]), N)
def burst(x, lo, hi, decay):
    m = int(0.03 * RATE); u = np.arange(m) / RATE; h = rng.normal(0, 1, m) * np.exp(-u * decay); y = np.fft.irfft(np.fft.rfft(x) * np.fft.rfft(np.r_[h, np.zeros(N - m)]), N); return band(y, lo, hi)
n = lambda x: x / np.abs(x).std()
body = n(ring(hit, 62, 26) + 0.7 * ring(hit, 118, 40) + 0.35 * ring(hit, 235, 70)); clat = n(burst(tick, 1400, 5200, 260)); mech = n(burst(hit, 500, 1600, 150))
road = n(band(rng.normal(0, 1, N), 180, 2400, 1)) * (1 + 0.35 * np.sin(2 * np.pi * 5 / SEC * t) * np.sin(2 * np.pi * 13 / SEC * t)); whine = np.sin(2 * np.pi * round(640 * SEC) / SEC * t + 0.6 * np.sin(2 * np.pi * round(29 * SEC) / SEC * t))
x = body + 0.22 * clat + 0.35 * mech + 0.3 * road + 0.05 * whine; x = np.tanh(x / x.std() * 0.55); x = x / np.abs(x).max() * 0.8
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../SourceArt/Generated/Expedition"); os.makedirs(out, exist_ok=True)
w = wave.open(os.path.join(out, "ZS_TruckEngine.wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes((x * 32767).astype("<i2").tobytes()); w.close(); print("engine rms", x.std(), "seam", abs(x[0] - x[-1]))
