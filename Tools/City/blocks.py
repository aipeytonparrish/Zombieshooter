# The city's houses, street furniture and small things, built here and written as game meshes.
#   blender -b --factory-startup --python Tools/City/blocks.py -- [name ...] [shot]    ->  Saved/Blender/City/<name>.fbx, and Tools/City/blocks.json
# A house: its front looks along +x, as wide along y as plan.py's kit says, its roof at the kit's height, a parapet round it. Metres.
# Slots: Wall, Trim, Glass, Frame, Shutter, Cloth, Roof, Dark, Metal, Sign. Vertex colour: red = near the foot, green = soot and stain, blue = a number of its own.
import bpy, json, math, os, random, sys, zlib
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/City/"; os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, ROOT + "/Tools/City"); import plan  # noqa: E402
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; shot = "shot" in args; want = [a for a in args if a != "shot"]
SLOTS = ["Wall", "Trim", "Glass", "Frame", "Shutter", "Cloth", "Roof", "Dark", "Metal", "Sign"]
LOOK = [(.72, .66, .56), (.55, .53, .5), (.05, .07, .09), (.25, .2, .16), (.3, .42, .45), (.5, .2, .12), (.5, .46, .4), (.02, .02, .02), (.5, .52, .54), (.2, .35, .5)]


class M:
    def __init__(s): s.v, s.f, s.uv, s.sl, s.c = [], [], [], [], []

    def quad(s, a, b, c, d, slot, num=.5, uv=None, stain=0.0):
        """Four corners, seen from the side they turn left round on."""
        P = [np.array(p, float) for p in (a, b, c, d)]; n = np.cross(P[1] - P[0], P[2] - P[0]); ax = int(np.argmax(np.abs(n)))
        i = len(s.v); s.v += P; s.f.append((i, i + 1, i + 2, i + 3)); s.sl.append(SLOTS.index(slot))
        for k, p in enumerate(P):
            s.uv.append(uv[k] if uv else ((p[1], p[2]) if ax == 0 else (p[0], p[2]) if ax == 1 else (p[0], p[1])))
            s.c.append((max(0., min(1., 1 - p[2] / 1.1)), stain if np.isscalar(stain) else stain[k], num, 1))

    def box(s, x0, y0, z0, x1, y1, z1, slot, num=.5, skip="", stain=0.0):
        q = {"+x": ((x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)), "-x": ((x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)), "+y": ((x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)),
             "-y": ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)), "+z": ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)), "-z": ((x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0))}
        for k, p in q.items():
            if k not in skip.split(): s.quad(*p, slot, num, stain=stain)

    def rod(s, p, q, r, slot, n=6, num=.5, caps=True):
        p, q = np.array(p, float), np.array(q, float); d = (q - p) / np.linalg.norm(q - p); u = np.cross(d, (0, 0, 1.) if abs(d[2]) < .9 else (1., 0, 0)); u /= np.linalg.norm(u); w = np.cross(d, u)
        R = [r * (math.cos(2 * math.pi * k / n) * u + math.sin(2 * math.pi * k / n) * w) for k in range(n)]
        for k in range(n): s.quad(p + R[k], p + R[(k + 1) % n], q + R[(k + 1) % n], q + R[k], slot, num)
        if caps and n >= 6:
            for k in range(1, n - 1, 2):
                a, b, c = k, k + 1, min(k + 2, n - 1) if k + 2 <= n else k + 1
                s.quad(q + R[0], q + R[a], q + R[b], q + R[(b + 1) % n], slot, num); s.quad(p + R[0], p + R[(b + 1) % n], p + R[b], p + R[a], slot, num)

    def write(s, name):
        bpy.ops.wm.read_factory_settings(use_empty=True); V = np.array(s.v); F = np.array(s.f)
        me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in V * [1, -1, 1]], [], [tuple(f[::-1]) for f in F]); used = sorted(set(s.sl))
        for i in used: m = bpy.data.materials.new(SLOTS[i]); m.diffuse_color = (*LOOK[i], 1); me.materials.append(m)
        me.polygons.foreach_set("material_index", np.array([used.index(i) for i in s.sl], np.int32)); uv = np.array(s.uv).reshape(-1, 4, 2)[:, ::-1].reshape(-1, 2); co = np.array(s.c).reshape(-1, 4, 4)[:, ::-1].reshape(-1, 4)
        me.uv_layers.new(name="UV").data.foreach_set("uv", uv.astype(np.float32).ravel()); me.color_attributes.new("Col", "BYTE_COLOR", "CORNER").data.foreach_set("color", co.astype(np.float32).ravel())
        ob = bpy.data.objects.new("SM_" + name, me); bpy.context.scene.collection.objects.link(ob); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", colors_type="LINEAR", use_mesh_modifiers=False)
        print("MADE", name, len(F) * 2, "tris", [SLOTS[i] for i in used], flush=True)
        if shot: picture(name, V)


