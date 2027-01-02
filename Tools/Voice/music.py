# The menu's music (SourceArt/ThirdParty/Voice/fxread/menu_music.mp3) -> fx/ZS_MenuMusicLoop.wav: stereo, its silent ends cut off, closed into a
# loop by a six second cross-fade, and quiet enough to lie under the wind and the clicks.
import os, subprocess, wave
import numpy as np
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")); IN = os.path.join(ROOT, "SourceArt/ThirdParty/Voice/fxread/menu_music.mp3"); OUT = os.path.join(ROOT, "SourceArt/ThirdParty/Voice/fx/ZS_MenuMusicLoop.wav"); SR = 48000
x = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", IN, "-ar", str(SR), "-ac", "2", "-f", "f32le", "-"], stdout=subprocess.PIPE).stdout, np.float32).reshape(-1, 2).copy()
n = SR // 4; e = np.sqrt((x[:len(x) // n * n].mean(1).reshape(-1, n) ** 2).mean(1)); on = np.where(e > 0.15 * np.median(e))[0]; x = x[on[0] * n:(on[-1] + 1) * n]
f = 6 * SR; k = np.linspace(0, np.pi / 2, f)[:, None]; y = x[f:].copy(); y[-f:] = y[-f:] * np.cos(k) + x[:f] * np.sin(k)
m = np.sqrt((y.mean(1)[:len(y) // n * n].reshape(-1, n) ** 2).mean(1)); y *= 0.085 / np.percentile(m, 90); top = np.abs(y).max(); y *= min(1, 0.9 / top)
w = wave.open(OUT, "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((y * 32767).astype("<i2").tobytes()); w.close()
d = 20 * np.log10(np.sqrt((y.mean(1)[:len(y) // (5 * SR) * 5 * SR].reshape(-1, 5 * SR) ** 2).mean(1)) + 1e-6); print(f"{len(y) / SR:.1f} s; every five seconds, dB:", " ".join(f"{v:.0f}" for v in d), f"; peak {np.abs(y).max():.2f}; the seam jumps by {np.abs(y[0] - y[-1]).max():.4f}")
