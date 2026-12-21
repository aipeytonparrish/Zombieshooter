# Round 6: death clips that read as a man really hit - by where the round struck and which way it was going.
# Each clip is the HIT and the start of the FOLD only (about 0.3-0.6 s of it is ever shown): the head snapping, the
# chest punched back a step, the gut doubling him over, a leg knocked from under him, a shoulder spun round. In the game
# the ragdoll takes over at the clip's "limp" moment with the speed every bone had, so physics finishes the fall onto
# whatever is there (Source/.../Raid/ZSRaidSoldier.cpp, the R6 death table). Nobody is thrown: the hips never travel
# more than a step, and nothing in a clip rises.
#
# On the UE4 mannequin skeleton (the one the 1947 soldiers' bodies and the rifle clips use), from the rifle idle's
# first frame.
# Run: blender -b --factory-startup --python Tools/Blender/make_deaths_r6.py [-- sheet]
#   needs Saved/Blender/Deaths/Rifle_Idle.fbx (Tools/Import/import_deaths.py "export" writes it);
#   writes Saved/Blender/Deaths_r6/A_ZS_D6_*.fbx, deaths_r6_report.txt, deaths_r6_table.txt (length / limp per clip),
#   and with "sheet" the tiles Saved/Blender/Deaths_r6/sheet/*.png (a stand-in body: the armature has no mesh).
# Import: Tools/Import/import_deaths_r6.py -> /Game/ZS_Imported/Animations/Deaths_r6.
import bpy, bmesh, math, os, sys
from mathutils import Vector, Quaternion, Matrix
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "Saved", "Blender", "Deaths").replace("\\", "/") + "/"
OUT = os.path.join(ROOT, "Saved", "Blender", "Deaths_r6").replace("\\", "/") + "/"
os.makedirs(OUT + "sheet", exist_ok=True)
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
FPS = 30
UP = Vector((0, 0, 1))
FWD = Vector((0, -1, 0))    # the UE4 mannequin faces -Y once imported
RIGHT = Vector((-1, 0, 0))  # and his right is -X

# ---------------------------------------------------------------- the clips
# Channels (keys are (time s, value[, ease])): ease 'e' smooth (default), 'o' fast then slowing (a blow), 'f' slow
# then faster (a fall), 'l' linear. A channel with no key at 0 starts from 0.
#   pz / pf / ps      hips down / forward / to his right, cm
#   ppitch pyaw proll hips (and all above): + forward, + turning to his left, + leaning to his right, degrees
#   spitch syaw sroll the spine, shared over its three bones (same signs)
#   hpitch hyaw hroll the neck and head (same signs)
#   ff_l fs_l fz_l    left ankle forward / to his right / up, cm (ff_r ...); toe_l: toes down, degrees
#   kb_l kb_r         knee turned outward (+) or inward (-)
#   aw_l aw_r         arm let go of the rifle (0 = the idle's hold, 1 = the pose below)
#   ua_l la_l         upper / lower arm direction in the chest's frame: (forward, outward, up)
HANG_U, HANG_L = (0.10, 0.22, -1.0), (0.30, 0.05, -1.0)
FLUNG_F_U, FLUNG_F_L = (0.85, 0.55, -0.25), (0.90, 0.20, 0.15)      # left behind as the chest goes back
FLUNG_B_U, FLUNG_B_L = (-0.55, 0.80, -0.25), (-0.10, 0.75, -0.60)   # thrown back and out by a round in the back
CLUTCH_U, CLUTCH_L = (0.25, 0.25, -1.0), (0.60, -0.90, 0.10)        # onto the belly
OUT_U, OUT_L = (0.10, 1.0, 0.25), (0.20, 0.80, 0.45)                # out for a balance that is not there
DOWN_U, DOWN_L = (0.50, 0.30, -0.90), (0.60, 0.10, -0.80)

