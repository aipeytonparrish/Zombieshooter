"""Takes a Meshy .glb apart into the files the Blender steps read: <name>.png (colour), <name>_normal.png,
<name>_metallic.png, <name>_roughness.png beside the model.

  python -I Tools/Seal/glb_extract.py <file.glb> [more.glb ...]   (needs Pillow)
glTF packs roughness in green and metal in blue of one picture.
"""
import io
import json
import os
import struct
import sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

Image.MAX_IMAGE_PIXELS = None


def one(path):
    d = open(path, "rb").read()
    n = struct.unpack("<I", d[12:16])[0]
    j = json.loads(d[20:20 + n])
    blob = 20 + n + 8
    m = j["materials"][0]
    pbr = m.get("pbrMetallicRoughness", {})
    base = os.path.splitext(path)[0]

    def pic(ref):
        if not ref:
            return None
        im = j["images"][j["textures"][ref["index"]]["source"]]
        v = j["bufferViews"][im["bufferView"]]
        o = blob + v.get("byteOffset", 0)
        return Image.open(io.BytesIO(d[o:o + v["byteLength"]]))
    done = []
    c = pic(pbr.get("baseColorTexture"))
    if c:
        c.convert("RGB").save(base + ".png", compress_level=1); done.append("colour %d" % c.width)
    nm = pic(m.get("normalTexture"))
    if nm:
        nm.convert("RGB").save(base + "_normal.png", compress_level=1); done.append("normal %d" % nm.width)
    mr = pic(pbr.get("metallicRoughnessTexture"))
    if mr:
        _, g, b = mr.convert("RGB").split()
        g.save(base + "_roughness.png", compress_level=1); b.save(base + "_metallic.png", compress_level=1)
        done.append("rough/metal %d" % mr.width)
    return "%s: %s" % (os.path.basename(path), ", ".join(done))


if __name__ == "__main__":
    with ThreadPoolExecutor(4) as ex:
        for line in ex.map(one, sys.argv[1:]):
            print(line, flush=True)
