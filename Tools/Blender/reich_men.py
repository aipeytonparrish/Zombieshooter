# Round 4 (the owner: "the normal German soldiers... they have skin... the half face... the bionic arm"): the Reich's men,
# tiers 1-3, made from the owner's US Meshy soldiers as rigged by rig_meshy.py (same skeleton, same mesh, new paint):
#   grenadier  (tier 1, from SK_ZS_US_T1): the olive drab turned field grey, the helmet slate grey with its star painted
#              out, the leather black, the machine forearm's cyan lights burning red;
#   converted  (tier 2, from SK_ZS_US_T2): the same, the skin gone pale, and the left half of his face steel plate with a
#              red eye burning in it (painted into the colour, metal and roughness maps);
#   ironguard  (tier 3, from SK_ZS_US_T3): the plate a dark iron grey, the lights red.
# No insignia of any kind is added (no Nazi-era symbol anywhere in the game); the US star and letters are taken out.
# Writes Saved/Blender/Meshy/<name>/: the body (the source FBX as it is), the new colour (and metal and roughness) maps, the
# rest copied, and check pictures. Tools/Import/import_reich_men.py brings them in.
#   blender -b --factory-startup --python Tools/Blender/reich_men.py -- --src SK_ZS_US_T1 --name SK_ZS_DE_T1 --kind grenadier
import bpy, sys, os, math, time, shutil
import numpy as np
from mathutils import Vector

T0 = time.time()
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"src": "SK_ZS_US_T1", "name": "SK_ZS_DE_T1", "kind": "grenadier", "eye": "0.033,0.03,0.037", "render": "1"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
SRC = ROOT + "/Saved/Blender/Meshy/" + A["src"] + "/"
OUT = ROOT + "/Saved/Blender/Meshy/" + A["name"] + "/"
KIND = A["kind"]
os.makedirs(OUT, exist_ok=True)
REPORT = open(OUT + "reich_report.txt", "w")


def log(*a):
    s = " ".join(str(x) for x in a)
    print("REICH %6.1fs %s" % (time.time() - T0, s), flush=True)
    REPORT.write(s + "\n"); REPORT.flush()


def load(path):
    img = bpy.data.images.load(path)
    w, h = img.size
    a = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    bpy.data.images.remove(img)
    return a.reshape(h, w, 4)        # (Blender's order: row 0 at the bottom, as UV v goes)


def save(a, path):
    h, w = a.shape[:2]
    img = bpy.data.images.new("out", w, h, alpha=True)
    img.pixels.foreach_set(np.ascontiguousarray(a, dtype=np.float32).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


# ---------------------------------------------------------------------------------------------- the body
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
bpy.ops.import_scene.fbx(filepath=SRC + A["src"] + ".fbx", automatic_bone_orientation=False, ignore_leaf_bones=False)
body = [o for o in scene.objects if o.type == "MESH"][0]
me = body.data
MW = np.array(body.matrix_world)
nv = len(me.vertices)
co = np.empty(nv * 3); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
co = co @ MW[:3, :3].T + MW[:3, 3]
# (Its units: the FBX comes in at metres or at centimetres; everything below is in metres.)
height = co[:, 2].max() - co[:, 2].min()
U = 1.0 if height < 5 else 0.01
co = co * U
log("body", body.name, nv, "verts, height %.2f m" % (height * U))


def weights(names):
    idx = {body.vertex_groups[n].index for n in names if n in body.vertex_groups}
    w = np.zeros(nv)
    for v in me.vertices:
        for g in v.groups:
            if g.group in idx:
                w[v.index] += g.weight
    return w


head_w = weights(["head"])
nloops = len(me.loops)
uv = np.empty(nloops * 2); me.uv_layers.active.data.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
lv = np.empty(nloops, dtype=np.int64); me.loops.foreach_get("vertex_index", lv)
# triangles (fan per polygon): their vertices, their loops' UVs
tris_v, tris_l = [], []
for p in me.polygons:
    ls = list(p.loop_indices)
    for k in range(1, len(ls) - 1):
        tris_l.append((ls[0], ls[k], ls[k + 1]))
tris_l = np.array(tris_l, dtype=np.int64)
tris_v = lv[tris_l]
tri_c = co[tris_v].mean(axis=1)
nrm = np.cross(co[tris_v[:, 1]] - co[tris_v[:, 0]], co[tris_v[:, 2]] - co[tris_v[:, 0]])
area3 = np.linalg.norm(nrm, axis=1) * 0.5
nrm = nrm / np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-12)
tri_head = head_w[tris_v].min(axis=1)
log("triangles", len(tris_l))


