# The operator's belts, built rather than scanned: one taut band drawn round the hips of every trouser and shirt there is,
# with pouches, holster and buckle (Meshy models, m_<name>.glb) seated on it. Soft pouches bend with the band, the holster
# stays stiff, and each leans out just enough to clear the hip below it. Two sizes: over a shirt, and (_l) over a jacket.
#   blender -b --factory-startup --python Tools/Seal/make_belt.py [-- textures 0]
# Writes Saved/Blender/Seal/gear/g_belt_{war,slick,hip}[_l].fbx/.blend; all wear one set of pictures, g_belt_war_*.png.
import bpy, sys, os, time
import numpy as np
from mathutils import Matrix
from mathutils.geometry import convex_hull_2d
T0 = time.time(); ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip(argv[::2], argv[1::2]))
CH = ROOT + "/Saved/Blender/Meshy/"; OUT = ROOT + "/Saved/Blender/Seal/gear/"; GLB = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/m_"
def log(*a): print("BELT %5.1fs" % (time.time() - T0), *a, flush=True)
def only(*o):
    bpy.ops.object.select_all(action="DESELECT")
    for x in o: x.select_set(True)
    bpy.context.view_layer.objects.active = o[0]
def vnp(o): c = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", c); return c.reshape(-1, 3)
bpy.ops.wm.open_mainfile(filepath=CH + "SK_ZS_OpA/SK_ZS_OpA.blend"); scene = bpy.context.scene
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; body = [o for o in bpy.data.objects if o.type == "MESH"][0]; H = {b.name: np.array(arm.matrix_world @ b.head_local) for b in arm.data.bones}
bpy.data.objects.remove(body); RIGHT = np.sign(H["hand_r"][0])

# ---- the hips it goes round
CLOTH = {}
for c in "ABCDEFGHIJKLMNOP":
    had = set(bpy.data.objects); got = []
    for part in ("Top", "Legs"):      # (as waist_fit.py left them)
        bpy.ops.import_scene.fbx(filepath=CH + "SK_ZS_Op%s/SK_ZS_Op%s_%s.fbx" % (c, c, part))
    got = [o for o in bpy.data.objects if o not in had]
    for o in [o for o in got if o.type == "MESH"]: bpy.context.view_layer.update(); M = np.array(o.matrix_world); v = vnp(o) @ M[:3, :3].T + M[:3, 3]; CLOTH[c + o.name.split(".")[0][-4:]] = v[(np.abs(v[:, 0]) < 0.235) & (v[:, 2] > 0.66) & (v[:, 2] < 1.2)]
    for o in got: bpy.data.objects.remove(o)
CY = 0.008; NT = 1440; TH = np.arange(NT) * 2 * np.pi / NT; ZS = np.arange(0.70, 1.13, 0.01)      # (angle 0 at the buckle, growing towards his left)
SX = -RIGHT
def hips(jackets):
    use = [v for k, v in CLOTH.items() if k[1:] == "Legs" or jackets or k[0] in "ABCEGIL"]; R = []; out = []
    for z in ZS:
        p = np.concatenate([v[np.abs(v[:, 2] - z) < 0.007] for v in use])[:, :2]; h = p[convex_hull_2d([tuple(q) for q in p.tolist()])]; a = np.arctan2((h[:, 0]) * SX, -(h[:, 1] - CY)) % (2 * np.pi); o = np.argsort(a); h = h[o]; a = a[o]
        h = np.vstack([h, h[:1]]); n = [np.linspace(0, 1, 60, endpoint=False)[:, None] * (h[i + 1] - h[i]) + h[i] for i in range(len(h) - 1)]; n = np.concatenate(n); a = np.arctan2(n[:, 0] * SX, -(n[:, 1] - CY)) % (2 * np.pi); o = np.argsort(a); R.append(np.interp(TH, a[o], np.hypot(n[:, 0], n[:, 1] - CY)[o], period=2 * np.pi))
    R = np.array(R); w = np.exp(-(np.arange(-20, 21) / 8.0) ** 2 / 2); w /= w.sum()      # (corners of the hull eased)
    return np.array([np.convolve(np.r_[r[-20:], r, r[:20]], w, "valid") for r in R])
