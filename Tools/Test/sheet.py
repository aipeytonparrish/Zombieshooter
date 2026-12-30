"""One picture sheet of a test run's screenshots: python sheet.py <folder> [columns] [width of each] [first] [count] -> <folder>/_sheet.jpg"""
import sys, os
from PIL import Image
d = sys.argv[1]; c = int(sys.argv[2]) if len(sys.argv) > 2 else 2; w = int(sys.argv[3]) if len(sys.argv) > 3 else 960
f = sorted(x for x in os.listdir(d) if x.endswith(".png")); a = int(sys.argv[4]) if len(sys.argv) > 4 else 0; f = f[a:a + (int(sys.argv[5]) if len(sys.argv) > 5 else 99)]
ims = [Image.open(os.path.join(d, x)).convert("RGB") for x in f]; h = int(w * ims[0].height / ims[0].width)
s = Image.new("RGB", (c * w, h * ((len(ims) + c - 1) // c)))
for i, m in enumerate(ims): s.paste(m.resize((w, h), Image.LANCZOS), (i % c * w, i // c * h))
s.save(os.path.join(d, "_sheet.jpg"), quality=88); print(len(ims), s.size)
