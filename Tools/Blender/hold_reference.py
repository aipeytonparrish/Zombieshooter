# The period gun holds, posed in Blender on the game's own soldier and guns, as the reference the game is matched to.
# (Round 4, 20 Dec 2026. The owner: "using Blender to make sure it's all perfect and matches how the military actually
# holds the guns ... their hands, their wrists, their fingers, where the gun sits underneath their arms".)
#
# For each 1947 gun and each row (idle = the low port, walk, sprint, aimed, crouched) it:
#   1. stands the rigged soldier (Saved/Blender/Meshy/SK_ZS_US_T1, the UE4 mannequin skeleton) in the row's stance;
#   2. puts the right arm where the period sources put it (gun-holds-research-2.md: the upper arm hanging by the ribs,
#      a little back and out; the forearm about level, toward the belt buckle) and the gun's grip in that hand - or, aimed,
#      the butt in the shoulder pocket and the sight on the eye line;
#   3. closes both hands on the gun with the game's own grip geometry (the ~Grip / ~Handguard / ~Housing parts of
#      ZSGunMeshyParts.inl and the hold rules of AZSWeaponBase::MakeHolds): the wrist, the palm, the fingers wrapped,
#      the index finger hooked on the trigger, the left hand under the fore-end (MP 40: round the magazine housing; MG 42:
#      on the folded bipod);
#   4. renders it from the game's test cameras: right side (zs.CamInspect 1), front-left (zs.CamInspect 2) and the
#      over-the-shoulder camera (zs.Raid.CamDist 162 / CamSide 58), at the game's 84 degree field of view;
#   5. writes hold_numbers.json: where the grip sits from the pelvis and where the sight sits from the head (the
#      body's facing frame: forward, right, up, cm) and the gun's pitch / yaw / roll - the game's zs.Hold settings.
#
# Run: blender -b --factory-startup --python Tools/Blender/hold_reference.py -- [--out <dir>] [--guns Garand,BAR]
#      [--rows idle,aimed] [--views side,front,shoulder,hands,handsl] [--res 960x540] [--engine eevee|workbench]
import bpy, sys, os, math, json
from mathutils import Vector, Matrix, Quaternion

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"out": ROOT + "/Saved/AB/blender_r4", "guns": "Garand,Thompson,BAR,MP40,MG42,G41", "rows": "idle,walk,sprint,aimed,crouch",
     "views": "side,front,shoulder", "res": "960x540", "engine": "eevee", "body": "SK_ZS_US_T1"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
OUT = A["out"].replace("\\", "/") + "/"
os.makedirs(OUT, exist_ok=True)
RES = [int(v) for v in A["res"].split("x")]
MESHY = ROOT + "/Saved/Blender/Meshy/"

def log(*a):
    print("HOLD", " ".join(str(x) for x in a), flush=True)

