"""Original tileable camo patterns for the gunsmith (made from scratch here, no third-party art).

  python -I Tools/Art/gen_camos.py

Writes 512x512 seamless PNGs to SourceArt/Generated/Camo/T_ZS_Camo_<Name>.png. Tools/Import/import_gen_camos.py brings
them in as /Game/ZS/Textures/Camo/T_ZS_Camo_<Name> (wrapped round the gun by M_ZS_CamoTex like the pack's patterns).
Pure Python (zlib + struct), so it runs with the engine's bundled interpreter.
"""
import math
import os
import random
import struct
import zlib

N = 512
OUT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "SourceArt", "Generated", "Camo"))


def write_png(path, pixels):
    raw = bytearray()
    for y in range(N):
        raw.append(0)
        row = pixels[y]
        for (r, g, b) in row:
            raw += bytes((max(0, min(255, int(r))), max(0, min(255, int(g))), max(0, min(255, int(b)))))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


# ---- Seamless value noise (wraps at the tile edge) ----
class Noise:
    def __init__(self, seed, cells):
        rnd = random.Random(seed)
        self.c = cells
        self.v = [[rnd.random() for _ in range(cells)] for _ in range(cells)]

    def at(self, x, y):
        # x, y in [0,1)
        fx, fy = x * self.c, y * self.c
        x0, y0 = int(math.floor(fx)) % self.c, int(math.floor(fy)) % self.c
        x1, y1 = (x0 + 1) % self.c, (y0 + 1) % self.c
        tx, ty = fx - math.floor(fx), fy - math.floor(fy)
        tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
        a = self.v[y0][x0] + (self.v[y0][x1] - self.v[y0][x0]) * tx
        b = self.v[y1][x0] + (self.v[y1][x1] - self.v[y1][x0]) * tx
        return a + (b - a) * ty


def fbm(seed, octaves=4, base=4):
    layers = [Noise(seed + i * 101, base * (2 ** i)) for i in range(octaves)]

    def f(x, y):
        s, amp, tot = 0.0, 1.0, 0.0
        for n in layers:
            s += n.at(x, y) * amp
            tot += amp
            amp *= 0.5
        return s / tot
    return f


# ---- Seamless Voronoi: nearest and second-nearest feature point, plus the nearest cell's id ----
def voronoi(seed, cells, jitter=0.9):
    rnd = random.Random(seed)
    pts = [[(rnd.random() * jitter + (1 - jitter) * 0.5, rnd.random() * jitter + (1 - jitter) * 0.5, rnd.random())
            for _ in range(cells)] for _ in range(cells)]

    def f(x, y):
        fx, fy = x * cells, y * cells
        cx, cy = int(fx), int(fy)
        d1 = d2 = 9.0
        cid = 0.0
        for oy in (-1, 0, 1):
            for ox in (-1, 0, 1):
                gx, gy = cx + ox, cy + oy
                px, py, pid = pts[gy % cells][gx % cells]
                dx, dy = gx + px - fx, gy + py - fy
                d = dx * dx + dy * dy
                if d < d1:
                    d2, d1, cid = d1, d, pid
                elif d < d2:
                    d2 = d
        return math.sqrt(d1), math.sqrt(d2), cid
    return f


