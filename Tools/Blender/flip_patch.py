# Mirrors one rectangle of a texture in place - for lettering a generated model carries back to front (the MP 40's
# left-side "MP 40 / 9mm" stamp read mirrored on the gun, its UV island being mirrored).
# With --normal 1 the image is a tangent-space normal map: the channel across the flip is negated too, so the
# engraving still reads as cut in, not raised.
# Run: blender -b --factory-startup --python Tools/Blender/flip_patch.py -- --in <png> --out <png>
#      --x0 1595 --y0 3760 --x1 1705 --y1 3945 --axis y [--normal 1]
# x/y are pixels from the image's top-left; axis y flips top <-> bottom, x flips left <-> right.
import bpy, sys
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"in": "", "out": "", "x0": "0", "y0": "0", "x1": "0", "y1": "0", "axis": "y", "normal": "0"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
img = bpy.data.images.load(A["in"])
img.colorspace_settings.name = "Non-Color"   # (the numbers as they are in the file, no conversion either way)
W, H = img.size
px = np.empty(W * H * 4, dtype=np.float32)
img.pixels.foreach_get(px)
px = px.reshape(H, W, 4)   # (Blender's rows run bottom-up)
x0, x1 = int(A["x0"]), int(A["x1"])
r0, r1 = H - int(A["y1"]), H - int(A["y0"])   # (top-left pixel rows to Blender's bottom-up rows)
patch = px[r0:r1, x0:x1, :].copy()
if A["axis"] == "y":
    patch = patch[::-1, :, :]
    if A["normal"] == "1":
        patch[:, :, 1] = 1.0 - patch[:, :, 1]
else:
    patch = patch[:, ::-1, :]
    if A["normal"] == "1":
        patch[:, :, 0] = 1.0 - patch[:, :, 0]
px[r0:r1, x0:x1, :] = patch
img.pixels.foreach_set(px.ravel())
img.filepath_raw = A["out"]
img.file_format = "PNG"
img.save()
print("FLIP done %s rows %d-%d cols %d-%d axis %s normal %s -> %s" % (A["in"], r0, r1, x0, x1, A["axis"], A["normal"], A["out"]), flush=True)
