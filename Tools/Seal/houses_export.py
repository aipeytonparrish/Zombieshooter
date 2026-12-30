# The grown houses (houses.py) into game meshes: skin, surfaces by where they face, pole ceilings.
#   blender -b --factory-startup --python Tools/Seal/houses_export.py -- [design ...]     ->  Saved/Blender/Seal/h_<design>.fbx
# Slots: Adobe (outside), InWall, Floor, Ceil, Roof, Wood. Vertex colour: red = near the foot, green = fallen plaster. UVs in metres.
import bpy, os, sys, time
import numpy as np, openvdb
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); SRC = ROOT + "/Saved/Blender/Seal/house/"; OUT = ROOT + "/Saved/Blender/Seal/"
want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; shot = "shot" in want; want = [w for w in want if w != "shot"] or [f[:-4] for f in sorted(os.listdir(SRC)) if f.endswith(".npz")]
SLOTS = ["Adobe", "InWall", "Floor", "Ceil", "Roof", "Wood"]


def tube(p, q, r, seed, n=10):
    """A pole: a little crooked, thinner at one end."""
    rng = np.random.default_rng(seed); k = 7; t = np.linspace(0, 1, k); c = p[None] + (q - p)[None] * t[:, None]; c[1:-1] += rng.normal(0, 0.012, (k - 2, 3)); d = (q - p) / np.linalg.norm(q - p)
    u = np.cross(d, [0, 0, 1.0]) if abs(d[2]) < 0.9 else np.cross(d, [1.0, 0, 0]); u /= np.linalg.norm(u); v = np.cross(d, u); a = np.arange(n) / n * 2 * np.pi; rr = r * (1.1 - 0.25 * t) * rng.uniform(0.94, 1.06, k)
    V = (c[:, None] + rr[:, None, None] * (np.cos(a)[None, :, None] * u + np.sin(a)[None, :, None] * v)).reshape(-1, 3); F = []
    L = np.linalg.norm(q - p); UV = np.stack([np.tile(a / (2 * np.pi) * 0.7, k), np.repeat(t * L, n)], -1)
    for i in range(k - 1):
        for j in range(n): F += [[i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n], [i * n + j, (i + 1) * n + (j + 1) % n, (i + 1) * n + j]]
    for e, o in ((0, 1), ((k - 1) * n, 0)):
        for j in range(1, n - 1): F.append([e, e + j + 1, e + j] if o else [e, e + j, e + j + 1])
    return V, np.array(F), UV


