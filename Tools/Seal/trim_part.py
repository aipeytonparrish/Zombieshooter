# Takes stray scraps off one finished part of a body: what stands higher than a line round his neck, by direction.
#   blender -b --factory-startup --python Tools/Seal/trim_part.py -- --part SK_ZS_OpI_Top --above "185:215:1.548,318:345:1.556"      (degrees about the neck, 270 = his front; metres)
import bpy, sys, os, bmesh
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); argv = sys.argv[sys.argv.index("--") + 1:]; A = {argv[i].lstrip("-"): argv[i + 1] for i in range(0, len(argv) - 1, 2)}
# ... --part SK_ZS_OpI_Head --patch 0.70:0.735:0.10:0.16      (faces painted from that corner of his picture, his collar, take the skin of the neck beside them)
part = A["part"]; body = part[:9]; D = ROOT + "/Saved/Blender/Meshy/%s/" % body; f = D + body + "_parts.blend"; bpy.ops.wm.open_mainfile(filepath=f); ob = bpy.data.objects[part]; arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]
if ob.name not in bpy.context.scene.collection.all_objects: bpy.context.scene.collection.objects.link(ob)
if not arms:
    with bpy.data.libraries.load(ROOT + "/Saved/Blender/Meshy/SK_ZS_OpA/SK_ZS_OpA.blend") as (s, d): d.objects = list(s.objects)
    arms = [o for o in d.objects if o.type == "ARMATURE"]
arm = arms[0]; new_arm = arm.name not in bpy.context.scene.collection.all_objects
if new_arm: bpy.context.scene.collection.objects.link(arm)
for o in list(bpy.data.objects) + list(bpy.data.armatures):
    if o.name == "root" and o not in (arm, arm.data): o.name = "old_root"
arm.name = arm.data.name = "root"      # (Docs/BodyStandard.md: that is what the first bone is called in the game)
bpy.context.view_layer.update(); bm = bmesh.new(); bm.from_mesh(ob.data); gone = []
if "patch" in A:
    u0, u1, v0, v1 = map(float, A["patch"].split(":")); ly = bm.loops.layers.uv.active; bad = [f for f in bm.faces if any(u0 < l[ly].uv.x < u1 and v0 < l[ly].uv.y < v1 for l in f.loops) and f.calc_area() > float(A.get("big", 0)) * 1e-6 and (ob.matrix_world @ f.calc_center_median()).z < 1.62]; W = lambda f: ob.matrix_world @ f.calc_center_median()
    if "where" in A:      # (or every large face in a box: x0:x1:y0:y1:z0:z1, metres)
        b = list(map(float, A["where"].split(":"))); bad = [f for f in bm.faces if f.calc_area() > float(A.get("big", 0)) * 1e-6 and all(b[2 * i] < W(f)[i] < b[2 * i + 1] for i in range(3))]
    im = bpy.data.images.load(D + body + "_BaseColor.png"); w_, h_ = im.size; px = np.empty(w_ * h_ * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(h_, w_, 4); skin = []
    for f in bm.faces:
        c = W(f)
        if c.z > 1.60 or f in bad: continue
        u = np.mean([l[ly].uv for l in f.loops], 0); q = px[int(u[1] % 1 * (h_ - 1)), int(u[0] % 1 * (w_ - 1)), :3]
        if q[0] - q[2] > 0.15 and q[0] > 0.3: skin.append((np.array(c), u))
    if "dark" in A:      # (and what is painted like his hair below this height on his neck)
        for f in bm.faces:
            if W(f).z < float(A["dark"]):
                u = np.mean([l[ly].uv for l in f.loops], 0)
                if px[int(u[1] % 1 * (h_ - 1)), int(u[0] % 1 * (w_ - 1)), :3].max() < 0.2: bad.append(f)
    at = np.array([s[0] for s in skin])
    for f in bad:
        k = int(np.argmin(np.linalg.norm(at - np.array(W(f)), axis=1)))
        for l in f.loops: l[ly].uv = skin[k][1]
    print("PATCH", part, len(bad), "faces")
if "under" in A:      # --under Top:0.004:1.50:1.60      (his neck, where it comes through that part of his between those heights: back under it by so much)
    from mathutils.bvhtree import BVHTree
    o_, g_, a_, b_ = A["under"].split(":"); top = bpy.data.objects[body + "_" + o_]; T = BVHTree.FromPolygons([top.matrix_world @ v.co for v in top.data.vertices], [tuple(p.vertices) for p in top.data.polygons]); inv = ob.matrix_world.inverted(); k = 0
    for v in bm.verts:
        p = ob.matrix_world @ v.co
        if not float(a_) < p.z < float(b_): continue
        d = p.copy(); d.x, d.y, d.z = p.x, p.y - 0.02, 0; r = d.length; d.normalize(); o = p - d * r; o.z = p.z
        hit = T.ray_cast(o + d * (r + 0.03), -d, 0.03 + min(r * 0.35, 0.02) + float(g_))      # (from outside in: the cloth over him here)
        if hit[0] is None: continue
        far = (hit[0] - o).length - float(g_)
        if r > far: v.co = inv @ (o + d * far); k += 1
    print("UNDER", part, k, "points")
for v in bm.verts:
    p = ob.matrix_world @ v.co; a = np.degrees(np.arctan2(p.y - 0.02, p.x)) % 360
    if np.hypot(p.x, p.y - 0.02) < 0.13 and any(float(x[0]) <= a <= float(x[1]) and p.z > float(x[2]) for x in (q.split(":") for q in A.get("above", "0:0:9").split(","))): gone.append(v)
bmesh.ops.delete(bm, geom=gone, context="VERTS"); bm.to_mesh(ob.data); bm.free(); print("TRIM", part, "took", len(gone), "points"); keep = list(ob.data.materials)
ob.data.materials.clear(); ob.data.materials.append(bpy.data.materials.new("M_" + part))
if not any(m.type == "ARMATURE" and m.object for m in ob.modifiers): ob.parent = arm; ob.matrix_parent_inverse = arm.matrix_world.inverted(); ob.modifiers.new("Armature", "ARMATURE").object = arm
bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=D + part + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
ob.data.materials.clear(); [ob.data.materials.append(m) for m in keep]; bpy.ops.wm.save_mainfile()