CLIPS = {}
# 1) Head, from the front: the head snaps back, the strings are cut, straight down.
CLIPS["HeadBack"] = dict(T=0.80, limp=0.27, shot=((0, 1), 158), ch={
    "hpitch": [(0.0, 0), (0.05, -40, 'o'), (0.20, -30), (0.50, -18)],
    "spitch": [(0.02, 0), (0.09, -11, 'o'), (0.40, -4)],
    "pz": [(0.05, 0), (0.50, 50, 'f'), (0.80, 56)],
    "pf": [(0.04, 0), (0.50, -13)],
    "ppitch": [(0.10, 0), (0.55, -9)],
    "kb_l": [(0.05, 0), (0.4, 0.35)], "kb_r": [(0.05, 0), (0.4, 0.2)],
    "aw_l": [(0.03, 0), (0.22, 1)], "aw_r": [(0.03, 0), (0.25, 1)],
    "ua_l": [(0, HANG_U)], "la_l": [(0, HANG_L)], "ua_r": [(0, HANG_U)], "la_r": [(0, HANG_L)],
})
# 2) Head, from behind: the head whips forward and he goes down on his face.
CLIPS["HeadFwd"] = dict(T=0.80, limp=0.28, shot=((0, -1), 158), ch={
    "hpitch": [(0.0, 0), (0.05, 42, 'o'), (0.30, 50)],
    "spitch": [(0.03, 0), (0.12, 14, 'o'), (0.35, 28), (0.65, 46)],
    "pz": [(0.06, 0), (0.55, 48, 'f'), (0.80, 54)],
    "pf": [(0.04, 0), (0.50, 22)],
    "ppitch": [(0.08, 0), (0.60, 22)],
    "kb_l": [(0.05, 0), (0.4, 0.25)], "kb_r": [(0.05, 0), (0.4, 0.3)],
    "aw_l": [(0.03, 0), (0.25, 1)], "aw_r": [(0.03, 0), (0.22, 1)],
    "ua_l": [(0, DOWN_U)], "la_l": [(0, HANG_L)], "ua_r": [(0, HANG_U)], "la_r": [(0, HANG_L)],
})
# 3) Chest, from the front: the torso punched back, one step back that does not hold, the arms left behind, down.
CLIPS["ChestBack"] = dict(T=0.95, limp=0.40, shot=((0, 1), 128), ch={
    "spitch": [(0.0, 0), (0.06, -18, 'o'), (0.25, -9), (0.65, 8)],
    "sroll": [(0.0, 0), (0.07, 5, 'o'), (0.4, 0)],
    "hpitch": [(0.0, 0), (0.07, 20, 'o'), (0.30, 4), (0.60, -18)],
    "pf": [(0.03, 0), (0.25, -24, 'o'), (0.70, -40)],
    "ff_r": [(0.07, 0), (0.27, -42)], "fz_r": [(0.07, 0), (0.16, 8), (0.27, 0)],
    "pz": [(0.22, 0), (0.80, 50, 'f')],
    "ppitch": [(0.20, 0), (0.80, -24)],
    "kb_l": [(0.2, 0), (0.6, 0.3)],
    "aw_l": [(0.02, 0), (0.10, 1, 'o')], "aw_r": [(0.02, 0), (0.12, 1, 'o')],
    "ua_l": [(0.10, FLUNG_F_U), (0.50, HANG_U)], "la_l": [(0.10, FLUNG_F_L), (0.50, HANG_L)],
    "ua_r": [(0.12, FLUNG_F_U), (0.55, HANG_U)], "la_r": [(0.12, FLUNG_F_L), (0.55, HANG_L)],
})
# 4) Gut: doubled over, the hips knocked back, the hands to the belly, onto the knees and over.
CLIPS["GutFold"] = dict(T=1.00, limp=0.46, shot=((0, 1), 100), ch={
    "pf": [(0.02, 0), (0.14, -14, 'o'), (0.50, -8), (0.90, 10)],
    "spitch": [(0.02, 0), (0.17, 44, 'o'), (0.55, 64)],
    "hpitch": [(0.02, 0), (0.14, 22, 'o'), (0.50, 32)],
    "pz": [(0.14, 0), (0.70, 52, 'f')],
    "ppitch": [(0.30, 0), (0.90, 26)],
    "kb_l": [(0.1, 0), (0.5, -0.15)], "kb_r": [(0.1, 0), (0.5, -0.15)],
    "toe_l": [(0.3, 0), (0.7, 35)], "toe_r": [(0.3, 0), (0.7, 35)],
    "aw_l": [(0.03, 0), (0.20, 1, 'o')], "aw_r": [(0.03, 0), (0.18, 1, 'o')],
    "ua_l": [(0, CLUTCH_U)], "la_l": [(0, CLUTCH_L)], "ua_r": [(0, CLUTCH_U)], "la_r": [(0, CLUTCH_L)],
})
# 5) Leg (his right): the leg knocked back from under him, he drops onto that side.
CLIPS["LegR"] = dict(T=0.90, limp=0.36, shot=((0, 1), 45), ch={
    "ff_r": [(0.0, 0), (0.11, -32, 'o'), (0.40, -38)], "fz_r": [(0.0, 0), (0.11, 15, 'o'), (0.38, 3)],
    "toe_r": [(0.0, 0), (0.12, 40, 'o')],
    "ps": [(0.04, 0), (0.45, 26)], "pz": [(0.04, 0), (0.50, 46, 'f'), (0.85, 54)],
    "proll": [(0.04, 0), (0.45, 26)], "pyaw": [(0.05, 0), (0.50, -20)],
    "sroll": [(0.02, 0), (0.14, -12, 'o'), (0.50, 12)],
    "spitch": [(0.05, 0), (0.45, 22)],
    "hroll": [(0.03, 0), (0.15, -10, 'o'), (0.5, 12)], "hpitch": [(0.05, 0), (0.4, 14)],
    "aw_l": [(0.03, 0), (0.16, 1, 'o')], "aw_r": [(0.03, 0), (0.20, 1, 'o')],
    "ua_l": [(0.16, OUT_U), (0.60, HANG_U)], "la_l": [(0.16, OUT_L), (0.60, HANG_L)],
    "ua_r": [(0, DOWN_U)], "la_r": [(0, DOWN_L)],
})
# 6) Shoulder (his right), from the front: the shoulder driven back turns him round on his feet, and he drops.
CLIPS["ShoulderR"] = dict(T=0.95, limp=0.40, shot=((0.25, 1), 140), ch={
    "syaw": [(0.0, 0), (0.07, -32, 'o'), (0.35, -44)],
    "pyaw": [(0.03, 0), (0.35, -42, 'o'), (0.80, -72)],
    "hyaw": [(0.0, 0), (0.10, 22, 'o'), (0.40, 0)], "hpitch": [(0.02, 0), (0.12, -10, 'o'), (0.6, 16)],
    "spitch": [(0.0, 0), (0.08, -9, 'o'), (0.55, 12)],
    "ff_l": [(0.14, 0), (0.38, 14)], "fz_l": [(0.14, 0), (0.24, 5), (0.38, 0)],
    "ff_r": [(0.10, 0), (0.32, -20)], "fz_r": [(0.10, 0), (0.2, 5), (0.32, 0)],
    "pf": [(0.08, 0), (0.60, -15)], "ps": [(0.08, 0), (0.60, 13)],
    "pz": [(0.20, 0), (0.80, 48, 'f')], "proll": [(0.20, 0), (0.75, 18)],
    "aw_l": [(0.04, 0), (0.22, 1)], "aw_r": [(0.0, 0), (0.15, 1, 'o')],
    "ua_r": [(0.15, FLUNG_B_U), (0.55, HANG_U)], "la_r": [(0.15, FLUNG_B_L), (0.55, HANG_L)],
    "ua_l": [(0.22, (0.7, -0.2, -0.6)), (0.6, HANG_U)], "la_l": [(0.22, (0.5, -0.7, -0.3)), (0.6, HANG_L)],
})
# 7) Back: a round between the shoulders - the chest thrown out, the back arched, the arms flung back, a stumbling
# step forward and down on his knees and face.
CLIPS["BackArch"] = dict(T=0.95, limp=0.42, shot=((0, -1), 128), ch={
    "spitch": [(0.0, 0), (0.06, -16, 'o'), (0.25, -6), (0.60, 36)],
    "hpitch": [(0.0, 0), (0.06, -26, 'o'), (0.30, -4), (0.65, 32)],
    "pf": [(0.02, 0), (0.12, 12, 'o'), (0.35, 28), (0.80, 52)],
    "ff_l": [(0.10, 0), (0.30, 44)], "fz_l": [(0.10, 0), (0.19, 8), (0.30, 0)],
    "pz": [(0.24, 0), (0.85, 50, 'f')],
    "ppitch": [(0.24, 0), (0.85, 36)],
    "toe_r": [(0.25, 0), (0.6, 40)],
    "aw_l": [(0.01, 0), (0.09, 1, 'o')], "aw_r": [(0.01, 0), (0.10, 1, 'o')],
    "ua_l": [(0.09, FLUNG_B_U), (0.50, DOWN_U)], "la_l": [(0.09, FLUNG_B_L), (0.50, DOWN_L)],
    "ua_r": [(0.10, FLUNG_B_U), (0.55, DOWN_U)], "la_r": [(0.10, FLUNG_B_L), (0.55, HANG_L)],
})
# 8) Running: his own speed carries him on as the legs stop - a tumble forward, never a dive.
CLIPS["RunTumble"] = dict(T=0.70, limp=0.24, blend=0.10, shot=((0, 1), 128), ch={
    "pf": [(0.0, 0), (0.50, 90, 'l'), (0.70, 105)],
    "pz": [(0.03, 0), (0.50, 52, 'f')],
    "ppitch": [(0.02, 0), (0.45, 58)],
    "spitch": [(0.0, 8), (0.08, -6, 'o'), (0.40, 30)],
    "hpitch": [(0.0, 0), (0.07, -16, 'o'), (0.30, 14)],
    "ff_l": [(0.0, 20), (0.20, 55), (0.50, 66)], "fz_l": [(0.0, 0), (0.1, 10), (0.2, 0)],
    "ff_r": [(0.0, -25), (0.5, 10)], "toe_r": [(0.0, 20), (0.3, 55)],
    "kb_l": [(0.0, 0), (0.3, 0.3)],
    "aw_l": [(0.0, 0), (0.12, 1, 'o')], "aw_r": [(0.0, 0), (0.14, 1, 'o')],
    "ua_l": [(0, DOWN_U)], "la_l": [(0, DOWN_L)], "ua_r": [(0.14, FLUNG_B_U), (0.5, HANG_U)], "la_r": [(0, HANG_L)],
})
# 9) Kneeling / ducked behind cover: starts low, the head jolts, he slumps over to one side.
CLIPS["KneelSlump"] = dict(T=0.80, limp=0.30, blend=0.14, shot=((0, 1), 110), ch={
    "pz": [(0.0, 40), (0.55, 58, 'f')],
    "ff_r": [(0.0, -30)], "toe_r": [(0.0, 50)], "ff_l": [(0.0, 14)],
    "hpitch": [(0.0, 0), (0.05, -24, 'o'), (0.30, 12)],
    "spitch": [(0.0, 18), (0.08, 4, 'o'), (0.55, 40)],
    "ps": [(0.08, 0), (0.60, 22)], "proll": [(0.08, 0), (0.60, 32)],
    "sroll": [(0.05, 0), (0.5, 14)], "hroll": [(0.1, 0), (0.5, 18)],
    "pf": [(0.0, 0), (0.10, -6, 'o'), (0.6, -4)],
    "aw_l": [(0.02, 0), (0.2, 1)], "aw_r": [(0.02, 0), (0.22, 1)],
    "ua_l": [(0, HANG_U)], "la_l": [(0, HANG_L)], "ua_r": [(0, HANG_U)], "la_r": [(0, HANG_L)],
})
# 10) Side (hit in his right side, the round going to his left): the ribs punched across, a side step that does not
# hold, and he folds down that way.
CLIPS["SideL"] = dict(T=0.95, limp=0.40, shot=((1, 0), 125), ch={
    "sroll": [(0.0, 0), (0.06, -16, 'o'), (0.30, -7), (0.7, -14)],
    "hroll": [(0.0, 0), (0.07, 14, 'o'), (0.35, -10)],
    "ps": [(0.02, 0), (0.28, -22, 'o'), (0.70, -34)],
    "fs_l": [(0.07, 0), (0.27, -34)], "fz_l": [(0.07, 0), (0.16, 7), (0.27, 0)],
    "pz": [(0.22, 0), (0.80, 48, 'f')],
    "proll": [(0.22, 0), (0.75, -24)],
    "spitch": [(0.1, 0), (0.6, 14)],
    "kb_l": [(0.2, 0), (0.6, 0.4)],
    "aw_l": [(0.03, 0), (0.14, 1, 'o')], "aw_r": [(0.02, 0), (0.14, 1, 'o')],
    "ua_l": [(0.14, OUT_U), (0.6, HANG_U)], "la_l": [(0.14, OUT_L), (0.6, HANG_L)],
    "ua_r": [(0, (0.15, -0.05, -1.0))], "la_r": [(0, (0.55, -0.6, -0.3))],
})