# ---------------------------------------------------------------- the guns, in weapon space (X muzzle, Y right, Z up, cm)
# From ZSGunMeshyParts.inl and ZSWeapon_Collection.cpp (spec hands + zs.Grip.SupportFwd), so the hands go where the
# game's hands go.
GUNS = {
    "Garand":   dict(grip=((-37, -1.6, -6), (-18, 1.6, 2)), guard=((6, -2.2, -2), (36, 2.2, 4)), sight=(-5.5, 10.0), relief=17,
                     left=(7 + 17, -2.5), body=((-55, -3.5, -13), (55, 3.5, 13)), butt=(-53, -4.6)),
    "Thompson": dict(grip=((-17, -1.5, -5), (-9, 1.5, 6)), guard=((8, -2, 7), (30, 2, 11.5)), sight=(-15, 15.4), relief=17,
                     left=(15 + 9, 5.5), body=((-42.5, -2.7, -17.1), (42.5, 2.7, 17.1)), butt=(-41, 2.0)),
    "BAR":      dict(grip=((-35, -1.6, -7), (-26, 1.6, 3)), guard=((2, -2.5, 5), (40, 2.5, 11)), sight=(-7, 16.4), relief=17,
                     left=(9 + 16, 3.5), carry_back=11.0, body=((-59.5, -3.5, -21.1), (59.5, 3.5, 21.1)), butt=(-58, 2.0)),
    "MP40":     dict(grip=((-23, -1.6, -6), (-14, 1.6, 4)), left_r5=(9.5, 5.0, 3.3, 2.0, 0.0), guard=((14, -2, 8), (30, 2, 14)), sight=(-3.5, 17.5), relief=17,
                     housing=((5.5, -1.9, 1), (14.5, 1.9, 9.2)), body=((-41.5, -3.85, -20.35), (41.5, 3.85, 20.35)), butt=(-40, 6.0)),
    "MG42":     dict(grip=((-35, -1.6, -7), (-27, 1.6, 3)), guard=((10, -3.2, 5), (40, 3.2, 13)), sight=(-10.5, 18.0), relief=17,
                     left=(16, -2.5), bipod=True, max_slide=3.0, left_r5=(21.0, 3.4, 3.4, 1.4, 70.0), body=((-61, -3.5, -20.75), (61, 3.5, 20.75)), butt=(-60, 2.0)),
    "G41":      dict(grip=((-25, -1.6, -3), (-16, 1.6, 3)), grip_r5=((-38.3, -1.6, -3.5), (-21.7, 1.6, -1.0)), guard=((0, -2.2, 1), (35, 2.2, 7)), sight=(-14.5, 10.5), relief=17,
                     left=(9 + 16, 2.0), body=((-56.5, -3.6, -14.8), (56.5, 3.6, 14.8)), butt=(-55, -4.0)),
    "G41B":     dict(grip=((-27, -1.6, -4), (-18, 1.6, 2)), grip_r5=((-38.3, -1.6, -3.5), (-21.7, 1.6, -1.0)), guard=((2, -2.2, 2), (35, 2.2, 7)), sight=(-9.5, 11.5), relief=17,
                     left=(9 + 16, 0.5), body=((-56.5, -3.7, -15.65), (56.5, 3.7, 15.65)), butt=(-55, -4.0)),
}
# The SEAL raid's guns (Tools/Seal/guns.json has the same places). CQB: the support hand round its vertical grip.
SEAL_GUNS = {
    "SFCQB":  dict(grip=((-24, -1.6, -8.6), (-16, 1.6, 2)), guard=((-0.5, -2.6, 4.2), (23.5, 2.6, 10.5)), sight=(-11, 14.3), relief=17,
                   housing=((8.8, -1.6, -5.9), (12.6, 1.6, 4.2)), left_r5=(10.7, 0.6, 1.5, 1.7, 0.0), body=((-42, -3.6, -13.8), (42, 3.6, 13.8)), butt=(-41.5, 3.0)),
    "SFSCAR": dict(grip=((-25.3, -1.6, -9.5), (-16.1, 1.6, 0.8)), guard=((-0.8, -2.4, 3.8), (18.0, 2.4, 10.4)), sight=(-11, 14.3), relief=17,
                   left=(12, 5.0), left_r5=(10.0, 4.6, 2.4, 4.2, 62.0), body=((-44.5, -3.3, -10.6), (44.5, 3.3, 10.6)), butt=(-44, 0.0)),
    "SFDMR":  dict(grip=((-31.9, -1.6, -9.7), (-23.8, 1.6, -2.3)), guard=((-11.2, -2.4, 1.5), (20.0, 2.4, 6.3)), sight=(-29.2, 10.2), relief=8,
                   left=(6, 3.0), body=((-50, -3.3, -13.7), (50, 3.3, 13.7)), butt=(-49.5, -1.0)),
    "SFLMG":  dict(grip=((-24.0, -1.6, -12.6), (-15.6, 1.6, 1.2)), guard=((6.7, -2.6, -1.5), (32.9, 2.6, 6.0)), sight=(-9, 16.4), relief=17,
                   left=(20, 2.0), carry_back=9.0, body=((-51.5, -4, -14.9), (51.5, 4, 14.9)), butt=(-51, 1.5)),
    "SFShot": dict(grip=((-25.5, -1.6, -10.0), (-18.1, 1.6, 2.1)), guard=((13.8, -2.2, 0.9), (31.0, 2.2, 6.0)), sight=(-9, 14.0), relief=17,
                   left=(24, 3.0), body=((-50, -2.8, -10), (50, 2.8, 10.5)), butt=(-49.5, 0.0)),
    "SFAK":   dict(grip=((-20.9, -1.6, -5.5), (-14.1, 1.6, 3.9)), guard=((5.6, -2.3, 5.4), (22.0, 2.3, 10.0)), sight=(2.6, 12.4), relief=30,
                   left=(15, 6.0), body=((-44, -3, -12.5), (44, 3, 13)), butt=(-43.5, 4.0)),
    "SFPKM":  dict(grip=((-31.8, -1.6, -5.2), (-24.6, 1.6, 5.6)), guard=((2.7, -2.4, 5.6), (20.0, 2.4, 11.0)), sight=(-26.7, 15.9), relief=17,
                   left=(12, 6.0), carry_back=5.0, body=((-59.5, -4, -18.5), (59.5, 4, 18.5)), butt=(-59, 5.5)),
    "SFSVD":  dict(grip=((-39.5, -1.6, -11.1), (-30.5, 1.6, -1.7)), guard=((-6.3, -2.4, -1.7), (22.1, 2.4, 5.3)), sight=(-37.8, 8.3), relief=8,
                   left=(8, 0.0), body=((-61, -3, -12.2), (61, 3, 12)), butt=(-60.5, -4.0)),
    "SFM4":   dict(grip=((-19.9, -1.6, -6.9), (-11.0, 1.6, 2.6)), guard=((4.7, -2.4, 5.7), (29.2, 2.4, 11.4)), sight=(-10, 15.4), relief=17,
                   left=(18, 6.2), body=((-42.0, -3.5, -11.6), (42.0, 3.5, 11.6)), butt=(-41.5, 4.0)),
    "SF416":  dict(grip=((-18.4, -1.6, -8.2), (-9.2, 1.6, 2.3)), guard=((6.2, -2.9, 5.6), (31.9, 2.9, 12.6)), sight=(-9, 16.6), relief=17,
                   left=(19, 6.1), body=((-40.0, -3.5, -12.8), (40.0, 3.5, 12.8)), butt=(-39.5, 4.5)),
    "SFMK48": dict(grip=((-21.0, -1.6, -11.9), (-12.6, 1.6, 0.6)), guard=((5.0, -2.8, -1.0), (26.0, 2.8, 5.5)), sight=(-12, 13.8), relief=17,
                   left=(17, -0.4), carry_back=7.0, body=((-50.5, -8.2, -15.9), (50.5, 8.2, 15.9)), butt=(-50, 0.5)),
    "SFBolt": dict(grip=((-32.8, -1.6, -8.6), (-24.8, 1.6, 1.5)), guard=((-5.0, -2.3, 1.0), (21.0, 2.3, 5.6)), sight=(-26, 13.0), relief=8,
                   left=(6, 1.6), body=((-56.0, -4.2, -8.9), (56.0, 4.2, 8.9)), butt=(-55.5, -1.0)),
    "SFPDW":  dict(grip=((-3.0, -1.6, -4.0), (4.0, 1.6, 6.2)), guard=((9.5, -2.6, 6.4), (24.0, 2.6, 12.0)), sight=(-6, 18.7), relief=17,
                   housing=((18.4, -1.6, -4.0), (21.9, 1.6, 7.2)), left_r5=(20.1, 2.4, 1.5, 1.7, 0.0), body=((-30.0, -2.9, -14.8), (30.0, 2.9, 14.8)), butt=(-29.5, 6.0)),
}
GUNS.update(SEAL_GUNS)
RIGHT_DOWN, STOCK_WRIST, RIGHT_TILT, RIGHT_ALONG = 3.6, 1.0, 8.0, 0.72
GUARD_ANGLE, GUARD_TILT, LEFT_ALONG, LEFT_BACK, PALM_GAP = 45.0, 12.0, 0.72, 10.0, 0.14

TURN_RANGE = None  # (set by hand_poses.py: how far each hand may turn about its palm)
USE_R5_GRIP = False
FIT_REACH = None   # (set by Tools/Blender/hand_poses.py)
def V(*a): return Vector(a if len(a) == 3 else a[0])
def sq(v, axis): return (v - axis * v.dot(axis)).normalized()