def raster(mask_tris, W, H, value=1.0, into=None, pad=1.5):
    """Fills the UV triangles picked by mask_tris into a W x H mask (Blender row order)."""
    m = into if into is not None else np.zeros((H, W), dtype=np.float32)
    for t in np.nonzero(mask_tris)[0]:
        p = uv[tris_l[t]] * [W, H]
        x0, y0 = np.floor(p.min(0) - pad).astype(int)
        x1, y1 = np.ceil(p.max(0) + pad).astype(int)
        x0, y0 = max(x0, 0), max(y0, 0)
        x1, y1 = min(x1, W - 1), min(y1, H - 1)
        if x1 < x0 or y1 < y0:
            continue
        ys, xs = np.mgrid[y0:y1 + 1, x0:x1 + 1]
        P = np.stack([xs + 0.5, ys + 0.5], -1)
        a, b, c = p
        v0, v1 = b - a, c - a
        d = v0[0] * v1[1] - v1[0] * v0[1]
        if abs(d) < 1e-9:
            continue
        q = P - a
        l1 = (q[..., 0] * v1[1] - v1[0] * q[..., 1]) / d
        l2 = (v0[0] * q[..., 1] - q[..., 0] * v0[1]) / d
        e = pad / max(np.linalg.norm(v0), np.linalg.norm(v1), 1e-6)
        inside = (l1 >= -e) & (l2 >= -e) & (l1 + l2 <= 1 + e)
        m[y0:y1 + 1, x0:x1 + 1][inside] = value
    return m


# ---------------------------------------------------------------------------------------------- the head: helmet, face, eye
head_tris = tri_head > 0.5
hz = co[head_w > 0.5][:, 2]
ztop = hz.max()
face_front = head_tris & (nrm[:, 1] < -0.25)
# the nose: the most forward point of the head below the brim, near the middle
below = head_tris & (tri_c[:, 2] < ztop - 0.10) & (tri_c[:, 2] > ztop - 0.24) & (np.abs(tri_c[:, 0]) < 0.02)
nose = tri_c[below][np.argmin(tri_c[below][:, 1])] if below.any() else np.array([0, -0.1, ztop - 0.15])
log("head top z %.3f, nose %s" % (ztop, np.round(nose, 3)))
# the brim: the lowest point of the helmet straight above the nose is where the face starts (searched: the first head
# triangle above the nose, at the middle, that faces forward and is well in front of the brow)
brim = ztop - 0.10
helmet_tris = (head_w[tris_v].max(axis=1) > 0.3) & (tri_c[:, 2] > brim - 0.01)
ex, ey, ez = [float(x) for x in A["eye"].split(",")]
eye = nose + np.array([ex, ey, ez])        # (the left eye: the model's left is +X, it faces -Y)

# ---------------------------------------------------------------------------------------------- the colour
base = load(SRC + A["src"] + "_BaseColor.png")
H, W = base.shape[:2]
rgb = base[..., :3].copy()
mx = rgb.max(-1); mn = rgb.min(-1)
val = mx
sat = (mx - mn) / np.maximum(mx, 1e-6)
r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
d = np.maximum(mx - mn, 1e-6)
hue = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60.0
lum = 0.3 * r + 0.59 * g + 0.11 * b


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


skin = (smooth(sat, 0.12, 0.2) * (1 - smooth(sat, 0.68, 0.8)) * smooth(val, 0.36, 0.46)
        * ((hue < 32) | (hue > 345)).astype(np.float32) * (r > g).astype(np.float32) * (g > b * 0.95).astype(np.float32))
