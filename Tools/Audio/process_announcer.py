"""Turns the raw synthesized announcer lines into an arcade announcer: pitched down, saturated, compressed, with a
short arena slap-back. Pure standard library (wave + array), so it runs on the engine's bundled Python.
Usage: python -I process_announcer.py <rawDir> <outDir>"""
import array, math, os, sys, wave

def read(path):
    with wave.open(path, "rb") as w:
        rate = w.getframerate()
        data = array.array("h", w.readframes(w.getnframes()))
    return rate, [s / 32768.0 for s in data]

def write(path, rate, samples):
    out = array.array("h", [max(-32767, min(32767, int(s * 32767))) for s in samples])
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(out.tobytes())

def trim(x, thresh=0.01):
    a = next((i for i, s in enumerate(x) if abs(s) > thresh), 0)
    b = len(x) - next((i for i, s in enumerate(reversed(x)) if abs(s) > thresh), 0)
    return x[max(0, a - 400):min(len(x), b + 2000)]

def resample(x, factor):
    """factor < 1 = slower and deeper (plays the voice back at factor speed)."""
    n = int(len(x) / factor)
    out = []
    for i in range(n):
        p = i * factor
        j = int(p); f = p - j
        a = x[j] if j < len(x) else 0.0
        b = x[j + 1] if j + 1 < len(x) else 0.0
        out.append(a + (b - a) * f)
    return out

def process(x, rate):
    x = trim(x)
    x = resample(x, 0.86)                     # deeper, heavier
    peak = max(1e-6, max(abs(s) for s in x))
    x = [s / peak for s in x]
    x = [math.tanh(2.2 * s) / math.tanh(2.2) for s in x]   # saturation: a broadcast "edge"
    # Low shelf boost (one-pole low-pass mixed back in) for chest.
    lp, y = 0.0, []
    for s in x:
        lp += 0.08 * (s - lp)
        y.append(s + 0.9 * lp)
    # Two arena slap-backs.
    d1, d2 = int(rate * 0.075), int(rate * 0.16)
    out = y + [0.0] * (d2 + int(rate * 0.25))
    for i, s in enumerate(y):
        out[i + d1] += 0.28 * s
        out[i + d2] += 0.14 * s
    peak = max(1e-6, max(abs(s) for s in out))
    return [0.92 * s / peak for s in out]

def main(src, dst):
    os.makedirs(dst, exist_ok=True)
    for name in sorted(os.listdir(src)):
        if not name.lower().endswith(".wav"):
            continue
        rate, x = read(os.path.join(src, name))
        write(os.path.join(dst, "SW_Announcer_" + name), rate, process(x, rate))
        print("processed", name)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
