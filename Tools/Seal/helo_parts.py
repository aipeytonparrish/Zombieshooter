# The helicopter, taken apart: body, main rotor (hub from the scan, blades built here), tail rotor. Metres in, FBX out, all in the
# body's own space: nose +X, origin on the ground under the main rotor's shaft (import turns nothing; the game reads these points).
#   blender -b --factory-startup --python Tools/Seal/helo_parts.py [-- look]
import bpy, sys, os, math, json
import numpy as np
from mathutils import Vector as V, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"
LEN = 20.5 / 1.8993      # (nose of the probe to the tail: the scan is 1.9 long)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/helo_01.glb")
ob = [o for o in bpy.data.objects if o.type == "MESH"][0]
ob.data.transform(Matrix.Rotation(math.pi, 4, "Z") @ Matrix.Scale(LEN, 4) @ ob.matrix_world); ob.parent = None; ob.matrix_world = Matrix.Identity(4)
me = ob.data; n = len(me.vertices); co = np.empty(n * 3, np.float32); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
# connected pieces by welded place: the scan's parts are often loose shells
import bmesh
floor = float(co[:, 2].min()); HUB = V((1.96, 0.0, floor + 4.60)); TAIL = V((-8.32, -0.32, floor + 4.16))
me.transform(Matrix.Translation(V((-HUB.x, 0, -floor)))); co -= np.array([HUB.x, 0, floor], np.float32); TAIL -= V((HUB.x, 0, floor)); HUB = V((0, 0, 4.60))
polys = len(me.polygons); vi = np.empty(polys * 3, np.int32); me.polygons.foreach_get("vertices", vi) if all(len(p.vertices) == 3 for p in me.polygons) else sys.exit("not triangles")
c = co[vi.reshape(-1, 3)].mean(1)
main = (c[:, 2] > 3.93) & (np.hypot(c[:, 0], c[:, 1]) < 1.0) & (c[:, 0] < 0.85)
r = np.hypot(c[:, 0] - TAIL.x, c[:, 2] - TAIL.z)
tailr = (r < 2.4) & (c[:, 2] > 2.6) & (c[:, 1] < np.where((r > 0.55) & ((c[:, 2] > 4.42) | (c[:, 0] < -9.02 - 1.96)), -0.05, -0.25))
tailr |= (r < 2.6) & (c[:, 2] > TAIL.z + 0.12) & (c[:, 0] < TAIL.x - 0.45)
print("HELO tris", polys, "main", int(main.sum()), "tail", int(tailr.sum()))
base = os.path.exists(ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/helo_01.png")
def part(name, keep, cap):
    o = ob.copy(); o.data = me.copy(); bpy.context.scene.collection.objects.link(o); o.name = name
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not keep[f.index]], context="FACES"); bm.to_mesh(o.data); bm.free()
    n = len(o.data.polygons)
    if n > cap:
        bpy.context.view_layer.objects.active = o; m = o.modifiers.new("cut", "DECIMATE"); m.ratio = cap / n; bpy.ops.object.modifier_apply(modifier="cut")
    o.data.shade_smooth(); o.data.materials.clear(); o.data.materials.append(bpy.data.materials.new("Scan")); return o
def blade(L, root, chord, thick, twist, tip=0.0, sweep=0.0, droop=0.0, n=14):
    """A rotor blade along +X from the hub: an aerofoil that twists, with a swept tip; flat ends."""
    prof = [(-0.5, 0), (-0.36, .42), (-0.15, .5), (0.15, .36), (0.5, .03), (0.15, -.3), (-0.15, -.36), (-0.36, -.3)]
    v, f = [], []
    for i in range(n + 1):
        t = i / n; x = root + (L - root) * t; ch = chord * (0.45 + 0.55 * min(1, max(0, (t - 0.02) / 0.10))) ; tk = thick * (1.6 if t < 0.08 else 1.0); y0 = 0.0
        if t > 0.93: y0 = -sweep * (t - 0.93) / 0.07; ch *= 1 - tip * (t - 0.93) / 0.07
        a = math.radians(twist * (0.6 - t)); z0 = -droop * t * t
        for px, pz in prof: v.append((x, y0 + (px * ch) * math.cos(a) - pz * tk * math.sin(a), z0 + (px * ch) * -math.sin(a) + pz * tk * math.cos(a)))
    k = len(prof)
    for i in range(n):
        for j in range(k): f.append((i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j))
    f.append(tuple(range(k))); f.append(tuple(n * k + j for j in reversed(range(k)))); return v, f
