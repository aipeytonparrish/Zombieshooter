# A Meshy character (statue .glb with 4K geometry) onto the UE4 mannequin skeleton the game's clips play on, using
# Meshy's own auto-rig of a cut copy (ue5_mannequin names, with fingers) for the joints and the skin weights.
#   blender -b --factory-startup --python Tools/Seal/rig_char.py -- --in statue.glb --rig rig_bare.glb --name SK_ZS_X
#       [--height 1.84] [--tris 150000] [--bake 1] [--texbase <path without extension>]
# Textures beside the statue come from Tools/Seal/glb_extract.py. Writes Saved/Blender/Meshy/<name>/ like
# Tools/Blender/rig_meshy.py does (which measures the joints itself: right for arms hanging down, wrong for a wide A-pose).
import bpy, sys, os, math, time, json, shutil
import numpy as np
from mathutils import Vector, Matrix, Quaternion
T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:]
A = {"height": "1.84", "tris": "150000", "bake": "1", "weld": "0"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
IN, NAME, HEIGHT, TRIS = A["in"], A["name"], float(A["height"]), int(A["tris"])
OUT = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
os.makedirs(OUT, exist_ok=True)
MANN = ROOT + "/Saved/Blender/Deaths/Rifle_Idle.fbx"
def log(*a):
    print("RIG %6.1fs %s" % (time.time() - T0, " ".join(str(x) for x in a)), flush=True)
def only(*objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]
def vnp(o):
    co = np.empty(len(o.data.vertices) * 3, dtype=np.float32); o.data.vertices.foreach_get("co", co); return co.reshape(-1, 3)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
# ---- the statue, feet on the floor
bpy.ops.import_scene.gltf(filepath=IN)
hi = [o for o in bpy.data.objects if o.type == "MESH"][0]; hi.name = "HI"
only(hi); bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
if A["weld"] == "1":      # (the file splits the skin along every patch of its texture: sewn up again, it can be cut into parts cleanly)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-6); bpy.ops.object.mode_set(mode="OBJECT")
    try: bpy.ops.mesh.customdata_custom_splitnormals_clear()
    except Exception: pass
V = vnp(hi); mn, mx = V.min(0), V.max(0)
raw = (mn.copy(), mx.copy())
S = HEIGHT / float(mx[2] - mn[2])
hi.data.transform(Matrix.Scale(S, 4) @ Matrix.Translation(Vector((-(mn[0] + mx[0]) / 2, -(mn[1] + mx[1]) / 2, -mn[2]))))
hi.data.update()
tris_hi = len(hi.data.polygons)
log("statue tris", tris_hi, "size", tuple(round(float(v) * S, 3) for v in (mx - mn)))
# ---- Meshy's rig, laid over it
before = set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=A["rig"])
new = [o for o in bpy.data.objects if o not in before]
rarm = [o for o in new if o.type == "ARMATURE"][0]
rmesh = max([o for o in new if o.type == "MESH"], key=lambda o: len(o.data.vertices))
for o in new:
    if o not in (rarm, rmesh): bpy.data.objects.remove(o)
if rarm.animation_data: rarm.animation_data_clear()
for pb in rarm.pose.bones: pb.matrix_basis = Matrix.Identity(4)
bpy.context.view_layer.update()
RJ = {b.name: rarm.matrix_world @ b.head_local for b in rarm.data.bones}
RP = {b.name: (b.parent.name if b.parent else None) for b in rarm.data.bones}
for m in list(rmesh.modifiers): rmesh.modifiers.remove(m)
only(rmesh); bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
Vr = vnp(rmesh); a, b = Vr.min(0), Vr.max(0)
H = vnp(hi); c, d = H.min(0), H.max(0)
k = float((d[2] - c[2]) / (b[2] - a[2]))
off = Vector([(float(c[i] + d[i]) - k * float(a[i] + b[i])) / 2 for i in range(3)]); off.z = float(c[2]) - k * float(a[2])
F = Matrix.Translation(off) @ Matrix.Scale(k, 4)
rmesh.data.transform(F); rmesh.data.update()
RJ = {n: F @ p for n, p in RJ.items()}
log("rig laid on, scale %.3f, size mismatch cm" % k, tuple(round(100 * float((b[i] - a[i]) * k - (d[i] - c[i])), 1) for i in range(3)), len(RJ), "joints")
# ---- the cut copy
lo = hi.copy(); lo.data = hi.data.copy(); lo.name = "LO"; scene.collection.objects.link(lo)
only(lo)
m = lo.modifiers.new("cut", "DECIMATE"); m.ratio = min(1.0, TRIS / max(tris_hi, 1)); m.use_collapse_triangulate = True
bpy.ops.object.modifier_apply(modifier="cut")
try: bpy.ops.mesh.customdata_custom_splitnormals_clear()
except Exception: pass
lo.data.shade_smooth(); hi.data.shade_smooth()
log("cut to", len(lo.data.polygons))
# ---- bake
base = os.path.splitext(IN)[0]
TEX = {k_: base + s for k_, s in (("base", ".png"), ("normal", "_normal.png"), ("metallic", "_metallic.png"), ("roughness", "_roughness.png"))}
def img_node(mat, path=None, image=None, nc=False):
    n = mat.node_tree.nodes.new("ShaderNodeTexImage"); n.image = image or bpy.data.images.load(path)
    if nc: n.image.colorspace_settings.name = "Non-Color"
    return n
