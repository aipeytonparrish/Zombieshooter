# Small carpentry for the houses: door leaves and frames, shutters, rugs, a curtain, a ladder.  blender -b --factory-startup --python Tools/Seal/bits.py
import bpy, os, math
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Seal/"; rng = np.random.default_rng(5)


class B:
    def __init__(s): s.V, s.F, s.UV, s.M, s.n = [], [], [], [], 0
    def box(s, c, size, mat="Wood", rot=0.0, jig=0.004, grain=2, off=None):
        """grain: the axis the planks run along."""
        h = np.array(size) / 2; o = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * h + rng.normal(0, jig, (8, 3)); ca, sa = math.cos(rot), math.sin(rot); o = o @ np.array([[ca, sa, 0], [-sa, ca, 0], [0, 0, 1]]); v = o + np.array(c)
        u0, v0 = rng.uniform(0, 5, 2) if off is None else off
        for q, ax in (((0, 1, 3, 2), 0), ((4, 6, 7, 5), 0), ((0, 4, 5, 1), 1), ((2, 3, 7, 6), 1), ((0, 2, 6, 4), 2), ((1, 5, 7, 3), 2)):
            k = len(s.V); L = o[list(q)]; al = grain if grain != ax else (ax + 1) % 3; ac = 3 - ax - al; s.V += [v[i] for i in q]; s.F.append([k, k + 1, k + 2, k + 3]); s.UV += [(u0 + p[ac], v0 + p[al]) for p in L]; s.M.append(mat)
    def sheet(s, fn, nu, nv, mat, su=1.0, sv=1.0):
        k = len(s.V); s.V += [np.array(fn(i / nu, j / nv)) for i in range(nu + 1) for j in range(nv + 1)]; s.UV += [(i / nu * su, j / nv * sv) for i in range(nu + 1) for j in range(nv + 1)]
        for i in range(nu):
            for j in range(nv): a = k + i * (nv + 1) + j; s.F.append([a, a + nv + 1, a + nv + 2, a + 1]); s.M.append(mat)
    def save(s, name):
        bpy.ops.wm.read_factory_settings(use_empty=True); me = bpy.data.meshes.new(name); me.from_pydata([(p[0], -p[1], p[2]) for p in s.V], [], [f[::-1] for f in s.F]); mats = sorted(set(s.M))
        for m in mats: me.materials.append(bpy.data.materials.new(m))
        for p, m in zip(me.polygons, s.M): p.material_index = mats.index(m)
        uv = me.uv_layers.new(name="UV")
        for l in me.loops: uv.data[l.index].uv = s.UV[l.vertex_index]
        ca = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); ca.data.foreach_set("color", np.tile([0, 0, 0, 1.0], len(me.loops)).astype(np.float32)); me.validate(); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        if not name.startswith(("rug", "curtain")):
            m = ob.modifiers.new("w", "WELD"); m.merge_threshold = 1e-5; m = ob.modifiers.new("b", "BEVEL"); m.width = 0.005; m.segments = 1
        bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=True); print("BIT", name, len(s.F))


def leaf(name, w, h):      # hinge at the origin, the leaf along +y, its face to -x
    b = B(); n = int(round(w / 0.19)); y = 0
    for i in range(n): b.box((rng.normal(0, 0.003), (i + 0.5) * w / n, h / 2 + rng.normal(0, 0.006)), (0.035, w / n - 0.006, h + rng.normal(0, 0.012)))
    for z in (0.28, h * 0.52, h - 0.28): b.box((0.034, w / 2, z), (0.035, w - 0.06, 0.11), grain=1)
    b.box((-0.04, w - 0.09, h * 0.5), (0.03, 0.03, 0.16), "Iron"); b.box((0.06, w - 0.09, h * 0.5), (0.03, 0.03, 0.16), "Iron")
    for z in (0.3, h - 0.3): b.box((-0.022, 0.18, z), (0.012, 0.36, 0.05), "Iron")
    b.save(name)
def frame(name, w, h, d=0.2):     # centred on the opening's foot
    b = B(); t = 0.09
    for s in (-1, 1): b.box((0, s * (w / 2 - t / 2), h / 2), (d, t, h))
    b.box((0, 0, h - t / 2), (d + 0.02, w + 0.24, t), grain=1); b.box((0, 0, 0.012), (d, w - 0.1, 0.03), grain=1); b.save(name)
def window(name, w, h):      # a frame and two shutters thrown open to the outside (-x)
    b = B(); t = 0.06
    for s in (-1, 1):
        b.box((0, s * (w / 2 - t / 2), h / 2), (0.14, t, h)); a = math.radians(100 + rng.uniform(-14, 26)) * s
        L = w / 2 - 0.05; hinge = np.array([-0.2, s * (w / 2 - 0.02)]); d = np.array([-math.sin(abs(a)), s * -math.cos(abs(a)) * 1.0])
        for i in range(2): c = hinge + d * (i + 0.5) * L / 2; b.box((c[0], c[1], h / 2), (0.026, L / 2 - 0.005, h - 0.08), rot=math.atan2(-d[0], d[1]))
    for z in (t / 2, h - t / 2): b.box((0, 0, z), (0.15, w, t), grain=1)
    b.save(name)
leaf("door_leaf", 1.02, 1.93); leaf("door_leaf_big", 1.32, 2.14); frame("door_frame", 1.16, 2.02); frame("door_frame_big", 1.5, 2.24, 0.24); window("win_open", 0.82, 0.95)
for nm, mat, a, c in (("rug_red", "Rug", 2.7, 1.8), ("rug_stripe", "Blanket", 2.0, 1.4)):
    b = B(); ph = rng.uniform(0, 6, 6); b.sheet(lambda u, v: ((u - 0.5) * a + 0.02 * math.sin(v * 5 + ph[0]), (v - 0.5) * c + 0.02 * math.sin(u * 6 + ph[1]), 0.012 + 0.006 * math.sin(u * 9 + ph[2]) * math.sin(v * 7 + ph[3])), 40, 28, mat, 1, 1); b.save(nm)
b = B(); b.sheet(lambda u, v: (0.035 * math.sin(u * 24 + 2 * math.sin(v * 3)) * (0.35 + v), (u - 0.5) * (1.12 - 0.12 * v), 2.0 - v * 1.86), 60, 30, "Blanket", 1.0, 1.4); b.save("curtain")
b = B()
for s in (-1, 1): b.box((0, s * 0.23, 2.6), (0.06, 0.07, 5.2))
for i in range(16): b.box((0, 0, 0.3 + i * 0.32), (0.045, 0.52, 0.045), grain=1)
b.save("ladder")
b = B()       # a rubble and brick heap's worth of loose bricks
for i in range(60): r = abs(rng.normal(0, 0.55)); a = rng.uniform(0, 6.3); b.box((r * math.cos(a), r * math.sin(a), max(0.03, 0.26 - r * 0.25) * rng.uniform(0.2, 1)), (0.24 * rng.uniform(0.5, 1), 0.13, 0.08), "Adobe", rot=rng.uniform(0, 3), jig=0.012)
b.save("bricks")