def picture(name, V):
    from mathutils import Vector
    sc = bpy.context.scene; sc.render.engine = "BLENDER_WORKBENCH"; sh = sc.display.shading; sh.light = "STUDIO"; sh.color_type = "MATERIAL"; sh.show_cavity = True; sh.show_shadows = True; sc.render.resolution_x, sc.render.resolution_y = 700, 620
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; R = float(max(np.ptp(V[:, 1]), V[:, 2].max())); H = float(V[:, 2].max())
    o = Vector((R * 1.75, R * .85, H * .75)); cam.location = o; cam.rotation_euler = (Vector((0, 0, H * .48)) - o).to_track_quat("-Z", "Y").to_euler(); cam.data.lens = 40; sc.render.filepath = OUT + name + ".png"; bpy.ops.render.render(write_still=True)


def wall(m, at, holes, W, H, z0=0.0, num=.5):
    """A wall W wide from z0 to H with holes (u0, u1, z0, z1) in it; at(u, z, d): the point u along it, d behind its face."""
    us = sorted({-W / 2, W / 2, *[h[0] for h in holes], *[h[1] for h in holes]}); zs = sorted({z0, H, *[h[2] for h in holes], *[h[3] for h in holes]})
    for a, b in zip(us, us[1:]):
        run = None
        for c, d in zip(zs, zs[1:]):
            inside = any(h[0] - 1e-6 <= a and b <= h[1] + 1e-6 and h[2] - 1e-6 <= c and d <= h[3] + 1e-6 for h in holes)
            if not inside: m.quad(at(a, c, 0), at(b, c, 0), at(b, d, 0), at(a, d, 0), "Wall", num, stain=[.9 if any(abs(h[2] - z) < .01 and h[0] - .01 <= u <= h[1] + .01 for h in holes) else .06 for u, z in ((a, c), (b, c), (b, d), (a, d))])


def hole(m, at, h, deep, slot="Trim"):
    a, b, c, d = h
    for P in ((at(a, c, 0), at(a, c, deep), at(a, d, deep), at(a, d, 0)), (at(b, c, deep), at(b, c, 0), at(b, d, 0), at(b, d, deep)), (at(a, d, 0), at(a, d, deep), at(b, d, deep), at(b, d, 0)), (at(a, c, deep), at(a, c, 0), at(b, c, 0), at(b, c, deep))): m.quad(*P, slot)


def bx(m, at, u0, u1, z0, z1, d0, d1, slot, num=.5, skip=""):
    """A box against the wall: from d0 behind its face to d1 (negative: standing out)."""
    p, q = np.array(at(u0, z0, d0)), np.array(at(u1, z1, d1)); m.box(*np.minimum(p, q), *np.maximum(p, q), slot, num, skip)


def window(m, at, h, R, kind):
    a, b, c, d = h; w = b - a; hole(m, at, h, .2); num = R.random()
    if kind == "shut": bx(m, at, a, b, c, d, .14, .10, "Shutter", num); [bx(m, at, a + .03, b - .03, z, z + .03, .10, .085, "Shutter", num) for z in np.arange(c + .08, d - .05, .12)]
    else:
        m.quad(at(a, c, .17), at(b, c, .17), at(b, d, .17), at(a, d, .17), "Glass", num)
        n = 2 if w < 1.7 else 3
        for k in range(n + 1): u = a + (w - .05) * k / n; bx(m, at, u, u + .05, c, d, .17, .12, "Frame", num)
        for z in (c, d - .05, c + (d - c) * .68): bx(m, at, a, b, z, z + .05, .17, .125, "Frame", num)
        if kind == "bars":
            for u in np.arange(a + .1, b - .04, .14): m.rod(at(u, c, .03), at(u, d, .03), .009, "Metal", 4, caps=False)
            for z in (c + .2, (c + d) / 2, d - .2): m.rod(at(a, z, .03), at(b, z, .03), .011, "Metal", 4, caps=False)
        if kind == "curtain": k = a + w * R.uniform(.3, .7); m.quad(at(a + .03, c + .03, .165), at(k, c + .03, .165), at(k, d - .03, .165), at(a + .03, d - .03, .165), "Cloth", num)
    bx(m, at, a - .08, b + .08, c - .07, c, .02, -.09, "Trim")
    if R.random() < .5: bx(m, at, a - .1, b + .1, d, d + .09, .02, -.16, "Trim")


