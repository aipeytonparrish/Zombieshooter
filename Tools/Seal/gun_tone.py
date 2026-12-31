"""Repaints a scanned gun's picture: worn paint (light, not metal) in one flat colour, everything else dark like a used black rifle.
The scan of the 416 came with cream paint and grey smudges that read as bone in the sun.

  python -I Tools/Seal/gun_tone.py SF416 [r g b]     -> Saved/Blender/Meshy/SM_ZS_<gun>/..._BaseColor.png (the first one kept as ..._scan.png)
"""
import glob, os, shutil, sys
import numpy as np
from PIL import Image, ImageFilter
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); D = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/" % sys.argv[1]
paint = np.array([float(x) for x in sys.argv[2:5]] or [0.47, 0.375, 0.27], np.float32)
bc = [f for f in glob.glob(D + "*BaseColor.png")][0]; keep = bc[:-4] + "_scan.png"
if not os.path.exists(keep): shutil.copyfile(bc, keep)
im = Image.open(keep).convert("RGB"); a = np.asarray(im, np.float32) / 255; me = glob.glob(D + "*Metallic.png"); m = np.asarray(Image.open(me[0]).convert("L").resize(im.size, Image.BILINEAR), np.float32) / 255 if me else np.zeros(a.shape[:2], np.float32)
w = np.array([.3, .59, .11], np.float32); l = a @ w; r = max(4, im.width // 170)
soft = np.asarray(Image.fromarray((l * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r)), np.float32) / 255
warm = np.clip((a[..., 0] - a[..., 2] - 0.02) / 0.05, 0, 1); k = np.clip((l * 0.6 + soft * 0.4 - 0.36) / 0.10, 0, 1) * np.clip(1 - m * 3, 0, 1) * np.maximum(warm, np.clip((l - 0.5) / 0.1, 0, 1))
fine = l / np.maximum(soft, 0.05); body = paint * np.clip(0.55 + 0.45 * fine + 0.25 * (soft - 0.6), 0.6, 1.15)[..., None]      # (scratches and seams stay, the smudges go)
dark = (0.045 + 0.52 * np.clip(l - 0.10, 0, 1) ** 1.15)[..., None] * np.array([1.0, 0.99, 0.97], np.float32)
out = body * k[..., None] + dark * (1 - k[..., None]); Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8)).save(bc, compress_level=1); print(sys.argv[1], im.size, "paint on %.0f%%" % (100 * k.mean()), "dark median %.2f" % np.median(dark))