def ring(R, z):      # points and outward normals at height z, for every angle
    k = np.clip((z - ZS[0]) / 0.01, 0, len(ZS) - 1.001); i = int(k); r = R[i] * (1 - k + i) + R[i + 1] * (k - i); P = np.stack([np.sin(TH) * SX * r, CY - np.cos(TH) * r], 1); T = np.roll(P, -1, 0) - np.roll(P, 1, 0); T /= np.linalg.norm(T, axis=1)[:, None]; N = np.stack([-T[:, 1], T[:, 0]], 1); N *= np.sign((N * (P - (0, CY))).sum(1))[:, None]
    return P, N

# ---- the pouches: name -> height in metres, squeeze in depth, triangles, tile in the picture (x, y, size as shares), stiff
MOD = {"holster": (0.265, 1.0, 8000, (0, .5, .5), 1), "riflemag": (0.185, 0.95, 7000, (.5, .5, .5), 0), "medical": (0.125, 0.75, 5000, (0, 0, .5), 0), "pistolmag": (0.145, 0.75, 5000, (.5, 0, .25), 0), "dump": (0.23, 0.42, 4000, (.75, 0, .25), 0), "buckle": (0.052, 0.9, 3000, (.5, .25, .25), 0)}
ATNAME = "g_belt_war"; SET2 = A.get("set") == "2"      # (the second pair of belts, with pictures of their own: --set 2)
if SET2:
    ATNAME = "g_belt_patrol"
    MOD = {"grenades": (0.105, 0.85, 8000, (0, .5, .5), 0), "canteen": (0.215, 0.95, 7000, (.5, .5, .5), 0), "knife": (0.27, 0.95, 6000, (0, 0, .5), 1), "tool": (0.135, 0.85, 5000, (.5, 0, .25), 0), "medical": (0.125, 0.75, 5000, (.75, 0, .25), 0), "buckle": MOD["buckle"]}
PX = 4096; ATLAS = {k: np.zeros((PX, PX, n), np.float32) for k, n in (("BaseColor", 3), ("Normal", 3), ("Roughness", 1), ("Metallic", 1))}; GREY = 0.32
def picture(im, px):
    im = im.copy(); im.scale(px, px); a = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(px, px, 4)[..., :3]
MESH = {}
for n, (h, sq, tris, tile, stiff) in MOD.items():
    had = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=GLB + n + ".glb"); new = [o for o in bpy.data.objects if o not in had]; o = [o for o in new if o.type == "MESH"][0]; only(o); bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for x in new:
        if x is not o: bpy.data.objects.remove(x)
    if A.get("textures") != "0":
        nt = o.data.materials[0].node_tree; b = [x for x in nt.nodes if x.type == "BSDF_PRINCIPLED"][0]
        def src(sock):      # the picture behind a socket, and which channel of it
            if not b.inputs[sock].links: return None, 0
            l = b.inputs[sock].links[0]; ch = 0
            while l.from_node.type != "TEX_IMAGE":
                if l.from_node.type in ("SEPARATE_COLOR", "SEPRGB"): ch = [s.name for s in l.from_node.outputs].index(l.from_socket.name)
                q = [i for i in l.from_node.inputs if i.links and i.name not in ("Factor", "Fac")]
                if not q: return None, 0
                l = q[0].links[0]
            return l.from_node.image, ch
        px = int(PX * tile[2]); x0, y0 = int(PX * tile[0]), int(PX * tile[1]); sl = np.s_[y0:y0 + px, x0:x0 + px]
        for im in {src(s)[0] for s in ("Base Color", "Normal", "Roughness", "Metallic")} - {None}: im.colorspace_settings.name = "Non-Color"      # (as stored)
        c = picture(src("Base Color")[0], px); lum = c @ np.array([.3, .59, .11], np.float32); sat = (c.max(2) - c.min(2)) / np.maximum(c.max(2), 1e-3); cloth = (lum > 0.17) & (sat < 0.4)
        if n in ("holster", "knife"): cloth[:] = False
        if cloth.mean() > 0.05: k = np.clip((lum - 0.13) / 0.06, 0, 1)[..., None] * (sat < 0.4)[..., None]; g = np.repeat((lum * GREY / np.median(lum[cloth]))[..., None], 3, 2); c = c * (1 - k) + g * k      # (all the cloth one grey: the game prints or dyes it)
        ATLAS["BaseColor"][sl] = c; im, _ = src("Normal"); ATLAS["Normal"][sl] = picture(im, px) if im else (0.5, 0.5, 1)
        for s, d in (("Roughness", 0.8), ("Metallic", 0.0)): im, ch = src(s); ATLAS[s][sl] = picture(im, px)[..., ch:ch + 1] if im else d
    m = o.modifiers.new("d", "DECIMATE"); m.ratio = tris / len(o.data.polygons); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d")
    v = vnp(o); mn, mx = v.min(0), v.max(0); s = h / (mx[2] - mn[2]); v = np.stack([(v[:, 0] - (mn[0] + mx[0]) / 2) * s, (mx[1] - v[:, 1]) * s * sq, (v[:, 2] - (mn[2] + mx[2]) / 2) * s], 1)      # (x along the belt, y out from its back, z up)
    ly = o.data.uv_layers.active; uv = np.empty(len(o.data.loops) * 2, np.float32); ly.data.foreach_get("uv", uv); uv = uv.reshape(-1, 2) % 1.0; uv = uv * tile[2] + np.array(tile[:2]); F = np.empty(len(o.data.polygons) * 3, np.int32); o.data.loops.foreach_get("vertex_index", F); MESH[n] = (v, F.reshape(-1, 3), uv); bpy.data.objects.remove(o); log(n, "%.0f x %.0f x %.0f mm" % tuple(np.ptp(v, axis=0) * 1000), len(MESH[n][1]), "triangles")

