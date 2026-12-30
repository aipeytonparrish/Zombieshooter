"""Mud houses, walls and towers, grown as solid shapes (a distance field) so every corner is worn round and no wall is flat.

  python Tools/Seal/houses.py [design ...]   ->  Saved/Blender/Seal/house/<design>.npz  (houses_export.py makes them game meshes)
                                                 Tools/Seal/houses.json: doors, windows, rooms and stairs of each design, in metres
Axes: x north, y east, z up, metres; a design's front (its door) looks south, toward -x.
"""
import json, os, sys, time
import numpy as np, scipy.ndimage as nd
from concurrent.futures import ProcessPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); OUT = ROOT + "/Saved/Blender/Seal/house/"
T = 0.42      # wall thickness
DW, DH = 1.16, 2.08      # a door


class D:
    """A design: solids added and taken away in order."""
    def __init__(s, lo, hi, vox=0.05, seed=1):
        s.lo, s.hi, s.vox, s.seed = np.array(lo, float), np.array(hi, float), vox, seed
        s.ops = []; s.doors = []; s.windows = []; s.rooms = []; s.beams = []; s.ladders = []; s.spots = []; s.ramps = []
    def add(s, x0, x1, y0, y1, z0, z1, r=0.09): s.ops.append(("+", x0, x1, y0, y1, z0, z1, r)); return s
    def cut(s, x0, x1, y0, y1, z0, z1, r=0.035): s.ops.append(("-", x0, x1, y0, y1, z0, z1, r)); return s
    def cyl(s, x, y, r0, r1, z0, z1, sign="+"): s.ops.append(("c" + sign, x, y, r0, r1, z0, z1)); return s

    def room(s, x0, x1, y0, y1, z0=0.0, h=2.75, roof=True, parapet=0.42, beams="y", name="room"):
        """Walls round a clear space, a floor, and a pole roof with a parapet."""
        t = T
        s.add(x0 - t, x1 + t, y0 - t, y1 + t, z0 - 0.7 if z0 == 0 else z0 - 0.1, z0 + h + (0.3 + parapet if roof else 0.0))
        s.cuts = getattr(s, "cuts", []); s.cuts.append((x0, x1, y0, y1, z0 + 0.06, z0 + h, 0.05))
        if roof: s.cuts.append((x0 - t + 0.27, x1 + t - 0.27, y0 - t + 0.27, y1 + t - 0.27, z0 + h + 0.3, z0 + h + 4, 0.05))
        s.rooms.append([x0, x1, y0, y1, z0 + 0.06, z0 + h, name])
        if beams: s.beams.append((x0, x1, y0, y1, z0 + h, beams))
        return s

    def door(s, x, y, side, z=0.0, w=DW, h=DH, leaf=True):
        """side: the way out through it, s n w e."""
        d = T / 2 + 0.3
        if side in "sn": s.cut(x - d, x + d, y - w / 2, y + w / 2, z + 0.06, z + h)
        else: s.cut(x - w / 2, x + w / 2, y - d, y + d, z + 0.06, z + h)
        s.doors.append([x, y, z + 0.06, {"s": 180, "n": 0, "w": 270, "e": 90}[side], w, h - 0.06, leaf]); return s

    def win(s, x, y, side, z=1.0, w=0.82, h=0.95, frame=True):
        d = T / 2 + 0.3
        if side in "sn": s.cut(x - d, x + d, y - w / 2, y + w / 2, z, z + h)
        else: s.cut(x - w / 2, x + w / 2, y - d, y + d, z, z + h)
        s.windows.append([x, y, z, {"s": 180, "n": 0, "w": 270, "e": 90}[side], w, h, frame]); return s

    def stairs(s, x0, y0, dx, dy, w, z0, z1, solid=True):
        """Steps from (x0, y0) going (dx, dy), w wide to the left and right of that line."""
        n = int(round((z1 - z0) / 0.2)); run = 0.27; s.ramps.append([x0 - dx * run, y0 - dy * run, z0, x0 + dx * n * run, y0 + dy * n * run, z1, w])
        for i in range(n):
            a = i * run; ztop = z0 + (z1 - z0) * (i + 1) / n; zb = (z0 - 0.3) if solid else ztop - 0.45
            xs = sorted((x0 + dx * a - abs(dy) * w / 2, x0 + dx * (a + run + 0.02) + abs(dy) * w / 2)); ys = sorted((y0 + dy * a - abs(dx) * w / 2, y0 + dy * (a + run + 0.02) + abs(dx) * w / 2))
            s.ops.append(("s", xs[0], xs[1], ys[0], ys[1], zb, ztop, 0.02))      # (last of all: after the rooms are hollowed out)
        return s

    def solve(s):
        n = np.ceil((s.hi - s.lo) / s.vox).astype(int) + 1; ax = [s.lo[i] + np.arange(n[i]) * s.vox for i in range(3)]
        F = np.full(n, 1.0, np.float32); rng = np.random.default_rng(s.seed)
        def box(x0, x1, y0, y1, z0, z1, r):
            pad = 0.45; sl = tuple(slice(max(0, int((lo - pad - s.lo[i]) / s.vox)), max(1, min(n[i], int((hi + pad - s.lo[i]) / s.vox) + 2))) for i, (lo, hi) in enumerate(((x0, x1), (y0, y1), (z0, z1))))
            q = [np.abs(ax[i][sl[i]] - (a + b) / 2) - ((b - a) / 2 - r) for i, (a, b) in enumerate(((x0, x1), (y0, y1), (z0, z1)))]
            qx, qy, qz = np.meshgrid(*[v.astype(np.float32) for v in q], indexing="ij", sparse=True)
            out = np.sqrt(np.maximum(qx, 0) ** 2 + np.maximum(qy, 0) ** 2 + np.maximum(qz, 0) ** 2) + np.minimum(np.maximum(np.maximum(qx, qy), qz), 0) - r
            return sl, out
        def smin(a, b, k): h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1); return b + (a - b) * h - k * h * (1 - h)
        order = [o for o in s.ops if o[0] == "+" or o[0] == "c+"] + [("-",) + c for c in getattr(s, "cuts", [])] + [("i",) + tuple(c) for c in getattr(s, "inner", [])] + [o for o in s.ops if o[0] in ("-", "c-")] + [o for o in s.ops if o[0] == "s"]
        for o in order:
            if o[0][0] == "c":
                _, x, y, r0, r1, z0, z1 = o; X, Y, Z = np.meshgrid(*[a.astype(np.float32) for a in ax], indexing="ij", sparse=True)
                r = r0 + (r1 - r0) * np.clip((Z - z0) / (z1 - z0), 0, 1); d = np.maximum(np.hypot(X - x, Y - y) - r, np.maximum(z0 - Z, Z - z1))
                F = smin(F, d, 0.08) if o[0] == "c+" else -smin(-F, d, 0.05)
            else:
                sl, d = box(*o[1:7], o[7]); F[sl] = smin(F[sl], d, 0.05) if o[0] in "+is" else -smin(-F[sl], d, 0.03)
        # wear: slow bulges, hand-worked lumps, fine pitting; more at the foot and along the tops
        def nz(cell, amp):
            m = np.maximum(4, np.ceil(n * s.vox / cell).astype(int) + 3); g = rng.standard_normal(m).astype(np.float32)
            z = [n[i] / (m[i] - 3) for i in range(3)]; c = np.meshgrid(*[np.arange(n[i]) / z[i] + 1 for i in range(3)], indexing="ij"); return nd.map_coordinates(g, c, order=1).astype(np.float32) * amp
        W = nz(0.9, 0.020) + nz(0.32, 0.0095) + nz(0.12, 0.0035)
        # patches where the plaster has fallen: 3 cm back, to the brick
        P = nz(1.5, 1.0) + nz(0.45, 0.45); Z = ax[2][None, None, :]; P = P + np.clip((0.7 - Z) / 0.7, 0, 1) * 0.55
        patch = np.clip((P - s.fall) / 0.16, 0, 1).astype(np.float32); s.patch = patch
        F = F + W + patch * 0.032
        if s.broken is not None: F = np.maximum(F, s.broken(ax, nz))
        return F, patch
    fall = 1.15; broken = None