def unit(m, at, u, z, R):
    """An air conditioner on its two brackets, a pipe going in."""
    bx(m, at, u - .4, u + .4, z, z + .55, -.08, -.38, "Metal", .8); o = at(u - .1, z + .28, -.385); c = np.array(o); n = np.array(at(0, 0, -1.)) - np.array(at(0, 0, 0.)); t = np.array(at(1., 0, 0)) - np.array(at(0, 0, 0))
    P = [c + .21 * (math.cos(k * math.pi / 6) * t + math.sin(k * math.pi / 6) * np.array((0, 0, 1.))) for k in range(12)]
    for k in range(1, 11, 2): m.quad(P[0], P[k], P[k + 1], P[(k + 2) % 12], "Dark")
    for s_ in (-.3, .3): bx(m, at, u + s_ - .02, u + s_ + .02, z - .05, z, 0, -.4, "Metal", .3)
    m.rod(at(u + .42, z + .2, -.1), at(u + .55, z + .2, -.02), .02, "Cloth", 4, caps=False); m.rod(at(u + .55, z + .2, -.02), at(u + .55, z - 1.1, -.02), .02, "Cloth", 4, caps=False)


def balcony(m, at, u0, u1, z, R):
    out = -1.05; bx(m, at, u0, u1, z - .14, z, 0, out, "Trim"); k = R.random()
    if k < .45: bx(m, at, u0, u1, z, z + .95, out + .09, out, "Wall"); bx(m, at, u0, u0 + .09, z, z + .95, 0, out, "Wall"); bx(m, at, u1 - .09, u1, z, z + .95, 0, out, "Wall"); bx(m, at, u0 - .03, u1 + .03, z + .95, z + 1.0, out + .12, out - .03, "Trim")
    else:
        for u in np.arange(u0 + .04, u1, .13): m.rod(at(u, z, out + .04), at(u, z + .98, out + .04), .011, "Metal", 4, k, False)
        for u in (u0 + .03, u1 - .03):
            m.rod(at(u, z + .98, 0), at(u, z + .98, out + .04), .02, "Metal", 4, k, False)
            for d in np.arange(.16, 1.0, .14): m.rod(at(u, z, -d), at(u, z + .98, -d), .011, "Metal", 4, k, False)
        m.rod(at(u0, z + .98, out + .04), at(u1, z + .98, out + .04), .022, "Metal", 5, k, False)
    if R.random() < .5:      # washing on a line
        m.rod(at(u0, z + 2.0, out + .1), at(u1, z + 2.0, out + .1), .006, "Metal", 4, caps=False); u = u0 + .15
        while u < u1 - .5: w = R.uniform(.35, .75); h = R.uniform(.5, .95); m.quad(at(u, z + 2 - h, out + .12), at(u + w, z + 2 - h, out + .08), at(u + w, z + 2, out + .1), at(u, z + 2, out + .1), "Cloth", R.random()); m.quad(at(u + w, z + 2 - h, out + .08), at(u, z + 2 - h, out + .12), at(u, z + 2, out + .1), at(u + w, z + 2, out + .1), "Cloth", R.random()); u += w + R.uniform(.05, .3)


