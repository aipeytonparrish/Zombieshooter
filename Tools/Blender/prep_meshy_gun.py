# Turns a Meshy AI gun, optic, launcher, drone or tank (one textured statue of a million triangles or more) into a game
# mesh: barrel (or nose) along -Y in Blender, which Unreal reads as +Y - the way the weapon-collection guns are modelled -
# up +Z, scaled to its real length, cut to a triangle budget with the statue's detail baked into a new normal map and an
# ambient-occlusion map. Writes Saved/Blender/Meshy/<name>/<name>.fbx, its textures, a side picture and bounds.json
# (the mesh's box in weapon space: X forward, Y right, Z up, cm - the space ZSGunMeshyParts.inl is written in).
# Run: blender -b --factory-startup --python Tools/Blender/prep_meshy_gun.py -- --in <fbx> --name SM_ZS_X --length 110
#      [--tris 100000] [--bake 1] [--muzzle auto|+|-] [--up auto|+|-] [--axis auto|x|y|z]
import bpy, sys, os, math, time, json, shutil
import numpy as np
from mathutils import Vector, Matrix

T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"in": "", "name": "SM_ZS_Gun", "length": "100", "tris": "100000", "bake": "1", "muzzle": "auto", "up": "auto",
     "axis": "auto", "roll": "0"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
IN = A["in"]; NAME = A["name"]; LENGTH = float(A["length"]) / 100.0
OUT = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
os.makedirs(OUT, exist_ok=True)
def log(*a):
    print("GUN %6.1fs %s" % (time.time() - T0, " ".join(str(x) for x in a)), flush=True)

def select_only(*objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]

def verts_np(o):
    co = np.empty(len(o.data.vertices) * 3, dtype=np.float64); o.data.vertices.foreach_get("co", co)
    return co.reshape(-1, 3)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
(bpy.ops.import_scene.gltf if IN.lower().endswith(".glb") else bpy.ops.import_scene.fbx)(filepath=IN)
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
select_only(*meshes)
if len(meshes) > 1:
    bpy.ops.object.join()
hi = bpy.context.view_layer.objects.active; hi.name = "HI"
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
V = verts_np(hi)
mn, mx = V.min(0), V.max(0)
hi.data.transform(Matrix.Translation(Vector(-(mn + mx) / 2)))
V = verts_np(hi); ext = V.max(0) - V.min(0)
log("statue", os.path.basename(IN), "tris", sum(len(p.vertices) - 2 for p in hi.data.polygons), "extent", tuple(round(e, 3) for e in ext))

# the long axis is the barrel; turn it onto -Y (Blender), keeping Z up unless Z itself is the long one
ax = {"x": 0, "y": 1, "z": 2}.get(A["axis"], int(np.argmax(ext)))
R = Matrix.Identity(4)
if ax == 0:
    R = Matrix.Rotation(math.radians(90), 4, "Z")          # +X -> +Y
elif ax == 2:
    R = Matrix.Rotation(math.radians(-90), 4, "X")         # +Z -> +Y
hi.data.transform(R)
V = verts_np(hi)
# muzzle: the slimmer end (a barrel's cross-section is a fraction of a stock's)
L = V[:, 1].max() - V[:, 1].min()
def end_area(sign):
    y0 = V[:, 1].max() if sign > 0 else V[:, 1].min()
    m = np.abs(V[:, 1] - y0) < 0.08 * L
    s = V[m]
    return (s[:, 0].max() - s[:, 0].min()) * (s[:, 2].max() - s[:, 2].min()) if len(s) else 1e9
mz = A["muzzle"]
if mz == "auto":
    mz = "+" if end_area(+1) < end_area(-1) else "-"
if mz == "+":
    hi.data.transform(Matrix.Rotation(math.radians(180), 4, "Z"))   # muzzle to -Y
up = A["up"]
if up == "-":
    hi.data.transform(Matrix.Rotation(math.radians(180), 4, "Y"))
if float(A["roll"]):
    hi.data.transform(Matrix.Rotation(math.radians(float(A["roll"])), 4, "Y"))
V = verts_np(hi); mn, mx = V.min(0), V.max(0)
hi.data.transform(Matrix.Translation(Vector(-(mn + mx) / 2)))
s = LENGTH / (mx[1] - mn[1])
hi.data.transform(Matrix.Scale(s, 4))
hi.data.update()
V = verts_np(hi); mn, mx = V.min(0), V.max(0)
log("axis", "xyz"[ax], "muzzle end", mz, "scaled x%.3f" % s, "size cm", tuple(round(v * 100, 1) for v in (mx - mn)))

d = os.path.dirname(IN); base = os.path.splitext(os.path.basename(IN))[0]
TEX = {k: os.path.join(d, base + suf + ".png") for k, suf in
       (("base", ""), ("normal", "_normal"), ("metallic", "_metallic"), ("roughness", "_roughness"))}

lo = hi.copy(); lo.data = hi.data.copy(); lo.name = NAME; scene.collection.objects.link(lo)
select_only(lo)
tris_hi = sum(len(p.vertices) - 2 for p in hi.data.polygons)
m = lo.modifiers.new("cut", "DECIMATE"); m.ratio = min(1.0, int(A["tris"]) / max(tris_hi, 1)); m.use_collapse_triangulate = True
bpy.ops.object.modifier_apply(modifier="cut")
try:
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
except Exception:
    pass
