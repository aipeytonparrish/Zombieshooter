"""Catalogue pictures of the armoury for the menus: each gun as issued (sight and suppressor on) and each part alone.

  blender -b --factory-startup --python Tools/Seal/gun_thumbs.py -- [id ...]     (SF_CQB, OPT_ELCAN ...; nothing named: all)
  -> Saved/Blender/Seal/thumbs/<id>.png (guns 1024x602, parts 640x512, transparent)
Weapon space, cm: X to the muzzle, Y right, Z up; the places are ZSSealGunFit.inl's.
"""
import bpy, sys, os, math
import numpy as np
from mathutils import Vector, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
OUT = ROOT + "/Saved/Blender/Seal/thumbs/"; os.makedirs(OUT, exist_ok=True)
HOLO = lambda x, rail: ("SFHolo", (x, 0, rail + 2.7), (0, 0, 0))
def scope(n, eye_x, rail, e, bottom, sink):      # (eyepiece place on the model, its foot)
    return (n, (eye_x - e, 0, rail - sink - bottom), (0, 0, 0))
LP = lambda x, rail: scope("SFLPVO", x, rail, -13.5, -4.28, 0.35)
SUP = lambda x, z: ("SFSupp", (x + 8.5, 0, z), (0, 0, 180))
GUNS = {
    "SF_CQB": ("SFCQB", [HOLO(-7, 10.35)]), "SF_M4": ("SFM4", [HOLO(-6, 11.5), SUP(37.5, 8.35)]), "SF_416": ("SF416", [HOLO(-5, 12.7), SUP(35.5, 8.9)]),
    "SF_SCAR": ("SFSCAR", [LP(-21.5, 10.4), SUP(37, 6.0)]), "SF_PDW": ("SFPDW", [HOLO(-3, 14.75)]), "SF_SHOT": ("SFShot", [HOLO(-6, 10.3)]), "SF_DMR": ("SFDMR", []),
    "SF_BOLT": ("SFBolt", [LP(-27, 8.9), ("SFBipod", (15, 0, 0.6), (0, -78, 0), (0, 0, -9.6))]), "SF_LMG": ("SFLMG", [HOLO(-9, 12.8)]), "SF_MK48": ("SFMK48", [scope("SFElcan", -15, 9.9, -7.7, -3.7, 0.5)]),
    "SF_PISTOL": ("SFPistol", []), "SF_COMPACT": ("SFP27", []),
    "SF_SMG": ("SFSMG", [HOLO(1, 11)]), "SF_BLK": ("SFBLK", [HOLO(-4, 10.1)]), "SF_AR10": ("SFAR10", [HOLO(-6, 10.3)]), "SF_LONG": ("SFLong", []), "SF_SPR": ("SFSPR", [LP(-23.5, 10), SUP(44.8, 6.5), ("SFBipod", (28, 0, 5.4), (0, -78, 0), (0, 0, -9.6))]),
    "SF_EBR": ("SFEBR", [LP(-21.5, 9.1), ("SFBipod", (24, 0, 2.4), (0, -78, 0), (0, 0, -9.6))]), "SF_AUTO": ("SFAuto", [HOLO(-3, 9.3)]), "SF_FIFTY": ("SFFifty", [LP(-33, 10.2)]), "SF_MG60": ("SFMG60", []), "SF_AKS": ("SFAKS", []),
    "SF_P45": ("SFP45", []), "SF_P1911": ("SFP1911", []) }
PARTS = {"OPT_HOLO": "SFHolo", "OPT_MICRO": "SFMicro", "OPT_PRISM": "SFPrism", "OPT_ELCAN": "SFElcan", "OPT_LPVO": "SFLPVO", "MUZ_SUPPRESSOR": "SFSupp", "MUZ_CAN": "SFCan", "UB_VGRIP": "SFVert", "UB_BIPOD": "SFBipod", "LAS_LASER": "SFLaser", "LAS_LIGHT": "SFLight",
         "OPT_REFLEX": "SFReflex", "OPT_TUBE": "SFTube", "OPT_HYBRID": "SFHybrid", "OPT_TEN": "SFTen", "OPT_PIGGY": "SFPiggy", "MUZ_BRAKE": "SFBrake", "MUZ_PRONG": "SFProng", "MUZ_SHORT": "SFShort",
         "UB_ANGLED": "SFAngled", "UB_STUBBY": "SFStubby", "UB_STOP": "SFStop", "UB_POD": "SFPod", "LAS_MINI": "SFMini", "LAS_BIG": "SFBig", "LAS_DUAL": "SFDual"}
want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
want = want or list(GUNS) + list(PARTS) + ["LAS_COMBO"]

bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; r = sc.render; r.engine = "CYCLES"; r.film_transparent = True
pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
for x in pr.devices: x.use = x.type == "OPTIX"
sc.cycles.device = "GPU"; sc.cycles.samples = 64; sc.cycles.use_denoising = True; sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"; sc.view_settings.exposure = 0.9
sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True; bg = sc.world.node_tree.nodes["Background"]; bg.inputs[0].default_value = (0.6, 0.65, 0.72, 1); bg.inputs[1].default_value = 0.8
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.clip_end = 2000
suns = []
for e, c in ((4.0, (1, 0.95, 0.88)), (1.6, (0.78, 0.88, 1)), (6.0, (1, 0.88, 0.72))):
    l = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); l.data.energy = e; l.data.color = c; l.data.angle = 0.5; sc.collection.objects.link(l); suns.append(l)


def put(name, at=(0, 0, 0), rot=(0, 0, 0), first=(0, 0, 0)):
    d = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/SM_ZS_%s" % (name, name); had = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=d + ".fbx"); obs = [o for o in bpy.data.objects if o not in had and o.type == "MESH"]
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]
    def pic(k, data=True):
        i = bpy.data.images.load(d + "_%s.png" % k, check_existing=True); n = t.nodes.new("ShaderNodeTexImage"); n.image = i
        if data: i.colorspace_settings.name = "Non-Color"
        return n.outputs[0]
    t.links.new(pic("BaseColor", False), b.inputs["Base Color"]); t.links.new(pic("Roughness"), b.inputs["Roughness"]); t.links.new(pic("Metallic"), b.inputs["Metallic"])
    nm = t.nodes.new("ShaderNodeNormalMap"); t.links.new(pic("Normal"), nm.inputs["Color"]); t.links.new(nm.outputs[0], b.inputs["Normal"])
    P = []
    for o in obs:
        v = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", v); M = np.array(o.matrix_world); P.append(v.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3])
    A = np.concatenate(P); size = A.max(0) - A.min(0); k = 100.0 if size.max() < 3 else 1.0
    # the model's own axes to the gun's: UE takes (x, -y, z) and the part is turned -90 about Z
    ue = Matrix(((0, -1, 0, 0), (-1, 0, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1)))      # (forward = UE y = -y; right = -UE x = -x)
    R = Matrix.Translation(at) @ Matrix.Rotation(math.radians(rot[2]), 4, "Z") @ Matrix.Rotation(math.radians(rot[1]), 4, "Y") @ Matrix.Rotation(math.radians(rot[0]), 4, "X") @ Matrix.Translation(first)
    out = []
    # (weapon space is left handed: drawn mirrored in Y it is a true picture)
    flip = Matrix.Diagonal((1, -1, 1, 1))
    for o in obs:
        M = flip @ R @ ue @ Matrix.Scale(k, 4) @ o.matrix_world; o.parent = None; o.matrix_world = M; o.data.materials.clear(); o.data.materials.append(m); out.append(o)
    return out


for w in want:
    if w in GUNS:
        g, more = GUNS[w]; obs = put(g); [obs.extend(put(*x)) for x in more]; r.resolution_x, r.resolution_y = 1024, 602; d = Vector((0.10, -1, 0.10)).normalized()
    else:
        obs = put(PARTS[w]) if w in PARTS else put("SFLaser") + put("SFLight", (0, 0, -7)); r.resolution_x, r.resolution_y = 640, 512
        d = Vector((-0.45, -0.85, 0.28) if w.startswith("OPT") else (0.35, -0.9, 0.25)).normalized()
    bpy.context.view_layer.update(); P = []
    for o in obs:
        v = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", v); M = np.array(o.matrix_world); P.append(v.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3])
    P = np.concatenate(P); print("SHEET", w, "min", P.min(0).round(1), "max", P.max(0).round(1))
    q = (-d).to_track_quat("-Z", "Y"); R = np.array(q.to_matrix()); C = P @ R; lo, hi = C.min(0), C.max(0); c = (lo + hi) / 2; asp = r.resolution_x / r.resolution_y
    cam.rotation_euler = q.to_euler(); cam.location = Vector(R @ c) + d * 500; cam.data.ortho_scale = float(max(hi[0] - lo[0], (hi[1] - lo[1]) * asp)) * 1.08
    for l, a in zip(suns, ((-0.6, 0.9, 0.9), (1.2, 0.1, 0.7), (0.5, 1.2, -0.7))): l.rotation_euler = Vector(R @ np.array(a)).to_track_quat("Z", "Y").to_euler()
    r.filepath = OUT + w + ".png"; bpy.ops.render.render(write_still=True)
    for o in obs: bpy.data.objects.remove(o)
