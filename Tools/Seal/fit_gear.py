# Fits one piece of Meshy gear (helmet, hat, headset, goggles, scarf, plate carrier, pack, belt ...) onto the operator:
# cuts it down, bakes its detail, sets it where Tools/Seal/gear.json says, pushes it out of the clothes where they come
# through, and skins it to the bones it hangs on, so the game wears it as one more mesh on his skeleton.
#   blender -b --factory-startup --python Tools/Seal/fit_gear.py -- --name helm_mich [--body SK_ZS_OpA] [--bake 1] [--over SK_ZS_OpA,SK_ZS_OpB]
# Reads SourceArt/ThirdParty/SealAfghan/glb/g_<name>.glb and the pictures glb_extract.py takes out of it. Writes
# Saved/Blender/Seal/gear/g_<name>.fbx, .blend and textures. Baked maps are kept: --bake 0 fits again without baking.
import bpy, sys, os, time, json, shutil
import numpy as np
from mathutils import Matrix, Vector, Euler
from mathutils.bvhtree import BVHTree
T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:]
A = {"body": "SK_ZS_OpA", "bake": "1", "over": "", "jacket": "0"}      # (--jacket 1: a second, looser size, g_<name>_l, for the thick tops)
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
N = A["name"]; NAME = "g_" + N; C = json.load(open(ROOT + "/Tools/Seal/gear.json"))[N]; CH = ROOT + "/Saved/Blender/Meshy/"
OUT = ROOT + "/Saved/Blender/Seal/gear/"; os.makedirs(OUT, exist_ok=True); SRC = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/" + NAME
JAC = A["jacket"] == "1"; TOPS = ["SK_ZS_Op" + c for c in ("DFHJKMNOPR" if JAC else "ABCEGILQST")]
def log(*a): print("GEAR %5.1fs %s: %s" % (time.time() - T0, N, " ".join(str(x) for x in a)), flush=True)
def only(*objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]
def vnp(o):
    co = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", co); return co.reshape(-1, 3)
def world(o): M = np.array(o.matrix_world); return vnp(o) @ M[:3, :3].T + M[:3, 3]
bpy.ops.wm.open_mainfile(filepath=CH + A["body"] + "/" + A["body"] + ".blend"); scene = bpy.context.scene
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; body = [o for o in bpy.data.objects if o.type == "MESH"][0]
B = world(body); H = {b.name: np.array(arm.matrix_world @ b.head_local) for b in arm.data.bones}
cut_blend = OUT + NAME + "_cut.blend"
if "from" in C:      # (another piece's model with something taken off: the headset without its band)
    for x in ("_cut.blend", "_BaseColor.png", "_Normal.png", "_AO.png", "_Metallic.png", "_Roughness.png"):
        if os.path.exists(OUT + "g_" + C["from"] + x): shutil.copyfile(OUT + "g_" + C["from"] + x, OUT + NAME + x)
    A["bake"] = "0"
if A["bake"] == "1" or not os.path.exists(cut_blend):
    had = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=SRC + ".glb"); new = [o for o in bpy.data.objects if o not in had]
    hi = max([o for o in new if o.type == "MESH"], key=lambda o: len(o.data.vertices)); only(hi)
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for o in new:
        if o is not hi: bpy.data.objects.remove(o)
    n0 = len(hi.data.polygons); lo = hi.copy(); lo.data = hi.data.copy(); scene.collection.objects.link(lo); lo.name = "LO"
    detailed = n0 > C["tris"] * 1.5      # (a small model brings its own normal map; a big scan has its detail baked)
    only(lo); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-6); bpy.ops.object.mode_set(mode="OBJECT")
    if detailed:
        m = lo.modifiers.new("cut", "DECIMATE"); m.ratio = C["tris"] / n0; m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="cut")
    try: bpy.ops.mesh.customdata_custom_splitnormals_clear()
    except Exception: pass
    lo.data.shade_smooth(); hi.data.shade_smooth(); size = float(np.ptp(vnp(hi), axis=0).max())
    def mat(name, normal):
        mt = bpy.data.materials.new(name); mt.use_nodes = True; nt = mt.node_tree
        if normal and os.path.exists(normal):
            t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(normal); t.image.colorspace_settings.name = "Non-Color"
            q = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(t.outputs["Color"], q.inputs["Color"]); nt.links.new(q.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
        return mt
    hi.data.materials.clear(); hi.data.materials.append(mat("HI", SRC + "_normal.png")); lom = mat("LOM", None); lo.data.materials.clear(); lo.data.materials.append(lom)
    scene.render.engine = "CYCLES"; pr = bpy.context.preferences.addons["cycles"].preferences
    for dev in ("OPTIX", "CUDA"):
        try:
            pr.compute_device_type = dev; pr.get_devices()
            if any(x.type == dev for x in pr.devices):
                for x in pr.devices: x.use = x.type == dev
                scene.cycles.device = "GPU"; break
        except Exception: pass
    body.hide_render = True
    def bake(kind, px, samples, **kw):
        scene.cycles.samples = samples; im = bpy.data.images.new(kind, px, px, alpha=False); im.colorspace_settings.name = "Non-Color"
        t = lom.node_tree.nodes.new("ShaderNodeTexImage"); t.image = im; lom.node_tree.nodes.active = t
        if kind == "AO": hi.hide_render = True; only(lo); bpy.ops.object.bake(type=kind, use_selected_to_active=False, margin=16); hi.hide_render = False
        else: only(hi, lo, active=lo); bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=0.012 * size, max_ray_distance=0.04 * size, margin=16, **kw)
        im.filepath_raw = OUT + NAME + {"AO": "_AO.png", "NORMAL": "_Normal.png"}[kind]; im.file_format = "PNG"; im.save(); lom.node_tree.nodes.remove(t)
    if C.get("strips"): shutil.copyfile(SRC + "_normal.png", OUT + NAME + "_Normal.png")      # (a hood of loose strips: seen from the cut one, the full one's lie every way, and the light on them looked like crumpled foil)
    elif detailed: bake("NORMAL", 4096 if C["tris"] > 40000 else 2048, 4, normal_space="TANGENT")
    else: shutil.copyfile(SRC + "_normal.png", OUT + NAME + "_Normal.png")
    scene.world = bpy.data.worlds.new("w"); scene.world.light_settings.distance = 0.10 * size; bake("AO", 1024, 48)
    if C.get("strips"):      # (every strip shades the one under it to black: half of that is plenty)
        im = bpy.data.images.load(OUT + NAME + "_AO.png", check_existing=False); im.colorspace_settings.name = "Non-Color"; q = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(q); q = q.reshape(-1, 4); q[:, :3] = 0.5 + 0.5 * q[:, :3]; im.pixels.foreach_set(q.ravel()); im.save()
    for a, b in ((".png", "_BaseColor.png"), ("_metallic.png", "_Metallic.png"), ("_roughness.png", "_Roughness.png")):
        if os.path.exists(SRC + a): shutil.copyfile(SRC + a, OUT + NAME + b)
    bpy.data.objects.remove(hi); body.hide_render = False; lo.data.materials.clear()
    bpy.data.libraries.write(cut_blend, {lo}); log("cut", n0, "->", len(lo.data.polygons), "and baked")