def mirror(c):
    m = dict(T=c["T"], limp=c["limp"], shot=((-c["shot"][0][0], c["shot"][0][1]), c["shot"][1]), ch={})
    if "blend" in c: m["blend"] = c["blend"]
    for k, keys in c["ch"].items():
        nk = k[:-2] + ("_r" if k.endswith("_l") else "_l") if k[-2:] in ("_l", "_r") else k
        neg = k in ("ps", "pyaw", "proll", "syaw", "sroll", "hyaw", "hroll") or k[:2] == "fs"
        m["ch"][nk] = [((kk[0], -kk[1]) + tuple(kk[2:])) if neg else kk for kk in keys]
    return m
CLIPS["LegL"] = mirror(CLIPS["LegR"])
CLIPS["ShoulderL"] = mirror(CLIPS["ShoulderR"])
CLIPS["SideR"] = mirror(CLIPS["SideL"])
ORDER = ["HeadBack", "HeadFwd", "ChestBack", "GutFold", "LegL", "LegR", "ShoulderL", "ShoulderR", "BackArch", "RunTumble", "KneelSlump", "SideL", "SideR"]

def ease(u, mode):
    u = max(0.0, min(1.0, u))
    if mode == 'o': return 1 - (1 - u) * (1 - u)
    if mode == 'f': return u * u
    if mode == 'l': return u
    return u * u * (3 - 2 * u)
