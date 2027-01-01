"""A body's file, made to the standard before it goes into the game: the armature it hangs from is called `root`, always.

Blender writes the armature object itself as the first bone. Called "Armature" the engine throws it away (a body with NO root: its
hips are then pinned at standing height, and he floats as soon as he walks or crouches); called "root_001" (Blender's own name for a
second "root" in one scene) it matches nothing in any clip. Only that one name is changed: the shapes and weights are not touched.

  python fbx_root.py [--fix] file.fbx ...          (without --fix it only says what it finds; exit 1 if any is wrong)
  import fbx_root; fbx_root.fix("body.fbx")        (what the importers call: True when the file is right afterwards)
"""
import struct
import sys

GOOD = "root"


class Bad(Exception): pass


def _read(d):
    """Every record: where its three size fields are, its name, its first properties (strings and whole numbers) and its parent."""
    if d[:20] != b"Kaydara FBX Binary  ": raise Bad("not a binary FBX")
    ver = struct.unpack_from("<I", d, 23)[0]; wide = ver >= 7500; fmt, step = ("<QQQ", 24) if wide else ("<III", 12); out = []

    def walk(at, end, parent):
        while at < end:
            stop, n_prop, len_prop = struct.unpack_from(fmt, d, at)
            if stop == 0: return at + step + 1
            ln = d[at + step]; name = d[at + step + 1:at + step + 1 + ln].decode("latin1"); p = at + step + 1 + ln; start = p; props = []
            for _ in range(n_prop):
                t = chr(d[p]); p += 1
                if t in "SR":
                    n = struct.unpack_from("<I", d, p)[0]; props.append((t, d[p + 4:p + 4 + n] if n < 4096 else b"", p)); p += 4 + n
                elif t in "YCBIFDL":
                    size = {"Y": 2, "C": 1, "B": 1, "I": 4, "F": 4, "D": 8, "L": 8}[t]
                    props.append((t, struct.unpack_from("<q", d, p)[0] if t == "L" else None, p)); p += size
                elif t in "fdlibc":
                    ln_, enc, comp = struct.unpack_from("<III", d, p); size = comp if enc else ln_ * {"f": 4, "d": 8, "l": 8, "i": 4, "b": 1, "c": 1}[t]; props.append((t, None, p)); p += 12 + size
                else: raise Bad("unknown property " + t)
            if p != start + len_prop: raise Bad("a record does not add up")
            i = len(out); out.append(dict(at=at, stop=stop, name=name, props=props, parent=parent))
            if p < stop: walk(p, stop, i)
            at = stop
        return at
    foot = walk(27, len(d), -1)
    return out, foot, wide, ver


def armatures(d):
    """The armature objects: [(their name, [their strings to change])], only those a bone hangs from."""
    recs, foot, wide, ver = _read(d); model, attr, link = {}, {}, []
    for r in recs:
        up = recs[r["parent"]]["name"] if r["parent"] >= 0 else ""
        if up == "Objects" and r["name"] in ("Model", "NodeAttribute") and len(r["props"]) >= 3:
            (model if r["name"] == "Model" else attr)[r["props"][0][1]] = (r["props"][1][1].split(b"\0\1")[0].decode("latin1"), r["props"][2][1].decode("latin1"), r["props"][1][2], recs.index(r) if False else r)
        elif up == "Connections" and r["name"] == "C" and len(r["props"]) >= 3: link.append((r["props"][1][1], r["props"][2][1]))
    found = []
    for i, (name, kind, at, r) in model.items():
        if kind != "Null" or not any(b == i and a in model and model[a][1] in ("LimbNode", "Root") for a, b in link): continue
        found.append((name, [(at, r)] + [(attr[a][2], attr[a][3]) for a, b in link if b == i and a in attr]))
    return found, recs, foot, wide, ver


def look(path):
    """'' when the file is right, else what is wrong with it."""
    with open(path, "rb") as f: d = f.read()
    found = armatures(d)[0]
    if len(found) != 1: return "%d armatures" % len(found)
    return "" if found[0][0] == GOOD else "its armature is called %s, not %s" % (found[0][0], GOOD)


def fix(path, put=None):
    with open(path, "rb") as f: d = f.read()
    found, recs, foot, wide, ver = armatures(d)
    if len(found) != 1: raise Bad("%s: %d armatures" % (path, len(found)))
    if found[0][0] == GOOD:
        if put:
            with open(put, "wb") as f: f.write(d)
        return True
    edits = []      # (where, how many bytes go, what comes)
    for at, r in found[0][1]:
        n = struct.unpack_from("<I", d, at)[0]; old = d[at + 4:at + 4 + n]; name, tail = old.split(b"\0\1") if b"\0\1" in old else (old, None)
        new = GOOD.encode() + (b"\0\1" + tail if tail is not None else b""); edits.append((at, 4 + n, struct.pack("<I", len(new)) + new, r))
    b = bytearray(d); f3 = "<QQQ" if wide else "<III"
    shift = lambda pos: sum(len(new) - gone for at, gone, new, _ in edits if at < pos)
    for r in recs:
        stop, n_prop, len_prop = struct.unpack_from(f3, d, r["at"]); own = sum(len(new) - gone for _, gone, new, q in edits if q is r)
        struct.pack_into(f3, b, r["at"], stop + shift(stop), n_prop, len_prop + own)
    for at, gone, new, _ in sorted(edits, key=lambda e: -e[0]): b[at:at + gone] = new
    foot += shift(foot); tail = bytes(b[foot:])      # (the footer: a 16-byte mark, four zeros, zeros up to a multiple of 16, the version, 120 zeros, a last mark)
    if len(tail) >= 16 + 4 + 4 + 120 + 16:
        head = bytes(b[:foot]) + tail[:20]; pad = (16 - len(head) % 16) or 16; b = head + b"\0" * pad + tail[-140:]
    b = bytes(b); again = armatures(b)[0]
    if [x[0] for x in again] != [GOOD]: raise Bad(path + ": could not be put right")
    with open(put or path, "wb") as f: f.write(b)
    return True


if __name__ == "__main__":
    do = "--fix" in sys.argv; bad = 0
    for f_ in [a for a in sys.argv[1:] if a != "--fix"]:
        try: w = look(f_)
        except Bad as e: w = str(e)
        if w and do: fix(f_); print("FIXED", f_, w)
        elif w: bad += 1; print("WRONG", f_, w)
    print("BODY FILES", "FAIL %d" % bad if bad else "PASS"); sys.exit(1 if bad else 0)