else:
    with bpy.data.libraries.load(cut_blend) as (src, dst): dst.objects = list(src.objects)
    lo = dst.objects[0]; scene.collection.objects.link(lo)

# ---- in place
G = vnp(lo); R = np.array(Euler([np.radians(x) for x in C.get("rot", (0, 0, 0))]).to_matrix()); G = G @ R.T
if C.get("mirror"): G[:, 0] *= -1; lo.data.flip_normals()
mn, mx = G.min(0), G.max(0)
sc = C["w"] / (mx[0] - mn[0]) if "w" in C else C["h"] / (mx[2] - mn[2]); st = np.array(C.get("stretch", (1, 1, 1))); G = (G - (mn + mx) / 2) * sc * st
on = C["on"]; at = np.array(C["at"], np.float32); half = (mx - mn) / 2 * sc * st
hz = H["head"][2]; skull = B[(B[:, 2] > hz + 0.09)]; crown = skull[:, 2].max(); hc = np.array([0, (skull[:, 1].min() + skull[:, 1].max()) / 2, crown])
sh = (H["upperarm_l"] + H["upperarm_r"]) / 2; chest = B[(np.abs(B[:, 0]) < 0.12) & (np.abs(B[:, 2] - (sh[2] - 0.13)) < 0.05)]; cy = (chest[:, 1].min() + chest[:, 1].max()) / 2
top = B[(np.abs(np.abs(B[:, 0]) - 0.125) < 0.012) & (B[:, 2] > sh[2] - 0.05) & (B[:, 2] < hz)][:, 2]; shz = float(np.percentile(top, 98))
hip = B[(np.abs(B[:, 2] - H["pelvis"][2] - 0.05) < 0.02) & (np.abs(B[:, 0]) < 0.24)]
anchor = {"head": hc, "eyes": np.array([0, B[(np.abs(B[:, 2] - crown + 0.122) < 0.012) & (np.abs(B[:, 0]) < 0.045)][:, 1].min() + half[1], crown - 0.142]), "neck": np.array([0, H["neck_01"][1], H["neck_01"][2]]), "torso": np.array([0, cy, shz - half[2]]), "back": np.array([0, chest[:, 1].max() + half[1], shz - half[2]]),
          "waist": np.array([0, (hip[:, 1].min() + hip[:, 1].max()) / 2, H["pelvis"][2] + 0.05]), "thigh_r": H["thigh_r"] if H["thigh_r"][0] < 0 else H["thigh_r"]}[on]
log("size %.3f x %.3f x %.3f m, anchor" % tuple(half * 2), np.round(anchor, 3), "crown %.3f shoulder %.3f chest depth %.3f" % (crown, shz, np.ptp(chest[:, 1])))
if "strap" in C:      # (a chin strap hangs open in the picture: what is below this height is drawn up)
    zc = half[2] - C["strap"][0] * 2 * half[2]; k = G[:, 2] < zc; G[k, 2] = zc + (G[k, 2] - zc) * C["strap"][1]; G[k, 1] += C["strap"][2] * np.clip((zc - G[k, 2]) / 0.08, 0, 1)
G = (G + anchor + at).astype(np.float32)
def drop_(keep):
    global G
    import bmesh
    bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not keep[v.index]], context="VERTS"); G = G[keep]; bm.to_mesh(lo.data); bm.free()
for b_ in C.get("drop", []):      # (loose scraps and what has no business there: boxes in shares of its own size, x y z)
    u_ = (G - G.min(0)) / np.ptp(G, axis=0); k_ = np.all([(u_[:, i] >= b_[2 * i]) & (u_[:, i] <= b_[2 * i + 1]) for i in range(3)], 0); drop_(~k_); log("dropped", int(k_.sum()), "points")
if "smoked" in C:      # (a visor modelled as grey glass: its faces take the colour of one dark, glossy spot. A box in shares, and the spot)
    b_ = C["smoked"]; u_ = (G - G.min(0)) / np.ptp(G, axis=0); k_ = np.all([(u_[:, i] >= b_[2 * i]) & (u_[:, i] <= b_[2 * i + 1]) for i in range(3)], 0); ly_ = lo.data.uv_layers.active.data
    im_ = bpy.data.images.load(OUT + NAME + "_BaseColor.png"); px_ = np.empty(im_.size[0] * im_.size[1] * 4, np.float32); im_.pixels.foreach_get(px_); px_ = px_.reshape(im_.size[1], im_.size[0], 4)[..., :3]; duv = None
    for p_ in lo.data.polygons:      # (the darkest face that is not on it)
        if any(k_[v] for v in p_.vertices): continue
        q_ = np.mean([ly_[l].uv for l in p_.loop_indices], 0); c_ = float(px_[int(q_[1] % 1 * (im_.size[1] - 1)), int(q_[0] % 1 * (im_.size[0] - 1))].mean())
        if duv is None or c_ < duv[0]: duv = (c_, q_)
    n_ = 0
    for p_ in lo.data.polygons:
        if all(k_[v] for v in p_.vertices):
            n_ += 1
            for l in p_.loop_indices: ly_[l].uv = duv[1]
    log("smoked", n_, "faces")