def grip_bar(mn, mx):
    mn, mx = V(mn), V(mx)
    depth = min(4.6, (mx.x - mn.x) * 0.62)
    y = (mn.y + mx.y) * 0.5
    return dict(to=Vector((mx.x - depth * 0.5, y, mx.z)), fr=Vector((mn.x + depth * 0.5, y, mn.z)),
                a=max((mx.y - mn.y) * 0.5, 0.8), b=max(depth * 0.5, 0.8))

def guard_bar(mn, mx):
    mn, mx = V(mn), V(mx); c = (mn + mx) * 0.5
    return dict(fr=Vector((mn.x, c.y, c.z)), to=Vector((mx.x, c.y, c.z)), a=max((mx.y - mn.y) * 0.5, 0.8), b=max((mx.z - mn.z) * 0.5, 0.8))

def upright_bar(mn, mx):
    mn, mx = V(mn), V(mx); c = (mn + mx) * 0.5
    return dict(fr=Vector((c.x, c.y, mn.z)), to=Vector((c.x, c.y, mx.z)), a=max((mx.y - mn.y) * 0.5, 0.8), b=min(max((mx.x - mn.x) * 0.5, 0.8), 2.2))

def holds(g, left_back=LEFT_BACK):
    """AZSWeaponBase::MakeHolds, in weapon space (UE handedness: cross products as in the engine)."""
    def cross(a, b):   # FVector::CrossProduct (the same algebra; the handedness lives in the mapping to Blender)
        return Vector((a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x))
    def ahead(axis, palm):
        t = cross(axis, palm).normalized(); return -t if t.x < 0 else t
    def radius(axis, across, a, b, d):
        e2 = cross(axis, across).normalized()
        u = d.dot(across) / max(a, 0.1); v = d.dot(e2) / max(b, 0.1)
        return 1.0 / max(math.sqrt(u * u + v * v), 0.01)
    out = {}
    G = grip_bar(*g.get("grip_r5" if USE_R5_GRIP else "grip", g["grip"]))   # (round 5: the Gewehr 41s held by the stock's real wrist)
    axis = (G["to"] - G["fr"]).normalized(); across = sq(Vector((0, 1, 0)), axis)
    ln = (G["to"] - G["fr"]).length
    wrist = STOCK_WRIST if axis.z < 0.65 else 0.0
    pt = G["to"] - axis * min(RIGHT_DOWN + 3.0 * wrist, ln * 0.6)
    palm = sq(Vector((0, -1, 0.55 * wrist)), axis)
    tilt = math.radians(RIGHT_TILT) - math.radians(26) * wrist
    fing = (ahead(axis, palm) * math.cos(tilt) + axis * math.sin(tilt)).normalized()
    out["R"] = dict(point=pt, palm=palm, fingers=fing, reach=radius(axis, across, G["a"], G["b"], -palm), along=RIGHT_ALONG, axis=axis, a=G["a"], b=G["b"])
    if "housing" in g:
        H = upright_bar(*g["housing"]); axis = (H["to"] - H["fr"]).normalized(); across = sq(Vector((0, 1, 0)), axis)
        pt = H["to"] - axis * min(1.0, (H["to"] - H["fr"]).length * 0.5)
        if USE_R5_GRIP and "left_r5" in g:   # (round 5: the housing as the mesh has it - wider, shorter - held at its middle)
            pt = Vector((g["left_r5"][0], 0, g["left_r5"][1])); H["a"], H["b"] = g["left_r5"][2], g["left_r5"][3]
        palm = sq(Vector((0, 1, 0)), axis)
        t = math.radians(RIGHT_TILT)
        fing = (ahead(axis, palm) * math.cos(t) + axis * math.sin(t)).normalized()
        out["L"] = dict(point=pt, palm=palm, fingers=fing, reach=radius(axis, across, H["a"], H["b"], -palm), along=RIGHT_ALONG, axis=axis, a=H["a"], b=H["b"])
    else:
        Gd = guard_bar(*g["guard"]); axis = (Gd["to"] - Gd["fr"]).normalized(); across = sq(Vector((0, 1, 0)), axis)
        run = Gd["to"].x - Gd["fr"].x
        T = min(max((g["left"][0] - Gd["fr"].x) / run, 0.0), 1.0)
        pt = Gd["fr"].lerp(Gd["to"], T)
        pt = pt - axis * min(left_back, (pt - Gd["fr"]).length)
        a, b = Gd["a"], Gd["b"]
        if g.get("bipod") and g["left"][1] < min(Gd["fr"].z, Gd["to"].z) - Gd["b"]:
            pt = Vector((g["left"][0], 0, g["left"][1])); a, b = 2.4, 1.6
        up = math.radians(GUARD_ANGLE)
        if USE_R5_GRIP and "left_r5" in g:   # (round 5: the folded legs where the mesh has them, the palm under them)
            pt = Vector((g["left_r5"][0], 0, g["left_r5"][1])); a, b = g["left_r5"][2], g["left_r5"][3]
            if g["left_r5"][4] > 0: up = math.radians(g["left_r5"][4])
        palm = sq(Vector((0, math.cos(up), math.sin(up))), axis)
        rnd = cross(axis, palm).normalized()
        if rnd.z > 0: rnd = -rnd
        fw = math.radians(GUARD_TILT)
        fing = (rnd * math.cos(fw) + axis * math.sin(fw)).normalized()
        out["L"] = dict(point=pt, palm=palm, fingers=fing, reach=radius(axis, across, a, b, -palm), along=LEFT_ALONG, axis=axis, a=a, b=b)
    return out

# ---------------------------------------------------------------- scene
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.import_scene.fbx(filepath=MESHY + A["body"] + "/" + A["body"] + ".fbx", automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in scene.objects if o.type == "ARMATURE"][0]
body = [o for o in scene.objects if o.type == "MESH"][0]
PB = arm.pose.bones
for pb in PB: pb.rotation_mode = "QUATERNION"
AW = arm.matrix_world.copy()            # armature space (cm) -> world (m)
AWi = AW.inverted()
def upd(): bpy.context.view_layer.update()

