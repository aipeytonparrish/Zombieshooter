"""Four pictures of plants (tussock, wheat, thorn, reed: each a row of three or four) -> one sheet the valley's plants wear: the
blue of the backdrop taken out of the fine blades, colour bled outwards so distant mips keep it. Says where each plant sits.
  python -I Tools/Seal/plant_sheet.py     reads SourceArt/ThirdParty/SealAfghan/plants/*.png, writes Saved/Blender/Seal/leaf_valley_C.png and .json
"""
import json, os
import numpy as np
from PIL import Image
from scipy import ndimage as nd
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); SRC = ROOT + "/SourceArt/ThirdParty/SealAfghan/plants/"; OUT = ROOT + "/Saved/Blender/Seal/leaf_valley"
COUNT = {"tussock": 4, "wheat": 3, "thorn": 3, "reed": 3}; N = 4096; H = N // 2; sheet = np.zeros((N, N, 4), np.float32); cards = {}
for q, (n, k) in enumerate(COUNT.items()):
    im = np.asarray(Image.open(SRC + n + ".png").convert("RGBA").resize((H, H), Image.LANCZOS), np.float32) / 255; C, A = im[..., :3], im[..., 3]
    blue = np.clip((C[..., 2] - np.maximum(C[..., 0], C[..., 1]) + 0.02) / 0.22, 0, 1); A = np.clip((A * (1 - 0.72 * blue) - 0.10) / 0.62, 0, 1)      # (what is all backdrop goes; a blade with some of it on stays)
    good = (A > 0.85) & (blue < 0.15); w = good.astype(np.float32); F = C * w[..., None]; near = None      # colour from the clean parts, spread over the rest, the widest first
    for s in (60, 20, 7, 2.5):
        g = nd.gaussian_filter(F, (s, s, 0)); m = nd.gaussian_filter(w, s)[..., None]; c = g / np.maximum(m, 1e-5); near = c if near is None else np.where(m > 0.02, c, near)
    lum = (C @ np.array([.3, .59, .11], np.float32))[..., None]; nl = (near @ np.array([.3, .59, .11], np.float32))[..., None]; near = near * np.clip(lum / np.maximum(nl, .05), 0.6, 1.35)
    t = np.clip(blue * 2.5 + (A < 0.5), 0, 1)[..., None]; D = np.clip(C * (1 - t) + near * t, 0, 1)
    cap = {"tussock": 0.66, "wheat": 0.62, "thorn": 0.84, "reed": 0.52}[n]; D[..., 2] = np.minimum(D[..., 2], cap * np.maximum(D[..., 0], D[..., 1]))      # (the last of the backdrop's cast; and the reeds are as dry as the valley)
    if n in ("reed", "tussock"): D[..., 0] = np.maximum(D[..., 0], D[..., 1] * (0.90 if n == "reed" else 1.02))
    if n == "reed": g_ = (D @ np.array([.3, .59, .11], np.float32))[..., None]; D = np.clip((g_ + (D - g_) * 0.62) * np.array([0.80, 0.66, 0.60], np.float32), 0, 1)
    if n == "tussock": g_ = (D @ np.array([.3, .59, .11], np.float32))[..., None]; D = np.clip((g_ + (D - g_) * 0.8) * np.array([0.98, 0.88, 0.80], np.float32), 0, 1)
    if n == "thorn": D[..., 0] = np.maximum(D[..., 0], D[..., 1] * 0.94)
    lab, cnt = nd.label(A > 0.4); size = nd.sum(A > 0.4, lab, range(1, cnt + 1)); A = A * (np.isin(lab, np.nonzero(size > 60)[0] + 1) | (A <= 0.4)); A[A < 0.12] = 0
    foot = np.nonzero((A > 0.5).sum(1) > 20)[0][-1]; row = (A[int(foot - 0.05 * H):foot + 1] > 0.5).sum(0).astype(float)      # each plant is found by its foot, the borders lie half way between
    c = np.nonzero(row)[0]; cent = np.quantile(c, (np.arange(k) + 0.5) / k)
    for _ in range(40): own = np.abs(c[:, None] - cent[None]).argmin(1); cent = np.array([c[own == i].mean() for i in range(k)])
    y0, x0 = (q // 2) * H, (q % 2) * H; sheet[y0:y0 + H, x0:x0 + H] = np.dstack([D, A]); col = (A > 0.4).sum(0); xs = np.nonzero(col)[0]; top = np.nonzero((A > 0.4).any(1))[0][0]
    cut = [int((a + b) / 2) for a, b in zip(cent, cent[1:])]; cut = [xs[0] - 4] + [int(max(0, m - 60) + np.argmin(nd.uniform_filter1d(col[max(0, m - 60):m + 60].astype(float), 7))) for m in cut] + [xs[-1] + 4]
    cards[n] = [[round(float(v), 5) for v in ((x0 + a) / N, (y0 + top - 2) / N, (x0 + b) / N, (y0 + foot - 2) / N, (x0 + m) / N)] for a, b, m in zip(cut, cut[1:], cent)]; print(n, "foot", foot, "borders", cut, "cover %.3f" % (A > .4).mean())
Image.fromarray((sheet * 255).astype(np.uint8), "RGBA").save(OUT + "_C.png"); json.dump(cards, open(OUT + ".json", "w"))
