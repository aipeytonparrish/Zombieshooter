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


def sixcol():
    """The old six-colour desert: big soft fields with a scatter of black pebbles, each with its white side."""
    a = blots(rgb(201, 176, 138), [(rgb(170, 142, 106), .42, 1.8, 3.4, .006, 2), (rgb(214, 196, 166), .20, 2.6, 4.2, .006, 2), (rgb(126, 88, 60), .17, 2.4, 6.0, .006, 2)], 61)
    n = noise(N, N, 17, 21, 640, 2); r = noise(N, N, 3, 3, 641, 1) > .42; peb = (n > .955) & r
    a[np.roll(peb, (-7, -7), (0, 1)) | np.roll(peb, (-3, -3), (0, 1))] = rgb(224, 212, 190); a[peb] = rgb(48, 40, 36); return a


def stripes(base, layers, seed):
    """Torn brush strokes that run across the cloth, thick in the middle and frayed at the ends."""
    a = np.tile(base, (N, N, 1)); y, x = np.mgrid[0:N, 0:N]
    for i, (c, share, bands, long, rag) in enumerate(layers):
        warp = (noise(N, N, 3, 3, seed + i, 2) - .5) * 1.5 + (noise(N, N, 7, 5, seed + 20 + i, 3) - .5) * rag
        t = np.sin((y / N * bands + warp) * 2 * np.pi); g = noise(N, N, long, bands * 1.6, seed + 40 + i, 3, .5)
        v = t * .55 + (g - .5) * 1.7; a[v > np.quantile(v, 1 - share)] = c
    return a


def tiger(): return stripes(rgb(142, 138, 96), [(rgb(82, 98, 62), .50, 6, 2.2, .5), (rgb(112, 84, 54), .22, 5, 2.6, .5), (rgb(28, 30, 26), .30, 7, 2.4, .6)], 311)


def brush():
    """Broad diagonal strokes of green and red-brown on sand."""
    a = np.tile(rgb(180, 158, 116), (N, N, 1)); y, x = np.mgrid[0:N, 0:N]
    for i, (c, share, k, l, rag) in enumerate(((rgb(84, 102, 62), .42, 3, 1, .9), (rgb(122, 72, 46), .30, 4, -1, .9))):
        d = (x / N * l + y / N * k + (noise(N, N, 2, 2, 420 + i, 2) - .5) * 1.1); fray = noise(N, N, 5, 60, 430 + i, 2) - .5
        v = np.sin(d * 2 * np.pi) + (noise(N, N, 3, 3, 440 + i, 2) - .5) * 1.5 + fray * rag * .8; a[v > np.quantile(v, 1 - share)] = c
    return a


def fleck():
    """Thousands of small round spots in five colours that gather into bigger shapes."""
    r = np.random.default_rng(505); a = np.tile(rgb(116, 122, 84), (N, N, 1)); y, x = np.mgrid[-16:17, -16:17]
    for i, (c, share, count, lo, hi) in enumerate(((rgb(84, 98, 62), .46, 5200, 6, 13), (rgb(58, 74, 50), .34, 3600, 6, 12), (rgb(110, 74, 50), .27, 2800, 6, 11), (rgb(34, 36, 32), .16, 1900, 5, 10))):
        n = noise(N, N, 5, 5, 520 + i, 2); at = r.integers(0, N, (count * 4, 2)); at = at[n[at[:, 0], at[:, 1]] > 1 - share][:count]
        for (cy, cx) in at:
            q = r.uniform(lo, hi); m = x * x + y * y < q * q; a[(cy + y[m]) % N, (cx + x[m]) % N] = c
    return a


def ngrid():
    """The green night cloth: a dark green ground under a fine grid with ragged darker blots."""
    a = blots(rgb(92, 104, 74), [(rgb(62, 76, 54), .40, 3, 3, .005, 3)], 611); y, x = np.mgrid[0:N, 0:N]; g = ((x % 32) < 4) | ((y % 32) < 4)
    a[g] = a[g] * .52; d = noise(N, N, 12, 12, 633, 2) > .93; a[d] = rgb(40, 50, 38); return a


def recolour(ground, tones, seed):
    """The blended pattern again in other countries' colours: ground (two), then soft field, dark field, streak, light twig, dark twig."""
    g = noise(N, N, 2.0, 3.0, seed, 2)[..., None]; a = ground[0] * (1 - g) + ground[1] * g
    for i, (c, share, fx, fy, soft) in enumerate(zip(tones, (.40, .30, .20, .11, .085), (3, 2.6, 2.8, 4, 4), (4.5, 4.2, 5.5, 10, 11), (.20, .10, .05, .02, .01))):
        n = noise(N, N, fx, fy, seed + 31 + i, 3, .42); m = np.clip((n - (1 - share)) / soft + .5, 0, 1)[..., None]; a = a * (1 - m) + c * m
    return a