if C.get("unstrap"):      # (the modelled chin straps hang open and fit nobody: cut off under the rim, and chin_strap.py makes each man his own)
    r_ = np.hypot(G[:, 0], G[:, 1] - hc[1]); th_ = ((np.arctan2(G[:, 1] - hc[1], G[:, 0]) / (2 * np.pi) + 1) % 1 * 72).astype(int) % 72; up_ = G[:, 2] > crown - 0.13
    R_ = np.array([np.percentile(r_[up_ & (th_ == b)], 99.5) if (up_ & (th_ == b)).sum() > 3 else np.nan for b in range(72)]); R_ = np.where(np.isnan(R_), np.nanmedian(R_), R_)
    z_ = np.array([G[(th_ == b) & (r_ > R_[b] - 0.017), 2].min() for b in range(72)]); z_ = np.median(np.stack([np.roll(z_, k) for k in range(-3, 4)]), 0)
    import bmesh      # (sliced along a soft line round the rim and closed, not torn off face by face; then whatever small thing hangs by nothing goes)
    g_ = np.exp(-0.5 * (np.arange(-6, 7) / 2.0) ** 2); z_ = sum(w * np.roll(z_, k) for w, k in zip(g_ / g_.sum(), range(-6, 7)))
    def rim_at(q): a_ = (np.arctan2(q[:, 1] - hc[1], q[:, 0]) / (2 * np.pi)) % 1 * 72 - 0.5; return np.interp(a_, np.arange(-1, 74), np.r_[z_[-1], z_, z_[0], z_[1]]), np.interp(a_, np.arange(-1, 74), np.r_[R_[-1], R_, R_[0], R_[1]])
    was_ = len(G); F0_ = G.copy(); F0_[:, 2] -= rim_at(G)[0]; lo.data.vertices.foreach_set("co", F0_.astype(np.float32).ravel()); bm = bmesh.new(); bm.from_mesh(lo.data); ly_ = bm.loops.layers.uv.active
    everything = lambda: bm.verts[:] + bm.edges[:] + bm.faces[:]
    cut_ = bmesh.ops.bisect_plane(bm, geom=everything(), plane_co=(0, 0, -0.004), plane_no=(0, 0, -1), clear_outer=True)["geom_cut"]
    lid_ = bmesh.ops.holes_fill(bm, edges=[e for e in cut_ if isinstance(e, bmesh.types.BMEdge) and e.is_valid and e.is_boundary], sides=0)["faces"]
    lid_ = bmesh.ops.triangulate(bm, faces=lid_)["faces"] if lid_ else []; new_ = set(lid_)
    for f in lid_:      # (the closed edge in the colour of what it closes)
        f.smooth = False
        for l in f.loops:
            o_ = next((m for m in l.vert.link_loops if m.face not in new_), None)
            if o_ and ly_: l[ly_].uv = o_[ly_].uv
    bmesh.ops.bisect_plane(bm, geom=everything(), plane_co=(0, 0, C["unstrap"]), plane_no=(0, 0, 1)); bm.verts.ensure_lookup_table(); bm.verts.index_update()
    q_ = np.array([v.co[:] for v in bm.verts]); in_ = (np.hypot(q_[:, 0], q_[:, 1] - hc[1]) < rim_at(q_)[1] - 0.020) & (q_[:, 2] < C["unstrap"] - 1e-5)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if in_[v.index]], context="VERTS"); scraps_ = []; seen_ = set()
    for v in bm.verts:
        if v in seen_: continue
        st_ = [v]; seen_.add(v); all_ = []
        while st_:
            a_ = st_.pop(); all_.append(a_)
            for e_ in a_.link_edges:
                o_ = e_.other_vert(a_)
                if o_ not in seen_: seen_.add(o_); st_.append(o_)
        if len(all_) < 1500 and max(a.co.z for a in all_) < 0.030: scraps_ += all_
    n_ = len(scraps_); bmesh.ops.delete(bm, geom=scraps_, context="VERTS")
    for _ in range(6):      # (points and threads along the edge: a face that hangs on by one side only)
        thin_ = [f for f in bm.faces if sum(e.is_boundary for e in f.edges) >= 2 and max(v.co.z for v in f.verts) < 0.035]
        if not thin_: break
        bmesh.ops.delete(bm, geom=thin_, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    rimv_ = [(v, [e.other_vert(v) for e in v.link_edges if e.is_boundary]) for v in bm.verts if v.co.z < 0.035 and v.is_boundary]; rimv_ = [(v, o) for v, o in rimv_ if len(o) == 2]
    for _ in range(10):
        to_ = [(v, v.co * 0.5 + (o[0].co + o[1].co) * 0.25) for v, o in rimv_]
        for v, c_ in to_: v.co = c_
    bm.to_mesh(lo.data); bm.free()
    G = np.empty(len(lo.data.vertices) * 3, np.float32); lo.data.vertices.foreach_get("co", G); G = G.reshape(-1, 3); G[:, 2] += rim_at(G)[0]; lo.data.vertices.foreach_set("co", G.ravel())
    log("unstrapped: %d points, now %d; %d of scraps; %d faces close the edge; rim at %.3f to %.3f" % (was_, len(G), n_, len(lid_), z_.min(), z_.max()))
if "trim" in C:      # (everything above this height, as a share of its own, is cut away)
    import bmesh
    z0, z1 = G[:, 2].min(), G[:, 2].max(); lim = z0 + (z1 - z0) * C["trim"]; bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if G[v.index, 2] > lim], context="VERTS"); G = G[G[:, 2] <= lim]; bm.to_mesh(lo.data); bm.free(); log("trimmed to", len(G), "points")
E0_ = np.empty(len(lo.data.edges) * 2, np.int32); lo.data.edges.foreach_get("vertices", E0_); E0_ = E0_.reshape(-1, 2); G0_ = G.copy()
def torn(what):      # (edges pulled long: where a fit has frayed the model)
    if len(G) != len(G0_): return
    l0 = np.linalg.norm(G0_[E0_[:, 0]] - G0_[E0_[:, 1]], axis=1); l1 = np.linalg.norm(G[E0_[:, 0]] - G[E0_[:, 1]], axis=1); log("frayed after %s: %d edges, the longest %.1f cm" % (what, int(((l1 > 2.2 * l0) & (l1 > 0.006)).sum()), 100 * float(np.where(l1 > 2.2 * l0, l1, 0).max())))
