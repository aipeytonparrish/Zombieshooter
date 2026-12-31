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
A = {"body": "SK_ZS_OpA", "bake": "1", "over": ""}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
N = A["name"]; NAME = "g_" + N; C = json.load(open(ROOT + "/Tools/Seal/gear.json"))[N]; CH = ROOT + "/Saved/Blender/Meshy/"
OUT = ROOT + "/Saved/Blender/Seal/gear/"; os.makedirs(OUT, exist_ok=True); SRC = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/" + NAME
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
    if detailed: bake("NORMAL", 4096 if C["tris"] > 40000 else 2048, 4, normal_space="TANGENT")
    else: shutil.copyfile(SRC + "_normal.png", OUT + NAME + "_Normal.png")
    scene.world = bpy.data.worlds.new("w"); scene.world.light_settings.distance = 0.10 * size; bake("AO", 1024, 48)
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
if "trim" in C:      # (everything above this height, as a share of its own, is cut away)
    import bmesh
    z0, z1 = G[:, 2].min(), G[:, 2].max(); lim = z0 + (z1 - z0) * C["trim"]; bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if G[v.index, 2] > lim], context="VERTS"); G = G[G[:, 2] <= lim]; bm.to_mesh(lo.data); bm.free(); log("trimmed to", len(G), "points")
if on == "torso":      # worn close: at every height the front goes back and the back comes forward until it touches
    f = CH + A["body"] + "/" + A["body"] + "_parts.blend"
    with bpy.data.libraries.load(f) as (src, dst): dst.objects = [n for n in src.objects if n.endswith("_Top")]
    o = dst.objects[0]; scene.collection.objects.link(o); bpy.context.view_layer.update(); w = world(o); w = w[np.abs(w[:, 0]) < 0.19]; bpy.data.objects.remove(o)
    k = np.abs(G[:, 0]) < 0.10; zs = np.arange(G[:, 2].min(), G[:, 2].max() + 0.01, 0.01); mid = cy; dy = {1: [], -1: []}
    for z in zs:
        bz = w[(np.abs(w[:, 2] - z) < 0.012) & (np.abs(w[:, 0]) < 0.10)]; g = G[k & (np.abs(G[:, 2] - z) < 0.012)]
        for sd in (1, -1):
            a = g[(g[:, 1] - mid) * sd > 0.03]; b = bz[(bz[:, 1] - mid) * sd > 0]
            dy[sd].append(np.nan if len(a) < 6 or len(b) < 6 else float(np.percentile(b[:, 1] * sd, 85) + 0.003 - np.percentile(a[:, 1] * sd, 3)) * sd)
    for sd in (1, -1):
        y = np.array(dy[sd]); ok = ~np.isnan(y)
        if ok.sum() < 5: dy[sd] = np.zeros(len(zs)); continue
        y = np.interp(zs, zs[ok], y[ok]); q = np.exp(-(np.arange(-14, 15) / 4.0) ** 2 / 2); q /= q.sum(); dy[sd] = np.convolve(np.pad(np.clip(y, -0.09, 0.05), 14, mode="edge"), q, "valid")
    t = np.clip((G[:, 1] - mid) / 0.05, -1, 1); up = np.interp(G[:, 2], zs, dy[1]); dn = np.interp(G[:, 2], zs, dy[-1]); G[:, 1] += np.where(t > 0, t * up, -t * dn)
    log("drawn in: back %.1f..%.1f cm, front %.1f..%.1f cm" % (100 * dy[1].min(), 100 * dy[1].max(), 100 * dy[-1].min(), 100 * dy[-1].max()))

if "hole" in C:      # (the eye slot: the model has cloth behind it. share of the width each side, heights as shares, how deep to leave the lip)
    import bmesh
    hx, h0, h1, lip = C["hole"]; mn2, mx2 = G.min(0), G.max(0); w2 = mx2 - mn2; cx = (mn2[0] + mx2[0]) / 2; zf = (G[:, 2] - mn2[2]) / w2[2]
    band = (np.abs(G[:, 0] - cx) < hx * w2[0]) & (zf > h0) & (zf < h1); yf = mn2[1] + w2[1] * 0.10
    kill = band & (G[:, 1] > yf + lip) & (G[:, 1] < mn2[1] + w2[1] * 0.55); bm = bmesh.new(); bm.from_mesh(lo.data); bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if kill[v.index]], context="VERTS"); G = G[~kill]; bm.to_mesh(lo.data); bm.free(); log("opened: took", int(kill.sum()), "points")