def textured(obj, folder, name):
    """A plain PBR material from the textures rig_meshy / prep_meshy_gun wrote next to the FBX."""
    mat = bpy.data.materials.new(name + "_M"); mat.use_nodes = True
    nt = mat.node_tree; bsdf = nt.nodes.get("Principled BSDF")
    def tex(suffix, colour):
        p = folder + name + suffix
        if not os.path.exists(p): return None
        n = nt.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(p)
        if not colour: n.image.colorspace_settings.name = "Non-Color"
        return n
    b = tex("_BaseColor_Clean.png", True) or tex("_BaseColor.png", True)
    if b: nt.links.new(b.outputs["Color"], bsdf.inputs["Base Color"])
    r = tex("_Roughness.png", False)
    if r: nt.links.new(r.outputs["Color"], bsdf.inputs["Roughness"])
    else: bsdf.inputs["Roughness"].default_value = 0.6
    m = tex("_Metallic.png", False)
    if m: nt.links.new(m.outputs["Color"], bsdf.inputs["Metallic"])
    n = tex("_Normal.png", False)
    if n:
        nm = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(n.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    obj.data.materials.clear(); obj.data.materials.append(mat)

textured(body, MESHY + A["body"] + "/", A["body"])

# The soldier's frame (the UE4 mannequin faces -Y once imported, its right side is -X).
FWD, RGT, UP = Vector((0, -1, 0)), Vector((-1, 0, 0)), Vector((0, 0, 1))
def B(f, r, u): return FWD * f + RGT * r + UP * u          # body frame (cm) -> armature space
def toB(v): return Vector((v.dot(FWD), v.dot(RGT), v.dot(UP)))   # armature-space vector -> (fwd, right, up)

def ue_axes(p, y, r):
    """FRotationMatrix's X, Y, Z axes for (pitch, yaw, roll) in degrees, in UE coordinates (fwd, right, up)."""
    p, y, r = math.radians(p), math.radians(y), math.radians(r)
    SP, CP, SY, CY, SR, CR = math.sin(p), math.cos(p), math.sin(y), math.cos(y), math.sin(r), math.cos(r)
    X = Vector((CP * CY, CP * SY, SP))
    Y = Vector((SR * SP * CY - CR * SY, SR * SP * SY + CR * CY, -SR * CP))
    Z = Vector((-(CR * SP * CY + SR * SY), CY * SR - CR * SP * SY, CR * CP))
    return X, Y, Z

class GunPlace:
    """Weapon space -> armature space: a point p (fwd, right, up cm on the gun) goes to O + X*p.x + Y*p.y + Z*p.z."""
    def __init__(self, pitch, yaw, roll):
        X, Y, Z = ue_axes(pitch, yaw, roll)
        self.X, self.Y, self.Z = B(*X), B(*Y), B(*Z)
        self.O = Vector((0, 0, 0)); self.pyr = (pitch, yaw, roll)
    def dir(self, v): return self.X * v.x + self.Y * v.y + self.Z * v.z
    def pt(self, v): return self.O + self.dir(v)
    def put(self, weapon_pt, at): self.O = at - self.dir(weapon_pt)

def H(n): return PB[n].head.copy()
def rot_about(n, q, pivot=None):
    pb = PB[n]; p = pivot if pivot is not None else pb.head.copy()
    pb.matrix = Matrix.Translation(p) @ q.to_matrix().to_4x4() @ Matrix.Translation(-p) @ pb.matrix
    upd()
def aim_bone(n, child_head, target):
    v = child_head - H(n); t = target - H(n)
    if v.length < 1e-4 or t.length < 1e-4: return
    rot_about(n, v.rotation_difference(t))
def rest():
    for pb in PB: pb.matrix_basis = Matrix.Identity(4)
    upd()

L_UP = (H("lowerarm_r") - H("upperarm_r")).length
L_LO = (H("hand_r") - H("lowerarm_r")).length
HAND_LEN = (H("middle_01_r") - H("hand_r")).length
log("arm lengths upper %.1f fore %.1f hand %.1f" % (L_UP, L_LO, HAND_LEN))

def solve_arm(side, wrist, pole):
    """Two bones to put the wrist at `wrist`, the elbow out toward `pole` (armature space). Returns how far it fell short."""
    s = side
    S = H("upperarm_" + s); d = wrist - S; dist = d.length
    l1 = (H("lowerarm_" + s) - S).length; l2 = (H("hand_" + s) - H("lowerarm_" + s)).length
    short = max(0.0, dist - (l1 + l2 - 0.05))
    dist = min(dist, l1 + l2 - 0.05); u = d.normalized()
    a = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist); h = math.sqrt(max(l1 * l1 - a * a, 0.0))
    p = (pole - u * pole.dot(u)).normalized()
    E = S + u * a + p * h
    aim_bone("upperarm_" + s, H("lowerarm_" + s), E)
    aim_bone("lowerarm_" + s, H("hand_" + s), S + u * dist)
    return short, E

def hand_frame(s):
    F = (H("middle_01_" + s) - H("hand_" + s)).normalized()
    Ac = (H("index_01_" + s) - H("pinky_01_" + s))
    Ac = (Ac - F * Ac.dot(F)).normalized()
    P = Ac.cross(F) if s == "r" else F.cross(Ac)     # the way the palm faces (right-handed space)
    return F, P

def orient_hand(s, F_t, P_t):
    F_t = F_t.normalized(); P_t = (P_t - F_t * P_t.dot(F_t)).normalized()
    F, P = hand_frame(s)
    M0 = Matrix((F, P, F.cross(P))).transposed(); M1 = Matrix((F_t, P_t, F_t.cross(P_t))).transposed()
    rot_about("hand_" + s, (M1 @ M0.inverted()).to_quaternion())

def curl_finger(s, finger, angles, palm):
    for i, ang in enumerate(angles):
        n = "%s_%02d_%s" % (finger, i + 1, s)
        nxt = "%s_%02d_%s" % (finger, i + 2, s)
        tip = H(nxt) if nxt in PB else PB[n].tail.copy()
        F = (tip - H(n)).normalized()
        K = F.cross(palm).normalized()
        if K.length < 0.5: continue
        rot_about(n, Quaternion(K, math.radians(ang)))