if on == "torso":      # worn close: all the way round, at every height, the vest goes in or out until its inside lies on the cloth. Whole columns move, so pouches keep their shape
    from mathutils.geometry import convex_hull_2d
    NA = 72; zs = np.arange(G[:, 2].min() - 0.005, shz + 0.01, 0.01); need_r = np.zeros((len(zs), NA)); ba = (np.arange(NA) + 0.5) * 2 * np.pi / NA; w = []; mid = np.array([0.0, cy])
    for bn in TOPS:
        with bpy.data.libraries.load(CH + bn + "/" + bn + "_parts.blend") as (src, dst): dst.objects = [n for n in src.objects if n.endswith(("_Top", "_Legs"))]
        for o in dst.objects:
            scene.collection.objects.link(o); bpy.context.view_layer.update(); w_ = world(o); ag = {g.index for g in o.vertex_groups if g.name.startswith(("upperarm", "lowerarm", "hand"))}
            aw = np.array([sum(g.weight for g in v.groups if g.group in ag) for v in o.data.vertices], np.float32); w.append(w_[(aw < 0.25) & (w_[:, 2] > zs[0] - 0.02) & (w_[:, 2] < shz + 0.02) & (np.abs(w_[:, 0]) < 0.25)]); bpy.data.objects.remove(o)
    w = np.concatenate(w); body_r = np.zeros((len(zs), NA))
    for i, z in enumerate(zs):
        p = w[np.abs(w[:, 2] - z) < 0.008][:, :2]
        if len(p) < 30: body_r[i] = np.nan; continue
        h = p[convex_hull_2d([tuple(q) for q in p.tolist()])]; h = np.vstack([h, h[:1]]); q = np.concatenate([np.linspace(0, 1, 40, endpoint=False)[:, None] * (h[k + 1] - h[k]) + h[k] for k in range(len(h) - 1)]) - mid
        a = np.arctan2(q[:, 1], q[:, 0]) % (2 * np.pi); s_ = np.argsort(a); body_r[i] = np.interp(ba, a[s_], np.hypot(q[:, 0], q[:, 1])[s_], period=2 * np.pi)
    def soft(M, sa, sz):      # (eased round him and up him; NaN: nothing there to say)
        ok = ~np.isnan(M); V = np.where(ok, M, 0); K = ok.astype(float)
        for s_, ax in ((sa, 1), (sz, 0)):
            r_ = int(3 * s_) + 1; g_ = np.exp(-(np.arange(-r_, r_ + 1) / s_) ** 2 / 2); f_ = lambda y: np.convolve(np.r_[y[-r_:], y, y[:r_]] if ax else np.pad(y, r_, mode="edge"), g_, "valid"); V = np.apply_along_axis(f_, ax, V); K = np.apply_along_axis(f_, ax, K)
        return np.where(K > 1e-3, V / np.maximum(K, 1e-3), 0)
    for turn in range(5):
        d = G[:, :2] - mid; rr = np.hypot(d[:, 0], d[:, 1]); a = np.arctan2(d[:, 1], d[:, 0]) % (2 * np.pi); ia = (a / (2 * np.pi) * NA).astype(int) % NA; iz = np.clip(((G[:, 2] - zs[0]) / 0.01).round().astype(int), 0, len(zs) - 1); inner = np.full((len(zs), NA), np.nan); key = iz * NA + ia; o_ = np.argsort(key); k_, st = np.unique(key[o_], return_index=True)
        for q, x in zip(k_, np.split(rr[o_], st[1:])):
            if len(x) >= 4: inner[q // NA, q % NA] = np.percentile(x, 4)
        N_ = body_r + 0.004 - inner; N_[(ba[None] * 0 + zs[:, None]) > shz - 0.02] = np.nan
        M_ = soft(np.clip(N_, -0.10, 0.07), 3.0, 4.0) if turn == 0 else soft(np.where(np.isnan(N_), np.nan, np.clip(N_, 0, 0.05)), 1.6, 2.0) * 1.2
        fz_ = np.clip((G[:, 2] - zs[0]) / 0.01, 0, len(zs) - 1.001); i0 = fz_.astype(int); u = fz_ - i0; fa = a / (2 * np.pi) * NA - 0.5; j0 = np.floor(fa).astype(int); v_ = fa - j0; g2 = lambda ii, jj: M_[ii, jj % NA]
        mv = (1 - u) * ((1 - v_) * g2(i0, j0) + v_ * g2(i0, j0 + 1)) + u * ((1 - v_) * g2(i0 + 1, j0) + v_ * g2(i0 + 1, j0 + 1)); G[:, :2] += (d / np.maximum(rr, 1e-4)[:, None]) * mv[:, None] * np.stack([np.clip((shz - 0.09 - G[:, 2]) / 0.06, 0, 1), np.clip(rr / 0.06 - 0.5, 0, 1)], 1)      # (the shoulder straps stay where they are across him)
        if turn in (0, 4): log("round him: moved %.1f..%.1f cm; deepest still in %.1f cm" % (100 * mv.min(), 100 * mv.max(), 100 * np.nanmax(np.clip(N_, 0, 1))))
    # (column by column it frays what crosses from one to the next, most of all the straps: each lump of a few cm moves as one)
    cell = 0.02; c_ = np.floor(G0_ / cell).astype(int); u_, inv = np.unique(c_, axis=0, return_inverse=True); inv = inv.ravel(); n0 = np.bincount(inv); at__ = {tuple(c): i for i, c in enumerate(u_.tolist())}
    V_c = np.stack([np.bincount(inv, (G - G0_)[:, k], len(u_)) / n0 for k in range(3)], 1); nb = [[at__[k] for k in ((c[0] + x, c[1] + y, c[2] + z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1)) if k in at__] for c in u_.tolist()]
    for _ in range(3): V_c = np.array([V_c[b].mean(0) for b in nb])
    P_ = G0_ / cell - 0.5; b0 = np.floor(P_).astype(int); fr = P_ - b0; D_ = np.zeros((len(G), 3)); W_ = np.zeros(len(G))
    for x in (0, 1):
        for y in (0, 1):
            for z in (0, 1):
                w_ = np.abs(1 - x - fr[:, 0]) * np.abs(1 - y - fr[:, 1]) * np.abs(1 - z - fr[:, 2]); idx = np.array([at__.get(tuple(k), -1) for k in (b0 + (x, y, z)).tolist()]); ok = idx >= 0; D_[ok] += V_c[idx[ok]] * w_[ok, None]; W_ += w_ * ok
    torn("the columns"); G = G0_ + D_ / np.maximum(W_, 1e-6)[:, None]
    G = G.astype(np.float32); torn("round him")

if "hole" in C:      # (the eye slot: the model has cloth behind it. share of the width each side, heights as shares, how deep to leave the lip)
    import bmesh
    hx, h0, h1, lip = C["hole"]; mn2, mx2 = G.min(0), G.max(0); w2 = mx2 - mn2; cx = (mn2[0] + mx2[0]) / 2; zf = (G[:, 2] - mn2[2]) / w2[2]
    band = (np.abs(G[:, 0] - cx) < hx * w2[0]) & (zf > h0) & (zf < h1); yf = mn2[1] + w2[1] * 0.10
    kill = band & (G[:, 1] > yf + lip) & (G[:, 1] < mn2[1] + w2[1] * 0.55); bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if kill[v.index]], context="VERTS"); G = G[~kill]; bm.to_mesh(lo.data); bm.free(); log("opened: took", int(kill.sum()), "points")

