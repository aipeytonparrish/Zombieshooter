# The heads worn under a face covering (_HeadGait, _HeadGaitCap, _HeadGaitLow): where the scan runs into the neck that neck_make.py gave him the two lay
# in the same place and showed in teeth, and a long beard laid flat left a fringe below the jaw. Here the scan dips under the neck in one clean line, and
# what hung below the jaw is taken in under it.
#   blender -b --factory-startup --python Tools/Seal/neck_seam.py [-- --men BK --src folder]      then import_kit.sh with those names (safe to run again)
import bpy, sys, os, bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
JAW = {"D": (1.640, 1.618), "I": (1.640, 1.588)}      # (the line of the jaw, behind at y 0.02 and in front at y -0.11: what hangs lower goes in under it)
for X in A.get("men", "ABCDEFGHIJKLMNOP"):
    n = "SK_ZS_Op" + X
    for part in ("HeadGait", "HeadGaitCap", "HeadGaitLow"):
        bpy.ops.wm.read_factory_settings(use_empty=True); f = "%s_%s.fbx" % (n, part); bpy.ops.import_scene.fbx(filepath=(A["src"] + "/" if "src" in A else CH + n + "/") + f); bpy.context.view_layer.update()
        arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); H, N1 = (arm.matrix_world @ arm.data.bones[b].head_local for b in ("head", "neck_01"))
        back = lambda z: float(np.interp(z, [N1.z, H.z, H.z + 0.06], [N1.y - 0.008, H.y - 0.008, H.y - 0.008]))      # (the line up the middle of the neck)
        bm = bmesh.new(); bm.from_mesh(ob.data); W = ob.matrix_world; I = W.inverted(); par = {}
        def find(p):
            while par.setdefault(p, p) != p: par[p] = par[par[p]]; p = par[p]
            return p
        key = lambda v: tuple(round(c, 5) for c in v.co)
        for g in bm.faces:
            k = [key(v) for v in g.verts]; par[find(k[0])] = find(k[1]); par[find(k[1])] = find(k[2])
        low = min(bm.verts, key=lambda v: (W @ v.co).z); root_ = find(key(low)); neck = [g for g in bm.faces if find(key(g.verts[0])) == root_]; mine = {v for g in neck for v in g.verts}
        if len(neck) > 9000 or len(neck) < 1500: print("SEAM", f, "has no neck of its own:", len(neck)); continue
        V = list(mine); ix = {v: i for i, v in enumerate(V)}; T = BVHTree.FromPolygons([W @ v.co for v in V], [tuple(ix[v] for v in g.verts) for g in neck]); top = max((W @ v.co).z for v in V); cut = tuck = 0
        for v in bm.verts:
            if v in mine or not v.link_faces: continue
            p = W @ v.co; under = X in JAW and p.z < np.interp(p.y, [-0.11, 0.02], [JAW[X][1], JAW[X][0]]) and p.y < 0.03
            if p.z > top + 0.01 and not under: continue
            z = min(p.z, top - 0.004); o = Vector((H.x, back(z), z)); d = Vector((p.x - o.x, p.y - back(p.z), 0)); r = d.length
            if r < 1e-4: continue
            hit = None
            while hit is None and z > N1.z: hit = T.ray_cast(Vector((H.x, back(z), z)), d / r, 0.16)[3]; z -= 0.004
            if hit is None: continue
            if under and r > hit - 0.003: to = hit - 0.003; line = np.interp(p.y, [-0.11, 0.02], [JAW[X][1], JAW[X][0]]); p.z = max(p.z, line - 0.022); tuck += 1
            elif r < hit + 0.0010 and p.z <= top: to = min(r, hit - 0.0035); cut += 1
            else: continue
            d = d / r; v.co = I @ Vector((H.x + d.x * to, back(p.z) + d.y * to, p.z))
        bm.to_mesh(ob.data); bm.free()
        for o in list(bpy.data.objects) + list(bpy.data.armatures):
            if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
        arm.name = arm.data.name = "root"; bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=CH + n + "/" + f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        print("SEAM", f, "neck of %d faces; %d points dipped under it, %d taken in under the jaw" % (len(neck), cut, tuck), flush=True)
