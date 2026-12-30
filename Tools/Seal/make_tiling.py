"""A generated ground or wall picture into a tiling set: colour (light evened out), normal, height and roughness.
  python -I Tools/Seal/make_tiling.py <in.png> <out base> [--size 2048] [--bump 3.0] [--rough 0.85] [--edge 0.12] [--flat 0.7]
"""
import sys
import numpy as np
from PIL import Image
from scipy import ndimage as nd
a = sys.argv[1:]; src, out = a[0], a[1]
o = {"size": 2048, "bump": 3.0, "rough": 0.85, "edge": 0.2, "flat": 0.85, "crop": 0.075, "soft": 0.0}
for i in range(2, len(a) - 1, 2):
    o[a[i][2:]] = float(a[i + 1])
N = int(o["size"])
im = Image.open(src).convert("RGB"); s = min(im.size)
b = int(s * o["crop"]); im = im.crop((b, b, im.width - b, im.height - b)); s = min(im.size)      # (Meshy cuts its pictures out: a frame round them)
im = im.crop(((im.width - s) // 2, (im.height - s) // 2, (im.width + s) // 2, (im.height + s) // 2)).resize((N, N), Image.LANCZOS)
C = np.asarray(im, np.float32) / 255.0
def gauss(X, s, mode="wrap"):
    """A wide blur, done small: the same to the eye and a hundred times faster."""
    k = max(1, int(s // 6)); k = max(q for q in (1, 2, 4, 8, 16, 32) if q <= k)
    if k == 1: return nd.gaussian_filter(X, s, mode=mode)
    sm = X.reshape(X.shape[0] // k, k, X.shape[1] // k, k).mean((1, 3)); sm = nd.gaussian_filter(sm, s / k, mode=mode)
    pad = np.pad(sm, 2, mode="wrap" if mode == "wrap" else "edge")
    return nd.zoom(pad, k, order=1, grid_mode=True, mode="nearest")[2 * k:-2 * k, 2 * k:-2 * k]
# even out the big light and dark patches, which show as a grid when it repeats
low = np.stack([gauss(C[..., k], N / 9, mode="reflect") for k in range(3)], -1)
C = np.clip(C * (1 - o["flat"] + o["flat"] * C.mean((0, 1)) / np.maximum(low, 0.02)), 0, 1)
# seamless: near each edge the picture gives way to its own half-shifted copy; the tone slowly, the detail along a ragged line
def blur(X, s, m="nearest"):
    return np.stack([gauss(X[..., k], s, mode=m) for k in range(X.shape[-1])], -1)
def seam(C, ax):
    n = C.shape[ax]; e = n * o["edge"]; sh = np.roll(C, n // 2, ax)
    x = np.arange(n) + 0.5; d = np.clip(np.minimum(x, n - x).astype(np.float32) / e, 0, 1)
    d = np.broadcast_to(d[:, None] if ax == 0 else d[None, :], C.shape[:2])
    Lc, Ls = blur(C, 40), blur(sh, 40, "nearest")
    soft = (d * d * (3 - 2 * d))[..., None]
    lum = (C - Lc).mean(-1) - (sh - Ls).mean(-1)
    w = np.clip((d - 0.5 + 1.5 * gauss(lum, 2)) * 5 + 0.5, 0, 1)
    w = np.where(d > 0.97, 1, np.where(d < 0.03, 0, w))[..., None]
    return np.clip(Lc * soft + Ls * (1 - soft) + (C - Lc) * w + (sh - Ls) * (1 - w), 0, 1)
C = seam(seam(C, 0), 1)
g = C.mean(-1)
if o["soft"]: g = nd.gaussian_filter(g, o["soft"] * N / 2048, mode="wrap")      # (the picture's own grain is not relief: at full strength a stone up close was leopard skin)
H = 0.55 * (g - gauss(g, 3, mode="wrap")) + 0.9 * (gauss(g, 2, mode="wrap") - gauss(g, 20, mode="wrap")) + 0.7 * (gauss(g, 12, mode="wrap") - gauss(g, 90, mode="wrap"))
gx = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) * o["bump"] * N / 512; gy = (np.roll(H, -1, 0) - np.roll(H, 1, 0)) * o["bump"] * N / 512
nz = 1 / np.sqrt(gx * gx + gy * gy + 1); nrm = np.stack([-gx * nz, -gy * nz, nz], -1)      # (DirectX: green down, as Unreal reads it)
Image.fromarray((C * 255).astype(np.uint8)).save(out + "_C.png")
Image.fromarray(((nrm * 0.5 + 0.5) * 255).astype(np.uint8)).save(out + "_N.png")
h = np.clip(0.5 + H * 2.2, 0, 1); r = np.clip(o["rough"] - (h - 0.5) * 0.25, 0, 1); cav = np.clip(1 + np.minimum(H, 0) * 5, 0, 1)
Image.fromarray((np.stack([cav, r, h], -1) * 255).astype(np.uint8)).save(out + "_ORH.png")
print(out, "mean colour", (C.mean((0, 1)) * 255).round().tolist())
