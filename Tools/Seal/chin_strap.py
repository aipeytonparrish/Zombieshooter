# A chin strap for every head: webbing pulled tight round his own jaw (and round what he wears over it), from under the helmet's rim at the
# temples to a slider below each ear, under the chin, and back from the slider to the nape. The helmets' own modelled straps are cut off by
# fit_gear.py ("unstrap" in gear.json): they hung open, crossed the mouth and fitted nobody.
#   blender -b --factory-startup --python Tools/Seal/chin_strap.py -- [--men ABC] [--over none,gaiter,...]      -> Saved/Blender/Seal/gear/g_strap_<A..P>[_over].fbx/.blend
#   ... -- --pictures 1      (the webbing's pictures: g_strap_BaseColor.png ...)
import bpy, sys, os, math
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from mathutils.geometry import convex_hull_2d
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; OUT = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {"men": "ABCDEFGHIJKLMNOP", "over": "none,gaiter,balaclava,mask,bandana,half,mesh", "pictures": "0"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
CLEAN = "EJKNOP"; LONG = "DI"      # (shaven or nearly; and the two whose beards hang below the jaw: their strap goes up under it)
WIDE, THICK = 0.0165, 0.0017
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene


def pictures():
    n = 1024; yy, xx = np.mgrid[0:n, 0:n] / n; C = np.zeros((n, n, 3), np.float32); H = np.zeros((n, n), np.float32); R = np.full((n, n), 0.9, np.float32); rng = np.random.default_rng(3)
    web = xx < 0.25; cup = (xx >= 0.25) & (xx < 0.5); u = xx / 0.25
    rib = np.abs(np.sin(u * np.pi * 9)); pick = np.abs(np.sin(yy * np.pi * 48 + (np.floor(u * 9) % 2) * np.pi / 2)); H[web] = (0.55 * rib ** 0.6 * (0.55 + 0.45 * pick))[web]; edge = np.minimum(u, 1 - u); H[web] *= np.clip(edge / 0.05, 0.3, 1)[web]
    uc = (xx - 0.25) / 0.25; H[cup] = (0.6 + 0.08 * np.sin(uc * np.pi * 40) * np.sin(yy * np.pi * 160))[cup]; st = (np.abs(np.abs(uc - 0.5) - 0.40) < 0.012) & ((yy * 40) % 1 < 0.65); H[cup & st] = 0.9
    H[xx >= 0.5] = 0.5; noise = rng.normal(0, 1, (n, n)); base = np.array([0.215, 0.205, 0.165]); C[:] = base * (0.72 + 0.42 * H[..., None]) * (1 + 0.05 * noise[..., None]); C[cup & st] = (0.30, 0.29, 0.24)
    C[xx >= 0.5] = (0.085, 0.085, 0.082); C[xx >= 0.5] *= (1 + 0.04 * noise[..., None])[xx >= 0.5]; R[xx >= 0.5] = 0.52
    gy, gx = np.gradient(H); N = np.stack([-gx * 9, gy * 9, np.ones_like(H)], -1); N /= np.linalg.norm(N, axis=-1, keepdims=True)
    AO = np.clip(0.6 + 0.5 * H, 0, 1); AO[xx >= 0.5] = 1
    for s, v in (("BaseColor", C), ("Normal", N * 0.5 + 0.5), ("Roughness", np.repeat(R[..., None], 3, 2)), ("Metallic", np.zeros((n, n, 3))), ("AO", np.repeat(AO[..., None], 3, 2))):
        im = bpy.data.images.new(s, n, n); im.colorspace_settings.name = "Non-Color"; im.pixels.foreach_set(np.dstack([np.clip(v, 0, 1), np.ones((n, n))]).astype(np.float32).ravel()); im.filepath_raw = OUT + "g_strap_%s.png" % s; im.file_format = "PNG"; im.save()


if A["pictures"] == "1": pictures(); print("STRAP pictures"); sys.exit(0)


def mesh(f, name):
    with bpy.data.libraries.load(f) as (s, d): d.objects = [n for n in s.objects if n == name]
    o = d.objects[0]; sc.collection.objects.link(o); bpy.context.view_layer.update(); me = o.data; P = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", P); mw = np.array(o.matrix_world); P = P.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]
    me.calc_loop_triangles(); T = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("vertices", T); bpy.data.objects.remove(o); return P, T.reshape(-1, 3)


def join(parts):
    V, F, n = [], [], 0
    for p, t in parts: V.append(p); F.append(t + n); n += len(p)
    return np.concatenate(V), np.concatenate(F)


def near(V, F):      # (only what is round the jaw and up to the temples)
    k = (V[:, 2] > 1.50) & (V[:, 2] < 1.86) & (np.abs(V[:, 0]) < 0.16); F = F[k[F].all(1)]; u, i = np.unique(F, return_inverse=True); return V[u], i.reshape(-1, 3)


def head(c, over):
    n = "SK_ZS_Op" + c; f = CH + n + "/" + n + "_parts.blend"; part = "_HeadMask" if over == "balaclava" else "_HeadCap" if over == "none" else "_HeadGaitCap"
    return [near(*mesh(f, n + part))]


def smooth(a, s):
    r = int(3 * s) + 1; g = np.exp(-(np.arange(-r, r + 1) / s) ** 2 / 2); g /= g.sum(); return np.stack([np.convolve(np.pad(a[:, k], r, mode="edge"), g, "valid") for k in range(a.shape[1])], 1)


def even(P, step):
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; s = np.linspace(0, d[-1], max(3, int(round(d[-1] / step)) + 1)); return np.stack([np.interp(s, d, P[:, k]) for k in range(3)], 1)


def taut(x):      # (the least curve that is never inside x and never hollow: what a strap does over a dent)
    n = len(x); pts = [(0, x[0])]
    for i in range(1, n):
        while len(pts) > 1 and (pts[-1][1] - pts[-2][1]) * (i - pts[-2][0]) <= (x[i] - pts[-2][1]) * (pts[-1][0] - pts[-2][0]): pts.pop()
        pts.append((i, x[i]))
    return np.interp(np.arange(n), [p[0] for p in pts], [p[1] for p in pts])


def leg(T, side, a, b, n=40):
    """From a to b (y, z) down the side of his head, on it."""
    y = np.linspace(a[0], b[0], n); z = np.linspace(a[1], b[1], n); x = []
    for q, r in zip(y, z):
        h = T.ray_cast(Vector((side * 0.3, q, r)), Vector((-side, 0, 0))); x.append(abs(h[0].x) if h[0] is not None and h[0].x * side > 0 else np.nan)
    x = np.array(x); k = np.isnan(x); x[k] = np.interp(np.where(k)[0], np.where(~k)[0], x[~k]) if (~k).any() else 0.075
    return np.stack([side * taut(x), y, z], 1)


def under(V, S, chin=None):
    """The loop from slider to slider under the chin: the plane through both sliders that just meets the underside of the chin, and the string round him in it."""
    y0, z0 = S; f = (np.abs(V[:, 0]) < 0.02) & (V[:, 2] > 1.53) & (V[:, 2] < 1.645); low = V[f]; best = None
    chin_y = np.percentile(low[low[:, 2] > 1.58][:, 1], 1)
    if chin is not None: chin_y = chin      # (a man whose lips stand out past his chin: the strap went over his mouth)
    for deg in np.arange(8, 75, 1.0):
        a = math.radians(deg); d = np.array([-math.cos(a), -math.sin(a)]); nrm = np.array([-math.sin(a), math.cos(a)]); p = V[:, 1:] - (y0, z0); t = p @ d; h = p @ nrm; k = (np.abs(h) < 0.0035) & (t > -0.03) & (t < 0.16)
        if k.sum() < 12: continue
        Q = np.stack([V[k, 0], t[k]], 1); mid = Q[np.abs(Q[:, 0]) < 0.02]
        if len(mid) < 3: continue
        far = mid[:, 1].max(); y = y0 + d[0] * far; e = abs(y - (chin_y + 0.021))
        if best is None or e < best[0]: best = (e, Q, d)
    _, Q, d = best; hull = Q[convex_hull_2d([tuple(q) for q in Q.tolist()])]; c = np.array([0.0, 0.0]); hull = np.vstack([hull, hull[:1]]); pts = np.concatenate([np.linspace(0, 1, 30, endpoint=False)[:, None] * (hull[i + 1] - hull[i]) + hull[i] for i in range(len(hull) - 1)])
    an = np.arctan2(pts[:, 1], pts[:, 0]); k = (an > -0.02) & (an < math.pi + 0.02) & (pts[:, 1] > -0.002); pts = pts[k][np.argsort(an[k])]      # (+x to -x, round the front)
    return np.stack([pts[:, 0], y0 + d[0] * pts[:, 1], z0 + d[1] * pts[:, 1]], 1)


def ribbon(P, T, wide, thick, v0=0.0, cup=None, loose=False, u0=0.0):
    """A strap along P lying on him: points and faces, with the webbing's places in the picture."""
    P = even(P, 0.004); P = smooth(P, 1.6); n = len(P); N = np.zeros((n, 3))
    for i, p in enumerate(P):
        q, nr, _, _ = T.find_nearest(Vector(p.tolist()), 0.2); N[i] = np.array(nr) * (1 if np.dot(np.array(nr), p - np.array([0, -0.01, 1.67])) > 0 else -1)      # (a cloth with a lining has faces that look in)
    N = smooth(N, 5); N /= np.linalg.norm(N, axis=1)[:, None]; t = np.gradient(P, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; N -= (N * t).sum(1)[:, None] * t; N /= np.linalg.norm(N, axis=1)[:, None]; W = np.cross(t, N); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    w = np.full(n, wide); th = np.full(n, thick)
    if cup is not None: k = np.exp(-((s - s[-1] * cup) / 0.021) ** 4); w = wide + k * 0.0125; th = thick + k * 0.0022
    U = np.linspace(-0.5, 0.5, 5); need = np.zeros(n)
    for i in range(n):
        for u in U:
            p = Vector((P[i] + W[i] * u * w[i]).tolist()); h = T.ray_cast(p + Vector((N[i] * 0.03).tolist()), Vector((-N[i]).tolist()), 0.06)
            if h[0] is not None: need[i] = max(need[i], 0.030 - h[3] + 0.0006)
    if loose: need = np.where((s > 0.165) & (s < s[-1] - 0.165), 0, need)      # (into a long beard, not over it)
    need = np.array([need[max(0, i - 2):i + 3].max() for i in range(n)]); need = smooth(need[:, None], 2.0)[:, 0]; P = P + N * need[:, None]
    if loose: P = P - N * (0.016 * np.clip((s - 0.155) / 0.02, 0, 1) * np.clip((s[-1] - 0.155 - s) / 0.02, 0, 1))[:, None]
    V = []; UV = []; F = []
    ring = [(u, 1.0 if abs(u) < 0.5 else 0.55) for u in U] + [(u, 0.0) for u in U[::-1]]; m = len(ring)
    for i in range(n):
        for j, (u, h) in enumerate(ring): V.append(P[i] + W[i] * u * w[i] + N[i] * h * th[i])
    for i in range(n - 1):
        for j in range(m):
            k = (j + 1) % m; F.append((i * m + j, (i + 1) * m + j, (i + 1) * m + k, i * m + k))
            base = 0.25 if cup is not None and abs(s[i] - s[-1] * cup) < 0.019 else 0.0; g = lambda jj: base + 0.25 * (0.04 + 0.92 * (ring[jj][0] + 0.5)); a, b = s[i] / 0.06 + v0, s[i + 1] / 0.06 + v0; UV.append([(g(j), a), (g(j), b), (g(k), b), (g(k), a)])
    F.append(tuple(range(m))); UV.append([(0.1, 0.1)] * m); F.append(tuple((n - 1) * m + j for j in range(m))[::-1]); UV.append([(0.1, 0.1)] * m)
    return V, F, UV, (P, t, N, W, s)


def block(at, t, N, W, size, lift):
    import bmesh
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts: v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=min(size) * 0.28, segments=2, affect="EDGES", profile=0.6); M = np.stack([t, W, N], 1)
    bm.verts.ensure_lookup_table(); V = [at + M @ np.array(v.co) + N * (size[2] / 2 + lift) for v in bm.verts]; F = [tuple(v.index for v in f.verts) for f in bm.faces]; UV = [[(0.75 + 4 * (bm.verts[i].co.x), 0.5 + 4 * bm.verts[i].co.y) for i in f] for f in F]; bm.free(); return V, F, UV


def build(c, over, arm):
    parts = head(c, over); base = [parts[0]]
    beneath = over in ("bandana", "mask")      # (a bandana hangs over the strap, and a gas mask is pulled on over it: under those it is thin and has no cup)
    if over != "none" and not beneath: base.append(near(*mesh(OUT + "g_face_%s.blend" % over, "g_face_" + over)))
    V, F = join(base); T = BVHTree.FromPolygons([tuple(p) for p in V.tolist()], [tuple(x) for x in F.tolist()])
    long_ = c in LONG and over == "none"; HV = V
    if long_: HV = np.concatenate([near(*mesh(CH + "SK_ZS_OpP/SK_ZS_OpP_parts.blend", "SK_ZS_OpP_HeadCap"))[0]])
    ear = V[(np.abs(V[:, 0]) > 0.066) & (V[:, 2] > 1.62) & (V[:, 2] < 1.74)]; S = SLIDER; front, back = (-0.058, 1.752), (0.082, 1.705)
    loop = under(HV, S, CHIN.get(c)); up = {}
    for side in (1, -1): up[side] = leg(T, side, front, S)
    # (the loop's ends meet the legs at the slider)
    loop[0] = up[1][-1] if abs(loop[0][0]) < abs(up[1][-1][0]) else loop[0]; whole = np.vstack([up[1][:-1], loop, up[-1][:-1][::-1]])
    L1 = np.r_[0, np.cumsum(np.linalg.norm(np.diff(whole, axis=0), axis=1))]; mid = np.argmin(np.where((np.arange(len(whole)) > 38) & (np.arange(len(whole)) < len(whole) - 38), whole[:, 1], 9)); cup = L1[mid] / L1[-1]
    out = [ribbon(whole, T, WIDE, 0.0011 if beneath else THICK, cup=None if beneath else cup, loose=long_)]; fr = out[0][3]; bits = []
    for side in (1, -1):
        r = leg(T, side, back, S); out.append(ribbon(r, T, WIDE * 0.92, THICK, v0=0.3)); i = int(np.argmin(np.linalg.norm(fr[0] - r[-1], axis=1))); bits.append(block(fr[0][i], fr[1][i], fr[2][i], fr[3][i], (0.019, 0.023, 0.0048), 0.0002))
        if side == 1 and not beneath:
            j = int(np.argmin(np.abs(fr[4] - (fr[4][i] + 0.040)))); bits.append(block(fr[0][j], fr[1][j], fr[2][j], fr[3][j], (0.031, 0.0215, 0.0072), 0.0))
    P, Q, UV, n = [], [], [], 0
    for v, f, uv in [(o[0], o[1], o[2]) for o in out] + bits: P += [tuple(map(float, x)) for x in v]; Q += [tuple(i + n for i in x) for x in f]; UV += uv; n += len(v)
    name = "g_strap_" + c + ("" if over == "none" else "_" + over); me = bpy.data.meshes.new(name); me.from_pydata(P, [], Q); ly = me.uv_layers.new(name="UVMap"); ly.data.foreach_set("uv", np.array([x for f in UV for x in f], np.float32).ravel())
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o); bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode="OBJECT"); me.shade_smooth()
    try: bpy.ops.object.shade_auto_smooth(angle=math.radians(50))
    except Exception: pass
    for m_ in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=m_.name)
    for b in arm.data.bones: o.vertex_groups.new(name=b.name)
    o.vertex_groups["head"].add(list(range(len(me.vertices))), 1.0, "REPLACE"); o.parent = arm; o.matrix_parent_inverse = arm.matrix_world.inverted(); o.modifiers.new("Armature", "ARMATURE").object = arm
    mt = bpy.data.materials.new("M_" + name); me.materials.append(mt); bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    bpy.data.libraries.write(OUT + name + ".blend", {o, arm}); d = np.array([T.find_nearest(Vector(p))[3] for p in P[::7]]); cp = fr[0][int(np.argmin(np.abs(fr[4] - fr[4][-1] * cup)))]
    print("STRAP %s: %d triangles, %.1f cm of strap, under the chin at y %.3f z %.3f, ears at y %.3f z %.3f, farthest off him %.1f cm" % (name, len(me.polygons), fr[4][-1] * 100, cp[1], cp[2], ear[:, 1].mean() if len(ear) else 0, ear[:, 2].min() if len(ear) else 0, d.max() * 100), flush=True); bpy.data.objects.remove(o)


SLIDER = (-0.012, 1.640); CHIN = {"O": -0.108}
with bpy.data.libraries.load(CH + "SK_ZS_OpA/SK_ZS_OpA.blend") as (s, d): d.objects = list(s.objects)
arm = [o for o in d.objects if o.type == "ARMATURE"][0]; sc.collection.objects.link(arm); bpy.context.view_layer.update()
for c in A["men"]:
    for over in A["over"].split(","): build(c, over, arm)
