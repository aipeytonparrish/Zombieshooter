"""Original tileable ground and wall textures for the desert raid map (made from scratch here, no third-party art).

  python -I Tools/Art/gen_raid_textures.py

Writes 512x512 seamless PNGs to SourceArt/Generated/Raid/: T_Raid_Sand_D / _N (wind-rippled sand) and T_Raid_Mud_D / _N
(mud-brick plaster). Tools/Import/create_raid_assets.py imports them to /Game/ZS/Textures/Raid and builds the
world-aligned materials M_ZS_RaidSand and M_ZS_RaidMud. Pure Python (zlib + struct).
"""
import math
import os
import random
import struct
import zlib

N = 512
OUT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "SourceArt", "Generated", "Raid"))


def write_png(path, pixels):
    raw = bytearray()
    for y in range(N):
        raw.append(0)
        for (r, g, b) in pixels[y]:
            raw += bytes((max(0, min(255, int(r))), max(0, min(255, int(g))), max(0, min(255, int(b)))))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


class Noise:
    """Seamless value noise (wraps at the tile edge)."""

    def __init__(self, seed, cells):
        rnd = random.Random(seed)
        self.c = cells
        self.v = [[rnd.random() for _ in range(cells)] for _ in range(cells)]

    def at(self, x, y):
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


def height_field(fn):
    return [[fn(x / N, y / N) for x in range(N)] for y in range(N)]


def normal_map(h, strength):
    px = []
    for y in range(N):
        row = []
        for x in range(N):
            dx = (h[y][(x + 1) % N] - h[y][(x - 1) % N]) * strength
            dy = (h[(y + 1) % N][x] - h[(y - 1) % N][x]) * strength
            inv = 1.0 / math.sqrt(dx * dx + dy * dy + 1.0)
            row.append(((-dx * inv * 0.5 + 0.5) * 255, (-dy * inv * 0.5 + 0.5) * 255, (inv * 0.5 + 0.5) * 255))
        px.append(row)
    return px


def sand():
    big = fbm(11, 4, 3)
    fine = fbm(23, 3, 48)
    warp = fbm(37, 3, 4)
    rnd = random.Random(5)
    grit = [[rnd.random() for _ in range(N)] for _ in range(N)]

    def h(x, y):
        # Wind ripples: 14 waves across the tile, bent by low noise so the lines wander and fork.
        w = warp(x, y)
        ripple = 0.5 + 0.5 * math.sin((y * 14.0 + w * 2.2 + 0.35 * math.sin(x * 2 * math.pi)) * 2 * math.pi)
        ripple = ripple ** 1.6
        return 0.55 * ripple * (0.4 + 0.6 * big(x, y)) + 0.3 * big(x, y) + 0.15 * fine(x, y)

    hf = height_field(h)
    px = []
    for y in range(N):
        row = []
        for x in range(N):
            v = hf[y][x]
            g = grit[y][x]
            shade = 0.80 + 0.26 * v + 0.07 * (g - 0.5)
            # Pale warm sand; darker, redder in the ripple troughs; the odd dark grain.
            r, gg, b = 203 * shade, 172 * shade, 128 * (shade - 0.03 * (1 - v))
            if g > 0.993:
                r, gg, b = r * 0.62, gg * 0.6, b * 0.58
            row.append((r, gg, b))
        px.append(row)
    return px, normal_map(hf, 5.0)


def mud():
    blot = fbm(51, 5, 3)
    fine = fbm(67, 3, 40)
    crack_a = fbm(71, 4, 6)
    crack_b = fbm(83, 4, 6)
    rnd = random.Random(9)
    straw = [[rnd.random() for _ in range(N)] for _ in range(N)]

    def h(x, y):
        # Hand-smoothed plaster: soft swells, fine grain, and a web of hairline cracks where two noises cross 0.5.
        ca = abs(crack_a(x, y) - 0.5)
        cb = abs(crack_b(x, y) - 0.5)
        # (Faint: at wall scale a strong web reads as a road map, not as plaster.)
        crack = min(1.0, min(ca, cb) / 0.005)
        return (0.55 * blot(x, y) + 0.2 * fine(x, y) + 0.25) * (0.9 + 0.1 * crack)

    hf = height_field(h)
    px = []
    for y in range(N):
        row = []
        for x in range(N):
            v = hf[y][x]
            b = blot(x / N, y / N)
            shade = 0.62 + 0.55 * v
            r, g, bl = 168 * shade, 132 * shade, 94 * shade
            # Rain streaks and stains: darker where the low noise dips.
            stain = max(0.0, 0.45 - b) * 0.9
            r, g, bl = r * (1 - stain * 0.5), g * (1 - stain * 0.55), bl * (1 - stain * 0.6)
            if straw[y][x] > 0.9955:
                r, g, bl = r * 1.06 + 4, g * 1.05 + 3, bl * 1.01
            row.append((r, g, bl))
        px.append(row)
    return px, normal_map(hf, 7.0)


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (("Sand", sand), ("Mud", mud)):
        d, n = fn()
        write_png(os.path.join(OUT, "T_Raid_%s_D.png" % name), d)
        write_png(os.path.join(OUT, "T_Raid_%s_N.png" % name), n)
        print("wrote", name)


main()
