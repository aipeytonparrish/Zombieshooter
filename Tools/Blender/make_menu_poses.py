# Relaxed poses for the front end (the men waiting at the drop zone), on the UE4 mannequin skeleton, from the rifle
# idle's first frame. The rifle idle is a bladed shooting stance (hips and shoulders turned 65 degrees, knees bent):
# these square the man up to the front, then stand him at ease, sit him on a crate, or put him on one knee, each a
# slow breathing loop. The game puts the gun in his hands (both hands pinned to it by IK), so the arms here only
# need to start near where they end up.
# Run: blender -b --factory-startup --python Tools/Blender/make_menu_poses.py
# Needs Saved/Blender/Deaths/Rifle_Idle.fbx (Tools/Import/import_deaths.py "export"); writes A_ZS_Menu_*.fbx to
# Saved/Blender/Menu for Tools/Import/import_menu_poses.py to bring into /Game/ZS_Imported/Animations/Menu.
import bpy, math, os
from mathutils import Vector, Quaternion, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "Saved", "Blender", "Deaths", "Rifle_Idle.fbx").replace("\\", "/")
OUT = os.path.join(ROOT, "Saved", "Blender", "Menu").replace("\\", "/") + "/"
os.makedirs(OUT, exist_ok=True)
FPS = 30
UP = Vector((0, 0, 1))
FWD = Vector((0, -1, 0))    # the UE4 mannequin faces -Y once imported
RIGHT = Vector((-1, 0, 0))  # and its left side is +X

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC, automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in bpy.context.scene.objects if o.type == 'ARMATURE'][0]
scene = bpy.context.scene
scene.frame_set(1)
for pb in arm.pose.bones:
    pb.rotation_mode = 'QUATERNION'
base = {pb.name: pb.matrix_basis.copy() for pb in arm.pose.bones}
PB = arm.pose.bones
def upd(): bpy.context.view_layer.update()
def H(n): return PB[n].head.copy()
def T(n): return PB[n].tail.copy()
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
def flat(v): return Vector((v.x, v.y, 0.0))
def yaw_of(v): return math.degrees(math.atan2(v.y, v.x))
def reset():
    for n, m in base.items(): PB[n].matrix_basis = m
    upd()

reset()
L1 = (H('calf_l') - H('thigh_l')).length
L2 = (H('foot_l') - H('calf_l')).length
A0Z = 0.5 * (H('foot_l').z + H('foot_r').z)   # the ankles' height off the ground, standing
# The stance's turn (shoulders and hips are both about 65 degrees off square).
TURN = -yaw_of(H('upperarm_l') - H('upperarm_r'))
FOOT0 = {s: PB['foot_' + s].matrix.to_3x3().copy() for s in ('l', 'r')}
TOE0 = {s: yaw_of(flat(H('ball_' + s) - H('foot_' + s))) for s in ('l', 'r')}

def leg(side, ankle_t, bend_dir, toe_yaw, toe_pitch=0.0):
    """Two-bone leg to put the ankle at ankle_t, the knee out along bend_dir; the foot's toes turned to toe_yaw
    (degrees, the way the foot points seen from above) and pitched toe_pitch (+ = toes down)."""
    th, ca, ft = 'thigh_' + side, 'calf_' + side, 'foot_' + side
    hip = H(th)
    d = ankle_t - hip
    D = min(d.length, L1 + L2 - 0.3)
    dn = d.normalized()
    a = math.acos(max(-1.0, min(1.0, (L1 * L1 + D * D - L2 * L2) / (2 * L1 * D))))
    b = bend_dir - dn * bend_dir.dot(dn); b.normalize()
    knee_t = hip + dn * (math.cos(a) * L1) + b * (math.sin(a) * L1)
    aim(th, ca, knee_t - hip)
    aim(ca, ft, ankle_t - H(ca))
    # The foot: its standing turn, swung round to toe_yaw, then pitched about its own side axis.
    q = Quaternion(UP, math.radians(toe_yaw - TOE0[side]))
    rot = q.to_matrix() @ FOOT0[side]
    toe = (q @ Vector((math.cos(math.radians(TOE0[side])), math.sin(math.radians(TOE0[side])), 0.0)))
    side_axis = toe.cross(UP).normalized()
    rot = Quaternion(side_axis, math.radians(-toe_pitch)).to_matrix() @ rot
    m = PB[ft].matrix.copy()
    PB[ft].matrix = Matrix.Translation(m.to_translation()) @ rot.to_4x4()
    upd()

