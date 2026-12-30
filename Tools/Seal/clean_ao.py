# Cleans the maps of rebake_ao.py: the pixels along the edge of each patch came out black and showed as cracks along the
# seams of his jacket. Thin dark lines go, folds stay, and nothing is darker than about a quarter.
#   python Tools/Seal/clean_ao.py <folder of rebake_ao.py>      then  sh Tools/Seal/import.sh ao
import glob, os, sys
from PIL import Image, ImageFilter
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
for f in sorted(glob.glob(sys.argv[1] + "/*_AO.png")):
    name = os.path.basename(f)[:-7]
    im = Image.open(f).convert("L").filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(1.2))
    im.point(lambda v: int(70 + v * 185 / 255)).save(f"{ROOT}/Saved/Blender/Meshy/{name}/{name}_AO.png")
    print(name)