def ev(ch, name, t, default=0.0):
    keys = ch.get(name)
    if not keys: return default
    vec = isinstance(keys[0][1], tuple)
    if keys[0][0] > 0 and not vec: keys = [(0.0, 0.0)] + list(keys)
    if t <= keys[0][0]: return Vector(keys[0][1]) if vec else keys[0][1]
    for a, b in zip(keys, keys[1:]):
        if t <= b[0]:
            u = ease((t - a[0]) / max(b[0] - a[0], 1e-6), b[2] if len(b) > 2 else 'e')
            return Vector(a[1]).lerp(Vector(b[1]), u) if vec else a[1] + (b[1] - a[1]) * u
    return Vector(keys[-1][1]) if vec else keys[-1][1]

# ---------------------------------------------------------------- the skeleton
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC + "Rifle_Idle.fbx", automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in bpy.context.scene.objects if o.type == 'ARMATURE'][0]
scene = bpy.context.scene
scene.frame_set(1)
for pb in arm.pose.bones:
    pb.rotation_mode = 'QUATERNION'
base = {pb.name: pb.matrix_basis.copy() for pb in arm.pose.bones}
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
    if v.length < 1e-4 or target_dir.length < 1e-4 or w <= 0.0: return
    q = v.rotation_difference(target_dir.normalized())
    rot_about(n, Quaternion().slerp(q, min(w, 1.0)))