def shop(m, at, h, R, shut=False):
    """A shop's front: the roller down, half down, or open on a dark room with shelves."""
    # (shut: round the corner from another shop. Their rooms would lie in one another, and a man walked out of one through the other's back wall into the empty house.)
    a, b, c, d = h; num = R.random(); k = R.random(); hole(m, at, h, .3); down = c if shut or k < .38 else d - .45 if k < .9 else c + (d - c) * .5
    bx(m, at, a, b, d - .32, d, .3, .02, "Shutter", num)
    for z in np.arange(down, d - .3, .11): m.quad(at(a, z, .17), at(b, z, .17), at(b, z + .055, .13), at(a, z + .055, .13), "Shutter", num); m.quad(at(a, z + .055, .13), at(b, z + .055, .13), at(b, z + .11, .17), at(a, z + .11, .17), "Shutter", num)
    if down > c + .1:
        D = 2.9; W_ = at
        m.quad(W_(a, c, D), W_(b, c, D), W_(b, d, D), W_(a, d, D), "Trim", num, stain=.45); m.quad(W_(a, c, .3), W_(b, c, .3), W_(b, c, D), W_(a, c, D), "Trim", num, stain=.4); m.quad(W_(a, d, D), W_(b, d, D), W_(b, d, .3), W_(a, d, .3), "Trim", num)
        m.quad(W_(a, c, .3), W_(a, c, D), W_(a, d, D), W_(a, d, .3), "Trim", num); m.quad(W_(b, c, D), W_(b, c, .3), W_(b, d, .3), W_(b, d, D), "Trim", num)
        for z in (.45, .95, 1.45, 1.95):
            bx(m, at, a + .05, b - .05, c + z, c + z + .03, D, D - .38, "Frame", num); u = a + .1
            while u < b - .3: w = R.uniform(.1, .34); bx(m, at, u, u + w, c + z + .03, c + z + .03 + R.uniform(.14, .38), D - .05, D - .32, R.choice(("Sign", "Cloth", "Sign", "Metal")), R.random(), "-z"); u += w + R.uniform(.01, .07)
        bx(m, at, a + .1, a + (b - a) * .62, c, c + .92, 1.5, 1.0, "Frame", num)
    bx(m, at, a - .12, b + .12, d + .1, d + .72, 0, -.1, "Sign", num); 
    for z in (d + .08, d + .72): bx(m, at, a - .15, b + .15, z, z + .035, 0, -.14, "Metal", .3)
    if R.random() < .55:      # an awning
        o = R.uniform(1.1, 1.7); z = d + .05; n = max(4, int((b - a) / .35)); num = R.random()
        for i in range(n):
            u0, u1 = a - .1 + (b - a + .2) * i / n, a - .1 + (b - a + .2) * (i + 1) / n; k2 = (num + .45 * (i % 2)) % 1
            A, B, C, E = at(u0, z, -.1), at(u1, z, -.1), at(u1, z - .5, -o), at(u0, z - .5, -o); m.quad(E, C, B, A, "Cloth", k2); m.quad(A, B, C, E, "Cloth", k2); F_, G_ = at(u1, z - .72, -o), at(u0, z - .72, -o); m.quad(G_, F_, C, E, "Cloth", k2); m.quad(E, C, F_, G_, "Cloth", k2)
        for u in (a, b): m.rod(at(u, z - .5, -o + .03), at(u, z - .95, 0), .016, "Metal", 4, caps=False)


