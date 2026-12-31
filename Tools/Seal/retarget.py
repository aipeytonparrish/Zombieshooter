# A clip Meshy put on a rigged character (from Higgsfield footage: video_to_motion + animate_model, ue5_mannequin names)
# onto the UE4 mannequin, as an animation FBX for the game, with an optional contact sheet on one of our bodies.
#   blender -b --factory-startup --python Tools/Seal/retarget.py -- --in clip_bare.glb --name A_ZS_Seal_X
#       [--start s] [--end s] [--inplace 0|1] [--yaw deg] [--smooth 1] [--loop 0.8,1.4] [--sheet SK_ZS_Seal_Assault] [--shots 8] [--view 0.75,-0.75,0.2]
import bpy, sys, os, math
from mathutils import Vector, Matrix, Quaternion
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:]
A = {"start": "0", "end": "999", "inplace": "0", "yaw": "", "smooth": "1", "sheet": "", "shots": "8", "view": "0.75,-0.75,0.2", "fingers": "0.45", "ground": "1", "hero": "0", "loop": ""}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
OUT = ROOT + "/Saved/Blender/SealAnims/"; os.makedirs(OUT + "sheet", exist_ok=True)
NAME = A["name"]; FPS = 30
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene; sc.render.fps = 24
bpy.ops.import_scene.gltf(filepath=A["in"])
src = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
# (Meshy names a rig's bones its own way unless asked for the mannequin's: both are taken.)
MESHY = {"Hips": "pelvis", "Spine02": "spine_01", "Spine01": "spine_02", "Spine": "spine_03", "neck": "neck_01", "Head": "head"}
for S_, s_ in (("Left", "l"), ("Right", "r")):
    for a_, b_ in (("Shoulder", "clavicle"), ("Arm", "upperarm"), ("ForeArm", "lowerarm"), ("Hand", "hand"), ("UpLeg", "thigh"), ("Leg", "calf"), ("Foot", "foot"), ("ToeBase", "ball")): MESHY[S_ + a_] = b_ + "_" + s_
if "Hips" in src.data.bones:
    for b_ in list(src.data.bones):
        if b_.name in MESHY: b_.name = MESHY[b_.name]
act = src.animation_data.action or bpy.data.actions[0]
f0, f1 = act.frame_range; dur = (f1 - f0) / 24.0
S0 = {b.name: src.matrix_world @ b.matrix_local for b in src.data.bones}
before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=ROOT + "/Saved/Blender/Deaths/Rifle_Idle.fbx", automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in bpy.data.objects if o not in before and o.type == "ARMATURE"][0]
sc.frame_set(1); bpy.context.view_layer.update()
AW = arm.matrix_world.copy(); AWi = AW.inverted()
par = {b.name: (b.parent.name if b.parent else None) for b in arm.data.bones}
R0 = {b.name: AW @ b.matrix_local for b in arm.data.bones}
FING = ("index", "middle", "ring", "pinky", "thumb")
grip = {n: (R0[par[n]].inverted() @ R0[n]).to_quaternion().slerp((arm.pose.bones[par[n]].matrix.inverted() @ arm.pose.bones[n].matrix).to_quaternion(), float(A["fingers"]))
        for n in par if n.startswith(FING)}
arm.animation_data_clear()
order = []
def walk(b):
    order.append(b.name)
    for c in b.children: walk(c)
for b in arm.data.bones:
    if b.parent is None: walk(b)
