# The aircrew's flight suits came out nearly white: only the pale cloth is dyed sage green (faces, gloves, boots and vests stay).
import os, sys, shutil
import numpy as np
from PIL import Image
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved/Blender/Meshy/SK_ZS_Seal_Aircrew/"); P = D + "SK_ZS_Seal_Aircrew_BaseColor.png"; O = D + "_white_BaseColor.png"
if not os.path.exists(O): shutil.copy(P, O)
a = np.asarray(Image.open(O).convert("RGB"), np.float32); r, g, b = a[..., 0], a[..., 1], a[..., 2]
w = np.clip((r - 112) / 22, 0, 1) * np.clip(1 - (r - g - 21) / 9, 0, 1) * np.clip(1 - (g - b - 25) / 10, 0, 1)
out = a * (1 - w[..., None]) + a * np.array([0.53, 0.60, 0.50], np.float32) * w[..., None]
Image.fromarray(out.clip(0, 255).astype(np.uint8)).save(P); print("dyed", round(float((w > 0.5).mean()), 3))