def one(name="one", seed=1):
    d = D((-3.6, -3.1, -0.75), (3.6, 3.1, 3.75), seed=seed); d.room(-3.1 + T, 3.1 - T, -2.5 + T, 2.5 - T); d.door(-3.1 + T / 2, 0.9, "s"); d.win(-3.1 + T / 2, -1.1, "s"); d.win(0.4, 2.5 - T / 2, "e"); d.win(1.2, -2.5 + T / 2, "w", z=1.5, w=0.5, h=0.5, frame=False)
    d.fall = 1.0; return d


def two():
    d = D((-5.5, -4.3, -0.75), (5.5, 3.3, 3.75), seed=2); y0, y1 = -2.8 + T, 2.8 - T
    d.room(-5 + T, -0.3 - T / 2, y0, y1, beams="y", name="front"); d.room(-0.3 + T / 2, 5 - T, y0, y1, beams="y", name="back")
    d.door(-5 + T / 2, -0.6, "s"); d.door(-0.3, 1.2, "n", leaf=False); d.door(3.4, y1 + T / 2, "e"); d.win(-5 + T / 2, 1.3, "s"); d.win(-2.5, y1 + T / 2, "e"); d.win(1.2, y1 + T / 2, "e"); d.win(-2.4, y0 - T / 2, "w", z=1.4, w=0.6, h=0.6)
    d.stairs(-3.2, y0 - T - 0.55, 1, 0, 1.0, 0, 3.05); return d      # up the west side to the roof


