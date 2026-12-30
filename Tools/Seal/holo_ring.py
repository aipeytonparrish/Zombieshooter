# The holographic sight's picture: a ring, four ticks and a dot, as a flat mesh a millimetre-thin facing the eye (it hangs in
# the sight's window, 17 cm from the eye when aiming).   blender -b --factory-startup --python Tools/Seal/holo_ring.py
import bpy, math, os
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
bpy.ops.wm.read_factory_settings(use_empty=True)
R, T, D = 0.165, 0.0065, 0.0105      # cm: the ring's radius, half its line, the dot's radius
V, F = [], []
def quad(a, b, c, d):
    n = len(V); V.extend(((p[0] * 0.01, 0.0, p[1] * 0.01) for p in (a, b, c, d))); F.append((n, n + 1, n + 2, n + 3)); F.append((n + 3, n + 2, n + 1, n))
def at(r, t): return (r * math.cos(t), r * math.sin(t))
N = 96
for i in range(N):
    a, b = 2 * math.pi * i / N, 2 * math.pi * (i + 1) / N
    quad(at(R - T, a), at(R + T, a), at(R + T, b), at(R - T, b))
for i in range(16):
    a, b = 2 * math.pi * i / 16, 2 * math.pi * (i + 1) / 16
    quad((0, 0), at(D, a), at(D, (a + b) / 2), at(D, b))
for k in range(4):
    c, s = math.cos(k * math.pi / 2), math.sin(k * math.pi / 2); w = T
    quad(*[(c * x - s * y, s * x + c * y) for x, y in ((R, -w), (R + 0.045, -w), (R + 0.045, w), (R, w))])
me = bpy.data.meshes.new("holo_ring"); me.from_pydata(V, [], F); me.uv_layers.new(name="UVMap")
o = bpy.data.objects.new("holo_ring", me); bpy.context.scene.collection.objects.link(o); o.data.materials.append(bpy.data.materials.new("M")); o.select_set(True)
bpy.context.view_layer.objects.active = o
bpy.ops.export_scene.fbx(filepath=ROOT + "/Saved/Blender/Seal/holo_ring.fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0)