def wrap_hand(s, trigger, **ctx):   # (ctx: the gun, its placement and the hold - Tools/Blender/hand_poses.py fits the fingers to the mesh with them)
    F, P = hand_frame(s)
    if s == "r":
        curl_finger(s, "middle", (70, 80, 45), P); curl_finger(s, "ring", (74, 80, 45), P); curl_finger(s, "pinky", (78, 78, 40), P)
        if trigger: curl_finger(s, "index", (18, 42, 22), P)       # zs.Grip.TriggerBend: hooked into the guard, on the trigger
        else: curl_finger(s, "index", (10, 12, 8), P)
        curl_finger(s, "thumb", (10, 30, 25), P)                    # round the left side of the grip
    else:
        # (about 115 degrees in all: up the far side of the fore-end, the tips at its top edge - 160 closed them into a fist
        # whose tips came up over the top of the gun)
        curl_finger(s, "index", (40, 45, 25), P); curl_finger(s, "middle", (44, 48, 28), P); curl_finger(s, "ring", (46, 48, 28), P); curl_finger(s, "pinky", (48, 46, 26), P)
        curl_finger(s, "thumb", (5, 20, 15), P)

# ---------------------------------------------------------------- the rows: stance + where the arms and the gun go
# Each carry is the right arm by angles from the torso (period photographs and manuals: upper arm hanging, back
# `ub` degrees and out `uo`; forearm `fd` below level, `fi` in toward the belt buckle) and the gun's angles from the
# facing (pitch + up, yaw + to the right, roll + right side down: FRotator). Values per gun from the research tables.
CARRY = {   #           ub  uo  fd  fi   pitch  yaw  roll
    "Garand":   dict(arm=(12, 12, 15, 22), gun=(5, -30, -8)),    # low port: level at the navel, butt by the right hip, muzzle across to the left
    "G41":      dict(arm=(12, 12, 18, 22), gun=(-6, -26, -8)),   # the same, the nose-heavy muzzle a little lower
    "G41B":     dict(arm=(12, 12, 18, 22), gun=(-6, -26, -8)),   # the captured one: the same rifle under a scope
    "Thompson": dict(arm=(18, 10, 28, 12), gun=(2, -12, -4)),    # waist: grip at the right hip, butt under the forearm against the side
    "MP40":     dict(arm=(20, 10, 30, 12), gun=(-12, -18, -4)),  # hip ready: grip by the right hip, muzzle down 10-20 and across
    "BAR":      dict(arm=(14, 10, 36, 14), gun=(-3, -20, -6)),   # low port, lower and heavier: the weight straightens the arms
    "MG42":     dict(arm=(16, 6, 10, 38), gun=(2, -46, -4)),      # across the belt, the grip at the centre line, the muzzle well left: the only carry on this rig where the left hand reaches the bipod without sliding back into the drum (round 5; it was 8 4 20 26 / 0 -34 -4, 10 cm short)
}
CARRY.update({   # the raid: a patrol ready - butt high by the shoulder's front, the muzzle down and across; the machine guns at the belt
    "SFCQB": dict(arm=(26, 8, 26, 24), gun=(-14, -34, -6)), "SFSCAR": dict(arm=(24, 8, 26, 24), gun=(-14, -32, -6)),
    "SFDMR": dict(arm=(14, 11, 20, 20), gun=(-8, -28, -8)), "SFLMG": dict(arm=(14, 10, 32, 14), gun=(-6, -22, -6)),
    "SFShot": dict(arm=(16, 10, 22, 16), gun=(-10, -24, -6)), "SFAK": dict(arm=(18, 10, 26, 14), gun=(-10, -20, -4)),
    "SFPKM": dict(arm=(14, 10, 36, 14), gun=(-3, -20, -6)), "SFSVD": dict(arm=(12, 12, 16, 22), gun=(-4, -28, -8)),
    "SFM4": dict(arm=(24, 8, 26, 24), gun=(-14, -32, -6)), "SF416": dict(arm=(24, 8, 26, 24), gun=(-14, -32, -6)),
    "SFMK48": dict(arm=(14, 10, 32, 14), gun=(-6, -22, -6)), "SFBolt": dict(arm=(14, 11, 20, 20), gun=(-8, -28, -8)), "SFPDW": dict(arm=(26, 8, 26, 24), gun=(-14, -34, -6))})
SPRINT = dict(ub=-6, fd=-8, pitch=0)   # held tighter, a little higher, against the lean
# (--carry "Gun:ub,uo,fd,fi,pitch,yaw,roll;Gun:...": try other carries without editing the table)
for e in [x for x in A.get("carry", "").split(";") if ":" in x]:
    n, v = e.split(":"); v = [float(t) for t in v.split(",")]
    CARRY[n] = dict(arm=tuple(v[:4]), gun=tuple(v[4:7]))

# Round 6 (holds-r6): --r6 "MG42:<the 19 numbers of zs.Hold.R6.MG42>;BAR:..." poses the game's round-6 stance rows here, so a
# row can be checked on the real meshes (does the left hand reach, where is the elbow) before it goes into the game.
# Rows: the carries (idle, walk, sprint, crouch) take numbers 0-6, 11, 12, 17; the new row "hip" (the gun up and
# pointed without its sights: under the arm, or the butt in the shoulder with the head up) takes 7-10, 13, 14, 18.
R6 = {}
for e in [x for x in A.get("r6", "").split(";") if ":" in x]:
    n, v = e.split(":"); R6[n] = [float(t) for t in v.replace(",", " ").replace("_", " ").split()]