def yard():
    d = D((-7.1, -7.6, -0.75), (7.1, 7.6, 4.0), vox=0.06, seed=3); X, Y = 6.5, 7.0; h = 2.35
    for a in ((-X, -X + T, -Y, Y), (-X, X, -Y, -Y + T), (-X, X, Y - T, Y)): d.add(*a, -0.7, h, 0.12)
    d.room(1.6, X - T, -Y + T, -0.2, name="hall"); d.room(1.6, X - T, 0.2, Y - T, name="sleep"); d.room(-3.6, 1.2, Y - T - 3.2, Y - T, h=2.5, beams="y", name="kitchen")
    d.door(1.6 - T / 2, -3.4, "s"); d.door(1.6 - T / 2, 2.0, "s"); d.door(-1.2, Y - T - 3.2 - T / 2, "w"); d.win(1.6 - T / 2, -5.2, "s"); d.win(1.6 - T / 2, -1.6, "s"); d.win(X - T / 2, -3.4, "n", z=1.5, w=0.6, h=0.55); d.win(X - T / 2, 3.4, "n", z=1.5, w=0.6, h=0.55)
    d.door(3.6, 0.0, "e", leaf=False); d.door(-X + T / 2, -1.0, "s", w=1.7, h=2.6); d.fall = 1.05; return d


def tall():
    d = D((-4.2, -4.8, -0.75), (4.2, 3.7, 6.8), seed=4); x0, x1, y0, y1 = -3.7 + T, 3.7 - T, -3.2 + T, 3.2 - T
    d.room(x0, x1, y0, y1, h=2.7, roof=False, beams=None, name="ground"); d.rooms.pop(); d.cuts.clear()
    d.room(x0, x1, y0, y1, h=2.7, roof=True, parapet=0, name="ground"); d.cuts.pop(); d.room(-0.4, x1, y0, y1, z0=3.0, h=2.55, name="upper")
    d.add(-3.7, -0.4, -3.2, 3.2, 2.7, 3.75); d.cuts.append((-3.7 + 0.28, -0.4 - T, -3.2 + 0.28, 3.2 - 0.28, 3.06, 6.5, 0.05))
    d.door(-3.7 + T / 2, 0.8, "s"); d.win(-3.7 + T / 2, -1.3, "s"); d.win(1.0, y1 + T / 2, "e"); d.win(x1 + T / 2, 0, "n", z=1.4, w=0.7, h=0.6)
    d.door(-0.4 - T / 2, 0.6, "s", z=3.0); d.win(-0.4 - T / 2, -1.5, "s", z=4.0); d.win(1.6, y1 + T / 2, "e", z=4.0); d.win(x1 + T / 2, -1.0, "n", z=4.0); d.win(1.6, y0 - T / 2, "w", z=4.0)
    d.stairs(2.4, -3.2 - 0.55, -1, 0, 1.0, 0, 3.05); d.cut(-2.55, -1.45, -3.7, -2.7, 3.06, 5); return d


