# The hands on each 1947 gun, made in Blender on the game's own skeleton and gun meshes (round 5, 20 Dec 2026).
# The owner: "their hands, their wrists, their fingers ... it's got to look proper"; "his fingers are on the trigger always".
#
# For each gun it stands the game's soldier with the gun as Tools/Blender/hold_reference.py does (the carry and the aim),
# puts each palm on the gun's REAL surface (rays at the mesh, not the game's box), then poses the fingers one by one:
#   right hand - middle, ring and little finger closed round the pistol grip / the stock's wrist until they meet the mesh;
#                the index finger through the guard, its pad on the trigger; the thumb over the top of a stock wrist, or
#                round the left side of a pistol grip;
#   left hand  - the palm under the handguard, four fingers closed round it until they meet the mesh, the thumb along
#                its left side (MP 40: round the magazine housing; MG 42: on the folded bipod legs).
# It writes, per gun:
#   Saved/Blender/Hands/A_ZS_Hand_<Gun>.fbx   two frames, finger bones only posed: 1 = the carry, 2 = aimed
#                                             (Tools/Import/import_hand_poses.py -> /Game/ZS_Imported/Animations/Hands)
#   Saved/Blender/Hands/hand_table.json       the numbers (hand turns, palm reach, wrist bends, reach, the carry)
#   Source/Zombieshooter/Private/Weapons/ZSGunHoldTable.inl   the per-gun hold table the game compiles in
#   Saved/AB/blender_r5/<Gun>_<row>_<view>.png  close-ups of both hands
#
# Run: blender -b --factory-startup --python Tools/Blender/hand_poses.py -- [--guns Garand,BAR] [--body SK_ZS_US_T1]
#      [--render 1] [--res 960x540] [--inl 1]
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/")   # (the raid guns, --guns SF...: --body SK_ZS_Seal_Assault)
ROOT5 = os.path.dirname(os.path.dirname(HERE))
_argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
_my = {"guns": "Garand,Thompson,BAR,MP40,MG42,G41,G41B", "body": "SK_ZS_US_T1", "render": "1", "res": "960x540", "inl": "1",
       "out": ROOT5 + "/Saved/AB/blender_r5"}
for i in range(0, len(_argv) - 1, 2):
    _my[_argv[i].lstrip("-")] = _argv[i + 1]
sys.argv = sys.argv[:sys.argv.index("--")] if "--" in sys.argv else sys.argv
sys.argv += ["--", "--carry", _my.get("carry", ""), "--mode", "lib", "--guns", _my["guns"], "--body", _my["body"], "--res", _my["res"], "--out", _my["out"]]
exec(compile(open(HERE + "/hold_reference.py").read(), HERE + "/hold_reference.py", "exec"), globals())

from mathutils.bvhtree import BVHTree

HANDS_OUT = ROOT + "/Saved/Blender/Hands/"
os.makedirs(HANDS_OUT, exist_ok=True)

# The trigger's front face in weapon space (X toward the muzzle, Z up; cm), read off each gun's grid_side.png.
TRIGGER = {"Garand": (-20.0, -3.0), "Thompson": (-10.3, 6.3), "BAR": (-22.3, 1.6), "MP40": (-9.3, 3.7), "MG42": (-24.4, 1.8),
           "G41": (-21.0, -1.7), "G41B": (-20.6, -2.3),
           "SFCQB": (-13.1, 0.6), "SFSCAR": (-12.6, -1.2), "SFDMR": (-21.0, -2.2), "SFLMG": (-11.9, -2.0), "SFShot": (-13.8, 0.3), "SFAK": (-11.8, 2.8),
           "SFPKM": (-22.1, 2.6), "SFSVD": (-27.8, -4.6),
           "SFM4": (-9.3, 2.0), "SF416": (-7.3, 1.5), "SFMK48": (-10.9, -2.9), "SFBolt": (-20.8, -1.6), "SFPDW": (5.7, 5.4)}
FINGERS = ("thumb", "index", "middle", "ring", "pinky")
R_FINGER, R_TIP = 0.85, 0.7     # a finger's half thickness, cm

# ---------------------------------------------------------------- each gun's mesh, in weapon space
bvh = {}
for gname, o in gun_obj.items():
    me = o.data
    verts = [Vector((-v.co.y * 100.0, -v.co.x * 100.0, v.co.z * 100.0)) for v in me.vertices]
    polys = [tuple(p.vertices) for p in me.polygons]
    bvh[gname] = BVHTree.FromPolygons(verts, polys)
    log("mesh", gname, len(verts), "verts")

