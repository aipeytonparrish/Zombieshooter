"""Houses one can walk about in, drawn as plans: straight walls, real rooms, doors and windows through them, stairs (the lake's headquarters, the hospital).

    blender -b --factory-startup --python Tools/World/rooms.py -- [name ...]   ->  Saved/Blender/Seal/<name>.fbx and Tools/World/rooms.json

Metres; the middle of the plan is the pivot, the ground is z 0. Slots (named for what they are; assets.json says which surface each is):
Out, In, Dado, Floor, Ceil, Roof, Frame, Door, Glass, Trim. Vertex red = near the foot of a wall.
rooms.json: for each, its rooms [x0, y0, x1, y1, z, name], doors [x, y, z, yaw, w], windows, ramps [x0, y0, z0, x1, y1, z1, w].
"""
import json, math, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"
SLOTS = ["Out", "In", "Dado", "Floor", "Ceil", "Roof", "Frame", "Door", "Glass", "Trim"]
T, TI = 0.34, 0.16      # an outer wall, an inner one


class House:
    def __init__(s, name): s.name = name; s.v, s.f, s.uv, s.sl, s.c = [], [], [], [], []; s.rooms, s.doors, s.windows, s.ramps = [], [], [], []

    def quad(s, P, slot, z0=0.0):
        """Four corners, anticlockwise as seen from outside; laid by the metre along the wall and up it (from z0: each storey's paint begins at its floor)."""
        (ax, ay, az), (bx, by, bz), (cx, cy, cz), _ = P; u = (bx - ax, by - ay, bz - az); w = (cx - ax, cy - ay, cz - az)
        n = [abs(u[1] * w[2] - u[2] * w[1]), abs(u[2] * w[0] - u[0] * w[2]), abs(u[0] * w[1] - u[1] * w[0])]; k = n.index(max(n)); i = len(s.v)
        s.v += P; s.f.append((i, i + 1, i + 2, i + 3)); s.sl.append(SLOTS.index(slot))
        for p in P:
            s.uv.append((p[1], p[2] - z0) if k == 0 else (p[0], p[2] - z0) if k == 1 else (p[0], p[1])); s.c.append((max(0., min(1., 1 - (p[2] - z0) / .5)) if k < 2 else 0., 0, .5, 1))

    def box(s, x0, y0, z0, x1, y1, z1, slot, skip="", fl=0.0):
        """slot: one name, or a dict of sides (+x -x +y -y +z -z, * for the rest)."""
        g = (lambda k: slot) if isinstance(slot, str) else (lambda k: slot.get(k, slot.get("*")))
        for k, P in {"+x": [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], "-x": [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)], "+y": [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)],
                     "-y": [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], "+z": [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], "-z": [(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)]}.items():
            if k not in skip.split() and g(k): s.quad(P, g(k), fl)

    def wall(s, along, at, a, b, z, h, holes=(), pos="In", neg="In", t=TI):
        """A wall along x or y at the other coordinate, from a to b, standing on z, h high. holes: ("d", u, w, h) doors, ("o", ...) openings without a leaf,
        ("w", u, w, sill, h) windows. pos / neg: what its two sides are (the side toward greater y or x, and the other)."""
        H = [(q[1] - q[2] / 2, q[1] + q[2] / 2, 0.0, q[3]) if q[0] in "do" else (q[1] - q[2] / 2, q[1] + q[2] / 2, q[3], q[3] + q[4]) for q in holes]; P = lambda u, d, zz: (u, at + d, z + zz) if along == "x" else (at + d, u, z + zz)
        us = sorted({a, b, *[q[0] for q in H], *[q[1] for q in H]}); zs = sorted({0.0, h, *[q[2] for q in H], *[q[3] for q in H]}); d = t / 2; up = (lambda A: A) if along == "x" else (lambda A: A[::-1])
        for u0, u1 in zip(us, us[1:]):
            for z0, z1 in zip(zs, zs[1:]):
                if any(q[0] - 1e-6 <= u0 and u1 <= q[1] + 1e-6 and q[2] - 1e-6 <= z0 and z1 <= q[3] + 1e-6 for q in H): continue
                s.quad(up([P(u1, d, z0), P(u0, d, z0), P(u0, d, z1), P(u1, d, z1)]), pos, z); s.quad(up([P(u0, -d, z0), P(u1, -d, z0), P(u1, -d, z1), P(u0, -d, z1)]), neg, z)
        for u, sgn in ((a, -1), (b, 1)):      # its two ends
            A = [P(u, d, 0), P(u, -d, 0), P(u, -d, h), P(u, d, h)]; s.quad(up(A if sgn < 0 else A[::-1]), "Trim", z)
        for q, (u0, u1, z0, z1) in zip(holes, H):      # the sides of the holes, their frames, leaves and panes
            s.quad(up([P(u0, -d, z0), P(u0, d, z0), P(u0, d, z1), P(u0, -d, z1)]), "Trim", z); s.quad(up([P(u1, d, z0), P(u1, -d, z0), P(u1, -d, z1), P(u1, d, z1)]), "Trim", z)
            s.quad(up([P(u0, -d, z1), P(u0, d, z1), P(u1, d, z1), P(u1, -d, z1)]), "Trim", z)
            bar = lambda a0, a1, b0, b1, d0, d1, sl: s.box(*[min(m, n) for m, n in zip(P(a0, d0, b0), P(a1, d1, b1))], *[max(m, n) for m, n in zip(P(a0, d0, b0), P(a1, d1, b1))], sl, fl=z)
            e = d + .02
            if q[0] in "do":
                for A in ((u0, u0 + .06, z0, z1), (u1 - .06, u1, z0, z1), (u0, u1, z1 - .06, z1)): bar(*A, -e, e, "Frame")
                x, y, _ = P((u0 + u1) / 2, 0, 0); sg = -1 if at < 0 else 1
                if q[0] == "d" and u1 - u0 < 1.45: bar(u0 + .06, u0 + .105, z0 + .01, z1 - .07, sg * e, sg * (e + u1 - u0 - .14), "Door"); bar(u0 + .105, u0 + .15, 1.0, 1.04, sg * (e + u1 - u0 - .3), sg * (e + u1 - u0 - .2), "Trim")      # (it stands open, into the room)
                s.doors.append([x, y, z, 90 if along == "x" else 0, u1 - u0, q[0] == "d"])
            else:
                s.quad(up([P(u0, d, z0), P(u0, -d, z0), P(u1, -d, z0), P(u1, d, z0)]), "Trim", z); n = max(1, round((u1 - u0) / .8))
                for k in range(n + 1): c = u0 + (u1 - u0 - .05) * k / n; bar(c, c + .05, z0, z1, -.03, .03, "Frame")
                for c in (z0, z1 - .05, z0 + (z1 - z0) * .7): bar(u0, u1, c, c + .05, -.028, .028, "Frame")
                bar(u0 - .05, u1 + .05, z0 - .05, z0, -e - .04, e + .04, "Trim"); G = [P(u0, 0, z0), P(u1, 0, z0), P(u1, 0, z1), P(u0, 0, z1)]; s.quad(up(G), "Glass"); x, y, _ = P((u0 + u1) / 2, 0, 0)
                s.windows.append([x, y, z + z0, 90 if along == "x" else 0, u1 - u0, z1 - z0])

    def slab(s, x0, y0, x1, y1, z, t=.25, top="Floor", under="Ceil", holes=()):
        """A floor whose top is at z; holes: (x0, y0, x1, y1)."""
        xs = sorted({x0, x1, *[v for q in holes for v in (q[0], q[2])]}); ys = sorted({y0, y1, *[v for q in holes for v in (q[1], q[3])]})
        for a, b in zip(xs, xs[1:]):
            for c, d in zip(ys, ys[1:]):
                if any(q[0] - 1e-6 <= a and b <= q[2] + 1e-6 and q[1] - 1e-6 <= c and d <= q[3] + 1e-6 for q in holes): continue
                s.quad([(a, c, z), (b, c, z), (b, d, z), (a, d, z)], top); s.quad([(a, d, z - t), (b, d, z - t), (b, c, z - t), (a, c, z - t)], under)
        for a, c, b, d in holes: s.quad([(a, c, z - t), (b, c, z - t), (b, c, z), (a, c, z)][::-1], "Trim"); s.quad([(b, d, z - t), (a, d, z - t), (a, d, z), (b, d, z)][::-1], "Trim"); s.quad([(a, d, z - t), (a, c, z - t), (a, c, z), (a, d, z)][::-1], "Trim"); s.quad([(b, c, z - t), (b, d, z - t), (b, d, z), (b, c, z)][::-1], "Trim")

    def stair(s, x, y, dx, dy, w, z0, z1, run=.28, rail=True):
        n = round((z1 - z0) / .18); r = (z1 - z0) / n
        for i in range(n):
            a, b = i * run, (i + 1) * run; X = sorted((x + dx * a - abs(dy) * w / 2, x + dx * b + abs(dy) * w / 2)); Y = sorted((y + dy * a - abs(dx) * w / 2, y + dy * b + abs(dx) * w / 2)); s.box(X[0], Y[0], max(z0, z0 + r * i - .25), X[1], Y[1], z0 + r * (i + 1), {"+z": "Floor", "*": "Trim"})
        L = n * run; s.ramps.append([x - dx * run, y - dy * run, z0, x + dx * L, y + dy * L, z1, w]); return L

    def rail(s, pts, z, h=1.0):
        """A banister along a line of points."""
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            L = math.hypot(bx - ax, by - ay); n = max(1, round(L / .9))
            for zz in (h * .5, h): s.box(min(ax, bx) - .025, min(ay, by) - .025, z + zz - .05, max(ax, bx) + .025, max(ay, by) + .025, z + zz, "Frame")
            for k in range(n + 1): x, y = ax + (bx - ax) * k / n, ay + (by - ay) * k / n; s.box(x - .025, y - .025, z, x + .025, y + .025, z + h, "Frame")

    def room(s, x0, y0, x1, y1, z, name): s.rooms.append([x0, y0, x1, y1, z, name])

    def shell(s, W, D, z, h, south=(), north=(), west=(), east=(), inside="In"):
        """The four outer walls of a storey W by D round the middle; holes by their place along x (south, north) or y (west, east)."""
        x, y = W / 2 - T / 2, D / 2 - T / 2
        s.wall("x", -y, -W / 2, W / 2, z, h, south, inside, "Out", T); s.wall("x", y, -W / 2, W / 2, z, h, north, "Out", inside, T); s.wall("y", -x, -D / 2 + T, D / 2 - T, z, h, west, inside, "Out", T); s.wall("y", x, -D / 2 + T, D / 2 - T, z, h, east, "Out", inside, T)

    def gable(s, W, D, z, rise, over=.5):
        """A pitched roof, its ridge along x."""
        a, b = W / 2 + over, D / 2 + over; k = rise * over / (D / 2); zz = z - k
        s.quad([(-a, -b, zz), (a, -b, zz), (a, 0, z + rise), (-a, 0, z + rise)], "Roof"); s.quad([(a, b, zz), (-a, b, zz), (-a, 0, z + rise), (a, 0, z + rise)], "Roof")
        s.quad([(-a, 0, z + rise - .06), (a, 0, z + rise - .06), (a, -b, zz - .06), (-a, -b, zz - .06)], "Trim"); s.quad([(a, 0, z + rise - .06), (-a, 0, z + rise - .06), (-a, b, zz - .06), (a, b, zz - .06)], "Trim")
        s.box(-W / 2, -D / 2, z - .25, W / 2, D / 2, z, "Out", "+z -z")      # (the edge of the last ceiling, all round)
        for x, sg in ((-W / 2, -1), (W / 2, 1)):
            A = [(x, -D / 2, z), (x, D / 2, z), (x, 0, z + rise), (x, 0, z + rise)]; s.quad(A if sg > 0 else [A[1], A[0], A[2], A[3]], "Out")

    def flat(s, W, D, z, par=.55):
        """A flat roof with a parapet; z: the top of the walls under it."""
        s.slab(-W / 2, -D / 2, W / 2, D / 2, z + .25, .25, "Roof", "Ceil"); t = .25
        for a in ((-W / 2, -D / 2, W / 2, -D / 2 + t), (-W / 2, D / 2 - t, W / 2, D / 2), (-W / 2, -D / 2 + t, -W / 2 + t, D / 2 - t), (W / 2 - t, -D / 2 + t, W / 2, D / 2 - t)): s.box(a[0], a[1], z, a[2], a[3], z + .25 + par, {"+z": "Trim", "*": "Out"}, "-z")
        for sg in (-1, 1): s.box(-W / 2 - .12, sg * D / 2 - .12, z - .05, W / 2 + .12, sg * D / 2 + .12, z + .18, "Trim"); s.box(sg * W / 2 - .12, -D / 2, z - .05, sg * W / 2 + .12, D / 2, z + .18, "Trim")

    def write(s):
        import bpy, numpy as np
        bpy.ops.wm.read_factory_settings(use_empty=True); V = np.array(s.v); F = np.array(s.f); me = bpy.data.meshes.new(s.name); me.from_pydata([tuple(v) for v in V * [1, -1, 1]], [], [tuple(f[::-1]) for f in F]); used = sorted(set(s.sl))
        for i in used: me.materials.append(bpy.data.materials.new(SLOTS[i]))
        me.polygons.foreach_set("material_index", np.array([used.index(i) for i in s.sl], np.int32)); uv = np.array(s.uv).reshape(-1, 4, 2)[:, ::-1].reshape(-1, 2); co = np.array(s.c).reshape(-1, 4, 4)[:, ::-1].reshape(-1, 4)
        me.uv_layers.new(name="UV").data.foreach_set("uv", uv.astype(np.float32).ravel()); me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", co.astype(np.float32).ravel())
        ob = bpy.data.objects.new("SM_" + s.name, me); bpy.context.scene.collection.objects.link(ob); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=OUT + s.name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False); print("MADE", s.name, len(F) * 2, "tris", flush=True)


