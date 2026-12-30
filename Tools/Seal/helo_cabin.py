# The inside of the helicopter: quilted lining, a floor with tie-down rings, bulkheads, pipes and straps overhead, the pilots' panel and
# console. The scan's own cabin is an empty shell. Metres in the body's own space (nose +X, ground 0); colours are painted on the corners
# (alpha = how much sky reaches it), three slots: Cloth, Paint, Glow.
#   blender -b --factory-startup --python Tools/Seal/helo_cabin.py [-- look]
import bpy, bmesh, sys, os, math, random
import numpy as np
from mathutils import Vector as V, Matrix, noise
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"
bpy.ops.wm.read_factory_settings(use_empty=True); random.seed(7)
F = 1.022; X0, X1 = -1.27, 2.70      # the floor; the rear bulkhead, the front one
QUILT = (0.088, 0.090, 0.072); FLOOR = (0.050, 0.053, 0.052); PAINT = (0.085, 0.095, 0.082); DARK = (0.022, 0.023, 0.024); STRAP = (0.20, 0.165, 0.10); STEEL = (0.13, 0.13, 0.125); RED = (0.20, 0.016, 0.013); PIPE = (0.13, 0.13, 0.12)
verts, faces, cols, mats = [], [], [], []
def add(v, f, c, m, ao=1.0):
    o = len(verts); verts.extend(tuple(p) for p in v); faces.extend(tuple(i + o for i in q) for q in f)
    c = [c] * len(v) if not isinstance(c, list) else c; a = [ao] * len(v) if not isinstance(ao, list) else ao
    cols.extend((*k, b) for k, b in zip(c, a)); mats.extend([m] * len(f))
def box(lo, hi, c, m=1, ao=1.0, bev=0.006, rot=None):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); s = [h - l for l, h in zip(lo, hi)]; at = V([(l + h) / 2 for l, h in zip(lo, hi)])
    bmesh.ops.transform(bm, matrix=Matrix.Diagonal((*s, 1)), verts=bm.verts)
    if bev: bmesh.ops.bevel(bm, geom=bm.edges[:], offset=min(bev, min(s) * 0.4), segments=2, affect="EDGES")
    if rot: bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
    bm.verts.ensure_lookup_table(); add([v.co + at for v in bm.verts], [[v.index for v in f.verts] for f in bm.faces], c, m, ao); bm.free()
def tube(pts, r, c, m=1, n=8, ao=1.0, flat=1.0):
    v, f = [], []
    pts = [V(p) for p in pts]
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); a = d.cross(V((0, 0, 1)) if abs(d.z) < 0.9 else V((1, 0, 0))).normalized(); b = d.cross(a)
        v += [p + a * math.cos(2 * math.pi * k / n) * r + b * math.sin(2 * math.pi * k / n) * r * flat for k in range(n)]
    for i in range(len(pts) - 1):
        for k in range(n): f.append((i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k))
    f += [tuple(reversed(range(n))), tuple((len(pts) - 1) * n + k for k in range(n))]; add(v, f, c, m, ao)
def quilt(o, u, w, face, step=0.012, cell=0.115, puff=0.013, edge=0.02, c=QUILT):
    """A padded panel: corner o, sides u and w, its face towards 'face'. Diamond stitching, a bound edge, a snap at each corner."""
    o, u, w, face = V(o), V(u), V(w), V(face); nu, nw = max(2, int(u.length / step)), max(2, int(w.length / step)); v, f, k, a = [], [], [], []
    for j in range(nw + 1):
        for i in range(nu + 1):
            s, t = i / nu * u.length, j / nw * w.length; p, q = (s + t) / cell / 1.414, (s - t) / cell / 1.414
            h = (abs(math.sin(math.pi * p)) * abs(math.sin(math.pi * q))) ** 0.45
            rim = min(s, t, u.length - s, w.length - t); e = 1.0
            if rim < edge: h, e = 0.55, 0.62
            pos = o + u * (i / nu) + w * (j / nw); wob = noise.noise(pos * 5.0) * 0.010 + noise.noise(pos * 17.0) * 0.003
            v.append(pos + face * (h * puff + wob)); g = (0.72 + 0.34 * h) * e * (0.88 + 0.30 * noise.noise(pos * 2.3)); k.append(tuple(x * g for x in c)); a.append(0.55 + 0.45 * h)
    flip = u.cross(w).dot(face) < 0
    for j in range(nw):
        for i in range(nu):
            q = (j * (nu + 1) + i, j * (nu + 1) + i + 1, (j + 1) * (nu + 1) + i + 1, (j + 1) * (nu + 1) + i); f.append(tuple(reversed(q)) if flip else q)
    add(v, f, k, 0, a)