RIGHT_UP = {}   # per gun: cm the right hand sits further up its grip (toward the trigger) so the index reaches it
def fit_reach(gname, hd):
    """Each palm onto the gun's real surface: rays from outside along the palm's facing, the median of what they hit."""
    hd["R"]["point"] = hd["R"]["point"] + hd["R"]["axis"] * RIGHT_UP.get(gname, 0.0)
    def cross(a, b): return Vector((a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x))
    for key in ("R", "L"):
        h = hd[key]
        got = []
        for da in (-1.5, 0.0, 1.5):
            for df in (-0.8, 0.0, 0.8):
                o = h["point"] + h["axis"] * da + h["fingers"] * df - h["palm"] * 14.0
                hit = bvh[gname].ray_cast(o, h["palm"], 20.0)
                if hit[0] is not None:
                    got.append(14.0 - hit[3])
        if len(got) >= 4:
            got.sort()
            real = got[len(got) // 2]
            adj = max(-1.5, min(2.5, real - h["reach"]))
        else:
            adj = 0.0
        h["reach_game"] = h["reach"]
        h["reach"] = h["reach"] + adj
        h["reach_adj"] = adj
FIT_REACH = fit_reach
USE_R5_GRIP = True

def turn_range(s, h, row):
    """How far a hand may turn about its palm for a straight wrist and still hold the thing: a pistol grip or a housing
    is held square (the fingers go round it level), a stock wrist or a handguard lies across the palm on a slant."""
    upright = abs(h["axis"].z) >= 0.65
    if upright: return range(-15, 25, 5)
    return range(0, 65, 5) if s == "r" else range(-10, 50, 5)
TURN_RANGE = turn_range

def to_w(P, v):
    d = v - P.O
    return Vector((d.dot(P.X), d.dot(P.Y), d.dot(P.Z)))

def rot_pts(pts, j, K, deg):
    """Points pts[j+1:] turned about pts[j] round K."""
    q = Quaternion(K, math.radians(deg))
    return pts[:j + 1] + [pts[j] + q @ (p - pts[j]) for p in pts[j + 1:]]

def chain(s, finger):
    n = ["%s_%02d_%s" % (finger, i, s) for i in (1, 2, 3)]
    h = [H(x) for x in n]
    tip = h[2] + (h[2] - h[1]).normalized() * ((h[2] - h[1]).length * 0.85)
    return n, h + [tip]

def touches(gname, P, a, b, r, ts=(0.6, 0.8, 1.0)):
    for t in ts:
        if bvh[gname].find_nearest(to_w(P, a.lerp(b, t)), r)[0] is not None:
            return True
    return False

def close_finger(s, finger, gname, P, palm, relaxed=(50, 60, 35), maxb=(95, 105, 80)):
    """One finger closed round the gun: each joint bends until its segment meets the mesh."""
    names, pts = chain(s, finger)
    turns = []
    for j in range(3):
        F = (pts[j + 1] - pts[j]).normalized()
        K = F.cross(palm).normalized()
        r = R_TIP if j == 2 else R_FINGER
        # Swept from open to closed: past any stretch where it would be inside the gun (a finger that pokes into the
        # receiver when straight), then on until it meets the mesh.
        b = -9.0 if j == 0 else 0.0
        free = None; found = None
        while b <= maxb[j]:
            e = rot_pts(pts, j, K, b)[j + 1]
            if free is None:
                if not touches(gname, P, pts[j], e, r * 0.55): free = b
            elif touches(gname, P, pts[j], e, r):
                found = b - 3.0; break
            b += 3.0
        if free is None: found = relaxed[j]                       # in the gun whatever it does: a relaxed curl
        elif found is None: found = max(free, relaxed[j])         # never meets the gun
        found = max(found, free if free is not None else found)
        pts = rot_pts(pts, j, K, found)
        turns.append((names[j], K.copy(), found))
    return turns, pts

def trigger_finger(s, gname, P, palm):
    """The right index: through the guard, its pad on the trigger's front face."""
    names, pts0 = chain(s, "index")
    tx, tz = TRIGGER[gname]
    T = P.pt(Vector((tx + 0.5, 0.5, tz)))
    info_dbg = (pts0[0] - T).length
    best = None
    for abd in range(-35, 36, 5):
        p1 = rot_pts(pts0, 0, palm, abd)
        K1 = (p1[1] - p1[0]).normalized().cross(palm).normalized()
        for b1 in range(-20, 61, 5):
            p2 = rot_pts(p1, 0, K1, b1)
            K2 = (p2[2] - p2[1]).normalized().cross(palm).normalized()
            for b2 in range(0, 101, 5):
                p3 = rot_pts(p2, 1, K2, b2)
                for b3 in range(0, 61, 10):
                    p4 = rot_pts(p3, 2, K2, b3)
                    pad = p4[2].lerp(p4[3], 0.6)
                    d = (pad - T).length
                    if best is not None and d > best[0]: continue
                    n = 0
                    for a, b, ts in ((p4[1], p4[2], (0.5, 1.0)), (p4[2], p4[3], (0.5, 1.0))):
                        for t in ts:
                            if bvh[gname].find_nearest(to_w(P, a.lerp(b, t)), 0.4)[0] is not None: n += 1
                    c = d + 0.8 * n + 0.004 * abs(abd) + 0.002 * b3
                    if best is None or c < best[0]:
                        best = (c, [(names[0], palm.copy(), abd), (names[0], K1.copy(), b1), (names[1], K2.copy(), b2), (names[2], K2.copy(), b3)], d, p4)
    return best[1], best[2], best[3]

def thumb(s, gname, P, T):
    """The thumb laid toward T (armature space): the first joint aimed part of the way, the other two bent toward it."""
    names, pts0 = chain(s, "thumb")
    best = None
    d1 = (pts0[1] - pts0[0]).normalized(); want = (T - pts0[0]).normalized()
    full = math.degrees(d1.angle(want)) if d1.length and want.length else 0.0
    A1 = d1.cross(want)
    if A1.length < 1e-5: A1 = Vector((0, 0, 1))
    A1.normalize()
    for a1 in range(0, int(min(full, 60.0)) + 1, 5):
        p1 = rot_pts(pts0, 0, A1, a1)
        K = (p1[2] - p1[1]).cross(T - p1[1])
        if K.length < 1e-5: continue
        K.normalize()
        for b2 in range(0, 71, 10):
            p2 = rot_pts(p1, 1, K, b2)
            for b3 in range(0, 61, 10):
                p3 = rot_pts(p2, 2, K, b3)
                d = (p3[3] - T).length
                n = 0
                for a, b in ((p3[1], p3[2]), (p3[2], p3[3])):
                    for t in (0.5, 1.0):
                        if bvh[gname].find_nearest(to_w(P, a.lerp(b, t)), 0.55)[0] is not None: n += 1
                c = d + 1.2 * n + 0.004 * (b2 + b3)
                if best is None or c < best[0]:
                    best = (c, [(names[0], A1.copy(), a1), (names[1], K.copy(), b2), (names[2], K.copy(), b3)], d)
    return (best[1], best[2]) if best else ([], 99.0)

def apply(turns):
    for n, K, deg in turns:
        if abs(deg) > 0.01: rot_about(n, Quaternion(K, math.radians(deg)))

FIT = {}
def wrap_hand(s, trigger, **c):
    gname, g, P, h, row, info = c["gname"], c["g"], c["P"], c["h"], c["row"], c["info"]
    F, Pn = hand_frame(s)
    rec = FIT.setdefault((gname, row), {})
    axis_w = h["axis"]
    stock = s == "r" and axis_w.z < 0.65
    Pt = h["point"]
    got = {}
    for finger in ("middle", "ring", "pinky") + (("index",) if s == "l" else ()):
        got[finger], _ = close_finger(s, finger, gname, P, Pn)
    # Fingers of one hand close together: the second and third joints kept within 15 degrees of the hand's mean, never
    # straight behind a bent knuckle (each was fitted to the mesh on its own, and a rib or a slot sent one off alone).
    for j in (1, 2):
        m = sum(t[j][2] for t in got.values()) / len(got)
        for t in got.values():
            lo, hi = (max(20.0, m - 15.0), m + 15.0) if j == 1 else (15.0, 50.0)
            t[j] = (t[j][0], t[j][1], min(max(t[j][2], lo), max(lo, hi)))
    for finger, t in got.items():
        apply(t)
        rec["%s_%s" % (finger, s)] = [round(x[2]) for x in t]
    if s == "r":
        t, d, _ = trigger_finger(s, gname, P, Pn)
        apply(t)
        rec["index_r"] = [round(x[2]) for x in t]; rec["trigger_gap_cm"] = round(d, 2)
        if stock:   # over the top of the stock's wrist, the tip down its left side
            Tw = Pt + Vector((2.5, -(h["a"] + 0.4), h["b"] * 0.9 + 0.6))
        else:       # round the left side of the pistol grip, pointing forward under the receiver
            Tw = Pt + axis_w * 2.2 + Vector((2.8, -(h["a"] + 0.9), 0.0))
    else:
        if "housing" in g:   # the MP 40: round the back of the magazine housing to its right side
            Tw = Pt + Vector((-(h["b"] + 0.8), h["a"] * 0.4, 0.5))
        else:                # along the left side of the handguard, toward the muzzle
            Tw = Pt + Vector((5.5, -(h["a"] + 0.7), h["b"] * 0.35))
    t, d = thumb(s, gname, P, P.pt(Tw))
    apply(t)
    rec["thumb_" + s] = [round(x[2]) for x in t]; rec["thumb_gap_" + s] = round(d, 2)
    rec["reach_adj_" + s] = round(h.get("reach_adj", 0.0), 2)

# ---------------------------------------------------------------- close on each hand
def shoot2(view, path):
    if view == "side": return shoot(view, path)
    f, r, u = AW.to_3x3() @ FWD, AW.to_3x3() @ RGT, Vector((0, 0, 1))
    f.normalize(); r.normalize()
    s = "r" if view[0] == "r" else "l"
    at = AW @ ((H("hand_" + s) + H("middle_02_" + s)) * 0.5)
    d = {"rhand": r + f * 0.25 + u * 0.3, "rhandf": f * 1.0 + r * 0.45 + u * 0.15, "lhand": -r + f * 0.35 - u * 0.25, "lhandf": f * 1.0 - r * 0.5 - u * 0.35}[view].normalized()
    cam.data.angle = math.radians(38); look(at + d * 0.55, at)
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)

