# The lake's ground tiles and its trees, as game meshes.   blender -b --factory-startup --python Tools/World/lake_mesh.py -- [ground] [trees] [plants]
# Ground: Saved/Blender/Seal/lake/Near_a_b.fbx (4 x 4 tiles of 80 m on the 1 m grid) and Far.fbx; vertex red mud, green grass, blue asphalt.
# Trees: spruces in whorls of hanging boughs, birches; the wood one mesh (solid), the boughs another (not). leaf_lake_C.png is the sheet they wear (lake_leaves.py).
import bpy, math, os, sys
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); SEAL = ROOT + "/Saved/Blender/Seal/"; OUT = SEAL + "lake/"; os.makedirs(OUT, exist_ok=True)
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; want = args or ["ground", "trees", "plants"]
bpy.ops.wm.read_factory_settings(use_empty=True)
unit = lambda v: v / max(np.linalg.norm(v), 1e-9)


def mesh(path, co, tri, uv, slot, nrm=None, col=None):
    name = os.path.basename(path); co = np.asarray(co, np.float32); t = np.asarray(tri, np.int32); me = bpy.data.meshes.new(name); me.vertices.add(len(co)); me.vertices.foreach_set("co", co.ravel()); me.loops.add(t.size); me.loops.foreach_set("vertex_index", t.ravel())
    me.polygons.add(len(t)); me.polygons.foreach_set("loop_start", np.arange(0, t.size, 3, dtype=np.int32)); me.update(calc_edges=True); me.uv_layers.new(name="UV").data.foreach_set("uv", np.asarray(uv, np.float32)[t.ravel()].ravel())
    if col is not None: me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", np.asarray(col, np.float32)[t.ravel()].ravel())
    me.shade_smooth()
    if nrm is not None: me.normals_split_custom_set_from_vertices(np.asarray(nrm, np.float32))
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
    for o in bpy.data.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob; bpy.ops.export_scene.fbx(filepath=path + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False)
    a = co.max(0) - co.min(0); print("LAKE", name, len(t), "tris, %.1f x %.1f x %.1f m" % tuple(a), flush=True); bpy.data.objects.remove(ob); bpy.data.meshes.remove(me)


if "ground" in want:
    D = np.load(ROOT + "/Saved/Blender/Lake/lake.npz"); Z, W, FZ = D["Z"], D["W"], D["FZ"]; I, F, c = int(D["near"]), int(D["far"]), int(D["cell"])
    def normals(Z, c): gx, gy = np.gradient(Z, c); n = np.stack([-gx, gy, np.ones_like(Z)], -1); return n / np.linalg.norm(n, axis=-1, keepdims=True)
    def tile(name, xs, ys, Z, C, N, hole=None):
        n, k = Z.shape; X, Y = np.meshgrid(xs, ys, indexing="ij"); co = np.stack([X, -Y, Z], -1).reshape(-1, 3); i, j = np.meshgrid(np.arange(n - 1), np.arange(k - 1), indexing="ij"); a = (i * k + j).ravel(); q = np.stack([a, a + 1, a + k + 1, a + k], -1)
        if hole is not None: q = q[~hole.ravel()]
        t = np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]); used, inv = np.unique(t, return_inverse=True); mesh(OUT + name, co[used], inv.reshape(-1, 3), (co[used][:, :2] * .01), "M", N.reshape(-1, 3)[used], C.reshape(-1, 4)[used])
    g = np.arange(-I, I + 1, dtype=float); N = normals(Z, 1.0)
    for a in range(4):
        for b in range(4): s = np.s_[a * 80:a * 80 + 81, b * 80:b * 80 + 81]; tile("Near_%d_%d" % (a, b), g[s[0]], g[s[1]], Z[s], W[s], N[s])
    f = np.arange(-F, F + 1, c, dtype=float); inside = (f[:-1] >= -I + 2) & (f[1:] <= I - 2); hole = inside[:, None] & inside[None, :]; low = np.maximum(np.abs(f)[:, None], np.abs(f)[None, :]) < I + c; FZ = np.where(low, FZ - .5, FZ); C = np.zeros(FZ.shape + (4,)); C[..., 1] = .4; C[..., 3] = 1
    tile("Far", f, f, FZ, C, normals(FZ, c), hole)