def qd(axis, deg): return Quaternion(axis, math.radians(deg))

for n, m in base.items(): PB[n].matrix_basis = m
upd()
ANK = {s: H('foot_' + s) for s in ('l', 'r')}
FOOT0 = {s: PB['foot_' + s].matrix.to_3x3().copy() for s in ('l', 'r')}
SP0 = PB['spine_03'].matrix.to_3x3().copy()
BEND0 = {}
for s_ in ('l', 'r'):
    hip_, knee_, ank_ = H('thigh_' + s_), H('calf_' + s_), H('foot_' + s_)
    dn_ = (ank_ - hip_).normalized()
    BEND0[s_] = (knee_ - hip_) - dn_ * (knee_ - hip_).dot(dn_)

def leg(side, ankle_t, bend_dir, w_new, foot_rot):
    th, ca, ft = 'thigh_' + side, 'calf_' + side, 'foot_' + side
    hip, knee, ank = H(th), H(ca), H(ft)
    L1, L2 = (knee - hip).length, (ank - knee).length
    d = ankle_t - hip
    D = max(min(d.length, L1 + L2 - 0.05), abs(L1 - L2) + 0.5)
    dn = d.normalized()
    a = math.acos(max(-1.0, min(1.0, (L1 * L1 + D * D - L2 * L2) / (2 * L1 * D))))
    b = bend_dir - dn * bend_dir.dot(dn); b.normalize()
    o = BEND0[side] - dn * BEND0[side].dot(dn)
    if o.length > 1e-3:
        o.normalize(); b = (o.lerp(b, w_new)).normalized()
    knee_t = hip + dn * (math.cos(a) * L1) + b * (math.sin(a) * L1)
    aim(th, ca, knee_t - hip)
    aim(ca, ft, (hip + dn * D) - H(ca))
    m = PB[ft].matrix.copy()
    PB[ft].matrix = Matrix.Translation(m.to_translation()) @ foot_rot.to_4x4()
    upd()

