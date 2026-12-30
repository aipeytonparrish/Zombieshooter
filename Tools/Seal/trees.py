# Our own trees: grown branch by branch, no two of a kind alike. The wood is one mesh (a man walks into it), the leaves another
# (he does not). Leaves are cards wearing the sprig sheets (leaf_sheet.py), their light taken from the shape of the whole crown.
#   blender -b --factory-startup --python Tools/Seal/trees.py -- [name ...]       writes Saved/Blender/Seal/tr_<name>.fbx and tr_<name>_l.fbx
import bpy, json, math, os, sys
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"
want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
unit = lambda v: v / max(np.linalg.norm(v), 1e-9)


class Tree:
    def __init__(self, seed, bark_tiles, sheet):
        self.r = np.random.default_rng(seed); self.co, self.tri, self.uv = [], [], []; self.tips = []; self.bt = bark_tiles; self.cards = json.load(open(OUT + sheet + ".json")); self.lc, self.lt, self.lu, self.ln, self.lv = [], [], [], [], []

    def tube(self, pts, rad, sides, flare=0.0):
        """A limb: rings along a line, the bark wrapped a whole number of times round it."""
        pts = np.asarray(pts); n = len(pts); base = sum(len(c) for c in self.co); wraps = max(1, round(2 * math.pi * rad[0] * self.bt)); u0 = self.r.uniform(0, 5); run = 0.0
        t = unit(pts[1] - pts[0]); a = unit(np.cross(t, [0.3, 0.2, 1.0] if abs(t[2]) < 0.9 else [1.0, 0.1, 0])); rows = []; uvs = []
        for i in range(n):
            t = unit(pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]); a = unit(a - t * a.dot(t)); b = np.cross(t, a)
            if i: run += np.linalg.norm(pts[i] - pts[i - 1])
            th = np.linspace(0, 2 * math.pi, sides + 1); lump = 1 + (0.10 * np.sin(3 * th + run * 2.1 + u0) + 0.07 * np.sin(5 * th - run * 3.3)) * (rad[i] > 0.05)
            if flare: lump = lump * (1 + flare * math.exp(-run / 0.28) * (1 + 0.5 * np.sin(4 * th + u0)))
            rows.append(pts[i] + (np.cos(th)[:, None] * a + np.sin(th)[:, None] * b) * (rad[i] * lump)[:, None]); uvs.append(np.stack([th / (2 * math.pi) * wraps / self.bt + u0, np.full(sides + 1, run)], -1))
        k = sides + 1; self.co.append(np.concatenate(rows)); self.uv.append(np.concatenate(uvs)); q = [(base + i * k + j, base + i * k + j + 1, base + (i + 1) * k + j + 1, base + (i + 1) * k + j) for i in range(n - 1) for j in range(sides)]
        self.tri += [t_ for a_, b_, c_, d_ in q for t_ in ((a_, b_, c_), (a_, c_, d_))]

    def limb(self, at, way, length, r0, r1, wander, up, steps):
        """A line that wanders and turns to the light."""
        p = [np.asarray(at, float)]; d = unit(np.asarray(way, float)); s = length / steps
        for _ in range(steps):
            d = unit(d + self.r.normal(0, wander, 3) + np.array([0, 0, up]) * s); p.append(p[-1] + d * s)
        f = np.linspace(0, 1, steps + 1) ** 0.8; return np.array(p), r0 + (r1 - r0) * f

    def at(self, pts, f):
        x = f * (len(pts) - 1); i = min(int(x), len(pts) - 2); return pts[i] + (pts[i + 1] - pts[i]) * (x - i), unit(pts[i + 1] - pts[i])

    def off(self, d, angle, turn):
        a = unit(np.cross(d, [0.0, 0.0, 1.0] if abs(d[2]) < 0.95 else [1.0, 0, 0])); b = np.cross(d, a); s = a * math.cos(turn) + b * math.sin(turn); return unit(d * math.cos(angle) + s * math.sin(angle))

    def twigs(self, pts, rad, count, length, spread, size, lo=0.25, wood=True):
        """The last shoots on a limb, each with its sprigs."""
        turn = self.r.uniform(0, 6.28)
        for i in range(count):
            f = lo + (1 - lo) * (i + self.r.uniform(0.2, 0.9)) / count; p, d = self.at(pts, min(f, 0.999)); turn += 2.4 + self.r.normal(0, 0.3); w = self.off(d, self.r.uniform(*spread), turn); L = length * self.r.uniform(0.6, 1.25)
            q, r_ = self.limb(p, w, L, min(rad[-1] * 1.2, 0.012), 0.004, 0.16, 0.25, 3)
            if wood: self.tube(q, r_, 3)
            for f_ in (0.35, 0.7, 1.0): self.tips.append((*self.at(q, f_ * 0.999), size * self.r.uniform(0.75, 1.2)))

    def leaf(self, drop=0.0, droop=0.25):
        """The sprigs: folded cards, turned every way, lit as one crown."""
        if not self.tips: return
        P = np.array([t[0] for t in self.tips]); mid = np.array([P[:, 0].mean(), P[:, 1].mean(), np.percentile(P[:, 2], 35)]); ext = np.maximum(P.std(0), 0.3)
        for p, d, s in self.tips:
            if self.r.random() < drop: continue
            u0, v0, u1, v1, st = self.cards[self.r.integers(len(self.cards))]; way = unit(self.off(d, self.r.uniform(0.2, 0.9), self.r.uniform(0, 6.28)) + np.array([0, 0, -droop])); side = unit(np.cross(way, self.r.normal(0, 1, 3))); nrm = np.cross(side, way)
            H = s; k = H / (v1 - v0); wl, wr = (st - u0) * k, (u1 - st) * k; b = sum(len(c) for c in self.lc); fold = self.r.uniform(0.12, 0.3); bend = self.r.uniform(-0.1, 0.28); c = []; uv = []
            for i, h in enumerate((0.0, 0.5, 1.0)):
                for x, u in ((-wl, u0), (0.0, st), (wr, u1)): c.append(p + way * H * (h * 0.98 - 0.04) + side * x + nrm * (abs(x) * fold - bend * H * h * h)); uv.append((u, 1 - (v1 + (v0 - v1) * h)))
            c = np.array(c); self.lc.append(c); self.lu += uv; out = (c - mid) / ext; out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-6); flat = nrm * np.sign(nrm.dot(out[4]) or 1.0)
            n_ = out * 0.75 + flat * 0.35 + np.array([0, 0, 0.15]); self.ln.append(n_ / np.linalg.norm(n_, axis=1, keepdims=True)); depth = float(np.clip(np.linalg.norm((p - mid) / ext) / 2.2, 0, 1)); tone = self.r.uniform(0, 1); self.lv += [(depth, tone, min(1, 0.15 + 0.85 * h), 1.0) for h in (0, 0, 0, .5, .5, .5, 1, 1, 1)]
            for i in range(2):
                for j in range(2): a_ = b + i * 3 + j; self.lt += [(a_, a_ + 1, a_ + 4), (a_, a_ + 4, a_ + 3)]


