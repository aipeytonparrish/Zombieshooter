"""The avenue's surface: the lake road's asphalt with the desert's sand worked into it (Meshy cuts flat grounds to pieces, so no new picture)."""
import numpy as np
from PIL import Image
P = "Saved/Blender/Seal/"
def load(n): return np.asarray(Image.open(P + n).convert("RGB").resize((2048, 2048)), np.float32) / 255
a, s = load("lk_asphalt_C.png"), load("hp_sand_C.png"); g = a.mean(-1, keepdims=True); g = g.mean() + (g - g.mean()) * .7
low = np.clip((.52 - g) * 2.2 + .30, .12, .62)      # (it lies in the pores, not on the stones)
Image.fromarray((np.clip(g * np.array([1.02, .98, .92]) * .95 * (1 - low) + s * low, 0, 1) * 255).astype(np.uint8)).save(P + "hp_street_C.png")
for k in ("N", "ORH"): Image.open(P + "lk_asphalt_%s.png" % k).save(P + "hp_street_%s.png" % k)
# ...its outer walls: the villages' mud plaster without its straw and its brown, painted sand colour (the white plaster's cracks could be counted along a 54 m wall)
w = load("mudplaster_C.png").mean(-1, keepdims=True); d = w - w.mean(); d = np.clip(d, -.10, .03) * .55
Image.fromarray((np.clip(np.array([.72, .665, .56]) * (1 + d / w.mean()), 0, 1) * 255).astype(np.uint8)).save(P + "hp_facade_C.png")
for k in ("N", "ORH"): Image.open(P + "mudplaster_%s.png" % k).save(P + "hp_facade_%s.png" % k)
# ...and the oil on the sand is black, not red: what is between the clots is soaked through as well
import os
if not os.path.exists(P + "hp_oilsand_was.png"): Image.open(P + "hp_oilsand_C.png").save(P + "hp_oilsand_was.png")
o = load("hp_oilsand_was.png"); g = o.mean(-1, keepdims=True)
Image.fromarray((np.clip(.045 + g ** 1.15 * np.array([.40, .345, .275]), 0, 1) * 255).astype(np.uint8)).save(P + "hp_oilsand_C.png")
