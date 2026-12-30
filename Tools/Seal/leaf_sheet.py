"""A picture of six leafy sprigs on magenta -> the leaf sheet the trees wear: cut out, the pink taken off the edges, colour
bled outwards so distant mips stay green. Also says where each sprig sits (for trees.py).
  python -I Tools/Seal/leaf_sheet.py <in.png> <out base>     writes <out>_C.png (alpha = leaf) and <out>.json
"""
import json, sys
import numpy as np
from PIL import Image
from scipy import ndimage as nd
src, out = sys.argv[1:3]
C = np.asarray(Image.open(src).convert("RGB").resize((2048, 2048), Image.LANCZOS), np.float32) / 255
pink = np.minimum(C[..., 0], C[..., 2]) - C[..., 1]
A = 1 - np.clip((pink - 0.10) / 0.35, 0, 1)
ex = np.clip(pink, 0, 1)[..., None] * np.array([1, 0, 1]); D = np.clip(C - ex, 0, 1)
lab, n = nd.label(nd.binary_dilation(A > 0.5, iterations=10)); boxes = nd.find_objects(lab); size = nd.sum(A > 0.5, lab, range(1, n + 1))
keep = [i for i in np.argsort(-size)[:6]]; A *= np.isin(lab, [i + 1 for i in keep])
core = A > 0.9; i, j = nd.distance_transform_edt(~core, return_distances=False, return_indices=True); near = D[i, j]
D = np.where(A[..., None] > 0.9, D, near); D = np.where(core[..., None], D, nd.gaussian_filter(D, (1.5, 1.5, 0)))
Image.fromarray((np.dstack([D, A]) * 255).astype(np.uint8), "RGBA").save(out + "_C.png")
cards = []
for k in keep:
    y, x = boxes[k]; m = (A[y, x] > 0.5) & (lab[y, x] == k + 1); foot = np.nonzero(m[int(m.shape[0] * 0.97):].any(0))[0]
    stem = x.start + (foot.mean() if len(foot) else m.shape[1] / 2)
    cards.append([round(v / 2048, 4) for v in (x.start, 1 * y.start, x.stop, y.stop, stem)])      # u0, v0 (top), u1, v1 (foot), stem's u
json.dump(cards, open(out + ".json", "w")); print("leaves", out, len(cards), "cover %.2f" % A.mean(), (D[core].mean(0) * 255).round())
