# The village's hen: a Meshy model without bones, given its own (hips, body, a neck in two, a head, three to a leg) and four moves made here:
# idle (looks about in small quick turns), graze (pecks), walk (the head stays where it is while the body goes on, then catches up) and run.
#   blender -b --factory-startup --python Tools/Seal/hen.py -- [look]
# Reads SourceArt/ThirdParty/SealAfghan/glb/hen.glb; writes Saved/Blender/Seal/animals/ (as animals.py does). Then glb_extract.py on it, import.sh hen.
import bpy, sys, os, math
import numpy as np
from mathutils import Matrix, Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/hen.glb"; OUT = ROOT + "/Saved/Blender/Seal/animals/"; os.makedirs(OUT, exist_ok=True)
LOOK = "look" in sys.argv; HIGH = 41.0; FPS = 30
bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; s.render.fps = FPS
bpy.ops.import_scene.gltf(filepath=SRC)
me = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.vertices))
def only(*o):
    bpy.ops.object.select_all(action="DESELECT")
    for x in o: x.select_set(True)
    bpy.context.view_layer.objects.active = o[0]
only(me); bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for o in list(bpy.data.objects):
    if o is not me: bpy.data.objects.remove(o)
# beak to -Y, feet on the ground, centimetres
c = np.array([v.co for v in me.data.vertices]); k = HIGH / float(np.ptp(c[:, 2])); mid = (c.max(0) + c.min(0)) / 2
me.data.transform(Matrix.Rotation(-math.pi / 2, 4, "Z") @ Matrix.Scale(k, 4) @ Matrix.Translation((-mid[0], -mid[1], -c[:, 2].min())))
c = np.array([v.co for v in me.data.vertices]); f, x, z = -c[:, 1], c[:, 0], c[:, 2]
low = z < 6.6; feet = {}
for sd, sg in (("L", 1), ("R", -1)):
    q = c[low & (x * sg > 0)]; sh = q[(q[:, 2] > 3) & (q[:, 2] < 6.6)]; an = q[(q[:, 2] > 1.2) & (q[:, 2] < 2.6)]
    feet[sd] = dict(x=float(np.median(sh[:, 0])), hock=(float(-np.median(sh[sh[:, 2] > 5.5][:, 1])), 7.0), ankle=(float(-np.median(an[:, 1])), 1.6)); print("LEG", sd, feet[sd])
hipf = (feet["L"]["hock"][0] + feet["R"]["hock"][0]) / 2 + 1.0; HIP = 14.5
hd = c[z > HIGH * 0.84]; headf = float(-np.median(hd[:, 1])); NB = Vector((0, -(headf - 1.5), 24.5)); HB = Vector((0, -headf, 35.2)); NM = NB.lerp(HB, 0.5)
print("HEN size", np.ptp(c, 0).round(1), "hips", round(hipf, 1), "neck", NB, "head", HB)
bones = {"hips": (None, Vector((0, -hipf, HIP)), Vector((0, -hipf, HIP + 4))), "body": ("hips", Vector((0, -hipf, HIP + 2)), Vector((0, -hipf - 6, HIP + 6))),
         "neck1": ("body", NB, NM), "neck2": ("neck1", NM, HB), "head": ("neck2", HB, HB + Vector((0, -5, 0)))}
for sd, L in feet.items():
    h, kn, a = Vector((L["x"], -(L["hock"][0] + 1.2), HIP)), Vector((L["x"], -L["hock"][0], L["hock"][1])), Vector((L["x"], -L["ankle"][0], L["ankle"][1]))
    bones["thigh." + sd] = ("hips", h, kn); bones["shank." + sd] = ("thigh." + sd, kn, a); bones["foot." + sd] = ("shank." + sd, a, a + Vector((0, -3, -1)))