def mblack(): return recolour((rgb(52, 54, 56), rgb(66, 66, 64)), (rgb(44, 47, 50), rgb(28, 30, 32), rgb(78, 76, 72), rgb(100, 98, 94), rgb(14, 14, 16)), 700)
def alpine(): return recolour((rgb(214, 218, 220), rgb(200, 206, 210)), (rgb(186, 192, 196), rgb(150, 156, 158), rgb(226, 230, 232), rgb(236, 238, 240), rgb(104, 104, 102)), 740)
def marid(): return recolour((rgb(196, 170, 132), rgb(184, 164, 128)), (rgb(176, 148, 112), rgb(150, 122, 90), rgb(208, 188, 154), rgb(220, 206, 178), rgb(104, 80, 62)), 780)


# ---- the gun finishes (Round 11). SKINS are pictures made with Higgsfield, made to wrap round here; the rest are drawn.
SRC = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "SourceArt", "ThirdParty", "SealAfghan", "skins")


def wrap(a, k=0.16):
    """A picture made seamless: near each edge it gives way to itself moved half a tile."""
    t = np.linspace(0, 1, N); w = np.clip(np.minimum(t, 1 - t) / k, 0, 1); w = w * w * (3 - 2 * w)
    a = a * w[None, :, None] + np.roll(a, N // 2, 1) * (1 - w[None, :, None]); return a * w[:, None, None] + np.roll(a, N // 2, 0) * (1 - w[:, None, None])


def skin(name, gain=1.0, gamma=1.0, tint=(1, 1, 1), sat=1.0):
    def make():
        a = np.asarray(Image.open(os.path.join(SRC, name + ".png")).convert("RGB").resize((N, N), Image.LANCZOS), np.float64) / 255; a = wrap(a)
        g = a.mean(-1, keepdims=True); a = np.clip(g + (a - g) * sat, 0, 1) ** gamma * gain * np.array(tint); return np.clip(a * 255, 0, 255)
    return make


def carbon():
    """A two by two twill: each tow shaded across its own width."""
    y, x = np.mgrid[0:N, 0:N]; T = 32; i, j = x // T, y // T; over = ((i + j) % 4) < 2; u = np.where(over, (y % T), (x % T)) / (T - 1.0); s = np.where(over, x, y)
    v = np.sin(u * np.pi) ** 0.7 * np.where(over, 1.0, 0.62) * (0.9 + 0.1 * np.sin(s * 1.5)) + 0.18; return v[..., None] * rgb(74, 77, 82)


def splinter(base, tones, seed):
    """Hard edged shards: long thin triangles and broken quads thrown across the cloth, biggest first."""
    from PIL import ImageDraw
    r = np.random.default_rng(seed); im = Image.new("RGB", (N, N), tuple(int(v) for v in base)); d = ImageDraw.Draw(im)
    for c, count, big in tones:
        for _ in range(count):
            cx, cy = r.uniform(0, N, 2); a0 = r.choice([0.35, 2.6, 1.2]) + r.normal(0, 0.16); L, W_ = r.uniform(.5, 1) * big, r.uniform(.14, .34) * big; u = np.array([np.cos(a0), np.sin(a0)]); v = np.array([-u[1], u[0]])
            p = [u * L * .5 + v * W_ * r.uniform(-.2, .2), v * W_ * .5 + u * L * r.uniform(-.2, .1), -u * L * .5 + v * W_ * r.uniform(-.1, .4), -v * W_ * .5 + u * L * r.uniform(-.1, .2)]
            for ox in (-N, 0, N):
                for oy in (-N, 0, N): d.polygon([(cx + q[0] + ox, cy + q[1] + oy) for q in p], fill=tuple(int(t) for t in c))
    return np.asarray(im, np.float64)


def topo(base, line, seed):
    """A map's height lines, every fifth one heavier."""
    n = noise(N, N, 2.2, 2.2, seed, 3, .42); z = n * 26; gy, gx = np.gradient(z); g = np.hypot(gx, gy) + 1e-4; f = np.abs(z - np.round(z)) / g; heavy = (np.round(z) % 5) == 0
    m = np.clip(np.where(heavy, 2.6, 1.3) - f, 0, 1)[..., None]; return base * (1 - m) + line * m


def hexes(base, lit, seed):
    """Small six sided plates, each its own shade, with a fine dark line between."""
    r = np.random.default_rng(seed); nx, ny = 24, 28; y, x = np.mgrid[0:N, 0:N]; X, Y = x / N * nx, y / N * ny; best = np.full((N, N), 9e9); sec = best.copy(); who = np.zeros((N, N), int)
    asp = (N / ny) / (N / nx)
    for dj in (-1, 0, 1):
        for di in (-1, 0, 1):
            j = np.floor(Y).astype(int) + dj; o = (j % 2) * .5; i = np.floor(X - o).astype(int) + di; d = np.hypot(X - (i + o + .5), (Y - (j + .5)) * asp); k = (j % ny) * nx + (i % nx); c = d < best
            sec = np.where(c, best, np.minimum(sec, d)); who = np.where(c, k, who); best = np.minimum(best, d)
    t = r.random(nx * ny)[who] ** 2; edge = np.clip((sec - best) / .07, 0, 1); return (base * (1 - t[..., None]) + lit * t[..., None]) * (0.35 + 0.65 * edge[..., None])


def stripes(base, mid, dark, seed):
    """Torn sideways stripes, like the old jungle cloth, in other colours."""
    a = np.tile(base, (N, N, 1))
    for i, (c, share, fx, fy) in enumerate(((mid, .40, 2.2, 9), (dark, .36, 2.6, 11))): n = noise(N, N, fx, fy, seed + i, 3, .5); m = np.clip((n - (1 - share)) / .01 + .5, 0, 1)[..., None]; a = a * (1 - m) + c * m
    return a


SKINS = {"Damascus": skin("Damascus", 0.62), "CaseHard": skin("CaseHard", 0.82), "Snake": skin("Snake", 1.25), "Scroll": skin("Scroll", 0.85), "Forged": skin("Forged", 0.85), "Rust": skin("Rust"), "Marble": skin("Marble", 1.1, 1.0, sat=1.3),
         "Titanium": skin("Titanium", 0.8), "Burl": skin("Burl", 1.1), "Ember": skin("Ember", 1.9, 1.0, sat=2.2), "Ice": skin("Ice"), "Scrim": skin("Scrim", 0.8), "Verdigris": skin("Verdigris"), "Ivory": skin("Ivory", 0.92), "Storm": skin("Storm"),
         "Viper": skin("Snake", 1.25, 1.1, (1.15, 0.26, 0.22)), "Copperhead": skin("Snake", 1.7, 1.05, (1.15, 0.78, 0.5)), "Carbon": carbon,
         "SplinterGrey": lambda: splinter(rgb(112, 116, 118), ((rgb(70, 74, 78), 46, 420), (rgb(146, 150, 150), 34, 300), (rgb(34, 36, 40), 40, 240)), 901),
         "SplinterField": lambda: splinter(rgb(124, 118, 88), ((rgb(74, 84, 56), 46, 420), (rgb(96, 72, 50), 36, 320), (rgb(38, 42, 32), 32, 220)), 917),
         "UrbanDig": lambda: pixels(256, 176, rgb(128, 131, 133), [(rgb(92, 96, 100), .48, 5, 3.0, .30), (rgb(164, 167, 166), .16, 11, 6, .5), (rgb(50, 53, 57), .22, 9, 4.0, .34), (rgb(24, 25, 28), .05, 14, 6, .5)], 931),
         "Topo": lambda: topo(rgb(30, 34, 36), rgb(150, 138, 104), 941), "Hex": lambda: hexes(rgb(30, 32, 35), rgb(88, 92, 98), 947),
         "NightTide": lambda: recolour((rgb(24, 34, 46), rgb(30, 40, 48)), (rgb(18, 26, 38), rgb(10, 14, 20), rgb(44, 60, 72), rgb(74, 92, 102), rgb(6, 8, 10)), 953),
         "Ash": lambda: stripes(rgb(132, 130, 124), rgb(84, 84, 82), rgb(26, 27, 29), 967), "BloodTiger": lambda: stripes(rgb(86, 20, 18), rgb(44, 14, 15), rgb(14, 13, 14), 971)}
MAKE = {"AOR1": aor1, "AOR2": aor2, "MultiCam": multicam, "DCU": dcu, "M81": m81,
        "SixColour": sixcol, "Tiger": tiger, "Brush": brush, "Fleck": fleck, "NightGrid": ngrid, "MultiBlack": mblack, "MultiAlpine": alpine, "MultiArid": marid,
        "PlaidRed": lambda: plaid(rgb(120, 34, 30), rgb(34, 30, 32), rgb(170, 150, 120), rgb(20, 20, 22)), "PlaidGreen": lambda: plaid(rgb(84, 92, 66), rgb(40, 46, 40), rgb(160, 150, 120), rgb(90, 60, 40)), **SKINS}
if __name__ == "__main__":
    want = sys.argv[1:] or list(MAKE); row = []
    for i, n in enumerate(want):
        im = Image.fromarray((MAKE[n]() if n in SKINS else weave(MAKE[n](), 70 + i)).astype(np.uint8)); im.save(os.path.join(OUT, "T_ZS_Camo_%s.png" % n)); row.append(im.resize((480, 480), Image.LANCZOS)); print(n, flush=True)
    s = Image.new("RGB", (480 * len(row), 480)); [s.paste(im, (480 * i, 0)) for i, im in enumerate(row)]; s.save(os.path.join(OUT, "sheet.png"))