# ---- the band's own cloth: a strip 114 mm long that repeats, webbing loops tacked every 38 mm (upper half of its tile), plain webbing (lower half)
if A.get("textures") != "0":
    q = PX // 4; hh = q // 2; mm = 114.0 / q; X, Y = np.meshgrid(np.arange(q) * mm, np.arange(hh) * mm); rng = np.random.default_rng(3); noise = rng.normal(0, 1, (hh, q)).astype(np.float32); weave = 0.05 * np.sin(X * 2 * np.pi / 0.89) * np.sin(Y * 2 * np.pi / 0.95)
    def strip(mid, half):
        e = np.clip((half - np.abs(Y - mid)) / 0.7, 0, 1); u = np.abs(((X + 19) % 38) - 19) / 19; return e * (0.35 + 1.3 * np.sqrt(np.clip(1 - (1 - np.clip(u * 1.02, 0, 1)) ** 4, 0, 1))) * (1 + 0.06 * np.sin(Y * 2 * np.pi / 1.6)), e * (np.abs(((X + 19) % 38) - 19) < 1.1)
    a1, t1 = strip(16, 9.5); a2, t2 = strip(41, 9.5); hi_ = a1 + a2 + weave; tack = np.clip(t1 + t2, 0, 1); lo_ = 0.14 * np.abs(np.sin(X * np.pi / 1.9)) + weave * 0.6; st = ((np.abs(Y - 5) < 0.35) | (np.abs(Y - 52) < 0.35)) & ((X % 3.0) < 2.1); lo_ += 0.25 * st
    x0, y0 = int(PX * .75), int(PX * .25)
    for j, (hgt, dark) in enumerate(((lo_, 0.10 * st), (hi_, 0.35 * tack))):
        sl = np.s_[y0 + j * hh:y0 + (j + 1) * hh, x0:x0 + q]; dx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) / (2 * mm); dy = np.gradient(hgt, axis=0) / mm; nn = np.stack([-dx, -dy, np.ones_like(dx)], 2) ; nn /= np.linalg.norm(nn, axis=2)[..., None]; ATLAS["Normal"][sl] = nn * 0.5 + 0.5
        ATLAS["BaseColor"][sl] = np.clip(GREY * (0.80 + 0.13 * np.clip(hgt, 0, 1.6) + 0.035 * noise) * (1 - dark), 0, 1)[..., None]; ATLAS["Roughness"][sl] = 0.86; ATLAS["Metallic"][sl] = 0
    for k, a in ATLAS.items():
        im = bpy.data.images.new("a" + k, PX, PX, alpha=False); im.colorspace_settings.name = "Non-Color"; full = np.ones((PX, PX, 4), np.float32); full[..., :3] = a; im.pixels.foreach_set(full.ravel()); im.filepath_raw = OUT + ATNAME + "_" + k + ".png"; im.file_format = "PNG"; im.save(); bpy.data.images.remove(im)
    if os.path.exists(OUT + ATNAME + "_AO.png"): os.remove(OUT + ATNAME + "_AO.png")      # (the old scanned belt's)
    log("pictures")

