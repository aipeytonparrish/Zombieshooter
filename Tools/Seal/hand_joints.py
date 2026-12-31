# The hands' joints put where a hand's joints are. Meshy's auto-rig sets the first finger joint out at the web, or beyond (palms of 6 to 17 cm on
# bodies of one height), once off the hand altogether, and once gave a glove's four fingers one bone: fists would not close, fingers stood open
# on every gun. Here the fingertips and the webs between them are found on the mesh itself, the knuckles, finger joints and the wrist follow from
# a real hand's proportions, and the skin is weighted again to them. The body before is kept as <name>_autohand.blend.
#   blender -b --factory-startup --python Tools/Seal/hand_joints.py -- SK_ZS_Seal_Fighter_A [dry]
# Writes <name>.blend and <name>.fbx again (then faces.py / cut_body.py, import).
import bpy, sys, os, heapq, json, math, shutil
import numpy as np
from mathutils import Vector, Matrix, Quaternion
from mathutils.kdtree import KDTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
args = sys.argv[sys.argv.index("--") + 1:]; NAME = args[0]; DRY = "dry" in args; D = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
SRC = D + NAME + "_autohand.blend"
if not os.path.exists(SRC): shutil.copyfile(D + NAME + ".blend", SRC)
bpy.ops.wm.open_mainfile(filepath=SRC)
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; me = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.vertices))
AW = arm.matrix_world.copy(); AWi = AW.inverted(); MW = np.array(me.matrix_world); nv = len(me.data.vertices)
co = np.empty(nv * 3, np.float32); me.data.vertices.foreach_get("co", co); P = co.reshape(-1, 3).astype(float) @ MW[:3, :3].T + MW[:3, 3]
R = {b.name: AW @ b.matrix_local for b in arm.data.bones}; J = {n: np.array(m.translation) for n, m in R.items()}
G = {g.name: g.index for g in me.vertex_groups}; W = {}
for v in me.data.vertices:
    for g in v.groups: W.setdefault(g.group, {})[v.index] = g.weight
def wt(n):
    a = np.zeros(nv)
    if n in G:
        for i, w in W.get(G[n], {}).items(): a[i] = w
    return a
# the mesh sewn up (the scan is split along its texture's seams)
key = np.round(P * 20000).astype(np.int64); _, rep = np.unique(key, axis=0, return_inverse=True); rep = rep.ravel(); nr = rep.max() + 1
Q = np.zeros((nr, 3)); Q[rep] = P
ed = np.empty(len(me.data.edges) * 2, np.int64); me.data.edges.foreach_get("vertices", ed); ed = rep[ed].reshape(-1, 2); ed = ed[ed[:, 0] != ed[:, 1]]
FING = ("index", "middle", "ring", "pinky"); unit = lambda v: v / max(np.linalg.norm(v), 1e-9)
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
NEWJ, NEWW, REPORT = {}, {}, {}
def graph(mask):
    adj = {}
    for a, b in ed[mask[ed[:, 0]] & mask[ed[:, 1]]]:
        d = float(np.linalg.norm(Q[a] - Q[b])); adj.setdefault(a, []).append((b, d)); adj.setdefault(b, []).append((a, d))
    return adj
def flood(adj, seeds, stop=1e9):
    dist = {s: 0.0 for s in seeds}; h = [(0.0, s) for s in seeds]; heapq.heapify(h)
    while h:
        d, a = heapq.heappop(h)
        if d > dist[a] or d > stop: continue
        for b, l in adj.get(a, ()):
            if d + l < dist.get(b, 1e9): dist[b] = d + l; heapq.heappush(h, (d + l, b))
    return dist
