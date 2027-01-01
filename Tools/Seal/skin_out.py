# Every head's necks with their faces looking outwards: a piece made with its faces turned in shows the game its far side from within.
#   blender -b --factory-startup --python Tools/Seal/skin_out.py -- [--men DI] [--fix 1]      then import_kit.sh with the names it turned round
import bpy, sys, os, bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
for X in A.get("men", "ABCDEFGHIJKLMNOP"):
    n = "SK_ZS_Op" + X
    for f in sorted(os.listdir(CH + n)):
        if not (f.startswith(n + "_Head") and f.endswith(".fbx")) or A.get("only", "") not in f: continue
        bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=CH + n + "/" + f); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); bpy.context.view_layer.update()
        H, N1 = ((arm.matrix_world @ arm.data.bones[b].head_local) for b in ("head", "neck_01")); W = ob.matrix_world; R3 = W.to_3x3(); bm = bmesh.new(); bm.from_mesh(ob.data); key = lambda v: tuple(round(c, 5) for c in v.co); par = {}
        def find(p):
            while par.setdefault(p, p) != p: par[p] = par[par[p]]; p = par[p]
            return p
        for g in bm.faces:
            k = [key(v) for v in g.verts]
            for q in k[1:]: par[find(k[0])] = find(q)
        parts = {}
        for g in bm.faces: parts.setdefault(find(key(g.verts[0])), []).append(g)
        for p in parts.values():
            if len(p) < 400: continue
            s = a = 0.0; zs = []
            for g in p:
                c = W @ g.calc_center_median(); zs.append(c.z)
                if c.z > H.z + 0.01: continue
                t = (c.z - N1.z) / (H.z - N1.z); cy = N1.y + (H.y - N1.y) * min(1, max(0, t)) - 0.008; d = (R3 @ g.normal).normalized(); w = g.calc_area(); r = (c.x ** 2 + (c.y - cy) ** 2) ** 0.5 or 1; s += w * (d.x * c.x + d.y * (c.y - cy)) / r; a += w
            if a and s / a < -0.2:
                print("INSIDE OUT %s: %d faces from %.2f to %.2f m, %.2f" % (f, len(p), min(zs), max(zs), s / a), flush=True)
                if A.get("fix") == "1": bmesh.ops.reverse_faces(bm, faces=p); dirty = True
        if A.get("sink"):      # (--sink 0.006: where his neck goes up inside his hair and his head, that far inside them)
            dep = float(A["sink"]); low = find(key(min(bm.verts, key=lambda v: (W @ v.co).z))); nv = [v for v in bm.verts if find(key(v)) == low]; ns = set(nv); vs = list(bm.verts); ix = {v: i for i, v in enumerate(vs)}
            T = BVHTree.FromPolygons([W @ v.co for v in vs], [tuple(ix[v] for v in g.verts) for g in bm.faces if g.verts[0] not in ns]); I = W.inverted(); D = {}
            for v in nv:
                c = W @ v.co; t = (c.z - N1.z) / (H.z - N1.z); cy = N1.y + (H.y - N1.y) * min(1, max(0, t)) - 0.008; o = Vector((0, cy, c.z)); d = Vector((c.x, c.y - cy, 0)); r = d.length
                if c.y < 0.005 or c.z < H.z - 0.03 or r < 1e-4: continue
                d /= r; best = None
                for dz in (-0.006, 0, 0.006, 0.012):
                    q = T.ray_cast(o + Vector((0, 0, dz)) + d * 0.16, -d, 0.15)
                    if q[3] is not None and 0.16 - q[3] > 0.03: best = min(best or 9, 0.16 - q[3])
                if best is not None and r > best - dep: D[v] = (o, d, r, best - dep)
            near = lambda v: [e.other_vert(v) for e in v.link_edges]; M = {v: q[2] - q[3] for v, q in D.items()}
            for _ in range(4): M = {v: max(m, sum(M.get(x, 0) for x in near(v)) / max(1, len(v.link_edges))) for v, m in M.items()}
            for v, m in M.items(): o, d, r, _ = D[v]; v.co = I @ (o + d * max(0.02, r - m))
            if M: dirty = True; A["fix"] = "1"; print("SUNK %s: %d points, up to %.1f mm" % (f, len(M), 1000 * max(M.values())), flush=True)
        if A.get("fix") == "1" and "dirty" in globals() and dirty:
            dirty = False; bm.normal_update(); bm.to_mesh(ob.data); arm.name = arm.data.name = "root"; ob.name = f[:-4]
            try: bpy.context.view_layer.objects.active = ob; ob.data.customdata_custom_splitnormals_clear()
            except Exception: 
                with bpy.context.temp_override(object=ob, mesh=ob.data): bpy.ops.mesh.customdata_custom_splitnormals_clear()
            bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
            bpy.ops.export_scene.fbx(filepath=CH + n + "/" + f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False); print("TURNED", f, flush=True)
        bm.free()
print("SKIN OUT done", flush=True)