def mat_of(name, normal):
    mt = bpy.data.materials.new(name); mt.use_nodes = True; nt = mt.node_tree
    if normal and os.path.exists(normal):
        nm = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(img_node(mt, normal, nc=True).outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
    return mt
hi.data.materials.clear(); hi.data.materials.append(mat_of("HI", TEX["normal"]))
lo.data.materials.clear(); lom = mat_of("LOM", None); lo.data.materials.append(lom)
if A["bake"] == "1":
    scene.render.engine = "CYCLES"
    pr = bpy.context.preferences.addons["cycles"].preferences
    for dev in ("OPTIX", "CUDA"):
        try:
            pr.compute_device_type = dev; pr.get_devices()
            if any(x.type == dev for x in pr.devices):
                for x in pr.devices: x.use = x.type == dev
                scene.cycles.device = "GPU"; break
        except Exception: pass
    def bake(kind, size, fname, samples, **kw):
        scene.cycles.samples = samples
        im = bpy.data.images.new(kind, size, size, alpha=False); im.colorspace_settings.name = "Non-Color"
        n = img_node(lom, image=im); lom.node_tree.nodes.active = n
        if kind == "AO":   # (the cut copy alone: with the scan over it the two shaded each other in zebra patches)
            hi.hide_render = True; rmesh.hide_render = True; only(lo, active=lo)      # (and Meshy's rigged copy: it lies in the very same place)
            bpy.ops.object.bake(type=kind, use_selected_to_active=False, margin=16)
            hi.hide_render = False
        else:
            only(hi, lo, active=lo)
            bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=0.012, max_ray_distance=0.05, margin=16, **kw)
        im.filepath_raw = OUT + fname; im.file_format = "PNG"; im.save(); lom.node_tree.nodes.remove(n)
    bake("NORMAL", 4096, NAME + "_Normal.png", 4, normal_space="TANGENT")
    scene.world = bpy.data.worlds.new("w"); scene.world.light_settings.distance = 0.18
    bake("AO", 2048, NAME + "_AO.png", 64)
    log("baked")
# ---- the mannequin's bones moved onto the joints, each bone's twist kept
bpy.ops.import_scene.fbx(filepath=MANN, automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in bpy.data.objects if o.type == "ARMATURE" and o != rarm][0]
arm.animation_data_clear()
for pb in arm.pose.bones: pb.rotation_mode = "QUATERNION"; pb.matrix_basis = Matrix.Identity(4)
bpy.context.view_layer.update()
AW = arm.matrix_world; AWi = AW.inverted()
R0 = {b.name: AW @ b.matrix_local for b in arm.data.bones}
H0 = {n: m_.translation.copy() for n, m_ in R0.items()}
sb = HEIGHT / 1.82
par = {b.name: (b.parent.name if b.parent else None) for b in arm.data.bones}
order = []
def walk(b):
    order.append(b.name)
    for c_ in b.children: walk(c_)
for b_ in arm.data.bones:
    if b_.parent is None: walk(b_)
T = {n: RJ[n].copy() for n in order if n in RJ}
for n in ("pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head"):
    T[n].x = 0.0