# ---- overhead: three rows of panels along the cabin, the outer two leaning down to the door's rail
xs = [X0, -0.40, 0.46, 1.10, 1.86, X1]
for a, b in zip(xs, xs[1:]):
    g = 0.004; L = b - a - 2 * g
    quilt((a + g, -0.52, 2.655), (L, 0, 0), (0, 1.04, 0), (0, 0, -1))
    for s in (-1, 1):
        quilt((a + g, s * 0.515, 2.655), (L, 0, 0), (0, s * 0.54, -0.062), V((0, 0, -1)))
        quilt((a + g, s * 1.045, 2.60), (L, 0, 0), (0, s * 0.18, -0.19), V((0, -s * 0.7, -0.7)))
for x in xs[1:-1]:      # the ribs between them
    for s in (-1, 1): tube([(x, 0, 2.63), (x, s * 0.52, 2.63), (x, s * 1.04, 2.575), (x, s * 1.215, 2.40)], 0.022, PAINT, flat=0.6, ao=0.8)
# ---- the bulkheads
quilt((X0, -1.20, F + 0.03), (0, 2.40, 0), (0, 0, 1.52), (1, 0, 0))
for s in (-1, 1):
    quilt((X0 + 0.02, s * 1.205, F + 0.03), (0.27, 0, 0), (0, 0, 1.55), (0, -s, 0)); quilt((1.17, s * 1.185, F + 0.03), (0.66, 0, 0), (0, 0, 1.55), (0, -s, 0))
    # between cabin and cockpit: a half wall each side, the way through in the middle
    quilt((2.735, s * 0.30, 1.32), (0, s * 0.90, 0), (0, 0, 0.42), (-1, 0, 0)); box((2.74, min(s * 0.29, s * 1.21), 1.28), (2.775, max(s * 0.29, s * 1.21), 1.76), PAINT)
    tube([(2.75, s * 0.29, 1.28), (2.75, s * 0.29, 2.62)], 0.022, PAINT, n=12); tube([(2.75, s * 0.29, 1.76), (2.75, s * 1.21, 1.76)], 0.018, PAINT, n=12)
# ---- the floor: boards with grip paint, seams, tie-down rings in their cups, the worn way to the doors
def floor_c(p):
    w = max(0, 1 - abs(p.x - 0.02) / 0.9) * 0.55 + 0.30 * noise.noise(p * 3.1) + 0.18 * noise.noise(p * 13); d = 0.6 + 0.5 * max(0, w)
    dust = max(0, noise.noise(V((p.x * 2.1, p.y * 2.1, 4)))) * 0.10 + max(0, abs(p.y) - 0.75) * 0.11
    return tuple(c * d * 1.25 + k * dust for c, k in zip(FLOOR, (0.62, 0.50, 0.36)))
for i, (a, b) in enumerate(zip([X0, -0.43, 0.41, 1.25], [-0.43, 0.41, 1.25, 1.96])):
    for c, d in ((-1.215, -0.41), (-0.405, 0.405), (0.41, 1.215)):
        n = 36; v = []; f = []
        for q in range(n + 1):
            for p in range(n + 1): v.append(V((a + 0.004 + (b - a - 0.008) * p / n, c + (d - c) * q / n, F + 0.004)))
        for q in range(n):
            for p in range(n): f.append((q * (n + 1) + p, q * (n + 1) + p + 1, (q + 1) * (n + 1) + p + 1, (q + 1) * (n + 1) + p))
        add(v, f, [floor_c(p) for p in v], 1, 0.9)
for x in (-0.95, -0.2, 0.62, 1.42):
    for y in (-0.82, 0.0, 0.82):
        n = 20; v = [(x, y, F + 0.0055)] + [(x + 0.052 * math.cos(2 * math.pi * k / n), y + 0.052 * math.sin(2 * math.pi * k / n), F + 0.006) for k in range(n)]
        add(v, [(0, k + 1, (k + 1) % n + 1) for k in range(n)], DARK, 1, 0.5)
        tube([(x + 0.034 * math.cos(2 * math.pi * k / 20), y + 0.034 * math.sin(2 * math.pi * k / 20), F + 0.012) for k in range(21)], 0.0055, STEEL)
