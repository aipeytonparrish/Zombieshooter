"""The start-up picture and the program's icon, out of one of the game's own menu pictures and our emblem.
    python -I Tools/Package/splash.py <menu picture without its text> <emblem png>"""
import os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
F = "C:/Program Files/Epic Games/UE_5.8/Engine/Content/Slate/Fonts/"
im = Image.open(sys.argv[1]).convert("RGB"); im = im.resize((1280, 720), Image.LANCZOS)
sh = Image.new("L", (1280, 1)); sh.putdata([int(235 * max(0, 1 - x / 760) ** 0.8) for x in range(1280)]); sh = sh.resize((1280, 720))
im.paste(Image.new("RGB", im.size, (9, 11, 13)), mask=sh); im = im.crop((0, 90, 1280, 630)).resize((960, 405), Image.LANCZOS)
d = ImageDraw.Draw(im); d.text((52, 128), "KESTREL", font=ImageFont.truetype(F + "Roboto-BoldCondensed.ttf", 92), fill=(236, 233, 224))
x = 88; f = ImageFont.truetype(F + "Roboto-Medium.ttf", 13); d.rectangle((55, 239, 76, 240), fill=(214, 170, 96))
for c in "NAVY SEALS  /  TASK UNIT KESTREL": d.text((x, 232), c, font=f, fill=(205, 201, 190)); x += d.textlength(c, font=f) + 3.2
for n in ("Splash", "EdSplash"): im.save(os.path.join(ROOT, "Content", "Splash", n + ".png"))
e = Image.open(sys.argv[2]).convert("RGBA"); e = e.crop(e.getchannel("A").getbbox() or (0, 0) + e.size)
ic = Image.new("RGBA", (256, 256), (16, 19, 22, 255)); k = 216 / max(e.size); e = e.resize((int(e.width * k), int(e.height * k)), Image.LANCZOS)
ic.alpha_composite(e, ((256 - e.width) // 2, (256 - e.height) // 2)); os.makedirs(os.path.join(ROOT, "Build", "Windows"), exist_ok=True)
ic.save(os.path.join(ROOT, "Build", "Windows", "Application.ico"), sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)]); ic.save(sys.argv[3])
