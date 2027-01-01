# Takes one of the operator's dressed bodies (rigged by rig_char.py, plain grey clothes) apart into parts that swap with the
# parts of the others: Head, Top, Legs, Hands, Feet. Every part is moved onto body A's joints first, so all of them hang on
# one skeleton. Each open edge gets a sleeve that runs on inside its neighbour, so no gap shows whichever parts are worn.
#   blender -b --factory-startup --python Tools/Seal/cut_body.py -- --name SK_ZS_OpB [--base SK_ZS_OpA] [--boot 0.36]
# Writes Saved/Blender/Meshy/<name>/<name>_<Part>.fbx, <name>_parts.blend and check pictures.
import bpy, sys, os, time, json
import numpy as np
from mathutils import Matrix, Vector
T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:]
A = {"base": "SK_ZS_OpA", "boot": "0.36", "bare": "0", "collar": "0", "unlayer": "0", "nape": "0"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
NAME, BASE = A["name"], A["base"]; CH = ROOT + "/Saved/Blender/Meshy/"; OUT = CH + NAME + "/"
def log(*a): print("CUT %5.1fs %s" % (time.time() - T0, " ".join(str(x) for x in a)), flush=True)
def only(*objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]

bpy.ops.wm.open_mainfile(filepath=OUT + NAME + ".blend")
scene = bpy.context.scene
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; body = [o for o in bpy.data.objects if o.type == "MESH"][0]
import sys as _s, os as _o; _s.path.insert(0, _o.path.dirname(_o.path.abspath(__file__))); from weld_weights import weld; weld(body)
if BASE != NAME:
    with bpy.data.libraries.load(CH + BASE + "/" + BASE + ".blend") as (src, dst):
        dst.objects = [n for n in src.objects]
    barm = [o for o in dst.objects if o and o.type == "ARMATURE"][0]
    for o in dst.objects:
        if o: scene.collection.objects.link(o) if o is barm else None
    bpy.context.view_layer.update()
    W, Wi = barm.matrix_world.copy(), arm.matrix_world.inverted()
    def walk(b):
        yield b
        for c in b.children: yield from walk(c)
    worst = 0; HOLD = ("root", "pelvis", "spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r")      # (the trunk stays as modelled: joints guessed a hand's breadth apart would fold the shirt)
    bo = [o for o in dst.objects if o and o.type == "MESH"][0]
    def skull(o, a):      # the middle of the head above the eyes, whatever hair it has
        n_ = len(o.data.vertices); q = np.empty(n_ * 3, np.float32); o.data.vertices.foreach_get("co", q); M_ = np.array(o.matrix_world); q = q.reshape(-1, 3) @ M_[:3, :3].T + M_[:3, 3]; z_ = (a.matrix_world @ a.data.bones["head"].head_local).z
        k_ = q[(q[:, 2] > z_ + 0.02) & (np.abs(q[:, 0]) < 0.12)]; f_ = k_[(k_[:, 2] > z_ + 0.04) & (np.abs(k_[:, 0]) < 0.03)]; return Vector((0, (np.percentile(f_[:, 1], 1) + np.percentile(k_[:, 1], 98)) / 2, 0))
    slip = skull(bo, barm) - skull(body, arm); log("head goes %.1f cm" % (slip.y * 100))
    for b0 in [b for b in arm.data.bones if b.parent is None]:
        for b in walk(b0):
            t = barm.data.bones.get(b.name)
            if not t: continue
            if b.name in HOLD: continue
            own = arm.matrix_world @ b.matrix_local
            if b.name in ("neck_01", "head"): arm.pose.bones[b.name].matrix = Wi @ Matrix.Translation(slip * (1.0 if b.name == "head" else 0.5)) @ own; bpy.context.view_layer.update(); continue
            worst = max(worst, ((W @ t.head_local) - own.translation).length)
            arm.pose.bones[b.name].matrix = Wi @ W @ t.matrix_local; bpy.context.view_layer.update()
    only(body); m = [m for m in body.modifiers if m.type == "ARMATURE"][0]; bpy.ops.object.modifier_apply(modifier=m.name)
    M = body.matrix_world.copy(); body.parent = None; body.matrix_world = M
    bpy.data.objects.remove(arm); arm = barm
    body.parent = arm; body.matrix_parent_inverse = arm.matrix_world.inverted(); body.modifiers.new("Armature", "ARMATURE").object = arm
    # the trunk bends as body A's does, so the gear made for him sits right on everyone
    scene.collection.objects.link(bo); gi_ = {g.index: g.name for g in body.vertex_groups}; tw = {}
    J_ = {b.name: np.array(barm.matrix_world @ b.head_local) for b in barm.data.bones}; nv_ = len(body.data.vertices); q_ = np.empty(nv_ * 3, np.float32); body.data.vertices.foreach_get("co", q_); M_ = np.array(body.matrix_world); q_ = q_.reshape(-1, 3) @ M_[:3, :3].T + M_[:3, 3]
    def off(p, a_, b_): d_ = b_ - a_; return np.linalg.norm(p - (a_ + np.clip((p - a_) @ d_ / (d_ @ d_), 0, 1)[:, None] * d_), axis=1)
    far_ = np.minimum.reduce([off(q_, J_[a_ + s], J_[b_ + s]) for s in "lr" for a_, b_ in (("upperarm_", "lowerarm_"), ("lowerarm_", "hand_"), ("hand_", "middle_02_"))])
    stray = (far_ > 0.095) & (q_[:, 2] > J_["pelvis"][2] - 0.12) & (q_[:, 2] < J_["upperarm_l"][2] - 0.10); n_st = 0      # (a loose jacket's sides that the rig hung on the arms)
    for v in body.data.vertices:
        w_ = sum(g.weight for g in v.groups if gi_[g.group].startswith(("spine", "pelvis", "neck", "head", "clavicle")))
        if stray[v.index] and w_ < 0.9 and not any(gi_[g.group].startswith(("thigh", "calf")) and g.weight > 0.1 for g in v.groups): w_ = 1.0; n_st += 1; w_ = round(max(0.0, w_ * 1.4 - 0.4), 1)
        if w_ > 0: tw.setdefault(w_, []).append(v.index)
    log("sides back on the trunk:", n_st)
    for g in bo.vertex_groups:
        if g.name not in body.vertex_groups: body.vertex_groups.new(name=g.name)
    tg = body.vertex_groups.new(name="_trunk")
    for w_, ids in tw.items(): tg.add(ids, w_, "REPLACE")
    only(body); m = body.modifiers.new("t", "DATA_TRANSFER"); m.object = bo; m.use_vert_data = True; m.data_types_verts = {"VGROUP_WEIGHTS"}; m.vert_mapping = "POLYINTERP_NEAREST"; m.layers_vgroup_select_src = "ALL"; m.layers_vgroup_select_dst = "NAME"
    m.vertex_group = "_trunk"; bpy.ops.object.modifier_move_to_index(modifier="t", index=0); bpy.ops.object.modifier_apply(modifier="t"); body.vertex_groups.remove(body.vertex_groups["_trunk"])
    bpy.ops.object.vertex_group_normalize_all(lock_active=False); bpy.data.objects.remove(bo)
    log("moved onto", BASE, "- the furthest joint went %.1f cm" % (worst * 100))
only(body); bpy.context.view_layer.update()

# ---- what is where: each vertex's colour, bones and place
me = body.data; nv = len(me.vertices); nf = len(me.polygons)
P = np.empty(nv * 3, np.float32); me.vertices.foreach_get("co", P); P = P.reshape(-1, 3); vnp0 = P.copy()
Mw = np.array(body.matrix_world); P = P @ Mw[:3, :3].T + Mw[:3, 3]
L = np.empty(nf * 3, np.int32); me.loops.foreach_get("vertex_index", L); F = L.reshape(-1, 3)
UV = np.empty(nf * 6, np.float32); me.uv_layers.active.data.foreach_get("uv", UV); UV = UV.reshape(-1, 3, 2)
im = bpy.data.images.load(OUT + NAME + "_BaseColor.png"); im.scale(2048, 2048)
px = np.empty(2048 * 2048 * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(2048, 2048, 4)[:, :, :3]
uvm = UV.mean(1) % 1.0; C = px[(uvm[:, 1] * 2047).astype(int), (uvm[:, 0] * 2047).astype(int)]     # (one colour per face)
mx, mnc = C.max(1), C.min(1); sat = (mx - mnc) / np.maximum(mx, 1e-4); lum = C @ np.array([0.3, 0.59, 0.11], np.float32)
grey = (sat < 0.16) & (lum > 0.10)
H = {b.name: np.array(arm.matrix_world @ b.head_local) for b in arm.data.bones}
gi = {g.index: g.name for g in body.vertex_groups}
hand = np.zeros(nv, np.float32); foot = np.zeros(nv, np.float32); headw = np.zeros(nv, np.float32); armw = np.zeros(nv, np.float32); legw = np.zeros(nv, np.float32)
FING = ("hand_", "index_", "middle_", "ring_", "pinky_", "thumb_")
for v in me.vertices:
    for g in v.groups:
        n = gi[g.group]; i = v.index
        if n.startswith(FING): hand[i] += g.weight
        elif n.startswith(("foot_", "ball_")): foot[i] += g.weight
        elif n in ("head", "neck_01"): headw[i] += g.weight
        elif n.startswith(("lowerarm", "upperarm", "clavicle")): armw[i] += g.weight
        elif n.startswith(("thigh", "calf", "pelvis")): legw[i] += g.weight
fz = P[F].mean(1); fw = lambda w: w[F].mean(1)
nb_a = np.concatenate([F[:, 0], F[:, 1], F[:, 2]]); nb_b = np.concatenate([F[:, 1], F[:, 2], F[:, 0]])
def smooth(mask, n):      # (a face goes with most of what is round it)
    x = mask.astype(np.float32)
    for _ in range(n):
        s = np.bincount(F.ravel(), np.repeat(x, 3), nv) / np.maximum(np.bincount(F.ravel(), minlength=nv), 1)
        s = 0.5 * s + 0.5 * np.bincount(nb_a, s[nb_b], nv) / np.maximum(np.bincount(nb_a, minlength=nv), 1)
        x = s[F].mean(1)
    return x > 0.5
TOP, HEAD, LEGS, HANDS, FEET = 0, 1, 2, 3, 4; lab = np.zeros(nf, np.int32)
# legs: under the shirt's hem. The belt (or the hem of a jacket) is the line: the lowest place round the waist where shirt
# and trousers meet, found as the ring with the deepest crease between the hips and the ribs.
zp, zs = H["pelvis"][2], H["spine_02"][2]
torso = (np.abs(fz[:, 0]) < 0.24) & (fw(armw) < 0.3) & (fw(hand) < 0.05)
zw = float(A["waist"]) if "waist" in A else None
if zw is None:
    zs_ = np.arange(zp - 0.10, zp + 0.16, 0.004); r = []
    for z in zs_:
        k = torso & (np.abs(fz[:, 2] - z) < 0.004); q = fz[k]; r.append(np.percentile(np.hypot(q[:, 0], q[:, 1] - H["pelvis"][1]), 60) if len(q) else 1)
    r = np.convolve(np.pad(r, 2, mode="edge"), np.ones(5) / 5, "valid"); zw = float(zs_[int(np.argmin(r - 0.0 * zs_))])
log("waist at %.3f (pelvis %.3f)" % (zw, zp))
isleg = (fz[:, 2] < zw) & (fw(hand) < 0.05) & ~((fw(armw) > 0.25))
lab[isleg] = LEGS
# hands: from where the cuff ends. A glove is told from its sleeve by colour; a bare hand is cut at the wrist joint.
for s in "lr":
    w, e = H["hand_" + s], H["lowerarm_" + s]; ax = (e - w) / np.linalg.norm(e - w)      # (up the arm)
    t = (fz - w) @ ax; near = (np.linalg.norm(fz - w - np.outer(np.clip(t, -0.3, 0.26), ax), axis=1) < 0.14) & (np.sign(fz[:, 0]) == np.sign(w[0]))
    if A["bare"] == "1":
        k = near & (t < 0.004)
    else:
        k = near & (t < 0.10) & (~grey | (t < 0.0)); k = near & (smooth(k, 6) | (t < -0.02)) & (t < 0.10)
        e_ = t[k]; lim = np.percentile(e_, 99.0) if len(e_) else 0.0; k &= t < lim; log("glove", s, "ends %.1f cm up the arm" % (100 * lim))
    lab[k] = HANDS
if not any(g.name.startswith("index_") for g in body.vertex_groups) and BASE != NAME:      # (gloves the rig found no fingers in: those of body A)
    with bpy.data.libraries.load(CH + BASE + "/" + BASE + ".blend") as (src, dst): dst.objects = [n for n in src.objects]
    don = [o for o in dst.objects if o and o.type == "MESH"][0]; scene.collection.objects.link(don); hv = [int(i) for i in np.where(hand > 0.5)[0]]
    for g in don.vertex_groups:
        if g.name not in body.vertex_groups: body.vertex_groups.new(name=g.name)
    tmp = body.vertex_groups.new(name="_fing"); tmp.add(hv, 1.0, "REPLACE"); only(body)
    m = body.modifiers.new("f", "DATA_TRANSFER"); m.object = don; m.use_vert_data = True; m.data_types_verts = {"VGROUP_WEIGHTS"}; m.vert_mapping = "POLYINTERP_NEAREST"
    m.layers_vgroup_select_src = "ALL"; m.layers_vgroup_select_dst = "NAME"; m.vertex_group = "_fing"; bpy.ops.object.modifier_move_to_index(modifier="f", index=0); bpy.ops.object.modifier_apply(modifier="f")
    body.vertex_groups.remove(body.vertex_groups["_fing"]); bpy.ops.object.vertex_group_normalize_all(lock_active=False); bpy.data.objects.remove(don); log("fingers from", BASE)
# feet: boots by colour, never above --boot
for s in "lr":
    side = np.sign(fz[:, 0]) == np.sign(H["foot_" + s][0]); k = side & (lab == LEGS) & (fz[:, 2] < float(A["boot"]))
    c = k & (~grey | (fz[:, 2] < 0.075)); c = k & (smooth(c, 6) | (fz[:, 2] < 0.06))
    lim = np.percentile(fz[c][:, 2], 99.0); c &= fz[:, 2] < lim; lab[c] = FEET; log("boot", s, "ends at %.1f cm" % (100 * lim))
# head: skin and hair above the collar; what is grey under the jaw is the collar's
jaw = H["head"][2] + 0.02; low = H["neck_01"][2] - 0.05
k = (fz[:, 2] > low) & (np.hypot(fz[:, 0], fz[:, 1] - H["head"][1]) < 0.17) & (fw(armw) < 0.35)
hd = k & (~grey | (fz[:, 2] > jaw + 0.05)); hd = k & (smooth(hd, 5) | (fz[:, 2] > jaw + 0.06)); lab[hd] = HEAD
if float(A.get("beard", 0)): lab[(fz[:, 2] > float(A["beard"])) & (np.hypot(fz[:, 0], fz[:, 1] - H["head"][1]) < 0.17) & (fw(armw) < 0.35) & (fz[:, 1] < H["head"][1] - 0.05)] = HEAD      # (a grey beard counts as cloth: all in front of his neck above this height is his)
# a shirt modelled over a second one: the inner one shows in rags where it is a hair further out, so it goes
if A["unlayer"] == "1":
    from mathutils.bvhtree import BVHTree as _B
    t_ = _B.FromPolygons([tuple(p) for p in vnp0.tolist()], [tuple(t) for t in F.tolist()]); q = P[F]; nn = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); nn /= np.maximum(np.linalg.norm(nn, axis=1), 1e-9)[:, None]
    zone = (lab == TOP) & (fz[:, 2] > zw - 0.02) & (fz[:, 2] < H["spine_03"][2] + 0.16) & (np.abs(fz[:, 0]) < 0.22); hid = np.zeros(nf, bool); c0 = vnp0[F].mean(1)
    for i in np.where(zone)[0]:
        n_ = Vector(nn[i].tolist()); h_ = t_.ray_cast(Vector(c0[i].tolist()) + n_ * 0.0008, n_, 0.05); hid[i] = h_[0] is not None and h_[1].dot(n_) > 0      # (hits the inside of what lies over it)
    x = hid.astype(np.float32); n1 = hid.sum()
    for _ in range(5):
        v_ = np.bincount(F.ravel(), np.repeat(x, 3), nv) / np.maximum(np.bincount(F.ravel(), minlength=nv), 1); v_ = 0.5 * v_ + 0.5 * np.bincount(nb_a, v_[nb_b], nv) / np.maximum(np.bincount(nb_a, minlength=nv), 1); x = v_[F].mean(1)
    gone = zone & (hid | (x > 0.42)); lab[gone] = -1; log("inner layer: %d hidden faces, %d taken off" % (n1, gone.sum()))
# islands of one part inside another go with their surroundings
def parts_of(mask):
    idx = np.where(mask)[0]; par = np.arange(nv)
    lo = np.minimum.reduce
    while True:      # (the smallest vertex number runs through each island)
        m = par[F[idx]].min(1); n = par.copy(); np.minimum.at(n, F[idx].ravel(), np.repeat(m, 3))
        if (n == par).all(): break
        par = n[n]
    return idx, par[F[idx, 0]]
for part in (HEAD, HANDS, FEET, LEGS, TOP):
    idx, isl = parts_of(lab == part); u, cnt = np.unique(isl, return_counts=True); keep = cnt.max() * 0.02
    small = np.isin(isl, u[cnt < max(keep, 60)]); f = idx[small]
    if part == TOP and A["unlayer"] == "1": lab[f] = -1; continue
    if not len(f): continue
    other = np.full(nv, -1)
    rest = np.where(lab != part)[0]; other[F[rest].ravel()] = np.repeat(lab[rest], 3); o = other[F[f]].max(1)
    lab[f[o >= 0]] = o[o >= 0]
# a loose sleeve the scan ran together with the jacket's side: the skin between the two is cut, or it spreads like a wing
q = armw[F]; web = (lab == TOP) & (q.max(1) - q.min(1) > 0.45) & (fz[:, 2] < H["upperarm_l"][2] - 0.17); w_ = q.max(1) > 0.5; lab[web] = -1
if web.sum(): log("webs cut under the arms:", int(web.sum()))
log({n: int((lab == i).sum()) for i, n in enumerate(("Top", "Head", "Legs", "Hands", "Feet"))})

if A["nape"] == "1":      # (dark scraps of a hood left hanging behind the neck: taken off, the neck's own sleeve runs on)
    k = (lab == HEAD) & (lum < 0.16) & (fz[:, 2] < H["head"][2] + 0.035) & (fz[:, 1] > H["head"][1] - 0.02) & (sat < 0.45); k &= smooth(k, 3); lab[k] = -1; log("nape: took", int(k.sum()), "faces")
# what the material needs to know: how light the cloth is, and each man's skin, gloves and boots
hue = np.degrees(np.arctan2(1.7320508 * (C[:, 1] - C[:, 2]), 2 * C[:, 0] - C[:, 1] - C[:, 2])) % 360; skin = (hue > 4) & (hue < 34) & (sat > 0.26) & (sat < 0.8) & (lum > 0.08)
info = {"cloth": float(np.median(lum[grey & ((lab == TOP) | (lab == LEGS))]))}
fc_ = (lab == HEAD) & skin & (fz[:, 1] < H["head"][1] - 0.03) & (fz[:, 2] > H["head"][2] + 0.03) & (fz[:, 2] < H["head"][2] + 0.13); info["face"] = [float(x) for x in np.median(C[fc_], 0)]
for i_, n_ in ((TOP, "Top"), (HANDS, "Hands")):
    k_ = (lab == i_) & skin; info["skin" + n_] = [float(x) for x in np.median(C[k_], 0)] if k_.sum() > 0.05 * (lab == i_).sum() else None
for i_, n_ in ((HANDS, "Hands"), (FEET, "Feet")): k_ = (lab == i_) & ~grey; info["lum" + n_] = float(np.median(lum[k_])) if k_.any() else 0.2
json.dump(info, open(OUT + "kit.json", "w"), indent=1); log(info)

# ---- the parts
import bmesh
NAMES = ("Top", "Head", "Legs", "Hands", "Feet"); made = []
from mathutils.bvhtree import BVHTree
def send(ob):
    keepm = ob.data.materials[0] if ob.data.materials else None
    ob.data.materials.clear(); ob.data.materials.append(bpy.data.materials.new("M_" + ob.name)); only(arm, ob, active=arm)
    bpy.ops.export_scene.fbx(filepath=OUT + ob.name + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                             use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    ob.data.materials.clear()
    if keepm: ob.data.materials.append(keepm)
got_ = [body.copy()]
if NAME != BASE:
    with bpy.data.libraries.load(CH + BASE + "/" + BASE + ".blend") as (src, dst): dst.objects = list(src.objects)
    got_ = list(dst.objects)
ao = [o for o in got_ if o and o.type == "MESH"][0]; scene.collection.objects.link(ao); bpy.context.view_layer.update(); ASKULL = BVHTree.FromPolygons([tuple(ao.matrix_world @ v.co) for v in ao.data.vertices], [tuple(p.vertices) for p in ao.data.polygons])
for o in got_:
    if o: bpy.data.objects.remove(o)
SKIN = BVHTree.FromPolygons([tuple(p) for p in vnp0.tolist()], [tuple(t) for t in F.tolist()])      # (the whole dressed man: linings stay inside him)
got_ = [body.copy()]
if NAME != "SK_ZS_OpC":
    with bpy.data.libraries.load(CH + "SK_ZS_OpC/SK_ZS_OpC.blend") as (src, dst): dst.objects = list(src.objects)
    got_ = list(dst.objects)
ao = [o for o in got_ if o and o.type == "MESH"][0]; scene.collection.objects.link(ao); bpy.context.view_layer.update()
SLIM = BVHTree.FromPolygons([tuple(ao.matrix_world @ v.co) for v in ao.data.vertices], [tuple(p.vertices) for p in ao.data.polygons])      # (the man in the T-shirt: a waistband that stays inside him stays inside every shirt)
for o in got_:
    if o: bpy.data.objects.remove(o)
def inside(p, depth, tree=None):
    for _ in range(3):
        q, nrm, _i, _d = (tree or SKIN).find_nearest(p)
        if q is None: return p
        s_ = (p - q).dot(nrm)
        if s_ < -depth: return p
        p = p - nrm * (s_ + depth)
    return p
#      how far the hidden sleeve of an open edge runs on (metres), and how much it draws in
RUN = {HEAD: (0.10, 0.88), HANDS: (0.07, 0.78), FEET: (0.17, 0.60), LEGS: (0.07, 0.93), TOP: (0.03, 0.93)}
#      and whose bone it follows there (that of what covers it, or it comes through the cloth when he bends)
GOES = {HEAD: ("spine_03", "neck_01"), HANDS: ("lowerarm_%s",), FEET: ("calf_%s",), LEGS: ("spine_01", "pelvis")}
for part, pn in enumerate(NAMES):
    ob = body.copy(); ob.data = body.data.copy(); ob.name = NAME + "_" + pn; scene.collection.objects.link(ob)
    bm = bmesh.new(); bm.from_mesh(ob.data); bm.faces.ensure_lookup_table()
    src = None; tag = bm.faces.layers.int.new("was")
    for f in bm.faces: f[tag] = f.index
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if lab[f.index] != part], context="FACES"); bm.faces.index_update(); bm.faces.ensure_lookup_table(); src = [f[tag] for f in bm.faces]
    # the open edges, made even, then run on inside
    for _ in range(4):
        edge = [v for v in bm.verts if any(e.is_boundary for e in v.link_edges)]; new = {}
        for v in edge:
            q = [e.other_vert(v).co for e in v.link_edges if e.is_boundary]; new[v] = v.co * 0.5 + sum(q, Vector()) / len(q) * 0.5
        for v, c in new.items(): v.co = c
    uv = bm.loops.layers.uv.active; dl = bm.verts.layers.deform.active; run, draw = RUN[part]
    loops, seen = [], set()
    for e0 in [e for e in bm.edges if e.is_boundary]:
        if e0 in seen: continue
        st, lp = [e0], []
        while st:
            e = st.pop()
            if e in seen: continue
            seen.add(e); lp.append(e)
            for v in e.verts: st += [x for x in v.link_edges if x.is_boundary and x not in seen]
        loops.append(lp)
    n_run = 0
    for lp in loops:
        if len(lp) < 40: continue
        vs = {v for e in lp for v in e.verts}; c = sum((v.co for v in vs), Vector()) / len(vs); cw = body.matrix_world @ c
        ang = np.arctan2([ (v.co - c).y for v in vs], [(v.co - c).x for v in vs]); low_ = part == LEGS and cw.z < 0.6
        if len(np.unique(np.floor((ang + np.pi) / (np.pi / 8)))) < 14 and part in (HEAD, LEGS, FEET): continue      # (a slit, not a ring round him)
        if part == HEAD: d = Vector((0, 0, -1))
        elif part == HANDS:
            s = "l" if (cw.x > 0) == (H["hand_l"][0] > 0) else "r"; d = Vector(H["lowerarm_" + s] - H["hand_" + s]).normalized()
        elif part == FEET: d = Vector((0, 0, 1))
        elif part == LEGS: d = Vector((0, 0, 1)) if not low_ else (Vector((0, 0, -1)) if cw.z > 0.15 else Vector((0, 0, 0)))
        else: d = Vector((0, 0, 0))
        if d.length < 0.1: continue      # (a hem that lies outside its neighbour needs none)
        dl_ = (body.matrix_world.inverted().to_3x3() @ d); steps = 6; run_, draw_ = (min(0.17, cw.z - 0.09), 0.82) if low_ else (run, draw)
        if part == LEGS and not low_: run_ = max(run, 1.115 - cw.z); steps = 12      # (up under the shortest shirt there is)
        # each boundary edge drawn out in steps; colour stays that of the edge it came from
        cols = [(f, (f.calc_center_median() - c).length_squared) for f in bm.faces if (not grey[src[f.index]] or part == LEGS) and (not low_ or f.calc_center_median().z > c.z + 0.02)]; ends = {}
        fc = np.array([list(f.calc_center_median()) for f, _ in cols]); side = "l" if (cw.x > 0) == (H["hand_l"][0] > 0) else "r"
        to = [n % side if "%" in n else n for n in (("calf_%s",) if low_ else GOES[part])]; to = [ob.vertex_groups[n].index for n in to]
        for e in lp:
            q = np.array(list((e.verts[0].co + e.verts[1].co) / 2)) - fc; q = (q * q).sum(1); q[q < 0.006 ** 2] = 9; f = cols[int(np.argmin(q))][0]
            u = sum((x[uv].uv for x in f.loops), Vector((0, 0))) / 3; ends[e] = {v: u for v in e.verts}
        if part == LEGS and not low_:      # (one plain piece of the trousers' own cloth all round: taken edge by edge it came out in streaks)
            q_ = [f for f, _ in cols if grey[src[f.index]] and c.z - 0.22 < f.calc_center_median().z < c.z - 0.03]; l_ = np.array([lum[src[f.index]] for f in q_]); m_ = float(np.median(l_)); best = None
            for f, l0 in zip(q_, l_):
                if abs(l0 - m_) > 0.02: continue
                w_ = [lum[src[x.index]] for v in f.verts for x in v.link_faces if x.index < len(src)]; d_ = max(w_) - min(w_)
                if best is None or d_ < best[0]: best = (d_, f)
            u = sum((x[uv].uv for x in best[1].loops), Vector((0, 0))) / 3; ends = {e: {v: u for v in e.verts} for e in lp}
        chain = {v: [v] for v in vs}
        for k_ in range(1, steps + 1):
            a_ = k_ / steps
            for v in vs:
                at_ = inside(c + (v.co - c) * (1 - (1 - draw_) * min(1, a_ * 2)) + dl_ * run_ * a_, 0.004 if low_ else 0.012 * min(1, a_ * 2))
                if part == LEGS and not low_: at_ = at_.lerp(inside(at_, 0.007, SLIM), min(1, a_ * 3))
                nv_ = bm.verts.new(at_)
                if dl:
                    b_ = min(1.0, a_ * 1.6)
                    for g_, w_ in v[dl].items(): nv_[dl][g_] = w_ * (1 - b_)
                    nv_[dl][to[0]] = nv_[dl].get(to[0], 0.0) + b_
                chain[v].append(nv_)
        for e in lp:
            l = e.link_loops[0]; a_, b_ = l.vert, l.link_loop_next.vert
            for k_ in range(steps):
                f = bm.faces.new((chain[b_][k_], chain[a_][k_], chain[a_][k_ + 1], chain[b_][k_ + 1])); f.smooth = True
                for lo_, u_ in zip(f.loops, (ends[e][b_], ends[e][a_], ends[e][a_], ends[e][b_])): lo_[uv].uv = u_
        n_run += 1; bm.faces.index_update(); bm.faces.ensure_lookup_table(); src += [src[0]] * (len(bm.faces) - len(src))
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
    bm.faces.layers.int.remove(tag); bm.to_mesh(ob.data); bm.free(); ob.data.shade_smooth(); made.append(ob)
    log(pn, "faces", len(ob.data.polygons), "sleeves", n_run, "of", len(loops), "edges")
    if part == TOP and float(A.get("tuft", 0)):      # (hair of his that stayed on the collar: gone above this height behind the neck)
        import bmesh as bm__
        bm = bm__.new(); bm.from_mesh(ob.data); up_ = [v for v in bm.verts if (lambda p: p.z > float(A["tuft"]) and abs(p.x) < 0.045 and p.y > H["neck_01"][1])(ob.matrix_world @ v.co)]; bm__.ops.delete(bm, geom=up_, context="VERTS"); bm.to_mesh(ob.data); bm.free(); log("tuft: took", len(up_), "points")
    if part == HEAD:      # (scraps of his old collar that hang loose round the neck are taken off)
        import bmesh as bm__
        bm = bm__.new(); bm.from_mesh(ob.data); bm.verts.ensure_lookup_table(); at_ = {}
        for v in bm.verts: at_.setdefault(tuple(round(x / 0.0003) for x in v.co), []).append(v)
        seen, gone = set(), []
        for v0 in bm.verts:
            if v0.index in seen: continue
            seen.add(v0.index); st = [v0]; isle = []
            while st:
                v = st.pop(); isle.append(v)
                for w in [e.other_vert(v) for e in v.link_edges] + at_[tuple(round(x / 0.0003) for x in v.co)]:
                    if w.index not in seen: seen.add(w.index); st.append(w)
            zs_ = [(ob.matrix_world @ v.co).z for v in isle]
            if len(isle) < 700 and max(zs_) < H["head"][2] + 0.03: gone += isle
        if gone: bm__.ops.delete(bm, geom=gone, context="VERTS"); bm.to_mesh(ob.data); log("scraps at the neck: took", len(gone), "points")
        bm.free()
    send(ob)
    if part == HEAD:
        # the same head for under things: what they cover lies flat on one smooth skull there, body A's without ears or nose, hair and beard too, so one hat, balaclava or gaiter fits every face.
        # Cap: under a hat or helmet. Low: under a beanie, the tops of the ears too. Mask: all but the eyes. Gait: the nose down. GaitCap, GaitLow: both.
        egg = ob
        if NAME != "SK_ZS_OpA":
            with bpy.data.libraries.load(OUT.replace(NAME, "SK_ZS_OpA") + "SK_ZS_OpA_parts.blend") as (src_, dst_): dst_.objects = ["SK_ZS_OpA_Head"]
            egg = dst_.objects[0]; scene.collection.objects.link(egg); bpy.context.view_layer.update()
        em = egg.data.copy(); em.transform(egg.matrix_world); eb = bpy.data.objects.new("egg", em); scene.collection.objects.link(eb); eb.vertex_groups.clear(); import bmesh as bm__
        bm = bm__.new(); bm.from_mesh(em); bm__.ops.remove_doubles(bm, verts=bm.verts, dist=2e-4); bm__.ops.holes_fill(bm, edges=bm.edges, sides=0); bm.to_mesh(em); bm.free(); bpy.context.view_layer.objects.active = eb
        for o_ in bpy.context.selected_objects: o_.select_set(False)
        eb.select_set(True); m = eb.modifiers.new("r", "REMESH"); m.mode = "VOXEL"; m.voxel_size = 0.004; m = eb.modifiers.new("s", "SMOOTH"); m.factor = 0.5; m.iterations = 140; m = eb.modifiers.new("t", "TRIANGULATE")
        for k_ in "rst": bpy.ops.object.modifier_apply(modifier=k_)
        EGG = BVHTree.FromPolygons([tuple(v.co) for v in eb.data.vertices], [tuple(p.vertices) for p in eb.data.polygons]); bpy.data.objects.remove(eb)
        if egg is not ob: bpy.data.objects.remove(egg)
        crown_ = 1.84; M_ = np.array(ob.matrix_world); q0 = np.empty(len(ob.data.vertices) * 3, np.float32); ob.data.vertices.foreach_get("co", q0); q0 = q0.reshape(-1, 3) @ M_[:3, :3].T + M_[:3, 3]; z_ = q0[:, 2]
        soft = lambda x: np.clip(x, 0, 1); back_ = soft((q0[:, 1] - H["head"][1] + 0.03) / 0.10); w_cap = soft((z_ - (crown_ - 0.088 - 0.055 * back_)) / 0.012); w_gait = soft((crown_ - 0.150 - 0.030 * back_ - z_) / 0.008)
        w_low = soft((z_ - (crown_ - 0.106 - 0.045 * back_)) / 0.014); w_mask = 1 - soft((0.034 - np.abs(z_ - (crown_ - 0.138))) / 0.008) * soft((H["head"][1] - 0.015 - q0[:, 1]) / 0.012)
        def flat(tree, deep):
            hit = [tree.find_nearest(Vector(p.tolist())) for p in q0]; return np.array([list(n[0] - n[1] * float(d_)) if n[0] is not None else p for n, p, d_ in zip(hit, q0.tolist(), np.broadcast_to(deep, len(q0)))])
        f7, fe = flat(ASKULL, 0.007), flat(EGG, 0.003 + 0.008 * soft((q0[:, 1] - H["head"][1] - 0.01) / 0.03) * soft((1.73 - z_) / 0.02)); Mi = np.linalg.inv(M_)
        fm = flat(EGG, 0.003 + 0.008 * soft((q0[:, 1] - H["head"][1] - 0.01) / 0.03) * soft((1.73 - z_) / 0.02) + 0.009 * soft((1.68 - z_) / 0.02) * soft((z_ - 1.49) / 0.03))      # (a full beard goes in deeper still under the cloth)
        for nm_, to_ in (("HeadCap", ((w_cap, f7),)), ("HeadLow", ((w_low, fe),)), ("HeadMask", ((w_mask, fm),)), ("HeadGait", ((w_gait, fe),)), ("HeadGaitCap", ((w_gait, fe), (w_cap, f7))), ("HeadGaitLow", ((w_gait, fe), (w_low, fe)))):
            cap = ob.copy(); cap.data = ob.data.copy(); cap.name = NAME + "_" + nm_; scene.collection.objects.link(cap); q = q0.copy()
            for w_, fl_ in to_: q = q + (fl_ - q) * w_[:, None]
            q = q @ Mi[:3, :3].T + Mi[:3, 3]; cap.data.vertices.foreach_set("co", q.astype(np.float32).ravel()); cap.data.update(); send(cap)
bpy.data.objects.remove(body)
bpy.ops.outliner.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT + NAME + "_parts.blend")
log("done")