def pose(ch, t):
    for n, m in base.items(): PB[n].matrix_basis = m
    upd()
    g = lambda name, d=0.0: ev(ch, name, t, d)
    # hips
    PB['pelvis'].matrix = Matrix.Translation(UP * -g("pz") + FWD * g("pf") + RIGHT * g("ps")) @ PB['pelvis'].matrix
    upd()
    qp = qd(UP, g("pyaw")) @ qd(FWD, g("proll")) @ qd(RIGHT, -g("ppitch"))
    rot_about('pelvis', qp)
    # legs: the ankles stay on the ground where they stood (plus any step), the knees take up the drop
    yawq = qd(UP, g("pyaw") * 0.5)
    for side, sgn in (('l', -1.0), ('r', 1.0)):
        bend = (yawq @ FWD) + RIGHT * sgn * (0.25 + g("kb_" + side))
        ank = ANK[side] + FWD * g("ff_" + side) + RIGHT * g("fs_" + side) + UP * max(0.0, g("fz_" + side))
        frot = (qd(RIGHT, -g("toe_" + side)).to_matrix() @ FOOT0[side])
        leg(side, ank, bend, min(1.0, t / 0.2), frot)
    # spine, in the hips' frame
    aR, aF, aU = qp @ RIGHT, qp @ FWD, qp @ UP
    for sp, share in (('spine_01', 0.30), ('spine_02', 0.35), ('spine_03', 0.35)):
        rot_about(sp, qd(aU, g("syaw") * share) @ qd(aF, g("sroll") * share) @ qd(aR, -g("spitch") * share))
    # the chest's frame now
    Rc = PB['spine_03'].matrix.to_3x3() @ SP0.inverted()
    cR, cF, cU = (Rc @ RIGHT).normalized(), (Rc @ FWD).normalized(), (Rc @ UP).normalized()
    for hb, share in (('neck_01', 0.4), ('head', 0.6)):
        rot_about(hb, qd(cU, g("hyaw") * share) @ qd(cF, g("hroll") * share) @ qd(cR, -g("hpitch") * share))
    for side, sgn in (('l', -1.0), ('r', 1.0)):
        w = g("aw_" + side)
        if w <= 0.0: continue
        u = ev(ch, "ua_" + side, t, Vector(HANG_U)); l = ev(ch, "la_" + side, t, Vector(HANG_L))
        aim('upperarm_' + side, 'lowerarm_' + side, cF * u[0] + cR * (sgn * u[1]) + cU * u[2], w)
        aim('lowerarm_' + side, 'hand_' + side, cF * l[0] + cR * (sgn * l[1]) + cU * l[2], w)