def poplar(seed, H, wide):
    """Planted in rows for roof beams: a straight pole, branches close against it from low down."""
    t = Tree(seed, 1.1, "leaf_poplar"); tr, rad = t.limb((0, 0, -0.35), (0.02, 0.01, 1), H + 0.35, 0.0125 * H + 0.02, 0.012, 0.018, 0.05, 16); t.tube(tr, rad, 12, 0.35); turn = 0; n = int(H * 6.5)
    for i in range(n):
        f = 0.17 + 0.80 * (i + t.r.uniform(0, 1)) / n; p, d = t.at(tr, f); turn += 2.4 + t.r.normal(0, 0.25); full = math.sin(min(1, (f - 0.10) / 0.34) * 1.57) * (1 - f) ** 0.55; L = max(0.45, H * 0.26 * wide * full * t.r.uniform(0.7, 1.15)); r0 = 0.007 + 0.011 * L
        q, r_ = t.limb(p, t.off(d, t.r.uniform(0.42, 0.72), turn), L, r0, 0.005, 0.07, 0.42, 5); t.tube(q, r_, 5); t.twigs(q, r_, max(2, int(L * 3.4)), 0.34, (0.4, 0.9), 0.46)
    t.leaf(0.06, 0.12); return t


def crown(seed, trunk, boughs, reach, thick, size, open_, low=0.45, drop=0.05, lean=0.1):
    """A fruit or mulberry tree: a short thick trunk, a few boughs, a round crown."""
    t = Tree(seed, 1.7, "leaf_mulberry"); tr, rad = t.limb((0, 0, -0.3), (t.r.normal(0, lean), t.r.normal(0, lean), 1), trunk + 0.3, thick, thick * 0.74, 0.07, 0.0, 6); t.tube(tr, rad, 14, 0.45); turn = t.r.uniform(0, 6.28)
    for b in range(boughs):
        p, d = t.at(tr, 0.80 + 0.199 * b / max(1, boughs - 1)); turn += 6.283 / boughs + t.r.normal(0, 0.25); L = reach * t.r.uniform(0.8, 1.2); r0 = thick * t.r.uniform(0.42, 0.62); q, r_ = t.limb(p, t.off(np.array([0, 0, 1.0]), t.r.uniform(0.5, 0.95) * open_, turn), L, r0, 0.022, 0.13, 0.16, 8); t.tube(q, r_, 8); tt = t.r.uniform(0, 6)
        for k in range(int(6 + L * 3.0)):
            f = low + (1 - low) * (k + t.r.uniform(0, 0.8)) / int(6 + L * 3.0); p2, d2 = t.at(q, min(0.99, f)); tt += 2.4 + t.r.normal(0, 0.3); L2 = L * 0.52 * (1.15 - 0.55 * f) * t.r.uniform(0.7, 1.2); q2, r2 = t.limb(p2, t.off(d2, t.r.uniform(0.6, 1.1), tt), L2, 0.012 + 0.012 * L2, 0.006, 0.13, 0.12, 5); t.tube(q2, r2, 5); t.twigs(q2, r2, max(4, int(L2 * 6.0)), 0.36, (0.4, 1.1), size)
    t.leaf(drop, 0.30); return t


