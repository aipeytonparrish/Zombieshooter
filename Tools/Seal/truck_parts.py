# The pickup with the heavy gun, taken apart so that it can drive: its body, one wheel (about its own middle) and the gun (about its pin).
# Nose +X, on the ground, metres. Prints the places the game needs (AZSSealTruck).
#   blender -b --factory-startup --python Tools/Seal/truck_parts.py [-- look]
import bpy, bmesh, sys, os, math
import numpy as np
from mathutils import Vector as V, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=OUT + "truck_pickup.fbx")
ob = [o for o in bpy.data.objects if o.type == "MESH"][0]; ob.data.transform(Matrix.Rotation(math.pi, 4, "Z") @ ob.matrix_world); ob.parent = None; ob.matrix_world = Matrix.Identity(4)
me = ob.data; co = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
c = np.array([co[list(p.vertices)].mean(0) for p in me.polygons])
# the wheels' middles: the tyres are all that is near the ground
low = co[co[:, 2] < 0.12]; ax = [float((low[s, 0].min() + low[s, 0].max()) / 2) for s in (low[:, 0] > 0, low[:, 0] < 0)]; zs, R = [], []
for x in ax:
    q = co[(np.abs(co[:, 0] - x) < 0.42) & (np.abs(co[:, 1]) > 0.62) & (co[:, 2] < 0.74)]; r = max(float(np.abs(q[q[:, 2] < 0.3, 0] - x).max()), 0.3); z = float(np.median(co[(np.hypot(co[:, 0] - x, co[:, 2] - 0.35) < 0.08) & (np.abs(co[:, 1]) > 0.7), 2])); zs.append(z); R.append(z - float(co[:, 2].min()))
tyre = co[co[:, 2] < 0.1]; inner = float(np.abs(tyre[np.abs(tyre[:, 1]) > 0.4, 1]).min()); zs, R = [zs[0]] * 2, [R[0]] * 2; print("TRUCK tyre from y", inner)
print("TRUCK axles x", ax, "z", zs, "r", R)
wheel = np.zeros((4, len(c)), bool)
for k, (x, z, r) in enumerate(zip(ax, zs, R)):
    for s, side in enumerate((-1, 1)): wheel[k * 2 + s] = (np.hypot(c[:, 0] - x, c[:, 2] - z) < r * 1.045) & (c[:, 1] * side > inner - 0.012)
top = float(co[:, 2].max()); gun = c[:, 2] > 1.93; pole = co[(co[:, 2] > 1.25) & (co[:, 2] < 1.45) & (np.abs(co[:, 1]) < .12) & (co[:, 0] < -.6) & (co[:, 0] > -1.1)]; pin = V((float(pole[:, 0].mean()), 0.0, 1.95))
print("TRUCK gun pin", pin, "gun faces", int(gun.sum()), "wheel faces", wheel.sum(1))
# the tailgate comes off (men sit along the edge of the bed) and so does the loose frame behind the gun: it gets two upright handles instead
gate = (c[:, 0] < -2.13) & (c[:, 2] > 0.725) & (c[:, 2] < 1.235) & (np.abs(c[:, 1]) < 0.71); plate = gun & (c[:, 0] < pin.x - 0.615)
print("TRUCK gate faces", int(gate.sum()), "plate", int(plate.sum()))
def handles(o):
    bm = bmesh.new(); bm.from_mesh(o.data); uv = bm.loops.layers.uv.active; bm.faces.ensure_lookup_table()
    dark = min((f for f in bm.faces if 0.3 < f.calc_center_median().x < 0.9), key=lambda f: abs(f.calc_center_median().x - 0.5)).loops[0][uv].uv.copy()      # (the barrel's own steel)
    def rod(a, b, r0, seg=14):
        a, b = V(a), V(b); m = Matrix.Translation((a + b) / 2) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4(); n = len(bm.faces); bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r0, radius2=r0, depth=(b - a).length, matrix=m); bm.faces.ensure_lookup_table()
        for f in bm.faces[n:]:
            f.smooth = len(f.verts) == 4
            for l in f.loops: l[uv].uv = dark
    for s in (-1, 1):
        y = 0.085 * s; rod((-0.60, y, 0.215), (-0.60, y, 0.365), 0.0165); rod((-0.60, y, 0.222), (-0.60, y, 0.23), 0.024); rod((-0.60, y, 0.35), (-0.60, y, 0.358), 0.024)
        for z in (0.222, 0.358): rod((-0.60, y, z), (-0.47, 0.045 * s, z), 0.008, 8)
    bm.to_mesh(o.data); bm.free()