# ---- put together. What hangs where: (piece, centimetres along from the buckle towards his left (minus: his right), height of its middle from the band's)
WEAR = {"war": (0.055, 0.0062, [("buckle", 0, 0), ("pistolmag", 15, -.012), ("riflemag", 29, -.022), ("dump", 44, -.088), ("medical", 58, -.008)]),
        "slick": (0.045, 0.0042, [("buckle", 0, 0), ("pistolmag", 27, -.012)]),
        "hip": (0.055, 0.0062, [("holster", -28, -.055)])}      # (the holster on its own, for whoever has none on his thigh: no band)
if SET2: WEAR = {"patrol": (0.055, 0.0062, [("buckle", 0, 0), ("grenades", 17, -.010), ("canteen", 44, -.075), ("medical", 58, -.008), ("knife", -22, -.085)]),
                 "sapper": (0.055, 0.0062, [("buckle", 0, 0), ("tool", 14, -.012), ("tool", 23, -.012), ("grenades", 36, -.010), ("grenades", 54, -.010), ("medical", -20, -.008)])}
for size in ("", "_l"):
    R = hips(size == "_l")
    for kind, (tall, thick, hang) in WEAR.items():
        zc = 1.004; dip = lambda t: -0.010 * np.cos(t)      # (a little lower at the buckle)
        lvl = [ring(R, zc + u * tall) for u in np.linspace(-.5, .5, 6)]; mid, NR = ring(R, zc); rad = np.max([np.hypot(p[:, 0], p[:, 1] - CY) for p, _ in lvl], 0) * .5 + np.hypot(mid[:, 0], mid[:, 1] - CY) * .5 + 0.0012
        base = np.stack([np.sin(TH) * SX * rad, CY - np.cos(TH) * rad], 1); seg = np.linalg.norm(np.roll(base, -1, 0) - base, axis=1); arc = np.r_[0, np.cumsum(seg)]; total = arc[-1]
        def at(s): s = np.asarray(s) % total; t = np.interp(s, arc, np.r_[TH, 2 * np.pi]); P = np.stack([np.interp(t, TH, base[:, i], period=2 * np.pi) for i in (0, 1)], -1); n = np.stack([np.interp(t, TH, NR[:, i], period=2 * np.pi) for i in (0, 1)], -1); return P, n / np.linalg.norm(n, axis=-1)[..., None], t
        V, F, UV = [], [], []; nv = 0
        # the band: a flat tube, its corners eased, the outside in four rows
        half = tall / 2; prof = [(-half + .0015, 0), (-half, thick * .5), (-half + .0015, thick), (-half * .4, thick), (half * .4, thick), (half - .0015, thick), (half, thick * .5), (half - .0015, 0)]; reps = int(round(total / 0.114)); col = reps * 12; s = np.linspace(0, total, col + 1)[:-1]; P, N, t = at(s); np_ = len(prof)
        for z, d in prof: V.append(np.c_[P + N * d, zc + z + dip(t)])
        f = []; uv = []; cell = lambda i, j: (((i % 12) / 12.0) * .25 + .75, .25 + (.125 if kind in ("war", "patrol") else 0) + .125 * np.clip((prof[j][0] + half) / tall, 0.02, 0.98))
        for j in range(np_):
            for i in range(col):
                j2 = (j + 1) % np_; i2 = (i + 1) % col; q = [(i, j), (i + 1, j), (i + 1, j2), (i, j2)]; w = [j * col + i, j * col + i2, j2 * col + i2, j2 * col + i]; u = [(((i % 12 + (0 if a == i else 1)) / 12.0) * .25 + .75, cell(0, b)[1]) for a, b in q]
                f += [(w[0], w[1], w[2]), (w[0], w[2], w[3])]; uv += [u[0], u[1], u[2], u[0], u[2], u[3]]
        F.append(np.array(f)); UV.append(np.array(uv, np.float32)); nv = col * np_
        if kind == "hip": V, F, UV, nv = [], [], [], 0
        for n, cm, dz in hang:
            v, tf, tuv = MESH[n]; s0 = cm / 100.0 * (total / 1.16 if abs(cm) > 5 else 1); stiff = MOD[n][4]; x = v[:, 0]; lo_z, hi_z = v[:, 2].min() + dz, v[:, 2].max() + dz; P0, N0, t0 = at(s0); w_ = np.abs(((TH - t0 + np.pi) % (2 * np.pi)) - np.pi) < (np.ptp(x) / 2 / 0.19)
            lean = 0.0; pad = thick - (0.004 if n != "buckle" else 0.004)
            for z in np.arange(-0.02, lo_z, -0.01): Pz, _ = ring(R, zc + z + float(dip(t0))); lean = max(lean, (float(((Pz[w_] - base[w_]) * NR[w_]).sum(1).max()) - pad + 0.002) / -z)
            lean = min(lean, 0.45); y = v[:, 1] + pad - np.where(v[:, 2] + dz < 0, (v[:, 2] + dz) * lean, (v[:, 2] + dz) * lean * (0.0 if n == "holster" else 0.5)); y = y if n != "holster" else v[:, 1] + pad - (v[:, 2] + dz) * lean
            # x runs to the picture's right, which on him is towards his right as seen from in front
            if stiff: T = np.array([-N0[1], N0[0]]); T = -T if (T * (at(s0 + .01)[0] - P0)).sum() > 0 else T; q = P0 + T * x[:, None] + N0 * y[:, None]
            else: Pb, Nb, _ = at(s0 - x); q = Pb + Nb * y[:, None]
            V.append(np.c_[q, zc + v[:, 2] + dz + dip(t0)]); F.append(tf + nv); UV.append(tuv); nv += len(v); log(kind + size, n, "leans %.0f degrees" % np.degrees(np.arctan(lean)))
        V = np.concatenate(V); F = np.concatenate(F); UV = np.concatenate(UV); NAME = "g_belt_" + kind + size
        me = bpy.data.meshes.new(NAME); me.from_pydata(V.tolist(), [], F.tolist()); ly = me.uv_layers.new(name="UVMap"); ly.data.foreach_set("uv", UV.astype(np.float32).ravel()); me.shade_smooth(); o = bpy.data.objects.new(NAME, me); scene.collection.objects.link(o)
        # which way the band faces: a triangle on its outside must look out
        k = 0 if kind == "hip" else col * np_ * 2; a = V[F[k // np_ * 3]]; no = np.cross(a[1] - a[0], a[2] - a[0]); 
        if k and (no[:2] * (a.mean(0)[:2] - (0, CY))).sum() < 0:
            import bmesh
            bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table(); bmesh.ops.reverse_faces(bm, faces=bm.faces[:k]); bm.to_mesh(me); bm.free()
        for b in arm.data.bones: o.vertex_groups.new(name=b.name)
        o.vertex_groups["pelvis"].add(list(range(len(V))), 1.0, "REPLACE"); o.parent = arm; o.matrix_parent_inverse = arm.matrix_world.inverted(); o.modifiers.new("Armature", "ARMATURE").object = arm
        mt = bpy.data.materials.new("M_" + NAME); mt.use_nodes = True; tx = mt.node_tree.nodes.new("ShaderNodeTexImage"); tx.image = bpy.data.images.load(OUT + ATNAME + "_BaseColor.png", check_existing=True); mt.node_tree.links.new(tx.outputs["Color"], mt.node_tree.nodes["Principled BSDF"].inputs["Base Color"]); mt.node_tree.nodes.active = tx; me.materials.append(mt); only(o); arm.select_set(True); bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        bpy.data.libraries.write(OUT + NAME + ".blend", {o, arm}); log("made", NAME, "%.2f m round," % total, len(F), "triangles"); bpy.data.objects.remove(o)
