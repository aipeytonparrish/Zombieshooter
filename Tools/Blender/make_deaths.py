# Builds collapse death clips on the UE4 mannequin skeleton from the rifle idle's first frame.
# The clip drives the buckle (knees give, hips drop, torso and head slump, arms go limp); in the game the body is
# handed to the ragdoll part-way through, so physics finishes the fall onto whatever is there.
# Run: blender -b --factory-startup --python Tools/Blender/make_deaths.py
# Needs Saved/Blender/Deaths/Rifle_Idle.fbx (Tools/Import/import_deaths.py "export" writes it from the RifleAnimsetPro
# idle); writes A_ZS_Death_*.fbx beside it for Tools/Import/import_deaths.py to bring into /Game/ZS_Imported/Animations/Deaths.
import bpy, math, os
from mathutils import Vector, Quaternion, Matrix
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Saved", "Blender", "Deaths").replace("\\", "/") + "/"
FPS = 30
UP = Vector((0, 0, 1))
FWD = Vector((0, -1, 0))    # the UE4 mannequin faces -Y once imported (its left hand and left foot are out that way)
RIGHT = Vector((-1, 0, 0))  # and its left side is +X (thigh_l sits at +X of thigh_r)

def ease(t): t = max(0.0, min(1.0, t)); return t * t * (3 - 2 * t)
def ramp(t, a, b): return ease((t - a) / max(b - a, 1e-6))
def fall(t, a, b): t = max(0.0, min(1.0, (t - a) / max(b - a, 1e-6))); return t * t   # accelerating, as a drop is

VARIANTS = {
    # name: length s, pelvis drop cm, pelvis forward cm (+ = the way he faces), torso pitch deg (+ = forward),
    #       yaw deg (+ = turns to his left), roll deg (+ = leans to his right), head snap back deg, head final pitch
    # (The hips end ahead of the knees (or behind them, falling back), so when the ragdoll takes over he tips flat
    # instead of staying folded on his knees with his rear up - the "prayer pose" a review caught on the first cut.)
    "A_ZS_Death_CrumpleFwd":   dict(T=1.05, drop=40, fwd=26, pitch=50, yaw=0,   roll=4,   snap=18, headp=45, knee_bias=0.0),
    "A_ZS_Death_CrumpleBack":  dict(T=1.10, drop=38, fwd=-24, pitch=-34, yaw=0,  roll=-3, snap=26, headp=-14, knee_bias=0.0),
    "A_ZS_Death_TwistLeft":    dict(T=1.00, drop=40, fwd=14, pitch=28, yaw=38,  roll=-22, snap=12, headp=30, knee_bias=0.35),
    "A_ZS_Death_TwistRight":   dict(T=1.00, drop=40, fwd=14, pitch=28, yaw=-38, roll=22,  snap=12, headp=30, knee_bias=-0.35),
}

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=OUT + "Rifle_Idle.fbx", automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in bpy.context.scene.objects if o.type == 'ARMATURE'][0]
scene = bpy.context.scene
scene.frame_set(1)
for pb in arm.pose.bones:
    pb.rotation_mode = 'QUATERNION'
base = {pb.name: pb.matrix_basis.copy() for pb in arm.pose.bones}
idle_action = arm.animation_data.action
PB = arm.pose.bones
def upd(): bpy.context.view_layer.update()
def H(n): return PB[n].head.copy()
def rot_about(n, q, pivot=None):
    pb = PB[n]
    p = pivot if pivot is not None else pb.head.copy()
    pb.matrix = Matrix.Translation(p) @ q.to_matrix().to_4x4() @ Matrix.Translation(-p) @ pb.matrix
    upd()
def aim(n, child, target_dir, w=1.0):
    v = H(child) - H(n)
    if v.length < 1e-4 or target_dir.length < 1e-4: return
    q = v.rotation_difference(target_dir.normalized())
    rot_about(n, Quaternion().slerp(q, w))
def leg(side, ankle_t, bend_dir, w_new=1.0):
    th, ca, ft = 'thigh_' + side, 'calf_' + side, 'foot_' + side
    foot_rot = PB[ft].matrix.to_3x3().copy()
    hip, knee, ank = H(th), H(ca), H(ft)
    L1, L2 = (knee - hip).length, (ank - knee).length
    d = ankle_t - hip
    D = min(d.length, L1 + L2 - 0.05)
    dn = d.normalized()
    a = math.acos(max(-1.0, min(1.0, (L1 * L1 + D * D - L2 * L2) / (2 * L1 * D))))
    b = bend_dir - dn * bend_dir.dot(dn); b.normalize()
    # (from the knee's own standing bend into the collapse's, so the first frame is the standing pose)
    o = BEND0[side] - dn * BEND0[side].dot(dn)
    if o.length > 1e-3:
        o.normalize(); b = (o.lerp(b, w_new)).normalized()
    knee_t = hip + dn * (math.cos(a) * L1) + b * (math.sin(a) * L1)
    aim(th, ca, knee_t - hip)
    aim(ca, ft, ankle_t - H(ca))
    # the foot keeps its own angle to the ground until the knee nears it, then lets the toes turn under
    m = PB[ft].matrix.copy()
    PB[ft].matrix = Matrix.Translation(m.to_translation()) @ foot_rot.to_4x4()
    upd()

