# Paints gloves onto a rigged Meshy body's colour texture: every face skinned to the hand and finger bones is turned
# to dark leather, keeping the texture's own light and shade (the folds, the knuckles). The hero's bare hands read
# near-white in every close-up of a gun - a review asked for gloves or darker skin.
# Writes Saved/Blender/Meshy/<name>/<name>_BaseColor_Clean.png (always from the original colour), which
# Tools/Import/import_clean_textures.py puts in place of the texture.
# Run: blender -b --factory-startup --python Tools/Blender/paint_gloves.py -- --name SK_ZS_Hero
#      [--colour 0.085,0.08,0.07] [--cut 0.5]
import bpy, sys, os
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"name": "SK_ZS_Hero", "colour": "0.085,0.08,0.07", "cut": "0.5"}   # (the colour as stored: sRGB. Near-black leather: 0.2,0.16,0.12 brown read as dark skin)
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
NAME = A["name"]
GLOVE = np.array([float(v) for v in A["colour"].split(",")], dtype=np.float32)
CUT = float(A["cut"])
DIR = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
SRC = DIR + NAME + "_BaseColor.png"   # (always from the original: the hero has no other clean marks)
OUT = DIR + NAME + "_BaseColor_Clean.png"
HAND = ("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")


def log(*a):
    print("GLOVES", *a, flush=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=DIR + NAME + ".fbx")
mesh = [o for o in bpy.data.objects if o.type == "MESH"][0]
me = mesh.data
hand_groups = {g.index for g in mesh.vertex_groups if g.name.lower().startswith(HAND)}
log("hand groups", sorted(g.name for g in mesh.vertex_groups if g.index in hand_groups))
hw = np.zeros(len(me.vertices), dtype=np.float32)
tot = np.zeros(len(me.vertices), dtype=np.float32)
for v in me.vertices:
    for g in v.groups:
        tot[v.index] += g.weight
        if g.group in hand_groups:
            hw[v.index] += g.weight
hw = hw / np.maximum(tot, 1e-6)
log("vertices on the hands", int((hw > CUT).sum()), "of", len(hw))

img = bpy.data.images.load(SRC)
W, H = img.size
px = np.empty(W * H * 4, dtype=np.float32)
img.pixels.foreach_get(px)
px = px.reshape(H, W, 4)
mask = np.zeros((H, W), dtype=np.float32)

uv = me.uv_layers.active.data
me.calc_loop_triangles()
tris = 0
for t in me.loop_triangles:
    w = hw[list(t.vertices)].mean()
    if w <= CUT:
        continue
    tris += 1
    P = np.array([uv[l].uv[:] for l in t.loops], dtype=np.float64) * np.array([W, H])
    x0, y0 = np.floor(P.min(0)).astype(int) - 1
    x1, y1 = np.ceil(P.max(0)).astype(int) + 1
    x0, y0 = max(x0, 0), max(y0, 0)
    x1, y1 = min(x1, W - 1), min(y1, H - 1)
    if x1 < x0 or y1 < y0:
        continue
    xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
    (ax, ay), (bx, by), (cx, cy) = P
    d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
    if abs(d) < 1e-9:
        continue
    l1 = ((by - cy) * (xs - cx) + (cx - bx) * (ys - cy)) / d
    l2 = ((cy - ay) * (xs - cx) + (ax - cx) * (ys - cy)) / d
    l3 = 1.0 - l1 - l2
    e = -1.5 / max(abs(d) ** 0.5, 1.0)   # (a pixel and a half over each edge: no bare seams)
    inside = (l1 >= e) & (l2 >= e) & (l3 >= e)
    mask[y0:y1 + 1, x0:x1 + 1] = np.maximum(mask[y0:y1 + 1, x0:x1 + 1], inside.astype(np.float32))
log("triangles painted", tris, "texture pixels", int(mask.sum()))
# A soft edge (3 px box blur twice) so the cuff is not a jagged line.
for _ in range(2):
    m = np.pad(mask, 3, mode="edge")
    c = np.cumsum(np.cumsum(m, 0), 1)
    c = np.pad(c, ((1, 0), (1, 0)))
    k = 7
    mask = (c[k:, k:] - c[:-k, k:] - c[k:, :-k] + c[:-k, :-k])[:H, :W] / (k * k)
rgb = px[..., :3]
# The pieces' bleed margins (outside every triangle, still skin colour) left a pink rim round each glove: within 14 px
# of a hand piece, every skin-coloured pixel goes too.
def box(m, k):
    p = k // 2
    c = np.pad(np.cumsum(np.cumsum(np.pad(m, p, mode="edge"), 0), 1), ((1, 0), (1, 0)))
    return (c[k:, k:] - c[:-k, k:] - c[k:, :-k] + c[:-k, :-k])[:H, :W] / (k * k)
near = box((mask > 0.3).astype(np.float32), 29) > 0.0
r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
skin = np.clip((r - g) * 7.0, 0.0, 1.0) * np.clip((r - b) * 4.0, 0.0, 1.0) * (r > 0.35)
mask = np.maximum(mask, np.where(near, skin, 0.0).astype(np.float32))
log("with the bleed margins", int((mask > 0.5).sum()), "pixels")
# Leather from the skin's own shading: its brightness against the hand's average, a little exaggerated.
lum = rgb @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)
sel = mask > 0.5
mean = float(lum[sel].mean()) if sel.any() else 0.5
shade = np.clip(0.55 + 0.75 * (lum / max(mean, 1e-3)), 0.25, 1.8)[..., None]
glove = GLOVE[None, None, :] * shade
px[..., :3] = rgb * (1.0 - mask[..., None]) + glove * mask[..., None]
img.pixels.foreach_set(px.reshape(-1))
img.filepath_raw = OUT
img.file_format = "PNG"
img.save()
log("wrote", OUT, "from", SRC)
