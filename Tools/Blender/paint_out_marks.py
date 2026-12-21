# Paints markings out of a texture: each spot (centre x, y in pixels from the top-left, and a half-size) has its very
# light and very dark pixels (a marking's white edges and black middle) filled from the steel round them - a smooth fill
# with the grain of a nearby patch laid back over it. Used on the owner's Meshy Tiger, whose plates carried the WWII
# German cross (no Nazi-era symbols anywhere in the game).
#
#   blender -b --factory-startup --python paint_out_marks.py -- <in.png> <out.png> "x,y,r[,dx,dy];x,y,r..."
#   dx, dy: where to take the grain from (pixels from the spot; default 2.5 r to the left; off the texture: noise
#   matched to the metal round the spot).
#   A sixth value of 1 fills the whole spot (not only its lightest and darkest pixels).
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
src, dst, spec = argv[0], argv[1], argv[2]
img = bpy.data.images.load(src)
w, h = img.size
px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1].copy()   # (rows from the top)


def lum(a):
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def box_blur(a, k):
    out = np.zeros_like(a)
    n = 0
    for dy in range(-k, k + 1):
        for dx in range(-k, k + 1):
            out += np.roll(np.roll(a, dy, 0), dx, 1)
            n += 1
    return out / n


for item in spec.split(";"):
    v = [int(float(t)) for t in item.split(",")]
    cx, cy, r = v[0], v[1], v[2]
    gdx, gdy = (v[3], v[4]) if len(v) >= 5 else (-int(2.5 * r), 0)
    y0, y1, x0, x1 = max(cy - r, 1), min(cy + r, h - 2), max(cx - r, 1), min(cx + r, w - 2)
    reg = px[y0:y1, x0:x1, :3]
    L = lum(reg)
    plate = np.median(L)
    if len(v) >= 6 and v[5]:
        # The whole spot: a marking's dark middle is too close to the steel to pick out by brightness.
        yy, xx = np.mgrid[y0:y1, x0:x1]
        mask = (np.abs(yy - cy) <= r * 0.85) & (np.abs(xx - cx) <= r * 0.85)
    else:
        mask = (L > max(0.42, plate + 0.22)) | (L < min(0.075, plate * 0.55))
    for _ in range(2):   # (grown a little: the marking's soft edge)
        m = mask.copy()
        m[1:, :] |= mask[:-1, :]
        m[:-1, :] |= mask[1:, :]
        m[:, 1:] |= mask[:, :-1]
        m[:, :-1] |= mask[:, 1:]
        mask = m
    fill = reg.copy()
    fill[mask] = np.median(reg[~mask], axis=0) if (~mask).any() else 0.15
    for _ in range(300):   # (diffusion from the edges in)
        avg = (np.roll(fill, 1, 0) + np.roll(fill, -1, 0) + np.roll(fill, 1, 1) + np.roll(fill, -1, 1)) / 4.0
        fill[mask] = avg[mask]
    gy0, gx0 = y0 + gdy, x0 + gdx
    if 0 <= gy0 and gy0 + (y1 - y0) <= h and 0 <= gx0 and gx0 + (x1 - x0) <= w:
        grain = px[gy0:gy0 + (y1 - y0), gx0:gx0 + (x1 - x0), :3]
        hp = grain - box_blur(grain, 4)
        fill[mask] += 0.8 * hp[mask]
    elif (~mask).any():
        # No clean patch to borrow (a grain offset off the texture): noise as fine and as strong as the metal round it.
        hp_here = reg - box_blur(reg, 4)
        amp = 0.6 * 1.4826 * float(np.median(np.abs(hp_here[~mask])))   # (robust: edges and lettering round it left out)
        rng = np.random.default_rng(cx * 7919 + cy)
        noise = box_blur(rng.normal(0.0, 1.0, reg.shape[:2] + (1,)).repeat(3, axis=2).astype(np.float32), 1)
        noise *= amp / max(float(np.std(noise)), 1e-6)
        fill[mask] += noise[mask]
    reg[mask] = np.clip(fill[mask], 0.0, 1.0)
    px[y0:y1, x0:x1, :3] = reg
    print("paint_out_marks: (%d, %d) r %d - %d pixels filled" % (cx, cy, r, int(mask.sum())))

out = bpy.data.images.new("clean", w, h, alpha=True)
out.pixels[:] = px[::-1].ravel()
out.filepath_raw = dst
out.file_format = "PNG"
out.save()
print("paint_out_marks: wrote " + dst)
