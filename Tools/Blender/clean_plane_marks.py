# Paints Nazi-era markings (crosses, swastikas, eagles, emblems) out of a Meshy texture by cloning clean camouflage
# over them: each spot (centre x, y and half-size r, in pixels of a 4096 map; other sizes are scaled) is covered by a
# patch from nearby, feathered at its rounded-square edge. The patch for each spot is picked once, on the colour map
# (the nearby patch whose edge ring best matches the ring round the spot, with no white, red or other spot in it), and
# written to a plan, so the normal, roughness, metal and baked maps get the very same patches and stay in step.
# Used on the owner's Meshy German fighter (no Nazi-era symbol anywhere in the game).
#
#   blender -b --factory-startup --python clean_plane_marks.py -- <in.png> <out.png> <spots.json> <plan.json> [sheet.png]
#   spots.json: [[x, y, r], [x, y, r, sx, sy] (a fixed source offset)...]. plan.json is written if it does not exist
#   (pass the colour map first), else read. sheet.png: each spot before and after, side by side, for checking by eye.
import json
import math
import os
import sys

import bpy
import numpy as np

a = sys.argv[sys.argv.index("--") + 1:]
src, dst, spots_path, plan_path = a[0], a[1], a[2], a[3]
sheet = a[4] if len(a) > 4 else ""
img = bpy.data.images.load(src)
w, h = img.size
px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1].copy()
orig = px.copy()
S = w / 4096.0
spots = json.load(open(spots_path))
make_plan = not os.path.exists(plan_path)
plan = [] if make_plan else json.load(open(plan_path))


def lum(c):
    return c[..., 0] * 0.2126 + c[..., 1] * 0.7152 + c[..., 2] * 0.0722


def weight(R):
    yy, xx = np.mgrid[-R:R, -R:R].astype(np.float32) + 0.5
    d = ((np.abs(xx) / R) ** 4 + (np.abs(yy) / R) ** 4) ** 0.25
    t = np.clip((1.0 - d) / 0.22, 0.0, 1.0)
    return (t * t * (3 - 2 * t))[..., None], d


boxes = [(int(s[0] * S), int(s[1] * S), int(s[2] * S)) for s in spots]


def overlaps(x0, y0, R):
    for (bx, by, br) in boxes:
        if abs(bx - x0) < br + R + 4 and abs(by - y0) < br + R + 4:
            return True
    return False


for i, s in enumerate(spots):
    cx, cy, R = boxes[i]
    R = max(R, 4)
    wgt, d = weight(R)
    y0, x0 = cy - R, cx - R
    if y0 < 0 or x0 < 0 or cy + R > h or cx + R > w:
        # (a spot on the map's edge: clamp the box inside)
        y0, x0 = min(max(y0, 0), h - 2 * R), min(max(x0, 0), w - 2 * R)
    tgt = orig[y0:y0 + 2 * R, x0:x0 + 2 * R, :3]
    if make_plan:
        if len(s) >= 5:
            best = (0.0, int(s[3]), int(s[4]))
        else:
            ring = (d > 0.8) & (d < 1.0)
            best = None
            for dist in (2.15, 2.6, 3.2, 4.0, 5.0):
                for k in range(16):
                    ang = k * math.pi / 8
                    ox, oy = int(round(math.cos(ang) * dist * R)), int(round(math.sin(ang) * dist * R))
                    sx0, sy0 = x0 + ox, y0 + oy
                    if sx0 < 0 or sy0 < 0 or sx0 + 2 * R > w or sy0 + 2 * R > h:
                        continue
                    if overlaps(sx0 + R, sy0 + R, R):
                        continue
                    sp = orig[sy0:sy0 + 2 * R, sx0:sx0 + 2 * R, :3]
                    L = lum(sp)
                    sat = sp.max(-1) - sp.min(-1)
                    white = float(((L > 0.55) & (sat < 0.2)).mean())
                    red = float(((sp[..., 0] > 0.3) & (sp[..., 0] > 2.0 * sp[..., 1])).mean())
                    seam = float(np.abs(sp[ring] - tgt[ring]).mean())
                    score = seam + 6.0 * white + 6.0 * red + 0.01 * dist
                    if best is None or score < best[0]:
                        best = (score, ox, oy)
            if best is None:
                best = (9.0, -int(2.5 * R), 0)
        plan.append([best[1] / S, best[2] / S])
        print("clean_plane_marks: spot %d (%d, %d) r %d <- offset (%d, %d) score %.3f" % (i, cx, cy, R, best[1], best[2], best[0]))
    ox, oy = int(round(plan[i][0] * S)), int(round(plan[i][1] * S))
    sx0, sy0 = min(max(x0 + ox, 0), w - 2 * R), min(max(y0 + oy, 0), h - 2 * R)
    sp = orig[sy0:sy0 + 2 * R, sx0:sx0 + 2 * R, :3]
    px[y0:y0 + 2 * R, x0:x0 + 2 * R, :3] = wgt * sp + (1 - wgt) * px[y0:y0 + 2 * R, x0:x0 + 2 * R, :3]

if make_plan:
    json.dump(plan, open(plan_path, "w"))
out = bpy.data.images.new("clean", w, h, alpha=True)
out.pixels[:] = np.ascontiguousarray(px[::-1]).ravel()
out.filepath_raw = dst
out.file_format = "PNG"
out.save()
print("clean_plane_marks: wrote " + dst + " (%d spots)" % len(spots))

if sheet:
    # each spot before | after, 192 px tiles, 6 pairs a row
    T, cols = 192, 6
    n = len(boxes)
    rows = (n + cols - 1) // cols
    sh = np.zeros((rows * T, cols * 2 * T + (cols - 1) * 8, 4), dtype=np.float32)
    sh[..., 3] = 1
    for i, (cx, cy, R) in enumerate(boxes):
        Rv = int(R * 1.35)
        y0, x0 = min(max(cy - Rv, 0), h - 2 * Rv), min(max(cx - Rv, 0), w - 2 * Rv)
        for j, srcimg in enumerate((orig, px)):
            c = srcimg[y0:y0 + 2 * Rv, x0:x0 + 2 * Rv]
            idx = (np.arange(T) * (2 * Rv) / T).astype(int)
            c = c[idx][:, idx]
            r_, c_ = i // cols, i % cols
            X = c_ * (2 * T + 8) + j * T
            sh[r_ * T:(r_ + 1) * T, X:X + T] = c
    sh[..., 3] = 1
    o2 = bpy.data.images.new("sheet", sh.shape[1], sh.shape[0], alpha=True)
    o2.pixels[:] = np.ascontiguousarray(sh[::-1]).ravel()
    o2.filepath_raw = sheet
    o2.file_format = "PNG"
    o2.save()
    print("clean_plane_marks: sheet " + sheet)