def pollard(seed, trunk, thick, shoots, L):
    """Lopped every winter for its shoots: a knuckled post and a sheaf of new wood."""
    t = Tree(seed, 1.7, "leaf_mulberry"); tr, rad = t.limb((0, 0, -0.3), (t.r.normal(0, 0.1), t.r.normal(0, 0.1), 1), trunk + 0.3, thick, thick * 0.9, 0.10, 0.0, 7); rad[-1] *= 1.25; rad[-2] *= 1.3; t.tube(tr, rad, 14, 0.5); top = tr[-1]
    t.tube(np.array([top + [0, 0, -0.05], top + [0, 0, 0.08], top + [0, 0, 0.16]]), np.array([rad[-1], rad[-1] * 0.7, 0.01]), 12)
    for i in range(shoots):
        a = i * 2.4 + t.r.normal(0, 0.3); s = t.r.uniform(0.1, 1.0); p = top + np.array([math.cos(a), math.sin(a), 0]) * rad[-1] * 0.8 * s + [0, 0, t.r.uniform(-0.15, 0.05)]; q, r_ = t.limb(p, (math.cos(a) * s, math.sin(a) * s, 1.1), L * t.r.uniform(0.7, 1.15), 0.022, 0.006, 0.09, 0.10, 6); t.tube(q, r_, 5); t.twigs(q, r_, 11, 0.24, (0.5, 1.0), 0.34, lo=0.2, wood=False)
    t.leaf(0.05, 0.3); return t


def bed(seed, rows, long_, high):
    """A kitchen garden's bed: rows of low plants."""
    t = Tree(seed, 1.7, "leaf_mulberry")
    for r in range(rows):
        x = 0.0
        while x < long_:
            if t.r.random() > 0.12:
                p = np.array([x - long_ / 2 + t.r.normal(0, .04), (r - (rows - 1) / 2) * 0.52 + t.r.normal(0, .05), -0.02])
                for k in range(7): a = k * 2.4 + t.r.normal(0, .3); w = unit(np.array([math.cos(a), math.sin(a), t.r.uniform(0.7, 2.2)])); t.tips.append((p, w, high * t.r.uniform(0.75, 1.2)))
            x += 0.36
    t.tube(np.array([[0, 0, -0.3], [0, 0, -0.2]]), np.array([0.01, 0.01]), 3); t.leaf(0.0, 0.1); return t