def shed():
    d = D((-4.5, -3.1, -0.75), (4.5, 3.1, 3.6), seed=5); h = 2.6      # open to the south... its long side looks west in the plan
    d.room(-4 + T, 4 - T, -2.5 + T, 2.5 - T, h=h, parapet=0.2, name="shed"); d.cut(-3.4, -0.35, -3.2, -1.9, 0.06, 2.3, 0.08); d.cut(0.35, 3.4, -3.2, -1.9, 0.06, 2.3, 0.08); d.win(4 - T / 2, 0.3, "n", z=1.5, w=0.6, h=0.5, frame=False); d.fall = 0.8; return d


def ruin():
    d = D((-5, -4, -0.75), (5, 4, 3.4), seed=6)
    for a in ((-4.5, 4.5, -3.5, -3.5 + T), (-4.5, 4.5, 3.5 - T, 3.5), (-4.5, -4.5 + T, -3.5, 3.5), (4.5 - T, 4.5, -3.5, 3.5), (0.2, 0.2 + T, -3.5, 3.5)): d.add(*a, -0.7, 3.0)
    d.door(-4.5 + T / 2, 0.4, "s", leaf=False); d.door(0.4, -1.4, "n", leaf=False); d.win(-2, 3.5 - T / 2, "e", frame=False); d.win(2.4, -3.5 + T / 2, "w", frame=False); d.fall = 0.45
    def b(ax, nz): return ax[2][None, None, :] - (1.75 + nz(1.7, 0.75) + nz(0.4, 0.14))
    d.broken = b; d.rooms = [[-4, 0, -3, 3, 0, 3, "ruin"]]; return d


