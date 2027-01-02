"""The sheet the lake's boughs and ferns wear, drawn needle by needle: Saved/Blender/Seal/leaf_lake_C.png (4 across, 2 down; root at the bottom of each).
Top: three spruce boughs and a dead one. Bottom: two birch sprigs, a fern, sedge."""
import math, os, random
from PIL import Image, ImageDraw, ImageFilter
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); N = 4096; C = N // 4; CH = N // 2; R = random.Random(4)
im = Image.new("RGB", (N, N), (40, 52, 34)); al = Image.new("L", (N, N), 0); D, A = ImageDraw.Draw(im), ImageDraw.Draw(al)
def line(p, q, w, c): D.line([p, q], fill=c, width=w); A.line([p, q], fill=255, width=w)
def shade(c, k): return tuple(max(0, min(255, int(v * k))) for v in c)
def needles(a, b, L, dead, ox, oy):
    n = int(math.hypot(b[0] - a[0], b[1] - a[1]) / 4.2); d = math.atan2(b[1] - a[1], b[0] - a[0])
    for i in range(n):
        f = i / max(1, n); p = (a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f)
        for s in (-1, 1):
            if dead and R.random() < .72: continue
            e = d + s * R.uniform(.55, 1.05); l = L * R.uniform(.7, 1.15) * (1 - .45 * f); c = (84, 62, 40) if dead else shade(R.choice(((48, 74, 44), (58, 88, 50), (40, 64, 42), (74, 100, 58))), R.uniform(.8, 1.25)); line(p, (p[0] + math.cos(e) * l, p[1] + math.sin(e) * l), 5, c)
    line(a, b, 8, (70, 50, 34))
def bough(ox, oy, dead=False):
    x, y0, y1 = ox + C / 2, oy + CH - 4, oy + 60; stem = lambda f: (x + 26 * math.sin(f * 4 + ox), y0 + (y1 - y0) * f)
    for i in range(34):
        f = .05 + .93 * (i + R.random() * .6) / 34; p = stem(f); w = C * .46 * min(1, (1 - f) * 1.7 + .12) * min(1, .35 + f * 3.2)
        for s in (-1, 1):
            if dead and R.random() < .4: continue
            a = -math.pi / 2 + s * R.uniform(.72, 1.0); l = w * R.uniform(.72, 1.05) / max(.5, abs(math.cos(a))) * .92; q = (p[0] + math.cos(a) * l, p[1] + math.sin(a) * l)
            for k in range(0 if l < 130 else 4): g = .25 + .17 * k; m = (p[0] + (q[0] - p[0]) * g, p[1] + (q[1] - p[1]) * g); e = a + R.choice((-1, 1)) * .6; needles(m, (m[0] + math.cos(e) * l * .36, m[1] + math.sin(e) * l * .36), 30, dead, ox, oy)
            needles(p, q, 36, dead, ox, oy)
    for i in range(24): line(stem(i / 24), stem((i + 1) / 24), max(8, int(24 - i * .7)), (78, 56, 38))
def sprig(ox, oy):
    x, y0, y1 = ox + C / 2, oy + CH - 4, oy + 90; stem = lambda f: (x + 50 * math.sin(f * 3.4 + ox), y0 + (y1 - y0) * f)
    for i in range(20): line(stem(i / 20), stem((i + 1) / 20), 10, (60, 46, 40))
    for i in range(46):
        f = .08 + .9 * i / 46; p = stem(f); a = -math.pi / 2 + (1 if i % 2 else -1) * R.uniform(.4, 1.5); t = R.uniform(40, 150); q = (p[0] + math.cos(a) * t, p[1] + math.sin(a) * t); line(p, q, 5, (70, 54, 42)); l, w = R.uniform(85, 130), R.uniform(54, 76); c = shade(R.choice(((96, 118, 48), (120, 132, 52), (150, 138, 50), (82, 106, 46))), R.uniform(.8, 1.15))
        P = [(q[0] + math.cos(a) * l * u + math.cos(a + 1.571) * w * v, q[1] + math.sin(a) * l * u + math.sin(a + 1.571) * w * v) for u, v in ((0, 0), (.18, .42), (.42, .46), (.75, .2), (1, 0), (.75, -.2), (.42, -.46), (.18, -.42))]; D.polygon(P, fill=c); A.polygon(P, fill=255); line(q, P[4], 4, shade(c, 1.25))
def fern(ox, oy):
    x, y0, y1 = ox + C / 2, oy + CH - 4, oy + 40; stem = lambda f: (x + 20 * math.sin(f * 3), y0 + (y1 - y0) * f)
    for i in range(44):
        f = .1 + .9 * i / 44; p = stem(f); w = C * .46 * math.sin(min(1, f * 1.5) * 1.57) * (1 - f) ** .7 + 14
        for s in (-1, 1):
            a = -math.pi / 2 + s * 1.15; q = (p[0] + math.cos(a) * w, p[1] + math.sin(a) * w); c = shade((74, 98, 44), R.uniform(.75, 1.25)); line(p, q, 5, c)
            for k in range(int(w / 13)):
                g = (k + .5) / max(1, int(w / 13)); m = (p[0] + (q[0] - p[0]) * g, p[1] + (q[1] - p[1]) * g); l = 32 * (1 - g * .7)
                for t in (-1, 1): e = a + t * .95; line(m, (m[0] + math.cos(e) * l, m[1] + math.sin(e) * l), 9, shade(c, R.uniform(.9, 1.1)))
    for i in range(24): line(stem(i / 24), stem((i + 1) / 24), 12, (88, 84, 46))
def sedge(ox, oy):
    for i in range(70):
        x = ox + C / 2 + R.gauss(0, 46); b = R.gauss(0, 1) * 190; h = CH * R.uniform(.45, .96); c = shade(R.choice(((116, 112, 62), (92, 104, 52), (140, 126, 78))), R.uniform(.7, 1.15)); last = None
        for k in range(15):
            f = k / 14; p = (min(max(x + b * f * f, ox + 8), ox + C - 8), oy + CH - 4 - h * f)
            if last: line(last, p, max(3, int(13 * (1 - f))), c)
            last = p
for k in range(3): bough(k * C, 0)
bough(3 * C, 0, True); sprig(0, CH); sprig(C, CH); fern(2 * C, CH); sedge(3 * C, CH)
a = np.asarray(al); rgb = np.asarray(im).astype(float); blur = np.asarray(im.filter(ImageFilter.GaussianBlur(9))).astype(float); m = (a > 0)[..., None]; rgb = np.where(m, rgb, blur); Image.fromarray(np.dstack([rgb.clip(0, 255).astype(np.uint8), a])).save(os.path.join(ROOT, "Saved/Blender/Seal/leaf_lake_C.png")); print("leaves drawn")