def straw(seed, n, r, stand):
    """Loose straw on the ground, or the stubble left standing in rows."""
    t = Tree(seed, 1.0, "leaf_poplar"); R = t.r
    for i in range(n):
        if stand: p = np.array([R.uniform(-r, r), round(R.uniform(-r, r) / 0.17) * 0.17 + R.normal(0, .015), -0.02]); d = unit(np.array([R.normal(0, .25), R.normal(0, .25), 1])); L = R.uniform(0.06, 0.17); w = 0.0035
        else: a = R.uniform(0, 6.28); q = r * abs(R.normal(0, 0.45)); p = np.array([math.cos(a) * q, math.sin(a) * q, 0.004 + max(0, R.normal(0.01, 0.012)) * (1.3 - q / r)]); d = unit(np.array([R.normal(), R.normal(), R.normal(0.02, 0.09)])); L = R.uniform(0.08, 0.30); w = 0.003
        u = tuple(R.uniform(0, 3, 2)); s = unit(np.cross(d, [0.1, 0.2, 1] if abs(d[2]) < 0.9 else [1, 0, 0])) * w; h = np.cross(d, unit(s)) * w; b = sum(len(c) for c in t.co)
        t.co.append(np.array([p - s, p + s, p + h, p - s + d * L, p + s + d * L, p + h + d * L])); t.uv.append(np.array([u] * 6) + np.array([[0, 0], [.004, 0], [.002, 0], [0, .02], [.004, .02], [.002, .02]])); t.tri += [(b, b + 3, b + 5), (b, b + 5, b + 2), (b + 2, b + 5, b + 4), (b + 2, b + 4, b + 1), (b + 1, b + 4, b + 3), (b + 1, b + 3, b)]
    return t


KIND = {"poplar_a": lambda: poplar(11, 13.0, 0.80), "poplar_b": lambda: poplar(12, 15.5, 0.70), "poplar_c": lambda: poplar(13, 10.0, 0.95), "poplar_d": lambda: poplar(14, 7.0, 0.9),
        "mulberry_a": lambda: crown(21, 1.9, 6, 2.6, 0.24, 0.42, 1.0), "mulberry_b": lambda: crown(22, 2.2, 5, 2.9, 0.29, 0.44, 1.1, lean=0.2), "mulberry_c": lambda: crown(23, 1.7, 7, 2.2, 0.20, 0.40, 0.9),
        "apricot_a": lambda: crown(31, 1.5, 4, 1.7, 0.11, 0.30, 0.95, drop=0.12), "apricot_b": lambda: crown(32, 1.6, 3, 1.9, 0.13, 0.32, 1.05, drop=0.2, lean=0.25), "apricot_c": lambda: crown(33, 1.4, 5, 1.4, 0.10, 0.29, 0.85, drop=0.08),
        "pollard_a": lambda: pollard(41, 1.8, 0.23, 26, 1.7), "pollard_b": lambda: pollard(42, 2.2, 0.28, 32, 1.4),
        "bed_a": lambda: bed(51, 4, 3.4, 0.34), "bed_b": lambda: bed(52, 3, 2.6, 0.46), "straw_a": lambda: straw(61, 420, 0.8, False), "straw_b": lambda: straw(62, 260, 0.55, False), "stubble_a": lambda: straw(63, 360, 1.0, True)}


def mesh(name, co, tri, uv, slot, nrm=None, col=None):
    co = np.asarray(co, np.float32); t = np.asarray(tri, np.int32); me = bpy.data.meshes.new(name); me.vertices.add(len(co)); me.vertices.foreach_set("co", co.ravel()); me.loops.add(t.size); me.loops.foreach_set("vertex_index", t.ravel()); me.polygons.add(len(t)); me.polygons.foreach_set("loop_start", np.arange(0, t.size, 3, dtype=np.int32)); me.update(calc_edges=True)
    me.uv_layers.new(name="UV").data.foreach_set("uv", np.asarray(uv, np.float32)[t.ravel()].ravel())
    if col is not None: me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", np.asarray(col, np.float32)[t.ravel()].ravel())
    me.shade_smooth()
    if nrm is not None: me.normals_split_custom_set_from_vertices(np.asarray(nrm, np.float32))
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
    for o in bpy.data.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob; bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False); return len(t)


bpy.ops.wm.read_factory_settings(use_empty=True)
for name, f in KIND.items():
    if want and name not in want: continue
    t = f(); kind = name.split("_")[0]; w = l = 0
    if kind != "bed": w = mesh("tr_" + name, np.concatenate(t.co), t.tri, np.concatenate(t.uv), {"poplar": "BarkPale", "straw": "Straw", "stubble": "Straw"}.get(kind, "BarkDark"))
    if t.lc: l = mesh("tr_" + name + "_l", np.concatenate(t.lc), t.lt, t.lu, "LeafPoplar" if kind == "poplar" else "LeafMulberry", np.concatenate(t.ln), t.lv)
    a = np.concatenate(t.lc if t.lc else t.co); print("TREE", name, "wood", w, "leaves", l, "tris; size %.1f x %.1f x %.1f m, lowest leaf %.1f" % (*(a.max(0) - a.min(0)), a[:, 2].min()), flush=True)
if want and "sheet" in want or not want:
    # a look at them all, side by side
    pass
bpy.ops.wm.save_as_mainfile(filepath=OUT + "trees.blend")