cyan = smooth(sat, 0.3, 0.45) * smooth(val, 0.25, 0.4) * ((hue > 160) & (hue < 225)).astype(np.float32)
leather = smooth(sat, 0.28, 0.4) * (1 - smooth(val, 0.38, 0.48)) * ((hue > 8) & (hue < 42)).astype(np.float32) * (1 - skin)
# everything else coloured or greyish (the cloth, the helmet, the webbing, the plate): field grey
cloth = np.clip(1 - skin - cyan - leather, 0, 1) * (1 - smooth(val, 0.85, 0.95) * (1 - smooth(sat, 0.05, 0.12)))
if KIND == "ironguard":
    target = np.array([0.30, 0.32, 0.33])      # iron grey
    lift = 1.0
elif KIND == "converted":
    target = np.array([0.345, 0.375, 0.355])    # field grey, green-grey (a touch paler than tier 1)
    lift = 1.12
else:
    target = np.array([0.355, 0.39, 0.365])     # feldgrau: a green-grey (greener read as US olive in warm light, bluer as black)
    lift = 1.15
tl = 0.3 * target[0] + 0.59 * target[1] + 0.11 * target[2]
grey = (lum * lift)[..., None] * (target / tl)[None, None, :]
grey = grey * 0.85 + rgb.mean(-1, keepdims=True) * 0.15      # (a little of its own grain)
out = rgb * (1 - cloth[..., None]) + grey * cloth[..., None]
# leather: black, as their boots and belts were
out = out * (1 - leather[..., None]) + (rgb * 0.45 + lum[..., None] * 0.15) * leather[..., None]
# the machine lights: red where they were cyan
red = np.stack([np.clip(val * 1.15, 0, 1), val * 0.1, val * 0.06], -1)
out = out * (1 - cyan[..., None]) + red * cyan[..., None]
if KIND == "converted":
    # the skin gone pale and cold
    sl = (0.3 * out[..., 0] + 0.59 * out[..., 1] + 0.11 * out[..., 2])[..., None]
    pale = out * 0.55 + sl * np.array([0.98, 0.97, 1.0]) * 0.45
    out = out * (1 - skin[..., None]) + pale * skin[..., None]
log("colour: skin %.1f%% cyan %.2f%% leather %.1f%% cloth %.1f%%" % (skin.mean() * 100, cyan.mean() * 100, leather.mean() * 100, cloth.mean() * 100))

def box(a, r):
    c = np.cumsum(np.cumsum(np.pad(a.astype(np.float64), ((r + 1, r), (r + 1, r)), mode="edge"), 0), 1)
    return ((c[2 * r + 1:, 2 * r + 1:] - c[:-2 * r - 1, 2 * r + 1:] - c[2 * r + 1:, :-2 * r - 1] + c[:-2 * r - 1, :-2 * r - 1]) / float((2 * r + 1) ** 2)).astype(np.float32)


def lumof(a):
    return 0.3 * a[..., 0] + 0.59 * a[..., 1] + 0.11 * a[..., 2]


def sample(m2d):
    """A texture mask's value at each triangle's UV middle."""
    c = uv[tris_l].mean(axis=1)
    x = np.clip((c[:, 0] * W).astype(int), 0, W - 1)
    y = np.clip((c[:, 1] * H).astype(int), 0, H - 1)
    return m2d[y, x]


def weights_any(prefixes):
    idx = {gr.index for gr in body.vertex_groups if gr.name.startswith(prefixes)}
    w = np.zeros(nv)
    for v in me.vertices:
        for gg in v.groups:
            if gg.group in idx:
                w[v.index] += gg.weight
    return w


