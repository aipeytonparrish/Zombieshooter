# The valley's ground (Saved/Blender/Valley/valley.npz) cut into tiles the game can load.
#   blender -b --factory-startup --python Tools/Seal/valley_mesh.py
# Near ground: 6 x 6 tiles of 118 m on the 1 m grid. Mountains: rings of the 6 m grid, thinning with distance.
# Vertex colour: red = trodden earth, green = gravel, blue = crops, alpha = how much is valley floor. Writes Saved/Blender/Seal/valley/*.fbx
import bpy, os, sys, time
import numpy as np
T0 = time.time(); ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
OUT = ROOT + "/Saved/Blender/Seal/valley/"; os.makedirs(OUT, exist_ok=True)
D = np.load(ROOT + "/Saved/Blender/Valley/valley.npz", allow_pickle=True)
inner, outer, rgb, floor = D["inner"], D["outer"], D["rgb"], D["floor"]; S = float(D["S"]); I = (inner.shape[0] - 1) // 2


def grid(name, xs, ys, Z, col, hole=None, skirt=0.0):
    """x north, y east, metres, in the game's axes: Blender's exporter turns y over, so it goes in as -y."""
    n, k = Z.shape; X, Y = np.meshgrid(xs, ys, indexing="ij"); co = np.stack([X, -Y, Z], -1).reshape(-1, 3).astype(np.float32); C = col.reshape(-1, 4)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(k - 1), indexing="ij"); a = (i * k + j).ravel(); q = np.stack([a, a + 1, a + k + 1, a + k], -1)
    if hole is not None:
        q = q[~hole[:-1, :-1].ravel()]
    if not len(q): return
    # the shorter diagonal of each square, so ridges run clean
    z = co[:, 2]; alt = np.abs(z[q[:, 0]] - z[q[:, 2]]) > np.abs(z[q[:, 1]] - z[q[:, 3]])
    t = np.concatenate([np.where(alt[:, None], q[:, [0, 1, 3]], q[:, [0, 1, 2]]), np.where(alt[:, None], q[:, [1, 2, 3]], q[:, [0, 2, 3]])])
    used, inv = np.unique(t, return_inverse=True); t = inv.reshape(-1, 3); co = co[used]; C = C[used]
    me = bpy.data.meshes.new(name); me.vertices.add(len(co)); me.vertices.foreach_set("co", co.ravel()); me.loops.add(t.size); me.loops.foreach_set("vertex_index", t.ravel().astype(np.int32))
    me.polygons.add(len(t)); me.polygons.foreach_set("loop_start", np.arange(0, t.size, 3, dtype=np.int32)); me.update(calc_edges=True)
    ca = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER"); ca.data.foreach_set("color", (C[t.ravel()] ** 2.2).astype(np.float32).ravel() if False else C[t.ravel()].astype(np.float32).ravel())
    uv = me.uv_layers.new(name="UV"); uv.data.foreach_set("uv", (co[t.ravel()][:, :2] * 0.01).astype(np.float32).ravel())
    # smooth normals worked out over the whole field, so tiles meet without a seam
    me.shade_smooth(); nn = normals[name][used]; me.normals_split_custom_set_from_vertices(nn)
    ob = bpy.data.objects.new("SM_" + name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(bpy.data.materials.get("M") or bpy.data.materials.new("M"))
    for o in bpy.data.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False)
    print("VALLEY", name, len(t), "tris %.0f s" % (time.time() - T0), flush=True); bpy.data.objects.remove(ob); bpy.data.meshes.remove(me)


def field_normals(Z, c):
    gx, gy = np.gradient(Z, c); n = np.stack([-gx, gy, np.ones_like(Z)], -1); return n / np.linalg.norm(n, axis=-1, keepdims=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
normals = {}
Ni = field_normals(inner, 1.0); No = field_normals(outer, 6.0)
ax = np.linspace(-S, S, outer.shape[0]); e0 = int(round((S - I) / 6)); m = np.arange(-I, I + 1, 6); k0 = np.searchsorted(ax, -I - 1e-3)
edge = np.maximum(np.abs(np.arange(-I, I + 1)[:, None]), np.abs(np.arange(-I, I + 1)[None, :])) >= I
gi = np.arange(-I, I + 1); Ni_c = Ni.copy()
bl = np.stack([rgb[..., 0], rgb[..., 1], rgb[..., 2], floor], -1); st = 2 * I // 6
for a in range(6):
    for b in range(6):
        s = np.s_[a * st:(a + 1) * st + 1, b * st:(b + 1) * st + 1]; nm = "Near_%d_%d" % (a, b); normals[nm] = Ni[s].reshape(-1, 3)
        grid(nm, gi[a * st:(a + 1) * st + 1].astype(float), gi[b * st:(b + 1) * st + 1].astype(float), inner[s], bl[s])
# the mountains
hole = np.zeros(outer.shape, bool); inside = (ax >= -I - 1e-3) & (ax < I - 1e-3); hole[np.ix_(inside, inside)] = True
far = np.zeros(outer.shape + (4,), np.float32); fl = D["outer_floor"] if "outer_floor" in D else np.zeros(outer.shape); far[..., 3] = fl; far[..., 1] = D["outer_bed"] if "outer_bed" in D else 0
# blue, out here, says how sharply the ground stands up over what is round it (24 m and 60 m): wind-scoured rock on the ridges
def blur(z, k):
    for ax_ in (0, 1):
        c = np.cumsum(np.concatenate([np.repeat(np.take(z, [0], ax_), k + 1, ax_), z, np.repeat(np.take(z, [-1], ax_), k, ax_)], ax_), ax_); n_ = z.shape[ax_]
        z = (np.take(c, np.arange(2 * k + 1, 2 * k + 1 + n_), ax_) - np.take(c, np.arange(0, n_), ax_)) / (2 * k + 1)
    return z
up = np.clip((outer - blur(outer, 4)) / 5.0, 0, 1) * 0.6 + np.clip((outer - blur(outer, 10)) / 16.0, 0, 1) * 0.6; far[..., 2] = np.clip(up, 0, 1) * 0.18 * (1 - np.clip(fl, 0, 1))
N = outer.shape[0]; cut = np.linspace(0, N - 1, 6).astype(int); cut = (cut // 2) * 2; cut[-1] = N - 1
for a in range(5):
    for b in range(5):
        nm = "Far_%d_%d" % (a, b); s = np.s_[cut[a]:cut[a + 1] + 1, cut[b]:cut[b + 1] + 1]; normals[nm] = No[s].reshape(-1, 3)
        grid(nm, ax[cut[a]:cut[a + 1] + 1], ax[cut[b]:cut[b + 1] + 1], outer[s], far[s], hole[s])
print("VALLEY done %.0f s" % (time.time() - T0))
