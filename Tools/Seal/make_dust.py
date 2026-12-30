"""A 2x2 sheet of soft dust puffs, made from noise (ours): R = light and shade, G = density. -> Saved/Blender/Seal/dust.png
  python Tools/Seal/make_dust.py"""
import os
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); N = 512; rng = np.random.default_rng(5)


def fbm(seed_scale, octaves=6):
    out = np.zeros((N, N)); amp = 1.0
    for o in range(octaves):
        n = gaussian_filter(rng.standard_normal((N, N)), seed_scale / 2 ** o, mode="wrap"); out += amp * n / n.std(); amp *= 0.55
    return out / out.std()


sheet = np.zeros((2 * N, 2 * N, 3), np.float32); y, x = np.mgrid[0:N, 0:N].astype(float); u, v = (x - N / 2) / (N / 2), (y - N / 2) / (N / 2)
for k in range(4):
    a, b, f = fbm(60), fbm(60), fbm(44)
    f = map_coordinates(f, [(y + 26 * a) % (N - 1), (x + 26 * b) % (N - 1)], order=1)          # curled
    r = np.sqrt(u * u + (v * 1.1) ** 2) + 0.09 * a
    body = np.clip(1.12 - 1.45 * r, 0, 1) ** 1.1
    d = np.clip(body * (0.75 + 0.42 * f) - 0.06, 0, 1); edge = np.clip((1 - np.maximum(abs(u), abs(v))) * 7, 0, 1); d = gaussian_filter(d, 1.5) * edge
    h = gaussian_filter(d + 0.10 * f * body, 5); gy, gx = np.gradient(h); lit = 0.66 + 15 * (-gx * 0.75 - (-gy) * 0.0 + gy * 0.65)      # lit from the upper right
    sheet[(k // 2) * N:(k // 2 + 1) * N, (k % 2) * N:(k % 2 + 1) * N, 0] = np.clip(lit, 0.18, 1.0); sheet[(k // 2) * N:(k // 2 + 1) * N, (k % 2) * N:(k % 2 + 1) * N, 1] = d
os.makedirs(ROOT + "/Saved/Blender/Seal", exist_ok=True); Image.fromarray((np.clip(sheet, 0, 1) * 255).astype(np.uint8)).save(ROOT + "/Saved/Blender/Seal/dust.png"); print("dust", sheet[..., 1].max())