BASE = {}
for PASS, s in ((0, "l"), (0, "r"), (1, "l"), (1, "r")):      # (measured on both hands first: a body has one length of finger)
    chain = [n for n in G if n.endswith("_" + s) and (n.startswith(("lowerarm", "hand", "upperarm") + FING + ("thumb",)))]
    aw = sum(wt(n) for n in chain); am = np.zeros(nr); np.maximum.at(am, rep, aw)
    elbow = J["lowerarm_" + s]; far = Q - J["upperarm_" + s]; dist0 = np.linalg.norm(far, axis=1); dist0[am < .5] = 0
    tip0 = int(np.argmax(dist0)); axis = unit(elbow - Q[tip0]); near = (am > .5) & (np.linalg.norm(Q - Q[tip0], axis=1) < .27)
    adj = graph(near); geo = set(adj); gi = np.array(sorted(geo)); far0 = np.linalg.norm(Q[gi] - Q[tip0], axis=1)
    # the palm's plane and the hand's line, from the skin itself
    H = Q[gi][far0 < .17]; cc = H.mean(0); nrm = np.linalg.svd(H - cc, full_matrices=False)[2][2]; cuff = Q[gi][(far0 > .15) & (far0 < .18)].mean(0)
    ed2 = ed[near[ed[:, 0]] & near[ed[:, 1]]]; S3 = np.concatenate([Q[ed2[:, 0]] * (1 - k) + Q[ed2[:, 1]] * k for k in np.linspace(0, 1, 6)[:-1]])
    aim = Q[gi][far0 < .06].mean(0); cols = []
    def outline(p, r=0.0):      # the outline's upper edge, column by column (1 mm), the view turned by r in its plane
        c_, s_ = math.cos(r), math.sin(r); q = np.stack([p[:, 0] * c_ - (p[:, 1] - .12) * s_, p[:, 0] * s_ + (p[:, 1] - .12) * c_ + .12], 1)
        k = np.round((q[:, 0] + .12) * 1000).astype(int); ok = (k >= 0) & (k < 240); o = np.zeros(240); np.maximum.at(o, k[ok], q[ok, 1]); return o
    def peaks(o):
        sm = np.convolve(np.pad(o, 1, mode="edge"), [.25, .5, .25], "valid"); pk = []
        for i in range(1, 239):
            if sm[i] < .05 or sm[i] < sm[i - 1] or sm[i] <= sm[i + 1]: continue
            lo = []
            for r in (range(i - 1, -1, -1), range(i + 1, 240)):
                m0 = sm[i]
                for q in r:
                    if sm[q] > sm[i]: break
                    m0 = min(m0, sm[q])
                lo.append(m0)
            pk.append((sm[i] - max(lo), i))
        pk = sorted([p for p in pk if p[0] > .0008], reverse=True); keep = []
        for p in pk:      # (two bumps nearer than a finger's width are one tip)
            if all(abs(p[1] - q[1]) >= 13 for q in keep): keep.append(p)
        return keep[:5], sm
    def flat(nr_, aim_): h_ = aim_ - cuff; h_ = unit(h_ - nr_ * (h_ @ nr_)); a_ = np.cross(nr_, h_); return h_, a_, np.stack([(S3 - cuff) @ a_, (S3 - cuff) @ h_], 1)
    best = (-1,)      # the view that shows the fingers most apart: tipped about the hand's line, and turned in its plane
    for deg in range(-60, 61, 10):
        h_ = unit(aim - cuff - nrm * ((aim - cuff) @ nrm)); n_ = nrm * math.cos(math.radians(deg)) + np.cross(h_, nrm) * math.sin(math.radians(deg)); hh, aa, p2 = flat(n_, aim)
        for r in (-.4, -.3, -.2, -.1, 0, .1, .2, .3, .4):
            pk, sm = peaks(outline(p2, r)); sc_ = sum(min(p[0], .06) for p in pk) + .2 * len(pk)
            if sc_ > best[0]: best = (sc_, n_, r, hh, aa)
    nrm = best[1]; hand = unit(best[3] * math.cos(best[2]) + best[4] * math.sin(best[2])); across = np.cross(nrm, hand)
    u = (S3 - cuff) @ across; v = (S3 - cuff) @ hand; P2 = np.stack([u, v], 1); pk, sm = peaks(outline(P2)); cols = sorted(i for _, i in pk)
    if len(cols) < 4: print("HANDS", NAME, s, "only", len(cols), "tips in the outline") if PASS else 0; continue
    def web(i, j):      # the bottom of the gap between two tips, looking down it at several slants
        A_, B_ = np.array([i / 1000 - .12, sm[i]]), np.array([j / 1000 - .12, sm[j]]); deep = (-1, None)
        for r in np.arange(-.45, .46, .05):
            c_, s_ = math.cos(r), math.sin(r); T2 = lambda q: (q[0] * c_ - (q[1] - .12) * s_, q[0] * s_ + (q[1] - .12) * c_ + .12); a_, b_ = T2(A_), T2(B_); o = outline(P2, r)
            k0, k1 = sorted((int(round((a_[0] + .12) * 1000)), int(round((b_[0] + .12) * 1000)))); k0, k1 = max(k0, 0), min(k1, 239)
            if k1 - k0 < 4: continue
            m = k0 + int(np.argmin(o[k0:k1 + 1])); d = min(a_[1], b_[1]) - o[m]
            if deep[0] < d < .105: x_, y_ = m / 1000 - .12, o[m] - .12; deep = (d, np.array([x_ * c_ + y_ * s_, -x_ * s_ + y_ * c_ + .12]))
        return deep
    W2 = [web(i, j) for i, j in zip(cols, cols[1:])]; side = np.sign((J["thumb_01_" + s] - J["pinky_01_" + s]) @ across)
    if any(w_[1] is None for w_ in W2): print("HANDS", NAME, s, "a web lost") if PASS else 0; continue
    if len(cols) == 5:
        first = W2[0][1][1] + sm[cols[0]] < W2[-1][1][1] + sm[cols[-1]]      # the thumb's end: the deepest web and the lowest tip
        thc = cols[0] if first else cols[-1]; fc = cols[1:] if first else cols[:-1][::-1]; W2 = W2[1:] if first else W2[:-1][::-1]
    else: thc = None; fc = cols if side < 0 else cols[::-1]; W2 = W2 if side < 0 else W2[::-1]
    xy = lambda c: (c / 1000 - .12, sm[c]); tip2 = {f: np.array(xy(c)) for f, c in zip(FING, fc)}
    wx = [w_[1][0] for w_ in W2]; wv = [w_[1][1] for w_ in W2]; nom = {"index": .93, "middle": 1.0, "ring": .94, "pinky": .78}
    dep = [(tip2["index"][1] - wv[0]) / .93, (tip2["middle"][1] - (wv[0] + wv[1]) / 2), (tip2["ring"][1] - (wv[1] + wv[2]) / 2) / .94, (tip2["pinky"][1] - wv[2]) / .78]
    if PASS == 0: BASE[s] = sorted(dep)[-2]; continue      # (a gap can only look shallower than it is: the deeper readings count)
    REPORT[s] = {"webs": [round(100 * float(d), 1) for d in dep], "tips": len(cols)}; seen = [b_ for b_ in BASE.values() if b_ > .052]
    base = float(np.mean(seen)) if seen else .072      # (.072: a glove whose fingers lie together, the scan has no webs)
    base = min(max(base, .058), .088); sd = 1 if fc[0] > fc[-1] else -1
    gap = min(max(abs(wx[0] - wx[2]) / 2, .017), .026)
    bot = {"index": wx[0] + sd * gap / 2, "middle": (wx[0] + wx[1]) / 2, "ring": (wx[1] + wx[2]) / 2, "pinky": wx[2] - sd * gap / 2}
    foot = {f: np.array([bot[f], tip2[f][1] - base * nom[f]]) for f in FING}
    U = np.stack([(Q[gi] - cuff) @ across, (Q[gi] - cuff) @ hand], 1); S2 = np.stack([u, v], 1)
    def line2(p, f):      # along the finger from its tip (m), and aside from it
        d = foot[f] - tip2[f]; d = d / np.linalg.norm(d); r = p - tip2[f]; return r @ d, r @ np.array([-d[1], d[0]])
    def owner(p):
        A = np.stack([np.abs(line2(p, f)[1]) for f in FING], 1); T_ = np.stack([line2(p, f)[0] for f in FING], 1); o = np.argmin(A, 1); r = np.arange(len(p)); up = T_[r, o] < base * np.array([nom[f] for f in FING])[o]
        return np.where(up & (A[r, o] < gap * .75), o, -1), T_[r, o]
    so, st = owner(S2); go, gt = owner(U)
    thumbtip = None
    if thc is not None: thumbtip = gi[int(np.argmin((np.abs(U[:, 0] - xy(thc)[0]) > .006) * 1.0 + np.abs(U[:, 1] - sm[thc])))]
    else:
        m = go < 0; m &= U[:, 1] > wv[1] - .09; thumbtip = gi[int(np.argmax(np.where(m, U[:, 0] * sd, -9)))]
    tips = {f: gi[int(np.argmin(np.linalg.norm(U - tip2[f], axis=1)))] for f in FING}; tips["thumb"] = thumbtip
    dt = {"thumb": flood(adj, [thumbtip], .16)}
    def ringof(f, t, tol=.003):
        if f == "thumb": i = [k for k, d in dt[f].items() if abs(d - t) < tol]; return Q[i] if len(i) > 3 else None
        fi = FING.index(f); a_, b_ = line2(S2, f); m = (np.abs(a_ - t) < tol) & (np.abs(b_) < gap * .62); return S3[m] if m.sum() > 3 else None
    E3 = np.stack([across, hand, nrm])
    def mid(r):      # the middle of a slice, not of its points
        e = E3; q = r @ e.T; c = (np.percentile(q, 3, 0) + np.percentile(q, 97, 0)) / 2; return c @ e
    LEN = {f: base * nom[f] * 1.33 for f in FING}      # knuckle to tip (the web lies a quarter of the way out from the knuckle)
    mids = {f: mid(ringof(f, base * nom[f] * .80)) for f in FING}; tipc = {f: mid(ringof(f, .010, .004)) for f in FING}
    ax = {f: unit(tipc[f] - mids[f]) for f in FING}; fw = unit(sum(ax.values())); back = -hand
    across = unit(mids["index"] - mids["pinky"]); jn = {}
    for f in FING:
        d = unit(-ax[f] * .45 + back * .55); need = LEN[f] - base * nom[f] * .80 - .004
        jn[f] = mids[f] + d * need
    def middle_of(p, n, bias=.5):      # the depth of the hand here: halfway between palm and back
        q = Q[list(geo)]; r = q - p; lat = r - np.outer(r @ n, n); k = np.linalg.norm(lat, axis=1) < .006
        if k.sum() < 4: return p
        h = r[k] @ n; h = h[np.abs(h) < .035]
        return p + n * (h.min() * (1 - bias) + h.max() * bias) if len(h) > 3 else p
    nrm = unit(np.cross(across, hand))      # one of the two faces of the hand; which is the palm: the side the thumb lies on
    thumbside = np.mean([Q[k] for k, d in dt["thumb"].items() if d < .04], 0) - np.mean(list(jn.values()), 0)
    if thumbside @ nrm < 0: nrm = -nrm
    for f in FING: jn[f] = middle_of(jn[f], nrm, .42)
    kn = np.mean([jn["index"], jn["middle"], jn["ring"], jn["pinky"]], 0); palm = max(LEN["middle"] * .92, .092)
    w = jn["middle"] + back * palm; sl = [i for i in geo if abs((Q[i] - w) @ back) < .006]
    if len(sl) > 6: cz = Q[sl]; w = (cz.max(0) + cz.min(0)) / 2 * .5 + cz.mean(0) * .5; w = w + back * ((jn["middle"] + back * palm - w) @ back)
    NEWJ["hand_" + s] = w
    def on(f, t):      # the finger's middle at this distance from the tip
        r = ringof(f, t); return mid(r) if r is not None else None
    for f in FING:
        L = LEN[f]; NEWJ[f + "_01_" + s] = jn[f]
        p3 = on(f, L * .245); p2 = on(f, L * .51); d = unit(p3 - jn[f])
        # (a straight finger bends at the joints it is given; the middle joint may not leave the line by more than the scan's own curl)
        NEWJ[f + "_02_" + s] = p2; NEWJ[f + "_03_" + s] = p3
    good = sum(1 for i in (1, 2, 3) if min(np.linalg.norm(Q[near] - J["thumb_0%d_%s" % (i, s)], axis=1)) < .02) == 3 and np.linalg.norm(J["thumb_03_" + s] - Q[tips["thumb"]]) < .045
    if not good or "thumb" in args:
        L = LEN["middle"] * 1.02; r3 = on("thumb", L * .27); r2 = on("thumb", L * .55); tside = unit(jn["index"] - jn["pinky"]); cmc = w + hand * .016 + tside * .021 + nrm * .008
        NEWJ["thumb_03_" + s] = r3; NEWJ["thumb_02_" + s] = r2; NEWJ["thumb_01_" + s] = cmc
    REPORT[s].update(base=round(100 * base, 1), finger=round(100 * LEN["middle"], 1), palm=round(100 * float(np.linalg.norm(jn["middle"] - w)), 1), thumb="kept" if good else "made")
    # ---- the skin
    idx = np.array(sorted(geo)); X = Q[idx]; n = len(idx); at = {k: i for i, k in enumerate(idx)}
    own = np.full(n, -1); od = np.full(n, 9.0)
    own[:] = go; od = np.where(go >= 0, gt, 9.0)
    for k, d in dt["thumb"].items():
        if d < .055 and own[at[k]] < 0: own[at[k]] = 4
    # which finger a bit of the palm goes with: sideways nearness to each knuckle's line
    lat = np.stack([np.linalg.norm(np.cross(X - jn[f], unit(NEWJ[f + "_02_" + s] - jn[f])), axis=1) if False else np.abs((X - jn[f] - np.outer((X - jn[f]) @ hand, unit(NEWJ[f + "_02_" + s] - jn[f]))) @ across) for f in FING], 1)
    soft = np.exp(-(lat / .0075) ** 2) + 1e-9; soft /= soft.sum(1, keepdims=True)
    for fi in range(4): soft[own == fi] = np.eye(4)[fi]
    names = ["lowerarm_" + s, "hand_" + s] + [f + "_0%d_%s" % (i, s) for f in FING + ("thumb",) for i in (1, 2, 3)]; col = {k: i for i, k in enumerate(names)}
    M = np.zeros((n, len(names)))
    # the thumb's share: what it had where its rig was good, else by its own line
    tj = [NEWJ.get("thumb_0%d_%s" % (i, s), J["thumb_0%d_%s" % (i, s)]) for i in (1, 2, 3)] + [Q[tips["thumb"]]]
    def bones(p, js, r):      # smooth weights along a chain of joints: how far past each joint, across it over 2r
        out = np.zeros((len(p), len(js) - 1)); u = [ss(-r[i], r[i], np.minimum((p - js[i]) @ unit(js[i + 1] - js[i]), (p - js[i]) @ unit(js[i] - js[i - 1]) if i else 9)) for i in range(len(js) - 1)]
        for i in range(len(js) - 1): out[:, i] = u[i] * (1 - u[i + 1] if i + 1 < len(js) - 1 else 1)
        return out, u[0]
    if good:
        tw = np.zeros((nr, 3))
        for i in (1, 2, 3): np.maximum.at(tw[:, i - 1], rep, wt("thumb_0%d_%s" % (i, s)))
        tw = tw[idx]; tw[(own >= 0) & (own < 4)] = 0
    else:
        b, u0 = bones(X, tj, (.012, .008, .006)); seg = np.minimum.reduce([np.linalg.norm(X - (a + np.clip((X - a) @ (q - a) / max((q - a) @ (q - a), 1e-9), 0, 1)[:, None] * (q - a)), axis=1) for a, q in zip(tj, tj[1:])])
        share = np.where(own == 4, 1.0, 1 - ss(.012, .026, seg)); share[(own >= 0) & (own < 4)] = 0; tw = b * share[:, None]
    ts = np.clip(tw.sum(1), 0, 1); tw = tw / np.maximum(tw.sum(1), 1e-6)[:, None] * ts[:, None]
    fing = np.zeros((n, 12))
    for fi, f in enumerate(FING):
        js = [jn[f], NEWJ[f + "_02_" + s], NEWJ[f + "_03_" + s], Q[tips[f]]]; b, _ = bones(X, js, (.011, .0065, .0055))
        pure = own == fi; b[pure] /= np.maximum(b[pure].sum(1), .02)[:, None] if False else 1
        fing[:, fi * 3:fi * 3 + 3] = b * soft[:, fi:fi + 1]
    arm_h = ss(-.022, .016, (X - w) @ hand)      # 0 forearm .. 1 hand
    M[:, 2:14] = fing * (1 - ts)[:, None]; M[:, 14:17] = tw
    left = np.clip(1 - M[:, 2:].sum(1), 0, 1); M[:, 1] = left * arm_h; M[:, 0] = left * (1 - arm_h)
    for _ in range(3):      # soft over the skin
        N = M.copy(); cnt = np.ones(n)
        for a, i in at.items():
            for b, _l in adj[a]:
                N[i] += M[at[b]]; cnt[i] += 1
        M = .5 * M + .5 * N / cnt[:, None]
    M /= M.sum(1, keepdims=True)
    NEWW[s] = (idx, names, M, w, hand)
