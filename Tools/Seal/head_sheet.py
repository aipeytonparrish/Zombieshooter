# One piece of headgear on every head A to P, seen close: a picture with sixteen heads on it, for the eye, before the game's own.
#   blender -b --factory-startup --python Tools/Seal/head_sheet.py -- --gear helm_mich,hat_boonie [--under _HeadCap] [--view low|side|front|back] [--out Saved/HeadSheet]
# (With --with eye_wrap,... those are worn too.) The bodies and the gear are the files the game's are made from.
import bpy, sys, os, math
from mathutils import Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GE = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {"gear": "helm_mich", "under": "_HeadCap", "view": "low", "out": ROOT + "/Saved/HeadSheet", "with": "", "men": "ABCDEFGHIJKLMNOP", "px": "360"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; os.makedirs(A["out"], exist_ok=True)
VIEW = {"low": (-38, -14), "side": (-90, 0), "front": (0, -4), "back": (150, 4), "under": (-20, -40)}


def small(tex):
    """The picture at 1024, kept: sixteen heads' full ones take a minute to read."""
    k = ROOT + "/Saved/HeadSheet/_small/" + os.path.basename(tex)
    if not os.path.exists(k) or os.path.getmtime(k) < os.path.getmtime(tex):
        os.makedirs(os.path.dirname(k), exist_ok=True); im = bpy.data.images.load(tex); im.scale(1024, 1024); im.filepath_raw = k; im.file_format = "PNG"; im.save(); bpy.data.images.remove(im)
    return bpy.data.images.load(k, check_existing=True)


def paint(o, tex, tint=(1, 1, 1)):
    m = bpy.data.materials.new(o.name); m.use_nodes = True; nt = m.node_tree
    if os.path.exists(tex): t = nt.nodes.new("ShaderNodeTexImage"); t.image = small(tex); nt.links.new(t.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"]); nt.nodes.active = t
    o.data.materials.clear(); o.data.materials.append(m)


def take(f, want):
    with bpy.data.libraries.load(f) as (s, d): d.objects = [n for n in s.objects if want(n)]
    got = [o for o in d.objects if o and o.type == "MESH"]
    for o in got: sc.collection.objects.link(o)
    bpy.context.view_layer.update(); return got


def stay(o, x):
    import numpy as np
    me = o.data; P = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", P); mw = np.array(o.matrix_world); P = P.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]; P[:, 0] += x
    q = bpy.data.objects.new(o.name, me.copy()); q.data.vertices.foreach_set("co", P.astype(np.float32).ravel()); q.data.update(); sc.collection.objects.link(q); return q


heads = {}
for k, c in enumerate(A["men"]):
    n = "SK_ZS_Op" + c
    for o in take(CH + n + "/" + n + "_parts.blend", lambda s: s == n + A["under"] or s == n + "_Top"):
        q = stay(o, k * 2.0); paint(q, CH + n + "/" + n + "_BaseColor.png"); bpy.data.objects.remove(o)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 0.44; cam.data.clip_end = 1.6
sc.render.engine = "BLENDER_WORKBENCH"; sh = sc.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"; sh.show_cavity = True; sh.show_shadows = False; sc.view_settings.view_transform = "Standard"
px = int(A["px"]); sc.render.resolution_x = sc.render.resolution_y = px; sc.display.render_aa = "5"; sc.world = bpy.data.worlds.new("w"); sc.world.color = (.35, .37, .4); sh.background_type = "WORLD"
import numpy as np
for g in A["gear"].split(","):
    worn = []
    for one in [g] + [w for w in A["with"].split(",") if w]:
        if one.startswith("strap"):      # (each man's own: chin_strap.py. strap_gaiter: the one over a gaiter)
            for k, c in enumerate(A["men"]):
                n_ = "g_strap_" + c + one[5:]
                if not os.path.exists(GE + n_ + ".blend"): continue
                for o in take(GE + n_ + ".blend", lambda s: s == n_): q = stay(o, k * 2.0); paint(q, GE + "g_strap_BaseColor.png"); worn.append(q); bpy.data.objects.remove(o)
            continue
        if one == "-" or not os.path.exists(GE + "g_" + one + ".blend"): print("no", one); continue
        src = take(GE + "g_" + one + ".blend", lambda s: s == "g_" + one)
        for o in src:
            shapes = o.data.shape_keys.key_blocks if o.data.shape_keys else None
            for k, c in enumerate(A["men"]):
                if shapes:
                    for b in shapes[1:]: b.value = 1.0 if b.name == "H_" + c else 0.0
                    dg = bpy.context.evaluated_depsgraph_get(); mods = [(m, m.show_viewport) for m in o.modifiers]
                    for m, _ in mods: m.show_viewport = False
                    bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(dg)); t = bpy.data.objects.new("t", me); t.matrix_world = o.matrix_world; q = stay(t, k * 2.0); bpy.data.objects.remove(t)
                    q.matrix_world = o.matrix_world.Identity(4) if False else q.matrix_world
                else: q = stay(o, k * 2.0)
                paint(q, GE + "g_" + one + "_BaseColor.png"); worn.append(q)
            bpy.data.objects.remove(o)
    for v in A["view"].split(","):
        yaw, pitch = VIEW[v]; cols = 8; rows = (len(A["men"]) + cols - 1) // cols; sheet = np.zeros((rows * px, cols * px, 4), np.float32)
        for k in range(len(A["men"])):
            at = Vector((k * 2.0, 0.0, 1.70)); a = math.radians(yaw); p = math.radians(pitch); d = Vector((math.sin(a) * math.cos(p), -math.cos(a) * math.cos(p), math.sin(p))); cam.location = at + d * 0.9; cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
            sc.render.filepath = A["out"] + "/_t%d.png" % os.getpid(); bpy.ops.render.render(write_still=True); im = bpy.data.images.load(sc.render.filepath, check_existing=False); b = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(b); bpy.data.images.remove(im)
            r = rows - 1 - k // cols; sheet[r * px:(r + 1) * px, (k % cols) * px:(k % cols + 1) * px] = b.reshape(px, px, 4)
        im = bpy.data.images.new("s", cols * px, rows * px); im.pixels.foreach_set(sheet.ravel()); im.filepath_raw = A["out"] + "/%s_%s.jpg" % (g, v); im.file_format = "JPEG"; im.save(); bpy.data.images.remove(im); print("SHEET", g, v, flush=True)
    for q in worn: bpy.data.objects.remove(q)