AIM = {"pelvis": None, "spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "neck_01", "neck_01": "head"}
for s in "lr":
    AIM.update({"clavicle_" + s: "upperarm_" + s, "upperarm_" + s: "lowerarm_" + s, "lowerarm_" + s: "hand_" + s, "hand_" + s: "middle_01_" + s,
                "thigh_" + s: "calf_" + s, "calf_" + s: "foot_" + s, "foot_" + s: "ball_" + s})
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        AIM[f + "_01_" + s] = f + "_02_" + s; AIM[f + "_02_" + s] = f + "_03_" + s
def rot(n):
    t = AIM.get(n)
    if t and n in T and t in T:
        u, v = H0[t] - H0[n], T[t] - T[n]
        if u.length > 1e-5 and v.length > 1e-5: return u.rotation_difference(v)
    return rot(par[n]) if par[n] else Quaternion()
NEW = {}
for n in order:
    q = rot(n); p = par[n]
    if n in T: head = T[n]
    elif p is None: head = H0[n]
    elif "twist" in n and AIM.get(p):
        head = NEW[p].translation + (rot(p).to_matrix() @ (H0[n] - H0[p])) * ((T[AIM[p]] - T[p]).length / (H0[AIM[p]] - H0[p]).length)
    else: head = NEW[p].translation + (rot(p).to_matrix() @ (H0[n] - H0[p])) * sb
    M = (q.to_matrix() @ R0[n].to_3x3()).to_4x4(); M.translation = head; NEW[n] = M
for n, src in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_gun", "hand_r"), ("ik_hand_r", "hand_r"), ("ik_hand_l", "hand_l")):
    if n in NEW: NEW[n].translation = NEW[src].translation
for n in order:
    arm.pose.bones[n].matrix = AWi @ NEW[n]; bpy.context.view_layer.update()
only(arm); bpy.ops.object.mode_set(mode="POSE"); bpy.ops.pose.armature_apply(selected=False); bpy.ops.object.mode_set(mode="OBJECT")
R1 = {b.name: AW @ b.matrix_local for b in arm.data.bones}
log("skeleton error %.4f" % max((R1[n].translation - NEW[n].translation).length for n in order))
json.dump({n: list(R1[n].translation) for n in order}, open(OUT + "joints.json", "w"), indent=0)
# ---- weights: Meshy's, carried over by nearest surface; bones the mannequin lacks go to their parent
have = set(order)
for g in list(rmesh.vertex_groups):
    n = g.name
    while n and n not in have: n = RP.get(n)
    if n != g.name:
        if n:
            tgt = rmesh.vertex_groups.get(n) or rmesh.vertex_groups.new(name=n); gi = g.index
            for v in rmesh.data.vertices:
                for e in v.groups:
                    if e.group == gi: tgt.add([v.index], e.weight, "ADD")
        rmesh.vertex_groups.remove(g)
for g in rmesh.vertex_groups: lo.vertex_groups.new(name=g.name)
dt = lo.modifiers.new("carry", "DATA_TRANSFER"); dt.object = rmesh; dt.use_vert_data = True; dt.data_types_verts = {"VGROUP_WEIGHTS"}
dt.vert_mapping = "POLYINTERP_NEAREST"; dt.layers_vgroup_select_src = "ALL"; dt.layers_vgroup_select_dst = "NAME"
only(lo); bpy.ops.object.modifier_apply(modifier="carry")
bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
bpy.ops.object.vertex_group_smooth(group_select_mode="ALL", factor=0.5, repeat=2)
bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
bpy.ops.object.vertex_group_normalize_all(lock_active=False); bpy.ops.object.mode_set(mode="OBJECT")
# the helmet and what hangs on it stay stiff: above the jaw everything is the head's
P = vnp(lo); jaw = R1["head"].translation.z + 0.035 * HEIGHT / 1.8
top = np.where((P[:, 2] > jaw) & (np.hypot(P[:, 0], P[:, 1] - R1["head"].translation.y) < 0.2))[0]
if len(top):
    ids = [int(i) for i in top]
    for g in lo.vertex_groups:
        if g.name != "head": g.remove(ids)
    lo.vertex_groups["head"].add(ids, 1.0, "REPLACE")
W = np.array([sum(e.weight for e in v.groups) for v in lo.data.vertices])
loose = [int(i) for i in np.where(W < 0.5)[0]]
if loose:
    nm = [n for n in order if n in T]; hs = np.array([list(R1[n].translation) for n in nm])
    for i in loose: lo.vertex_groups[nm[int(np.argmin(((hs - P[i]) ** 2).sum(1)))]].add([i], 1.0, "REPLACE")
log("weights on; loose", len(loose))
bpy.data.objects.remove(rmesh); bpy.data.objects.remove(rarm); bpy.data.objects.remove(hi)
lo.parent = arm; lo.matrix_parent_inverse = AWi; am = lo.modifiers.new("Armature", "ARMATURE"); am.object = arm; lo.name = NAME
lo.data.materials.clear(); lo.data.materials.append(bpy.data.materials.new("M_" + NAME))
only(arm, lo, active=arm)
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                         use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
for k_, suf in (("base", "_BaseColor"), ("metallic", "_Metallic"), ("roughness", "_Roughness")):
    if os.path.exists(TEX[k_]): shutil.copyfile(TEX[k_], OUT + NAME + suf + ".png")
bpy.data.materials.remove(lom)
pm = bpy.data.materials.new("prev"); pm.use_nodes = True
im = bpy.data.images.load(TEX["base"]); im.scale(2048, 2048); im.pack()
pm.node_tree.links.new(img_node(pm, image=im).outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
lo.data.materials.clear(); lo.data.materials.append(pm)
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT + NAME + ".blend")      # (pose_sheet.py and retarget.py pose this one)
log("done")
