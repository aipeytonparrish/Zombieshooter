# Turns a Meshy AI character (an unrigged A-pose statue of 1.5-3 million triangles) into a game body on the UE4
# mannequin skeleton, so every clip the game already plays drives it.
#   1. scales it to the height asked for, feet on the ground, centred;
#   2. cuts a copy down to the triangle budget (the UVs stay, so Meshy's 4K textures still fit);
#   3. bakes the full-detail statue (and its own normal map) into a new normal map for the cut copy, plus an
#      ambient-occlusion map for contact shadow in the folds;
#   4. measures the body (arms, legs, crotch, shoulders) in horizontal slices and moves the mannequin's joints onto
#      it, keeping each bone's own twist, so a clip's rotations mean the same on this body;
#   5. skins it: heat weights on a closed voxel copy of the body (Meshy meshes are open shells heat cannot solve),
#      carried over to the real mesh by nearest surface, four bones a vertex; then (6b) finds each real hand from those
#      weights, lays the wrist and finger bones on it and weights the palm and fingers to them (--hands 0: not);
#   6. writes <name>.fbx and the textures to Saved/Blender/Meshy/<name>/, with check pictures: the joints over the
#      body, and the body in the rifle idle's first frame posed the way Unreal poses it.
# Run: blender -b --factory-startup --python Tools/Blender/rig_meshy.py -- --in <meshy fbx> --name SK_ZS_X
#      [--height 1.80] [--tris 120000] [--bake 1] [--hand 1.0]
# Needs Saved/Blender/Deaths/Rifle_Idle.fbx (Tools/Import/import_deaths.py "export" writes it).
import bpy, sys, os, math, time, json
import numpy as np
from mathutils import Vector, Matrix, Quaternion

T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"in": "", "name": "SK_ZS_Test", "height": "1.80", "tris": "120000", "bake": "1", "hand": "1.0", "weights": "heat"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
IN = A["in"]; NAME = A["name"]; HEIGHT = float(A["height"]); TRIS = int(A["tris"]); BAKE = A["bake"] == "1"
OUT = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
os.makedirs(OUT, exist_ok=True)
RIG = ROOT + "/Saved/Blender/Deaths/Rifle_Idle.fbx"
REPORT = open(OUT + "rig_report.txt", "w")
def log(*a):
    s = " ".join(str(x) for x in a)
    print("RIG %6.1fs %s" % (time.time() - T0, s), flush=True)
    REPORT.write(s + "\n"); REPORT.flush()

def select_only(*objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]

def verts_np(o):
    co = np.empty(len(o.data.vertices) * 3, dtype=np.float64)
    o.data.vertices.foreach_get("co", co)
    return co.reshape(-1, 3)

# ---------------------------------------------------------------------------------------------- 1. the statue
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
(bpy.ops.import_scene.gltf if IN.lower().endswith(".glb") else bpy.ops.import_scene.fbx)(filepath=IN)
hi = [o for o in bpy.data.objects if o.type == "MESH"][0]
hi.name = "HI"
select_only(hi)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
co = verts_np(hi)
mn, mx = co.min(0), co.max(0)
hi.data.transform(Matrix.Translation(Vector((-(mn[0] + mx[0]) / 2, -(mn[1] + mx[1]) / 2, -mn[2]))))
hi.data.transform(Matrix.Scale(HEIGHT / (mx[2] - mn[2]), 4))
hi.data.update()
tris_hi = sum(len(p.vertices) - 2 for p in hi.data.polygons)
log("statue", os.path.basename(IN), "tris", tris_hi, "height", HEIGHT)

d = os.path.dirname(IN); base = os.path.splitext(os.path.basename(IN))[0]
TEX = {k: os.path.join(d, base + suf + ".png") for k, suf in
       (("base", ""), ("normal", "_normal"), ("metallic", "_metallic"), ("roughness", "_roughness"))}
for k, p in TEX.items():
    log("texture", k, os.path.exists(p))

# ---------------------------------------------------------------------------------------------- 2. the cut copy
lo = hi.copy(); lo.data = hi.data.copy(); lo.name = "LO"; scene.collection.objects.link(lo)
select_only(lo)
m = lo.modifiers.new("cut", "DECIMATE"); m.ratio = min(1.0, TRIS / max(tris_hi, 1)); m.use_collapse_triangulate = True
bpy.ops.object.modifier_apply(modifier="cut")
try:
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
except Exception:
    pass
lo.data.shade_smooth()
hi.data.shade_smooth()
log("cut to", sum(len(p.vertices) - 2 for p in lo.data.polygons), "tris")

# ---------------------------------------------------------------------------------------------- 3. bake
def img_node(mat, path=None, image=None, noncolor=False):
    n = mat.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = image if image else bpy.data.images.load(path)
    if noncolor:
        n.image.colorspace_settings.name = "Non-Color"
    return n

def pbr_material(name, normal_path):
    mat = bpy.data.materials.new(name); mat.use_nodes = True
    nt = mat.node_tree; bsdf = nt.nodes["Principled BSDF"]
    if os.path.exists(TEX["base"]):
        nt.links.new(img_node(mat, TEX["base"]).outputs["Color"], bsdf.inputs["Base Color"])
    if normal_path and os.path.exists(normal_path):
        t = img_node(mat, normal_path, noncolor=True); nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(t.outputs["Color"], nm.inputs["Color"]); nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    return mat

hi.data.materials.clear(); hi.data.materials.append(pbr_material("HI_mat", TEX["normal"]))
lo.data.materials.clear(); lo_mat = pbr_material("LO_mat", None); lo.data.materials.append(lo_mat)

def bake(kind, size, fname, **kw):
    img = bpy.data.images.new(kind, size, size, alpha=False, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    n = img_node(lo_mat, image=img, noncolor=True)
    lo_mat.node_tree.nodes.active = n
    select_only(hi, lo, active=lo)
    t = time.time()
    bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=0.012, max_ray_distance=0.05, margin=16, **kw)
    img.filepath_raw = OUT + fname; img.file_format = "PNG"; img.save()
    lo_mat.node_tree.nodes.remove(n)
    log("baked", kind, size, "in %.0fs" % (time.time() - t))

if BAKE:
    scene.render.engine = "CYCLES"
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dev in ("OPTIX", "CUDA"):
            try:
                prefs.compute_device_type = dev; prefs.get_devices()
                if any(x.type == dev for x in prefs.devices):
                    for x in prefs.devices:
                        x.use = x.type == dev
                    scene.cycles.device = "GPU"; log("bake device", dev); break
            except Exception:
                pass
    except Exception as e:
        log("no GPU", e)
    scene.cycles.samples = 4
    bake("NORMAL", 4096, NAME + "_Normal.png", normal_space="TANGENT")
    scene.world = scene.world or bpy.data.worlds.new("w")
    scene.world.light_settings.distance = 0.25
    scene.cycles.samples = 64
    bake("AO", 2048, NAME + "_AO.png")

# ---------------------------------------------------------------------------------------------- 4. measure
V = verts_np(hi)            # the full statue: a thin slice of the cut copy has gaps between its vertices
H = V[:, 2].max()

def clusters(sel, axis=0, gap=0.02):
    if len(sel) == 0:
        return []
    order = np.argsort(sel[:, axis]); s = sel[order]
    cuts = np.where(np.diff(s[:, axis]) > gap)[0]
    out = []
    for part in np.split(s, cuts + 1):
        out.append(dict(lo=part[:, axis].min(), hi=part[:, axis].max(), c=part.mean(0), n=len(part), pts=part))
    return out

def slab(z, dz=0.003, where=None):
    m = np.abs(V[:, 2] - z) < dz
    if where is not None:
        m &= where
    return V[m]