# ---- out of the clothes: what lies inside the body moves out with whatever is round it, so pouches keep their shape
if on not in ("head", "back", "eyes") or C.get("push"):
    trees = []
    for bn in [A["body"]] + [x for x in A["over"].split(",") if x]:
        f = CH + bn + "/" + bn + "_parts.blend"
        if not os.path.exists(f): continue
        with bpy.data.libraries.load(f) as (src, dst): dst.objects = [n for n in src.objects if n.endswith(("_Top", "_Legs", "_Head", "_HeadCap"))]
        for o in dst.objects:
            if C.get("over") and not o.name.split(".")[0].endswith(C["over"]) or C.get("over") != "_HeadCap" and o.name.split(".")[0].endswith("_HeadCap") or on == "torso" and o.name.split(".")[0].endswith("_Head") or on in ("waist", "thigh_r") and not o.name.split(".")[0].endswith(("_Legs", "_Top")): continue
            scene.collection.objects.link(o); bpy.context.view_layer.update(); w = world(o); L = np.empty(len(o.data.polygons) * 3, np.int32); o.data.loops.foreach_get("vertex_index", L)
            trees.append(BVHTree.FromPolygons([tuple(p) for p in w.tolist()], [tuple(t) for t in L.reshape(-1, 3).tolist()])); bpy.data.objects.remove(o)
    gap = C.get("gap", 0.004); rng = np.random.default_rng(1); pick = rng.permutation(len(G))[:2600]; reach = 0.035; worst = 0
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
            s = w.sum(1); G[c:c + 4000] = g + (w @ D) / np.maximum(s, 1e-6)[:, None] * np.clip(s / np.maximum(a.max() * 0.5, 1e-6), 0, 1)[:, None]
    log("pushed out: %.0f%% was inside, the deepest %.1f cm; %d rounds, left %.1f cm" % (100 * share, 100 * worst, it, 100 * float(amt.max() if len(amt) else 0)))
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
    z = G[:, 2]; t = np.clip((z - H["neck_01"][2] + 0.03) / 0.09, 0, 1); u = np.clip((z - H["head"][2] + 0.01) / 0.07, 0, 1); give("spine_03", 1 - t); give("neck_01", t * (1 - u)); give("head", t * u)
elif on == "thigh_r": s = "thigh_r" if True else "thigh_l"; lo.vertex_groups[s].add(every, 1.0, "REPLACE")
elif on == "waist": t = np.clip((G[:, 2] - H["pelvis"][2] - 0.10) / 0.12, 0, 0.6); give("pelvis", 1 - t); give("spine_01", t)
elif on == "back": lo.vertex_groups["spine_03"].add(every, 1.0, "REPLACE")
else:      # (plates are stiff: the chest carries most, the waist bends a little, the straps ride with the collar bones)
    z = G[:, 2]; a, b, c = H["spine_01"][2], H["spine_02"][2], H["spine_03"][2]; t1 = np.clip((z - a) / (b - a), 0, 1) if b > a else np.ones(nv); t2 = np.clip((z - b + 0.02) / (c - b + 0.06), 0, 1)
    k = np.clip((z - shz + 0.05) / 0.05, 0, 1) * np.clip((np.abs(G[:, 0]) - 0.05) / 0.06, 0, 1) * 0.45
    w3 = t2 * (1 - k); w2 = (1 - t2) * (0.35 + 0.65 * t1); w1 = (1 - t2) * (0.65 - 0.65 * t1); give("spine_03", w3); give("spine_02", w2); give("spine_01", w1); left = (G[:, 0] > 0) == (H["clavicle_l"][0] > 0)
    give("clavicle_l", t2 * k * left); give("clavicle_r", t2 * k * ~left)
lo.parent = arm; lo.matrix_parent_inverse = arm.matrix_world.inverted(); lo.modifiers.new("Armature", "ARMATURE").object = arm; lo.name = NAME; lo.data.name = NAME
mt = bpy.data.materials.new("M_" + NAME); mt.use_nodes = True; t = mt.node_tree.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(OUT + NAME + "_BaseColor.png"); mt.node_tree.links.new(t.outputs["Color"], mt.node_tree.nodes["Principled BSDF"].inputs["Base Color"]); mt.node_tree.nodes.active = t
lo.data.materials.clear(); lo.data.materials.append(mt); only(lo); bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4); bpy.ops.object.vertex_group_normalize_all(lock_active=False)
only(arm, lo, active=arm)
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
bpy.data.libraries.write(OUT + NAME + ".blend", {lo, arm}); log("done", len(lo.data.polygons), "triangles")
