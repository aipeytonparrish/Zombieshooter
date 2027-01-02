"""Packs the pictures of the operator's bodies and gear for the kit material (import_kit.py): colour, normal, and one that holds
shade (R), roughness (G), metal (B) and what each spot is made of (A: 1 cloth that takes a camouflage, 0.5 skin, 0 the rest).

  python -I Tools/Seal/pack_kit.py [--masks] [SK_ZS_OpA ... g_helm_mich ...]   -> Saved/Blender/Seal/kit/T_<name>_{C,N,M}.png + kit.json
"""
import glob, json, os, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, ImageFilter
Image.MAX_IMAGE_PIXELS = None
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
OUT = ROOT + "/Saved/Blender/Seal/kit/"; os.makedirs(OUT, exist_ok=True)
SKIN = {"SK_ZS_OpC", "SK_ZS_OpE", "SK_ZS_OpG", "SK_ZS_OpI", "SK_ZS_OpL"}      # (bodies with bare arms or fingers)
MASKS = False
PLAIN = {"g_strap", "g_eye_dive", "g_eye_divemask", "g_eye_fullmask", "g_neck_shemagh", "g_eye_goggles", "g_eye_wrap", "g_head_comtac", "g_nvg_pvs15", "g_nvg_quad", "g_belt_dropleg", "g_head_comrail", "g_head_comover", "g_eye_wrapshort", "g_eye_gogglesmask", "g_face_mask", "g_hat_ghillie",
         "g_nvg_fusion", "g_nvg_mono", "g_ears_defend", "g_ears_defendrail", "g_ears_defendover", "g_eye_sport", "g_eye_sportshort", "g_eye_aviator", "g_eye_aviatorshort", "g_eye_glacier", "g_eye_glaciershort", "g_eye_turbo", "g_eye_turbomask", "g_face_mesh", "g_hol_leather", "g_hol_maglight", "g_helm_carbon", "g_helm_net"}      # (nothing on these takes a camouflage)


def g(path, n, d):
    if not os.path.exists(path): return np.full((n, n), d, np.float32)
    return np.asarray(Image.open(path).convert("L").resize((n, n), Image.BOX), np.float32) / 255


GLASS = {"g_eye_dive": 66, "g_eye_divemask": 66, "g_eye_fullmask": 72}
def one(name):
    body = name.startswith("SK_"); src = ROOT + ("/Saved/Blender/Meshy/%s/%s" % (name, name) if body else "/Saved/Blender/Seal/gear/" + name)
    c = Image.open(src + "_BaseColor.png").convert("RGB"); top = 8192 if body else 4096
    if c.width > top: c = c.resize((top, top), Image.BOX)
    if name in GLASS:      # (a diver's glass is dark: the picture it was made from had a white sky in it)
        w_ = np.asarray(Image.fromarray(((np.asarray(c, np.float32) @ np.array([.3, .59, .11], np.float32) > GLASS[name]) * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(2)), np.float32)[..., None] / 255
        c = Image.fromarray((np.asarray(c, np.float32) * (1 - w_) + np.array([13, 17, 20], np.float32) * w_).astype(np.uint8))
    im = Image.open(src + "_Normal.png")
    if not MASKS: c.save(OUT + "T_%s_C.png" % name, compress_level=1); im.convert("RGB").save(OUT + "T_%s_N.png" % name, compress_level=1)
    n = 2048; a = np.asarray(c.resize((n, n), Image.BOX), np.float32) / 255; mx, mn = a.max(2), a.min(2); sat = (mx - mn) / np.maximum(mx, 1e-3); lum = a @ np.array([.3, .59, .11], np.float32)
    lo, hi = (0.105, 0.15) if body else (0.13, 0.19); cloth = np.clip((lum - lo) / (hi - lo), 0, 1) * np.clip((0.24 - sat) / 0.08, 0, 1)
    if name in PLAIN: cloth[:] = 0
    m = np.where(cloth > 0.5, 1.0, 0.0)
    if name in SKIN:      # (OpI: his tan leather gloves are no skin)
        hue = np.degrees(np.arctan2(1.7320508 * (a[..., 1] - a[..., 2]), 2 * a[..., 0] - a[..., 1] - a[..., 2])) % 360; m[(hue > 4) & (hue < 34) & (sat > 0.26) & (sat < (0.46 if name == "SK_ZS_OpI" else 0.8)) & (lum > 0.08)] = 0.5
    k = Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(5))
    ch = [Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)) for x in (g(src + "_AO.png", n, 1), g(src + "_Roughness.png", n, .8), g(src + "_Metallic.png", n, 0))]
    Image.merge("RGBA", ch + [k]).save(OUT + "T_%s_M.png" % name, compress_level=1)
    on = np.asarray(k) > 200; info = {"cloth": float(np.median(lum[on])) if on.mean() > 0.02 else 0.3, "share": float(on.mean()), "other": float(np.median(lum[(~on) & (lum > 0.03)])) if ((~on) & (lum > 0.03)).any() else 0.2}
    print(name, c.width, im.width, info, flush=True); return name, info


if __name__ == "__main__":
    MASKS = "--masks" in sys.argv; names = [a for a in sys.argv[1:] if a[:2] != "--"] or [os.path.basename(p)[:-4] for p in glob.glob(ROOT + "/Saved/Blender/Seal/gear/g_*.fbx") if not p.endswith(("_l.fbx", "belt_slick.fbx", "belt_hip.fbx", "belt_sapper.fbx"))] + [os.path.basename(p) for p in glob.glob(ROOT + "/Saved/Blender/Meshy/SK_ZS_Op?")]
    f = OUT + "kit.json"; old = json.load(open(f)) if os.path.exists(f) else {}
    with ThreadPoolExecutor(5) as ex: old.update(dict(ex.map(one, names)))
    json.dump(old, open(f, "w"), indent=1)
