# Where each gun's grip and handguard really are. The scans do not sit on their own centre line (the AK's wood is 1 cm to the left, the SVD's
# 1 cm to the right), so a hand closed round a box on the centre line floats on one side and sinks in on the other. Reads the guns' models and
# writes the sides of "~Grip", "~Handguard" and "~Housing" in ZSGunSealParts.inl (the handguard's underside too). Then build.
#   blender -b --factory-startup --python Tools/Seal/hold_boxes.py [-- dry]
import bpy, re, sys, os, numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); INL = ROOT + "/Source/Zombieshooter/Private/Weapons/ZSGunSealParts.inl"
T = open(INL, encoding="utf-8").read(); num = lambda s: [float(x.strip().rstrip("f")) for x in s.split(",")]; f1 = lambda v: ("%.1f" % v).replace("-0.0", "0.0") + "f"
for g in re.findall(r"ZS_GUN_BEGIN\((\w+)\)", T):
    src = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/SM_ZS_%s.fbx" % (g, g)
    if not os.path.exists(src): continue
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=src); V, F, k = [], [], 0
    for o in bpy.data.objects:
        if o.type != "MESH": continue
        M = np.array(o.matrix_world); c = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", c); c = (c.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]) * 100
        V += [Vector((-a[1], -a[0], a[2])) for a in c]; F += [tuple(i + k for i in p.vertices) for p in o.data.polygons]; k = len(V)      # (X to the muzzle, Y right, Z up: the game's)
    b = BVHTree.FromPolygons(V, F); hit = lambda p, d: b.ray_cast(Vector(p), Vector(d), 80)[0]
    for part in ("Grip", "Handguard", "Housing"):
        m = re.search(r'(ZS_GUN_PART\(%s, TEXT\("~%s"\)[^;\n]*?FVector\()([^)]*)(\), FVector\()([^)]*)\)' % (g, part), T)
        if not m: continue
        lo, hi = num(m.group(2)), num(m.group(4)); L, H, D = [], [], []; guard = part == "Handguard"
        for x in np.linspace(lo[0] + (hi[0] - lo[0]) * (.35 if guard else .3), lo[0] + (hi[0] - lo[0]) * (.8 if guard else .7), 14):
            for z in np.linspace(lo[2] + (hi[2] - lo[2]) * (.15 if guard else .25), lo[2] + (hi[2] - lo[2]) * (.75 if guard else .8), 9):
                a, c = hit((x, -30, z), (0, 1, 0)), hit((x, 30, z), (0, -1, 0))
                if a and c: L.append(a.y); H.append(c.y)
            if guard:
                d = hit((x, float(np.mean(L[-9:]) + np.mean(H[-9:])) / 2 if L else 0, lo[2] - 2.5), (0, 0, 1))
                if d: D.append(d.z)
        if not L: continue
        q = 15 if guard else 30; y0, y1 = np.percentile(L, q), np.percentile(H, 100 - q); nl, nh = [lo[0], y0, lo[2]], [hi[0], y1, hi[2]]
        if guard and D and abs(np.median(D) - lo[2]) < 2: nl[2] = float(np.median(D))
        print("BOX %-7s %-9s y %5.1f..%4.1f -> %5.1f..%4.1f   under %5.1f -> %5.1f" % (g, part, lo[1], hi[1], y0, y1, lo[2], nl[2]))
        T = T[:m.start()] + m.group(1) + ", ".join(map(f1, nl)) + m.group(3) + ", ".join(map(f1, nh)) + ")" + T[m.end():]
if "dry" not in sys.argv: open(INL, "w", encoding="utf-8", newline="\n").write(T)