def house(name, w, d, h, tall, corner=False):
    """w along the street, d deep, its roof at h. tall: how high a storey is (the ground floor takes what is over)."""
    R = random.Random(zlib.crc32(name.encode())); m = M(); n = int(round((h - 3.6) / tall)); g = h - n * tall; par = .95 if R.random() < .8 else .72; nests = []; num = R.random()
    F = {"front": (lambda u, z, e: (d / 2 - e, u, z), w), "back": (lambda u, z, e: (-d / 2 + e, -u, z), w), "left": (lambda u, z, e: (-u, w / 2 - e, z), d), "right": (lambda u, z, e: (u, -w / 2 + e, z), d)}
    faces = ["front"] + (["right"] if corner else [])      # (a corner house has two fronts; plan.py turns it so that they look on the two streets)
    for fc, (at, W) in F.items():
        holes, todo = [], []; main = fc in faces
        if main:
            bays = max(2, int(round(W / 3.3))); bw = W / bays; door = R.randrange(bays) if fc == "front" else -1
            for b in range(bays):
                u = -W / 2 + bw * (b + .5)
                if b == door: q = (u - .55, u + .55, 0, 2.25); holes.append(q); todo.append(("door", q))
                else: q = (u - bw / 2 + .28, u + bw / 2 - .28, .12, min(g - .95, 2.75)); holes.append(q); todo.append(("shop", q))
            style = R.choice(("pair", "wide", "tall", "balc")); nest = {R.randrange(bays), R.randrange(bays)} if fc == "front" and n > 1 else set()
            for f in range(n):
                z = g + f * tall
                for b in range(bays):
                    u = -W / 2 + bw * (b + .5)
                    if f == n - 1 - (b % 2) and b in nest and f >= 1:
                        q = (u - .75, u + .75, z + .88, z + 2.3); holes.append(q); todo.append(("nest", q)); nests.append([round(d / 2 - 1.15, 3), round(u, 3), round(z, 3)]); continue
                    balc = (style == "balc" and b % 2 == f % 2) or R.random() < .1
                    ww, z0, z1 = (1.25, 0.02, 2.25) if balc else {"pair": (1.15, .95, 2.35), "wide": (1.9, .95, 2.3), "tall": (.95, .6, 2.45), "balc": (1.3, .95, 2.35)}[style]; ww = min(ww, bw - .5)
                    q = (u - ww / 2, u + ww / 2, z + z0, z + z1); holes.append(q); todo.append(("balc" if balc else "win", q))
        else:
            for f in range(0, n + 1):
                z = g + (f - 1) * tall if f else 0
                for u in np.arange(-W / 2 + 1.8, W / 2 - 1.2, 3.4):
                    if R.random() < (.5 if f else .15): s_ = R.choice((.7, .9, 1.1)); q = (u - s_ / 2, u + s_ / 2, z + 1.1, z + 2.2); holes.append(q); todo.append(("win", q))
        wall(m, at, holes, W, h + par, -.2, num)
        for kind, q in todo:
            uc = (q[0] + q[1]) / 2
            if kind == "shop": shop(m, at, q, R, corner and fc == "right" and q[1] > W / 2 - bw)
            elif kind == "door":
                hole(m, at, q, .25); m.quad(at(q[0], 0, .25), at(q[1], 0, .25), at(q[1], q[3], .25), at(q[0], q[3], .25), "Shutter", R.random()); bx(m, at, uc - .01, uc + .01, 0, q[3], .25, .235, "Dark"); bx(m, at, q[0] - .14, q[1] + .14, q[3], q[3] + .12, 0, -.55, "Trim")
                for z in (.5, 1.2, 1.9): bx(m, at, q[0] + .08, uc - .08, z - .22, z + .22, .25, .225, "Shutter", .5); bx(m, at, uc + .08, q[1] - .08, z - .22, z + .22, .25, .225, "Shutter", .5)
            elif kind == "nest":      # an open window with a bare room behind it: room for a man with a rifle
                a, b, c, e = q; hole(m, at, q, .2); fl = c - .88; A, B, D = a - .7, b + .7, 3.0; T = fl + 2.75
                for P in ((at(A, fl, .2), at(B, fl, .2), at(B, fl, D), at(A, fl, D)), ): m.quad(*P, "Trim", stain=.5)
                m.quad(at(A, T, D), at(B, T, D), at(B, T, .2), at(A, T, .2), "Trim", stain=.5); m.quad(at(A, fl, D), at(B, fl, D), at(B, T, D), at(A, T, D), "Wall", num, stain=.5); m.quad(at(A, fl, .2), at(A, fl, D), at(A, T, D), at(A, T, .2), "Wall", num, stain=.5); m.quad(at(B, fl, D), at(B, fl, .2), at(B, T, .2), at(B, T, D), "Wall", num, stain=.5)
                for P in ((A, a, fl, T), (b, B, fl, T), (a, b, fl, c), (a, b, e, T)): m.quad(at(P[1], P[2], .2), at(P[0], P[2], .2), at(P[0], P[3], .2), at(P[1], P[3], .2), "Wall", num, stain=.5)
                bx(m, at, a - .08, b + .08, c - .07, c, .02, -.09, "Trim"); x = a + .22; m.quad(at(a, c, .1), at(x, c, .1), at(x, e, .1), at(a, e, .1), "Cloth", num); m.quad(at(x, c, .1), at(a, c, .1), at(a, e, .1), at(x, e, .1), "Cloth", num)
            else:
                window(m, at, q, R, "clear" if kind == "balc" else R.choice(("clear", "clear", "curtain", "curtain", "bars" if q[2] < 7 else "clear", "shut")))
                if kind == "balc": balcony(m, at, q[0] - .55, q[1] + .55, q[2] - .02, R)
                elif main and R.random() < .3: unit(m, at, uc, q[2] - .82, R)
        if main:
            bx(m, at, -W / 2, W / 2, g - .12, g + .06, 0, -.1, "Trim"); bx(m, at, -W / 2, W / 2, h + par, h + par + .07, .24, -.07, "Trim"); u = W / 2 - .16; m.rod(at(u, .2, -.06), at(u, h, -.06), .045, "Metal", 6, caps=False)
            if R.random() < .6:
                for k in range(R.randint(2, 4)): z = R.uniform(3.1, 4.2); m.rod(at(-W / 2, z, -.05), at(W / 2, z + R.uniform(-.3, .3), -.05), .013, "Dark", 4, caps=False)
        else: bx(m, at, -W / 2, W / 2, h + par, h + par + .07, .24, -.02, "Trim")
    # ---- the roof
    m.quad((-d / 2, -w / 2, h), (d / 2, -w / 2, h), (d / 2, w / 2, h), (-d / 2, w / 2, h), "Roof", num); t = .2
    for P in (((d / 2 - t, w / 2, h), (d / 2 - t, -w / 2, h), (d / 2 - t, -w / 2, h + par), (d / 2 - t, w / 2, h + par)), ((-d / 2 + t, -w / 2, h), (-d / 2 + t, w / 2, h), (-d / 2 + t, w / 2, h + par), (-d / 2 + t, -w / 2, h + par)),
              ((d / 2, w / 2 - t, h), (-d / 2, w / 2 - t, h), (-d / 2, w / 2 - t, h + par), (d / 2, w / 2 - t, h + par))[::-1], ((d / 2, -w / 2 + t, h), (-d / 2, -w / 2 + t, h), (-d / 2, -w / 2 + t, h + par), (d / 2, -w / 2 + t, h + par))): m.quad(*P, "Wall", num, stain=.3)
    sx, sy = -d / 2 + 2.0, R.choice((-1, 1)) * (w / 2 - 1.9); m.box(sx - 1.5, sy - 1.3, h, sx + 1.5, sy + 1.3, h + 2.4, "Wall", num, "-z"); m.box(sx - 1.65, sy - 1.45, h + 2.4, sx + 1.65, sy + 1.45, h + 2.52, "Trim"); m.box(sx + 1.5, sy - .45, h + .05, sx + 1.53, sy + .45, h + 2.05, "Shutter", R.random())
    for k in range(R.randint(1, 3)):      # water tanks on their frames
        x, y = -d / 2 + 1.2 + R.random() * 3, -sy * R.uniform(.3, .85) + k * .0; z = h + .7; y = max(-w / 2 + 1, min(w / 2 - 1, y + k * 1.5)); m.rod((x, y, z), (x, y, z + 1.25), .52, R.choice(("Metal", "Sign", "Dark")), 14, R.random()); m.rod((x, y, z + 1.25), (x, y, z + 1.36), .2, "Dark", 8)
        for a in (-.4, .4):
            for b in (-.4, .4): m.rod((x + a, y + b, h), (x + a, y + b, z), .025, "Metal", 4, .2, False)
    for k in range(R.randint(0, 3)): x, y = R.uniform(-1, d / 2 - 2), R.uniform(-w / 2 + 1, w / 2 - 1); m.rod((x, y, h), (x, y, h + R.uniform(1.6, 3.4)), .018, "Metal", 4, .3, False)
    for k in range(R.randint(1, 4)): x, y = R.uniform(-d / 2 + 1, d / 2 - 2.6), R.uniform(-w / 2 + 1, w / 2 - 1); a, b, c = R.uniform(.2, .6), R.uniform(.2, .6), R.uniform(.2, .6); m.box(x - a, y - b, h, x + a, y + b, h + c, R.choice(("Trim", "Metal", "Frame")), R.random(), "-z")
    m.write(name); return dict(nests=nests, parapet=par, storeys=n + 1)