W = lambda *us, w=1.3, sill=.95, h=1.35: [("w", u, w, sill, h) for u in us]; DR = lambda u, w=1.15, h=2.1: ("d", u, w, h)


def lk_hq():
    """The headquarters: 20 by 12 m, two storeys, a passage down the middle of each, the chief's office upstairs."""
    s = House("lk_hq"); X, Y, h, f2 = 20, 12, 3.0, 3.25; ix, iy = X / 2 - T, Y / 2 - T; cw = 1.1      # (half the passage)
    s.slab(-X / 2, -Y / 2, X / 2, Y / 2, .06, .5)
    s.shell(X, Y, .06, h + .19, W(-7.6, -5, 0, 5, 7.6), W(-7.6, -5, 0, 5), [("d", 0, 1.5, 2.2)], [("d", 0, 1.5, 2.2)], "Dado")
    for z, up in ((.06, 0), (f2, 1)):
        hh = h + .19 if not up else h
        s.wall("x", -cw, -ix, ix, z, hh, [DR(-6.5), DR(0), DR(6.5)], "Dado", "Dado"); s.wall("x", cw, -ix, ix, z, hh, [DR(-6.5), DR(0), ("o", 8.7 if not up else 3.25, 1.5, 2.2)], "Dado", "Dado")
        for x in (-3.2, 3.2): s.wall("y", x, -iy, -cw - TI / 2, z, hh, [], "Dado", "Dado"); s.wall("y", x if x < 0 else 2.4, cw + TI / 2, iy, z, hh, [], "Dado", "Dado")
        for n, (a, b) in enumerate(((-ix, -3.3), (-3.1, 3.1), (3.3, ix))): s.room(a, -iy, b, -cw, z, "s%d%d" % (up, n)); s.room(2.5 if n == 2 else a, cw, 2.3 if n == 1 else b, iy, z, "n%d%d" % (up, n) if n < 2 else "stair%d" % up)
        s.room(-ix, -cw, ix, cw, z, "hall%d" % up)
    A = 8.4; L = 18 * .26; s.stair(A, iy - .8, -1, 0, 1.5, .06, f2, .26); hole = (A - L, iy - 1.6, A + .05, iy);      # (1.3 m of floor before the first step and after the last)
    s.slab(-X / 2, -Y / 2, X / 2, Y / 2, f2, .2, holes=[hole]); s.rail([(A + .1, iy - .05), (A + .1, iy - 1.65), (A - L + .1, iy - 1.65)], f2)
    s.shell(X, Y, f2, h, W(-7.6, -5, 0, 5, 7.6), W(-7.6, -5, 0, 5, 7.6), W(0, w=1.1), W(0, w=1.1), "Dado"); s.slab(-X / 2, -Y / 2, X / 2, Y / 2, f2 + h + .2, .2, "Trim"); s.gable(X, Y, f2 + h + .2, 2.4)
    s.box(-X / 2 - 1.5, -1.5, -.3, -X / 2, 1.5, .06, "Trim"); s.box(X / 2, -1.5, -.3, X / 2 + 1.5, 1.5, .06, "Trim"); s.box(-X / 2 - 1.6, -1.6, 2.6, -X / 2, 1.6, 2.72, {"*": "Trim", "+z": "Roof"}); return s