# ---- on the heads: every face there is, put into one skin, so what fits it fits them all
def heads(part, gear=()):
    f = OUT + "_heads" + part + "".join("_" + g for g in gear) + ".npz"; src_ = [OUT + "g_%s.blend" % g for g in gear] + [CH + "SK_ZS_Op%s/SK_ZS_Op%s_parts.blend" % (c, c) for c in "ABCDEFGHIJKLMNOP"]; src_ = [s for s in src_ if os.path.exists(s)]
    if not os.path.exists(f) or os.path.getmtime(f) < max(os.path.getmtime(s) for s in src_):
        import bmesh
        whole = bmesh.new()
        for s in src_:
            with bpy.data.libraries.load(s) as (a_, b_): b_.objects = [n for n in a_.objects if n.endswith(part) or n == os.path.basename(s)[:-6]]
            o = b_.objects[0]; scene.collection.objects.link(o); bpy.context.view_layer.update(); w = world(o); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
            for v in bm.verts: v.co = Vector(w[v.index].tolist())
            bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-4); bmesh.ops.holes_fill(bm, edges=bm.edges, sides=0) if "/gear/" not in s else None; me = bpy.data.meshes.new("h"); bm.to_mesh(me); bm.free()
            q = bpy.data.objects.new("h", me); scene.collection.objects.link(q); only(q); m = q.modifiers.new("r", "REMESH"); m.mode = "VOXEL"; m.voxel_size = 0.0025; bpy.ops.object.modifier_apply(modifier="r")
            whole.from_mesh(q.data); bpy.data.objects.remove(q); bpy.data.objects.remove(o)
        me = bpy.data.meshes.new("all"); whole.to_mesh(me); whole.free(); q = bpy.data.objects.new("all", me); scene.collection.objects.link(q); only(q)
        m = q.modifiers.new("r", "REMESH"); m.mode = "VOXEL"; m.voxel_size = 0.0025; m = q.modifiers.new("s", "SMOOTH"); m.factor = 0.5; m.iterations = 6
        bpy.ops.object.modifier_apply(modifier="r"); bpy.ops.object.modifier_apply(modifier="s"); m = q.modifiers.new("t", "TRIANGULATE"); bpy.ops.object.modifier_apply(modifier="t")
        L = np.empty(len(q.data.polygons) * 3, np.int32); q.data.loops.foreach_get("vertex_index", L); np.savez(f, v=vnp(q), t=L.reshape(-1, 3)); bpy.data.objects.remove(q)
    d = np.load(f); return d["v"], d["t"]
def cut_(keep):
    global G
    import bmesh
    bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not keep[v.index]], context="VERTS"); G = G[keep]; bm.to_mesh(lo.data); bm.free()
if "skin" in C:
    # skin: [gap, room]: nothing nearer the head than gap; what stands off is drawn in, the farther the more, to within about room.
    # band: [from y, spread]: a headset's cups go out this far over the ears.  arms: [from y, times]: a pair of glasses reaches the ears.
    hv, ht = heads(C.get("over", "_HeadCap"), C.get("overgear", ())); HT = BVHTree.FromPolygons([tuple(p) for p in hv.tolist()], [tuple(x) for x in ht.tolist()]); gap, room = C["skin"][:2]
    if "arms" in C: y0, k = C["arms"]; y0 += G[:, 1].min(); b = G[:, 1] > y0; G[b, 1] = y0 + (G[b, 1] - y0) * k; G[b, 2] += C.get("rise", 0) * np.clip((G[b, 1] - y0) / 0.08, 0, 1)
    if "spread" in C: G[:, 0] += np.sign(G[:, 0]) * C["spread"] * np.clip((np.abs(G[:, 0]) - 0.05) / 0.02, 0, 1) * np.clip((C.get("spread_top", 1.795) - G[:, 2]) / 0.04, 0, 1)
    if "cutback" in C: cut_(G[:, 1] < C["cutback"])
    if "floor" in C:      # (what would hang down inside his shirt: cut off below this height at the front, at the back)
        a_, b_ = C["floor"]; cut_(G[:, 2] > a_ + (b_ - a_) * np.clip((G[:, 1] - H["neck_01"][1] + 0.05) / 0.08, 0, 1))
    if "hollow" in C:      # (linings, plugs and scraps the model has where his head goes)
        q_ = [HT.find_nearest(Vector(p.tolist()), 0.12) for p in G]; dd = np.array([(Vector(p.tolist()) - q[0]).dot(q[1]) if q[0] is not None else 9.0 for p, q in zip(G, q_)]); cut_(dd > -C["hollow"]); log("hollowed: took", int((dd <= -C["hollow"]).sum()))
    if C.get("outer"):      # (a model made with a lining: drawn close, lining and outside would lie in one another. The faces that look at the head go)
        import bmesh
        bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table(); bm.faces.ensure_lookup_table()
        for v in bm.verts: v.co = Vector(G[v.index].tolist())
        bm.normal_update(); mid = Vector((0, float(hc[1]), 0)); bad = []
        for f_ in bm.faces:
            c_ = f_.calc_center_median(); q = HT.find_nearest(c_, 0.12); flat = Vector((c_.x, c_.y - mid.y, 0)); out_ = (flat.normalized() + Vector((0, 0, 0.7))).normalized() if c_.z < H["head"][2] - 0.02 or q[0] is None else q[1]
            if "face_" in NAME and 1.51 < c_.z < 1.615 and c_.y < H["head"][1]:      # (under the chin the outside looks down)
                if f_.normal.dot((flat.normalized() - Vector((0, 0, 0.5))).normalized()) < -0.06: bad.append(f_)
                continue
            if f_.normal.dot(out_) < -0.35: bad.append(f_)
        tag = bm.verts.layers.int.new("i")
        for v in bm.verts: v[tag] = v.index
        bmesh.ops.delete(bm, geom=bad, context="FACES"); lone = [v for v in bm.verts if not v.link_faces]; bmesh.ops.delete(bm, geom=lone, context="VERTS"); keep = np.array([v[tag] for v in bm.verts]); G = G[keep]; bm.verts.layers.int.remove(tag); bm.to_mesh(lo.data); bm.free(); log("lining: took", len(bad), "faces")
    n = len(G); vz = None; E_ = np.empty(len(lo.data.edges) * 2, np.int32); lo.data.edges.foreach_get("vertices", E_); E_ = E_.reshape(-1, 2); near = C.get("near", 0.12)
    # (points on one seam move together: joined by place, not by edge)
    _, one = np.unique(np.round(G / 0.0004).astype(np.int64), axis=0, return_inverse=True); one = one.ravel(); m1 = one.max() + 1; E1 = one[E_]; cnt = np.bincount(one, minlength=m1)
    deg = np.maximum(np.bincount(E1.ravel(), minlength=m1), 1)
    def even(D, times):
        d = np.stack([np.bincount(one, D[:, k], m1) / cnt for k in range(3)], 1)
        for _ in range(times): d = 0.4 * d + 0.6 * np.stack([(np.bincount(E1[:, 0], d[E1[:, 1], k], m1) + np.bincount(E1[:, 1], d[E1[:, 0], k], m1)) / deg for k in range(3)], 1)
        return d[one]
    def off():
        d = np.full(n, 9.0); N_ = np.zeros((n, 3))
        for i in range(n):
            q, nr, _, dist = HT.find_nearest(Vector(G[i].tolist()), near)
            if q is None: continue
            s = (Vector(G[i].tolist()) - q).dot(nr); d[i] = dist if s > 0 else -dist; N_[i] = nr if dist < 0.004 else np.array(Vector(G[i].tolist()) - q) / dist * (1 if s > 0 else -1)
        return d, N_
    d0, N_ = off(); far_ = d0 < 5; want = np.where(d0 < gap, gap, gap + room * (1 - np.exp(-np.maximum(d0 - gap, 0) / room))) if room > 0 else np.maximum(d0, gap); D = np.where(far_, want - d0, 0)[:, None] * N_
    on_ = np.ones(n)
    if "only" in C: o3 = C["only"]; on_ = np.max([np.clip((G[:, int(o3[k])] - o3[k + 1]) / (o3[k + 2] - o3[k + 1]), 0, 1) for k in range(0, len(o3), 3)], axis=0)      # (from here to there along one axis it comes into force; more than one: any of them)
    D *= on_[:, None]
    G = (G + even(D, C.get("even", 12))).astype(np.float32)
    for r_ in range(C.get("rounds", 10)):
        d1, N_ = off(); k = d1 < gap; G = (G + even(np.where(k, gap + 0.0005 - d1, 0)[:, None] * N_ * on_[:, None], 8) * 1.8).astype(np.float32)
    log("on the heads: was %.1f cm in at the worst, stood off up to %.1f cm; now %.1f and %.1f" % (-100 * d0.min(), 100 * d0[far_].max(), -100 * d1.min(), 100 * d1[d1 < 5].max()))