def small(name):
    m = M(); R = random.Random(zlib.crc32(name.encode()))
    if name == "slab": m.box(-.5, -.5, -.02, .5, .5, .15, "Trim", .5, "-z")
    elif name == "street": m.quad((-450, -450, 0), (450, -450, 0), (450, 450, 0), (-450, 450, 0), "Roof", 0)
    elif name == "phone": m.box(-.0045, -.036, -.075, .0045, .036, .075, "Dark"); m.box(.0045, -.033, -.07, .005, .033, .07, "Glass")
    elif name == "lamp":      # a street lamp, its arm over the road (+x)
        m.rod((0, 0, 0), (0, 0, 7.2), .07, "Metal", 8, .4); m.rod((0, 0, 7.1), (1.7, 0, 7.5), .04, "Metal", 6, .4); m.box(1.5, -.13, 7.42, 2.15, .13, 7.56, "Metal", .4); m.box(-.16, -.16, 0, .16, .16, .5, "Trim")
    elif name == "pole":      # a pole that carries too many wires
        m.rod((0, 0, 0), (0, 0, 8.2), .11, "Trim", 8)
        for z in (7.2, 7.8): m.box(-.05, -.95, z, .05, .95, z + .1, "Frame")
        for z in (7.3, 7.9):
            for y in (-.85, -.4, .4, .85): m.rod((0, y, z), (0, y, z + .17), .035, "Trim", 6)
        m.box(.1, -.3, 5.2, .55, .3, 6.1, "Metal", .3)
        for k in range(9): a = R.uniform(0, 6.28); m.rod((.12, 0, 6.2 + .1 * k), (.12 + .1 * math.cos(a), .25 * math.sin(a), 6.4 + .1 * k), .015, "Dark", 4, caps=False)
    elif name.startswith("wires"):      # 30 m of them along y, hanging
        for k, (x, z) in enumerate(((-.85, 7.5), (-.4, 7.5), (.4, 7.5), (.85, 7.5), (-.5, 8.1), (.5, 8.1), (.1, 6.3), (.14, 6.5), (.08, 6.1))):
            s_ = R.uniform(.5, 1.1); P = [(x, -15 + 30 * i / 10, z - s_ * (1 - ((i - 5) / 5) ** 2)) for i in range(11)]
            for p, q in zip(P, P[1:]): m.rod(p, q, .012, "Dark", 4, caps=False)
    elif name == "barrier": [m.quad(*q, "Trim", .5, stain=.3) for q in (((.3, -1, 0), (.3, 1, 0), (.12, 1, .35), (.12, -1, .35)), ((.12, -1, .35), (.12, 1, .35), (.08, 1, .85), (.08, -1, .85)), ((-.3, 1, 0), (-.3, -1, 0), (-.12, -1, .35), (-.12, 1, .35)), ((-.12, 1, .35), (-.12, -1, .35), (-.08, -1, .85), (-.08, 1, .85)), ((.08, -1, .85), (.08, 1, .85), (-.08, 1, .85), (-.08, -1, .85)), ((.3, 1, 0), (-.3, 1, 0), (-.08, 1, .85), (.08, 1, .85)), ((-.3, -1, 0), (.3, -1, 0), (.08, -1, .85), (-.08, -1, .85)))]
    elif name == "bomb":      # what lies in the road: a drum on its side half in a sack of rubble, a box of wires on it
        m.rod((0, -.45, .3), (0, .45, .3), .29, "Metal", 16, .9); [m.rod((0, y, .3), (0, y + .03, .3), .305, "Metal", 16, .2) for y in (-.2, .17)]
        m.box(-.14, -.16, .58, .14, .16, .72, "Frame", .5); m.box(-.1, -.12, .72, .1, .12, .725, "Sign", .1)
        for k in range(7): a = R.uniform(-.1, .1); m.rod((a, -.16, .66), (a + R.uniform(-.1, .1), -.44, .5 - .03 * k), .006, "Sign", 4, k / 7, False)
        for k in range(26): x, y, s_ = R.uniform(-.75, .75), R.uniform(-.8, .8), R.uniform(.04, .13); m.box(x - s_, y - s_, 0, x + s_, y + s_ * .7, s_ * R.uniform(.6, 1.5), "Trim", R.random(), "-z", .4)
    m.write(name); return {}


J = ROOT + "/Tools/City/blocks.json"; info = json.load(open(J)) if os.path.exists(J) else {}
for city, kit in list(plan.KITS.items()):
    for nm, w, d, h in kit + plan.CORNER[city]:
        if not want or nm in want: info[nm] = house(nm, w, d, h, 3.2 if city == "city" else 3.4, nm.startswith(("k", "gk")))
for nm in ("slab", "street", "phone", "lamp", "pole", "wires", "barrier", "bomb"):
    if not want or nm in want: small(nm)
json.dump(info, open(J, "w"), indent=1, sort_keys=True)