ad = bpy.data.armatures.new("Armature"); arm = bpy.data.objects.new("Armature", ad); s.collection.objects.link(arm); only(arm); bpy.ops.object.mode_set(mode="EDIT")
for n, (p, a, b) in bones.items():
    e = ad.edit_bones.new(n); e.head, e.tail, e.roll = a, b, 0
    if p: e.parent = ad.edit_bones[p]
bpy.ops.object.mode_set(mode="OBJECT")
def st(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
n = len(c); w = {b: np.zeros(n) for b in bones}
ax = (HB - NB); ln = ax.length; ax.normalize(); t = ((c - np.array(NB)) @ np.array(ax)) / ln
def to(sd):      # (whose toe it is: an inner toe reaches over the middle)
    L = feet[sd]; q = np.clip((z - 1.6) / 5.4, 0, 1); return np.hypot(x - L["x"], f - (L["ankle"][0] + 0.8 * (z < 1.6)) * (1 - q) - L["hock"][0] * q)
near = st(headf - 13, headf - 6, f)      # (nothing behind the shoulders is neck: the back and the tail go with the body)
n1, n2, h3 = st(-0.55, 0.45, t) * near, st(0.15, 0.95, t) * near, st(0.8, 1.12, t) * near
w["head"] = h3; w["neck2"] = (1 - h3) * n2; w["neck1"] = (1 - h3) * (1 - n2) * n1; body = (1 - h3) * (1 - n2) * (1 - n1)
for sd, sg in (("L", 1), ("R", -1)):
    L = feet[sd]; mine = np.where(z < 7.6, to(sd) <= to("R" if sd == "L" else "L"), x * sg > 0); th = st(12.0, 7.6, z) * st(6.5, 3.0, np.abs(f - L["hock"][0])) * mine; th = np.where((z < 7.6) & mine, 1.0, th)
    sh = st(7.8, 6.4, z) * mine; ft = st(2.4, 1.2, z) * mine
    w["foot." + sd] = th * ft; w["shank." + sd] = th * (1 - ft) * sh; w["thigh." + sd] = th * (1 - ft) * (1 - sh); body = body * (1 - th)
    for b in ("neck1", "neck2", "head"): w[b] = w[b] * (1 - th)
w["body"] = body; tot = sum(w.values())
for b, a in w.items():
    if b == "hips": continue
    g = me.vertex_groups.new(name=b)
    for i in np.nonzero(a > 0.002)[0]: g.add([int(i)], float(a[i] / tot[i]), "REPLACE")
me.name = "SK_ZS_Seal_Animal_hen"; me.parent = arm; m = me.modifiers.new("Armature", "ARMATURE"); m.object = arm; s.unit_settings.scale_length = 0.01; bpy.ops.object.select_all(action="DESELECT"); only(me); bpy.ops.object.shade_smooth()
rest = {b.name: b.matrix_local.copy() for b in ad.bones}
def rx(d): return Matrix.Rotation(math.radians(d), 4, "X")      # (+ takes the beak down)
def turn(at, R): return Matrix.Translation(at) @ R @ Matrix.Translation(-at)
def pose(bob=0.0, pitch=0.0, sway=0.0, neck=(0, 0, 0), yaw=0.0, slide=0.0, leg=None):
    """leg: {side: (forward, up, toes)} from where the foot stands. Everything in the hen's own space, from the rest."""
    M = {}; H = Matrix.Translation((sway, 0, bob)); M["hips"] = H @ rest["hips"]; B = H @ turn(bones["body"][1], rx(pitch)); M["body"] = B @ rest["body"]
    A = B @ Matrix.Translation((0, -slide, 0)) @ turn(NB, rx(neck[0])); M["neck1"] = A @ rest["neck1"]; A = A @ turn(NM, rx(neck[1])); M["neck2"] = A @ rest["neck2"]
    A = A @ turn(HB, Matrix.Rotation(math.radians(yaw), 4, "Z") @ rx(neck[2])); M["head"] = A @ rest["head"]
    for sd in "LR":
        go, up, toes = (leg or {}).get(sd, (0, 0, 0)); h0, k0, a0 = (bones[q + "." + sd][1] for q in ("thigh", "shank", "foot"))
        h = H @ h0; a = a0 + Vector((0, -go, up)); l1, l2 = (k0 - h0).length, (a0 - k0).length; d = a - h; r = min(d.length, (l1 + l2) * 0.999)
        # (the hock bends back, +Y)
        ca = max(-1, min(1, (l1 * l1 + r * r - l2 * l2) / (2 * l1 * r))); u = d.normalized(); back = Vector((0, 1, 0)); back = (back - u * back.dot(u)).normalized(); kn = h + (u * ca + back * math.sqrt(max(0, 1 - ca * ca))) * l1
        R1 = (k0 - h0).rotation_difference(kn - h).to_matrix().to_4x4(); R2 = (a0 - k0).rotation_difference(a - kn).to_matrix().to_4x4()
        M["thigh." + sd] = Matrix.Translation(h) @ R1 @ Matrix.Translation(-h0) @ rest["thigh." + sd]; M["shank." + sd] = Matrix.Translation(kn) @ R2 @ Matrix.Translation(-k0) @ rest["shank." + sd]
        M["foot." + sd] = Matrix.Translation(a) @ rx(toes) @ Matrix.Translation(-a0) @ rest["foot." + sd]
    return M
def ease(a): return a * a * (3 - 2 * a)
def keys(T, K):      # K: [(time, value)], eased, closed
    for (a, u), (b, v) in zip(K, K[1:]):
        if a <= T <= b: return u + (v - u) * ease((T - a) / max(b - a, 1e-6))
    return K[-1][1]
def step(ph, stride, lift, stance):
    """A foot over one cycle: back along the ground at an even pace, then up and forward."""
    ph %= 1.0
    if ph < stance: return stride * (0.5 - ph / stance), 0.0, 0.0
    a = (ph - stance) / (1 - stance); return stride * (-0.5 + ease(a)), lift * math.sin(math.pi * a), 55 * math.sin(math.pi * min(a * 1.25, 1))
offs = {sd: feet[sd]["ankle"][0] - (feet["L"]["ankle"][0] + feet["R"]["ankle"][0]) / 2 for sd in "LR"}
MOVES = {}
Y = [(0, 0), (0.5, 0), (0.62, 38), (1.5, 38), (1.6, 14), (2.2, 14), (2.34, -42), (3.2, -42), (3.32, -20), (3.9, -20), (4.05, 0), (4.6, 0)]; N = [(0, 0), (1.5, 0), (1.62, -10), (2.2, -10), (2.34, 4), (3.9, 4), (4.05, 0), (4.6, 0)]
MOVES["idle"] = (4.6, lambda T: pose(bob=0.12 * math.sin(2 * math.pi * T / 4.6), yaw=keys(T, Y), neck=(keys(T, N), 0, -0.5 * keys(T, N))))
PK = [(0, 0), (0.45, 1), (1.0, 0.86), (1.12, 1.03), (1.26, 0.84), (1.6, 0.86), (1.72, 1.03), (1.85, 0.85), (2.0, 1.02), (2.14, 0.84), (2.7, 0.86), (3.2, 0.05), (4.3, 0), (4.4, 0)]; PY = [(0, 0), (1.3, 0), (1.45, 12), (2.2, 12), (2.7, -8), (3.2, -30), (3.9, -30), (4.05, 0), (4.4, 0)]
def peck(T):
    a = keys(T, PK); return pose(bob=-3.4 * a, pitch=39 * a, neck=(66 * a, 44 * a, -14 * a), yaw=keys(T, PY) * (1 - 0.6 * min(a, 1)), slide=1.0 * a)
MOVES["graze"] = (4.4, peck)
def gait(P, stride, lift, stance, bob, pitch, thrust, base):
    def go(T):
        ph = T / P; q = (ph * 2) % 1.0      # (two steps to a cycle; the head holds for 0.7 of a step, then goes forward in the rest)
        back = stride / stance / 2; hold = 0.72; sl = back * (0.5 - q / hold) if q < hold else back * (-0.5 + ease((q - hold) / (1 - hold))); sl *= thrust
        a = math.degrees(math.atan2(sl, 10.7)); L = {}
        for sd, o in (("L", 0.0), ("R", 0.5)): g, u, e = step(ph + o, stride, lift, stance); L[sd] = (g - offs[sd], u, e)
        return pose(bob=bob * math.cos(4 * math.pi * ph), pitch=pitch, sway=0.7 * math.sin(2 * math.pi * ph) * (bob != 0), neck=(base + a, 0, -base - a - pitch * 0.8), leg=L)
    return go
MOVES["walk"] = (0.8, gait(0.8, 12.0, 4.2, 0.62, 0.35, 3, 0.8, 0)); MOVES["run"] = (0.3667, gait(0.3667, 17.0, 5.0, 0.42, 0.7, 9, 0.12, 24))
print("HEN SPEED walk %.0f run %.0f cm/s" % (12.0 / (0.62 * 0.8), 17.0 / (0.42 * 0.3667)))
only(arm, me); FB = dict(use_selection=True, add_leaf_bones=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0)
bpy.ops.export_scene.fbx(filepath=OUT + me.name + ".fbx", object_types={"ARMATURE", "MESH"}, bake_anim=False, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False, **FB); print("BODY", len(me.data.polygons), "faces")
for p in arm.pose.bones: p.rotation_mode = "QUATERNION"
if LOOK:
    s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "TEXTURE"; s.view_settings.view_transform = "Standard"; s.world = bpy.data.worlds.new("w"); s.world.color = (0.5, 0.5, 0.5)
    cd = bpy.data.cameras.new("c"); cd.type = "ORTHO"; cd.ortho_scale = 58; cd.clip_end = 5000; co = bpy.data.objects.new("c", cd); s.collection.objects.link(co); s.camera = co
    g = bpy.data.meshes.new("g"); g.from_pydata([(-60, -60, 0), (60, -60, 0), (60, 60, 0), (-60, 60, 0)], [], [(0, 1, 2, 3)]); go_ = bpy.data.objects.new("g", g); s.collection.objects.link(go_)
    co.location = (400, -60, 45); co.rotation_euler = (Vector((0, -5, 17)) - co.location).to_track_quat("-Z", "Y").to_euler(); s.render.resolution_x, s.render.resolution_y = 420, 340
for move, (dur, fn) in MOVES.items():
    arm.animation_data_clear(); num = round(dur * FPS); prev = {}
    for i in range(num + 1):
        P = fn(dur * i / num)
        for p in arm.pose.bones:
            b = p.bone; bs = (rest[b.parent.name].inverted() @ rest[b.name]).inverted() @ (P[b.parent.name].inverted() @ P[b.name]) if b.parent else rest[b.name].inverted() @ P[b.name]
            l, r, _ = bs.decompose()
            if p.name in prev and prev[p.name].dot(r) < 0: r.negate()
            prev[p.name] = r.copy(); p.location, p.rotation_quaternion, p.scale = l, r, (1, 1, 1); p.keyframe_insert("location", frame=i); p.keyframe_insert("rotation_quaternion", frame=i)
    s.frame_start, s.frame_end = 0, num; only(arm)
    bpy.ops.export_scene.fbx(filepath=OUT + "A_ZS_Seal_hen_%s.fbx" % move, object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, **FB)
    print("MOVE", move, num, "frames")
    if LOOK:
        for k in range(5): s.frame_set(round(num * (k + 0.35) / 5)); s.render.filepath = OUT + "look_hen_%s_%d.png" % (move, k); bpy.ops.render.render(write_still=True)