for name in want:
    t0 = time.time(); Z = np.load(SRC + name + ".npz"); vox, lo = float(Z["vox"]), Z["lo"].astype(float); bpy.ops.wm.read_factory_settings(use_empty=True)
    g = openvdb.FloatGrid(background=3.0); g.copyFromArray(Z["F"].astype(np.float32)); P, T, Q = g.convertToPolygons(isovalue=0.0, adaptivity=0.12)
    T = np.concatenate([T.reshape(-1, 3), Q[:, [0, 1, 2]], Q[:, [0, 2, 3]]]).astype(np.int64); V = P.astype(np.float64)
    pt = Z["patch"].astype(np.float32) / 255; ip = np.clip(np.round(V).astype(int), 0, np.array(pt.shape) - 1); dam = pt[ip[:, 0], ip[:, 1], ip[:, 2]]; V = V * vox + lo
    # (outward faces: the solid is where the field is negative)
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; fn = np.cross(b - a, c - a); area = np.linalg.norm(fn, axis=1); keep = area > 1e-9; T, fn, area = T[keep], fn[keep], area[keep]; fn /= area[:, None]; cen = (V[T[:, 0]] + V[T[:, 1]] + V[T[:, 2]]) / 3
    F = Z["F"].astype(np.float32); ii = lambda p: tuple(np.clip(np.round((p - lo) / vox).astype(int), 0, np.array(F.shape) - 1).T); s = np.sign((F[ii(cen + fn * vox * 1.5)] - F[ii(cen - fn * vox * 1.5)]).mean())
    if s < 0: T = T[:, ::-1]; fn = -fn
    # (nobody sees the underside or the deep of the foundations)
    zlo = lo[2] + vox * 1.6; ok = cen[:, 2] > zlo; T, fn, cen = T[ok], fn[ok], cen[ok]
    slot = np.zeros(len(T), int); slot[(fn[:, 2] > 0.75) & (cen[:, 2] > 1.9)] = 4
    for x0, x1, y0, y1, z0, z1 in Z["rooms"]:
        # (a room's plaster goes to the middle of the wall, where the door frame hides the edge: short of it, mud showed in teeth)
        r = (cen[:, 0] > x0 - 0.205) & (cen[:, 0] < x1 + 0.205) & (cen[:, 1] > y0 - 0.205) & (cen[:, 1] < y1 + 0.205) & (cen[:, 2] > z0 - 0.2) & (cen[:, 2] < z1 + 0.12)
        slot[r] = 1; slot[r & (fn[:, 2] > 0.7)] = 2; slot[r & (fn[:, 2] < -0.7) & (cen[:, 2] > z1 - 0.3)] = 3
    # box-mapped UVs, metres; each face its own corner UVs
    axm = np.argmax(np.abs(fn) * np.array([1, 1, 1.15]), 1); C3 = V[T]; UV = np.where((axm == 0)[:, None, None], C3[..., [1, 2]] * [1, -1], np.where((axm == 1)[:, None, None], C3[..., [0, 2]] * [1, -1], C3[..., [1, 0]]))
    UV = UV + axm[:, None, None] * 0.37
    foot = np.clip(1 - V[:, 2] / 0.55, 0, 1) if name[:4] not in ("one", "two") else np.clip(1 - V[:, 2] / 0.55, 0, 1); col = np.stack([foot, dam, np.zeros(len(V)), np.ones(len(V))], -1)
    Vs, Ts, UVs, Sl, Co = [V], [T], [UV.reshape(-1, 2)], [slot], [col]; nv = len(V); k = 0
    for x0, x1, y0, y1, z, along in Z["beams"]:      # poles under the ceiling, their ends out through the wall
        L = (y1 - y0) if along else (x1 - x0); W = (x1 - x0) if along else (y1 - y0); n = max(2, int(round(W / 0.62)))
        for i in range(n):
            q = (i + 0.5) / n * W; e = 0.42 + 0.28; k += 1; p0 = np.array([x0 + q, y0 - e, z - 0.05]) if along else np.array([x0 - e, y0 + q, z - 0.05]); p1 = np.array([x0 + q, y1 + e, z - 0.05]) if along else np.array([x1 + e, y0 + q, z - 0.05])
            v, f, u = tube(p0, p1, 0.068, k); Vs.append(v); Ts.append(f + nv); UVs.append(u[f].reshape(-1, 2)); Sl.append(np.full(len(f), 5)); Co.append(np.tile([0, 0, 0, 1.0], (len(v), 1))); nv += len(v)
    V, T, UV, slot, col = np.concatenate(Vs), np.concatenate(Ts), np.concatenate(UVs), np.concatenate(Sl), np.concatenate(Co)
    # into the exporter's axes: y turned over, so the winding turns too
    V = V * [1, -1, 1]; T = T[:, ::-1]; UV = UV.reshape(-1, 3, 2)[:, ::-1].reshape(-1, 2)
    me = bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set("co", V.astype(np.float32).ravel()); me.loops.add(T.size); me.loops.foreach_set("vertex_index", T.ravel().astype(np.int32)); me.polygons.add(len(T)); me.polygons.foreach_set("loop_start", np.arange(0, T.size, 3, dtype=np.int32)); me.update(calc_edges=True)
    used = [i for i in range(6) if (slot == i).any()]
    for i in used:
        m = bpy.data.materials.new(SLOTS[i]); m.diffuse_color = [(.62, .46, .3, 1), (.75, .72, .65, 1), (.45, .36, .26, 1), (.35, .25, .15, 1), (.55, .43, .3, 1), (.3, .2, .12, 1)][i]; me.materials.append(m)
    me.polygons.foreach_set("material_index", np.array([used.index(i) if i in used else 0 for i in range(6)], np.int32)[slot]); u = me.uv_layers.new(name="UV"); u.data.foreach_set("uv", UV.astype(np.float32).ravel())
    ca = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); ca.data.foreach_set("color", col[T.ravel()].astype(np.float32).ravel()); me.shade_smooth(); me.validate()
    ob = bpy.data.objects.new("SM_h_" + name, me); bpy.context.scene.collection.objects.link(ob); ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=OUT + "h_" + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False)
    print("HOUSE", name, len(T), "tris", [SLOTS[i] for i in used], "%.0f s" % (time.time() - t0), flush=True)
    if shot:
        sc = bpy.context.scene; sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "MATERIAL"; sc.display.shading.show_cavity = True; sc.display.shading.show_shadows = True; sc.render.resolution_x, sc.render.resolution_y = 900, 620
        from mathutils import Vector
        cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; R = float(np.ptp(V[:, :2], axis=0).max()); H = float(V[:, 2].max()); o = Vector((-R * 0.95, R * 0.8, H + R * 0.35)); cam.location = o; cam.rotation_euler = (Vector((0, 0, H * 0.4)) - o).to_track_quat("-Z", "Y").to_euler(); cam.data.lens = 34
        sc.render.filepath = ROOT + "/Saved/Blender/Seal/house/" + name + ".png"; bpy.ops.render.render(write_still=True)
