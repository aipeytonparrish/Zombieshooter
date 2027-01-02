"""The menus' pictures for the game: the emblem and icons (Higgsfield sheets cut up), the wardrobe's catalogue pictures
(kit_thumbs.py), and the soft edges the menu draws with.   python -I Tools/Seal/pack_ui.py -> Saved/Blender/Seal/ui/T_Seal*.png
"""
import glob, os
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/SourceArt/ThirdParty/SealAfghan/ui/"; OUT = ROOT + "/Saved/Blender/Seal/ui/"; os.makedirs(OUT, exist_ok=True)


def white(a, size, pad, name):      # (a white shape cut out by its alpha, centred)
    ys, xs = np.where(a > 0.3); a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]; im = Image.fromarray((a * 255).astype(np.uint8)); k = (size - 2 * pad) / max(im.size)
    im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS); m = Image.new("L", (size, size)); m.paste(im, ((size - im.width) // 2, (size - im.height) // 2))
    o = Image.new("RGBA", (size, size), (255, 255, 255, 0)); o.putalpha(m); o.save(OUT + "T_SealUI_%s.png" % name)


for f, n in (("emblem_a", "Emblem"), ("emblem_b", "Mark")): white(np.asarray(Image.open(SRC + f + ".png").convert("RGBA"), np.float32)[..., 3] / 255, 512, 8, n)
for f, names in (("icons_kit", "Face Head Nvg Ears Eyes Neck Top Vest Pack Belt Holster Legs Hands Feet Gun Pistol"), ("icons_gun", "Holo Scope Supp Grip Light Laser Bipod Mag Finish Helo Intel Range Brief Settings Lock Medal")):
    a = np.asarray(Image.open(SRC + f + ".png").convert("L"), np.float32) / 255; c = a.shape[0] // 4; a = np.clip((a - 0.12) / 0.76, 0, 1)
    for i, n in enumerate(names.split()): white(a[i // 4 * c + 8:(i // 4 + 1) * c - 8, i % 4 * c + 8:(i % 4 + 1) * c - 8], 256, 10, n)
t = np.linspace(0, 1, 256); e = 1 - t * t * (3 - 2 * t)
def fade(a, n): o = np.full(a.shape + (4,), 255, np.uint8); o[..., 3] = np.clip(a * 255, 0, 255); Image.fromarray(o).save(OUT + "T_SealUI_%s.png" % n)
fade(np.tile(e, (16, 1)), "FadeR"); fade(np.tile(e[:, None], (1, 16)), "FadeD")
y, x = np.mgrid[-1:1:256j, -1:1:256j]; g = np.clip(1 - np.hypot(x, y), 0, 1); fade(g * g * (3 - 2 * g), "Glow")
Image.open(SRC + "panel.png").convert("RGB").resize((1344, 756), Image.LANCZOS).save(OUT + "T_SealUI_Panel.png")
for f in glob.glob(ROOT + "/Saved/Blender/Seal/thumbs/*.png"): Image.open(f).save(OUT + "T_SealTh_" + os.path.basename(f)[:-4].replace("SK_ZS_", "").replace("g_", "", 1) + ".png")
for f in glob.glob(ROOT + "/Saved/Blender/Seal/camo/T_ZS_Camo_*.png"): im = Image.open(f).convert("RGB"); n = im.width // 2; im.crop((0, 0, n, n)).resize((256, 256), Image.LANCZOS).save(OUT + "T_SealTh_" + os.path.basename(f)[5:])
for f in glob.glob(SRC + "badges/*.png"):      # (the twenty prestige badges)
    im = Image.open(f).convert("RGBA"); a = np.asarray(im)[..., 3]; ys, xs = np.where(a > 20); im = im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)); k = 372 / max(im.size); im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    o = Image.new("RGBA", (384, 384), (0, 0, 0, 0)); o.paste(im, ((384 - im.width) // 2, (384 - im.height) // 2)); o.save(OUT + "T_SealBadge_%s.png" % os.path.basename(f)[:-4])
print(len(glob.glob(OUT + "*.png")), "pictures")
# The briefing's picture from above and the operation's card: the game's own valley (ZSRaid over -50 60 747, ZSRaid eye -60 -120 60 at 2560x1440).
R = ROOT + "/Saved/AB/seal/rec1/seal_rec1_0%d.png"
if os.path.exists(R % 1):
    a = np.asarray(Image.open(R % 1).convert("RGB").crop((560, 0, 2000, 1440)).resize((1024, 1024), Image.LANCZOS), np.float32) / 255; g = a.mean(-1, keepdims=True); a = g + (a - g) * 0.35
    a = np.clip((a - 0.16) / 0.52, 0, 1) ** 1.35 * 0.80; Image.fromarray((a * 255).astype(np.uint8)).save(OUT + "T_SealUI_Recon.png")
    a = np.asarray(Image.open(R % 3).convert("RGB").crop((60, 330, 1980, 1050)).resize((1024, 384), Image.LANCZOS), np.float32) / 255; g = a.mean(-1, keepdims=True); a = np.clip((g + (a - g) * 0.85 - 0.06) / 0.72, 0, 1) ** 1.25
    Image.fromarray((a * 255).astype(np.uint8)).save(OUT + "T_SealUI_Operation.png")
# The same two for each of the cities (City: ZSRaid over 0 0 400, ZSRaid eye -150 -150 70; Roof: ZSRaid over 40 -60 360, ZSRaid eye 60 -190 45).
# (Lake: over -5 0 260, eye -50 -70 24, by day light: zs.Lake.Night 0 for the first; Hosp: over -45 0 330, eye -330 30 42 as the third.)
for who, run, far, warm in (("City", "recc", 2, 0.9), ("Roof", "recr", 2, 1.0), ("Lake", "recl", 4, 1.0), ("Hosp", "rech", 3, 0.9)):
    R = ROOT + "/Saved/AB/seal/%s/%s_0%%d.png" % (run, run)
    if not os.path.exists(R % far): continue
    im = Image.open(R % 1).convert("RGB")
    if who == "City": im.paste(im.crop((184, 176, 424, 564)).resize((256, 388), Image.LANCZOS), (682, 176))      # (the planner's yard of that run: he is in another each time, and the picture must not tell)
    a = np.asarray(im.crop((560, 0, 2000, 1440)).resize((1024, 1024), Image.LANCZOS), np.float32) / 255; g = a.mean(-1, keepdims=True); lo, hi = np.percentile(g, 1), np.percentile(g, 99.5)
    a = np.clip((g + (a - g) * 0.5 - lo) / (hi - lo), 0, 1) ** 1.2 * 0.72; Image.fromarray((a * 255).astype(np.uint8)).save(OUT + "T_SealUI_Recon%s.png" % who)
    a = np.asarray(Image.open(R % far).convert("RGB").crop((60, 330, 1980, 1050)).resize((1024, 384), Image.LANCZOS), np.float32) / 255; g = a.mean(-1, keepdims=True); lo, hi = np.percentile(g, 0.5), np.percentile(g, 99.7)
    a = np.clip((g + (a - g) * (1.15 * warm) - lo) / (hi - lo), 0, 1) ** 1.15; Image.fromarray((a * 255).astype(np.uint8)).save(OUT + "T_SealUI_Operation%s.png" % who)