class Tree:
    def __init__(s, seed): s.r = np.random.default_rng(seed); s.co, s.tri, s.uv, s.lc, s.lt, s.lu, s.ln, s.lv = [], [], [], [], [], [], [], []; s.n = s.m = 0
    def tube(s, pts, rad, sides, tiles=1.0):
        pts = np.asarray(pts, float); run = 0; wraps = max(1, round(2 * math.pi * rad[0] * tiles))
        for i, p in enumerate(pts):
            t = unit(pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]); a = unit(np.cross(t, [.3, .2, 1] if abs(t[2]) < .9 else [1, .1, 0])); b = np.cross(t, a); run += np.linalg.norm(p - pts[i - 1]) if i else 0; th = np.linspace(0, 2 * math.pi, sides + 1)
            s.co.append(p + (np.cos(th)[:, None] * a + np.sin(th)[:, None] * b) * rad[i]); s.uv += [(x / (2 * math.pi) * wraps / tiles, run) for x in th]
        k = sides + 1
        for i in range(len(pts) - 1):
            for j in range(sides): a = s.n + i * k + j; s.tri += [(a, a + 1, a + k + 1), (a, a + k + 1, a + k)]
        s.n += len(pts) * k
    def card(s, root, way, side, L, w, cell, droop, tone, up, depth):
        """A bough: a strip of three, bending down toward its tip, folded a little along its middle."""
        u0, v0, u1, v1 = cell; P = []
        for i, f in enumerate((0, .38, .72, 1.0)):
            p = root + way * L * f - np.array([0, 0, 1]) * droop * L * f * f
            for k, sd in enumerate((-1, 0, 1)): P.append(p + side * sd * w / 2 + np.array([0, 0, -abs(sd) * w * .16])); s.lu.append((u0 + (u1 - u0) * (k / 2), v0 + (v1 - v0) * f)); s.lv.append((depth * (.45 + .55 * f), tone, .15 + .85 * f * f, 1)); s.ln.append(unit(up + way * .35 + side * sd * .25))
        s.lc += P
        for i in range(3):
            for j in range(2): a = s.m + i * 3 + j; s.lt += [(a, a + 1, a + 4), (a, a + 4, a + 3)]
        s.m += 12
    def write(s, name, bark, leaf): mesh(SEAL + "tr_" + name, np.concatenate(s.co), s.tri, s.uv, bark); mesh(SEAL + "tr_" + name + "_l", s.lc, s.lt, s.lu, leaf, s.ln, s.lv)


BOUGH = [(0, .5, .25, 1), (.25, .5, .5, 1), (.5, .5, .75, 1)]; TWIG = [(0, 0, .25, .5), (.25, 0, .5, .5)]; FERN = [(.5, 0, .75, .5)]; SEDGE = [(.75, 0, 1, .5)]; BARE = (.75, .5, 1, 1)
def spruce(seed, H, wide, low, thin=1.0):
    t = Tree(seed); r = t.r; lean = r.normal(0, .012, 2); k = 12; pts = [np.array([lean[0] * z * z * .3, lean[1] * z * z * .3, z - .25]) for z in np.linspace(0, H, k)]; rad = [max(.018, (.017 * H) * (1 - z / H) ** .85 * (1.35 if z < .2 else 1)) for z in np.linspace(0, H, k)]; t.tube(pts, rad, 9, 1.0)
    at = lambda z: np.array([np.interp(z, np.linspace(0, H, k) - .25, [p[i] for p in pts]) for i in range(3)]); z = low; turn = 0
    while z < H - .15:
        f = (z - low) / (H - low); L = wide * (1 - f) ** .78 * (.72 + .28 * min(1, f * 6)) + .22; n = max(3, int(round((6.5 - 2 * f) * thin))); turn += 1.1
        for q in range(n):
            a = turn + q * 2 * math.pi / n + r.normal(0, .18); l = L * r.uniform(.74, 1.14); w = unit(np.array([math.cos(a), math.sin(a), .34 * f - .10 + r.normal(0, .05)])); sd = unit(np.cross(w, [0, 0, 1.])); up = unit(np.array([math.cos(a) * .55, math.sin(a) * .55, .8])); p = at(z + r.uniform(-.1, .1))
            c = BARE if f < .10 and r.random() < .6 else BOUGH[r.integers(3)]; t.card(p, w, sd, l, min(l * .62, 1.25), c, .20 + .16 * (1 - f) + r.uniform(0, .08), r.random(), up, 1.0)
            if l > .9 and f > .05: tilt = r.choice((-1, 1)) * r.uniform(.5, .9); s2 = unit(sd * math.cos(tilt) + np.array([0, 0, 1.]) * math.sin(tilt)); t.card(p + w * l * .12 - np.array([0, 0, .05]), w, s2, l * .86, min(l * .5, 1.0), BOUGH[r.integers(3)], .30, r.random(), up, .75)
        z += (.30 + .26 * (1 - f)) * r.uniform(.85, 1.2) / max(thin, .6)
    for a in (0, 1.57): t.card(at(H - .7), np.array([0, 0, 1.]), np.array([math.cos(a), math.sin(a), 0]), .95, .42, BOUGH[0], 0, .5, np.array([0, 0, 1.]), 1)
    return t