def stance(row):
    rest()
    # shoulders down and relaxed (zs.Grip.ShoulderDrop): each collarbone turned down
    for s, sg in (("r", 1), ("l", -1)):
        rot_about("clavicle_" + s, Quaternion(FWD, math.radians(6 * sg)))
    def leg(s, hip_fwd, knee):
        rot_about("thigh_" + s, Quaternion(RGT, math.radians(hip_fwd)))
        rot_about("calf_" + s, Quaternion(RGT, math.radians(-knee)))
    def lean(deg, turn=0.0):
        rot_about("spine_01", Quaternion(RGT, math.radians(-deg * 0.5)))
        rot_about("spine_02", Quaternion(RGT, math.radians(-deg * 0.5)))
        if turn: rot_about("spine_01", Quaternion(UP, math.radians(turn)))
    if row == "idle":
        leg("l", 4, 6); leg("r", 2, 6); lean(4)
    elif row == "walk":
        leg("l", 22, 12); leg("r", -14, 18); lean(7)
    elif row == "sprint":
        leg("l", 36, 34); leg("r", -18, 48); lean(20)
    elif row == "aimed":
        # half-faced right, left foot forward, leaning into the gun (FM 23-5, the British Thompson pamphlet)
        rot_about("pelvis", Quaternion(UP, math.radians(-28)))
        leg("l", 14, 10); leg("r", -8, 6)
        lean(10, turn=10)
        rot_about("neck_01", Quaternion(RGT, math.radians(-10)))
    elif row == "hip":
        leg("l", 12, 12); leg("r", -8, 10); lean(2)
    elif row == "crouch":
        leg("l", 56, 80); leg("r", 24, 84); lean(24)
    # face the head ahead (the spine's turn and lean undone at the neck, a little looking-down kept)
    upd()

def ground():
    z = min(H("ball_l").z, H("ball_r").z, H("foot_l").z - 4, H("foot_r").z - 4)
    return z

rest()
EYE_LOCAL = PB["head"].matrix.inverted() @ (H("head") + FWD * 9.5 + RGT * 3.4 + UP * 7.5)   # the right eye, in the head's frame
def eye_point():
    return PB["head"].matrix @ EYE_LOCAL

def carry_arm(gname, row):
    """FK the right arm to the period carry; returns the wrist point (armature space)."""
    ub, uo, fd, fi = CARRY[gname]["arm"]
    if row == "sprint": ub += SPRINT["ub"]; fd += SPRINT["fd"]
    S = H("upperarm_r")
    # the torso's own frame (the lean / crouch carry the arm with them)
    tz = (H("neck_01") - H("pelvis")).normalized()
    tf = (FWD - tz * FWD.dot(tz)).normalized()
    tr = (RGT - tz * RGT.dot(tz) - tf * RGT.dot(tf)).normalized()
    ua = (-tz * math.cos(math.radians(ub)) - tf * math.sin(math.radians(ub)))
    ua = (ua * math.cos(math.radians(uo)) + tr * math.sin(math.radians(uo))).normalized()
    E = S + ua * L_UP
    # the forearm: from level ahead, down fd and in fi - in the facing frame (the forearm stays near level as he leans)
    fa = (FWD * math.cos(math.radians(fd)) - UP * math.sin(math.radians(fd)))
    fa = (fa * math.cos(math.radians(fi)) - RGT * math.sin(math.radians(fi))).normalized()
    return E + fa * L_LO, E

