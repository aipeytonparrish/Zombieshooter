"""Generate the front-end menu art as PNGs (pure Python, original art, no third-party content).

  python -I gen_menu_textures.py <out_dir>

Writes (all white RGB, tinted in the HUD; A = coverage):
  T_ZS_MenuStroke.png   1024x160  a wide dry-brush paint stroke: ragged ends, bristle streaks, flecks (selection bar,
                                  title underline, banners)
  T_ZS_MenuGrunge.png   512x512   tiling scratches, specks and worn blotches (laid faintly over menu panels)
  T_ZS_MenuSplatter.png 512x512   one big paint/blood splatter with flung drops (behind the menu title)
Then run import_menu_textures.py inside the editor.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_fx_textures import ValueNoise, smoothstep, write_png, blood_splatter  # noqa: E402


def brush_stroke(rng, w, h):
    """Dry brush dragged left to right: dense core, bristle gaps, ragged start and a feathered, broken tail."""
    nz = ValueNoise(rng, w, cells=(6, 18, 48, 120), weights=(0.4, 0.3, 0.2, 0.1)).field()
    nzf = ValueNoise(rng, w, cells=(160, 320), weights=(0.6, 0.4)).field()
    # Per-row bristle density: some rows run dry early.
    rows = []
    for y in range(h):
        rows.append((rng.uniform(0.55, 1.0), rng.uniform(0.62, 0.98)))
    smooth_rows = []
    for y in range(h):
        acc_d, acc_e, n = 0.0, 0.0, 0
        for k in range(-3, 4):
            if 0 <= y + k < h:
                acc_d += rows[y + k][0]
                acc_e += rows[y + k][1]
                n += 1
        smooth_rows.append((acc_d / n, acc_e / n))
    px = bytearray(w * h * 4)
    for y in range(h):
        v = (y + 0.5) / h
        dens, end = smooth_rows[y]
        # Thicker in the middle of the stroke, wobbly top/bottom edges.
        for x in range(w):
            u = (x + 0.5) / w
            n = nz[y * w + x]
            edge_v = 0.5 - abs(v - 0.5)
            fine = nzf[y * w + x]
            wob = (n - 0.5) * 0.16 + (fine - 0.5) * 0.07 + 0.03 * math.sin(u * 23.0 + y * 0.05)
            body = smoothstep(0.03, 0.045, edge_v + wob)                     # hard, ragged top/bottom
            start = smoothstep(0.0, 0.012, u - 0.02 - 0.05 * n - 0.03 * fine)  # torn start
            tail = 1.0 - smoothstep(end - 0.06, end, u + (n - 0.5) * 0.12)
            dry = smoothstep(0.35, 0.5, dens * (1.0 - 0.6 * u) + (n - 0.5) * 0.5 + 0.2 + (fine - 0.5) * 0.3)
            a = body * start * tail * (0.35 + 0.65 * dry)
            a *= 0.82 + 0.18 * n
            i = (y * w + x) * 4
            lum = int(255 * (0.86 + 0.14 * n))
            px[i] = px[i + 1] = px[i + 2] = lum
            px[i + 3] = int(max(0.0, min(1.0, a)) * 255)
    # Flecks thrown off the tail.
    for _ in range(140):
        cx = w * rng.uniform(0.55, 1.0)
        cy = h * rng.gauss(0.5, 0.22)
        r = rng.uniform(0.6, 2.6)
        for yy in range(int(cy - r - 1), int(cy + r + 2)):
            for xx in range(int(cx - r - 1), int(cx + r + 2)):
                if 0 <= xx < w and 0 <= yy < h and (xx - cx) ** 2 + (yy - cy) ** 2 <= r * r:
                    i = (yy * w + xx) * 4
                    px[i] = px[i + 1] = px[i + 2] = 240
                    px[i + 3] = max(px[i + 3], 210)
    return px


def grunge(rng, s):
    """Faint tiling wear: soft blotches, fine specks and long thin scratches."""
    nz = ValueNoise(rng, s, cells=(4, 10, 26, 64, 128), weights=(0.3, 0.25, 0.2, 0.15, 0.1)).field()
    a = [0.0] * (s * s)
    for i in range(s * s):
        a[i] = smoothstep(0.58, 0.85, nz[i]) * 0.55
    for _ in range(2600):
        x, y = rng.randrange(s), rng.randrange(s)
        a[y * s + x] = max(a[y * s + x], rng.uniform(0.3, 0.9))
    for _ in range(60):
        x, y = rng.uniform(0, s), rng.uniform(0, s)
        ang = rng.uniform(0, math.pi)
        ln = rng.uniform(30, s * 0.6)
        st = rng.uniform(0.25, 0.6)
        dx, dy = math.cos(ang), math.sin(ang)
        for k in range(int(ln)):
            xx, yy = int(x + dx * k) % s, int(y + dy * k) % s
            a[yy * s + xx] = max(a[yy * s + xx], st * (1.0 - k / ln * 0.6))
    px = bytearray(s * s * 4)
    for i in range(s * s):
        px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 255
        px[i * 4 + 3] = int(max(0.0, min(1.0, a[i])) * 255)
    return px


def splatter(rng, s):
    f = blood_splatter(rng, s)
    nz = ValueNoise(rng, s).field()
    px = bytearray(s * s * 4)
    for i in range(s * s):
        v = f[i]
        a = smoothstep(0.1, 0.35, v + (nz[i] - 0.5) * 0.2)
        lum = int(255 * (0.8 + 0.2 * nz[i]))
        px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = lum
        px[i * 4 + 3] = int(a * 255)
    return px


def main(out):
    os.makedirs(out, exist_ok=True)
    rng = random.Random(4242)
    write_png(os.path.join(out, "T_ZS_MenuStroke.png"), 1024, 160, brush_stroke(rng, 1024, 160))
    print("stroke")
    write_png(os.path.join(out, "T_ZS_MenuGrunge.png"), 512, 512, grunge(rng, 512))
    print("grunge")
    write_png(os.path.join(out, "T_ZS_MenuSplatter.png"), 512, 512, splatter(rng, 512))
    print("splatter")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "menu_textures")
