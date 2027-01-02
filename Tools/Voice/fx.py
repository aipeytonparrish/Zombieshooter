# The recorded world sounds (SourceArt/ThirdParty/Voice/fxread/*.mp3) -> SourceArt/ThirdParty/Voice/fx, under the names the game already asks for, each
# as loud as the one made in code that it stands in for. Loops are closed by a cross-fade; steps, horns and gear are cut apart at their starts.
import glob, os, subprocess, wave
import numpy as np
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")); IN = os.path.join(ROOT, "SourceArt/ThirdParty/Voice/fxread"); OUT = os.path.join(ROOT, "SourceArt/ThirdParty/Voice/fx"); OLD = os.path.join(ROOT, "SourceArt/Generated")
os.makedirs(OUT, exist_ok=True); SR = 48000
def dec(f, ch=1): return np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", f, "-ar", str(SR), "-ac", str(ch), "-f", "f32le", "-"], stdout=subprocess.PIPE).stdout, np.float32).copy()
def loud(x): e = np.sqrt(np.convolve(x * x, np.ones(2400) / 2400, "same")); return float(np.percentile(e, 90))
def save(name, x, like=None, level=None):
    old = glob.glob(os.path.join(OLD, "**", (like or name) + ".wav"), recursive=True); want = loud(dec(old[0])) if old else level or 0.12
    x = x * (want / max(loud(x), 1e-4)); top = np.abs(x).max()
    if top > 0.9:      # (squeeze the peaks by their own envelope until it fits, at most to half their height in decibels)
        n = 480; e = np.pad(np.abs(x), (0, -len(x) % n)).reshape(-1, n).max(1); e = np.maximum(np.maximum(e, np.roll(e, 1)), np.roll(e, -1)); e = np.maximum(np.interp(np.arange(len(x)), (np.arange(len(e)) + 0.5) * n, e), want)
        for a in np.linspace(0.05, 0.6, 12):
            y = x / e ** a; y *= want / loud(y)
            if np.abs(y).max() <= 0.9: break
        x = y * min(1, 0.9 / np.abs(y).max())
    w = wave.open(os.path.join(OUT, name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype("<i2").tobytes()); w.close()
    print(f"{name}: {len(x) / SR:.2f} s, level {loud(x):.3f} (made one {want:.3f}), peak {np.abs(x).max():.2f}")
def loop(src, name):
    x = dec(os.path.join(IN, src + ".mp3")); n = int(0.35 * SR); x = x[int(0.06 * SR):len(x) - int(0.06 * SR)]; k = np.linspace(0, np.pi / 2, n); y = x[n:].copy(); y[-n:] = y[-n:] * np.cos(k) + x[:n] * np.sin(k); save(name, y)
def cut(src, most, tail, least=0.22):
    x = dec(os.path.join(IN, src + ".mp3")); h = 240; e = np.sqrt(np.convolve(x * x, np.ones(480) / 480, "same"))[::h]; top = np.percentile(e, 99); out = []; i = 0
    while i < len(e):
        if e[i] > 0.28 * top and (i < 4 or e[i - 4] < 0.6 * e[i:i + 6].max()):
            a = max(0, i * h - 480); nxt = next((j for j in range(i + int(least * SR / h), len(e)) if e[j] > 0.28 * top), len(e)); b = min(len(x), a + int(tail * SR), nxt * h - 480); p = x[a:b].copy()
            if len(p) > 0.1 * SR: f = min(len(p) // 2, int(0.06 * SR)); p[:96] *= np.linspace(0, 1, 96); p[-f:] *= np.linspace(1, 0, f); out.append((float(np.sqrt((p ** 2).mean())), a, p))
            i = max(nxt, i + 1)
        else: i += 1
    mid = np.median([o[0] for o in out]); best = sorted(sorted(out, key=lambda o: abs(np.log(o[0] / mid)))[:most], key=lambda o: o[1]); print(f"  {src}: {len(out)} found at {[round(o[1] / SR, 2) for o in out]}"); return [o[2] for o in best]
for s, n in (("far", "ZS_CityFarLoop"), ("murmur", "ZS_CityMurmurLoop"), ("panic", "ZS_CityPanicLoop"), ("car", "ZS_CityCarEngine"), ("helo", "ZS_Helicopter"), ("truck", "ZS_TruckEngine")): loop(s, n)
for s, m in (("dirt", 4), ("concrete", 4), ("wood", 3), ("metal", 4)):
    for i, p in enumerate(cut(s, m, 0.5, 0.45)): save(f"fs_{s}_{i + 1}", p)
for i, p in enumerate(cut("horns", 3, 1.3, 0.5)): save(f"ZS_CityHorn_{i}", p)
for i, p in enumerate(cut("gear", 4, 0.9, 0.5)): save(f"gear_{i + 1}", p, level=0.05)
x = dec(os.path.join(IN, "levelup.mp3")); x[-4800:] *= np.linspace(1, 0, 4800); save("ZS_LevelUp", x, level=0.14)
# ---- Round 9: the lake and the hospital ---
def part(src, name, a, b, level):
    x = dec(os.path.join(IN, src + ".mp3"))[int(a * SR):int(b * SR)].copy(); x[:480] *= np.linspace(0, 1, 480); x[-9600:] *= np.linspace(1, 0, 9600); save(name, x, level=level)
def ring(src, name, level, a=0.06, b=None):
    x = dec(os.path.join(IN, src + ".mp3")); n = int(0.35 * SR); x = x[int(a * SR):int(b * SR) if b else len(x) - int(0.06 * SR)]; k = np.linspace(0, np.pi / 2, n); y = x[n:].copy(); y[-n:] = y[-n:] * np.cos(k) + x[:n] * np.sin(k); save(name, y, level=level)
ring("night_1", "ZS_LakeNightLoop", 0.05); ring("water_0", "ZS_LakeWaterLoop", 0.07); ring("siren_1", "ZS_SirenLoop", 0.16, 0.5, 9.2); ring("ward", "ZS_HospWardLoop", 0.05, 0.06, 13.3); ring("generator", "ZS_GeneratorLoop", 0.10)
ring("wells", "ZS_HospFarLoop", 0.07, 6.4, 15.5); part("wells", "ZS_FarThump", 2.5, 6.2, 0.12)
for i, p in enumerate(cut("bulb_2", 3, 1.6, 0.9)): save(f"ZS_BulbBreak_{i}", p, level=0.16)
for i, p in enumerate(cut("snip_1", 2, 0.35, 0.5)): save(f"ZS_WireSnip_{i}", p, level=0.14)
t = np.arange(int(0.11 * SR)) / SR; save("ZS_DeviceBeep", (np.sin(2 * np.pi * 2350 * t) + 0.3 * np.sin(2 * np.pi * 4700 * t)) * np.minimum(1, np.minimum(t / 0.004, (0.11 - t) / 0.03)), level=0.10)
t = np.arange(int(0.55 * SR)) / SR; save("ZS_DeviceWrong", (np.sign(np.sin(2 * np.pi * 210 * t)) * 0.5 + np.sin(2 * np.pi * 317 * t)) * np.minimum(1, np.minimum(t / 0.004, (0.55 - t) / 0.08)), level=0.12)
t = np.arange(int(1.2 * SR)) / SR; save("ZS_DeviceSafe", sum(np.sin(2 * np.pi * f * np.maximum(t - d, 0)) * np.exp(-np.maximum(t - d, 0) * 5) * (t > d) for f, d in ((880, 0.0), (1175, 0.16), (1480, 0.32))) * np.minimum(1, (1.2 - t) / 0.1), level=0.08)
# ---- The way in over the lake ---
for i, p in enumerate(cut("splash", 3, 2.4, 1.2)): save(f"ZS_Splash_{i}", p, level=0.16)
ring("wade", "ZS_WadeLoop", 0.06)
