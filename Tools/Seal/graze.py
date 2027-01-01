# Takes off a hat what only grazes his skin: lining that lies inside most of the sixteen heads and pokes out of the rest by a few millimetres shows
# as dark crumbs on a cheek. And, if asked, a stray spike in a box (x0:x1:y0:y1:z0:z1, metres, as the gear stands on him).
#   blender -b --factory-startup --python Tools/Seal/graze.py -- --gear g_hat_trapper [--heads HeadCap] [--out 0.005] [--few 9] [--cut 0.05:0.12:-0.03:0.015:1.50:1.552]      then import_kit.sh
import bpy, sys, os, shutil, bmesh
import numpy as np
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GEAR = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {"heads": "HeadCap", "out": "0.005", "few": "9", "men": "ABCDEFGHIJKLMNOP"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
G = A["gear"]; f = GEAR + G + ".fbx"; was_ = GEAR + G + "_before_graze.fbx"; bpy.ops.wm.read_factory_settings(use_empty=True)


def load(p):
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=p); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update()
    return next(o for o in new if o.type == "ARMATURE"), next(o for o in new if o.type == "MESH")


if not os.path.exists(was_): shutil.copyfile(f, was_)
arm, ob = load(was_); W = ob.matrix_world.copy(); P = [W @ v.co for v in ob.data.vertices]; sd = []
for c in A["men"]:
    n = "SK_ZS_Op" + c; a_, h = load(CH + n + "/" + n + "_" + A["heads"] + ".fbx"); M = h.matrix_world; T = BVHTree.FromPolygons([M @ v.co for v in h.data.vertices], [tuple(p.vertices) for p in h.data.polygons]); s = np.full(len(P), 9.0)
    for i, p in enumerate(P):
        q, nn, _, d = T.find_nearest(p, 0.05)
        if q is not None: s[i] = d if (p - q).dot(nn) >= 0 else -d
    sd.append(s)
    for x in (a_, h): bpy.data.objects.remove(x)
sd = np.array(sd); far = sd > 8; out = ((sd > 0.0003) & ~far).sum(0) + far.sum(0); most = np.where(far, 1, sd).max(0); bm = bmesh.new(); bm.from_mesh(ob.data); bm.verts.ensure_lookup_table(); box = [float(x) for x in A["cut"].split(":")] if "cut" in A else None
print("OUT OF HOW MANY HEADS", np.bincount(out, minlength=17).tolist()); bad = (most < float(A["out"])) & (out <= int(A["few"]))
gone = [g for g in bm.faces if all(bad[v.index] for v in g.verts)]; a = len(gone); gs = set(gone)
if box:
    for g in bm.faces:
        c = W @ g.calc_center_median()
        if g not in gs and box[0] < c.x < box[1] and box[2] < c.y < box[3] and box[4] < c.z < box[5]: gone.append(g)
bmesh.ops.delete(bm, geom=gone, context="FACES"); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS"); left = len(bm.faces); bm.to_mesh(ob.data); bm.free()
for o in list(bpy.data.objects) + list(bpy.data.armatures):
    if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
arm.name = arm.data.name = "root"; ob.name = G
bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("GRAZE %s: %d faces that only grazed him and %d of a spike gone, %d stay" % (G, a, len(gone) - a, left), flush=True)