# ---------------------------------------------------------------- the rows
GUNLIST = [x for x in _my["guns"].split(",") if x]
finger_bones = ["%s_%02d_%s" % (f, i, s) for s in ("r", "l") for f in FINGERS for i in (1, 2, 3)]
table = {}
poses = {}
os.makedirs(OUT, exist_ok=True)
for gname in GUNLIST:
    for o in gun_obj.values(): o.hide_render = True
    gun_obj[gname].hide_render = False
    table[gname] = {}
    # (first without pictures: how far the index falls short of the trigger; then the hand that much further up the grip)
    best_up = (99.0, 0.0)
    for up in (0.0, -1.0, -2.0, -3.0, -4.0, -5.0, -6.0, -7.0, 1.0, 2.0):
        RIGHT_UP[gname] = up; gaps = []
        for row in ("idle", "aimed"):
            stance(row); FIT.clear(); place_row(gname, row); gaps.append(FIT[(gname, row)]["trigger_gap_cm"])
        gp = max(gaps) + 0.15 * abs(up)
        if gp < best_up[0] - 0.05: best_up = (gp, up)
        if max(gaps) < 0.5: break
    RIGHT_UP[gname] = best_up[1]
    log(gname, "right hand up the grip", best_up[1], "cm")
    for row in ("idle", "aimed"):
        AW = arm.matrix_world.copy()
        stance(row)
        P, info = place_row(gname, row)
        arm.location.z = 0; upd()
        AW = arm.matrix_world.copy()
        gz = (AW @ Vector((0, 0, ground()))).z
        arm.location.z = -gz + 0.01; upd()
        AW = arm.matrix_world.copy(); AWi = AW.inverted()
        set_gun(gun_obj[gname], P)
        poses[(gname, row)] = {b: PB[b].matrix_basis.to_quaternion() for b in finger_bones}
        info["fit"] = FIT.get((gname, row), {})
        info["right_up_cm"] = RIGHT_UP.get(gname, 0.0)
        table[gname][row] = info
        log(gname, row, json.dumps(info))
        if _my["render"] == "1":
            for view in ("rhand", "rhandf", "lhand", "lhandf", "side"):
                shoot2(view, OUT + "%s_%s_%s.png" % (gname, row, view))