for s, r in REPORT.items(): print("HANDS", NAME, s, r)
if DRY or len(NEWW) < 2: print("HANDS", NAME, "nothing written"); sys.exit()
# ---- the bones
MANN = ROOT + "/Saved/Blender/Deaths/Rifle_Idle.fbx"; before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=MANN, automatic_bone_orientation=False, ignore_leaf_bones=False)
mo = [o for o in bpy.data.objects if o not in before]; man = [o for o in mo if o.type == "ARMATURE"][0]; man.animation_data_clear()
R0 = {b.name: man.matrix_world @ b.matrix_local for b in man.data.bones}
for o in mo: bpy.data.objects.remove(o)
order = []
def walk(b):
    order.append(b.name)
    for k in b.children: walk(k)
for b in arm.data.bones:
    if b.parent is None: walk(b)
def frame(H, m, i, p): x = (m - H).normalized(); z = x.cross((i - p).normalized()).normalized(); return Matrix((x, z.cross(x), z)).transposed()
NEW = {n: m.copy() for n, m in R.items()}; V = lambda a: Vector([float(x) for x in a])
for n, p in NEWJ.items(): NEW[n].translation = V(p)
for s in "lr":
    for n, c in (("lowerarm_" + s, "hand_" + s),):      # the forearm turned to the wrist's new place
        q = (R[c].translation - R[n].translation).rotation_difference(NEW[c].translation - R[n].translation); t = R[n].translation.copy(); NEW[n] = (q.to_matrix() @ R[n].to_3x3()).to_4x4(); NEW[n].translation = t
        for k in order:
            if "twist" in k and k.startswith("lowerarm") and k.endswith(s):
                f = (R[k].translation - t).length / max((R[c].translation - t).length, 1e-6); NEW[k] = (q.to_matrix() @ R[k].to_3x3()).to_4x4(); NEW[k].translation = t.lerp(NEW[c].translation, f)
    t = lambda M_, n: M_[n + "_" + s].translation
    F0 = frame(t(R0, "hand"), t(R0, "middle_01"), t(R0, "index_01"), t(R0, "pinky_01")); F1 = frame(t(NEW, "hand"), t(NEW, "middle_01"), t(NEW, "index_01"), t(NEW, "pinky_01")); q = F1 @ F0.inverted()
    def put(n, rot): p = NEW[n].translation.copy(); NEW[n] = rot.to_4x4(); NEW[n].translation = p
    put("hand_" + s, q @ R0["hand_" + s].to_3x3())
    for f in FING + ("thumb",):
        last = q
        for i in (1, 2, 3):
            n = "%s_0%d_%s" % (f, i, s)
            if i < 3:
                c = "%s_0%d_%s" % (f, i + 1, s); d0 = q @ (R0[c].translation - R0[n].translation); d1 = NEW[c].translation - NEW[n].translation; last = d0.rotation_difference(d1).to_matrix() @ q
            put(n, last @ R0[n].to_3x3())
    for k in ("ik_hand_" + s,) + (("ik_hand_gun",) if s == "r" else ()):
        if k in NEW: NEW[k].translation = NEW["hand_" + s].translation