def main():
    """The commander's house: hall, guard room and stairs below; study (the intel), bedroom and a roof terrace above."""
    d = D((-6.9, -9.3, -0.75), (6.9, 9.3, 7.6), vox=0.06, seed=7); X, Y = 6.0, 8.5; h1, h2 = 3.0, 2.85; z2 = 3.3
    d.room(-X + T, 0.4, -Y + T, 1.2, h=h1, roof=False, name="hall"); d.room(0.4 + T, X - T, -Y + T, -2.6, h=h1, roof=False, name="store"); d.room(0.4 + T, X - T, -2.6 + T, 3.0, h=h1, roof=False, name="stairs")
    d.room(-X + T, 0.4, 1.2 + T, Y - T, h=h1, roof=False, name="guards"); d.room(0.4 + T, X - T, 3.0 + T, Y - T, h=h1, roof=False, name="kitchen")
    d.add(-X, X, -Y, Y, h1, z2 + 0.06)
    d.room(-X + T + 3.2, X - T, -Y + T, -2.2, z0=z2, h=h2, name="study"); d.room(-X + T + 3.2, X - T, -2.2 + T, 4.6, z0=z2, h=h2, name="landing"); d.room(-X + T + 3.2, X - T, 4.6 + T, Y - T, z0=z2, h=h2, name="bedroom")
    d.add(-X, -X + 0.32, -Y, Y, z2, z2 + 1.0); d.add(-X, -X + T + 3.2, -Y, -Y + 0.32, z2, z2 + 1.0); d.add(-X, -X + T + 3.2, Y - 0.32, Y, z2, z2 + 1.0)
    w = T / 2
    d.door(-X + w, -1.6, "s", w=1.5, h=2.3); d.door(0.4 + w, -0.4, "n", leaf=False); d.door(-2.4, 1.2 + w, "e"); d.door(0.4 + w, -5.4, "n"); d.door(2.2, 3.0 + w, "e", leaf=False); d.door(X - w, 5.6, "n"); d.door(0.4 + w, 6.4, "n", leaf=False)
    for y in (-6.6, -4.0, 3.2, 6.4): d.win(-X + w, y, "s", z=1.05)
    d.win(-3, -Y + w, "w", z=1.05); d.win(3.4, -Y + w, "w", z=1.5, w=0.6, h=0.6); d.win(-3, Y - w, "e", z=1.05); d.win(3.4, Y - w, "e", z=1.05)
    # the stairwell: up the north wall, through the floor above
    d.stairs(X - T - 0.85, -0.8, 0, 1, 1.65, 0.06, z2 + 0.06, solid=True); d.inner = []; d.cut(X - T - 1.7, X - T, -0.95, 3.5, 2.0, z2 + 0.2, 0.02)
    d.beams = [((b[0], X - T - 1.75) + tuple(b[2:]) if abs(b[2] - (-2.6 + T)) < 0.01 and b[4] < 3.2 else b) for b in d.beams]      # (no poles across the stairwell)
    xw = -X + T + 3.2 - w
    d.door(xw, 0.2, "s", z=z2); d.door(1.4, -2.2 + w, "w", z=z2); d.door(1.4, 4.6 + w, "e", z=z2)
    d.win(xw, -5.2, "s", z=z2 + 1.0); d.win(xw, 3.0, "s", z=z2 + 1.0); d.win(xw, 6.6, "s", z=z2 + 1.0); d.win(2.4, -Y + w, "w", z=z2 + 1.0); d.win(X - w, -5.2, "n", z=z2 + 1.0); d.win(2.4, Y - w, "e", z=z2 + 1.0); d.win(X - w, 3.7, "n", z=z2 + 1.0)
    d.fall = 1.35; return d


def barracks():
    d = D((-7.1, -3.6, -0.75), (7.1, 3.6, 3.9), vox=0.055, seed=8); x0, x1 = -6.5 + T, 6.5 - T
    d.room(x0, 1.6, -3 + T, 3 - T, name="bunks", h=2.8); d.room(1.6 + T, x1, -3 + T, 3 - T, name="armoury", h=2.8)
    d.door(-3.4, -3 + T / 2, "w"); d.door(4.2, -3 + T / 2, "w"); d.door(1.6 + T / 2, 1.3, "n"); d.door(-6.5 + T / 2, 1.0, "s"); d.win(-5.2, -3 + T / 2, "w"); d.win(-0.8, -3 + T / 2, "w"); d.win(-4.2, 3 - T / 2, "e", z=1.4, h=0.6); d.win(-0.6, 3 - T / 2, "e", z=1.4, h=0.6); d.fall = 1.2; return d


def store():
    d = D((-5.1, -3.6, -0.75), (5.1, 3.6, 3.9), seed=9); d.room(-4.5 + T, 4.5 - T, -3 + T, 3 - T, name="cache", h=2.8)
    d.door(-4.5 + T / 2, 0, "s", w=1.9, h=2.35); d.win(-1.5, -3 + T / 2, "w", z=1.7, h=0.5); d.win(2, 3 - T / 2, "e", z=1.7, h=0.5); d.door(1.8, -3 + T / 2, "w"); return d


def wall_hi(seed=10):      # 8 m of the compound's outer wall; its south side is the outside
    d = D((-0.75, -4.0, -1.6), (0.75, 4.0, 4.3), seed=seed); d.add(-0.36, 0.36, -4.6, 4.6, -1.9, 3.6, 0.14); d.add(-0.47, 0.47, -4.6, 4.6, -1.9, 0.5, 0.2); d.fall = 0.95
    d.broken = lambda ax, nz: ax[2][None, None, :] - (3.55 + nz(1.3, 0.10) + nz(0.35, 0.05)); return d