def paint_light(region_tris, label, R=160, k=1.3, floor=0.3):
    """US markings (stars, letters: light paint) on a part of him painted out: a texel well over the brightness round it
    takes the colour round it, keeping its own wear (its light and dark relative to the marking's own)."""
    global out
    m = raster(region_tris, W, H) > 0.5
    if not m.any():
        return
    ol = lumof(out)
    mxo = out.max(-1); mno = out.min(-1)
    so = (mxo - mno) / np.maximum(mxo, 1e-6)
    light = np.zeros_like(m)
    for it in range(3):
        keep = m & ~light
        ws = box(keep, R)
        ml = box(ol * keep, R) / np.maximum(ws, 1e-4)
        light = m & (ol > np.maximum(ml * k, floor)) & (so < 0.3)
    light = (box(light, 3) > 0.04) & m
    keep = m & ~light
    ws = box(keep, R)
    ok = light & (ws > 0.01)
    mc = np.stack([box(out[..., c] * keep, R) for c in range(3)], -1) / np.maximum(ws, 1e-4)[..., None]
    ll = box(ol * light, R) / np.maximum(box(light, R), 1e-4)
    ratio = np.clip(ol / np.maximum(ll, 1e-4), 0.8, 1.2)
    out[ok] = (mc * ratio[..., None])[ok]
    log("%s: %d texels, %d light ones (US markings) painted out" % (label, int(m.sum()), int(ok.sum())))


# US markings found in the ORIGINAL colour (white paint on the olive or black: a star, letters), grown a few texels to
# take their soft edges and any embossed rim, then filled in the colour map with the colour round them and in the
# normal map with the flat surface round them (some of the stars were modelled in relief: the normal map carried them).
MARKS = np.zeros((H, W), dtype=bool)


def find_marks(region_tris, label, R=60, k=1.25, floor=0.36):
    global MARKS
    m = raster(region_tris, W, H) > 0.5
    if not m.any():
        return
    mk = np.zeros_like(m)
    for it in range(2):
        keep = m & ~mk
        ws = box(keep, R)
        ml = box(lum * keep, R) / np.maximum(ws, 1e-4)
        mk = m & (lum > np.maximum(ml * k, floor)) & (sat < 0.3)
    mk = (box(mk, 5) > 0.02) & m
    keep = m & ~mk
    ws = box(keep, R)
    ok = mk & (ws > 0.01)
    mc = np.stack([box(out[..., c] * keep, R) for c in range(3)], -1) / np.maximum(ws, 1e-4)[..., None]
    grain = box(np.random.RandomState(11).rand(H, W).astype(np.float32), 2)
    out[ok] = (mc * (0.93 + 0.14 * grain)[..., None])[ok]
    MARKS |= ok
    log("%s: %d texels of US marking found in the original colour, filled (colour and normal)" % (label, int(ok.sum())))


find_marks(helmet_tris, "helmet marks", k=1.4, floor=0.18)
find_marks((weights_any(("upperarm", "clavicle"))[tris_v].mean(axis=1) > 0.5), "shoulder and sleeve marks", k=1.3, floor=0.4)
if KIND == "ironguard":
    find_marks((tri_head < 0.1) & (tri_c[:, 2] > ztop * 0.6) & (tri_c[:, 2] < ztop * 0.84) & (np.abs(tri_c[:, 0]) < 0.24), "chest and back marks", R=120)

# US markings: the helmet's star (all), the stars on the shoulders and sleeves (tier 2, 3), the big one on the chest (3)
paint_light(helmet_tris, "helmet", R=120, k=1.25, floor=0.3)
paint_light(helmet_tris, "helmet again", R=60, k=1.15, floor=0.24)      # (what was left of them)
if True:   # (tier 1 has a division patch on his sleeve)
    arm_w = weights_any(("upperarm", "clavicle"))
    paint_light((arm_w[tris_v].mean(axis=1) > 0.5), "shoulders and sleeves", R=140, k=1.35, floor=0.32)
if KIND == "ironguard":
    torso_tris = (tri_head < 0.1) & (tri_c[:, 2] > ztop * 0.6) & (tri_c[:, 2] < ztop * 0.84) & (np.abs(tri_c[:, 0]) < 0.24) & (np.abs(nrm[:, 1]) > 0.3)
    paint_light(torso_tris, "chest and back", R=260, k=1.3, floor=0.3)
    paint_light(torso_tris, "chest and back again", R=90, k=1.2, floor=0.1)
    paint_light(helmet_tris, "helmet a third time", R=60, k=1.15, floor=0.1)