def sill(o):
    # a tread plate over the cut edge of the bed and a post up each side of the opening
    bm = bmesh.new(); bm.from_mesh(o.data); uv = bm.loops.layers.uv.active; bm.faces.ensure_lookup_table()
    fl = min((f for f in bm.faces if f.normal.z > 0.9 and abs(f.calc_center_median().z - 0.73) < 0.05), key=lambda f: (f.calc_center_median() - V((-1.8, 0.1, 0.73))).length); tone = fl.loops[0][uv].uv.copy()
    for a, b in (((-2.29, -0.715, 0.70), (-1.86, 0.715, 0.742)), ((-2.29, 0.685, 0.62), (-2.12, 0.735, 1.235)), ((-2.29, -0.735, 0.62), (-2.12, -0.685, 1.235))):
        a, b = V(a), V(b); n = len(bm.faces); bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation((a + b) / 2) @ Matrix.Diagonal((*(b - a), 1))); bm.faces.ensure_lookup_table()
        for f in bm.faces[n:]:
            f.smooth = False
            for l in f.loops: l[uv].uv = tone
    # (no maker's badge on the bonnet or the back: the paint beside it)
    for x0, x1, z0, z1 in ((1.95, 2.4, 0.84, 1.02), (-2.45, -2.2, 0.75, 1.1)):
        bm.faces.ensure_lookup_table(); near = [f for f in bm.faces if x0 < f.calc_center_median().x < x1 and z0 < f.calc_center_median().z < z1 and abs(f.calc_center_median().y) < 0.2]; clean = [f for f in near if abs(f.calc_center_median().y) > 0.1]
        if not clean: continue
        for f in near:
            m = f.calc_center_median()
            if abs(m.y) < 0.065 and (x0 < 0 or f.normal.z > 0.25): p = min(clean, key=lambda g: abs(g.calc_center_median().x - m.x) + abs(g.calc_center_median().z - m.z)).loops[0][uv].uv.copy(); [setattr(l[uv], "uv", p) for l in f.loops]
    bm.to_mesh(o.data); bm.free()
def part(name, keep, at, cap):
    o = ob.copy(); o.data = me.copy(); bpy.context.scene.collection.objects.link(o); o.name = name; bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not keep[f.index]], context="FACES")
    # (crumbs the cut left hanging)
    seen = set(); crumbs = []
    for f in bm.faces:
        if f in seen: continue
        st = [f]; isl = []; seen.add(f)
        while st:
            g = st.pop(); isl.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h not in seen: seen.add(h); st.append(h)
        if len(isl) < 12: crumbs += isl
    bmesh.ops.delete(bm, geom=crumbs, context="FACES"); bm.to_mesh(o.data); bm.free(); o.data.transform(Matrix.Translation(-V(at))); n = len(o.data.polygons)
    if n > cap: bpy.context.view_layer.objects.active = o; m = o.modifiers.new("cut", "DECIMATE"); m.ratio = cap / n; bpy.ops.object.modifier_apply(modifier="cut")
    o.data.materials.clear(); o.data.materials.append(bpy.data.materials.new("Scan")); return o
yw = 0.72; best = 1; own = wheel[best] & ~((np.hypot(c[:, 0] - ax[0], c[:, 2] - zs[0]) < 0.225) & (c[:, 1] < yw - 0.03)) & ~((c[:, 0] < ax[0] - 0.24) & (np.abs(c[:, 2] - zs[0]) < 0.11) & (c[:, 1] < yw - 0.085))      # (the front left one is whole; every wheel is a copy of it, turned round for the other side)
parts = [part("tech_body", ~(wheel.any(0) | gun | gate), (0, 0, 0), 160000), part("tech_wheel", own, (ax[0], yw, zs[0]), 22000), part("tech_gun", gun & ~plate, pin, 40000)]
handles(parts[2]); sill(parts[0])
for o in parts:
    for x in bpy.data.objects: x.select_set(x == o)
    bpy.context.view_layer.objects.active = o; b = [o.matrix_world @ V(k) for k in o.bound_box]; print("TRUCK", o.name, len(o.data.polygons), "x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f" % tuple(f(p[i] for p in b) for i in range(3) for f in (min, max)))
    bpy.ops.export_scene.fbx(filepath=OUT + o.name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
if "look" in sys.argv:
    s = bpy.context.scene; s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.show_cavity = True; s.render.resolution_x = s.render.resolution_y = 700
    cam = bpy.data.cameras.new("c"); cam.type = "ORTHO"; k = bpy.data.objects.new("c", cam); s.collection.objects.link(k); s.camera = k; ob.hide_render = True
    for i, (o, d, sz, at) in enumerate(((parts[0], (1, 1.3, .5), 5.2, (0, 0, 1)), (parts[0], (1, 1.3, -.7), 5.2, (0, 0, 1)), (parts[1], (.3, 1, .2), .9, (0, 0, 0)), (parts[1], (.4, -1, .2), .9, (0, 0, 0)), (parts[2], (.4, 1, .3), 2, (0, 0, .2)), (parts[0], (0, 0, 1), 5.2, (0, 0, 1)))):
        for p in parts: p.hide_render = p != o
        d = V(d).normalized(); cam.ortho_scale = sz; k.location = V(at) + d * 30; k.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler(); s.render.filepath = sys.argv[-1] + "/tp_%d.png" % i; bpy.ops.render.render(write_still=True)