def birch(seed, H, lean):
    t = Tree(seed); r = t.r; k = 12; zs = np.linspace(0, H, k); pts = [np.array([lean * (z / H) ** 1.7 * 1.6 + .09 * math.sin(z * 1.1 + seed), .11 * math.sin(z * .8 + seed * 2), z - .2]) for z in zs]; t.tube(pts, [max(.015, .0125 * H * (1 - z / H) ** .8 * (1.3 if z < .2 else 1)) for z in zs], 9, 1.0)
    for q in range(26):
        f = .30 + .68 * (q + r.random()) / 26; i = f * (k - 1); p = pts[int(i)] + (pts[min(int(i) + 1, k - 1)] - pts[int(i)]) * (i % 1); a = q * 2.4 + r.normal(0, .3); L = (1 - f) * H * .34 + .5; d = unit(np.array([math.cos(a), math.sin(a), 1.1])); b = [p]
        for j in range(4): d = unit(d + np.array([0, 0, -.10 - .10 * j]) + r.normal(0, .07, 3)); b.append(b[-1] + d * L / 4)
        t.tube(b, [.020, .016, .012, .008, .004], 4, 1.0)
        for j in range(9): g = .25 + .75 * (j + r.random()) / 9; i2 = min(g * 4, 3.999); e = b[int(i2)] + (b[int(i2) + 1] - b[int(i2)]) * (i2 % 1); w = unit(np.array([r.normal(0, .6), r.normal(0, .6), -.55]) + d * .4); sd = unit(np.cross(w, r.normal(0, 1, 3))); t.card(e, w, sd, r.uniform(.6, 1.0), .5, TWIG[r.integers(2)], .15, r.random(), unit(np.array([math.cos(a), math.sin(a), .7])), .6 + .4 * g)
    return t
if "trees" in want:
    for n, a in dict(spruce_a=(5, 15, 2.5, .9), spruce_b=(6, 19, 2.9, 2.2), spruce_c=(7, 11, 2.3, .35), spruce_d=(8, 16.5, 2.0, 3.6, .72)).items(): spruce(*a).write(n, "lk_sprucebark", "leaf_lake")
    birch(11, 13, 1).write("birch_a", "lk_birchbark", "leaf_lake"); birch(12, 10.5, -.7).write("birch_b", "lk_birchbark", "leaf_lake")
if "plants" in want:
    for n, seed, cells, cnt, L, up, dr in (("fern_a", 21, FERN, 9, .75, .8, .55), ("fern_b", 22, FERN, 6, .55, .9, .5), ("sedge", 23, SEDGE, 8, .55, 2.6, .12)):
        t = Tree(seed)
        for q in range(cnt): a = q * 2 * math.pi / cnt + t.r.normal(0, .25); w = unit(np.array([math.cos(a), math.sin(a), up])); l = L * t.r.uniform(.7, 1.2); t.card(np.array([math.cos(a), math.sin(a), 0]) * .04, w, unit(np.cross(w, [0, 0, 1.])), l, l * (.42 if n != "sedge" else .6), cells[0], dr, t.r.random(), np.array([0, 0, 1.]), 1)
        mesh(SEAL + "pl_" + n, t.lc, t.lt, t.lu, "leaf_lake", t.ln, t.lv)
