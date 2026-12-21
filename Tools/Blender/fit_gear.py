# Fits a piece of the owner's Meshy gear (a helmet or a chest rig: an unrigged statue of 3-5 million triangles at
# Meshy's own size) onto a body rigged by rig_meshy.py, and skins it to that body's skeleton, so the game can put it on
# him as a second skeletal mesh that follows his bones (a leader-pose component):
#   1. cuts the statue down to the triangle budget and bakes its detail into a normal map (and an ambient-occlusion map);
#   2. measures the body: the head (vertices the head bone leads) for a helmet, the shoulders and the neck for a rig;
#   3. scales and moves the gear onto it:
#        helmet: as wide as the head times --width, centred on it (plus --fwd), its crown --top above the head's;
#        vest:   as wide as the shoulders (the deltoids' outer edges) times --width, its collar --top above the neck;
#   4. skins it: a helmet all to the head bone; a vest by the body's own weights at the nearest point of its surface;
#   5. writes <name>.fbx (the body's skeleton and the gear) and its textures to Saved/Blender/Meshy/<name>/, with
#      check pictures of the body wearing it.
# Run: blender -b --factory-startup --python Tools/Blender/fit_gear.py -- --body <rigged body fbx> --in <gear fbx>
#        --name SK_ZS_Gear_X --kind helmet|vest [--width 1.3] [--top 0.02] [--fwd 0] [--tris 50000] [--bake 1]
import bpy, sys, os, math, time, shutil
import numpy as np
from mathutils import Vector, Matrix

T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"body": "", "in": "", "name": "SK_ZS_Gear", "kind": "helmet", "width": "1.3", "top": "0.02", "fwd": "0",
     "tris": "50000", "bake": "1", "depth": "0"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
NAME = A["name"]; KIND = A["kind"]; WIDTH = float(A["width"]); TOP = float(A["top"]); FWD = float(A["fwd"])
TRIS = int(A["tris"]); BAKE = A["bake"] == "1"; DEPTH = float(A["depth"])
OUT = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
os.makedirs(OUT, exist_ok=True)
REPORT = open(OUT + "fit_report.txt", "w")
def log(*a):
    s = " ".join(str(x) for x in a)
    print("FIT %6.1fs %s" % (time.time() - T0, s), flush=True)
    REPORT.write(s + "\n"); REPORT.flush()

def select_only(*objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]

def world_verts(o):
    co = np.empty(len(o.data.vertices) * 3, dtype=np.float64)
    o.data.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    M = np.array(o.matrix_world)
    return co @ M[:3, :3].T + M[:3, 3]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# ---------------------------------------------------------------------------------------------- the body
bpy.ops.import_scene.fbx(filepath=A["body"], automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in scene.objects if o.type == "ARMATURE"][0]
body = [o for o in scene.objects if o.type == "MESH"][0]
BV = world_verts(body)
def group_mask(o, names, thr=0.5):
    idx = {o.vertex_groups[n].index for n in names if n in o.vertex_groups}
    m = np.zeros(len(o.data.vertices), dtype=bool)
    for v in o.data.vertices:
        w = sum(g.weight for g in v.groups if g.group in idx)
        m[v.index] = w >= thr
    return m
def bone_head(n):
    return arm.matrix_world @ arm.data.bones[n].head_local
head = BV[group_mask(body, ["head"])]
hmn, hmx = head.min(0), head.max(0)
log("body", body.name, "verts", len(BV), "head box", np.round(hmn, 3), np.round(hmx, 3))

# ---------------------------------------------------------------------------------------------- the statue, cut and baked
bpy.ops.import_scene.fbx(filepath=A["in"])
hi = [o for o in scene.objects if o.type == "MESH" and o != body]
if len(hi) > 1:
    select_only(*hi); bpy.ops.object.join()
hi = bpy.context.view_layer.objects.active if len(hi) > 1 else hi[0]
hi.name = "HI"
select_only(hi)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
d = os.path.dirname(A["in"]); base = os.path.splitext(os.path.basename(A["in"]))[0]
TEX = {k: os.path.join(d, base + suf + ".png") for k, suf in
       (("base", ""), ("normal", "_normal"), ("metallic", "_metallic"), ("roughness", "_roughness"))}
tris_hi = sum(len(p.vertices) - 2 for p in hi.data.polygons)
lo = hi.copy(); lo.data = hi.data.copy(); lo.name = "LO"; scene.collection.objects.link(lo)
select_only(lo)
m = lo.modifiers.new("cut", "DECIMATE"); m.ratio = min(1.0, TRIS / max(tris_hi, 1)); m.use_collapse_triangulate = True
bpy.ops.object.modifier_apply(modifier="cut")
lo.data.shade_smooth(); hi.data.shade_smooth()
log("statue", base, "tris", tris_hi, "cut to", sum(len(p.vertices) - 2 for p in lo.data.polygons))