def lk_barrack():
    """A barrack one can go into: 26 by 10 m, a long room of bunks, a washroom, and a room for its officer at the far end."""
    s = House("lk_barrack"); X, Y, h = 26, 10, 3.0; ix, iy = X / 2 - T, Y / 2 - T; z = .06; s.slab(-X / 2, -Y / 2, X / 2, Y / 2, z, .5)
    s.shell(X, Y, z, h, W(-10.5, -7.5, -4.5, -1.5, 1.5, 4.5, 10), W(-10.5, -7.5, -4.5, -1.5, 1.5, 4.5, 10), [("d", 0, 1.5, 2.2)], [("d", -2.6, 1.2, 2.1)], "Dado")
    s.wall("y", 6.6, -iy, iy, z, h, [DR(0)], "Dado", "Dado"); s.wall("x", 0.9, 6.6 + TI / 2, ix, z, h, [DR(8.2)], "Dado", "Dado"); s.room(-ix, -iy, 6.5, iy, z, "bunks"); s.room(6.7, -iy, ix, .8, z, "officer"); s.room(6.7, 1, ix, iy, z, "wash")
    s.slab(-X / 2, -Y / 2, X / 2, Y / 2, z + h + .2, .2, "Trim"); s.gable(X, Y, z + h + .2, 2.2); s.box(-X / 2 - 1.5, -1.5, -.3, -X / 2, 1.5, .06, "Trim"); return s