def blades(name, count, args, mat, extra=None):
    V_, F_ = [], []; v, f = blade(*args[0], **args[1])
    for b in range(count):
        a = 2 * math.pi * b / count + (extra or 0); ca, sa = math.cos(a), math.sin(a); o = len(V_)
        V_ += [(x * ca - y * sa, x * sa + y * ca, z) for x, y, z in v]; F_ += [tuple(q + o for q in p) for p in f]
    m = bpy.data.meshes.new(name); m.from_pydata(V_, [], F_); m.update(); uv = m.uv_layers.new(name="UVMap")
    for l in m.loops: x, y, z = m.vertices[l.vertex_index].co; uv.data[l.index].uv = (math.hypot(x, y) * 0.25, 0.5 + z)
    m.materials.append(bpy.data.materials.new(mat)); o = bpy.data.objects.new(name, m); bpy.context.scene.collection.objects.link(o)
    bm = bmesh.new(); bm.from_mesh(m); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(m); bm.free()
    for p in m.polygons: p.use_smooth = len(p.vertices) == 4
    return o
def disc(name, r0, r1):
    n = 96; v = []; f = []
    for i in range(n + 1):
        a = 2 * math.pi * i / n; v += [(r0 * math.cos(a), r0 * math.sin(a), 0), (r1 * math.cos(a), r1 * math.sin(a), 0)]
    f = [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(n)]; m = bpy.data.meshes.new(name); m.from_pydata(v, [], f); m.update(); uv = m.uv_layers.new(name="UVMap")
    for l in m.loops: i = l.vertex_index; uv.data[l.index].uv = ((i // 2) / n, i % 2)
    m.materials.append(bpy.data.materials.new("Disc")); o = bpy.data.objects.new(name, m); bpy.context.scene.collection.objects.link(o); return o
def join(name, obs):
    for o in bpy.data.objects: o.select_set(o in obs)
    bpy.context.view_layer.objects.active = obs[0]; bpy.ops.object.join(); obs[0].name = name; return obs[0]
def out(o):
    for x in bpy.data.objects: x.select_set(x == o)
    bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=OUT + o.name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    print("HELO part", o.name, len(o.data.polygons), [round(x, 2) for x in o.dimensions])
body = part("helo_body", ~(main | tailr), 420000); hub = part("helo_hub", main, 60000); hub.data.transform(Matrix.Translation(-HUB))
mb = blades("mb", 4, ((8.18, 0.55, 0.53, 0.062, 12), dict(tip=0.35, sweep=0.22, droop=0.16)), "Blade", math.radians(20)); rotor = join("helo_rotor", [hub, mb])
tb = blades("tb", 4, ((1.68, 0.10, 0.25, 0.04, 10), dict(n=8)), "Blade")
bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=0.13, depth=0.22); cy = bpy.context.object; cy.data.materials.append(bpy.data.materials.new("Blade")); tail = join("helo_tailrotor", [tb, cy])
tail.data.transform(Matrix.Rotation(math.pi / 2, 4, "X"))
d1 = disc("helo_disc", 1.2, 8.15); ob.hide_render = True
for o in (body, rotor, tail, d1): out(o)
json.dump({"hub": [0, 0, 460], "tail": [round(TAIL.x * 100), round(-TAIL.y * 100), round(TAIL.z * 100)]}, open(OUT + "helo_points.json", "w")); print("HELO points", open(OUT + "helo_points.json").read())
rotor.location = HUB; tail.location = TAIL; d1.hide_render = True
s = bpy.context.scene; s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "SINGLE"; s.render.resolution_x = 900; s.render.resolution_y = 560
cam = bpy.data.cameras.new("c"); cam.type = "ORTHO"; co_ = bpy.data.objects.new("c", cam); s.collection.objects.link(co_); s.camera = co_
for i, (d, at, sz) in enumerate((((0.8, -0.8, 0.4), (-1, 0, 2.5), 21), ((0, -1, 0.05), TAIL, 5), ((-1, -0.4, 0.2), TAIL, 5), ((0.6, -1, 0.3), HUB, 5))):
    d = V(d).normalized(); cam.ortho_scale = sz; co_.location = V(at) + d * 30; co_.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler(); s.render.filepath = ROOT + "/Saved/AB/seal/hp_%d.png" % i; bpy.ops.render.render(write_still=True)