if "tuck" in C:      # (the ends of a pair of glasses' arms turn in behind his ears, out of sight: from one y to another, this far)
    y0, y1, d_ = C["tuck"]; t_ = np.clip((G[:, 1] - y0) / (y1 - y0), 0, 1); G[:, 0] -= np.sign(G[:, 0]) * d_ * t_ * t_ * (3 - 2 * t_)
if "pinch" in C:      # (what hangs behind his ears made for a bigger head: narrower, from one y to another)
    a_, b_, x_ = C["pinch"]; G[:, 0] *= 1 + (x_ - 1) * np.clip((G[:, 1] - a_) / (b_ - a_), 0, 1)
if "boom" in C:      # a headset's microphone arm: bent out, the whole way along, until it clears every cheek with a gaiter on it. [gap, where it leaves the cup (y), below this height]
    gap_, y0, zt = C["boom"]; v_, t_ = heads("_HeadGait", ("face_gaiter",)); BT = BVHTree.FromPolygons([tuple(p) for p in v_.tolist()], [tuple(x) for x in t_.tolist()]); on_ = (G[:, 0] > 0) & (G[:, 1] < y0) & (G[:, 2] < zt)
    ys = np.arange(G[on_, 1].min(), y0 + 0.004, 0.004); need = np.zeros(len(ys)); nn = np.zeros((len(ys), 2))
    for i, y in enumerate(ys):
        for p in G[on_ & (np.abs(G[:, 1] - y) < 0.004)]:
            q, nr, _, d_ = BT.find_nearest(Vector(p.tolist()), 0.12)
            if q is None: continue
            s = (Vector(p.tolist()) - q).dot(nr); s = d_ if s > 0 else -d_; need[i] = max(need[i], gap_ - s); nn[i] += np.array(nr)[:2]
    wide = np.array([need[max(0, i - 2):i + 3].max() for i in range(len(ys))]); ker = np.exp(-(np.arange(-5, 6) / 2.5) ** 2 / 2); ker /= ker.sum(); wide = np.maximum(np.convolve(np.pad(wide, 5, mode="edge"), ker, "valid"), 0); nn = np.stack([np.convolve(np.pad(nn[:, k], 5, mode="edge"), ker, "valid") for k in (0, 1)], 1); nn /= np.maximum(np.linalg.norm(nn, axis=1), 1e-6)[:, None]
    y_ = G[on_, 1]; amt = np.interp(y_, ys, wide) * np.clip((y0 - y_) / 0.02, 0, 1); G[on_, :2] += (np.stack([np.interp(y_, ys, nn[:, k]) for k in (0, 1)], 1) * amt[:, None]).astype(np.float32); log("the microphone's arm: bent out by up to %.1f cm" % (100 * amt.max()))
if "short" in C:      # (a cape that hangs over the pouches on his chest: shorter there, its edge torn. [half width, height, how ragged])
    hx_, hz_, rag = C["short"]; cut_(~((G[:, 1] < H["neck_01"][1]) & (np.abs(G[:, 0]) < hx_) & (G[:, 2] < hz_ + rag * np.sin(G[:, 0] * 420) * np.cos(G[:, 0] * 173))))