def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def hexc(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def smooth(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def render(fn):
    return [[fn(x / N, y / N) for x in range(N)] for y in range(N)]


# ---- The patterns ----
def splinter():
    """Angular shards in grey-green (Voronoi cells, hard edges)."""
    v = voronoi(11, 7, 1.0)
    w = voronoi(23, 13, 1.0)
    pal = [hexc("2b2f27"), hexc("4d5540"), hexc("7d806a"), hexc("1a1c18")]
    grain = fbm(5, 3, 16)

    def f(x, y):
        _, _, a = v(x, y)
        _, _, b = w(x, y)
        c = pal[int(a * 3.999)] if b > 0.3 else pal[int(b * 13) % 4]
        return lerp(c, (0, 0, 0), (grain(x, y) - 0.5) * 0.25)
    return f


def hive():
    """Dark hex-like cells with burnt orange seams (regular Voronoi lattice)."""
    v = voronoi(31, 10, 0.25)
    n = fbm(9, 3, 8)

    def f(x, y):
        d1, d2, cid = v(x, y)
        edge = smooth(0.02, 0.13, d2 - d1)
        cell = lerp(hexc("141414"), hexc("2a2622"), cid * 0.7 + n(x, y) * 0.3)
        return lerp(hexc("c2551a"), cell, edge)
    return f


def boneyard():
    """Bone-white and charcoal blotches with hairline cracks."""
    n = fbm(41, 5, 3)
    v = voronoi(43, 9, 0.9)

    def f(x, y):
        t = n(x, y)
        base = hexc("d9d0bb") if t > 0.52 else (hexc("8f8676") if t > 0.44 else hexc("2a2724"))
        d1, d2, _ = v(x, y)
        crack = 1.0 - smooth(0.0, 0.025, d2 - d1)
        return lerp(base, hexc("1b1916"), crack * 0.8)
    return f


def toxic():
    """Black with acid-green veins."""
    v = voronoi(51, 6, 0.95)
    w = voronoi(57, 14, 0.95)
    n = fbm(53, 4, 4)

    def f(x, y):
        a1, a2, _ = v(x, y)
        b1, b2, _ = w(x, y)
        vein = max(1.0 - smooth(0.0, 0.05, a2 - a1), 0.6 * (1.0 - smooth(0.0, 0.03, b2 - b1)))
        base = lerp(hexc("0b0d09"), hexc("1d2414"), n(x, y))
        return lerp(base, hexc("8cff2e"), vein)
    return f


def rust():
    """Oxidised steel: orange-brown with dark pitting."""
    n = fbm(61, 5, 4)
    p = fbm(67, 3, 32)

    def f(x, y):
        t = n(x, y)
        c = lerp(hexc("3b1f12"), hexc("a4521f"), smooth(0.3, 0.7, t))
        c = lerp(c, hexc("d58a3c"), smooth(0.68, 0.8, t) * 0.6)
        pit = smooth(0.62, 0.72, p(x, y))
        return lerp(c, hexc("1c0f09"), pit * 0.85)
    return f


def ember():
    """Charred black with glowing orange cracks."""
    v = voronoi(71, 8, 0.95)
    n = fbm(73, 4, 6)

    def f(x, y):
        d1, d2, cid = v(x, y)
        e = d2 - d1
        glow = 1.0 - smooth(0.0, 0.11, e)
        core = 1.0 - smooth(0.0, 0.035, e)
        base = lerp(hexc("0c0a09"), hexc("241b16"), n(x, y) * 0.8 + cid * 0.2)
        c = lerp(base, hexc("b8380c"), glow)
        return lerp(c, hexc("ffc35a"), core)
    return f


def carbon():
    """Woven carbon fibre."""
    k = 32  # weaves per tile (divides 512)

    def f(x, y):
        u, v = x * k, y * k
        cu, cv = int(u), int(v)
        fu, fv = u - cu, v - cv
        horiz = (cu + cv) % 2 == 0
        t = fv if horiz else fu
        shade = 0.55 + 0.45 * math.sin(t * math.pi)
        s = 18 + 34 * shade if horiz else 12 + 26 * shade
        return (s, s, s * 1.06)
    return f


def damascus():
    """Folded-steel ripples."""
    n = fbm(81, 4, 3)

    def f(x, y):
        w = n(x, y) * 7.0
        band = 0.5 + 0.5 * math.sin((y * 2 + w) * math.pi * 6 + math.sin(x * math.pi * 2) * 2)
        return lerp(hexc("2d3034"), hexc("a9adb1"), band ** 1.6)
    return f


PATTERNS = {
    "Splinter": splinter,
    "Hive": hive,
    "Boneyard": boneyard,
    "Toxic": toxic,
    "Rust": rust,
    "Ember": ember,
    "Carbon": carbon,
    "Damascus": damascus,
}


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, make in PATTERNS.items():
        path = os.path.join(OUT, "T_ZS_Camo_%s.png" % name)
        write_png(path, render(make()))
        print("wrote", path)


if __name__ == "__main__":
    main()