json.dump(table, open(HANDS_OUT + ("hand_table_seal.json" if all(g in SEAL_GUNS for g in GUNLIST) else "hand_table.json"), "w"), indent=1)

# ---------------------------------------------------------------- the clips: finger bones only, frame 1 carry, frame 2 aimed
for o in gun_obj.values(): o.hide_render = True
scene.render.fps = 30
for gname in GUNLIST:
    rest()
    arm.location.z = 0
    if not arm.animation_data: arm.animation_data_create()
    act = bpy.data.actions.new("A_ZS_Hand_" + gname)
    arm.animation_data.action = act
    for f, row in ((1, "idle"), (2, "aimed")):
        for pb in PB:
            pb.matrix_basis = Matrix.Identity(4)
            if pb.name in poses[(gname, row)]:
                pb.rotation_quaternion = poses[(gname, row)][pb.name]
            pb.keyframe_insert("location", frame=f, group=pb.name)
            pb.keyframe_insert("rotation_quaternion", frame=f, group=pb.name)
    scene.frame_start = 1; scene.frame_end = 2
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=HANDS_OUT + "A_ZS_Hand_" + gname + ".fbx", use_selection=True, object_types={"ARMATURE"}, add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, use_armature_deform_only=False,
                             apply_unit_scale=True, global_scale=1.0)
    arm.animation_data.action = None
    log("exported", gname)

