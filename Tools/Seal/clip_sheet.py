# One picture of many clips: a row of ten moments each.   python clip_sheet.py out.jpg Name Name ...
import sys, os
from PIL import Image, ImageDraw
D = "Saved/Blender/SealAnims/sheet/A_ZS_Seal_%s_%02d.png"; rows = []
for n in sys.argv[2:]:
    ims = [Image.open(D % (n, i)).convert("RGB") for i in range(10) if os.path.exists(D % (n, i))]
    if not ims: print("none", n); continue
    h = 210; ims = [i.resize((int(i.width * h / i.height), h)) for i in ims]; r = Image.new("RGB", (sum(i.width for i in ims), h)); x = 0
    for i in ims: r.paste(i.point(lambda v: min(255, int(v * 1.5))), (x, 0)); x += i.width
    ImageDraw.Draw(r).text((6, 6), n, fill=(255, 255, 0)); rows.append(r)
s = Image.new("RGB", (max(r.width for r in rows), 210 * len(rows)))
for i, r in enumerate(rows): s.paste(r, (0, 210 * i))
s.save(sys.argv[1], quality=85)