def wall_mid(seed=11):      # 6 m of garden wall, 2 m
    d = D((-0.65, -3.0, -1.0), (0.65, 3.0, 2.6), seed=seed); d.add(-0.24, 0.24, -3.6, 3.6, -1.3, 2.1, 0.12); d.add(-0.31, 0.31, -3.6, 3.6, -1.3, 0.35, 0.16); d.fall = 0.85
    d.broken = lambda ax, nz: ax[2][None, None, :] - (2.0 + nz(1.5, 0.13) + nz(0.35, 0.05)); return d


def wall_low(seed=12):      # 5 m, chest high to a kneeling man
    d = D((-0.6, -2.5, -1.0), (0.6, 2.5, 1.6), seed=seed); d.add(-0.23, 0.23, -3, 3, -1.3, 1.2, 0.12); d.fall = 0.7
    d.broken = lambda ax, nz: ax[2][None, None, :] - (1.08 + nz(1.1, 0.12) + nz(0.3, 0.05)); return d


def tower():      # a corner tower: round, leaning in, a fighting top reached by a ladder inside the wall
    d = D((-3.2, -3.2, -1.6), (3.2, 3.2, 6.6), vox=0.055, seed=13); d.cyl(0, 0, 2.75, 2.3, -1.9, 6.0); d.cyl(0, 0, 1.92, 1.92, 4.7, 7.0, "-"); d.fall = 1.0
    for x, y in ((-2.2, 0), (0, -2.2), (0, 2.2)): d.cut(x - 0.6, x + 0.6, y - 0.4, y + 0.4, 5.35, 7)
    d.cut(1.5, 2.8, -0.55, 0.55, 4.76, 7); d.ladders.append([2.55, 0, 0, 4.76, 0]); return d


def gate():      # the way in: two thick piers and a beam over; the leaves are props
    d = D((-1.4, -4.6, -1.6), (1.4, 4.6, 5.2), seed=14); d.add(-0.9, 0.9, -4.2, -2.0, -1.9, 4.5, 0.16); d.add(-0.9, 0.9, 2.0, 4.2, -1.9, 4.5, 0.16); d.add(-0.7, 0.7, -2.6, 2.6, 3.4, 4.5, 0.12); d.fall = 1.1; return d


def var(f, seed, fall=None):
    d = f(seed); d.fall = fall or d.fall; return d


DESIGNS = {"one": one, "two": two, "yard": yard, "tall": tall, "shed": shed, "ruin": ruin, "main": main, "barracks": barracks, "store": store, "wall_hi_a": wall_hi, "wall_hi_b": lambda: var(wall_hi, 21, 0.7), "wall_hi_c": lambda: var(wall_hi, 31, 1.2),
           "wall_mid_a": wall_mid, "wall_mid_b": lambda: var(wall_mid, 22, 0.6), "wall_low_a": wall_low, "wall_low_b": lambda: var(wall_low, 23, 0.5), "tower": tower, "gate": gate}


def make(n):
    t = time.time(); d = DESIGNS[n](); F, p = d.solve()
    np.savez(OUT + n + ".npz", F=np.clip(F / d.vox, -3, 3).astype(np.float16), patch=(p * 255).astype(np.uint8), lo=d.lo, vox=d.vox, rooms=np.array([r[:6] for r in d.rooms], np.float32).reshape(-1, 6), beams=np.array([list(b[:5]) + [b[5] == "y"] for b in d.beams], np.float32).reshape(-1, 6))
    return n, dict(doors=d.doors, windows=d.windows, rooms=d.rooms, ladders=d.ladders, ramps=d.ramps), "%s: %s, %.0f s" % (n, F.shape, time.time() - t)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True); want = sys.argv[1:] or list(DESIGNS); J = ROOT + "/Tools/Seal/houses.json"; info = json.load(open(J)) if os.path.exists(J) else {}
    with ProcessPoolExecutor(6) as ex:
        for n, i, msg in ex.map(make, want): info[n] = i; print(msg, flush=True)
    json.dump(info, open(J, "w"), indent=0)
