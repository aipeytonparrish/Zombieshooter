"""The raid's sidearm is one scan: cut into its slide (which cycles and locks back) and its frame, each closed over the cut.
blender -b --factory-startup --python Tools/Seal/pistol_cut.py -- <project root>   ->  Saved/Blender/Seal/pistol_{Slide,Frame}.fbx"""
import bpy
import bmesh
import sys

ROOT = sys.argv[sys.argv.index("--") + 1]
CUTS = {"SFPistol": 0.0262, "SFP27": 0.0398, "SFP45": 0.0432, "SFP1911": 0.0397}      # (the slide's lower edge over the frame, metres)
for gun, CUT, part, inner in [(g, c, p, i) for g, c in CUTS.items() for p, i in (("Slide", True), ("Frame", False))]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/SM_ZS_%s.fbx" % (gun, gun))
    o = [x for x in bpy.data.objects if x.type == "MESH"][0]
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    b = bmesh.new(); b.from_mesh(o.data)
    r = bmesh.ops.bisect_plane(b, geom=b.verts[:] + b.edges[:] + b.faces[:], plane_co=(0, 0, CUT), plane_no=(0, 0, 1), clear_inner=inner, clear_outer=not inner)
    edges = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
    bmesh.ops.holes_fill(b, edges=edges, sides=0)
    b.to_mesh(o.data); b.free(); o.name = gun + "_" + part
    n = [v.co for v in o.data.vertices]
    print("PISTOL", part, len(o.data.polygons), [round(min(c[i] for c in n) * 100, 1) for i in range(3)], [round(max(c[i] for c in n) * 100, 1) for i in range(3)])
    bpy.ops.export_scene.fbx(filepath=ROOT + "/Saved/Blender/Seal/pistol_%s%s.fbx" % ("" if gun == "SFPistol" else gun + "_", part), use_selection=True, object_types={"MESH"}, mesh_smooth_type="FACE", apply_unit_scale=True, use_tspace=True)
