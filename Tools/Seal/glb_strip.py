"""Writes a copy of a .glb without its pictures (<name>_bare.glb): rigs and clips from Meshy carry the character's 8K
textures every time, which Blender spends a minute decoding.   python -I glb_strip.py <file.glb> ..."""
import json
import struct
import sys


def strip(path):
    d = open(path, "rb").read()
    n = struct.unpack("<I", d[12:16])[0]
    j = json.loads(d[20:20 + n])
    blob = d[20 + n + 8:]
    drop = {im["bufferView"] for im in j.get("images", []) if "bufferView" in im}
    out = bytearray(); remap = {}; views = []
    for i, v in enumerate(j["bufferViews"]):
        if i in drop:
            continue
        o = v.get("byteOffset", 0)
        while len(out) % 4:
            out.append(0)
        nv = dict(v); nv["byteOffset"] = len(out)
        out += blob[o:o + v["byteLength"]]
        remap[i] = len(views); views.append(nv)
    j["bufferViews"] = views
    for a in j["accessors"]:
        if "bufferView" in a:
            a["bufferView"] = remap[a["bufferView"]]
    for k in ("images", "textures", "samplers"):
        j.pop(k, None)
    j["materials"] = [{"name": m.get("name", "m")} for m in j.get("materials", [])]
    while len(out) % 4:
        out.append(0)
    j["buffers"] = [{"byteLength": len(out)}]
    s = json.dumps(j, separators=(",", ":")).encode()
    s += b" " * (-len(s) % 4)
    dst = path[:-4] + "_bare.glb"
    with open(dst, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(s) + 8 + len(out)))
        f.write(struct.pack("<I4s", len(s), b"JSON") + s)
        f.write(struct.pack("<I4s", len(out), b"BIN\0") + out)
    print(dst, len(d) >> 20, "->", (28 + len(s) + len(out)) >> 20, "MB")


for p in sys.argv[1:]:
    strip(p)
