"""Measures a recording of the game's own output (ZSRaid rec / recstop): loudness by half-second, peaks, clipping, how it splits by pitch.
    python -I Tools/Test/sound.py <wav> [picture.png]"""
import sys, wave
import numpy as np
w = wave.open(sys.argv[1]); sr, ch = w.getframerate(), w.getnchannels()
x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, ch).astype(np.float32) / 32768; m = x.mean(1)
db = lambda v: 20 * np.log10(np.maximum(v, 1e-6))
n = sr // 2; r = db(np.array([np.sqrt((x[i:i + n] ** 2).mean()) for i in range(0, len(x) - n, n)]))
print("%.0f s, %d Hz; peak %.1f dB, samples at full scale %d (longest run %d)" % (len(x) / sr, sr, db(np.abs(x).max()), (np.abs(x) > 0.999).sum(),
      max((len(s) for s in "".join("1" if v else "0" for v in (np.abs(x).max(1) > 0.999)).split("0")), default=0)))
print("half-seconds: quietest %.0f, 10%% %.0f, middle %.0f, 90%% %.0f, loudest %.0f dB" % (r.min(), *np.percentile(r, [10, 50, 90]), r.max()))
F = np.abs(np.fft.rfft(m[:len(m) // 4096 * 4096].reshape(-1, 4096) * np.hanning(4096), axis=1)) ** 2; f = np.fft.rfftfreq(4096, 1 / sr)
loud = F.sum(1) > np.percentile(F.sum(1), 90); quiet = F.sum(1) < np.percentile(F.sum(1), 30)
for name, k in (("loud", loud), ("quiet", quiet)):
    b = [F[k][:, (f >= a) & (f < z)].sum() for a, z in ((20, 80), (80, 250), (250, 1000), (1000, 4000), (4000, 16000))]; print(name, "share by band 20-80/250/1k/4k/16k Hz:", " ".join("%.0f%%" % (100 * v / sum(b)) for v in b))
c = np.corrcoef(x[:, 0], x[:, 1])[0, 1] if ch > 1 else 1; print("left/right alike: %.2f" % c)
print("by half-second:", " ".join("%.0f" % v for v in r))
