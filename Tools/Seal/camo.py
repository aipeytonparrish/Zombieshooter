"""Draws the camouflage cloths the operator's kit can be printed with, each a seamless tile of 60 x 60 cm, from the colours
in Docs/SealAfghanistan.md. Our own drawing of each kind of pattern (desert pixels, woodland pixels, blended, old blots).

  python Tools/Seal/camo.py [name ...]      -> Saved/Blender/Seal/camo/T_ZS_Camo_<Name>.png (1024) and sheet.png
"""
import os, sys
import numpy as np
from PIL import Image
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Saved", "Blender", "Seal", "camo")
os.makedirs(OUT, exist_ok=True)
N = 1024


def noise(h, w, fx, fy, seed, octaves=4, gain=0.5):
    """Smooth noise that wraps round, about fx by fy blobs across the tile, spread evenly over 0..1."""
    r = np.random.default_rng(seed); y, x = np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w
    f = np.zeros((h, w)); X, Y = np.meshgrid(x, y)
    for o in range(octaves):
        k = np.hypot(X / (fx * 2 ** o), Y / (fy * 2 ** o)); f = f + gain ** o * np.exp(-((k - 1) / 0.45) ** 2) / (fx * fy * 4 ** o) ** 0.5
    z = np.fft.ifft2(np.fft.fft2(r.standard_normal((h, w))) * f).real
    a = z.ravel().argsort().argsort().reshape(h, w) / (h * w - 1.0)      # (its rank: "over 0.7" is then 30 per cent of the cloth)
    return a


def rgb(*c): return np.array(c, np.float64)


def pixels(cols, rows, base, layers, seed):
    """Little upright blocks: each layer (colour, share, blobs across, blobs down, raggedness)."""
    a = np.tile(base, (rows, cols, 1)); r = np.random.default_rng(seed)
    for i, (c, share, fx, fy, rag) in enumerate(layers):
        n = noise(rows, cols, fx, fy, seed + 10 + i, 3, 0.6) + rag * (r.random((rows, cols)) - 0.5); a[n > np.quantile(n, 1 - share)] = c
    return np.asarray(Image.fromarray(a.astype(np.uint8)).resize((N, N), Image.NEAREST), np.float64)


def blots(base, layers, seed, edge=0.004):
    a = np.tile(base, (N, N, 1))
    for i, (c, share, fx, fy, soft, o) in enumerate(layers):
        n = noise(N, N, fx, fy, seed + 10 + i, o, 0.45); t = 1 - share; m = np.clip((n - t) / max(soft, edge) + 0.5, 0, 1)[..., None]
        a = a * (1 - m) + (c if c.ndim == 3 else c[None, None]) * m
    return a


def weave(a, seed, k=0.05):
    r = np.random.default_rng(seed); y, x = np.mgrid[0:N, 0:N]; w = 0.5 * np.sin(x * np.pi / 2) + 0.5 * np.sin(y * np.pi / 2)
    return np.clip(a * (1 + k * 0.35 * w[..., None] + k * 0.5 * r.standard_normal((N, N, 1)) * 0.5), 0, 255)


def aor1():
    return pixels(256, 176, rgb(190, 168, 132), [(rgb(168, 140, 105), .46, 5, 3.0, .30), (rgb(206, 192, 162), .13, 12, 6, .5), (rgb(140, 112, 86), .20, 9, 4.0, .34), (rgb(112, 86, 64), .045, 14, 6, .5)], 11)


def aor2():
    return pixels(256, 176, rgb(132, 132, 92), [(rgb(108, 112, 74), .50, 5, 3.0, .30), (rgb(72, 84, 58), .32, 8, 4.0, .32), (rgb(96, 76, 54), .17, 9, 4.5, .36), (rgb(36, 38, 30), .055, 14, 6, .4), (rgb(160, 152, 112), .05, 14, 7, .5)], 23)


def multicam():
    g = noise(N, N, 2.0, 3.0, 5, 2)[..., None]; ground = rgb(150, 120, 96) * (1 - g) + rgb(136, 130, 92) * g
    a = ground
    def lay(a, c, share, fx, fy, soft, seed, o=3, c2=None):
        n = noise(N, N, fx, fy, seed, o, 0.42); m = np.clip((n - (1 - share)) / soft + 0.5, 0, 1)[..., None]; k = noise(N, N, 3, 3, seed + 99, 1)[..., None]
        c = c if c2 is None else c * (1 - k) + c2 * k; return a * (1 - m) + c * m
    a = lay(a, rgb(133, 117, 92), .40, 3, 4.5, .20, 31); a = lay(a, rgb(90, 97, 63), .30, 2.6, 4.2, .10, 32, 3, rgb(140, 125, 80)); a = lay(a, rgb(111, 87, 63), .20, 2.8, 5.5, .05, 33)
    a = lay(a, rgb(184, 168, 139), .11, 4, 10, .02, 34); a = lay(a, rgb(72, 53, 47), .085, 4, 11, .010, 35); a = lay(a, rgb(196, 182, 152), .03, 7, 17, .01, 36)
    return a


def dcu(): return blots(rgb(190, 170, 132), [(rgb(148, 142, 110), .36, 2.2, 5.0, .006, 2), (rgb(128, 98, 70), .13, 2.4, 8.0, .006, 2)], 41)
def m81(): return blots(rgb(160, 142, 104), [(rgb(80, 92, 62), .62, 3.2, 4.2, .005, 3), (rgb(110, 82, 56), .33, 3.2, 4.4, .005, 3), (rgb(34, 33, 34), .17, 4.2, 6.5, .005, 3)], 57)


def plaid(base, a, b, c):
    y, x = np.mgrid[0:N, 0:N]; p = N / 8.0
    def band(t, w, at): u = ((t / p) % 1.0); return ((u - at) % 1.0 < w).astype(float)
    r = np.tile(base, (N, N, 1)); tw = ((x + y) % 4 < 2).astype(float)
    for t in (x, y):
        for col, w, at, k in ((a, .36, .05, .55), (b, .10, .55, .6), (c, .04, .78, .8)):
            m = (band(t, w, at) * k * (0.65 + 0.35 * tw))[..., None]; r = r * (1 - m) + col * m
    return r


MAKE = {"AOR1": aor1, "AOR2": aor2, "MultiCam": multicam, "DCU": dcu, "M81": m81,
        "PlaidRed": lambda: plaid(rgb(120, 34, 30), rgb(34, 30, 32), rgb(170, 150, 120), rgb(20, 20, 22)), "PlaidGreen": lambda: plaid(rgb(84, 92, 66), rgb(40, 46, 40), rgb(160, 150, 120), rgb(90, 60, 40))}
if __name__ == "__main__":
    want = sys.argv[1:] or list(MAKE); row = []
    for i, n in enumerate(want):
        im = Image.fromarray(weave(MAKE[n](), 70 + i).astype(np.uint8)); im.save(os.path.join(OUT, "T_ZS_Camo_%s.png" % n)); row.append(im.resize((480, 480), Image.LANCZOS)); print(n, flush=True)
    s = Image.new("RGB", (480 * len(row), 480)); [s.paste(im, (480 * i, 0)) for i, im in enumerate(row)]; s.save(os.path.join(OUT, "sheet.png"))
