# Pictures of a man put together from parts and gear, from any side, posed or not: the check before anything goes to the game.
#   blender -b --factory-startup --python Tools/Seal/kit_sheet.py -- --out x.png --wear "SK_ZS_OpA_Top,SK_ZS_OpB_Legs,g_helm_mich"
#       [--views front,q,side,back] [--explode 0] [--pose none|aim] [--focus 0.92 --size 2.0] [--res 700]
# Parts come from Saved/Blender/Meshy/<body>/<body>_parts.blend, gear from Saved/Blender/Seal/gear/<name>.blend.
import bpy, sys, os, math
import numpy as np
from mathutils import Matrix, Vector, Euler
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:]
A = {"views": "front,q,side,back", "explode": "0", "pose": "none", "focus": "0.92", "size": "2.0", "res": "700", "tex": "2048", "clay": "0", "fbx": "0"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene
lift = {"Head": 0.30, "Top": 0.12, "Legs": -0.06, "Hands": 0.0, "Feet": -0.2}
arms, got = [], []
for w in A["wear"].split(","):
    w = w.strip()
    if not w: continue
    f = ROOT + "/Saved/Blender/Seal/gear/" + w + ".blend"
    if not os.path.exists(f): b = w.rsplit("_", 1)[0]; f = ROOT + "/Saved/Blender/Meshy/%s/%s_parts.blend" % (b, b)
    with bpy.data.libraries.load(f) as (src, dst): dst.objects = list(src.objects)
    for o in dst.objects:
        if o is None: continue
        if o.type == "MESH" and o.name.split(".")[0] == w:
            scene.collection.objects.link(o); got.append(o); a = o.parent
            if a and a.name not in scene.collection.objects: scene.collection.objects.link(a); arms.append(a)
            if float(A["explode"]): o.delta_location.z += lift.get(w.rsplit("_", 1)[-1], 0) * float(A["explode"])
if A["fbx"] == "1":      # (the cloth as the game gets it: fit_legs.py and waist_fit.py write only the .fbx)
    for w in A["wear"].split(","):
        b, p = w.rsplit("_", 1); f = ROOT + "/Saved/Blender/Meshy/%s/%s.fbx" % (b, w)
        if not os.path.exists(f): continue
        o0 = next((o for o in got if o.name.split(".")[0] == w), None)
        if not o0:
            with bpy.data.libraries.load(ROOT + "/Saved/Blender/Meshy/%s/%s_parts.blend" % (b, b)) as (src, dst): dst.objects = [n for n in src.objects if n == b + "_" + p.replace("Long", "").replace("In", "")]
            o0 = dst.objects[0]
        old = set(bpy.data.objects); mt = o0.data.materials[0]; bpy.ops.import_scene.fbx(filepath=f)
        for o in set(bpy.data.objects) - old:
            if o.type == "ARMATURE": arms.append(o)
            else: o.data.materials.clear(); o.data.materials.append(mt); got.append(o)
        if o0 in got: got.remove(o0); bpy.data.objects.remove(o0)
bpy.context.view_layer.update()
for im in bpy.data.images:
    if im.size[0] > int(A["tex"]): im.scale(int(A["tex"]), int(A["tex"]))
if A["pose"] != "none":
    R = {"aim": {"upperarm_l": (0, -35, 60), "upperarm_r": (0, 35, -50), "lowerarm_l": (0, 0, 60), "lowerarm_r": (0, 0, -80), "thigh_l": (-35, 0, 0), "calf_l": (45, 0, 0), "spine_02": (12, 0, 0), "head": (-10, 0, 25)},
         "run": {"spine_01": (10, 0, 0), "spine_02": (4, 0, 12), "upperarm_l": (0, -45, 55), "upperarm_r": (0, 45, -45), "lowerarm_l": (0, 0, 75), "lowerarm_r": (0, 0, -80), "thigh_l": (-60, 0, 0), "calf_l": (70, 0, 0), "foot_l": (-10, 0, 0), "thigh_r": (20, 0, 0), "calf_r": (45, 0, 0), "foot_r": (25, 0, 0)}}[A["pose"]]
    for a in arms:
        for n, e in R.items():      # (turned about the world's axes through the joint)
            pb = a.pose.bones[n]; M = a.matrix_world @ pb.matrix; q = Euler([math.radians(x) for x in e]).to_matrix().to_4x4()
            t = Matrix.Translation(M.translation); pb.matrix = a.matrix_world.inverted() @ t @ q @ t.inverted() @ M; bpy.context.view_layer.update()
for a in arms: a.hide_render = True
r = scene.render; r.engine = "BLENDER_WORKBENCH"; n = int(A["res"]); r.film_transparent = False
views = {"front": (0, -1, 0.02), "q": (0.75, -0.75, 0.15), "ql": (-0.75, -0.75, 0.15), "side": (1, 0, 0.02), "left": (-1, 0, 0.02), "back": (-0.0, 1, 0.05), "qb": (0.7, 0.75, 0.2), "top": (0.02, -0.5, 1), "low": (0.3, -0.8, -0.5)}
size = float(A["size"]); asp = 0.62 if size > 1.3 else 1.0; r.resolution_x = int(n * asp); r.resolution_y = n
sh = scene.display.shading; sh.light = "STUDIO"; sh.color_type = "MATERIAL" if A["clay"] == "1" else "TEXTURE"; sh.show_cavity = True; sh.cavity_type = "BOTH"
scene.world = bpy.data.worlds.new("w"); scene.world.color = (0.32, 0.33, 0.35)
scene.view_settings.view_transform = "Standard"
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = size
pics = []
for v in A["views"].split(","):
    d = Vector(views[v]).normalized(); cam.location = Vector((0, 0, float(A["focus"]))) + d * 5; cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    f = A["out"] + "." + v + ".png"; r.filepath = f; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(f)
    a = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(a); pics.append(a.reshape(im.size[1], im.size[0], 4)); os.remove(f)
S = np.concatenate(pics, 1); im = bpy.data.images.new("s", S.shape[1], S.shape[0]); im.pixels.foreach_set(S.ravel()); im.filepath_raw = A["out"]; im.file_format = "PNG"; im.save()
print("SHEET", A["out"], len(got), "pieces")