def lk_radio():
    """The signals hut: 9 by 7 m, the sets in front, a small office behind."""
    s = House("lk_radio"); X, Y, h = 9, 7, 2.8; ix, iy = X / 2 - T, Y / 2 - T; z = .06; s.slab(-X / 2, -Y / 2, X / 2, Y / 2, z, .5)
    s.shell(X, Y, z, h, W(-2.2, 2.6, w=1.1), W(-2.2, 2.6, w=1.1), [DR(0, 1.25)], W(0, w=1.1), "Dado"); s.wall("y", 1.2, -iy, iy, z, h, [DR(1.4)], "Dado", "Dado"); s.room(-ix, -iy, 1.1, iy, z, "sets"); s.room(1.3, -iy, ix, iy, z, "office"); s.flat(X, Y, z + h, .25); return s


def hp_main():
    """The hospital: 54 by 24 m, two storeys; a hall at the front door, a passage down the middle with wards and theatres off it, a stair at each end."""
    s = House("hp_main"); X, Y, h, f2 = 54, 24, 3.4, 3.65; ix, iy = X / 2 - T, Y / 2 - T; cw = 1.5; z = .06; L = 20 * .26; A = ix - 1.3; XN = 19.0      # (the stairs: 1.3 m of floor before the first step, 1.2 m after the last)
    s.slab(-X / 2, -Y / 2, X / 2, Y / 2, z, .5)
    xs = [-ix, -20.5, -13.5, -5.5, 5.5, 13.5, 20.5, ix]; xn = [-ix, -XN, *xs[2:6], XN, ix]; side_ = {"s": xs, "n": xn}; win = [-23.5, -17, -11.2, -7.8, 7.8, 11.2, 17, 23.5]; mid = [(a + b) / 2 for a, b in zip(xs, xs[1:])]
    s.shell(X, Y, z, h + .19, W(*win, w=1.6) + [("o", 0, 3.2, 2.6)], W(*win, w=1.6) + W(-3, 3, w=1.6), [("d", 0, 1.8, 2.3)], [("d", 0, 1.8, 2.3)], "Dado")
    s.shell(X, Y, f2, h, W(*win, -3, 0, 3, w=1.6), W(*win, -3, 0, 3, w=1.6), W(0, w=1.6), W(0, w=1.6), "Dado")
    for zz, up in ((z, 0), (f2, 1)):
        hh = h + .19 if not up else h
        for side, y in (("s", -cw), ("n", cw)):      # (below, the hall in front of the stairs' passage is open to it)
            xs = side_[side]; mid = [(a + b) / 2 for a, b in zip(xs, xs[1:])]
            holes = [DR(m, 1.5 if n in (2, 4) else 1.2) for n, m in enumerate(mid) if not (side == "s" and n == 3 and not up)]
            if side == "s" and not up: holes.append(("o", 0, 8, 2.9))
            if side == "n": holes = [q for q in holes if abs(q[1] - mid[0]) > .1 and abs(q[1] - mid[6]) > .1] + [("o", sg * (A if not up else XN + .95), 1.7, 2.4) for sg in (-1, 1)]
            s.wall("x", y, -ix, ix, zz, hh, holes, "Dado", "Dado")
            for n, x in enumerate(xs[1:-1]): s.wall("y", x, *((-iy, -cw - TI / 2) if side == "s" else (cw + TI / 2, iy)), zz, hh, [DR(-7.5 if side == "s" else 7.5, 1.2)] if n in (1, 4) else [], "Dado", "Dado")
            for n, (a, b) in enumerate(zip(xs, xs[1:])): s.room(a + .1, *((-iy, b - .1, -cw) if side == "s" else (cw, b - .1, iy)), zz, ("hall" if side == "s" and n == 3 and not up else "stair%d%d" % (up, n) if side == "n" and n in (0, 6) else "%s%d%d" % (side, up, n)))
        s.room(-ix, -cw, ix, cw, zz, "pass%d" % up)
    holes = []
    for sg in (-1, 1): x = sg * A; s.stair(x, iy - 1.0, -sg, 0, 1.8, z, f2, .26); a = sorted((x, x - sg * L)); holes.append((a[0], iy - 1.95, a[1], iy)); s.rail([(x + sg * .05, iy - .05), (x + sg * .05, iy - 2.0), (x - sg * (L - .1), iy - 2.0)], f2)
    s.slab(-X / 2, -Y / 2, X / 2, Y / 2, f2, .2, holes=holes); s.flat(X, Y, f2 + h, .7)
    s.box(-4.5, -Y / 2 - 4.5, 3.0, 4.5, -Y / 2, 3.3, {"*": "Trim", "-z": "Ceil"}); [s.box(x - .18, -Y / 2 - 4.3, 0, x + .18, -Y / 2 - 3.94, 3.0, "Trim") for x in (-4.1, 4.1)]; return s


ALL = [lk_hq, lk_barrack, lk_radio, hp_main]
if __name__ == "__main__":
    want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; J = {}; H = [f() for f in ALL]
    r = lambda q: [round(v, 3) if isinstance(v, float) else v for v in q]
    json.dump({s.name: dict(rooms=[r(q) for q in s.rooms], doors=[r(q) for q in s.doors], windows=[r(q) for q in s.windows], ramps=[r(q) for q in s.ramps]) for s in H}, open(ROOT + "/Tools/World/rooms.json", "w"), indent=0)
    for s in H:
        if not want or s.name in want: s.write()