lo.data.shade_smooth(); hi.data.shade_smooth()
log("cut to", sum(len(p.vertices) - 2 for p in lo.data.polygons), "tris")

def img_node(mat, path=None, image=None, noncolor=False):
    n = mat.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = image if image else bpy.data.images.load(path)
    if noncolor:
        n.image.colorspace_settings.name = "Non-Color"
    return n
def pbr(name, normal):
    mat = bpy.data.materials.new(name); mat.use_nodes = True
    nt = mat.node_tree; b = nt.nodes["Principled BSDF"]
    if os.path.exists(TEX["base"]):
        nt.links.new(img_node(mat, TEX["base"]).outputs["Color"], b.inputs["Base Color"])
    if normal and os.path.exists(normal):
        t = img_node(mat, normal, noncolor=True); nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(t.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    return mat
hi.data.materials.clear(); hi.data.materials.append(pbr("HI_mat", TEX["normal"]))
lo.data.materials.clear(); lo_mat = pbr("LO_mat", None); lo.data.materials.append(lo_mat)
def bake(kind, size, fname, **kw):
    img = bpy.data.images.new(kind, size, size, alpha=False); img.colorspace_settings.name = "Non-Color"
    n = img_node(lo_mat, image=img, noncolor=True); lo_mat.node_tree.nodes.active = n
    select_only(hi, lo, active=lo)
    t = time.time()
    ext_ = max(mx - mn)
    bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=0.004 * ext_ / 1.0, max_ray_distance=0.012 * ext_,
                        margin=16, **kw)
    img.filepath_raw = OUT + fname; img.file_format = "PNG"; img.save()
    lo_mat.node_tree.nodes.remove(n)
    log("baked", kind, size, "in %.0fs" % (time.time() - t))
if A["bake"] == "1" and lo.data.uv_layers:
    scene.render.engine = "CYCLES"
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
    scene.cycles.samples = 4
    bake("NORMAL", 4096, NAME + "_Normal.png", normal_space="TANGENT")
    scene.world = scene.world or bpy.data.worlds.new("w")
    scene.world.light_settings.distance = 0.05 * max(mx - mn)
    scene.cycles.samples = 64
    bake("AO", 2048, NAME + "_AO.png")

lo.data.materials.clear(); lo.data.materials.append(bpy.data.materials.new("M_" + NAME))
select_only(lo)
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                         global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
for k, suf in (("base", "_BaseColor"), ("metallic", "_Metallic"), ("roughness", "_Roughness")):
    if os.path.exists(TEX[k]):
        shutil.copyfile(TEX[k], OUT + NAME + suf + ".png")
# weapon space (X forward, Y right, Z up, cm): Blender -Y forward; Blender +X is Unreal mesh +X, which yaw -90 turns to weapon -Y
Vl = verts_np(lo)
wmin = [float(-Vl[:, 1].max() * 100), float(-Vl[:, 0].max() * 100), float(Vl[:, 2].min() * 100)]
wmax = [float(-Vl[:, 1].min() * 100), float(-Vl[:, 0].min() * 100), float(Vl[:, 2].max() * 100)]
# a bottom and top profile along the barrel, 1 cm steps (for finding grips, magazines and sights)
prof = []
for xcm in range(int(math.floor(wmin[0])), int(math.ceil(wmax[0])) + 1):
    msk = np.abs(-V[:, 1] * 100 - xcm) < 0.5
    if msk.sum():
        prof.append([xcm, round(float(V[msk, 2].min() * 100), 1), round(float(V[msk, 2].max() * 100), 1),
                     round(float((V[msk, 0].max() - V[msk, 0].min()) * 100), 1)])
json.dump({"min": wmin, "max": wmax, "profile": prof}, open(OUT + "bounds.json", "w"))
log("weapon-space box cm", [round(v, 1) for v in wmin], [round(v, 1) for v in wmax])

# side picture, muzzle to the right, for reading grips off by eye
scene.render.engine = "BLENDER_WORKBENCH"
W_, H_ = 1600, 800
scene.render.resolution_x = W_; scene.render.resolution_y = H_
sh = scene.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"
pm = bpy.data.materials.new("prev"); pm.use_nodes = True
if os.path.exists(TEX["base"]):
    tn = pm.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(TEX["base"])
    pm.node_tree.links.new(tn.outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
lo.data.materials.clear(); lo.data.materials.append(pm)
bpy.data.objects.remove(hi)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
cam.data.type = "ORTHO"; cam.data.ortho_scale = (mx[1] - mn[1]) * 1.1
for nm_, loc, rot in (("side", (-5, 0, 0), (math.radians(90), 0, math.radians(-90))),
                      ("top", (0, 0, 5), (0, 0, math.radians(-90)))):
    cam.location = loc; cam.rotation_euler = rot
    scene.render.filepath = OUT + "view_" + nm_ + ".png"; bpy.ops.render.render(write_still=True)
json.dump({"ortho_cm": cam.data.ortho_scale * 100, "w": W_, "h": H_}, open(OUT + "view.json", "w"))
log("done")