def img_node(mat, path=None, image=None, noncolor=False):
    n = mat.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = image if image else bpy.data.images.load(path)
    if noncolor:
        n.image.colorspace_settings.name = "Non-Color"
    return n
def pbr_material(name, normal_path):
    mat = bpy.data.materials.new(name); mat.use_nodes = True
    nt = mat.node_tree; bsdf = nt.nodes["Principled BSDF"]
    if os.path.exists(TEX["base"]):
        nt.links.new(img_node(mat, TEX["base"]).outputs["Color"], bsdf.inputs["Base Color"])
    if normal_path and os.path.exists(normal_path):
        t = img_node(mat, normal_path, noncolor=True); nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(t.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    return mat
hi.data.materials.clear(); hi.data.materials.append(pbr_material("HI_mat", TEX["normal"]))
lo.data.materials.clear(); lo_mat = pbr_material("LO_mat", None); lo.data.materials.append(lo_mat)
size_hi = max(np.ptp(world_verts(hi), axis=0))
def bake(kind, size, fname, **kw):
    img = bpy.data.images.new(kind, size, size, alpha=False, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    n = img_node(lo_mat, image=img, noncolor=True)
    lo_mat.node_tree.nodes.active = n
    select_only(hi, lo, active=lo)
    t = time.time()
    # (the statue is at Meshy's size, about 1.9 units across: the cage scales with it)
    bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=0.012 * size_hi / 0.6,
                        max_ray_distance=0.05 * size_hi / 0.6, margin=16, **kw)
    img.filepath_raw = OUT + fname; img.file_format = "PNG"; img.save()
    lo_mat.node_tree.nodes.remove(n)
    log("baked", kind, size, "in %.0fs" % (time.time() - t))
if BAKE:
    scene.render.engine = "CYCLES"
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dev in ("OPTIX", "CUDA"):
            try:
                prefs.compute_device_type = dev; prefs.get_devices()
                if any(x.type == dev for x in prefs.devices):
                    for x in prefs.devices:
                        x.use = x.type == dev
                    scene.cycles.device = "GPU"; break
            except Exception:
                pass
    except Exception as e:
        log("no GPU", e)
    hide = [body]
    for o in hide:
        o.hide_render = True
    scene.cycles.samples = 4
    bake("NORMAL", 2048, NAME + "_Normal.png", normal_space="TANGENT")
    scene.world = scene.world or bpy.data.worlds.new("w")
    scene.world.light_settings.distance = 0.25 * size_hi / 0.6
    scene.cycles.samples = 48
    bake("AO", 1024, NAME + "_AO.png")
    for o in hide:
        o.hide_render = False
bpy.data.objects.remove(hi)

# ---------------------------------------------------------------------------------------------- fit
G = world_verts(lo)
gmn, gmx = G.min(0), G.max(0)
gsz = gmx - gmn
if KIND == "helmet":
    W = hmx[0] - hmn[0]
    s = W * WIDTH / gsz[0]
    # centred on the head side to side and front to back (+fwd: toward the face, -Y), crown TOP above his
    cx = (hmn[0] + hmx[0]) / 2; cy = (hmn[1] + hmx[1]) / 2 - FWD; ztop = hmx[2] + TOP
    T = Matrix.Translation(Vector((cx, cy, ztop))) @ Matrix.Scale(s, 4) @ Matrix.Translation(Vector((-(gmn[0] + gmx[0]) / 2, -(gmn[1] + gmx[1]) / 2, -gmx[2])))
    log("helmet: head width %.3f m, gear %.3f units -> scale %.4f; crown at z %.3f" % (W, gsz[0], s, ztop))
else:
    # the shoulders: the body's widest point across the deltoids, a hand's breadth below the shoulder joints
    sl, sr = bone_head("upperarm_l"), bone_head("upperarm_r")
    neck = bone_head("neck_01")
    zsh = (sl.z + sr.z) / 2
    band = BV[(BV[:, 2] > zsh - 0.08) & (BV[:, 2] < zsh + 0.02)]
    W = band[:, 0].max() - band[:, 0].min()
    chest = BV[(BV[:, 2] > zsh - 0.25) & (BV[:, 2] < zsh - 0.05) & (np.abs(BV[:, 0]) < 0.16)]
    cyb = (chest[:, 1].min() + chest[:, 1].max()) / 2
    s = W * WIDTH / gsz[0]
    if DEPTH > 0:
        sd = (chest[:, 1].max() - chest[:, 1].min()) * DEPTH / gsz[1]
    else:
        sd = s
    ztop = neck.z + TOP
    cx = (sl.x + sr.x) / 2
    T = Matrix.Translation(Vector((cx, cyb - FWD, ztop))) @ Matrix.Diagonal(Vector((s, sd, s, 1))) @ \
        Matrix.Translation(Vector((-(gmn[0] + gmx[0]) / 2, -(gmn[1] + gmx[1]) / 2, -gmx[2])))
    log("vest: shoulders %.3f m wide at z %.3f, chest depth %.3f m (centre y %.3f), neck z %.3f -> scale %.4f / depth %.4f; collar at z %.3f, hem at z %.3f"
        % (W, zsh, chest[:, 1].max() - chest[:, 1].min(), cyb, neck.z, s, sd, ztop, ztop - gsz[2] * s))
lo.data.transform(Matrix(np.array(lo.matrix_world).tolist()))
lo.matrix_world = Matrix.Identity(4)
lo.data.transform(T)
lo.data.update()

# ---------------------------------------------------------------------------------------------- skin
for g in list(lo.vertex_groups):
    lo.vertex_groups.remove(g)
for b in arm.data.bones:
    lo.vertex_groups.new(name=b.name)
n = len(lo.data.vertices)
if KIND == "helmet":
    lo.vertex_groups["head"].add(list(range(n)), 1.0, "REPLACE")
else:
    select_only(lo)
    dt = lo.modifiers.new("dt", "DATA_TRANSFER"); dt.object = body
    dt.use_vert_data = True; dt.data_types_verts = {"VGROUP_WEIGHTS"}
    dt.vert_mapping = "POLYINTERP_NEAREST"
    dt.layers_vgroup_select_src = "ALL"; dt.layers_vgroup_select_dst = "NAME"
    bpy.ops.object.modifier_apply(modifier="dt")
    # a stiff plate: smooth the weights a few times over the gear's own surface, keep four, normalise
    bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
    for _ in range(3):
        bpy.ops.object.vertex_group_smooth(group_select_mode="ALL", factor=0.5, repeat=2)
    bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
    bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    empty = sum(1 for v in lo.data.vertices if not v.groups)
    if empty:
        ids = [v.index for v in lo.data.vertices if not v.groups]
        lo.vertex_groups["spine_03"].add(ids, 1.0, "REPLACE")
    log("vest weights from the body; %d vertices had none (given to spine_03)" % empty)
lo.parent = arm
lo.matrix_parent_inverse = arm.matrix_world.inverted()
am = lo.modifiers.new("Armature", "ARMATURE"); am.object = arm
lo.name = NAME

# ---------------------------------------------------------------------------------------------- export
mat = bpy.data.materials.new("M_" + NAME); lo.data.materials.clear(); lo.data.materials.append(mat)
select_only(arm, lo, active=arm)
body.select_set(False)
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"},
                         add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True,
                         global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
for k, suf in (("base", "_BaseColor"), ("metallic", "_Metallic"), ("roughness", "_Roughness")):
    if os.path.exists(TEX[k]):
        shutil.copyfile(TEX[k], OUT + NAME + suf + ".png")
log("exported", OUT + NAME + ".fbx")

# ---------------------------------------------------------------------------------------------- check pictures
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = 900; scene.render.resolution_y = 900
sh = scene.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"
bt = os.path.join(os.path.dirname(A["body"]), os.path.splitext(os.path.basename(A["body"]))[0] + "_BaseColor.png")
for o, tex in ((body, bt), (lo, TEX["base"])):
    if os.path.exists(tex):
        pm = bpy.data.materials.new("prev"); pm.use_nodes = True
        tn = pm.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(tex)
        pm.node_tree.links.new(tn.outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
        o.data.materials.clear(); o.data.materials.append(pm)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
cam.data.type = "ORTHO"
focus = Vector(((hmn[0] + hmx[0]) / 2, (hmn[1] + hmx[1]) / 2, (hmn[2] + hmx[2]) / 2 if KIND == "helmet" else hmn[2] - 0.2))
cam.data.ortho_scale = 0.5 if KIND == "helmet" else 1.0
def shoot(fname, view):
    dv = Vector(view).normalized()
    cam.location = focus + dv * 4
    cam.rotation_euler = (-dv).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = OUT + fname
    bpy.ops.render.render(write_still=True)
shoot("check_front.png", (0, -1, 0)); shoot("check_side.png", (1, 0, 0)); shoot("check_q.png", (0.7, -0.7, 0.2)); shoot("check_back.png", (-0.3, 1, 0.1))
log("done")
REPORT.close()