if "strapto" in C:      # goggles: a real strap, taut, from one side of the frame round the back to the other. [z of its middle from the anchor at the front, at the back, height, y it starts at]
    from mathutils.geometry import convex_hull_2d
    zf, zb, wide, ys = C["strapto"]; zf += anchor[2]; zb += anchor[2]; rows = 7; line = []; yb = hv[(np.abs(hv[:, 2] - zb) < 0.02)][:, 1].max()
    for r_ in range(rows):
        u = r_ / (rows - 1) - 0.5; k = np.clip((hv[:, 1] - ys) / (yb - ys), 0, 1); zz = zf + (zb - zf) * k + u * wide; pts = hv[np.abs(hv[:, 2] - zz) < 0.003][:, :2]
        hull = pts[convex_hull_2d([tuple(p) for p in pts.tolist()])]; c_ = np.array([0, 0.5 * (ys + yb)]); an = np.arctan2(hull[:, 0] - c_[0], hull[:, 1] - c_[1]); o_ = np.argsort(an); hull = hull[o_]; hull = np.vstack([hull, hull[:1]]); seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(hull, axis=0), axis=1))]
        s_ = np.linspace(0, seg[-1], 400); P_ = np.stack([np.interp(s_, seg, hull[:, i]) for i in (0, 1)], 1); an = np.arctan2(P_[:, 0] - c_[0], P_[:, 1] - c_[1]); lim = None
        o_ = np.argsort(an); an = an[o_]; P_ = P_[o_]; aa = np.arctan2(0.075, ys - c_[1]); A_ = np.linspace(-aa, aa, 61); line.append(np.stack([np.interp(A_, an, P_[:, 0]), np.interp(A_, an, P_[:, 1])], 1))
    line = np.mean(line, 0) * 0.5 + np.array(line) * 0.5; tw = np.array(line).mean(0); T_ = np.gradient(tw, axis=0); Nn = np.stack([-T_[:, 1], T_[:, 0]], 1); Nn /= np.linalg.norm(Nn, axis=1)[:, None]; Nn *= np.sign((Nn * (tw - np.array([0, 0.5 * (ys + yb)]))).sum(1))[:, None]
    V_ = []; F_ = []
    up_ = C.get("lift", 0.0)      # (over a balaclava the strap lies that much further out)
    for sd, h_ in ((0.0052 + up_, 0), (0.0022 + up_ * 0.5, 1)):
        for r_ in range(rows):
            u = r_ / (rows - 1) - 0.5
            for j in range(61): p = line[r_][j] + Nn[j] * (sd - (0.0008 if abs(u) == 0.5 and not h_ else 0)); k = np.clip((p[1] - ys) / (yb - ys), 0, 1); V_.append((p[0], p[1], zf + (zb - zf) * k + u * wide))
    at_ = lambda h_, r_, j: h_ * rows * 61 + r_ * 61 + j
    for r_ in range(rows - 1):
        for j in range(60): F_ += [(at_(0, r_, j), at_(0, r_ + 1, j), at_(0, r_ + 1, j + 1), at_(0, r_, j + 1)), (at_(1, r_, j), at_(1, r_, j + 1), at_(1, r_ + 1, j + 1), at_(1, r_ + 1, j))]
    for j in range(60): F_ += [(at_(0, 0, j), at_(0, 0, j + 1), at_(1, 0, j + 1), at_(1, 0, j)), (at_(0, rows - 1, j), at_(1, rows - 1, j), at_(1, rows - 1, j + 1), at_(0, rows - 1, j + 1))]
    uv0 = np.empty(len(lo.data.loops) * 2, np.float32); lo.data.uv_layers.active.data.foreach_get("uv", uv0); li = np.empty(len(lo.data.loops), np.int32); lo.data.loops.foreach_get("vertex_index", li); pick_ = np.argsort(np.linalg.norm(G[li] - np.array([G[:, 0].max() * 0.97, ys, zf]), axis=1))[:40]; uv1 = np.median(uv0.reshape(-1, 2)[pick_], axis=0)
    lo.data.vertices.foreach_set("co", G.ravel()); me = bpy.data.meshes.new("strap"); me.from_pydata([tuple(map(float, v)) for v in V_], [], F_); ly = me.uv_layers.new(name=lo.data.uv_layers.active.name)
    for i, L_ in enumerate(me.loops): v = L_.vertex_index % (rows * 61); ly.data[i].uv = (uv1[0] + 0.004 * (v // 61 / rows - 0.5), uv1[1] + 0.004 * ((v % 61) % 2 - 0.5))
    me.shade_smooth(); q = bpy.data.objects.new("strap", me); scene.collection.objects.link(q); lo.matrix_world = Matrix.Identity(4); only(q); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode="OBJECT")
    only(lo, q, active=lo); bpy.ops.object.join(); G = vnp(lo).astype(np.float32); log("strapped")

# ---- out of the clothes: what lies inside the body moves out with whatever is round it, so pouches keep their shape
if on not in ("head", "back", "eyes") or C.get("push"):
    trees = []
    for bn in (TOPS if on == "torso" else [A["body"]]) + [x for x in A["over"].split(",") if x]:
        f = CH + bn + "/" + bn + "_parts.blend"
        if not os.path.exists(f): continue
        with bpy.data.libraries.load(f) as (src, dst): dst.objects = [n for n in src.objects if n.endswith(("_Top", "_Legs", "_Head", "_HeadCap"))]
        for o in dst.objects:
            if C.get("over") and not o.name.split(".")[0].endswith(C["over"]) or C.get("over") != "_HeadCap" and o.name.split(".")[0].endswith("_HeadCap") or on == "torso" and o.name.split(".")[0].endswith("_Head") or on in ("waist", "thigh_r") and not o.name.split(".")[0].endswith(("_Legs", "_Top")): continue
            scene.collection.objects.link(o); bpy.context.view_layer.update(); w = world(o); L = np.empty(len(o.data.polygons) * 3, np.int32); o.data.loops.foreach_get("vertex_index", L); L = L.reshape(-1, 3)
            trees.append(BVHTree.FromPolygons([tuple(p) for p in w.tolist()], [tuple(t) for t in L.tolist()])); bpy.data.objects.remove(o)
    gap = C.get("gap", 0.004); rng = np.random.default_rng(1); pool = np.where(G[:, 2] > shz - 0.07)[0] if on == "torso" and not C.get("pushall") else np.arange(len(G)); pick = pool[rng.permutation(len(pool))[:2600]]      # (a vest: only its shoulder straps, the rest lies right already)
    reach = 0.035; worst = 0
    for it in range(8):
        need = np.zeros((len(pick), 3), np.float32); amt = np.zeros(len(pick), np.float32)
        for j, i in enumerate(pick):
            p = Vector(G[i].tolist())
            for t in trees:
                q, nrm, _, d = t.find_nearest(p, 0.09)
                if q is None: continue
                s = (p - q).dot(nrm)
                if s < gap and gap - s > amt[j]: nn = np.array(nrm); nn[2] *= 0.25; nn /= max(np.linalg.norm(nn), 1e-4); need[j] = nn * (gap - s); amt[j] = gap - s
        if it == 0: worst = float(amt.max()); share = float((amt > gap).mean())
        if (amt > gap + 0.001).sum() < 3: break
        k = amt > 0.0005; Q, D, a = G[pick][k], need[k], amt[k]
        for c in range(0, len(G), 4000):
            g = G[c:c + 4000]; w = np.exp(-((g[:, None] - Q[None]) ** 2).sum(2) / (2 * reach ** 2)) * a[None]      # (the deepest speaks loudest)
            s = w.sum(1); kz = np.clip((g[:, 2] - shz + 0.09) / 0.04, 0, 1)[:, None] if on == "torso" and not C.get("pushall") else 1.0; G[c:c + 4000] = g + kz * (w @ D) / np.maximum(s, 1e-6)[:, None] * np.clip(s / np.maximum(a.max() * 0.5, 1e-6), 0, 1)[:, None]
    torn("the push")
    log("pushed out: %.0f%% was inside, the deepest %.1f cm; %d rounds, left %.1f cm" % (100 * share, 100 * worst, it, 100 * float(amt.max() if len(amt) else 0)))
if on == "torso" or "snug" in C:      # ---- and in to them: straps that arch over the shoulders or stand off the back come down until they lie on him, each stretch of them as one piece
    lay = C.get("snug", 0.007); low = shz - 0.34 if on == "torso" else -9.0; sel = np.where(G[:, 2] > low)[0]; cell = 0.02
    for turn in range(3):
        d_ = np.full(len(sel), 9.0); n_ = np.zeros((len(sel), 3))
        for j, i in enumerate(sel):
            p = Vector(G[i].tolist())
            for t in trees:
                q, nrm, _, d = t.find_nearest(p, 0.12)
                if q is None: continue
                s = d if (p - q).dot(nrm) > 0 else -d
                if s < d_[j]: d_[j] = s; n_[j] = nrm
        c_ = np.floor(G[sel] / cell).astype(int); u_, inv = np.unique(c_, axis=0, return_inverse=True); inv = inv.ravel(); m = np.full(len(u_), 9.0); np.minimum.at(m, inv, d_); nn = np.stack([np.bincount(inv, n_[:, a], len(u_)) for a in range(3)], 1); at__ = {tuple(c): i for i, c in enumerate(u_.tolist())}
        nb = [[at__[k] for k in ((c[0] + x, c[1] + y, c[2] + z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1)) if k in at__] for c in u_.tolist()]
        lo_ = np.array([m[b].min() for b in nb]); pull = np.where(lo_ < 5, np.clip(lo_ - lay, 0, 0.07), 0)
        for _ in range(3): pull = np.array([pull[b].mean() for b in nb]); nn = np.array([nn[b].sum(0) for b in nb]); nn /= np.maximum(np.linalg.norm(nn, axis=1), 1e-6)[:, None]
        # (from cells to points: the eight round each, by nearness)
        P_ = G[sel] / cell - 0.5; b0 = np.floor(P_).astype(int); fr = P_ - b0; D_ = np.zeros((len(sel), 3)); W_ = np.zeros(len(sel)); V_c = -(nn * pull[:, None])
        for x in (0, 1):
            for y in (0, 1):
                for z in (0, 1):
                    w = np.abs(1 - x - fr[:, 0]) * np.abs(1 - y - fr[:, 1]) * np.abs(1 - z - fr[:, 2]); idx = np.array([at__.get(tuple(k), -1) for k in (b0 + (x, y, z)).tolist()]); ok = idx >= 0; D_[ok] += V_c[idx[ok]] * w[ok, None]; W_ += w * ok
        ease = np.clip((G[sel][:, 2] - low) / 0.12, 0, 1) if on == "torso" else np.ones(len(sel)); D_ = D_ / np.maximum(W_, 1e-6)[:, None] * ease[:, None]; G[sel] += D_.astype(np.float32)
        log("drawn in: up to %.1f cm" % (100 * np.linalg.norm(D_, axis=1).max()))
    torn("the pull")
lo.data.vertices.foreach_set("co", G.ravel()); lo.matrix_world = Matrix.Identity(4); lo.data.update()

# ---- on his bones
for g in list(lo.vertex_groups): lo.vertex_groups.remove(g)
for b in arm.data.bones: lo.vertex_groups.new(name=b.name)
nv = len(G); every = list(range(nv))
def give(n, w):
    idx = np.where(w > 0.004)[0]
    for q in np.unique(np.round(w[idx], 2)):
        lo.vertex_groups[n].add([int(i) for i in idx[np.round(w[idx], 2) == q]], float(q), "REPLACE")
if on in ("head", "eyes") and C.get("wear") != "neck": lo.vertex_groups["head"].add(every, 1.0, "REPLACE")
elif on == "neck" or C.get("wear") == "neck":      # (from the chest up to the jaw)
    z = G[:, 2]; t = np.clip((z - H["neck_01"][2] + 0.03) / 0.09, 0, 1); u = np.clip((z - H["head"][2] + 0.01) / 0.07, 0, 1)
    if "face_" in NAME: u = np.maximum(u, np.clip((H["head"][1] - G[:, 1]) / 0.035, 0, 1) * np.clip((z - H["head"][2] + 0.115) / 0.03, 0, 1))      # (what lies on the jaw and under the chin turns with the head, or a beard comes through it)
    give("spine_03", 1 - t); give("neck_01", t * (1 - u)); give("head", t * u)
elif on == "thigh_r": s = "thigh_r" if True else "thigh_l"; lo.vertex_groups[s].add(every, 1.0, "REPLACE")
elif on == "waist": t = np.clip((G[:, 2] - H["pelvis"][2] - 0.10) / 0.12, 0, 0.6); give("pelvis", 1 - t); give("spine_01", t)
elif on == "back": lo.vertex_groups["spine_03"].add(every, 1.0, "REPLACE")
else:      # (plates are stiff: the chest carries most, the waist bends a little, the straps ride with the collar bones)
    z = G[:, 2]; a, b, c = H["spine_01"][2], H["spine_02"][2], H["spine_03"][2]; t1 = np.clip((z - a) / (b - a), 0, 1) if b > a else np.ones(nv); t2 = np.clip((z - b + 0.02) / (c - b + 0.06), 0, 1)
    k = np.clip((z - shz + 0.05) / 0.05, 0, 1) * np.clip((np.abs(G[:, 0]) - 0.05) / 0.06, 0, 1) * 0.45
    w3 = t2 * (1 - k); w2 = (1 - t2) * (0.35 + 0.65 * t1); w1 = (1 - t2) * (0.65 - 0.65 * t1); give("spine_03", w3); give("spine_02", w2); give("spine_01", w1); left = (G[:, 0] > 0) == (H["clavicle_l"][0] > 0)
    give("clavicle_l", t2 * k * left); give("clavicle_r", t2 * k * ~left)
lo.parent = arm; lo.matrix_parent_inverse = arm.matrix_world.inverted(); lo.modifiers.new("Armature", "ARMATURE").object = arm; PIC = NAME; NAME += "_l" if JAC else ""; lo.name = NAME; lo.data.name = NAME      # (both sizes wear one set of pictures)
mt = bpy.data.materials.new("M_" + NAME); mt.use_nodes = True; t = mt.node_tree.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(OUT + PIC + "_BaseColor.png"); mt.node_tree.links.new(t.outputs["Color"], mt.node_tree.nodes["Principled BSDF"].inputs["Base Color"]); mt.node_tree.nodes.active = t
lo.data.materials.clear(); lo.data.materials.append(mt); only(lo); bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4); bpy.ops.object.vertex_group_normalize_all(lock_active=False)
only(arm, lo, active=arm)
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
bpy.data.libraries.write(OUT + NAME + ".blend", {lo, arm}); log("done", len(lo.data.polygons), "triangles")