def lean_to(fwd_deg, side_deg, shares=(0.35, 0.35, 0.30)):
    """Turn the spine so the line from the pelvis to the neck leans fwd_deg forward and side_deg to his right."""
    for _ in range(3):
        v = H('neck_01') - H('pelvis')
        want = Quaternion(RIGHT, math.radians(-fwd_deg)) @ Quaternion(FWD, math.radians(side_deg)) @ UP
        q = v.rotation_difference(want * v.length)
        for sp, s in zip(('spine_01', 'spine_02', 'spine_03'), shares):
            rot_about(sp, Quaternion().slerp(q, s))

def square_up():
    """Hips and shoulders square to the front (the rifle stance is bladed), the gaze brought back ahead."""
    rot_about('pelvis', Quaternion(UP, math.radians(TURN)))
    # whatever twist is left between hips and shoulders comes out of the spine
    rest = -yaw_of(H('upperarm_l') - H('upperarm_r'))
    for sp in ('spine_01', 'spine_02', 'spine_03'):
        rot_about(sp, Quaternion(UP, math.radians(rest / 3.0)))
    # the head was looking down the rifle (ahead): turned with the body, it now looks off to his left
    rot_about('neck_01', Quaternion(UP, math.radians(-TURN * 0.45)))
    rot_about('head', Quaternion(UP, math.radians(-TURN * 0.55)))

def pelvis_move(delta, pitch=0.0, roll=0.0):
    PB['pelvis'].matrix = Matrix.Translation(delta) @ PB['pelvis'].matrix
    upd()
    if pitch or roll:
        rot_about('pelvis', Quaternion(RIGHT, math.radians(-pitch)) @ Quaternion(FWD, math.radians(roll)))

def look(yaw=0.0, pitch=0.0):
    rot_about('neck_01', Quaternion(UP, math.radians(yaw * 0.4)) @ Quaternion(RIGHT, math.radians(-pitch * 0.4)))
    rot_about('head', Quaternion(UP, math.radians(yaw * 0.6)) @ Quaternion(RIGHT, math.radians(-pitch * 0.6)))

def breathe(t, loop, depth=1.0):
    """The chest rising and falling (one breath in loop/ (rounded) seconds), and the shoulders with it."""
    n = max(1, round(loop / 4.2))
    b = math.sin(2 * math.pi * n * t / loop)
    rot_about('spine_03', Quaternion(RIGHT, math.radians(0.9 * depth * b)))
    return b

def hips_height_for(ankle_z, reach):
    """How far to raise the pelvis so the hips stand reach (cm) above the ankles."""
    hz = 0.5 * (H('thigh_l').z + H('thigh_r').z)
    return (ankle_z + reach) - hz

# ---------------------------------------------------------------------------------------------------------------
def pose_at_ease(t, loop, mirror=False):
    """Standing easy: square to the front, feet under the shoulders, knees all but straight, his weight on one leg."""
    reset()
    square_up()
    s = -1.0 if mirror else 1.0
    sway = math.sin(2 * math.pi * t / loop)          # the weight drifting a little between the feet
    shift = RIGHT * (2.5 * s + 0.8 * sway)
    pelvis_move(Vector((0, 0, 0)) + shift, pitch=1.5, roll=2.5 * s)
    hl, hr = H('thigh_l'), H('thigh_r')
    al = Vector((hl.x + 2.0, hl.y - 4.0, A0Z))
    ar = Vector((hr.x - 3.0, hr.y + 3.0, A0Z))
    pelvis_move(Vector((0, 0, hips_height_for(A0Z, (L1 + L2) * 0.965))))
    fy = yaw_of(FWD)
    leg('l', al, FWD + UP * 0.1, fy + 10.0)
    leg('r', ar, FWD + UP * 0.1, fy - 14.0)
    lean_to(2.0, -1.0 * s)
    breathe(t, loop)
    look(yaw=6.0 * math.sin(2 * math.pi * t / loop + 0.8) - 4.0 * s, pitch=-3.0)