# The bionic arm burns red: the machine forearm (the side with no skin on the forearm) gets its panel lines lit (texels
# well darker than the metal round them), red, so the material's red glow picks them out. (Tier 1 and 2; the Iron
# Guard's arms already carry red tubes.)
if KIND in ("grenadier", "converted") and A.get("armglow", "1") == "1":
    sk_t = sample(skin)
    side = {}
    for s in ("l", "r"):
        w = weights_any(("lowerarm_" + s, "hand_" + s))
        t = w[tris_v].mean(axis=1) > 0.5
        side[s] = (t, float(sk_t[t].mean()) if t.any() else 1.0)
    s = min(side, key=lambda k: side[k][1])
    arm_t = side[s][0]
    am = raster(arm_t, W, H) > 0.5
    ol = lumof(out)
    loc = box(ol * am, 5) / np.maximum(box(am, 5), 1e-4)
    mxo = rgb.max(-1); mno = rgb.min(-1)
    metal = (mxo - mno) / np.maximum(mxo, 1e-6) < 0.25
    lines = am & metal & (ol < loc * 0.72) & (loc > 0.05)
    out[lines] = np.array([0.9, 0.06, 0.03]) * (0.75 + 0.25 * np.random.RandomState(5).rand(int(lines.sum()), 1))
    log("bionic arm (%s, skin %.0f%% vs %.0f%%): %d of %d texels lit red" % (s, side[s][1] * 100, side["l" if s == "r" else "r"][1] * 100, int(lines.sum()), int(am.sum())))

