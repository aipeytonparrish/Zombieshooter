"""The valley's small plants as meshes: crossed, bent cards of plant_sheet.py's sheet, lit from above like the tuft they stand for.
  blender -b --factory-startup --python Tools/Seal/plants.py     -> Saved/Blender/Seal/tr_{tussock,wheat,thorn,reed}_*_l.fbx
Vertex colour: red how open to the sky, green a tone of its own, blue how much the air moves it (the leaf material, import_seal.py).
"""
import bpy, json, math, os
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"; SHEET = json.load(open(OUT + "leaf_valley.json"))
HIGH = {"tussock": 0.36, "wheat": 0.80, "thorn": 0.46, "reed": 1.9}


def build(name, co, nr, uv, col, tri):
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(map(float, v)) for v in co], [], tri); T = np.array(tri).ravel()
    me.uv_layers.new(name="UV").data.foreach_set("uv", np.asarray(uv, np.float32)[T].ravel()); me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", np.asarray(col, np.float32)[T].ravel()); me.shade_smooth(); me.normals_split_custom_set_from_vertices([tuple(map(float, v)) for v in nr])
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(bpy.data.materials.get("LeafValley") or bpy.data.materials.new("LeafValley"))
    for o in bpy.data.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob; bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False); print("PLANT", name, len(tri), "tris", np.ptp(np.array(co), axis=0).round(2), flush=True)


def strips():
    """Upright strips of the sheet that are straw from edge to edge (u, top, bottom): what one blade can wear."""
    im = bpy.data.images.load(OUT + "leaf_valley_C.png"); N = im.size[0]; A = np.empty(N * im.size[1] * 4, np.float32); im.pixels.foreach_get(A); a = A.reshape(im.size[1], N, 4)[::-1, :, 3] > 0.8; R = np.random.default_rng(1); out = []
    for u0, v0, u1, v1, uf in SHEET["tussock"]:
        y0, x0 = int(v0 * N), int(u0 * N); c = np.pad(a[y0:int(v1 * N), x0:int(u1 * N)].astype(np.int32).cumsum(0).cumsum(1), ((1, 0), (1, 0))); h, w = 180, 14
        ys, xs = np.nonzero(c[h:, w:] - c[:-h, w:] - c[h:, :-w] + c[:-h, :-w] == h * w)
        for q in R.choice(len(ys), 12, replace=False): out.append(((x0 + xs[q] + w / 2) / N, (y0 + ys[q] + 4) / N, (y0 + ys[q] + h - 4) / N))
    return out


def tuft(name, seed, n, r, high, fan, hearts=1, spread=0.0):
    """A tuft of single blades, each thin, bent over by its own weight: seen from standing height a card of a tuft looks like folded paper."""
    R = np.random.default_rng(seed); co, nr, uv, col, tri = [], [], [], [], []; S = strips(); H = [np.array([math.cos(a_), math.sin(a_), 0]) * spread * R.uniform(.5, 1) for a_ in R.uniform(0, 6.28, hearts)]
    for i in range(n):
        a = R.uniform(0, 2 * math.pi); d = np.array([math.cos(a), math.sin(a), 0]); q = R.random() ** 0.6; m = i % hearts; p = H[m] + d * r * q; ln = high * R.uniform(0.55, 1.0) * (1.0 - 0.25 * q) * (1.0 if m == 0 else 0.75); side = np.array([-d[1], d[0], 0]) + d * R.uniform(-.5, .5); side /= np.linalg.norm(side)
        th = (0.10 + 0.75 * q) * fan + R.normal(0, .08); droop = R.uniform(0.5, 1.5) * fan; wd = R.uniform(0.0042, 0.0078); u, v0, v1 = S[int(R.integers(len(S)))]; b = len(co); at = p.copy(); NY = 5; g = R.random()
        for y in range(NY):
            t = y / (NY - 1); an = th + droop * t * t; ax = d * math.sin(an) + np.array([0, 0, math.cos(an)])
            if y: at = at + ax * ln / (NY - 1)
            nn = np.array([0, 0, 1.0]) + 0.5 * d * q; nn /= np.linalg.norm(nn)
            for k in ((0,) if y == NY - 1 else (-1, 1)):
                co.append(at + side * k * wd * (1 - 0.55 * t)); nr.append(nn); uv.append((u + k * 0.0011, 1 - (v1 + (v0 - v1) * t))); col.append((0.30 + 0.70 * t ** 0.7, g, 0.55 * t * t, 1))
        for y in range(NY - 2): c = b + 2 * y; tri += [(c, c + 1, c + 3), (c, c + 3, c + 2)]
        c = b + 2 * (NY - 2); tri.append((c, c + 1, c + 2))
    build(name, co, nr, uv, col, tri)