# ---------------------------------------------------------------- bake
report = open(OUT + "deaths_r6_report.txt", "w")
table = open(OUT + "deaths_r6_table.txt", "w")
TRACK = ['pelvis', 'head', 'hand_l', 'hand_r', 'foot_l', 'foot_r', 'spine_03']
made = []
for name in ORDER:
    C = CLIPS[name]
    act = bpy.data.actions.new("A_ZS_D6_" + name)
    arm.animation_data.action = act
    N = int(round(C['T'] * FPS))
    prev = None; peak = {b: 0.0 for b in TRACK}; lift = 0.0; pel0 = None
    for f in range(N + 1):
        t = f / FPS
        pose(C['ch'], t)
        for pb in PB:
            pb.keyframe_insert('location', frame=f + 1, group=pb.name)
            pb.keyframe_insert('rotation_quaternion', frame=f + 1, group=pb.name)
        now = {b: H(b) for b in TRACK}
        pel0 = pel0 or now['pelvis'].copy()
        if prev:
            for b in TRACK: peak[b] = max(peak[b], (now[b] - prev[b]).length * FPS)
        lift = max(lift, now['pelvis'].z - pel0.z)
        prev = now
        if f % 3 == 0 or f == N:
            report.write("%-10s t=%.2f%s pelvis z=%5.1f fwd=%6.1f right=%6.1f | head z=%5.1f fwd=%6.1f right=%6.1f | knee z l %.0f r %.0f | hand z l %.0f r %.0f\n" % (
                name, t, "*" if t >= C['limp'] else " ", now['pelvis'].z, (now['pelvis'] - pel0).dot(FWD), (now['pelvis'] - pel0).dot(RIGHT),
                now['head'].z, now['head'].dot(FWD), now['head'].dot(RIGHT), H('calf_l').z, H('calf_r').z, now['hand_l'].z, now['hand_r'].z))
    report.write("%-10s PEAK cm/s: %s | hips rise %.1f cm\n\n" % (name, ", ".join("%s %.0f" % (b, peak[b]) for b in TRACK), lift))
    table.write("%s %.3f %.3f %.3f\n" % (name, N / FPS, C['limp'], C.get('blend', 0.06)))
    made.append((name, act))
report.close(); table.close()

for name, act in made:
    arm.animation_data.action = act
    scene.frame_start = 1
    scene.frame_end = int(act.frame_range[1])
    scene.render.fps = FPS
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=OUT + "A_ZS_D6_" + name + ".fbx", use_selection=True, object_types={'ARMATURE'}, add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, use_armature_deform_only=False,
                             apply_unit_scale=True, global_scale=1.0)
print("deaths r6: exported %d clips to %s" % (len(made), OUT))

