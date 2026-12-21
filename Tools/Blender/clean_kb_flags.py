# Takes the German emblems off the KitBash3D WWII kit's flag atlas (KB3D_WWT_AtlasFlags): the red banners' cross pattee
# (the Iron Cross's shape), the dark banners' spread eagles, and the red flag with the black-and-white cross that looks
# like the old war ensign. No Nazi-era symbol anywhere in the game, and the pack itself is never changed: this writes a
# copy, which Tools/Import/import_kb_flags.py brings in under /Game/ZS_Imported and the war town puts on its kit pieces.
#
#   blender -b --factory-startup --python clean_kb_flags.py -- <atlas.png> <out.png>
#   (the same for the sniper tower's banners, KB3D_WWT_UniqueFlagsSniper_basecolor: the job is chosen by the file name)
#
# The atlas (4096 square, pixels from the top-left): each emblem is covered with the same banner's plain cloth from
# further down, feathered at the edges; the cross flag is covered with its own plain red corner, tiled mirrored. The
# American flag is left as it is.
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
src, dst = argv[0], argv[1]
img = bpy.data.images.load(src)
w, h = img.size
px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1].copy()   # (rows from the top)


def feather(hh, ww, edge=28):
    """1 inside, falling to 0 over the outer edge pixels."""
    y = np.minimum(np.arange(hh), np.arange(hh)[::-1]).astype(np.float32)
    x = np.minimum(np.arange(ww), np.arange(ww)[::-1]).astype(np.float32)
    m = np.minimum(y[:, None], x[None, :]) / float(edge)
    return np.clip(m, 0.0, 1.0)[..., None]


def cover(x0, y0, x1, y1, sy):
    """Cover [x0,x1) x [y0,y1) with the same columns sy rows further down, feathered."""
    a = px[y0:y1, x0:x1]
    b = px[y0 + sy:y1 + sy, x0:x1]
    m = feather(y1 - y0, x1 - x0)
    px[y0:y1, x0:x1] = a * (1.0 - m) + b * m
    print("clean_kb_flags: covered %d,%d-%d,%d from %d rows down" % (x0, y0, x1, y1, sy))


if "UniqueFlagsSniper" in src:
    # The sniper tower's banners (KB3D_WWT_UniqueFlagsSniper): a spread eagle on each, the long one's from the cloth
    # 700 rows below, the narrow one's from 700 rows above.
    cover(880, 190, 1450, 800, 700)
    cover(80, 3420, 520, 3880, -700)
    out = bpy.data.images.new("clean", w, h, alpha=True)
    out.pixels[:] = px[::-1].ravel()
    out.filepath_raw = dst
    out.file_format = "PNG"
    out.save()
    print("clean_kb_flags: wrote " + dst)
    sys.exit(0)

# The red banners' crosses (two), from the plain cloth 755 rows below, inside the same frame.
# (Each with 45 px to spare all round, so the feathered edge falls on plain cloth: tighter, the crosses' square
# outlines and an eagle's wing tip showed through.)
cover(377, 237, 1013, 859, 755)
cover(377, 2241, 1013, 2866, 740)
# The dark banners' eagles (two), from the plain cloth below.
cover(1720, 230, 2400, 975, 755)
cover(1720, 2245, 2460, 2955, 780)

# The cross flag (the top right, 2765..4096 x 0..1997): its plain red top-left corner, tiled and mirrored so the
# seams meet, over the whole of it.
cx0, cy0, cw, ch = 2778, 4, 570, 530
patch = px[cy0:cy0 + ch, cx0:cx0 + cw].copy()
fx0, fy0, fx1, fy1 = 2765, 0, 4096, 1997
for ty, y in enumerate(range(fy0, fy1, ch)):
    for tx, x in enumerate(range(fx0, fx1, cw)):
        p = patch
        if tx % 2:
            p = p[:, ::-1]
        if ty % 2:
            p = p[::-1, :]
        hh, ww = min(ch, fy1 - y), min(cw, fx1 - x)
        px[y:y + hh, x:x + ww] = p[:hh, :ww]
print("clean_kb_flags: the cross flag covered with its plain red")

out = bpy.data.images.new("clean", w, h, alpha=True)
out.pixels[:] = px[::-1].ravel()
out.filepath_raw = dst
out.file_format = "PNG"
out.save()
print("clean_kb_flags: wrote " + dst)
