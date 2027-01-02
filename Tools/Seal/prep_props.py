# Meshy props (.glb, taken apart by glb_extract.py) into game meshes: real size, pivot at the bottom middle, front to -Y.
#   blender -b --factory-startup --python Tools/Seal/prep_props.py -- [name ...]      (all of assets.json's props, or these)
# Writes Saved/Blender/Seal/<name>.fbx and sizes.json. A model over its triangle budget is cut (Nanite takes the rest).
import bpy, sys, os, json, math
import numpy as np
from mathutils import Vector, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SPEC = json.load(open(ROOT + "/Tools/Seal/assets.json"))["props"]
want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
GLB = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/"; OUT = ROOT + "/Saved/Blender/Seal/"; os.makedirs(OUT, exist_ok=True)
sizes = {}
for name, s in SPEC.items():
    src = GLB.replace("SealAfghan", s.get("art", "SealAfghan")) + s.get("src", name) + ".glb"
    if (want and name not in want) or not os.path.exists(src): continue
    if not want and os.path.exists(OUT + name + ".fbx") and os.path.getmtime(OUT + name + ".fbx") > os.path.getmtime(src): continue
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=src)
    ob = [o for o in bpy.data.objects if o.type == "MESH"][0]
    for o in bpy.data.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    ob.data.transform(Matrix.Rotation(math.radians(s.get("yaw", 0)), 4, "Z"))
    if s.get("pitch"): ob.data.transform(Matrix.Rotation(math.radians(s["pitch"]), 4, "X"))
    if s.get("shave"):      # (the slab of ground a model was made standing on: cut off, with the crumbs that leaves)
        import bmesh
        bm = bmesh.new(); bm.from_mesh(ob.data); z = [v.co.z for v in bm.verts]; cut = min(z) + (max(z) - min(z)) * s["shave"]
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, cut), plane_no=(0, 0, 1), clear_inner=True)
        seen, crumbs = set(), []
        for v in bm.verts:
            if v in seen: continue
            todo, isle = [v], []; seen.add(v)
            while todo:
                c = todo.pop(); isle.append(c)
                for e in c.link_edges:
                    o = e.other_vert(c)
                    if o not in seen: seen.add(o); todo.append(o)
            if max(c.co.z for c in isle) - cut < (max(z) - min(z)) * 0.06: crumbs += isle
        bmesh.ops.delete(bm, geom=crumbs, context="VERTS"); bm.to_mesh(ob.data); bm.free()
    co = np.empty(len(ob.data.vertices) * 3, dtype=np.float32); ob.data.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    mn, mx = co.min(0), co.max(0); ext = mx - mn
    ax = {"x": 0, "y": 1, "z": 2}
    k = float(s["cm"]) / 100.0 / float(ext.max() if s.get("axis") == "max" else ext[ax[s.get("axis", "z")]])
    zoff = mn[2] if s.get("pivot", "bottom") == "bottom" else (mn[2] + mx[2]) / 2
    zoff += s.get("sink", 0) / 100.0 / k      # (cm of it under the ground)
    ob.data.transform(Matrix.Scale(k, 4) @ Matrix.Translation(Vector((-float(mn[0] + mx[0]) / 2, -float(mn[1] + mx[1]) / 2, -float(zoff)))))
    t = len(ob.data.polygons); cap = s.get("tris", 200000)
    if t > cap:
        m = ob.modifiers.new("cut", "DECIMATE"); m.ratio = cap / t; bpy.ops.object.modifier_apply(modifier="cut")
    ob.data.shade_smooth(); ob.name = "SM_Seal_" + name
    ob.data.materials.clear(); ob.data.materials.append(bpy.data.materials.new("M"))
    bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0,
                             mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    sizes[name] = [round(float(v) * k * 100, 1) for v in ext]
    print("PROP", name, "tris", t, "size cm", sizes[name], flush=True)