AIM = {"spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "neck_01", "neck_01": "head"}
for s in "lr":
    AIM.update({"clavicle_" + s: "upperarm_" + s, "upperarm_" + s: "lowerarm_" + s, "lowerarm_" + s: "hand_" + s,
                "thigh_" + s: "calf_" + s, "calf_" + s: "foot_" + s, "foot_" + s: "ball_" + s})
ALIGN = {}
for n in order:
    if n not in S0: continue
    q = Quaternion()
    k = n if n in AIM else (par[n] if n.startswith("hand") else None)      # (the hand turns with its forearm's correction)
    if k and AIM.get(k) in S0:
        q = (R0[AIM[k]].translation - R0[k].translation).rotation_difference(S0[AIM[k]].translation - S0[k].translation)
    ALIGN[n] = q.to_matrix() @ R0[n].to_3x3()
R0u_ = {n: Matrix.LocRotScale(m.translation, m.to_quaternion(), None) for n, m in R0.items()}
hipk = R0["pelvis"].translation.z / S0["pelvis"].translation.z
t0, t1 = float(A["start"]), min(float(A["end"]), dur)
N = int(round((t1 - t0) * FPS))
poses = []
for f in range(N + 1):
    x = f0 + (t0 + f / FPS) * 24.0
    sc.frame_set(int(math.floor(x)), subframe=x - math.floor(x))
    W = {n: (src.matrix_world @ src.pose.bones[n].matrix) for n in ALIGN}
    poses.append(({n: (W[n].to_3x3() @ S0[n].to_3x3().inverted() @ ALIGN[n]).to_quaternion() for n in ALIGN}, W["pelvis"].translation.copy()))
# start facing -Y at the origin
def heading(p):
    v = p["thigh_l"] if False else None
Rq = poses[0][0]["pelvis"].to_matrix() @ R0["pelvis"].to_3x3().inverted()
fwd = Rq @ Vector((0, -1, 0)); yaw = math.atan2(fwd.x, -fwd.y) if A["yaw"] == "" else -math.radians(float(A["yaw"]))
Z = Matrix.Rotation(-yaw, 3, "Z"); zq = Z.to_quaternion(); org = poses[0][1].copy()
P = []
for q, loc in poses:
    l = Z @ Vector((loc.x - org.x, loc.y - org.y, 0)); l.z = loc.z
    P.append(({n: zq @ v for n, v in q.items()}, l * hipk))
for _ in range(int(A["smooth"])):           # a light 1-2-1 over the capture's jitter
    Q = [P[0]]
    for i in range(1, len(P) - 1):
        o = {}
        for n, v in P[i][0].items():
            a, c = P[i - 1][0][n].copy(), P[i + 1][0][n].copy()
            if a.dot(v) < 0: a.negate()
            if c.dot(v) < 0: c.negate()
            o[n] = (a * 0.25 + v * 0.5 + c * 0.25).normalized()
        Q.append((o, P[i - 1][1] * 0.25 + P[i][1] * 0.5 + P[i + 1][1] * 0.25))
    Q.append(P[-1]); P = Q
# --loop 0.7,1.6: a walk or a run cut to one whole stride (or two), its length between these seconds: where the film comes back to
# the same pose going the same way; the little that is left over is spread along it, so it goes round without a hitch.
if A["loop"]:
    lo, hi = [int(round(float(x) * FPS)) for x in A["loop"].split(",")]; KEYS = ["thigh_l", "thigh_r", "calf_l", "calf_r", "foot_l", "foot_r", "spine_01", "spine_03", "upperarm_l", "upperarm_r"]
    ang = lambda a, b: 2 * math.degrees(math.acos(min(1.0, abs(a.dot(b)))))
    def gap(i, j): return sum((1.0 if k < 4 else 0.5) * (ang(P[i][0][n], P[j][0][n]) + 0.5 * ang(P[i + 1][0][n] @ P[i][0][n].inverted(), P[j + 1][0][n] @ P[j][0][n].inverted())) for k, n in enumerate(KEYS))
    c, i0, i1 = min((gap(i, j), i, j) for i in range(2, len(P) - lo - 2) for j in range(i + lo, min(i + hi, len(P) - 2) + 1)); n = i1 - i0
    drift = (P[i1][1] - P[i0][1]) / n; Q = []
    for k in range(n + 1):
        u = k / n; o = {}
        for b_ in P[i0][0]:
            d = P[i0][0][b_] @ P[i1][0][b_].inverted()
            if d.w < 0: d.negate()
            o[b_] = Quaternion().slerp(d, u) @ P[i0 + k][0][b_]      # (at the end he is where he began)
        l = P[i0 + k][1] - P[i0][1]; l.z = P[i0 + k][1].z - (P[i1][1].z - P[i0][1].z) * u; Q.append((o, l))
    P = Q; N = n; print("LOOP %s frames %d..%d (%.2f s), %.0f degrees left over in all, travel %.2f m/s" % (NAME, i0, i1, n / FPS, c, math.hypot(drift.x, drift.y) * FPS), flush=True)
# --hero N: the menu's portrait. A capture made from one camera stands hunched on bent knees, so only its life is kept (the
# breath, the sway: --hero is its gain); the stance is set here: weight on the right leg, feet planted, chest up, head level,
# and he looks about slowly. 24 s, ends as it starts.
if float(A["hero"]) > 0:
    gain = float(A["hero"]); LEN = 24.0; rz = lambda d: Quaternion((0, 0, 1), math.radians(d)); rx = lambda d: Quaternion((1, 0, 0), math.radians(d)); ry = lambda d: Quaternion((0, 1, 0), math.radians(d))
    # (he faces -Y, his left is +X. rx+: bends forward... a turn about X that takes -Y down; ry+: his left side down; rz+: turns to his left)
    mean = {}
    for n in P[0][0]:
        a = [P[i][0][n].copy() for i in range(len(P))]
        for x in a:
            if x.dot(a[0]) < 0: x.negate()
        q = Quaternion((sum(x.w for x in a), sum(x.x for x in a), sum(x.y for x in a), sum(x.z for x in a))); q.normalize(); mean[n] = q
    r0 = {n: R0[n].to_quaternion() for n in R0}
    def keys(t, k):      # eased between (time, value) points
        for (a, x), (b, y) in zip(k, k[1:]):
            if a <= t <= b: u = (t - a) / (b - a); u = u * u * u * (u * (6 * u - 15) + 10); return x + (y - x) * u
        return k[-1][1]
    LOOK = [(0, 0), (4.6, 0), (6.0, 34), (10.2, 38), (11.6, 0), (15.4, 0), (16.6, -14), (19.0, -14), (20.4, 0), (24, 0)]
    NOD = [(0, 0), (4.6, 0), (6.0, -2.0), (10.2, -2.0), (11.6, 1.5), (13.0, 0), (24, 0)]
    TILT = {"pelvis": (-3.0, 4.0, 0.0), "spine_01": (-1.0, 1.0, 0.0), "spine_02": (0.0, -1.5, 0.0), "spine_03": (1.0, -2.5, 0.0), "neck_01": (6.0, -1.0, -8.0), "head": (3.0, 1.0, -17.0)}      # forward, to his left, turn
    SHARE = {"spine_03": 0.10, "neck_01": 0.45, "head": 1.0}
    ARM = {"clavicle_r": (-0.97, 0.05, 0.03), "clavicle_l": (0.97, 0.0, 0.05), "upperarm_r": (-0.34, 0.20, -0.92), "lowerarm_r": (0.42, -0.80, -0.18), "upperarm_l": (0.30, -0.22, -0.93), "lowerarm_l": (-0.16, -0.86, -0.34)}
    FOOT = {"r": (Vector((-0.125, 0.03, 0)), -14.0), "l": (Vector((0.175, -0.10, 0)), 24.0)}
    src_n = len(P); Q = []; hipz = R0["pelvis"].translation.z; leg = {s: ((R0["calf_" + s].translation - R0["thigh_" + s].translation).length, (R0["foot_" + s].translation - R0["calf_" + s].translation).length) for s in "lr"}
    def frame(d, f): d = d.normalized(); g = (f - d * f.dot(d)).normalized(); return Matrix((d, g, d.cross(g))).transposed()
    for f in range(int(LEN * FPS) + 1):
        t = f / FPS; u = 0.5 - 0.5 * math.cos(2 * math.pi * 3 * t / LEN); si = u * (src_n - 1); i0 = int(si); i1 = min(i0 + 1, src_n - 1)      # (the film there and back, three times)
        br = math.sin(2 * math.pi * t / 4.0); sw = math.sin(2 * math.pi * t / 12.0); look, nod = keys(t, LOOK), keys(t, NOD); q = {}
        for n in mean:
            a, b = P[i0][0][n].copy(), P[i1][0][n].copy()
            if b.dot(a) < 0: b.negate()
            d = a.slerp(b, si - i0) @ mean[n].inverted()
            if d.w < 0: d.negate()
            d = Quaternion().slerp(d, gain)
            if d.angle > math.radians(3.5): d = Quaternion(d.axis, math.radians(3.5) + 0.0)
            if n in TILT:
                fw, lf, tn = TILT[n]; tn += SHARE.get(n, 0) * look; fw += nod * (1.0 if n == "head" else 0.5 if n == "neck_01" else 0)
                if n == "spine_03": fw -= 0.7 * br
                if n in ("spine_01", "pelvis"): lf += 0.35 * sw
                q[n] = d @ rz(tn) @ ry(lf) @ rx(fw) @ r0[n]
            elif n in ARM:
                k = AIM[n]; cur = (mean[n].to_matrix() @ (R0[n].inverted() @ R0[k]).translation).normalized(); q[n] = d @ cur.rotation_difference(Vector(ARM[n])) @ mean[n]
                if n.startswith("clavicle"): q[n] = ry(0.6 * br * (1 if n.endswith("r") else -1)) @ q[n]
            elif n.startswith("hand"): k = par[n]; q[n] = d @ (q[k] @ mean[k].inverted()) @ mean[n] if k in q else mean[n]
        pel = Vector((-0.045 + 0.006 * sw, 0.0, 0.0)); pm = q["pelvis"].to_matrix().to_4x4(); pm.translation = pel
        off = (pm @ (R0u_["pelvis"].inverted() @ R0u_["thigh_r"])).translation; ax_, ay_ = FOOT["r"][0].x - off.x, FOOT["r"][0].y - off.y      # (as high as the standing leg reaches, a hair short of locked)
        pel.z = R0["foot_r"].translation.z + 0.004 + math.sqrt((sum(leg["r"]) * 0.9975) ** 2 - ax_ * ax_ - ay_ * ay_) - off.z; pm.translation = pel
        for s in "lr":
            hip = (pm @ (R0u_["pelvis"].inverted() @ R0u_["thigh_" + s])).translation; at, yw = FOOT[s]; ank = Vector((at.x, at.y, R0["foot_" + s].translation.z + 0.004)); toe = rz(yw) @ Vector((0, -1, 0)); a, b = leg[s]
            v = ank - hip; L = min(v.length, (a + b) * 0.9985); vd = v.normalized(); x = (a * a - b * b + L * L) / (2 * L); h = math.sqrt(max(a * a - x * x, 0)); side = (toe - vd * toe.dot(vd)).normalized(); knee = hip + vd * x + side * h
            for bn, d0, d1 in (("thigh_" + s, R0["calf_" + s].translation - R0["thigh_" + s].translation, knee - hip), ("calf_" + s, R0["foot_" + s].translation - R0["calf_" + s].translation, ank - knee)):
                fr = Vector((0, -1, 0)); fr = (rz(8.0 if s == "l" else -8.0) @ fr); q[bn] = (frame(d1, toe) @ frame(d0, fr).inverted()).to_quaternion() @ r0[bn]
            base = R0["ball_" + s].translation - R0["foot_" + s].translation; own = math.degrees(math.atan2(base.x, -base.y))
            for bn in ("foot_" + s, "ball_" + s): q[bn] = rz(yw - own) @ r0[bn]
        Q.append((q, pel))
    P = Q; N = len(P) - 1; dur = LEN; A["ground"] = "0"
# the ground: a camera-made capture floats or sinks by a few cm. Each frame's lowest part (joint less its flesh) is laid on
# the floor, slowly, and never pulled down out of a jump (--ground 0: not at all; 2: at once, for a man lying down)
RAD = {"ball_l": 0.02, "ball_r": 0.02, "foot_l": 0.075, "foot_r": 0.075, "calf_l": 0.06, "calf_r": 0.06, "pelvis": 0.12, "spine_02": 0.13,
       "spine_03": 0.14, "head": 0.09, "hand_l": 0.03, "hand_r": 0.03, "lowerarm_l": 0.045, "lowerarm_r": 0.045, "upperarm_l": 0.07, "upperarm_r": 0.07}
def fix_ground(P, LOW):
    n = len(P); w = 3 if A["ground"] == "2" else 5
    off = [-x for x in LOW]
    sm = [sum(off[max(0, i - w):i + w + 1]) / len(off[max(0, i - w):i + w + 1]) for i in range(n)]
    return [(q, l + Vector((0, 0, sm[i]))) for i, (q, l) in enumerate(P)]
sc.render.fps = FPS
na = bpy.data.actions.new(NAME); arm.animation_data_create(); arm.animation_data.action = na
LOC = {n: (R0[par[n]].inverted() @ R0[n]) for n in order if par[n]}
prev = {}
def setpose(target, M):
    for n in order:
        pb = target.pose.bones[n]; b = target.data.bones[n]
        loc = b.matrix_local if b.parent is None else b.parent.matrix_local.inverted() @ b.matrix_local
        pose_l = M[n] if b.parent is None else M[par[n]].inverted() @ M[n]
        basis = loc.inverted() @ pose_l
        pb.rotation_mode = "QUATERNION"; q = basis.to_quaternion()
        if n in prev and prev[n].dot(q) < 0: q.negate()
        prev[n] = q; pb.rotation_quaternion = q; pb.location = basis.translation
def build(q, pel, restM, locz=1.0):
    M = {}
    for n in order:
        p = par[n]
        if n == "pelvis":
            m = q[n].to_matrix().to_4x4(); l = pel.copy()
            if A["inplace"] == "1": l.x = l.y = 0
            m.translation = l * locz
        elif p is None: m = restM[n].copy()
        else:
            m = M[p] @ (restM[p].inverted() @ restM[n])
            if n in q: r = q[n].to_matrix().to_4x4()
            elif n in grip: r = (M[p].to_quaternion() @ grip[n]).to_matrix().to_4x4()
            else: r = None
            if r is not None: r.translation = m.translation; m = r
        M[n] = m
    for s in "lr":
        if "ik_foot_" + s in M: M["ik_foot_" + s] = M["foot_" + s].copy()
    for n, k in (("ik_hand_gun", "hand_r"), ("ik_hand_r", "hand_r"), ("ik_hand_l", "hand_l")):
        if n in M: M[n] = M[k].copy()
    return M
UNIT = AW.to_scale().x
def norm(M):                                 # world, unscaled rotation -> armature space
    out = {}
    for n, m in M.items():
        r = (AW.to_quaternion().inverted() @ m.to_quaternion()).to_matrix().to_4x4(); r.translation = AWi @ m.translation; out[n] = r
    return out
R0u = {n: Matrix.LocRotScale(m.translation, m.to_quaternion(), None) for n, m in R0.items()}
def low_of(q, pel):
    M = build(q, pel, R0u); return min(M[n].translation.z - r for n, r in RAD.items())
if A["ground"] != "0":
    P = fix_ground(P, [low_of(q, l) for q, l in P])
lowest = []
for f, (q, pel) in enumerate(P):
    M = build(q, pel, R0u); lowest.append(min(M["foot_l"].translation.z, M["foot_r"].translation.z, M["ball_l"].translation.z, M["ball_r"].translation.z))
    setpose(arm, norm(M))
    for pb in arm.pose.bones:
        pb.keyframe_insert("location", frame=f + 1); pb.keyframe_insert("rotation_quaternion", frame=f + 1)
sc.frame_start, sc.frame_end = 1, N + 1
bpy.ops.object.select_all(action="DESELECT"); arm.select_set(True); bpy.context.view_layer.objects.active = arm
arm.name = "root" if arm.name == "root" else arm.name
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE"}, add_leaf_bones=False, bake_anim=True,
                         bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                         bake_anim_simplify_factor=0.0, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0)
