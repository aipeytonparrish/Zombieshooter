# Does anything poke through anything? Every pair of clothes that can be worn together, in four poses, measured.
#   blender -b --factory-startup --python Tools/Seal/fit_check.py -- [--what feet,top,belt,vest,pack,hands] [--men ABC] [--shot dir]
# A spot of the piece underneath counts as poking through when, looking out from it, nothing covers it, and just behind it lies the
# outside of the piece that should. Prints OVER > UNDER, the pose, how many hundredths of the covered part are through, and how deep.
import bpy, sys, os, math, glob
import numpy as np
from mathutils import Matrix, Vector, Euler
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GE = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {"what": "feet,top,belt,vest,pack,hands", "men": "ABCDEFGHIJKLMNOPQRST", "least": "0.4", "n": "2500", "show": "70"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
POSES = {"stand": {},
         "aim": {"upperarm_l": (0, -35, 60), "upperarm_r": (0, 35, -50), "lowerarm_l": (0, 0, 60), "lowerarm_r": (0, 0, -80), "thigh_l": (-25, 0, 0), "calf_l": (25, 0, 0), "spine_02": (12, 0, 0)},
         "run": {"spine_01": (10, 0, 0), "spine_02": (4, 0, 12), "upperarm_l": (0, -45, 55), "upperarm_r": (0, 45, -45), "lowerarm_l": (0, 0, 75), "lowerarm_r": (0, 0, -80), "thigh_l": (-60, 0, 0), "calf_l": (70, 0, 0), "foot_l": (-10, 0, 0), "thigh_r": (20, 0, 0), "calf_r": (45, 0, 0), "foot_r": (25, 0, 0)},
         "crouch": {"spine_01": (16, 0, 0), "spine_02": (8, 0, 0), "upperarm_l": (0, -45, 55), "upperarm_r": (0, 45, -45), "lowerarm_l": (0, 0, 75), "lowerarm_r": (0, 0, -80), "thigh_l": (-88, 0, 0), "calf_l": (95, 0, 0), "foot_l": (-12, 0, 0), "thigh_r": (-18, 0, 0), "calf_r": (100, 0, 0), "foot_r": (28, 0, 0)}}
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
arm = None; M = {}


def take(f, names):
    """The meshes of a file as arrays: points, triangles, weights by bone."""
    global arm
    old = set(bpy.data.objects)
    if f.endswith(".fbx"): bpy.ops.import_scene.fbx(filepath=f)
    else:
        with bpy.data.libraries.load(f) as (s, d): d.objects = list(s.objects)
        for o in d.objects: sc.collection.objects.link(o)
    bpy.context.view_layer.update(); new = [o for o in bpy.data.objects if o not in old]
    for o in new:
        n = o.name.split(".")[0]
        if o.type == "ARMATURE":
            if arm is None: arm = o
            continue
        if o.type != "MESH": continue
        n = names[0] if f.endswith(".fbx") else n
        if n not in names: continue
        me = o.data; me.calc_loop_triangles(); P = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", P); mw = np.array(o.matrix_world); P = P.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]
        T = np.empty(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get("vertices", T); T = T.reshape(-1, 3)
        W = np.zeros((len(P), len(BONES))); gi = {g.index: BONES.get(g.name, 0) for g in o.vertex_groups}
        for v in me.vertices:
            for g in v.groups:
                if g.group in gi: W[v.index, gi[g.group]] += g.weight
        W /= np.maximum(W.sum(1, keepdims=True), 1e-6); M[n] = (P, T, W)
    for o in new:
        if o is not arm: bpy.data.objects.remove(o)


with bpy.data.libraries.load(CH + "SK_ZS_OpA/SK_ZS_OpA_parts.blend") as (s, d): d.objects = list(s.objects)
arm = next(o for o in d.objects if o.type == "ARMATURE"); sc.collection.objects.link(arm); bpy.context.view_layer.update(); BONES = {b.name: i for i, b in enumerate(arm.data.bones)}
G = {}
for k, R in POSES.items():
    for pb in arm.pose.bones: pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    for n, e in R.items():
        pb = arm.pose.bones[n]; m = arm.matrix_world @ pb.matrix; q = Euler([math.radians(x) for x in e]).to_matrix().to_4x4(); t = Matrix.Translation(m.translation)
        pb.matrix = arm.matrix_world.inverted() @ t @ q @ t.inverted() @ m; bpy.context.view_layer.update()
    G[k] = np.array([np.array(arm.matrix_world @ arm.pose.bones[b].matrix @ arm.data.bones[b].matrix_local.inverted() @ arm.matrix_world.inverted()) for b in BONES])
C = {}


def posed(n, k):
    if (n, k) not in C:
        P, T, W = M[n]; H = np.einsum("vb,bij->vij", W, G[k]); Q = np.einsum("vij,vj->vi", H[:, :3, :3], P) + H[:, :3, 3]
        a, b, c = Q[T[:, 0]], Q[T[:, 1]], Q[T[:, 2]]; f = np.cross(b - a, c - a); N = np.zeros_like(Q)
        for i in range(3): np.add.at(N, T[:, i], f)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12); C[n, k] = (Q, N, BVHTree.FromPolygons(Q.tolist(), T.tolist()))
    return C[n, k]


bad = []; seen = {}


def pair(over, under, box=None):
    for k in POSES:
        Q, N, _ = posed(under, k); _, _, t = posed(over, k); P0 = M[under][0]; I = np.arange(len(Q))
        if box is not None: I = I[box(P0)]
        I = I[:: max(1, len(I) // int(A["n"]))]; cov = thr = 0; deep = []; where = []
        for i in I:
            q, n = Vector(Q[i]), Vector(N[i]); o = t.ray_cast(q + n * 0.0005, n, 0.05)
            if o[0] is not None and o[1].dot(n) > -0.2: cov += 1; continue
            b = t.ray_cast(q + n * 0.0005, -n, 0.02)
            if b[0] is not None and b[1].dot(n) > 0.4 and b[3] > 0.0015: thr += 1; deep.append(b[3]); where.append(P0[i])
        s = 100 * thr / max(1, cov + thr); seen.setdefault((over, k), []).append(s)
        if s > float(A["least"]): bad.append((s, over, under, k, 100 * np.percentile(deep, 90), np.mean(where, 0)))


men = ["SK_ZS_Op" + x for x in A["men"]]; what = A["what"].split(",")
for m in men:
    for p in ("Top", "Legs", "LegsLong", "Hands", "Feet", "FeetIn"):      # (what the game gets: the .fbx, fitted)
        if os.path.exists(CH + "%s/%s_%s.fbx" % (m, m, p)): take(CH + "%s/%s_%s.fbx" % (m, m, p), [m + "_" + p])
THICK = "DFHJKMNOP"      # (the men whose tops take the larger size: bJacket in ZSSealKit.cpp)
gear = sorted(os.path.basename(f)[:-6] for f in glob.glob(GE + "g_*.blend") if not f.endswith("_cut.blend"))
def g_of(*heads): return [g for g in gear if g.startswith(heads)]
def load(gs):
    for g in gs:
        if g not in M: take(GE + g + ".blend", [g])
have = lambda n: n in M
if "feet" in what:
    for a in men:
        for b in men:
            L = a + "_LegsLong" if have(a + "_LegsLong") and not have(b + "_FeetIn") else a + "_Legs"; F = b + "_FeetIn" if have(b + "_FeetIn") and not have(a + "_LegsLong") else b + "_Feet"
            pair(L, F, lambda P: P[:, 2] < 0.32)
if "top" in what:      # (whichever goes over the other: the hem over the waistband, or tucked in)
    for a in men:
        for b in men:
            n0 = len(bad); pair(a + "_Top", b + "_Legs", lambda P: P[:, 2] > 0.80); one = bad[n0:]; del bad[n0:]
            pair(b + "_Legs", a + "_Top", lambda P: P[:, 2] < 1.10); two = bad[n0:]; del bad[n0:]
            bad += min(one, two, key=lambda r: sum(x[0] for x in r))
if "hands" in what:
    for a in men:
        for b in men:
            n0 = len(bad); pair(a + "_Top", b + "_Hands"); one = bad[n0:]; del bad[n0:]
            pair(b + "_Hands", a + "_Top", lambda P: np.abs(P[:, 0]) > 0.45); two = bad[n0:]; del bad[n0:]
            bad += min(one, two, key=lambda r: sum(x[0] for x in r))
for key, heads in (("belt", ("g_belt",)), ("vest", ("g_pc", "g_rig")), ("pack", ("g_pack",))):
    if key not in what: continue
    gs = g_of(*heads); load(gs)
    for g in gs:
        for m in men:
            thick = m[-1] in THICK
            if key != "pack" and (g.endswith("_l")) != thick: continue
            pair(g, m + "_Top")
            if key == "belt": pair(g, m + "_Legs", lambda P: P[:, 2] > 0.6)
bad.sort(key=lambda r: -r[0])
for s, o, u, k, d, w in bad[:int(A.get("show", 70))]: print("POKE %5.1f%%  %-22s > %-20s %-6s %.1f cm  at %.2f %.2f %.2f" % (s, o.replace("SK_ZS_", ""), u.replace("SK_ZS_", ""), k, d, *w))
print("CHECKED", sum(len(v) for v in seen.values()), "pairs and poses,", len(bad), "over", A["least"], "%; the mean", round(float(np.mean([x for v in seen.values() for x in v])), 3), "%")