def place_row(gname, row):
    g = GUNS[gname]
    carry = row != "aimed" or gname == "MG42"
    hd = holds(g, LEFT_BACK + (g.get("carry_back", 6.0) if carry else 0.0))
    if FIT_REACH: FIT_REACH(gname, hd)   # (hand_poses.py: each palm onto the gun's real surface)
    info = {}
    v6 = R6.get(gname)
    r6hip = bool(v6) and row == "hip" and v6[10] > 0.5
    r6carry = bool(v6) and row in ("idle", "walk", "sprint", "crouch") and v6[6] > 0.5
    if r6hip or r6carry:
        twist, back, eb = (v6[13], -v6[14], v6[18]) if r6hip else (v6[11], v6[12], v6[17])
        # the chest turned (+ = the left shoulder forward) and leaned (+ = back) over the hips; the head kept to the front
        for bn, k in (("spine_01", 0.3), ("spine_02", 0.35), ("spine_03", 0.35)):
            rot_about(bn, Quaternion(UP, math.radians(-twist * k)))
            rot_about(bn, Quaternion(RGT, math.radians(back / 3.0)))
        for bn in ("neck_01", "head"):
            rot_about(bn, Quaternion(UP, math.radians(twist * 0.45)))
        if r6hip:
            base = H("upperarm_r") if v6[10] > 1.5 else H("pelvis")
            P = GunPlace(0, 0, 0); at = base + B(v6[7], v6[8], v6[9])
        else:
            base = H("clavicle_r") if v6[6] > 1.5 else H("pelvis")
            P = GunPlace(v6[3], v6[4], v6[5]); at = base + B(v6[0], v6[1], v6[2])
        P.put(hd["R"]["point"], at)
        pole_r = (-UP - FWD * 1.5 * eb + RGT * 0.25).normalized()   # (the game's hanging elbow, pushed back by zs.Grip.ElbowBack)
        pole_l = (-RGT * 0.45 - FWD * 0.1 - UP * 1.0)
        info["r6"] = "hip" if r6hip else "carry"
    elif row != "aimed" or gname == "MG42":
        if row == "aimed":     # the MG 42 aimed is the assault fire from the hip: butt clamped under the right forearm
            P = GunPlace(-2, -14, 0)
            wrist, E = None, None
            ub, uo, fd, fi = (16, 6, 24, 20)
            S = H("upperarm_r")
            ua = (-UP * math.cos(math.radians(ub)) - FWD * math.sin(math.radians(ub)))
            ua = (ua * math.cos(math.radians(uo)) + RGT * math.sin(math.radians(uo))).normalized()
            E = S + ua * L_UP
            fa = (FWD * math.cos(math.radians(fd)) - UP * math.sin(math.radians(fd)))
            fa = (fa * math.cos(math.radians(fi)) - RGT * math.sin(math.radians(fi))).normalized()
            wrist = E + fa * L_LO
        else:
            p, y, r = CARRY[gname]["gun"]
            if row == "sprint": p += SPRINT["pitch"]
            P = GunPlace(p, y, r)
            wrist, E = carry_arm(gname, row)
        R = hd["R"]
        w_weapon = R["point"] - R["palm"] * (R["reach"] + PALM_GAP * HAND_LEN) - R["fingers"] * (R["along"] * HAND_LEN)
        P.put(w_weapon, wrist)
        pole_r = (E - H("upperarm_r")).normalized()      # the elbow where the period arm has it
        pole_r = pole_r + (wrist - H("upperarm_r")).normalized() * 0.0
        pole_l = (-RGT * 0.45 - FWD * 0.1 - UP * 1.0)
    else:
        # aimed from the shoulder: level on the target, the butt in the pocket inside the right shoulder joint
        P = GunPlace(0, 0, 0)
        pocket = H("upperarm_r") + FWD * 6.0 - RGT * 5.0 - UP * 3.0
        P.put(Vector((g["butt"][0], 0, g["butt"][1])), pocket)
        # the sight line at the eye: the head comes down onto the comb (FM 23-5: cheek pressed on the stock)
        sight = P.pt(Vector((g["sight"][0], 0, g["sight"][1])))
        eye = eye_point()
        drop = eye.z - sight.z
        # bow the neck and head toward the stock: pitch down, roll right
        if drop > 0:
            rot_about("neck_01", Quaternion(RGT, math.radians(-min(drop * 1.1, 18))))
            rot_about("head", Quaternion(FWD, math.radians(8)))
            rot_about("head", Quaternion(RGT, math.radians(-min(drop * 0.6, 10))))
        eye = eye_point()
        info["eye_to_sight_cm"] = round((eye - P.pt(Vector((g["sight"][0], 0, g["sight"][1])))).length, 1)
        info["eye_above_sight_cm"] = round(eye.z - P.pt(Vector((g["sight"][0], 0, g["sight"][1]))).z, 1)
        pole_r = (RGT * 0.62 - FWD * 0.15 - UP * 0.78)     # elbow out about 35-40 degrees, well under the shoulder
        pole_l = (-RGT * 0.1 - UP * 1.0)                    # the left elbow under the gun
    # hands onto the gun. Each hand may turn about its palm (the bar runs across the palm on a slant, as real grips do)
    # to keep the wrist straight: the turn that leaves the least bend between forearm and hand is kept (searched).
    out = {}
    for s, key, pole in (("r", "R", pole_r), ("l", "L", pole_l)):
        h = hd[key]
        up_bar = (h["axis"] - h["palm"] * h["axis"].dot(h["palm"])).normalized()
        if up_bar.z < 0 and s == "r": up_bar = -up_bar
        if s == "l" and up_bar.x < 0: up_bar = -up_bar            # left: + turns the fingers toward the muzzle
        best = None
        keep = {bn: PB[bn].matrix_basis.copy() for bn in PB.keys() if bn.endswith("_" + s) and not bn.startswith(("thigh", "calf", "foot", "ball", "ik_"))}
        for t in (TURN_RANGE(s, h, row) if TURN_RANGE else range(-50, 60, 5)):
            for bn, m in keep.items(): PB[bn].matrix_basis = m
            upd()
            tr = math.radians(t)
            # fingers turned about the palm toward the bar's run (the game's zs.Grip.RightTilt / GuardTilt do this)
            fx = (h["fingers"] * math.cos(tr) + up_bar * math.sin(tr)).normalized()
            w = h["point"] - h["palm"] * (h["reach"] + PALM_GAP * HAND_LEN) - fx * (h["along"] * HAND_LEN)
            short, E = solve_arm(s, P.pt(w), pole)
            orient_hand(s, P.dir(fx), P.dir(h["palm"]))
            F_h, _ = hand_frame(s)
            bend = math.degrees(math.acos(max(-1, min(1, (H("hand_" + s) - H("lowerarm_" + s)).normalized().dot(F_h)))))
            score = bend + 4.0 * short + 0.25 * abs(t)
            if best is None or score < best[0]: best = (score, t, fx, bend)
        _, t, fx, bend = best
        if s == "l" and short > 0.5 and "housing" not in g:
            slide = min(short + 1.0, g.get("max_slide", 14.0))
            h = dict(h); h["point"] = h["point"] - h["axis"] * slide
            info["left_slid_back_cm"] = round(slide, 1)
        for bn, m in keep.items(): PB[bn].matrix_basis = m
        upd()
        w = h["point"] - h["palm"] * (h["reach"] + PALM_GAP * HAND_LEN) - fx * (h["along"] * HAND_LEN)
        short, E = solve_arm(s, P.pt(w), pole)
        orient_hand(s, P.dir(fx), P.dir(h["palm"]))
        wrap_hand(s, trigger=(s == "r"), gname=gname, g=g, P=P, h=h, row=row, info=info)
        out[s] = dict(short=round(short, 2), elbow=E, tilt=t, bend=round(bend, 1))
    info["hand_turn_deg"] = {"r": out["r"]["tilt"], "l": out["l"]["tilt"]}
    info["wrist_bend_deg"] = {"r": out["r"]["bend"], "l": out["l"]["bend"]}
    # measurements in the facing frame
    S = H("upperarm_r"); E = out["r"]["elbow"]
    ua = (E - S).normalized()
    info["right_upperarm_from_vertical_deg"] = round(math.degrees(math.acos(max(-1, min(1, -ua.dot(UP))))), 1)
    info["right_elbow_out_deg"] = round(math.degrees(math.atan2(ua.dot(RGT), -ua.dot(UP))), 1)
    info["right_elbow_below_shoulder_cm"] = round(S.z - E.z, 1)
    F_h, P_h = hand_frame("r")
    fore = (H("hand_r") - H("lowerarm_r")).normalized()
    info["right_wrist_bend_deg"] = round(math.degrees(math.acos(max(-1, min(1, fore.dot(F_h))))), 1)
    info["short_cm"] = {"r": out["r"]["short"], "l": out["l"]["short"]}
    grip_pt = P.pt(hd["R"]["point"])
    eyeanchor = P.pt(Vector((g["sight"][0] - g["relief"], 0, g["sight"][1])))
    info["grip_from_pelvis"] = [round(x, 1) for x in toB(grip_pt - H("pelvis"))]
    info["grip_from_clavicle"] = [round(x, 1) for x in toB(grip_pt - H("clavicle_r"))]   # = zs.Hold.Period*'s first three (at this arm length)
    info["arm_len"] = round(L_UP + L_LO, 1)
    info["grip_from_head"] = [round(x, 1) for x in toB(grip_pt - H("head"))]
    info["sight_from_head"] = [round(x, 1) for x in toB(eyeanchor - H("head"))]   # = zs.Hold.LowReady's first three
    info["pitch_yaw_roll"] = list(P.pyr)
    info["butt_from_pelvis"] = [round(x, 1) for x in toB(P.pt(Vector((g["butt"][0], 0, g["butt"][1]))) - H("pelvis"))]
    info["pelvis_from_head"] = [round(x, 1) for x in toB(H("pelvis") - H("head"))]
    return P, info

