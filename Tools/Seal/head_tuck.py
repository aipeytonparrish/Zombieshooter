# The heads worn under a tube of cloth (gaiter, balaclava) without the skin and beard the cloth hides: whatever he does with his neck,
# nothing can come through. Makes _HeadTube, _HeadTubeCap, _HeadTubeLow from the _HeadGait heads and _HeadHood from _HeadMask.
#   blender -b --factory-startup --python Tools/Seal/head_tuck.py [-- --men BK]      then import_kit.sh with those names
import bpy, sys, os, bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GEAR = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
if "gear" in A: GEAR = A["gear"]
EDGE = 0.020      # how much skin stays inside the cloth's edge, metres


def load(f):
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update()
    return next(o for o in new if o.type == "ARMATURE"), next(o for o in new if o.type == "MESH")


for X in A.get("men", "ABCDEFGHIJKLMNOP"):
    n = "SK_ZS_Op" + X
    for frm, to, cloth in (("HeadGait", "HeadTube", "g_face_gaiter"), ("HeadGaitCap", "HeadTubeCap", "g_face_gaiter"), ("HeadGaitLow", "HeadTubeLow", "g_face_gaiter"), ("HeadMask", "HeadHood", "g_face_balaclava")):
        if A.get("only", "") not in to: continue
        bpy.ops.wm.read_factory_settings(use_empty=True); _, c = load(GEAR + cloth + ".fbx"); M = c.matrix_world
        gn = [g.name for g in c.vertex_groups]; CP = [M @ v.co for v in c.data.vertices]; CW = [{gn[g.group]: g.weight for g in v.groups if g.weight > 0.001} for v in c.data.vertices]; KD = KDTree(len(CP)); [KD.insert(q, i) for i, q in enumerate(CP)]; KD.balance()
        T = BVHTree.FromPolygons([M @ v.co for v in c.data.vertices], [tuple(p.vertices) for p in c.data.polygons]); [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]; [bpy.data.armatures.remove(a) for a in list(bpy.data.armatures)]
        arm, ob = load(CH + n + "/" + n + "_" + frm + ".fbx"); H, N1 = (arm.matrix_world @ arm.data.bones[b].head_local for b in ("head", "neck_01"))
        back = lambda z: np.interp(z, [N1.z, H.z, H.z + 0.06], [N1.y - 0.008, H.y - 0.008, H.y - 0.008])      # (the line up the middle of the neck)
        def over(p, dz):
            z = p.z + dz; o = Vector((H.x, back(z), z)); d = Vector((p.x - o.x, p.y - o.y, 0))
            if d.length < 1e-4: return True
            return T.ray_cast(o, d.normalized(), 0.26)[0] is not None
        bm = bmesh.new(); bm.from_mesh(ob.data); W = ob.matrix_world; hid = {v for v in bm.verts if over(W @ v.co, 0) and over(W @ v.co, EDGE) and over(W @ v.co, -EDGE)}
        gone = [f for f in bm.faces if all(v in hid for v in f.verts)]; was = len(bm.faces); bmesh.ops.delete(bm, geom=gone, context="FACES")
        if to == "HeadHood":      # (the strip of neck left at the cloth's edge bends with the cloth and stays inside it)
            dl = bm.verts.layers.deform.active; vg = {g.name: g.index for g in ob.vertex_groups}; I = W.inverted(); N_ = 0
            for v in [v for v in bm.verts if v.link_faces]:
                q = W @ v.co
                if q.z > H.z - 0.01: continue
                near = KD.find_n(q, 8); d = near[0][2]; o = Vector((H.x, back(q.z), q.z)); dr = Vector((q.x - o.x, q.y - o.y, 0)); r = dr.length
                hit = T.ray_cast(o, dr.normalized(), 0.26) if r > 1e-4 else (None,) * 4; k = 1.0 if hit[0] is not None else max(0.0, 1 - (d / 0.085) ** 1.6)
                if k <= 0: continue
                w = {}; tot = sum(1 / (0.003 + x[2]) for x in near)
                for _, i, e in near:
                    for g, x in CW[i].items(): w[g] = w.get(g, 0) + x / (0.003 + e) / tot
                was_w = {ob.vertex_groups[g].name: x for g, x in v[dl].items()}; v[dl].clear(); t2 = sum(w.values()) or 1; t1 = sum(was_w.values()) or 1
                for g in set(w) | set(was_w):
                    x = k * w.get(g, 0) / t2 + (1 - k) * was_w.get(g, 0) / t1
                    if x > 0.002 and g in vg: v[dl][vg[g]] = x
                if hit[0] is not None and r > hit[3] - 0.004: v.co = I @ (o + dr.normalized() * max(0.02, hit[3] - 0.004))
                N_ += 1
            print("RIM", n, N_, "points of neck move with the cloth", flush=True)
        # (and what is left hanging in the air: the end of a beard below the cloth, a crumb of an ear)
        seen, scraps = set(), []
        for f in bm.faces:
            if f in seen: continue
            part, todo = [], [f]; seen.add(f)
            while todo:
                g = todo.pop(); part.append(g)
                for e in g.edges:
                    for h in e.link_faces:
                        if h not in seen: seen.add(h); todo.append(h)
            q = [W @ g.calc_center_median() for g in part]; far = np.mean([np.hypot(p.x - H.x, p.y - back(p.z)) for p in q]); top = max(p.z for p in q)
            if top < H.z + 0.05 and far > 0.078 or len(part) < 40 and top < H.z + 0.16: scraps += part
        bmesh.ops.delete(bm, geom=scraps, context="FACES"); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS"); left = len(bm.faces); bm.to_mesh(ob.data); bm.free()
        for o in list(bpy.data.objects) + list(bpy.data.armatures):
            if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
        arm.name = arm.data.name = "root"; ob.name = n + "_" + to
        bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=CH + n + "/" + n + "_" + to + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        print("TUCK", n, to, "%d faces of %d stay, %d of them were hanging loose and went" % (left, was, len(scraps)), flush=True)
