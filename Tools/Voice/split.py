# Cut a long reading into its lines: N lines have N-1 longest silences between them; each piece trimmed, levelled and written as a 48 kHz wav.
#   python Tools/Voice/split.py SPEAKER PART reading.mp3 OUTDIR       prints every piece with its length against the length its words ask for
import sys, subprocess, re, json, os, wave
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lines as L
who, part, src, out = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
have = L.parts(who)[part][1]; R = 48000
x = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", src, "-ac", "1", "-ar", str(R), "-f", "f32le", "-"], stdout=subprocess.PIPE).stdout, np.float32).copy()
hop = 480; e = np.sqrt(np.convolve(x * x, np.ones(960) / 960, "same")[::hop]); loud = np.percentile(e, 95); on = e > max(loud * 0.035, 0.002)
runs = []; i = 0
while i < len(on):
    j = i
    while j < len(on) and on[j] == on[i]: j += 1
    runs.append([on[i], i, j]); i = j
if runs and not runs[0][0]: runs = runs[1:]
if runs and not runs[-1][0]: runs = runs[:-1]
gaps = sorted([r for r in runs if not r[0]], key=lambda r: r[1] - r[2])[:len(have) - 1]
shortest = min([(g[2] - g[1]) / 100 for g in gaps] or [9]); rest = [(r[2] - r[1]) / 100 for r in runs if not r[0] and r not in gaps]
cuts = [runs[0][1]] + sorted(c for g in gaps for c in (g[1], g[2])) + [runs[-1][2]]
pieces = [(cuts[k], cuts[k + 1]) for k in range(0, len(cuts), 2)]
print(f"{who} {part}: {len(pieces)} pieces for {len(have)} lines, {len(x) / R:.0f} s; shortest gap between lines {shortest:.2f} s, longest inside a line {max(rest or [0]):.2f} s")
os.makedirs(out, exist_ok=True); rate = np.median([(b - a) / 100 / max(len(h[2]), 4) for (a, b), h in zip(pieces, have)]); told = []
for n, ((a, b), (k, sub, said, take)) in enumerate(zip(pieces, have)):
    p = x[max(0, a * hop - 1900): b * hop + 4300].copy(); f = min(480, len(p) // 4); p[:f] *= np.linspace(0, 1, f); p[-f * 4:] *= np.linspace(1, 0, f * 4)
    v = p[np.abs(p) > 0.02]; rms = np.sqrt((v * v).mean()) if len(v) else 1e-3; g = min(0.16 / rms, 6); p = np.tanh(p * g * 1.05) / 1.05; p *= min(1, 0.89 / (np.abs(p).max() + 1e-9))
    name = f"VO_{who}_{part}_{n:02d}"; w = wave.open(os.path.join(out, name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((p * 32767).astype("<i2").tobytes()); w.close()
    s = (b - a) / 100; off = s / (rate * max(len(said), 4)); told.append(dict(who=who, key=k, sub=sub, said=said, file=name, secs=round(len(p) / R, 2)))
    if not 0.45 < off < 2.4 or "-v" in sys.argv: print(f"  {n:02d} {s:5.2f} s, {off:.1f} of what it should take: {said[:70]}")
json.dump(told, open(os.path.join(out, f"{who}_{part}.json"), "w"), indent=0)