# ---------------------------------------------------------------- guns as objects
gun_obj = {}
for gname in A["guns"].split(","):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=MESHY + "SM_ZS_%s/SM_ZS_%s.fbx" % (gname, gname))
    new = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    o = new[0]
    bpy.context.view_layer.objects.active = o
    for x in new: x.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    textured(o, MESHY + "SM_ZS_%s/" % gname, "SM_ZS_" + gname)
    o.hide_render = True
    gun_obj[gname] = o

def set_gun(o, P):
    """The gun mesh (Blender: barrel along -Y, right -X, up +Z, metres) to the placement (armature space, cm)."""
    # mesh local L(p) = (-p.y, -p.x, p.z)/100 for a weapon-space point p; world = AW @ (O + X p.x + Y p.y + Z p.z)
    Lm = Matrix(((0, -1, 0), (-1, 0, 0), (0, 0, 1))) * 0.01          # weapon (cm) -> mesh local (m)
    Wm = Matrix((P.X, P.Y, P.Z)).transposed()                         # weapon (cm) -> armature (cm)
    lin = AW.to_3x3() @ Wm @ Lm.inverted()
    M = lin.to_4x4(); M.translation = AW @ P.O
    o.matrix_world = M

# ---------------------------------------------------------------- stage, lights, camera
bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, 0))
floor = bpy.context.active_object
fm = bpy.data.materials.new("Floor"); fm.use_nodes = True
fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.33, 0.31, 0.28, 1)
fm.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.9
floor.data.materials.append(fm)
world = bpy.data.worlds.new("W"); scene.world = world; world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.42, 0.45, 0.5, 1)
world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9
sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN")); scene.collection.objects.link(sun)
sun.data.energy = 3.2; sun.rotation_euler = (math.radians(50), math.radians(10), math.radians(150))
fill = bpy.data.objects.new("Fill", bpy.data.lights.new("Fill", "SUN")); scene.collection.objects.link(fill)
fill.data.energy = 1.0; fill.rotation_euler = (math.radians(60), 0, math.radians(-40))
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); scene.collection.objects.link(cam); scene.camera = cam
cam.data.sensor_fit = "HORIZONTAL"; cam.data.angle = math.radians(84 * 0.5)   # (the close-ups: narrower than the game's 84 so the hands read)
scene.render.resolution_x, scene.render.resolution_y = RES
scene.render.image_settings.file_format = "PNG"
try:
    scene.render.engine = "BLENDER_EEVEE_NEXT" if A["engine"] == "eevee" and "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else ("BLENDER_EEVEE" if A["engine"] == "eevee" else "BLENDER_WORKBENCH")
except Exception:
    scene.render.engine = "BLENDER_WORKBENCH"
if scene.render.engine == "BLENDER_WORKBENCH":
    scene.display.shading.color_type = "TEXTURE"; scene.display.shading.light = "STUDIO"
scene.view_settings.view_transform = "AgX" if "AgX" in [i.identifier for i in scene.view_settings.bl_rna.properties["view_transform"].enum_items] else "Filmic"
log("engine", scene.render.engine)

def look(cam_pos, target):
    cam.location = cam_pos
    d = (target - cam_pos).normalized()
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()

GAME_FOV = 80   # (the game's camera, measured off its pictures: about 80 degrees across at 16:9)

def shoot(view, path):
    """The game's test cameras: zs.CamInspect 1 (right), 2 (front-left) at 175 cm round the hands; the shoulder camera."""
    hands = AW @ ((H("hand_r") + H("hand_l")) * 0.5)
    f, r, u = AW.to_3x3() @ FWD, AW.to_3x3() @ RGT, Vector((0, 0, 1))
    f.normalize(); r.normalize()
    if view == "side":
        d = (r + f * 0.35 + u * 0.2).normalized(); cam.data.angle = math.radians(GAME_FOV); look(hands + d * 1.75, hands)
    elif view == "front":
        d = (f - r * 0.6 + u * 0.25).normalized(); cam.data.angle = math.radians(GAME_FOV); look(hands + d * 1.75, hands)
    elif view == "hands":    # (close on the hands from the right, above: the wrists, the fingers, the trigger finger)
        d = (r + f * 0.5 + u * 0.45).normalized(); cam.data.angle = math.radians(40); look(hands + d * 0.85, hands)
    elif view == "handsl":   # (close from the front left: the support hand under the fore-end)
        d = (f - r * 0.8 + u * 0.4).normalized(); cam.data.angle = math.radians(40); look(hands + d * 0.85, hands)
    else:
        head = AW @ H("head"); cam.data.angle = math.radians(GAME_FOV)
        pos = head - f * 1.62 + r * 0.42 + u * 0.08   # (the game's shoulder camera: zs.Raid.CamDist 162, the hero lower left)
        look(pos, pos + f * 10 + Vector((0, 0, -10 * math.tan(math.radians(4)))))
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)

numbers = {}
for gname in (A["guns"].split(",") if A.get("mode", "render") == "render" else []):   # (--mode lib: hand_poses.py runs the rows itself)
    for o in gun_obj.values(): o.hide_render = True
    gun_obj[gname].hide_render = False
    for ri, row in enumerate(A["rows"].split(",")):
        stance(row)
        P, info = place_row(gname, row)
        # feet on the floor
        arm.location.z = 0; upd()
        gz = (AW @ Vector((0, 0, ground()))).z
        arm.location.z = -gz + 0.01; upd()
        global_AW = arm.matrix_world.copy()
        AW = global_AW; AWi = AW.inverted()
        set_gun(gun_obj[gname], P)
        numbers.setdefault(gname, {})[row] = info
        log(gname, row, json.dumps(info))
        for vi, view in enumerate([v for v in A["views"].split(",") if v]):
            shoot(view, OUT + "%s_%d%s_%d%s.png" % (gname, ri + 1, row, vi + 1, view))
if A.get("mode", "render") == "render":
    json.dump(numbers, open(OUT + "hold_numbers.json", "w"), indent=1)
    log("done", OUT)
