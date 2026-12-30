# A clip Meshy put on a rigged character (from Higgsfield footage: video_to_motion + animate_model, ue5_mannequin names)
# onto the UE4 mannequin, as an animation FBX for the game, with an optional contact sheet on one of our bodies.
#   blender -b --factory-startup --python Tools/Seal/retarget.py -- --in clip_bare.glb --name A_ZS_Seal_X
#       [--start s] [--end s] [--inplace 0|1] [--yaw deg] [--smooth 1] [--sheet SK_ZS_Seal_Assault] [--shots 8] [--view 0.75,-0.75,0.2]
import bpy, sys, os, math
from mathutils import Vector, Matrix, Quaternion
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:]
A = {"start": "0", "end": "999", "inplace": "0", "yaw": "", "smooth": "1", "sheet": "", "shots": "8", "view": "0.75,-0.75,0.2", "fingers": "0.45", "ground": "1"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
OUT = ROOT + "/Saved/Blender/SealAnims/"; os.makedirs(OUT + "sheet", exist_ok=True)
NAME = A["name"]; FPS = 30
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene; sc.render.fps = 24
bpy.ops.import_scene.gltf(filepath=A["in"])
src = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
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