def pose_sit(t, loop):
    """Sat on a crate about 46 cm high, knees apart, leaning forward over the rifle stood between his feet."""
    reset()
    square_up()
    hz = 0.5 * (H('thigh_l').z + H('thigh_r').z)
    pz = H('pelvis').z
    # the hips' joints end up about 8 cm above the seat; the pelvis rolls back a little as a seated man's does
    pelvis_move(Vector((0, 0, (46.0 + 9.0) - hz)) - FWD * 4.0, pitch=-8.0)
    hl, hr = H('thigh_l'), H('thigh_r')
    fy = yaw_of(FWD)
    for side, h, out in (('l', hl, -RIGHT), ('r', hr, RIGHT)):
        knee = h + FWD * (L1 * 0.97) + out * 7.0 + UP * 2.0
        ank = Vector((knee.x, knee.y, A0Z)) + FWD * 6.0 + out * 4.0
        leg(side, ank, FWD + UP * 0.6, fy + (12.0 if side == 'l' else -12.0))
    lean_to(20.0 + 1.5 * math.sin(2 * math.pi * t / loop), 0.0)
    breathe(t, loop, 1.2)
    look(yaw=5.0 * math.sin(2 * math.pi * t / loop + 2.0), pitch=10.0)

def pose_kneel(t, loop):
    """Down on his right knee, left foot planted ahead, upright, the rifle across his left thigh."""
    reset()
    square_up()
    fy = yaw_of(FWD)
    # the right knee on the ground under and a little ahead of the hip, the shin back along the ground
    hr0 = H('thigh_r')
    knee_r = Vector((hr0.x - 2.0, hr0.y, A0Z + 2.0)) + FWD * 10.0
    reach = math.sqrt(max(L1 * L1 - 10.0 * 10.0, 1.0)) * 0.99
    pelvis_move(Vector((0, 0, (knee_r.z + reach) - hr0.z)))
    hl, hr = H('thigh_l'), H('thigh_r')
    ank_r = knee_r - FWD * (L2 * 0.97) + UP * 5.0
    leg('r', ank_r, FWD + UP * 0.05, fy, toe_pitch=55.0)
    ank_l = Vector((hl.x + 4.0, hl.y, A0Z)) + FWD * 46.0
    leg('l', ank_l, FWD + UP * 0.8, fy + 8.0)
    lean_to(6.0 + 1.0 * math.sin(2 * math.pi * t / loop), 0.0)
    breathe(t, loop)
    look(yaw=-8.0 + 6.0 * math.sin(2 * math.pi * t / loop + 1.2), pitch=-2.0)

POSES = {
    "A_ZS_Menu_AtEase":   (8.4, lambda t, L: pose_at_ease(t, L, False)),
    "A_ZS_Menu_AtEaseB":  (8.4, lambda t, L: pose_at_ease(t, L, True)),
    "A_ZS_Menu_Sit":      (8.4, pose_sit),
    "A_ZS_Menu_Kneel":    (8.4, pose_kneel),
}

report = open(OUT + "menu_report.txt", "w")
report.write("legs %.1f + %.1f, ankles %.1f off the ground, stance turned %.1f deg\n" % (L1, L2, A0Z, TURN))
made = []
for name, (loop, fn) in POSES.items():
    act = bpy.data.actions.new(name)
    arm.animation_data.action = act
    N = int(round(loop * FPS))
    for f in range(N + 1):
        t = f / FPS
        fn(t, loop)
        for pb in PB:
            pb.keyframe_insert('location', frame=f + 1, group=pb.name)
            pb.keyframe_insert('rotation_quaternion', frame=f + 1, group=pb.name)
        if f == 0:
            sv = H('upperarm_l') - H('upperarm_r'); hv = H('thigh_l') - H('thigh_r')
            report.write("%s: pelvis z %.1f, head z %.1f, shoulders %.1f deg, hips %.1f deg | knee_l z %.1f fwd %.1f | knee_r z %.1f fwd %.1f | ankle_l z %.1f ankle_r z %.1f | ball_r z %.1f\n" % (
                name, H('pelvis').z, H('head').z, yaw_of(sv), yaw_of(hv), H('calf_l').z, H('calf_l').dot(FWD), H('calf_r').z, H('calf_r').dot(FWD),
                H('foot_l').z, H('foot_r').z, H('ball_r').z))
    made.append((name, act))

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