# ---------------------------------------------------------------- the contact sheet's tiles (a stand-in body)
if "sheet" in ARGS:
    RB = arm.data.bones
    def seg_obj(label, segs, colour, spheres=()):
        bm = bmesh.new()
        groups = []
        for a, b, r in segs:
            pa, pb_ = RB[a].head_local.copy(), RB[b].head_local.copy()
            d = pb_ - pa
            if d.length < 0.5: continue
            mat = Matrix.Translation((pa + pb_) * 0.5) @ Vector((0, 0, 1)).rotation_difference(d.normalized()).to_matrix().to_4x4()
            res = bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=r, radius2=r * 0.85, depth=d.length, matrix=mat)
            groups.append((a, list(res['verts'])))
        for a, off, r in spheres:
            c = RB[a].head_local + (RB[a].tail_local - RB[a].head_local).normalized() * off
            res = bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=r, matrix=Matrix.Translation(c))
            groups.append((a, list(res['verts'])))
        bm.verts.index_update(); groups = [(a, [v.index for v in vs]) for a, vs in groups]
        me = bpy.data.meshes.new(label); bm.to_mesh(me); bm.free()
        ob = bpy.data.objects.new(label, me); scene.collection.objects.link(ob)
        for a, idx in groups:
            vg = ob.vertex_groups.get(a) or ob.vertex_groups.new(name=a)
            vg.add(idx, 1.0, 'REPLACE')
        ob.parent = arm
        md = ob.modifiers.new("arm", 'ARMATURE'); md.object = arm
        ob.color = colour
        return ob
    seg_obj("torso", [('pelvis', 'spine_02', 15), ('spine_02', 'spine_03', 16), ('spine_03', 'neck_01', 15), ('neck_01', 'head', 6)], (0.55, 0.55, 0.52, 1),
            spheres=[('head', 9, 11), ('pelvis', 0, 15)])
    seg_obj("left", [('clavicle_l', 'upperarm_l', 5), ('upperarm_l', 'lowerarm_l', 5.5), ('lowerarm_l', 'hand_l', 4.5), ('thigh_l', 'calf_l', 8.5), ('calf_l', 'foot_l', 6), ('foot_l', 'ball_l', 4.5)],
            (0.25, 0.42, 0.75, 1), spheres=[('hand_l', 5, 5)])
    seg_obj("right", [('clavicle_r', 'upperarm_r', 5), ('upperarm_r', 'lowerarm_r', 5.5), ('lowerarm_r', 'hand_r', 4.5), ('thigh_r', 'calf_r', 8.5), ('calf_r', 'foot_r', 6), ('foot_r', 'ball_r', 4.5)],
            (0.78, 0.45, 0.22, 1), spheres=[('hand_r', 5, 5)])
    S = arm.matrix_world.to_scale().x     # (the armature is in cm under a 0.01 scale)
    def world(v): return arm.matrix_world @ v
    # ground and the round's path
    bpy.ops.mesh.primitive_plane_add(size=8, location=world(Vector((0, 0, 0)) + Vector((0, 0, -0.5))))
    ground = bpy.context.active_object; ground.color = (0.30, 0.30, 0.28, 1)
    bpy.ops.mesh.primitive_cylinder_add(radius=0.012, depth=1.0, vertices=8)
    shot = bpy.context.active_object; shot.color = (1.0, 0.1, 0.05, 1)
    bpy.ops.mesh.primitive_cone_add(radius1=0.045, depth=0.14, vertices=10)
    tip = bpy.context.active_object; tip.color = (1.0, 0.1, 0.05, 1)
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x, scene.render.resolution_y = 360, 400
    scene.render.film_transparent = False
    sh = scene.display.shading
    sh.light = 'STUDIO'; sh.color_type = 'OBJECT'; sh.show_shadows = True; sh.show_cavity = True
    try: sh.background_type = 'WORLD'
    except Exception: pass
    world_ = bpy.data.worlds.new("w"); scene.world = world_; world_.color = (0.10, 0.11, 0.12)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.9
    def look(pos, target):
        cam.location = pos
        cam.rotation_euler = (target - pos).to_track_quat('-Z', 'Y').to_euler()
    TIMES = [0.0, 0.067, 0.133, 0.2, 0.3, 0.4, 0.5, 0.633]
    for i, name in enumerate(ORDER):
        C = CLIPS[name]
        arm.animation_data.action = [a for n, a in made if n == name][0]
        # (seen from his front-right, a little above; for the rounds from his right side, from his front-left)
        (sx, sy), sz = C['shot']       # where the round comes FROM: (to his right, in front of him), height cm
        frm = (RIGHT * sx + FWD * sy).normalized()
        side = -1.0 if sx > 0.5 else 1.0
        tgt = world(Vector((0, 0, 0)) + UP * 78 + FWD * (20 if name in ("RunTumble", "BackArch") else 0))
        look(tgt + (arm.matrix_world.to_3x3() @ (FWD * 0.75 + RIGHT * 0.66 * side + UP * 0.22)).normalized() * 6.0, tgt)
        a = world(UP * sz + frm * 135); b = world(UP * sz + frm * 30)
        shot.location = (a + b) * 0.5; shot.scale = (1, 1, (a - b).length)
        shot.rotation_euler = (b - a).to_track_quat('Z', 'Y').to_euler()
        tip.location = b; tip.rotation_euler = shot.rotation_euler
        for t in TIMES:
            if t > C['T']: continue
            scene.frame_set(int(round(t * FPS)) + 1)
            shot.hide_render = tip.hide_render = t > 0.14
            scene.render.filepath = OUT + "sheet/%02d_%s_%.2fs%s.png" % (i + 1, name, t, "_RAGDOLL" if t >= C['limp'] else "")
            bpy.ops.render.render(write_still=True)
    print("deaths r6: sheet tiles in " + OUT + "sheet/")