met = None; rgh = None
if KIND == "converted":
    # Half his face steel, from the middle of it to the left ear; the seam dark; the left eye a red light. His left eye
    # (measured off check_head.png, x and height under the top of his head) is where the steel's eye goes: on the front
    # of his face there.
    head_any = head_w[tris_v].max(axis=1) > 0.3
    exz = [float(x) for x in A.get("eyexz", "0.037,-0.16").split(",")]
    near = head_any & (np.abs(tri_c[:, 0] - exz[0]) < 0.007) & (np.abs(tri_c[:, 2] - (ztop + exz[1])) < 0.007) & (nrm[:, 1] < 0)
    eye = tri_c[near][np.argmin(tri_c[near][:, 1])] if near.any() else np.array([exz[0], nose[1] + 0.03, ztop + exz[1]])
    eye_d = np.linalg.norm(tri_c - eye, axis=1)
    # Every texel of the face as a point on him (its own 3D place, through the triangle it lies in), so the plate's
    # edge and the eye are clean shapes on the face whatever the triangles are.
    face_tris = (head_any | (weights(["neck_01"])[tris_v].max(axis=1) > 0.3)) & (tri_c[:, 0] > -0.01) & (tri_c[:, 0] < 0.09) \
        & (tri_c[:, 2] > eye[2] - 0.13) & (tri_c[:, 2] < eye[2] + 0.05) & (tri_c[:, 1] < eye[1] + 0.09)
    P = np.full((H, W, 3), np.nan, dtype=np.float32)
    NY = np.zeros((H, W), dtype=np.float32)
    for t in np.nonzero(face_tris)[0]:
        p = uv[tris_l[t]] * [W, H]
        x0, y0 = np.floor(p.min(0) - 1).astype(int)
        x1, y1 = np.ceil(p.max(0) + 1).astype(int)
        x0, y0 = max(x0, 0), max(y0, 0)
        x1, y1 = min(x1, W - 1), min(y1, H - 1)
        if x1 < x0 or y1 < y0:
            continue
        ys, xs = np.mgrid[y0:y1 + 1, x0:x1 + 1]
        a, b_, c = p
        v0, v1 = b_ - a, c - a
        dd = v0[0] * v1[1] - v1[0] * v0[1]
        if abs(dd) < 1e-9:
            continue
        qx = xs + 0.5 - a[0]; qy = ys + 0.5 - a[1]
        l1 = (qx * v1[1] - v1[0] * qy) / dd
        l2 = (v0[0] * qy - qx * v0[1]) / dd
        e = 1.0 / max(np.linalg.norm(v0), np.linalg.norm(v1), 1e-6)
        inside = (l1 >= -e) & (l2 >= -e) & (l1 + l2 <= 1 + e)
        V = co[tris_v[t]]
        pos = V[0][None, None, :] + l1[..., None] * (V[1] - V[0])[None, None, :] + l2[..., None] * (V[2] - V[0])[None, None, :]
        win = P[y0:y1 + 1, x0:x1 + 1]
        win[inside] = pos[inside]
        NY[y0:y1 + 1, x0:x1 + 1][inside] = nrm[t, 1]
    has = ~np.isnan(P[..., 0])
    Px, Py, Pz = P[..., 0], P[..., 1], P[..., 2]
    with np.errstate(invalid="ignore"):
        pm = has & (Px > 0.006) & (Px < 0.08) & (Pz < eye[2] + 0.032) & (Pz > eye[2] - 0.11) & (Py < eye[1] + 0.075) & (NY < 0.5)
        dist = np.where(has, np.sqrt((Px - eye[0]) ** 2 + (Py - eye[1]) ** 2 + (Pz - eye[2]) ** 2), 9.0)
    em = pm & (dist < 0.0135)
    cm = pm & (dist < 0.0075)
    glow = np.clip(1 - (dist - 0.0135) / 0.012, 0, 1) * pm * ~em
    plate_tris = face_tris & (tri_c[:, 0] > 0.006) & (tri_c[:, 2] < eye[2] + 0.032) & (tri_c[:, 2] > eye[2] - 0.11)
    # its edge: a dark seam where steel meets skin
    edge = (box(pm, 3) > 0.02) & ~pm & has
    ol = lumof(rgb)
    steel = np.array([0.40, 0.41, 0.44])
    noise = np.random.RandomState(7).rand(H, W).astype(np.float32)
    p70 = max(np.percentile(ol[pm], 70), 1e-3) if pm.any() else 1.0
    shade = 0.72 + 0.5 * np.clip(ol / p70, 0, 1.3)
    plate = steel[None, None, :] * (shade * (0.93 + 0.14 * noise))[..., None]
    out[pm] = plate[pm]
    out[edge] = np.array([0.04, 0.04, 0.045])
    out[:] = out * (1 - glow[..., None] * 0.7) + np.array([0.6, 0.04, 0.02]) * (glow[..., None] * 0.7)
    out[em] = np.array([0.42, 0.02, 0.012])
    out[cm] = np.array([1.0, 0.1, 0.05])
    log("converted: (nose %s) eye %s; plate %d texels, seam %d, eye %d (core %d)" % (np.round(nose, 3), np.round(eye, 3), int(pm.sum()), int(edge.sum()), int(em.sum()), int(cm.sum())))
    # the metal and roughness maps: the plate is polished steel
    for k, valm, valr in (("Metallic", 0.9, None), ("Roughness", None, 0.32)):
        p = SRC + A["src"] + "_" + k + ".png"
        if not os.path.exists(p):
            continue
        m = load(p)
        mh, mw = m.shape[:2]
        pm2 = (pm | em)[:: max(H // mh, 1), :: max(W // mw, 1)][:mh, :mw]
        v = valm if valm is not None else valr
        m[pm2 > 0.5, :3] = v
        if k == "Metallic":
            met = m
        else:
            rgh = m

# the letters stamped on the belt pouches (and any other dark stamp on the webbing at the belt): painted out with the canvas's
# own colour round them (a dark texel well under its neighbourhood, on the front of the belt line)
belt_z = float(A.get("belt", "0"))
if belt_z <= 0:
    belt_z = ztop * 0.63
stamp_tris = (tri_c[:, 2] > belt_z - 0.12) & (tri_c[:, 2] < belt_z + 0.10) & (nrm[:, 1] < -0.35) & (tri_head < 0.1)
sm_ = raster(stamp_tris, W, H) > 0.5
if sm_.any():
    olum = 0.3 * out[..., 0] + 0.59 * out[..., 1] + 0.11 * out[..., 2]
    R = 14
    wsum = box(sm_.astype(np.float32), R)
    mean_l = box(olum * sm_, R) / np.maximum(wsum, 1e-4)
    mean_c = np.stack([box(out[..., k] * sm_, R) for k in range(3)], -1) / np.maximum(wsum, 1e-4)[..., None]
    dark = sm_ & (olum < mean_l * 0.72) & (wsum > 0.5)
    # (grown a texel so the letters' soft edges go too)
    grow = box(dark.astype(np.float32), 2) > 0.05
    dark = grow & sm_
    out[dark] = mean_c[dark] * (0.95 + 0.1 * np.random.RandomState(3).rand(int(dark.sum()), 1))
    log("belt stamps: %d texels of %d painted out (belt at z %.2f)" % (int(dark.sum()), int(sm_.sum()), belt_z))

base[..., :3] = np.clip(out, 0, 1)
save(base, OUT + A["name"] + "_BaseColor.png")
for k in ("Normal", "AO", "Metallic", "Roughness"):
    p = SRC + A["src"] + "_" + k + ".png"
    if k == "Normal" and os.path.exists(p) and MARKS.any():
        nmap = load(p)
        nh, nw = nmap.shape[:2]
        mk = MARKS[:: max(H // nh, 1), :: max(W // nw, 1)][:nh, :nw]
        keep = ~mk
        ws = box(keep, 24)
        flat = np.stack([box(nmap[..., c] * keep, 24) for c in range(3)], -1) / np.maximum(ws, 1e-4)[..., None]
        v = flat * 2 - 1
        v = v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-4)
        nmap[mk, :3] = (v * 0.5 + 0.5)[mk]
        save(nmap, OUT + A["name"] + "_Normal.png")
        log("normal map: %d texels of marking relief flattened" % int(mk.sum()))
    elif k == "Metallic" and met is not None:
        save(met, OUT + A["name"] + "_Metallic.png")
    elif k == "Roughness" and rgh is not None:
        save(rgh, OUT + A["name"] + "_Roughness.png")
    elif os.path.exists(p):
        shutil.copyfile(p, OUT + A["name"] + "_" + k + ".png")
shutil.copyfile(SRC + A["src"] + ".fbx", OUT + A["name"] + ".fbx")
log("written", OUT)

# ---------------------------------------------------------------------------------------------- check pictures
if A["render"] == "1":
    scene.render.engine = "BLENDER_WORKBENCH"
    sh = scene.display.shading
    pmat = bpy.data.materials.new("prev"); pmat.use_nodes = True
    tn = pmat.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(OUT + A["name"] + "_BaseColor.png")
    pmat.node_tree.links.new(tn.outputs["Color"], pmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    me.materials.clear(); me.materials.append(pmat)
    sh.color_type = "TEXTURE"; sh.light = "STUDIO"
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam); scene.camera = cam
    cam.data.type = "ORTHO"
    # (the camera works in the scene's own units)
    S = 1.0 / U if U != 1.0 else 1.0
    zmid = (co[:, 2].min() + co[:, 2].max()) / 2

    def shoot(fname, view, centre, scale, rx, ry):
        scene.render.resolution_x = rx; scene.render.resolution_y = ry
        cam.data.ortho_scale = scale * S
        dv = Vector(view)
        cam.location = (Vector(centre) + dv * 3) * S
        cam.rotation_euler = (-dv).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = OUT + fname
        bpy.ops.render.render(write_still=True)
    shoot("check_front.png", (0, -1, 0), (0, 0, zmid), height * U * 1.12, 700, 900)
    shoot("check_q.png", (0.6, -0.8, 0.1), (0, 0, zmid), height * U * 1.12, 700, 900)
    hc = (0, float(nose[1]) + 0.08, float(ztop) - 0.12)
    shoot("check_head.png", (0, -1, 0), hc, 0.36, 600, 600)
    shoot("check_head_q.png", (0.55, -0.83, 0.05), hc, 0.36, 600, 600)
    shoot("check_head_back.png", (0.35, 0.88, 0.3), hc, 0.4, 600, 600)
    shoot("check_head_top.png", (-0.5, -0.3, 0.8), hc, 0.4, 600, 600)
log("done")
REPORT.close()
