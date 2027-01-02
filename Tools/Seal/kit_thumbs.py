"""Catalogue pictures of the wardrobe for the menus: every piece alone, lit like a product, on nothing.

  blender -b --factory-startup --python Tools/Seal/kit_thumbs.py -- [name ...]     (g_helm_mich, SK_ZS_OpA_Top ...; nothing named: all)
  -> Saved/Blender/Seal/thumbs/<name>.png (512, transparent)
"""
import bpy, bmesh, sys, os, glob
import numpy as np
from mathutils import Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
OUT = ROOT + "/Saved/Blender/Seal/thumbs/"; os.makedirs(OUT, exist_ok=True)
want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if not want:
    want = [os.path.basename(f)[:-4] for f in sorted(glob.glob(ROOT + "/Saved/Blender/Seal/gear/g_*.fbx")) if not f.endswith(("_l.fbx", "belt_hip.fbx", "short.fbx", "defendrail.fbx", "defendover.fbx", "comrail.fbx", "comover.fbx", "turbomask.fbx", "gogglesmask.fbx"))]
    want += ["SK_ZS_Op%s_%s" % (b, p) for b in "ABCDEFGHIJKLMNOP" for p in ("Head", "Top", "Legs", "Hands", "Feet")]
    want += ["SK_ZS_Op%s_%s" % (b, p) for b in "QRST" for p in ("Top", "Legs", "Hands", "Feet")]
TAN = (0.235, 0.165, 0.095)
VIEW = {"g_pack": (0.55, 0.85, 0.12), "g_belt_dropleg": (0.9, -0.5, 0.05), "g_belt": (0.45, -0.85, 0.45), "g_nvg": (0.6, -0.8, 0.15), "g_head": (0.7, -0.75, 0.1), "g_ears": (0.7, -0.75, 0.1), "g_hol": (0.9, -0.5, 0.05), "g_eye": (0.5, -0.85, 0.15), "g_hat": (0.6, -0.8, 0.2), "g_helm": (0.75, -0.7, 0.14),
        "Top": (0.18, -1, 0.04), "Legs": (0.22, -1, 0.03), "Feet": (0.8, -0.75, 0.32), "Hands": (0.75, -0.6, 0.15), "Head": (0.42, -0.9, 0.04)}


def view(n):
    for k, v in VIEW.items():
        if n.startswith(k) or n.endswith("_" + k): return Vector(v).normalized()
    return Vector((0.35, -0.95, 0.08)).normalized()


bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; r = sc.render; r.engine = "CYCLES"; r.film_transparent = True
pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
for x in pr.devices: x.use = x.type == "OPTIX"
sc.cycles.device = "GPU"; sc.cycles.samples = 48; sc.cycles.use_denoising = True; r.resolution_x = r.resolution_y = 512; sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"
sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True; sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.6, 0.7, 1); sc.world.node_tree.nodes["Background"].inputs[1].default_value = 0.35
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"
suns = []
for e, c in ((3.6, (1, 0.93, 0.84)), (1.0, (0.75, 0.86, 1)), (4.0, (1, 0.86, 0.68))):
    l = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); l.data.energy = e; l.data.color = c; l.data.angle = 0.25; sc.collection.objects.link(l); suns.append(l)
mats = {}; DROP = []


def mat(tex):
    if tex in mats: return mats[tex]
    m = bpy.data.materials.new(tex); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]; im = {}
    for k in "CNM":
        f = ROOT + "/Saved/Blender/Seal/kit/T_%s_%s.png" % (tex, k); i = bpy.data.images.load(f)
        if i.size[0] > 4096: i.scale(4096, 4096)
        if k != "C": i.colorspace_settings.name = "Non-Color"
        if k == "M": i.alpha_mode = "CHANNEL_PACKED"
        n = t.nodes.new("ShaderNodeTexImage"); n.image = i; im[k] = n
    # cloth in one tan, shaded by its own picture; the rest as it is
    bw = t.nodes.new("ShaderNodeRGBToBW"); t.links.new(im["C"].outputs[0], bw.inputs[0])
    dv = t.nodes.new("ShaderNodeMath"); dv.operation = "MULTIPLY"; dv.inputs[1].default_value = 6.0; dv.use_clamp = False; t.links.new(bw.outputs[0], dv.inputs[0])
    mul = t.nodes.new("ShaderNodeVectorMath"); mul.operation = "SCALE"; mul.inputs[0].default_value = TAN; t.links.new(dv.outputs[0], mul.inputs["Scale"])
    gt = t.nodes.new("ShaderNodeMath"); gt.operation = "GREATER_THAN"; gt.inputs[1].default_value = 0.8; t.links.new(im["M"].outputs[1], gt.inputs[0])
    mx = t.nodes.new("ShaderNodeMix"); mx.data_type = "RGBA"; t.links.new(gt.outputs[0], mx.inputs["Factor"]); t.links.new(im["C"].outputs[0], mx.inputs[6]); t.links.new(mul.outputs[0], mx.inputs[7]); t.links.new(mx.outputs[2], b.inputs["Base Color"])
    sp = t.nodes.new("ShaderNodeSeparateColor"); t.links.new(im["M"].outputs[0], sp.inputs[0]); t.links.new(sp.outputs[1], b.inputs["Roughness"]); t.links.new(sp.outputs[2], b.inputs["Metallic"])
    nm = t.nodes.new("ShaderNodeNormalMap"); t.links.new(im["N"].outputs[0], nm.inputs["Color"]); t.links.new(nm.outputs[0], b.inputs["Normal"])
    mats[tex] = (m, list(im.values())); return mats[tex]