# ---------------------------------------------------------------- the game's per-gun table
def bar5(gname):
    if "grip_r5" not in GUNS[gname]: return (0.0, 0.0, 0.0, 0.0)
    G = grip_bar(*GUNS[gname]["grip_r5"])
    return (G["fr"].x, G["fr"].z, G["to"].x, G["to"].z)
SEAL = all(g in SEAL_GUNS for g in GUNLIST)   # (the raid's guns have a table of their own: --guns SFCQB,SFSCAR,...)
if _my["inl"] == "1" and (len(GUNLIST) == 7 or (SEAL and len(GUNLIST) == len(SEAL_GUNS))):
    L = ["// The per-gun hold table (round 5): made by Tools/Blender/hand_poses.py from the game's soldier and gun meshes. Do not",
         "// edit by hand: run the script again. Per gun: the carry (the grip from the right collarbone's root - forward, right, up",
         "// cm at a 58.3 cm arm - and the gun's pitch, yaw, roll); degrees each hand turns about its palm at the carry and aimed",
         "// (the least wrist bend); cm each palm sits further out (+) from the bar it holds than the game's box put it (the mesh's real",
         "// surface); cm the left hand comes back along the handguard at the carry; cm the right hand sits further up (+) or down",
         "// (-) its grip so the index finger reaches the trigger; and, where the game's grip box was not the part really held (the",
         "// Gewehr 41s: it sat on the trigger guard), the stock wrist's own line - rear low point X Z, front high point X Z.",
         "//          gun, carry fwd right up pitch yaw roll, right turn carry aim, left turn carry aim, right reach, left reach, left back, right up, wrist bar X0 Z0 X1 Z1, left hold X Z half-width half-depth palm-angle (0 = the game's)"]
    for gname in GUNLIST:
        i, a = table[gname]["idle"], table[gname]["aimed"]
        c = i["grip_from_clavicle"]; k = 58.3 / max(i["arm_len"], 1.0)
        pyr = i["pitch_yaw_roll"]
        back = GUNS[gname].get("carry_back", 6.0) + i.get("left_slid_back_cm", 0.0)
        if "housing" in GUNS[gname]: back = 0.0
        if GUNS[gname].get("bipod"): back = i.get("left_slid_back_cm", 0.0)
        L.append("ZS_GUN_HOLD(%s, %.1ff, %.1ff, %.1ff, %.0f.f, %.0f.f, %.0f.f, %.0f.f, %.0f.f, %.0f.f, %.0f.f, %.2ff, %.2ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.0f.f)" % ((
            gname, c[0] * k, c[1] * k, c[2] * k, pyr[0], pyr[1], pyr[2],
            i["hand_turn_deg"]["r"], a["hand_turn_deg"]["r"], i["hand_turn_deg"]["l"], a["hand_turn_deg"]["l"],
            (i["fit"].get("reach_adj_r", 0) + a["fit"].get("reach_adj_r", 0)) * 0.5, (i["fit"].get("reach_adj_l", 0) + a["fit"].get("reach_adj_l", 0)) * 0.5, back, RIGHT_UP.get(gname, 0.0)) + bar5(gname) + tuple(GUNS[gname].get("left_r5", (0.0, 0.0, 0.0, 0.0, 0.0)))))
    open(ROOT + "/Source/Zombieshooter/Private/Weapons/" + ("ZSGunHoldTableSeal.inl" if SEAL else "ZSGunHoldTable.inl"), "w", newline="\n").write("\n".join(L) + "\n")
log("done", HANDS_OUT)
