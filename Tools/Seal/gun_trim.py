"""What has to come off the new scans before the game can use them: the machine gun's raised carry handle and sights (they stand
in the line of sight), the laser's loose cable, and the glass of the small red dot (looked through, so its tube is opened).
Works on Saved/Blender/Meshy/SM_ZS_<name>/SM_ZS_<name>.fbx in place, keeping the first one as _whole.fbx (run again: from that).
  blender -b --factory-startup --python Tools/Seal/gun_trim.py"""
import bpy, bmesh, math, os, shutil
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
CUT = {   # weapon space, cm: x0, x1, y0, y1, z0, z1
    "SFMK48": [(4.6, 17.5, -9, 9, 8.45, 20), (27.8, 32.4, -9, 9, 7.6, 20), (-22.5, -16.0, -9, 9, 9.55, 20)],
    "SFLaser": [(-9, -0.8, -9, 9, -4, -0.95), (-9, -4.3, -9, 9, -4, 4)],
    "SFMicro": []}
for name, boxes in CUT.items():
    f = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/SM_ZS_%s" % (name, name)
    if not os.path.exists(f + "_whole.fbx"): shutil.copyfile(f + ".fbx", f + "_whole.fbx")
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f + "_whole.fbx")
    o = [x for x in bpy.data.objects if x.type == "MESH"][0]; bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    b = bmesh.new(); b.from_mesh(o.data); uv = b.loops.layers.uv.active; n0 = len(b.faces)
    for x0, x1, y0, y1, z0, z1 in boxes:
        for co, no in (((0, -x0 / 100, 0), (0, 1, 0)), ((0, -x1 / 100, 0), (0, 1, 0)), ((0, 0, z0 / 100), (0, 0, 1)), ((0, 0, z1 / 100), (0, 0, 1))):
            near = [fc for fc in b.faces if any(x0 - 1 <= -v.co.y * 100 <= x1 + 1 and z0 - 1 <= v.co.z * 100 <= z1 + 1 for v in fc.verts)]
            if near: bmesh.ops.bisect_plane(b, geom=list({v for fc in near for v in fc.verts} | {e for fc in near for e in fc.edges}) + near, dist=1e-6, plane_co=co, plane_no=no)
        dead = [fc for fc in b.faces if (lambda c: x0 <= -c.y * 100 <= x1 and y0 <= -c.x * 100 <= y1 and z0 <= c.z * 100 <= z1)(fc.calc_center_median())]
        was = {e for e in b.edges if e.is_boundary}; bmesh.ops.delete(b, geom=dead, context="FACES")
        r = bmesh.ops.holes_fill(b, edges=[e for e in b.edges if e.is_boundary and e not in was], sides=0)
        for fc in r["faces"]:      # (the scar takes the colour beside it)
            near = next((l.link_loop_radial_next for l in fc.loops if l.link_loop_radial_next.face is not fc), None)
            for l in fc.loops: l[uv].uv = near[uv].uv if near else (0, 0)
    if name == "SFMicro":
        P = np.array([(-v.co.y * 100, -v.co.x * 100, v.co.z * 100) for v in b.verts]); e = P[(P[:, 0] > P[:, 0].max() - 0.25) & (P[:, 2] > 0)]
        cy, cz = (e[:, 1].min() + e[:, 1].max()) / 2, (e[:, 2].min() + e[:, 2].max()) / 2; R = 0.96; x0, x1 = P[P[:, 2] > 0.6][:, 0].min(), P[:, 0].max()
        print("CUT tube", round(cy, 2), round(cz, 2), "x", round(x0, 2), round(x1, 2), "outer", round((e[:, 2].max() - e[:, 2].min()) / 2, 2))
        bmesh.ops.delete(b, geom=[v for v in b.verts if math.hypot(-v.co.x * 100 - cy, v.co.z * 100 - cz) < R], context="VERTS")
        dark = min((fc for fc in b.faces), key=lambda fc: abs(fc.calc_center_median().z * 100 + 3) + abs(fc.calc_center_median().y * 100)); duv = dark.loops[0][uv].uv.copy(); N = 40; rg = []
        for x in (x0 + 0.12, x1 - 0.12): rg.append([b.verts.new((-(cy + (R + 0.05) * math.cos(2 * math.pi * i / N)) / 100, -x / 100, (cz + (R + 0.05) * math.sin(2 * math.pi * i / N)) / 100)) for i in range(N)])
        for i in range(N):
            j = (i + 1) % N; fc = b.faces.new((rg[0][i], rg[0][j], rg[1][j], rg[1][i])); fc.smooth = True
            for l in fc.loops: l[uv].uv = duv
            fc.normal_update(); c = fc.calc_center_median()
            if fc.normal.x * (c.x + cy / 100) + fc.normal.z * (c.z - cz / 100) > 0: fc.normal_flip()
    print("CUT", name, n0, "->", len(b.faces)); b.to_mesh(o.data); b.free()
    bpy.ops.export_scene.fbx(filepath=f + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