for s in (-1, 1): box((-0.98, min(s * 1.17, s * 1.235), F - 0.02), (1.12, max(s * 1.17, s * 1.235), F + 0.012), STEEL, bev=0.004)      # the door's sill
# ---- pipes, wires and straps under the roof; a rail to hold on to
for y, r, c in ((-0.60, 0.016, PIPE), (-0.645, 0.011, STEEL), (0.61, 0.018, PIPE), (0.66, 0.010, DARK), (0.685, 0.008, DARK)):
    tube([(X0 + 3.95 * k / 24, y + 0.004 * math.sin(k * 2.1), 2.605 + 0.004 * math.sin(k * 1.3)) for k in range(25)], r, c, n=10)
    for k in range(7): x = X0 + 0.3 + k * 0.6; box((x, y - r - 0.006, 2.60 - r - 0.004), (x + 0.02, y + r + 0.006, 2.63), STEEL, bev=0.002)
for s in (-1, 1):
    tube([(-0.95, s * 1.02, 2.56), (-0.93, s * 1.02, 2.50)] + [(-0.9 + 1.9 * k / 8, s * 1.02, 2.495) for k in range(9)] + [(1.03, s * 1.02, 2.50), (1.05, s * 1.02, 2.56)], 0.013, STEEL, n=12)
    for x in (-0.55, 0.12, 0.78):      # straps to hang on by
        d = random.uniform(-0.03, 0.03); L = random.uniform(0.17, 0.22)
        for q in (-1, 1): tube([(x + q * 0.004, s * 1.02, 2.505), (x + d * 0.5 + q * 0.022, s * 1.02, 2.505 - L * 0.6), (x + d + q * 0.030, s * 1.02, 2.505 - L)], 0.014, STRAP, 0, n=6, flat=0.14)
        tube([(x + d - 0.034, s * 1.02, 2.505 - L), (x + d + 0.034, s * 1.02, 2.505 - L)], 0.012, STRAP, 0)
# ---- on the rear wall: straps, pouches, a first aid bag, an extinguisher
for y in (-0.98, -0.33, 0.33, 0.98): box((X0 + 0.012, y - 0.02, F + 0.05), (X0 + 0.026, y + 0.02, 2.5), STRAP, 0, bev=0.002)
for y, z, w, h, c in ((-0.66, 1.98, 0.30, 0.24, (0.10, 0.095, 0.06)), (0.0, 2.02, 0.34, 0.26, (0.115, 0.10, 0.065)), (0.67, 1.97, 0.28, 0.27, (0.085, 0.09, 0.06))):
    box((X0 + 0.01, y - w / 2, z), (X0 + 0.12, y + w / 2, z + h), c, 0, bev=0.035); box((X0 + 0.02, y - w / 2 - 0.004, z + h * 0.45), (X0 + 0.128, y + w / 2 + 0.004, z + h + 0.006), tuple(k * 1.15 for k in c), 0, bev=0.03)
    for q in (-0.28, 0.28): box((X0 + 0.02, y + w * q - 0.012, z - 0.01), (X0 + 0.134, y + w * q + 0.012, z + h + 0.01), STRAP, 0, bev=0.004)
box((X0 + 0.128, -0.045, 2.055), (X0 + 0.131, 0.045, 2.075), RED, 0, bev=0); box((X0 + 0.128, -0.010, 2.02), (X0 + 0.131, 0.010, 2.11), RED, 0, bev=0)
for s, x in ((1, 1.52), (-1, 1.40)):
    tube([(x, s * 1.11, 1.32), (x, s * 1.11, 1.335), (x, s * 1.11, 1.66), (x, s * 1.11, 1.69)], 0.055, RED, n=20); tube([(x, s * 1.11, 1.69), (x, s * 1.11, 1.745)], 0.018, DARK, n=12); box((x - 0.05, s * 1.11 - 0.012, 1.74), (x + 0.03, s * 1.11 + 0.012, 1.765), DARK)
    for z in (1.42, 1.60): tube([(x + 0.058 * math.cos(2 * math.pi * k / 20), s * 1.11 + 0.058 * math.sin(2 * math.pi * k / 20), z) for k in range(21)], 0.006, STEEL)