def clump(name, seed, sort, picks, n, spread, lean, size=(0.85, 1.12), flat=0.0, wide=1.0):
    R = np.random.default_rng(seed); co, nr, uv, col, tri = [], [], [], [], []; base = sorted(range(n), key=lambda i: R.random()); hs = HIGH[sort]; tall = max(c[3] - c[1] for c in SHEET[sort])
    for i in range(n):
        u0, v0, u1, v1, uf = SHEET[sort][picks[i % len(picks)]]; s = R.uniform(*size); h = hs * (v1 - v0) / tall * s; k = hs / tall * s; a = math.pi * (base[i] + R.uniform(-.25, .25)) / n * (1 if spread < 0.12 else 2.0); side = np.array([math.cos(a), math.sin(a), 0]); out = np.array([-side[1], side[0], 0])
        p = np.array([R.uniform(-1, 1), R.uniform(-1, 1), 0]) * spread; flip = R.random() < 0.5; ln = R.normal(0, lean); bend = R.uniform(-1, 1) * lean * h; b = len(co); g = R.random(); NX, NY = 3, 5
        for y in range(NY):
            t = y / (NY - 1)
            for x in range(NX):
                q = x / (NX - 1); w = ((u0 + (u1 - u0) * q) - uf) * k * wide * (0.75 + 0.45 * t if wide > 1 else 1) * (-1 if flip else 1); at = p + side * (w + ln * h * t * t) + out * ((-1) ** i * flat * h * t ** 1.4 + bend * t * t + 0.10 * abs(w) * (q - .5) * 2); at[2] = h * t * (1 - 0.35 * flat * t) - 0.015
                nn = np.array([0, 0, 1.0]) + 0.55 * (at - p) * np.array([1, 1, 0]) / max(h * .4, .05) + 0.18 * out; co.append(at); nr.append(nn / np.linalg.norm(nn)); uv.append((u0 + (u1 - u0) * q, 1 - (v1 + (v0 - v1) * t))); col.append((0.28 + 0.72 * t ** 0.8, g, t ** 1.6 * min(1.0, h / 0.9) * (0.9 if sort != "thorn" else 0.25), 1))
        for y in range(NY - 1):
            for x in range(NX - 1): c = b + y * NX + x; tri += [(c, c + 1, c + NX + 1), (c, c + NX + 1, c + NX)]
    build(name, co, nr, uv, col, tri)



bpy.ops.wm.read_factory_settings(use_empty=True)
tuft("tr_tussock_a_l", 1, 120, 0.065, 0.47, 0.85); tuft("tr_tussock_b_l", 2, 80, 0.05, 0.31, 1.1); tuft("tr_tussock_c_l", 3, 160, 0.055, 0.42, 0.95, 4, 0.24)
clump("tr_wheat_a_l", 4, "wheat", (0, 1, 2), 12, 0.36, 0.07); clump("tr_wheat_b_l", 5, "wheat", (2, 0, 1), 9, 0.34, 0.12, (0.75, 1.0))
clump("tr_thorn_a_l", 6, "thorn", (0,), 4, 0.02, 0.08); clump("tr_thorn_b_l", 7, "thorn", (1,), 4, 0.03, 0.10); clump("tr_thorn_c_l", 8, "thorn", (2,), 2, 0.02, 0.10)
clump("tr_reed_a_l", 9, "reed", (0, 1, 2), 8, 0.36, 0.10); clump("tr_reed_b_l", 10, "reed", (1, 2, 0), 5, 0.24, 0.16, (0.6, 0.95))
bpy.ops.wm.save_as_mainfile(filepath=OUT + "plants.blend")