# A front silhouette, rendered: rows of pixels show exactly where an arm hangs clear of the body and where the legs part
# (a slice of vertices has gaps of its own between them).
SIL_N = 1600
def silhouette():
    sc = bpy.context.scene
    keep = (sc.render.engine, sc.render.film_transparent, sc.render.resolution_x, sc.render.resolution_y)
    sc.render.engine = "BLENDER_WORKBENCH"; sc.render.film_transparent = True
    sc.render.resolution_x = SIL_N; sc.render.resolution_y = SIL_N
    sc.display.shading.light = "FLAT"; sc.display.shading.color_type = "SINGLE"
    cam = bpy.data.objects.new("silcam", bpy.data.cameras.new("silcam")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = "ORTHO"; cam.data.ortho_scale = H * 1.04
    cam.location = (0, -8, H / 2); cam.rotation_euler = (math.radians(90), 0, 0)
    lo.hide_render = True
    sc.render.filepath = OUT + "sil.png"; bpy.ops.render.render(write_still=True)
    lo.hide_render = False
    img = bpy.data.images.load(OUT + "sil.png")
    a = np.array(img.pixels[:]).reshape(SIL_N, SIL_N, 4)[:, :, 3] > 0.5     # rows from the bottom
    bpy.data.images.remove(img); bpy.data.objects.remove(cam)
    sc.render.engine, sc.render.film_transparent, sc.render.resolution_x, sc.render.resolution_y = keep
    return a, H * 1.04 / SIL_N
SIL, PX = silhouette()
def px_x(i): return (i - SIL_N / 2 + 0.5) * PX
def px_z(j): return H / 2 + (j - SIL_N / 2 + 0.5) * PX
def z_row(z): return int(round((z - H / 2) / PX + SIL_N / 2 - 0.5))
def row_runs(j):
    r = SIL[j]; d = np.diff(np.concatenate(([0], r.astype(np.int8), [0])))
    st = np.where(d == 1)[0]; en = np.where(d == -1)[0] - 1
    return [(px_x(a), px_x(b)) for a, b in zip(st, en)]

def arm_line(side):
    """The arm's centre line from silhouette rows where it hangs clear of the body."""
    rows = []
    for j in range(z_row(0.30 * H), z_row(0.86 * H)):
        runs = sorted((min(side * a, side * b), max(side * a, side * b)) for a, b in row_runs(j))
        runs = [r for r in runs if r[1] > 0.0]
        if len(runs) >= 2 and runs[-1][0] - runs[-2][1] > 0.004 and runs[-2][0] < 0.05 and runs[-1][1] - runs[-1][0] > 0.01:
            rows.append((px_z(j), (runs[-1][0] + runs[-1][1]) / 2, runs[-1][0], runs[-1][1]))
    rows = np.array(rows)
    br = np.where(np.diff(rows[:, 0]) > 4 * PX)[0]
    run = max(np.split(rows, br + 1), key=lambda r: r[-1, 0] - r[0, 0])
    z_tip, z_pit = run[0, 0], run[-1, 0]
    body = run[(run[:, 0] > z_tip + 0.12 * H) & (run[:, 0] < z_pit - 0.03 * H)]
    if len(body) < 5:
        body = run
    # depth: the middle of the arm's own vertices at each height
    pts = []
    for z, xc, xa, xb in body[:: max(1, len(body) // 25)]:
        m = (np.abs(V[:, 2] - z) < 0.004) & (side * V[:, 0] >= xa - 0.002) & (side * V[:, 0] <= xb + 0.002)
        if m.sum() > 5:
            pts.append((xc, (V[m, 1].min() + V[m, 1].max()) / 2, z))
    P = np.array(pts)
    c = P.mean(0); u, sv, vt = np.linalg.svd(P - c); dvec = vt[0]
    if dvec[2] > 0:
        dvec = -dvec
    def at_z(z):
        q = c + (z - c[2]) / dvec[2] * dvec
        return Vector((side * q[0], q[1], q[2]))
    return z_tip, z_pit, at_z, Vector((side * dvec[0], dvec[1], dvec[2])), run

def x_out(z, side):
    """The silhouette's outermost edge on one side at a height."""
    r = SIL[z_row(z)]; idx = np.where(r)[0]
    if not len(idx):
        return 0.0
    return px_x(idx.max()) if side > 0 else -px_x(idx.min())

def mid_y(x0, x1, z, side, dz=0.006):
    m = (np.abs(V[:, 2] - z) < dz) & (side * V[:, 0] >= x0) & (side * V[:, 0] <= x1)
    return (V[m, 1].min() + V[m, 1].max()) / 2 if m.sum() > 5 else 0.0

LM = {}
ARMS = {}
for side, sfx in ((1, "l"), (-1, "r")):
    # the forearm hangs clear of the body: its line is sure; the upper arm lies against the side, so the shoulder
    # joint is found under the outline's shoulder, an arm's half-width in from the edge
    z_tip, z_pit, at_z, dvec, run = arm_line(side)
    half = float(np.median(run[-min(len(run), 40):, 3] - run[-min(len(run), 40):, 2])) / 2
    zS = 0.815 * H
    xo = x_out(zS, side)
    xS = min(max(side * at_z(zS).x, xo - 2.4 * half), xo - 0.9 * half)
    S = Vector((side * xS, mid_y(xS - half, xS + half, zS, side), zS))
    F = at_z(z_tip)
    W = F - dvec * (0.098 * H * float(A["hand"]))
    E = at_z(S.z + (W.z - S.z) * 0.53)
    E.y += 0.01       # the elbow sits a little behind the line in a relaxed A-pose
    ARMS[sfx] = dict(S=S, E=E, W=W, F=F, clear=z_pit - z_tip, half=half)
    log("arm", sfx, "clear of the body from z %.3f to %.3f, half-width %.3f, shoulder" % (z_tip, z_pit, half),
        tuple(round(v, 3) for v in S), "elbow", tuple(round(v, 3) for v in E), "wrist", tuple(round(v, 3) for v in W))
# Meshy stands its figures symmetrically: the arm seen clear of the body for longer is the surer one, mirrored
best = max(ARMS, key=lambda k: ARMS[k]["clear"])
for sfx in ("l", "r"):
    src = ARMS[best] if sfx != best and ARMS[sfx]["clear"] < 0.8 * ARMS[best]["clear"] else ARMS[sfx]
    flip = -1 if src is not ARMS[sfx] else 1
    for key, bone in (("S", "upperarm_"), ("E", "lowerarm_"), ("W", "hand_"), ("F", "tip_")):
        v = src[key].copy(); v.x *= flip; LM[bone + sfx] = v
    LM["half_" + sfx] = src["half"]
    if flip < 0 and ARMS[sfx]["clear"] > 0.07 * H:
        # its own hand was seen clear of the body: keep it, and put the elbow between the mirrored shoulder and it
        LM["hand_" + sfx] = ARMS[sfx]["W"].copy(); LM["tip_" + sfx] = ARMS[sfx]["F"].copy()
        Sx = LM["upperarm_" + sfx]; LM["lowerarm_" + sfx] = Sx + (LM["hand_" + sfx] - Sx) * 0.53 + Vector((0, 0.01, 0))
    if flip < 0:
        log("arm", sfx, "mirrored from", best)

# The hand itself. The outline loses the arm where the hand hangs against the thigh or a pouch, so the fingertips taken
# from it were a palm short: the wrist bone sat up the sleeve, the finger bones over the palm, and the heat weights
# gave the whole hand to a fingertip bone - it swung off the rifle when the game closed the fingers. Follow the hand
# down from the wrist one thin slice at a time (each slice's middle, near the last) to where it ends, and lay the wrist
# and the hand's line on what was found.
HAND_LINE = {}
HAND_FOUND = {}
def slice_piece(z, c, R=0.10, gap=0.008):
    """The piece of a thin slice joined up with the point nearest c (gaps under 8 mm bridged): the hand's own outline,
    not the thigh beside it."""
    P = V[np.abs(V[:, 2] - z) < 0.0035]
    if len(P):
        P = P[np.hypot(P[:, 0] - c[0], P[:, 1] - c[1]) < R]
    if len(P) < 6:
        return None
    if len(P) > 2500:
        P = P[np.random.default_rng(0).choice(len(P), 2500, replace=False)]
    Q = P[:, :2]
    D = np.hypot(Q[:, None, 0] - Q[None, :, 0], Q[:, None, 1] - Q[None, :, 1]) < gap
    seen = np.zeros(len(Q), bool)
    front = [int(np.argmin(np.hypot(Q[:, 0] - c[0], Q[:, 1] - c[1])))]
    seen[front] = True
    while front:
        nb = np.where(D[front].any(0) & ~seen)[0]
        seen[nb] = True
        front = list(nb)
    return Q[seen]
for side, sfx in (((1, "l"), (-1, "r")) if A.get("handfollow", "0") == "1" else ()):   # (the outline-time follow: off - see 6b)
    W0 = LM["hand_" + sfx].copy()
    c = np.array([W0.x, W0.y]); z = W0.z
    path = []
    zmin = W0.z - 0.20 * H
    widest = max(0.13, 2.6 * LM["half_" + sfx])
    why = "reached the search's end"
    pressed = 0
    while z > zmin:
        piece = slice_piece(z, c)
        if piece is not None and (np.hypot(*(piece.mean(0) - c)) > 0.03 or max(np.ptp(piece[:, 0]), np.ptp(piece[:, 1])) > widest):
            # Pressed against something (a holster on the hip): only a hand's breadth round the last middle is the hand.
            piece = piece[np.hypot(piece[:, 0] - c[0], piece[:, 1] - c[1]) < 0.045 * H / 1.8]
            pressed += 1
        if piece is None or len(piece) < 6:
            why = "ends" + (" (%d slices pressed against something)" % pressed if pressed else "")
            break
        c = piece.mean(0)
        path.append((c[0], c[1], z))
        z -= 0.005
    hand_len = 0.098 * H * float(A["hand"])
    if len(path) < 8 or W0.z - path[-1][2] < 0.6 * hand_len:
        log("hand", sfx, "not followed (%d slices, %s): the outline's wrist kept" % (len(path), why))
        continue
    Pp = np.array(path)
    F = Vector(Pp[-1])
    seg = Pp[Pp[:, 2] < F.z + hand_len]
    cc = seg.mean(0); _, _, vt = np.linalg.svd(seg - cc); a = Vector(vt[0])
    if a.z > 0:
        a = -a
    if a.z > -0.5:
        a = Vector((0, 0, -1))       # (a hand turned flat across the body: straight down is the safer guess)
    Wn = F - a * hand_len
    log("hand", sfx, "followed %d slices, %s: fingertips at z %.3f (the outline said %.3f), wrist" %
        (len(path), why, F.z, LM["tip_" + sfx].z), tuple(round(v, 3) for v in Wn), "line", tuple(round(v, 2) for v in a))
    HAND_FOUND[sfx] = (Wn, F, a, why.startswith("ends"))
# (A hand that could not be followed - it hangs against a pouch - is the other one mirrored, as the arms are; so is one
# that ran on to the search's end - down the thigh it rested on - when the other came to a clean end.)
for sfx, other in (("l", "r"), ("r", "l")):
    if sfx in HAND_FOUND and (HAND_FOUND[sfx][3] or other not in HAND_FOUND or not HAND_FOUND[other][3]):
        LM["hand_" + sfx], LM["tip_" + sfx], HAND_LINE[sfx] = HAND_FOUND[sfx][0], HAND_FOUND[sfx][1], HAND_FOUND[sfx][2]
for sfx, other in (("l", "r"), ("r", "l")):
    if sfx not in HAND_LINE and other in HAND_LINE:
        for key in ("hand_", "tip_"):
            v = LM[key + other].copy(); v.x = -v.x; LM[key + sfx] = v
        a = HAND_LINE[other].copy(); a.x = -a.x; HAND_LINE[sfx] = a
        log("hand", sfx, "mirrored from", other)

central = np.abs(V[:, 0]) < 0.13 * H
z_cr = 0.45 * H
mid = SIL_N // 2
for j in range(z_row(0.58 * H), z_row(0.30 * H), -1):
    if not SIL[j, mid - 1:mid + 1].any():
        z_cr = px_z(j); break
hip_z = min(max(z_cr + 0.085 * H, 0.50 * H), 0.55 * H)
log("crotch z %.3f, hip joint z %.3f" % (z_cr, hip_z))

for side, sfx in ((1, "l"), (-1, "r")):
    def leg_c(z):
        # the leg's slice nearest the middle; wider and thinner slices, and nearby heights, if nothing is found
        for dz_, wide, n_ in ((0.004, 0.13, 40), (0.006, 0.18, 15), (0.01, 0.22, 8)):
            for zz in (z, z - 0.02, z + 0.02, z - 0.04, z + 0.04):
                s = slab(zz, dz_, (np.abs(V[:, 0]) < wide * H) & (side * V[:, 0] > 0.006))
                cl = [c for c in clusters(s * np.array([side, 1, 1])) if c["n"] > n_]
                if cl:
                    c = min(cl, key=lambda c: c["lo"])["c"].copy(); c[0] *= side
                    c[2] = z
                    return c
        return np.array([side * 0.11 * H / 1.8, 0.0, z])
    up = leg_c(z_cr - 0.03 * H); kn_z = hip_z - 0.516 * (hip_z - 0.074 * H)
    kn = leg_c(kn_z); an = leg_c(0.12 * H)
    hipP = Vector((up[0] * 0.92, up[1], hip_z))
    knee = Vector((kn[0], kn[1] - 0.01, kn_z))
    ankle = Vector((an[0], an[1] + 0.02, 0.074 * H))
    LM["thigh_" + sfx], LM["calf_" + sfx], LM["foot_" + sfx] = hipP, knee, ankle
    log("leg", sfx, "hip", tuple(round(v, 3) for v in hipP), "knee", tuple(round(v, 3) for v in knee),
        "ankle", tuple(round(v, 3) for v in ankle))

# ---------------------------------------------------------------------------------------------- 5. the skeleton
bpy.ops.import_scene.fbx(filepath=RIG, automatic_bone_orientation=False, ignore_leaf_bones=False)
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
arm.animation_data_clear()
idle = [a for a in bpy.data.actions][0] if bpy.data.actions else None
for pb in arm.pose.bones:
    pb.rotation_mode = "QUATERNION"; pb.matrix_basis = Matrix.Identity(4)
bpy.context.view_layer.update()
AW = arm.matrix_world; AWi = AW.inverted()
REST0 = {b.name: (AW @ b.matrix_local) for b in arm.data.bones}           # the mannequin's own rest, world space
HEAD0 = {n: m.translation.copy() for n, m in REST0.items()}
Hm = 1.82                                                                 # the UE4 mannequin's height
s_body = HEIGHT / Hm

# where each joint goes
T = {}
mid_y = (LM["thigh_l"].y + LM["thigh_r"].y) / 2
pel_z = hip_z + 0.008 * H
T["pelvis"] = Vector((0, mid_y, pel_z))
sh_y = (LM["upperarm_l"].y + LM["upperarm_r"].y) / 2
sh_z = (LM["upperarm_l"].z + LM["upperarm_r"].z) / 2
def spine_pt(name):
    f = (HEAD0[name].z - HEAD0["pelvis"].z) / (HEAD0["upperarm_l"].z - HEAD0["pelvis"].z)
    z = pel_z + f * (sh_z - pel_z)
    y0 = mid_y + (HEAD0[name].y - HEAD0["pelvis"].y) * s_body
    y1 = sh_y + (HEAD0[name].y - HEAD0["upperarm_l"].y) * s_body
    return Vector((0, y0 + (y1 - y0) * min(max(f, 0), 1), z))
for n in ("spine_01", "spine_02", "spine_03", "neck_01", "head"):
    T[n] = spine_pt(n)
for sfx, side in (("l", 1), ("r", -1)):
    c0 = HEAD0["clavicle_" + sfx]
    T["clavicle_" + sfx] = Vector((side * abs(c0.x) * s_body, spine_pt("clavicle_" + sfx).y, spine_pt("clavicle_" + sfx).z))
    for n in ("upperarm", "lowerarm", "hand", "thigh", "calf", "foot"):
        T[n + "_" + sfx] = LM[n + "_" + sfx].copy()
    T["ball_" + sfx] = T["foot_" + sfx] + (HEAD0["ball_" + sfx] - HEAD0["foot_" + sfx]) * s_body
    T["ball_" + sfx].z = max(T["ball_" + sfx].z, 0.015 * H)

# each bone points at this child; its rotation turns the old pointing onto the new one, twist kept
AIM = {"spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "neck_01", "neck_01": "head"}
for sfx in ("l", "r"):
    AIM.update({"clavicle_" + sfx: "upperarm_" + sfx, "upperarm_" + sfx: "lowerarm_" + sfx,
                "lowerarm_" + sfx: "hand_" + sfx, "thigh_" + sfx: "calf_" + sfx, "calf_" + sfx: "foot_" + sfx,
                "foot_" + sfx: "ball_" + sfx})
hand_len0 = (HEAD0["middle_01_l"] - HEAD0["hand_l"]).length
# A hand followed down its own line: the hand bone aims along it (at the middle knuckle, laid on it), so the palm and
# fingers turn with the hand and not with the forearm (the statue's hands hang straighter than its forearms).
for sfx, a in HAND_LINE.items():
    L1 = (LM["tip_" + sfx] - T["hand_" + sfx]).length
    sc = max(0.85, min(1.6, L1 / (hand_len0 * 2.05)))
    T["middle_01_" + sfx] = T["hand_" + sfx] + a * (HEAD0["middle_01_" + sfx] - HEAD0["hand_" + sfx]).length * sc
    AIM["hand_" + sfx] = "middle_01_" + sfx
NEW = {}       # world rest matrices of the fitted skeleton
def parent_of(n):
    b = arm.data.bones[n]; return b.parent.name if b.parent else None
def rot_of(n):
    """Rotation this bone's frame turns by."""
    if n in AIM and n in T and AIM[n] in T:
        a = HEAD0[AIM[n]] - HEAD0[n]; b = T[AIM[n]] - T[n]
        if a.length > 1e-5 and b.length > 1e-5:
            return a.rotation_difference(b)
    p = parent_of(n)
    return rot_of(p) if p else Quaternion()
order = []
def walk(b):
    order.append(b.name)
    for c in b.children:
        walk(c)
for b in arm.data.bones:
    if b.parent is None:
        walk(b)
hand_scale = {}
for n in order:
    R0 = REST0[n]; q = rot_of(n)
    if n in T:
        head = T[n]
    else:
        p = parent_of(n)
        if p is None:
            head = HEAD0[n] * s_body if not n.startswith("ik_") else HEAD0[n]
        else:
            # follow the parent: same offset, turned with it and scaled to this body
            sc = s_body
            hp = p if p.startswith("hand_") else None
            if n.startswith(("index", "middle", "ring", "pinky", "thumb")):
                hb = "hand_" + n[-1]
                L1 = (LM["tip_" + n[-1]] - T[hb]).length
                sc = max(0.85, min(1.6, L1 / (hand_len0 * 2.05)))
                hand_scale[n[-1]] = sc
            pq = rot_of(p)
            head = NEW[p].translation + (pq.to_matrix() @ (HEAD0[n] - HEAD0[p])) * sc
            if n.endswith("twist_01_l") or n.endswith("twist_01_r"):
                head = NEW[p].translation + (pq.to_matrix() @ (HEAD0[n] - HEAD0[p])) * \
                       ((T[AIM[p]] - T[p]).length / max((HEAD0[AIM[p]] - HEAD0[p]).length, 1e-5) if p in AIM and p in T else s_body)
    rot = q.to_matrix() @ R0.to_3x3()
    M = rot.to_4x4(); M.translation = head
    NEW[n] = M
for n in ("ik_foot_l", "ik_foot_r"):
    NEW[n] = NEW[n].copy(); NEW[n].translation = NEW["foot_" + n[-1]].translation
for n in ("ik_hand_gun", "ik_hand_r"):
    NEW[n] = NEW[n].copy(); NEW[n].translation = NEW["hand_r"].translation
NEW["ik_hand_l"] = NEW["ik_hand_l"].copy(); NEW["ik_hand_l"].translation = NEW["hand_l"].translation
log("hand scale", hand_scale)

# write the fitted rest: pose every bone onto its new matrix, then make that the rest pose
for n in order:
    arm.pose.bones[n].matrix = AWi @ NEW[n]
    bpy.context.view_layer.update()
select_only(arm)
bpy.ops.object.mode_set(mode="POSE")
bpy.ops.pose.armature_apply(selected=False)
bpy.ops.object.mode_set(mode="OBJECT")
REST1 = {b.name: (AW @ b.matrix_local) for b in arm.data.bones}
err = max((REST1[n].translation - NEW[n].translation).length for n in order)
log("skeleton fitted, largest joint error %.4f m" % err)
json.dump({n: list(REST1[n].translation) for n in order}, open(OUT + "joints.json", "w"), indent=0)

# ---------------------------------------------------------------------------------------------- 6. skin
NODEFORM = ("ik_", "root")
for b in arm.data.bones:
    b.use_deform = not b.name.startswith(NODEFORM) and "twist" not in b.name
proxy = lo.copy(); proxy.data = lo.data.copy(); proxy.name = "PROXY"; scene.collection.objects.link(proxy)
proxy.data.materials.clear()
select_only(proxy)
if A["weights"] != "direct":
    rm = proxy.modifiers.new("vox", "REMESH"); rm.mode = "VOXEL"; rm.voxel_size = float(A.get("voxel", "0.011"))
    bpy.ops.object.modifier_apply(modifier="vox")
    dm = proxy.modifiers.new("cut", "DECIMATE"); dm.ratio = min(1.0, 90000 / max(1, len(proxy.data.polygons) * 2))
    bpy.ops.object.modifier_apply(modifier="cut")
log("proxy", len(proxy.data.vertices), "verts")
# Heat weights need bones lying along the limbs: the mannequin's own bones point every which way (a thigh points
# backwards from the hip), so a stand-in skeleton is laid joint to joint, with the same names
CHILD = dict(AIM)
CHILD.update({"pelvis": "spine_01", "hand_l": "middle_01_l", "hand_r": "middle_01_r"})
for f in ("index", "middle", "ring", "pinky", "thumb"):
    for sfx in ("l", "r"):
        CHILD[f + "_01_" + sfx] = f + "_02_" + sfx; CHILD[f + "_02_" + sfx] = f + "_03_" + sfx
wdata = bpy.data.armatures.new("WEIGH"); warm = bpy.data.objects.new("WEIGH", wdata); scene.collection.objects.link(warm)
select_only(warm); bpy.ops.object.mode_set(mode="EDIT")
for n in order:
    b = arm.data.bones[n]
    if not b.use_deform:
        continue
    eb = wdata.edit_bones.new(n)
    h = REST1[n].translation.copy()
    if n in CHILD and CHILD[n] in REST1:
        t = REST1[CHILD[n]].translation.copy()
    elif n == "head":
        t = h + Vector((0, 0, 0.18 * H / 1.8))
    elif n.startswith("ball"):
        t = h + Vector((0, -0.07, 0))
    elif n.endswith(("_03_l", "_03_r")):
        prev = REST1[n.replace("_03_", "_02_")].translation
        t = h + (h - prev) * 0.9
    else:
        p = parent_of(n); t = h + (h - REST1[p].translation).normalized() * 0.05 if p else h + Vector((0, 0, 0.1))
    if n == "pelvis":
        # the hips' bone runs from the belt down to the crotch, so the seat and the groin follow the hips and not the
        # spine (in a rifle stance the hips face away from the aim and the spine twists back)
        h = Vector((0, h.y, REST1["spine_01"].translation.z - 0.02)); t = Vector((0, h.y, z_cr - 0.01))
    if (t - h).length < 0.005:
        t = h + Vector((0, 0, 0.01))
    eb.head, eb.tail = h, t
bpy.ops.object.mode_set(mode="OBJECT")
select_only(proxy, warm, active=warm)
t = time.time()
bpy.ops.object.parent_set(type="ARMATURE_AUTO")
groups = [g.name for g in proxy.vertex_groups]
empty = [g for g in groups if not any(g == vg.name for vg in proxy.vertex_groups)]
log("heat weights in %.0fs, %d groups" % (time.time() - t, len(groups)))
# carry the weights to the real mesh
for g in groups:
    lo.vertex_groups.new(name=g)
dt = lo.modifiers.new("carry", "DATA_TRANSFER")
dt.object = proxy; dt.use_vert_data = True; dt.data_types_verts = {"VGROUP_WEIGHTS"}
dt.vert_mapping = "POLYINTERP_NEAREST"; dt.layers_vgroup_select_src = "ALL"; dt.layers_vgroup_select_dst = "NAME"
select_only(lo)
bpy.ops.object.modifier_apply(modifier="carry")
bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
try:
    bpy.ops.object.vertex_group_smooth(group_select_mode="ALL", factor=0.5, repeat=2)
except Exception as e:
    log("smooth skipped", e)
bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
bpy.ops.object.vertex_group_normalize_all(lock_active=False)
bpy.ops.object.mode_set(mode="OBJECT")
# The arms hang against the body, so heat leaks: the jacket's sides follow the arm up and stretch into a sheet, and a
# pocket the hand rested on goes with the hand. An arm owns only what lies within a sleeve's reach of its own bones.
P = verts_np(lo)
def seg_dist(a, b):
    a = np.array(a); b = np.array(b); ab = b - a
    t = np.clip(((P - a) @ ab) / max(ab @ ab, 1e-9), 0, 1)
    return np.linalg.norm(P - (a + t[:, None] * ab), axis=1)
FING = ("index", "middle", "ring", "pinky", "thumb")
cleaned = 0
ADJ = []
for sfx, side in (("l", 1), ("r", -1)):
    S_, E_, W_, F_ = [REST1[b + sfx].translation for b in ("upperarm_", "lowerarm_", "hand_")] + [LM["tip_" + sfx]]
    hf = LM["half_" + sfx]
    reach = np.minimum.reduce([seg_dist(S_, E_) / (hf * 1.45), seg_dist(E_, W_) / (hf * 1.55),
                               seg_dist(W_, F_) / max(hf * 1.4, 0.065),
                               np.linalg.norm(P - np.array(S_), axis=1) / (hf * 1.9)])
    gi = {g.index for g in lo.vertex_groups if g.name.startswith(("upperarm_" + sfx, "lowerarm_" + sfx, "hand_" + sfx))
          or (g.name.startswith(FING) and g.name.endswith("_" + sfx))}
    other = np.zeros(len(P))
    for v in lo.data.vertices:
        other[v.index] = sum(g.weight for g in v.groups if g.group not in gi)
    # a vertex the heat gave wholly to the arm stays the arm's unless it is far off (a thumb, a cuff); one shared with
    # the trunk loses the arm's part when it lies beyond a sleeve
    out = [int(i) for i in np.where((side * P[:, 0] > -0.02) & (((reach > 1.0) & (other > 0.05)) | (reach > 2.6)))[0]]
    # Below the elbow, what lies on the body's side of the sleeve (further in from the forearm's line than the sleeve
    # is thick) is the body's, wholly the arm's or not: a holster hanging from the belt by the forearm was the hand's
    # and went with it to the rifle, a strip of leather stretched from the hip.
    if sfx in HAND_LINE:
        Ea, Wa = np.array(E_), np.array(LM["hand_" + sfx])
        ea = Wa - Ea
        ta = np.clip(((P - Ea) @ ea) / max(ea @ ea, 1e-9), 0, 1)
        on = Ea + ta[:, None] * ea
        fore_in = side * (on[:, 0] - P[:, 0])
        fore_d = np.linalg.norm(P - on, axis=1)
        beside = (P[:, 2] < Ea[2]) & (P[:, 2] > Wa[2] - 0.02) & (fore_in > hf * 1.15) & (fore_d > hf * 1.15) & (side * P[:, 0] > -0.02)
        out = sorted(set(out) | set(int(i) for i in np.where(beside)[0]))
        log("arm", sfx, "%d vertices on the body's side of the forearm go to the body" % int(beside.sum()))
    # The hand: only the surface joined up with its fingertips is the hand's. (Heat leaked from the hand hanging by the
    # thigh into patches of the trousers, which then went off with the hand to the rifle.)
    if sfx in HAND_LINE:
        Wh, Fh = np.array(LM["hand_" + sfx]), np.array(LM["tip_" + sfx])
        ab = Wh - Fh
        tt = np.clip(((P - Fh) @ ab) / max(ab @ ab, 1e-9), 0, 1)
        dseg = np.linalg.norm(P - (Fh + tt[:, None] * ab), axis=1)
        inward = side * ((Fh[0] + tt * ab[0]) - P[:, 0])      # (toward the body from the hand's line: the thigh, a holster)
        zone = (P[:, 2] < Wh[2] + 0.02) & (P[:, 2] > Fh[2] - 0.015) & (dseg < float(A.get("handzone", "0.075")) * H / 1.8) & (inward < 0.03 * H / 1.8)
        if not ADJ:
            adj = [[] for _ in range(len(P))]
            for e in lo.data.edges:
                a_, b_ = e.vertices
                adj[a_].append(b_); adj[b_].append(a_)
            ADJ.extend(adj)
        adj = ADJ
        startv = int(np.argmin(np.where(zone, np.linalg.norm(P - Fh, axis=1), 1e9)))
        mine = np.zeros(len(P), bool)
        if zone[startv]:
            mine[startv] = True
            stack = [startv]
            while stack:
                v_ = stack.pop()
                for n_ in adj[v_]:
                    if zone[n_] and not mine[n_]:
                        mine[n_] = True
                        stack.append(n_)
            hg = {g.index for g in lo.vertex_groups if g.name.startswith("hand_" + sfx)
                  or (g.name.startswith(FING) and g.name.endswith("_" + sfx))}
            stray = []
            for v in lo.data.vertices:
                if not mine[v.index] and P[v.index, 2] < Wh[2] + 0.02 and any(g.group in hg and g.weight > 0.0 for g in v.groups):
                    stray.append(v.index)
            # (and down by the hip, what the heat split between the arm and the body - a holster the hand hung
            # against - is the body's: shared, it stretched from the belt to the rifle's handguard)
            shared = [int(i) for i in np.where(~mine & (other > 0.05) & (P[:, 2] < Wh[2] + 0.06) & (side * P[:, 0] > -0.02))[0]]
            out = sorted(set(out) | set(stray) | set(shared))
            log("hand", sfx, "surface %d vertices; %d strays off it and %d shared with the body by the hip lose the arm" %
                (int(mine.sum()), len(stray), len(shared)))
    for g in lo.vertex_groups:
        if g.index in gi:
            g.remove(out)
    cleaned += len(out)
bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
bpy.ops.object.vertex_group_normalize_all(lock_active=False)
bpy.ops.object.mode_set(mode="OBJECT")
log("arm weights kept off", cleaned, "body vertices")
# any vertex left without a bone goes to the nearest joint of the trunk and legs
W = np.zeros(len(lo.data.vertices))
for v in lo.data.vertices:
    W[v.index] = sum(g.weight for g in v.groups)
loose = np.where(W < 0.5)[0]
if len(loose):
    names = [n for n in order if arm.data.bones[n].use_deform and not n.startswith(("upperarm", "lowerarm", "hand") + FING)]
    heads = np.array([list(REST1[n].translation) for n in names])
    for i in loose:
        p = np.array(lo.data.vertices[i].co)
        k = int(np.argmin(((heads - p) ** 2).sum(1)))
        lo.vertex_groups[names[k]].add([int(i)], 1.0, "REPLACE")
log("vertices with no weight fixed:", len(loose))

# ---------------------------------------------------------------------------------------------- 6b. the hands
# The outline loses an arm where its hand hangs by the thigh or a holster, so the wrist it gave sat a palm up the sleeve
# and the finger bones over the palm: the heat gave the whole hand to a fingertip bone, and it swung off the rifle when
# the game closed the fingers round the handguard. The weights already know the hand - the arm's lowest part, joined up
# with its sleeve - so the wrist and the fingers are laid on it now, turned and scaled together (each bone's twist
# kept), and the hand is weighted to them: the palm to the hand, the fingers to their joints, the cuff shared.
if A.get("hands", "1") == "1":
    P = verts_np(lo)
    nV = len(P)
    if not ADJ:
        adj = [[] for _ in range(nV)]
        for e in lo.data.edges:
            a_, b_ = e.vertices
            adj[a_].append(b_); adj[b_].append(a_)
        ADJ.extend(adj)
    gname = {g.index: g.name for g in lo.vertex_groups}
    dom = [""] * nV
    for v in lo.data.vertices:
        best = max(v.groups, key=lambda g: g.weight, default=None)
        dom[v.index] = gname[best.group] if best else ""
    hand_len = 0.098 * H * float(A["hand"])
    FINGER_BONES = [f + "_0%d_" % k for f in FING for k in (1, 2, 3)]
    HAND_PLAN = {}
    for side, sfx in ((1, "l"), (-1, "r")):
        armg = {"lowerarm_" + sfx, "hand_" + sfx} | {b + sfx for b in FINGER_BONES}
        isarm = np.array([d in armg for d in dom])
        cand = np.where(isarm & (side * P[:, 0] > 0.08 * H / 1.8))[0]
        if not len(cand):
            log("hand", sfx, "no arm vertices low down: left as fitted")
            continue
        tip = int(cand[np.argmin(P[cand, 2])])
        reachr = hand_len * 1.25
        mine = np.zeros(nV, bool); mine[tip] = True; stack = [tip]
        while stack:
            v_ = stack.pop()
            for n_ in ADJ[v_]:
                if not mine[n_] and isarm[n_] and np.linalg.norm(P[n_] - P[tip]) < reachr:
                    mine[n_] = True; stack.append(n_)
        Rg = P[mine]
        cen = Rg.mean(0)
        _, _, vt = np.linalg.svd(Rg - cen)
        a = vt[0] if (P[tip] - cen) @ vt[0] > 0 else -vt[0]
        if a[2] > -0.5:
            a = np.array([0.0, 0.0, -1.0])
        F = cen + a * ((Rg - cen) @ a).max()
        Wn = F - a * hand_len
        HAND_PLAN[sfx] = (Vector(Wn), Vector(F), Vector(a), mine)
        log("hand", sfx, "from the weights: fingertips at z %.3f, wrist" % F[2], tuple(round(v, 3) for v in Wn),
            "(fitted %.3f lower)" % (REST1["hand_" + sfx].translation.z - Wn[2]), "line", tuple(round(v, 2) for v in a))
    # move the hand and finger bones: turned from the old hand's line onto the new one about the wrist, and scaled
    select_only(arm)
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones
    A3 = AW.to_3x3(); A3i = AWi.to_3x3()
    for sfx, (Wn, F, a, mine) in HAND_PLAN.items():
        Wold = REST1["hand_" + sfx].translation
        m2, m3 = REST1["middle_02_" + sfx].translation, REST1["middle_03_" + sfx].translation
        tip_old = m3 + (m3 - m2) * 0.9
        q = (tip_old - Wold).normalized().rotation_difference(a)
        s = hand_len / max((tip_old - Wold).length, 1e-4)
        names = ["hand_" + sfx] + [b + sfx for b in FINGER_BONES if b + sfx in eb]
        new = {}
        for n in names:
            e = eb[n]
            hw, tw = AW @ e.head, AW @ e.tail
            zw = (A3 @ e.z_axis).normalized()
            new[n] = (Wn + q @ (hw - Wold) * s, Wn + q @ (tw - Wold) * s, q @ zw)
        for n in names:
            eb[n].use_connect = False
        for n, (hw, tw, zw) in new.items():
            eb[n].head = AWi @ hw
            eb[n].tail = AWi @ tw
            eb[n].align_roll((A3i @ zw).normalized())
        for n in ("ik_hand_" + sfx,) + (("ik_hand_gun",) if sfx == "r" else ()):
            if n in eb:
                d_ = AWi @ Wn - eb[n].head
                eb[n].head += d_; eb[n].tail += d_
        log("hand", sfx, "bones moved: turned %.0f degrees, scaled %.2f" % (math.degrees(q.angle), s))
    bpy.ops.object.mode_set(mode="OBJECT")
    REST1 = {b.name: (AW @ b.matrix_local) for b in arm.data.bones}
    json.dump({n: list(REST1[n].translation) for n in order}, open(OUT + "joints.json", "w"), indent=0)
    # weight the hands: each vertex to its two nearest of the palm and the finger joints, the cuff shared with the forearm
    # --fingercut 1: Meshy fuses a statue's fingers along their sides. Weighted to its two nearest bones, a vertex in
    # that skin was shared by two fingers, and when the game closed one and left the other straight (the trigger finger
    # along the frame) the skin stretched into a thin sheet - the "orange sliver" beside the fingers in every close
    # view. With it each such vertex follows its nearest finger alone, and the faces joining two fingers past their
    # first joint are cut (section 6), so the fingers come apart.
    FCHAIN = np.full(len(lo.data.vertices), -1, dtype=np.int32)   # (the finger a vertex follows; -1 the palm or none)
    FLEVEL = np.zeros(len(lo.data.vertices), dtype=np.int32)      # (its joint: 1 nearest the palm .. 3 the tip)
    for sfx, (Wn, F, a, mine) in HAND_PLAN.items():
        segs = [("hand_" + sfx, np.array(Wn), np.array(REST1["middle_01_" + sfx].translation))]
        for f in FING:
            j = [np.array(REST1["%s_0%d_%s" % (f, k, sfx)].translation) for k in (1, 2, 3) if "%s_0%d_%s" % (f, k, sfx) in REST1]
            if len(j) < 3:
                continue
            j.append(j[2] + (j[2] - j[1]) * 0.9)
            for k in range(3):
                segs.append(("%s_0%d_%s" % (f, k + 1, sfx), j[k], j[k + 1]))
        an, Wa = np.array(a), np.array(Wn)
        t = (P - Wa) @ an
        idx = np.where(mine & (t > -0.03))[0]
        upper = np.where(mine & (t <= -0.03))[0]
        D = np.empty((len(idx), len(segs)))
        for k, (_, s0, s1) in enumerate(segs):
            ab_ = s1 - s0
            tt_ = np.clip(((P[idx] - s0) @ ab_) / max(ab_ @ ab_, 1e-9), 0, 1)
            D[:, k] = np.linalg.norm(P[idx] - (s0 + tt_[:, None] * ab_), axis=1)
        Wt = 1.0 / (D + 0.004) ** 4
        top = np.argsort(-Wt, axis=1)[:, :2]
        for nm in [sg[0] for sg in segs] + ["lowerarm_" + sfx]:
            if nm not in lo.vertex_groups:
                lo.vertex_groups.new(name=nm)
        ilist = [int(i) for i in idx]
        for g in lo.vertex_groups:
            g.remove(ilist)
        # (above the cuff: what the old bones gave the hand and fingers goes to the forearm)
        hg = [g for g in lo.vertex_groups if g.name == "hand_" + sfx or (g.name.startswith(FING) and g.name.endswith("_" + sfx))]
        moved_up = 0
        for i in upper:
            v = lo.data.vertices[int(i)]
            w_ = sum(gg.weight for gg in v.groups if lo.vertex_groups[gg.group] in hg)
            if w_ > 0:
                for g in hg:
                    g.remove([int(i)])
                lo.vertex_groups["lowerarm_" + sfx].add([int(i)], w_, "ADD")
                moved_up += 1
        chain = [-1] + [FING.index(sg[0].split("_")[0]) for sg in segs[1:]]
        level = [0] + [int(sg[0].split("_")[1]) for sg in segs[1:]]
        # --cuffpalm D: a finger's share of a vertex fades to the palm over the first D metres past the wrist line, none
        # behind it. The thumb's first bone starts close to the wrist, and the nearest-bone rule gave it some 290 cuff
        # vertices a side; when the game closed the hand on a grip, the thumb dragged them out into fins under the
        # glove cuff (a review, 20 Dec). 0 = off.
        CUFFPALM = float(A.get("cuffpalm", "0"))
        cuffed = 0
        for r_, i in enumerate(ilist):
            k0, k1 = top[r_]
            w0, w1 = Wt[r_, k0], Wt[r_, k1]
            if A.get("fingercut") and chain[k0] >= 0 and chain[k1] >= 0 and chain[k0] != chain[k1]:
                w1 = 0.0   # (one finger's skin, not two)
            FCHAIN[i] = chain[k0]
            FLEVEL[i] = level[k0]
            sw = w0 + w1
            p0, p1, palm = w0 / sw, w1 / sw, 0.0
            if CUFFPALM > 0.0:
                fs = min(1.0, max(0.0, t[i] / CUFFPALM))
                fs = fs * fs * (3 - 2 * fs)
                if fs < 1.0 and (chain[k0] >= 0 or chain[k1] >= 0):
                    cuffed += 1
                    if chain[k0] >= 0:
                        palm += p0 * (1.0 - fs); p0 *= fs
                    if chain[k1] >= 0:
                        palm += p1 * (1.0 - fs); p1 *= fs
            blend = min(1.0, max(0.0, (t[i] + 0.03) / 0.04))
            blend = blend * blend * (3 - 2 * blend)
            lo.vertex_groups[segs[k0][0]].add([i], blend * p0, "ADD")
            lo.vertex_groups[segs[k1][0]].add([i], blend * p1, "ADD")
            if palm > 0.0:
                lo.vertex_groups["hand_" + sfx].add([i], blend * palm, "ADD")
            if blend < 1.0:
                lo.vertex_groups["lowerarm_" + sfx].add([i], 1.0 - blend, "ADD")
        if CUFFPALM > 0.0:
            log("hand", sfx, "%d vertices near the wrist line: their finger shares faded to the palm (--cuffpalm %.3f)" % (cuffed, CUFFPALM))
            # ...and behind the wrist JOINT (the hand bone's head, measured along the forearm): no finger weight at all,
            # and the hand's own share faded out over 2 to 5 cm up the forearm, both handed to the forearm. Some 340
            # vertices a side 3 to 12 cm up the forearm still followed the thumb's first bone (the wrist line above is
            # taken from the old weights, not the joint), and swung out when the grip turned the thumb.
            Hb = np.array(REST1["hand_" + sfx].translation); Eb = np.array(REST1["lowerarm_" + sfx].translation)
            fa = Hb - Eb; fl = float(np.linalg.norm(fa)); fa = fa / max(fl, 1e-6)
            tf = (P - Hb) @ fa
            radial = np.linalg.norm((P - Hb) - np.outer(tf, fa), axis=1)
            cand = np.where((tf < 0.0) & (tf > -0.7 * fl) & (radial < 0.12))[0]
            fg = [g for g in lo.vertex_groups if g.name.startswith(FING) and g.name.endswith("_" + sfx)]
            hgrp = lo.vertex_groups["hand_" + sfx]
            pulled = 0
            for i in cand:
                v = lo.data.vertices[int(i)]
                wf = sum(gg.weight for gg in v.groups if lo.vertex_groups[gg.group] in fg)
                wh = sum(gg.weight for gg in v.groups if lo.vertex_groups[gg.group] == hgrp)
                keep = min(1.0, max(0.0, (tf[i] + 0.05) / 0.03))
                keep = keep * keep * (3 - 2 * keep)
                give = wf + wh * (1.0 - keep)
                if give <= 1e-4:
                    continue
                if wf > 0.0:
                    for g in fg:
                        g.remove([int(i)])
                if wh > 0.0:
                    hgrp.remove([int(i)])
                    if wh * keep > 1e-4:
                        hgrp.add([int(i)], wh * keep, "REPLACE")
                lo.vertex_groups["lowerarm_" + sfx].add([int(i)], give, "ADD")
                pulled += 1
            log("hand", sfx, "%d vertices behind the wrist joint handed from the fingers (and the hand, 2-5 cm up) to the forearm" % pulled)
        log("hand", sfx, "%d vertices weighted to the palm and fingers; %d above the cuff handed to the forearm" % (len(ilist), moved_up))
    select_only(lo)
    bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
    bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    bpy.ops.object.mode_set(mode="OBJECT")
bpy.data.objects.remove(proxy)
bpy.data.objects.remove(warm)
# ---------------------------------------------------------------------------------------------- 6c0. arm reach
# --armreach R: a vertex the arms lead that lies further than R metres from the arm (shoulder to fingertips) - a long
# coat's front beside a hanging hand - goes back to the body's own bones below the shoulders, so it doesn't fly up
# with the hand. (Above the armpit the arm keeps what it has: collar and shoulder plates.)
if A.get("armreach"):
    reach = float(A["armreach"])
    co_r = verts_np(lo)
    names = {g.index: g.name for g in lo.vertex_groups}
    def segd(p, a, b):
        d = b - a; t = np.clip(((p - a) @ d) / max(float(d @ d), 1e-9), 0, 1); return np.linalg.norm(p - (a + t[:, None] * d), axis=1)
    def bpos(b, tail=False):
        bb = arm.data.bones[b]; return np.array(tuple(AW @ (bb.tail_local if tail else bb.head_local)))
    body = [b for b in ("pelvis", "spine_01", "spine_02", "thigh_l", "thigh_r", "calf_l", "calf_r") if b in arm.data.bones]
    bodyseg = {b: (bpos(b), bpos(b, True)) for b in body}
    moved = 0
    for side in ("l", "r"):
        ch = [bpos("upperarm_" + side), bpos("lowerarm_" + side), bpos("hand_" + side), bpos("middle_03_" + side, True)]
        armg = {i for i, n in names.items() if n.endswith("_" + side) and n.startswith(("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"))}
        dist = np.min(np.stack([segd(co_r, ch[i], ch[i + 1]) for i in range(3)]), axis=0)
        armpit = ch[0][2] - 0.12 * HEIGHT / 1.8
        for v in lo.data.vertices:
            if dist[v.index] <= reach or co_r[v.index][2] > armpit:
                continue
            aw = [(g.group, g.weight) for g in v.groups if g.group in armg and g.weight > 0]
            if not aw:
                continue
            rest = sum(g.weight for g in v.groups if g.group not in armg)
            for gi, _ in aw:
                lo.vertex_groups[gi].remove([v.index])
            if rest < 0.05:
                p = co_r[v.index:v.index + 1]
                near = min(body, key=lambda b: float(segd(p, *bodyseg[b])[0]))
                lo.vertex_groups[near].add([v.index], 1.0, "REPLACE")
            moved += 1
    bpy.context.view_layer.objects.active = lo
    bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
    bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    log("armreach", "%d vertices beyond %.2f m of the arms given back to the body" % (moved, reach))
# ---------------------------------------------------------------------------------------------- 6c. rigid parts
# --rigid "bone:x0,y0,z0,x1,y1,z1,r[,red]" (repeat with ";"): every vertex within r of the segment P0-P1 follows that one
# bone alone, rigidly - a sword or a tool held in the hand. Coordinates are fractions of the statue's height, x and y
# from its middle, z from its feet (as the body stands here). With ",red" only the reddish vertices between r/2 and r
# count (a red blade near a dark coat). Every vertex within r of P0 always counts (the grip).
if A.get("rigid"):
    img = None
    if os.path.exists(TEX["base"]):
        img = bpy.data.images.load(TEX["base"]); img.scale(1024, 1024)
        px = np.array(img.pixels[:], dtype=np.float32).reshape(1024, 1024, 4)
        uvl = lo.data.uv_layers.active.data
        vuv = np.zeros((len(lo.data.vertices), 2), dtype=np.float32)
        for poly in lo.data.polygons:
            for li in poly.loop_indices:
                vuv[lo.data.loops[li].vertex_index] = uvl[li].uv
        ix = np.clip((vuv[:, 0] % 1.0) * 1023, 0, 1023).astype(int); iy = np.clip((vuv[:, 1] % 1.0) * 1023, 0, 1023).astype(int)
        vcol = px[iy, ix, :3]
    co = verts_np(lo)
    rigid_all, rigid_grips = [], []
    for spec in A["rigid"].split(";"):
        bone, nums = spec.split(":")
        f = [x for x in nums.split(",")]
        red = len(f) > 7 and f[7] == "red"
        p0 = np.array([float(x) for x in f[0:3]]) * HEIGHT; p1 = np.array([float(x) for x in f[3:6]]) * HEIGHT; r = float(f[6]) * HEIGHT
        d = p1 - p0; L2 = float(d @ d)
        t = np.clip(((co - p0) @ d) / max(L2, 1e-9), 0, 1)
        dist = np.linalg.norm(co - (p0 + t[:, None] * d), axis=1)
        pick = dist < r * 0.5
        if red and img is not None:
            reddish = (vcol[:, 0] > 0.12) & (vcol[:, 0] > 1.8 * vcol[:, 1]) & (vcol[:, 0] > 1.8 * vcol[:, 2])
            pick |= (dist < r) & reddish
        else:
            pick |= dist < r
        pick |= np.linalg.norm(co - p0, axis=1) < r
        ids = [int(i) for i in np.nonzero(pick)[0]]
        for g in lo.vertex_groups:
            g.remove(ids)
        lo.vertex_groups[bone].add(ids, 1.0, "REPLACE")
        log("rigid", bone, "%d vertices follow it alone (segment %s -> %s, r %.3f m)" % (len(ids), np.round(p0, 3), np.round(p1, 3), r))
        rigid_all.extend(ids); rigid_grips.append(p0)
    # --rigidcut D: a part held in the hand is often fused to the body in the statue (a blade laid against a coat).
    # Faces that join the rigid part to vertices the arm doesn't lead (the coat) stretch into long streaks when the
    # hand moves, so they are cut; faces into the hand, the fingers and the forearm stay (they move with it). D: a
    # face within D metres of a grip is kept whatever leads it.
    if A.get("rigidcut") and rigid_all:
        import bmesh
        cut = float(A["rigidcut"])
        onpart = np.zeros(len(lo.data.vertices), dtype=bool); onpart[rigid_all] = True
        grips = np.array(rigid_grips)
        armlead = np.zeros(len(lo.data.vertices))
        armg = {g.index for g in lo.vertex_groups if g.name.endswith("_r") and (g.name.startswith(("hand", "lowerarm", "thumb", "index", "middle", "ring", "pinky")))}
        for v in lo.data.vertices:
            armlead[v.index] = sum(g.weight for g in v.groups if g.group in armg)
        bm = bmesh.new(); bm.from_mesh(lo.data)
        kill = []
        for f in bm.faces:
            vi = [v.index for v in f.verts]
            k = onpart[vi]
            if k.any() and not k.all() and np.min(armlead[np.array(vi)[~k]]) < 0.5:
                c = co[vi].mean(axis=0)
                if np.min(np.linalg.norm(grips - c, axis=1)) > cut:
                    kill.append(f)
        bmesh.ops.delete(bm, geom=kill, context="FACES_ONLY")
        bm.to_mesh(lo.data); bm.free(); lo.data.update()
        log("rigidcut", "%d faces joining the rigid part to the body cut (beyond %.2f m of a grip)" % (len(kill), cut))
if A.get("fingercut") and A.get("hands", "1") == "1":
    import bmesh
    bm = bmesh.new(); bm.from_mesh(lo.data)
    kill = []
    for f in bm.faces:
        vi = np.array([v.index for v in f.verts])
        ch = FCHAIN[vi]
        fing = ch[ch >= 0]
        if len(fing) and fing.min() != fing.max() and FLEVEL[vi].max() >= 2:
            kill.append(f)
    bmesh.ops.delete(bm, geom=kill, context="FACES_ONLY")
    bm.to_mesh(lo.data); bm.free(); lo.data.update()
    log("fingercut", "%d faces joining two fingers past their first joint cut" % len(kill))
lo.parent = arm; lo.matrix_parent_inverse = AWi
am = lo.modifiers.new("Armature", "ARMATURE"); am.object = arm
lo.name = NAME

# ---------------------------------------------------------------------------------------------- 7. export
bpy.data.objects.remove(hi)
lo.data.materials.clear()
mat = bpy.data.materials.new("M_" + NAME); lo.data.materials.append(mat)
select_only(arm, lo, active=arm)
bpy.ops.export_scene.fbx(filepath=OUT + NAME + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"},
                         add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True,
                         global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
import shutil
for k, suf in (("base", "_BaseColor"), ("metallic", "_Metallic"), ("roughness", "_Roughness")):
    if os.path.exists(TEX[k]):
        shutil.copyfile(TEX[k], OUT + NAME + suf + ".png")
log("exported", OUT + NAME + ".fbx")

# ---------------------------------------------------------------------------------------------- 8. check pictures
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = 900; scene.render.resolution_y = 1100
sh = scene.display.shading
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
cam.data.type = "ORTHO"; cam.data.ortho_scale = HEIGHT * 1.18
def shoot(fname, view):
    dv = Vector(view)
    cam.location = Vector((0, 0, HEIGHT / 2)) + dv * 6
    cam.rotation_euler = (-dv).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = OUT + fname
    bpy.ops.render.render(write_still=True)
# joints over the see-through body
dots = []
for n in order:
    if n.startswith("ik_") or any(n.startswith(f) and not n.endswith(("01_l", "01_r")) for f in ("index", "middle", "ring", "pinky", "thumb")):
        continue
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.018 if "twist" not in n else 0.01, location=REST1[n].translation)
    o = bpy.context.active_object; o.color = (1, 0.1, 0.05, 1) if "twist" not in n else (0.1, 0.5, 1, 1); dots.append(o)
sh.color_type = "OBJECT"; sh.show_xray = True; sh.xray_alpha = 0.35
lo.color = (0.8, 0.8, 0.8, 1)
shoot("check_joints_front.png", (0, -1, 0)); shoot("check_joints_side.png", (1, 0, 0))
for o in dots:
    bpy.data.objects.remove(o)
# which bone each vertex mostly follows, a colour a bone
import random
random.seed(3)
cols = {g.index: (random.random(), random.random(), random.random(), 1) for g in lo.vertex_groups}
dom = {}
vc = lo.data.color_attributes.new("dom", "FLOAT_COLOR", "POINT")
for v in lo.data.vertices:
    if v.groups:
        g = max(v.groups, key=lambda x: x.weight)
        vc.data[v.index].color = cols[g.group]; dom[g.group] = dom.get(g.group, 0) + 1
log("vertices led by each bone:", sorted(((lo.vertex_groups[k].name, n) for k, n in dom.items()), key=lambda x: -x[1])[:40])
sh.show_xray = False; sh.color_type = "VERTEX"; sh.light = "FLAT"
shoot("check_weights_front.png", (0, -1, 0)); shoot("check_weights_side.png", (1, 0, 0))
# the rifle idle's first frame, posed as Unreal poses it: the clip's local rotations, this body's own bone offsets
if idle:
    ref = None
    bpy.ops.import_scene.fbx(filepath=RIG, automatic_bone_orientation=False, ignore_leaf_bones=False)
    ref = [o for o in bpy.data.objects if o.type == "ARMATURE" and o != arm][0]
    scene.frame_set(1); bpy.context.view_layer.update()
    RW = ref.matrix_world
    Mo = {b.name: RW @ ref.pose.bones[b.name].matrix for b in ref.data.bones}
    POSED = {}
    sc_pel = REST1["pelvis"].translation.z / max(REST0["pelvis"].translation.z, 1e-5)
    for n in order:
        p = parent_of(n)
        if p is None:
            M = Mo[n].copy()
            if n == "pelvis":
                M.translation = Mo[n].translation * sc_pel      # (the hips' height, scaled to these legs)
            POSED[n] = M
            continue
        # Unreal: the clip's local rotation, this body's own local offset (bones keep their lengths)
        L = (Mo[p].inverted() @ Mo[n]).to_quaternion().to_matrix().to_4x4()
        L.translation = (REST1[p].inverted() @ REST1[n]).translation
        POSED[n] = POSED[p] @ L
    for n in order:
        arm.pose.bones[n].matrix = AWi @ POSED[n]
        bpy.context.view_layer.update()
    bpy.data.objects.remove(ref)
    if os.path.exists(TEX["base"]):
        pm = bpy.data.materials.new("prev"); pm.use_nodes = True
        tn = pm.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(TEX["base"])
        pm.node_tree.links.new(tn.outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
        lo.data.materials.clear(); lo.data.materials.append(pm)
    sh.show_xray = False; sh.color_type = "TEXTURE"; sh.light = "STUDIO"
    shoot("check_pose_front.png", (0, -1, 0)); shoot("check_pose_side.png", (1, 0, 0)); shoot("check_pose_q.png", (0.7, -0.7, 0.15))
log("done")
REPORT.close()
