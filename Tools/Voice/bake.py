# The cut pieces (SourceArt/ThirdParty/Voice/cut) -> what the importer takes: each as it was spoken, and a second time as it comes over the radio for
# everybody on the net; and the list the game finds them by, Content/ZS/Seal/voices.json. Checks every file's level and length.
#   python Tools/Voice/bake.py      then  sh Tools/Voice/import.sh
import glob, json, os, re, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")); CUT = os.path.join(ROOT, "SourceArt/ThirdParty/Voice/cut"); OUT = os.path.join(ROOT, "SourceArt/ThirdParty/Voice/game")
os.makedirs(OUT, exist_ok=True)
NET = re.compile(r"^(mako|brick|doc|anchor|longbow|longbowtwo)(_[b-z]|_roof)?$")
RADIO = "highpass=f=420:p=2,lowpass=f=2900:p=2,equalizer=f=1700:t=q:w=1.1:g=5,acompressor=threshold=0.08:ratio=7:attack=3:release=70:makeup=3,volume=2.2,asoftclip=type=tanh:threshold=0.75,highpass=f=350,lowpass=f=3300"
def read(p):
    w = wave.open(p, "rb"); x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(np.float32) / 32768; w.close(); return x
def write(p, x):
    w = wave.open(p, "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(48000); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()); w.close()
def one(l):
    src = os.path.join(CUT, l["file"] + ".wav"); x = read(src); write(os.path.join(OUT, l["file"] + ".wav"), x); m = NET.match(l["who"]); bad = []
    rms = float(np.sqrt((x[np.abs(x) > 0.02] ** 2).mean())) if (np.abs(x) > 0.02).any() else 0
    if np.abs(x).max() > 0.985 or not 0.06 < rms < 0.35: bad.append(f"{l['file']}: peak {np.abs(x).max():.2f}, level {rms:.3f}")
    if m:
        y = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", src, "-af", RADIO, "-ar", "48000", "-ac", "1", "-f", "f32le", "-"], stdout=subprocess.PIPE).stdout, np.float32).copy()
        y *= 0.15 / max(float(np.sqrt((y[np.abs(y) > 0.02] ** 2).mean())), 1e-3); y *= min(1, 0.89 / np.abs(y).max()); write(os.path.join(OUT, l["file"] + "_R.wav"), y)
    told = dict(who=re.sub(r"_([b-z]|roof)$", "", l["who"]) if m else l["who"], key=l["key"], file=l["file"], secs=l["secs"])
    if m: told["radio"] = 1
    return told, bad
lines = [l for p in sorted(glob.glob(os.path.join(CUT, "*.json"))) for l in json.load(open(p))]
with ThreadPoolExecutor(12) as pool: done = list(pool.map(one, lines))
json.dump([d for d, _ in done], open(os.path.join(ROOT, "Content/ZS/Seal/voices.json"), "w", newline="\n"), indent=0)
print(f"{len(done)} lines, {sum(d['secs'] for d, _ in done):.0f} s, {sum('radio' in d for d, _ in done)} also over the radio"); print("\n".join(b for _, bs in done for b in bs) or "every level in range, none clipped")