for w in want:
    f = ROOT + "/Saved/Blender/Seal/gear/" + w + ".blend"; tex = "g_belt_war" if w == "g_belt_slick" else "g_belt_patrol" if w == "g_belt_sapper" else w
    if not os.path.exists(f): tex = w.rsplit("_", 1)[0]; f = ROOT + "/Saved/Blender/Meshy/%s/%s_parts.blend" % (tex, tex)
    names = [w] + ([tex + "_Top"] if w.endswith("_Head") else [tex + "_Legs"] if w.endswith("_Feet") and w[-6] in "IJKLMNOP" else [])      # (a low shoe is shown with the end of the trouser leg over it: it has no shaft of its own)
    with bpy.data.libraries.load(f) as (src, dst): dst.objects = [n for n in src.objects if n in names]
    obs = [o for o in dst.objects if o and o.type == "MESH"]
    for o in obs:
        sc.collection.objects.link(o); o.data.materials.clear(); o.data.materials.append(mat(tex)[0])
        for md in o.modifiers: md.show_render = md.show_viewport = False
        o.parent = None
    bpy.context.view_layer.update()
    main = next(o for o in obs if o.name.split(".")[0] == w)
    if w[:2] == "SK" and not w.endswith("_Head"):      # (the sleeve that runs on inside the next piece has no picture of its own: its patch of the texture is a line. Off, with any crumbs.)
        bm = bmesh.new(); bm.from_mesh(main.data); uv = bm.loops.layers.uv.active; dead = []
        for fc in bm.faces:
            t = [l[uv].uv for l in fc.loops]; au = abs((t[1] - t[0]).cross(t[2] - t[0])) / 2; ar = fc.calc_area()
            if ar > 1e-9 and au / ar < 0.004: dead.append(fc)
        bmesh.ops.delete(bm, geom=dead, context="FACES"); seen = set(); n = len(bm.verts); bm.verts.ensure_lookup_table()
        for s0 in bm.verts:
            if s0 in seen: continue
            q_ = [s0]; seen.add(s0); isle = []
            while q_:
                x = q_.pop(); isle.append(x)
                for e in x.link_edges:
                    y = e.other_vert(x)
                    if y not in seen: seen.add(y); q_.append(y)
            if len(isle) < n * (0.1 if w.endswith("_Hands") else 0.02): DROP.extend(isle)
        print("SHEET dead", len(dead), "crumbs", len(DROP)); bmesh.ops.delete(bm, geom=DROP, context="VERTS"); DROP.clear(); bm.to_mesh(main.data); bm.free()
    v = np.empty(len(main.data.vertices) * 3, np.float32); main.data.vertices.foreach_get("co", v); P = v.reshape(-1, 3) @ np.array(main.matrix_world.to_3x3()).T + np.array(main.matrix_world.translation)
    if w.endswith("_Hands") or w.endswith("_Feet"): P = P[P[:, 0] > 0] if w.endswith("_Hands") else P
    for o in obs:
        if o is not main and w.endswith("_Feet"):
            bm = bmesh.new(); bm.from_mesh(o.data); M = o.matrix_world; Mi = M.inverted(); bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=Mi @ Vector((0, 0, 0.175)), plane_no=(M.to_3x3().transposed() @ Vector((0, 0, 1))).normalized(), clear_outer=True); bm.to_mesh(o.data); bm.free()
            x = np.array([M @ y.co for y in o.data.vertices]); P = np.concatenate([P, x]) if len(x) else P
    if w.endswith("_Hands"):      # (one glove, back of the hand to the lens)
        bpy.context.view_layer.objects.active = main; main.select_set(True); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="DESELECT"); bpy.ops.object.mode_set(mode="OBJECT")
        s = v.reshape(-1, 3)[:, 0] < 0; main.data.vertices.foreach_set("select", s); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.delete(type="VERT"); bpy.ops.object.mode_set(mode="OBJECT")
    d = view(w); q = (-d).to_track_quat("-Z", "Y"); R = np.array(q.to_matrix()); C = P @ R; lo, hi = C.min(0), C.max(0)
    if w.endswith("_Head"): lo[1] -= 0.05
    c = (lo + hi) / 2; cam.rotation_euler = q.to_euler(); cam.location = Vector(R @ c) + d * 5; cam.data.ortho_scale = float(max(hi[0] - lo[0], hi[1] - lo[1])) * 1.06
    for l, a in zip(suns, ((-0.8, 0.9, 0.9), (1.2, 0.1, 0.5), (0.9, 0.7, -0.9))): l.rotation_euler = Vector(R @ np.array(a)).to_track_quat("Z", "Y").to_euler()
    r.filepath = OUT + w + ".png"; bpy.ops.render.render(write_still=True); print("SHEET", w, flush=True)
    for o in obs: bpy.data.objects.remove(o)
    if len(mats) > 1:      # (big pictures: let the last ones go)
        for t in [t for t in mats if t != tex]:
            for n in mats[t][1]: bpy.data.images.remove(n.image)
            bpy.data.materials.remove(mats[t][0]); del mats[t]