# ---- the pilots: a console between them, one over their heads, the panel with its screens
box((3.18, -0.16, 1.24), (3.98, 0.16, 1.66), DARK, bev=0.02); box((3.02, -0.33, 2.52), (3.86, 0.33, 2.66), DARK, bev=0.02)
box((3.94, -1.02, 1.62), (4.06, 1.02, 2.02), DARK, bev=0.03); box((3.84, -1.08, 2.01), (4.12, 1.08, 2.05), DARK, bev=0.02)
for x in range(9):
    for y in range(7):
        px, py = 3.10 + x * 0.082, -0.27 + y * 0.09; c = random.choice((STEEL, PAINT, PAINT, (0.32, 0.31, 0.28)))
        box((px - 0.012, py - 0.010, 2.500), (px + 0.012, py + 0.010, 2.522), c, bev=0.002)
        if random.random() < 0.16: box((px + 0.02, py - 0.012, 2.512), (px + 0.040, py + 0.012, 2.519), random.choice(((0.05, 0.5, 0.12), (0.6, 0.30, 0.03), (0.05, 0.5, 0.12))), 2, bev=0)
for x in range(7):
    for y in range(4): px, py = 3.25 + x * 0.10, -0.11 + y * 0.073; box((px - 0.028, py - 0.022, 1.657), (px + 0.028, py + 0.022, 1.668), random.choice((PAINT, STEEL, (0.05, 0.05, 0.055))), bev=0.003)
def screen(y, w, h, z, kind):
    box((3.925, y - w / 2 - 0.018, z - 0.018), (3.945, y + w / 2 + 0.018, z + h + 0.018), (0.045, 0.045, 0.045), bev=0.006)
    n = 28; v, f, k = [], [], []
    for j in range(n):
        for i in range(n):
            s, t = (i + 0.5) / n * 2 - 1, (j + 0.5) / n * 2 - 1; r = math.hypot(s, t); c = (0.004, 0.012, 0.012)
            if kind == 0:
                roll = t - 0.22 * s; c = (0.02, 0.10, 0.26) if roll > 0.02 else (0.13, 0.065, 0.02)
                if abs(roll - 0.02) < 0.05 or (abs(s) < 0.42 and abs((t * 7) % 2 - 1) < 0.22 and abs(s) > 0.1): c = (0.5, 0.5, 0.5)
            elif kind == 1:
                if abs(r - 0.78) < 0.05 or abs(r - 0.4) < 0.03: c = (0.03, 0.42, 0.14)
                if abs(s - t * 0.3) < 0.05 and t > 0: c = (0.45, 0.42, 0.05)
                if noise.noise(V((s * 3, t * 3, 2))) > 0.28: c = (0.03, 0.17, 0.06)
            else:
                b = int((s + 1) * 3.5); hgt = [0.7, 0.62, 0.8, 0.3, 0.74, 0.55, 0.66][min(b, 6)] * 2 - 1
                if ((s + 1) * 3.5) % 1 < 0.6 and t < hgt: c = (0.03, 0.42, 0.14) if t < 0.35 else (0.5, 0.33, 0.03)
            y0, z0, dy, dz = y - w / 2 + w * i / n, z + h * j / n, w / n, h / n; q = len(v)
            v += [(3.924, y0, z0), (3.924, y0 + dy, z0), (3.924, y0 + dy, z0 + dz), (3.924, y0, z0 + dz)]; f.append((q, q + 3, q + 2, q + 1)); k += [c] * 4
    add(v, f, k, 2)
for s in (-1, 1): screen(s * 0.66, 0.21, 0.24, 1.70, 0); screen(s * 0.38, 0.21, 0.24, 1.70, 1)
screen(0.0, 0.16, 0.24, 1.70, 2)
# ---- a seat each for the pilots and the gunners: a pan, a padded back, side plates, belts
def chair(x, y, floor, yaw, wings):
    R = Matrix.Translation(V((x, y, floor))) @ Matrix.Rotation(yaw, 4, "Z"); at = len(verts); K = (0.082, 0.088, 0.066)
    box((-0.23, -0.225, 0.33), (0.23, 0.225, 0.43), K, 0, bev=0.035); box((-0.33, -0.215, 0.42), (-0.235, 0.215, 1.02), K, 0, bev=0.04)
    for z in (0.58, 0.74, 0.90): box((-0.238, -0.20, z - 0.066), (-0.222, 0.20, z + 0.066), tuple(k * 1.1 for k in K), 0, bev=0.03)
    box((-0.32, -0.12, 1.07), (-0.24, 0.12, 1.22), K, 0, bev=0.035); box((-0.35, -0.235, 0.30), (-0.325, 0.235, 1.10), PAINT, bev=0.012); box((-0.35, -0.13, 1.05), (-0.325, 0.13, 1.24), PAINT, bev=0.01)
    for q in (-1, 1):
        if wings: box((-0.34, q * 0.245 - 0.012, 0.36), (-0.04, q * 0.245 + 0.012, 1.02), PAINT, bev=0.03)
        tube([(-0.20, q * 0.19, 0.0), (-0.20, q * 0.19, 0.34)], 0.018, STEEL); tube([(0.18, q * 0.19, 0.0), (0.18, q * 0.19, 0.34)], 0.018, STEEL)
        box((-0.222, q * 0.10 - 0.02, 0.50), (-0.214, q * 0.10 + 0.02, 1.03), STRAP, 0, bev=0.002)
    for i in range(at, len(verts)): verts[i] = tuple(R @ V(verts[i]))