bpy.context.view_layer.objects.active = arm
for o in bpy.data.objects: o.select_set(o is arm)
pp = arm.data.pose_position; arm.data.pose_position = "POSE"
for pb in arm.pose.bones: pb.rotation_mode = "QUATERNION"; pb.matrix_basis = Matrix.Identity(4)
mod = [m for m in me.modifiers if m.type == "ARMATURE"][0]; mod.show_viewport = False
sc = AW.to_scale().x
for n in order:
    m = NEW[n]; arm.pose.bones[n].matrix = AWi @ m if False else Matrix.LocRotScale(AWi @ m.translation, (AW.to_quaternion().inverted() @ m.to_quaternion()), None); bpy.context.view_layer.update()
bpy.ops.object.mode_set(mode="POSE"); bpy.ops.pose.armature_apply(selected=False); bpy.ops.object.mode_set(mode="OBJECT"); arm.data.pose_position = pp; mod.show_viewport = True
err = max((AW @ arm.data.bones[n].head_local - NEW[n].translation).length for n in order)
# ---- the weights, on every split copy of each point
inv = {}
for v, r in enumerate(rep): inv.setdefault(r, []).append(v)
for s, (idx, names, M, w, hand) in NEWW.items():
    gone = [G[n] for n in G if n.endswith("_" + s) and n.startswith(("hand", "lowerarm") + FING + ("thumb",))]
    keep = ("upperarm_" + s,)
    vg = {n: me.vertex_groups.get(n) or me.vertex_groups.new(name=n) for n in names}; other = {}
    for i, r in enumerate(idx):
        ks = np.argsort(-M[i])[:4]; ks = [k for k in ks if M[i, k] > .01]; tot = sum(M[i, k] for k in ks); vs = inv[r]
        part = sum(W.get(g, {}).get(vs[0], 0) for g in gone); part = 1.0 if (Q[r] - w) @ hand > -.03 else part      # (up the sleeve the upper arm may still have its share)
        if (Q[r] - w) @ hand < -.045: continue
        for v in vs:
            for e in list(me.data.vertices[v].groups):
                if e.group in gone or part >= 1.0: me.vertex_groups[e.group].remove([v])
            for k in ks: vg[names[k]].add([v], float(M[i, k] / tot * part), "REPLACE")
import sys as _s, os as _o; _s.path.insert(0, _o.path.dirname(_o.path.abspath(__file__))); from weld_weights import weld; weld(me)
print("HANDS", NAME, "skeleton error %.5f" % err)
json.dump({n: list(NEW[n].translation) for n in order}, open(D + "joints.json", "w"), indent=0)
bpy.ops.wm.save_as_mainfile(filepath=D + NAME + ".blend")
for o in bpy.data.objects: o.select_set(o in (arm, me))
bpy.context.view_layer.objects.active = arm; old = list(me.data.materials); me.data.materials.clear(); me.data.materials.append(bpy.data.materials.new("M_" + NAME))
bpy.ops.export_scene.fbx(filepath=D + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                         use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("HANDS", NAME, "written")