print("RETARGET %s %.2fs of %.2f, travel (%.2f, %.2f) m, pelvis z %.2f -> %.2f, lowest foot %.3f..%.3f" % (NAME, N / FPS, dur, P[-1][1].x, P[-1][1].y, P[0][1].z, P[-1][1].z, min(lowest), max(lowest)), flush=True)
if A["sheet"]:
    n0 = A["sheet"]
    with bpy.data.libraries.load(ROOT + "/Saved/Blender/Meshy/%s/%s.blend" % (n0, n0)) as (a, b): b.objects = list(a.objects)
    for o in b.objects:
        if o and o.name not in sc.collection.all_objects: sc.collection.objects.link(o)
    body = [o for o in b.objects if o and o.type == "ARMATURE"][0]; bpy.context.view_layer.update()
    for o in bpy.data.objects:
        if o.type == "MESH" and o.parent != body: o.hide_render = True
    BW = {x.name: body.matrix_world @ x.matrix_local for x in body.data.bones}
    BU = {n: Matrix.LocRotScale(m.translation, m.to_quaternion(), None) for n, m in BW.items()}
    kz = BU["pelvis"].translation.z / R0["pelvis"].translation.z
    bpy.ops.mesh.primitive_plane_add(size=30); bpy.context.active_object.color = (0.35, 0.33, 0.3, 1)
    sc.render.engine = "BLENDER_WORKBENCH"; sh = sc.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"; sh.show_shadows = True; sh.show_cavity = True
    sc.render.resolution_x, sc.render.resolution_y = 420, 480
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 2.5
    dv = Vector([float(x) for x in A["view"].split(",")]).normalized(); prev.clear(); n = int(A["shots"])
    for i in range(n):
        f = round(i * N / (n - 1)); q, pel = P[f]
        # Unreal plays the clip's own local rotations on this body's own bones
        ref = build(q, pel, R0u); M = {}
        for b_ in order:
            p = par[b_]
            if b_ == "pelvis": m = ref[b_].copy(); m.translation = m.translation * kz
            elif p is None: m = BU[b_].copy()
            else:
                m = M[p] @ (ref[p].inverted() @ ref[b_]).to_quaternion().to_matrix().to_4x4()
                m.translation = M[p] @ (BU[p].inverted() @ BU[b_]).translation
            M[b_] = m
        setpose(body, norm(M)); bpy.context.view_layer.update()
        c = Vector((M["pelvis"].translation.x, M["pelvis"].translation.y, 0.9)); cam.location = c + dv * 8; cam.rotation_euler = (-dv).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = OUT + "sheet/%s_%02d.png" % (NAME, i); bpy.ops.render.render(write_still=True)
        if A["hero"] != "0" and i == 0:
            for k_, v_ in (("f", (0, -1, 0.02)), ("r", (-1, 0, 0.02)), ("l", (1, 0, 0.02)), ("b", (0, 1, 0.02))):
                dv_ = Vector(v_).normalized(); cam.location = c + dv_ * 8; cam.rotation_euler = (-dv_).to_track_quat("-Z", "Y").to_euler(); sc.render.filepath = OUT + "sheet/%s_%s.png" % (NAME, k_); bpy.ops.render.render(write_still=True)