# the standing pose's own numbers
for n, m in base.items(): PB[n].matrix_basis = m
upd()
ANK = {s: H('foot_' + s) for s in ('l', 'r')}
BEND0 = {}
for s_ in ('l', 'r'):
    hip_, knee_, ank_ = H('thigh_' + s_), H('calf_' + s_), H('foot_' + s_)
    dn_ = (ank_ - hip_).normalized()
    BEND0[s_] = (knee_ - hip_) - dn_ * (knee_ - hip_).dot(dn_)
report = open(OUT + "deaths_report.txt", "w")
H0 = H('head')
K0 = {'l': H('calf_l'), 'r': H('calf_r')}
made = []
for name, P in VARIANTS.items():
    act = bpy.data.actions.new(name)
    arm.animation_data.action = act
    N = int(round(P['T'] * FPS))
    for f in range(N + 1):
        t = f / FPS
        for n, m in base.items(): PB[n].matrix_basis = m
        upd()
        # 1) the hit: the head snaps back and the shoulders jolt in the first tenth of a second
        snap = ramp(t, 0.0, 0.09) * (1.0 - ramp(t, 0.12, 0.35))
        # 2) the legs give: hips drop like a weight, slow at first
        g = fall(t, 0.06, P['T'] * 0.78)
        # 3) the torso and head follow the hips
        s = ramp(t, 0.10, P['T'] * 0.95)
        pel = 'pelvis'
        PB[pel].matrix = Matrix.Translation(Vector((0, 0, -P['drop'] * g)) + FWD * (P['fwd'] * s)) @ PB[pel].matrix
        upd()
        q = Quaternion(UP, math.radians(P['yaw'] * s)) @ Quaternion(FWD, math.radians(P['roll'] * s)) @ Quaternion(RIGHT, math.radians(-P['pitch'] * 0.45 * s))
        rot_about(pel, q)
        # legs: ankles stay where they stood; the knees go forward (and to one side for the twists)
        for side, sgn in (('l', -1.0), ('r', 1.0)):
            yawq = Quaternion(UP, math.radians(P['yaw'] * s * 0.5))
            bend = (yawq @ FWD) + RIGHT * (sgn * 0.25 + P['knee_bias'] * (1 if side == 'r' else -1) * -0.6)
            lift = 0.0
            # the outer foot of a twist slides and rolls a little as the weight leaves it
            ank = ANK[side] + (yawq @ FWD) * (6.0 * s * (1 if (P['yaw'] > 0) == (side == 'r') else 0))
            leg(side, ank, bend, s)
        # spine: curls forward (or arches back), a share on each segment
        for sp, share in (('spine_01', 0.25), ('spine_02', 0.30), ('spine_03', 0.25)):
            rot_about(sp, Quaternion(RIGHT, math.radians(-P['pitch'] * share * s)) @ Quaternion(UP, math.radians(P['yaw'] * 0.15 * s)))
        # head: the snap, then it falls with the body
        hp = -P['snap'] * snap + P['headp'] * s
        rot_about('neck_01', Quaternion(RIGHT, math.radians(-hp * 0.45)))
        rot_about('head', Quaternion(RIGHT, math.radians(-hp * 0.55)) @ Quaternion(FWD, math.radians(P['roll'] * 0.6 * s)))
        # arms: the rifle is gone; upper arms fall to hang by the body, forearms straighten part-way
        hang = ramp(t, 0.04, 0.55)
        for side, sgn in (('l', -1.0), ('r', 1.0)):
            down = (-UP + FWD * 0.35 + RIGHT * sgn * 0.25)
            aim('upperarm_' + side, 'lowerarm_' + side, down, 0.85 * hang)
            aim('lowerarm_' + side, 'hand_' + side, (-UP + FWD * 0.55), 0.6 * hang)
        # key it
        for pb in PB:
            pb.keyframe_insert('location', frame=f + 1, group=pb.name)
            pb.keyframe_insert('rotation_quaternion', frame=f + 1, group=pb.name)
        if f % 6 == 0 or f == N:
            hd, pv = H('head'), H('pelvis')
            kl, kr = H('calf_l'), H('calf_r')
            report.write("%s f%02d t=%.2f pelvis z=%.1f head z=%.1f fwd=%.1f right=%.1f | knee_l z=%.1f fwd=%.1f | knee_r z=%.1f fwd=%.1f | ank_l z=%.1f\n" % (
                name, f, t, pv.z, hd.z, (hd - H0).dot(FWD), (hd - H0).dot(RIGHT), kl.z, (kl - K0['l']).dot(FWD), kr.z, (kr - K0['r']).dot(FWD), H('foot_l').z))
    made.append((name, act))

# export each clip alone
for name, act in made:
    arm.animation_data.action = act
    scene.frame_start = 1
    scene.frame_end = int(act.frame_range[1])
    scene.render.fps = FPS
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={'ARMATURE'}, add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, use_armature_deform_only=False,
                             apply_unit_scale=True, global_scale=1.0)
    report.write("exported %s (%d frames)\n" % (name, scene.frame_end))
report.close()