for s in (-1, 1): chair(3.30, s * 0.48, 1.262, 0, True); chair(1.96, s * 0.34, F + 0.004, s * math.pi / 2, False)
me = bpy.data.meshes.new("helo_cabin"); me.from_pydata(verts, [], faces); me.update()
for n in ("Cloth", "Paint", "Glow"): me.materials.append(bpy.data.materials.new(n))
me.polygons.foreach_set("material_index", mats); me.polygons.foreach_set("use_smooth", [m == 0 or len(f) == 4 for m, f in zip(mats, faces)])
ca = me.color_attributes.new("Col", "FLOAT_COLOR", "CORNER"); li = np.empty(len(me.loops), np.int32); me.loops.foreach_get("vertex_index", li); ca.data.foreach_set("color", np.sqrt(np.clip(np.array(cols, np.float32), 0, 1))[li].ravel())      # (roots: eight bits are few for dark paint; the material squares them)
uv = me.uv_layers.new(name="UVMap"); co = np.array(verts, np.float32)[li]; no = np.empty(len(me.polygons) * 3, np.float32); me.polygons.foreach_get("normal", no); no = np.abs(no.reshape(-1, 3)); lt = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get("loop_total", lt); ax = np.repeat(no.argmax(1), lt)
uv.data.foreach_set("uv", np.where((ax == 0)[:, None], co[:, [1, 2]], np.where((ax == 1)[:, None], co[:, [0, 2]], co[:, [0, 1]])).ravel())
o = bpy.data.objects.new("helo_cabin", me); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True)
bpy.ops.export_scene.fbx(filepath=OUT + "helo_cabin.fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False, colors_type="LINEAR")
print("CABIN tris", sum(len(f) - 2 for f in faces), [round(x, 2) for x in o.dimensions])
if "look" in sys.argv:
    bpy.ops.import_scene.fbx(filepath=OUT + "helo_seat.fbx"); st = [x for x in bpy.context.selected_objects if x.type == "MESH"][0]; st.data.transform(st.matrix_world); st.matrix_world.identity(); b = [V(c) for c in st.bound_box]
    print("CABIN seat", [round(c, 2) for c in b[0]], [round(c, 2) for c in b[6]])
    s = bpy.context.scene; s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "VERTEX"; s.display.shading.show_cavity = True; s.render.resolution_x = 1200; s.render.resolution_y = 750; s.view_settings.exposure = 1.6
    cam = bpy.data.cameras.new("c"); cam.lens = 18; cam.clip_start = 0.02; c = bpy.data.objects.new("c", cam); s.collection.objects.link(c); s.camera = c
    for i, (p, d) in enumerate((((-1.1, 0.9, 2.1), (1, -0.35, -0.12)), ((2.5, 0, 2.2), (-1, 0.1, -0.2)), ((3.0, 0, 2.25), (1, 0, -0.25)))):
        c.location = p; c.rotation_euler = V(d).to_track_quat("-Z", "Y").to_euler(); st.location = (50, 0, 0); s.render.filepath = ROOT + "/Saved/AB/seal/cabin_%d.png" % i; bpy.ops.render.render(write_still=True)
    st.location = (0, 0, 8); c.location = (1.4, -1.4, 9.1); c.rotation_euler = V((-1.4, 1.4, -0.6)).to_track_quat("-Z", "Y").to_euler(); s.render.filepath = ROOT + "/Saved/AB/seal/cabin_seat.png"; bpy.ops.render.render(write_still=True)
