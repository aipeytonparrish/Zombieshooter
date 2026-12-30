# Round 7 (first person): the 1947 guns' magazines as parts of their own, so a reload in first person takes the old one out
# and the hand brings a new one (the guns are one mesh each: the hand went through the motions with nothing in it).
#   look:  each gun from its left and its right with a grid (5 cm lines, 10 cm heavy) -> Saved/Blender/Mags/<Gun>_look.png
#   build: the magazine's faces (BOXES, weapon space cm) split off the body, both cuts closed:
#          Saved/Blender/Mags/SM_ZS_<Gun>_NM.fbx (the body without it) and SM_ZS_<Gun>_Mag.fbx, and pictures of both.
#          The Garand has no magazine: its en-bloc clip of eight is modelled (SM_ZS_Garand_Mag.fbx), the body is untouched.
# Run: blender -b --factory-startup --python Tools/Blender/gun_mag_prep.py -- look|build [Gun ...]
import bpy, bmesh, sys, os, math, json
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
MESHY = ROOT + "/Saved/Blender/Meshy/"
OUT = ROOT + "/Saved/Blender/Mags/"
os.makedirs(OUT, exist_ok=True)
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
MODE = argv[0] if argv else "look"
BODY = {"Thompson": "_Bare", "BAR": "_Bare", "MP40": "_Bare", "MG42": "_Bare", "Garand": "_Bare6", "G41": "_Bare6", "G41B": "_Bare6"}
GUNS = argv[1:] or list(BODY)
SEAL = json.load(open(ROOT + "/Tools/Seal/guns.json"))   # (the SEAL raid's guns: the same split, their numbers there)


def log(*a):
    print("MAG", " ".join(str(x) for x in a), flush=True)


def fbx_of(gun):
    n = "SM_ZS_" + gun + BODY.get(gun, "")
    return MESHY + n + "/" + n + ".fbx"


def load(fbx):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=fbx)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return o


def weapon(V):   # blender metres -> weapon cm (X along the barrel, Y right, Z up)
    return np.stack([-V[:, 1] * 100, -V[:, 0] * 100, V[:, 2] * 100], 1)


def W2B(x, y, z):
    return (-y / 100.0, -x / 100.0, z / 100.0)


def verts(o):
    co = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", co)
    return co.reshape(-1, 3)


def textured(gun, objs):
    d = MESHY + "SM_ZS_" + gun + "/SM_ZS_" + gun + "_BaseColor"
    tex = d + ("_Clean.png" if os.path.exists(d + "_Clean.png") else ".png")
    pm = bpy.data.materials.new("prev"); pm.use_nodes = True
    if os.path.exists(tex):
        tn = pm.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(tex)
        pm.node_tree.links.new(tn.outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    for o in objs:
        o.data.materials.clear(); o.data.materials.append(pm)


def side(path, cx, cz, width, left=True, res=(1500, 760), grid=True):
    """An orthographic picture from the gun's left (its -Y) or right, `width` cm across, centred on (cx, cz)."""
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x, scene.render.resolution_y = res
    sh = scene.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"
    lines = []
    if grid:
        h = width * res[1] / res[0]
        y = -30.0 if left else 30.0
        def bar(x0, x1, z0, z1, col):
            me = bpy.data.meshes.new("g"); me.from_pydata([W2B(x0, y, z0), W2B(x1, y, z0), W2B(x1, y, z1), W2B(x0, y, z1)], [], [(0, 1, 2, 3)])
            ob = bpy.data.objects.new("g", me); scene.collection.objects.link(ob)
            m = bpy.data.materials.new("g"); m.diffuse_color = col; me.materials.append(m); lines.append(ob)
        for x in range(int((cx - width / 2) // 5) * 5, int(cx + width / 2) + 5, 5):
            t = 0.16 if x == 0 else (0.09 if x % 10 == 0 else 0.03)
            bar(x - t, x + t, cz - h, cz + h, (1, 0, 0, 1) if x == 0 else (1, 0.8, 0, 1))
        for z in range(int((cz - h / 2) // 5) * 5, int(cz + h / 2) + 5, 5):
            t = 0.16 if z == 0 else (0.09 if z % 10 == 0 else 0.03)
            bar(cx - width, cx + width, z - t, z + t, (1, 0, 0, 1) if z == 0 else (1, 0.8, 0, 1))
    cam = bpy.data.objects.get("cam")
    if not cam:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.type = "ORTHO"; cam.data.ortho_scale = width / 100.0
    cam.data.clip_start = 0.01; cam.data.clip_end = 50
    cam.location = W2B(cx, -200.0 if left else 200.0, cz)
    # Weapon -Y is blender +X: from there the camera looks along -X, up Z.
    cam.rotation_euler = (math.radians(90), 0, math.radians(90 if left else -90))
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for ob in lines:
        bpy.data.objects.remove(ob, do_unlink=True)


if MODE == "look":
    for gun in GUNS:
        o = load(fbx_of(gun))
        W = weapon(verts(o))
        log(gun, "min", W.min(0).round(1).tolist(), "max", W.max(0).round(1).tolist(), "faces", len(o.data.polygons))
        textured(gun, [o])
        side(OUT + gun + "_look_L.png", 5.0, 0.0, 75.0, True)
        side(OUT + gun + "_look_R.png", 5.0, 0.0, 75.0, False)

# ---- build -----------------------------------------------------------------------------------------------------------
# Weapon space, cm. cut: the height the magazine leaves the gun at; boxes: what below it is magazine (x0, x1, z0, z1).
SPEC = {
    "BAR":      {"cut": 4.2,  "boxes": [(-15.9, -0.8, -20, 4.2)]},
    "G41":      {"cut": -0.6, "boxes": [(-13.8, -2.4, -20, -0.6)]},
    "G41B":     {"cut": -1.0, "boxes": [(-13.8, -2.4, -20, -1.0)]},
    "MG42":     {"cut": 5.0,  "boxes": [(-17.8, 4.5, -20, 5.0)]},
    "MP40":     {"cut": 5.9,  "boxes": [(4.4, 17.0, -25, 5.9)]},
    "Thompson": {"cut": 6.6,  "boxes": [(-1.75, 5.0, 2.4, 6.6), (-3.0, 5.0, -20, 2.4)]},
    "Garand":   None,
}


def pixels(gun):
    d = MESHY + "SM_ZS_" + gun + "/SM_ZS_" + gun + "_BaseColor"
    img = bpy.data.images.load(d + ("_Clean.png" if os.path.exists(d + "_Clean.png") else ".png"))
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32); img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)[:, :, :3]


def pick_uvs(bm, uvl, px, faces):
    """Two places on the gun's own texture: plain dark steel, and the middle of its glow."""
    h, w = px.shape[:2]
    best_s, best_g = (1e9, None), (-1e9, None)
    for f in faces:
        uv = sum((l[uvl].uv for l in f.loops), start=f.loops[0][uvl].uv * 0) / len(f.loops)
        c = px[int(uv.y % 1 * (h - 1)), int(uv.x % 1 * (w - 1))]
        sat = float(c.max() - c.min()); lum = float(c.mean())
        s = abs(lum - 0.09) + sat * 2
        if s < best_s[0]: best_s = (s, uv.copy())
        if sat + lum * 0.3 > best_g[0]: best_g = (sat + lum * 0.3, uv.copy())
    return best_s[1], best_g[1]


def close(bm, uvl, z, steel):
    """The cut's open edges (at height z) filled, in plain steel."""
    edges = [e for e in bm.edges if e.is_boundary and all(abs(v.co.z * 100 - z) < 0.02 for v in e.verts)]
    if not edges:
        return 0
    r = bmesh.ops.triangle_fill(bm, edges=edges, use_beauty=True, use_dissolve=False)
    new = [g for g in r["geom"] if isinstance(g, bmesh.types.BMFace)]
    for f in new:
        for l in f.loops:
            l[uvl].uv = steel
    return len(new)


def solid(bm, uvl, uv, ring_a, ring_b):
    """A closed prism between two rings of weapon-space points."""
    a = [bm.verts.new(W2B(*p)) for p in ring_a]; b = [bm.verts.new(W2B(*p)) for p in ring_b]
    n = len(a); fs = [bm.faces.new(a[::-1]), bm.faces.new(b)]
    for i in range(n):
        j = (i + 1) % n
        fs.append(bm.faces.new([a[i], a[j], b[j], b[i]]))
    for f in fs:
        for l in f.loops:
            l[uvl].uv = uv
    bmesh.ops.recalc_face_normals(bm, faces=fs)
    return fs


def tube(bm, uvl, uv, x0, x1, y, z, r0, r1, n=14, smooth=True):
    ra = [(x0, y + r0 * math.cos(2 * math.pi * i / n), z + r0 * math.sin(2 * math.pi * i / n)) for i in range(n)]
    rb = [(x1, y + r1 * math.cos(2 * math.pi * i / n), z + r1 * math.sin(2 * math.pi * i / n)) for i in range(n)]
    fs = solid(bm, uvl, uv, ra, rb)
    for f in fs[2:]:
        f.smooth = smooth


def box(bm, uvl, uv, x0, x1, y0, y1, z0, z1):
    solid(bm, uvl, uv, [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)])


def new_object(name, bm, like):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); me.update()
    for m in like.data.materials:
        me.materials.append(m)
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    return ob


def export(o, path):
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", use_tspace=False, bake_anim=False)


if MODE == "build":
    for gun in GUNS:
        o = load(fbx_of(gun)); sp = SPEC[gun] if gun in SPEC else SEAL[gun]; px = pixels(gun)
        bm = bmesh.new(); bm.from_mesh(o.data); uvl = bm.loops.layers.uv.active
        if sp is None:
            # The clip: two staggered rows of four cells in a dark sheet-steel clip, where the action would hold it - inside
            # the stock, over the floor plate ahead of the trigger guard - so it shows only in the hand.
            steel, glow = pick_uvs(bm, uvl, px, bm.faces)
            cb = bmesh.new(); cu = cb.loops.layers.uv.new(uvl.name)
            x0, x1, z0 = -11.6, -4.6, -0.4
            for i in range(8):
                y = -0.56 if i % 2 == 0 else 0.56; z = z0 + 0.75 + 0.56 * i
                tube(cb, cu, steel, x0, x0 + 0.9, y, z, 0.60, 0.60); tube(cb, cu, glow, x0 + 0.9, x1 - 1.6, y, z, 0.56, 0.56)
                tube(cb, cu, steel, x1 - 1.6, x1, y, z, 0.52, 0.12)
            top = z0 + 5.4
            box(cb, cu, steel, x0 - 0.25, x0, -1.25, 1.25, z0, top)                       # the back of the clip
            for s in (-1, 1):                                                               # its two sides, short of the points
                box(cb, cu, steel, x0 - 0.1, x0 + 3.4, s * 1.25 - 0.06, s * 1.25 + 0.06, z0, top)
                box(cb, cu, steel, x0 - 0.1, x0 + 2.4, min(0.45 * s, 1.25 * s), max(0.45 * s, 1.25 * s), top, top + 0.12)
            m = new_object("SM_ZS_Garand_Mag", cb, o)
            export(m, OUT + "SM_ZS_Garand_Mag.fbx")
            log(gun, "clip faces", len(m.data.polygons))
            textured(gun, [m]); o.hide_render = True
            side(OUT + gun + "_mag.png", -8.0, 2.0, 14.0, True, (900, 640), False)
            continue
        z = sp["cut"]
        def inside(p, pad=0.0):
            X, Z = -p.y * 100, p.z * 100
            return any(b[0] - pad <= X <= b[1] + pad and b[2] <= Z <= b[3] + pad for b in sp["boxes"])
        # Clean cuts: the top plane, then the sides of the boxes that run through metal.
        near = [f for f in bm.faces if any(inside(v.co, 1.5) for v in f.verts)]
        geom = list({v for f in near for v in f.verts} | {e for f in near for e in f.edges}) + near
        bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-6, plane_co=(0, 0, z / 100.0), plane_no=(0, 0, 1))
        bm.faces.index_update()   # (the cut makes faces with no number yet)
        mag_faces = [f for f in bm.faces if inside(f.calc_center_median())]
        steel, glow = pick_uvs(bm, uvl, px, mag_faces)
        # What stays attached to the gun by a hair is no part of the magazine: only pieces mostly inside the boxes go.
        mb = bm.copy()
        ids = {f.index for f in mag_faces}
        bm.faces.ensure_lookup_table(); mb.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index in ids], context="FACES")
        mu = mb.loops.layers.uv.active
        bmesh.ops.delete(mb, geom=[f for f in mb.faces if f.index not in ids], context="FACES")
        bmesh.ops.delete(mb, geom=[v for v in mb.verts if not v.link_faces], context="VERTS")   # (points left behind)
        # The size of the magazine's top, for the neck that goes up into the gun.
        topv = [v.co for v in mb.verts if v.co.z * 100 > z - 0.6]
        xs = [-c.y * 100 for c in topv]; ys = [-c.x * 100 for c in topv]
        a = close(bm, uvl, z, steel); b = close(mb, mu, z, steel)
        cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
        hx, hy = min((max(xs) - min(xs)) / 2 * 0.74, 4.2), min((max(ys) - min(ys)) / 2 * 0.62, 1.5)
        box(mb, mu, steel, cx - hx, cx + hx, cy - hy, cy + hy, z - 0.3, z + 1.5)
        tube(mb, mu, glow, cx - hx * 0.88, cx + hx * 0.45, cy, z + 1.5, 0.52, 0.52); tube(mb, mu, steel, cx + hx * 0.45, cx + hx * 0.92, cy, z + 1.5, 0.5, 0.12)
        W = weapon(np.array([v.co[:] for v in mb.verts]))
        log(gun, "body", len(bm.faces), "mag", len(mb.faces), "caps", a, b, "mag min", W.min(0).round(1).tolist(), "max", W.max(0).round(1).tolist(), "neck", round(cx, 1), round(cy, 1), round(hx, 1), round(hy, 1))
        nm = new_object("SM_ZS_%s_NM" % gun, bm, o); m = new_object("SM_ZS_%s_Mag" % gun, mb, o)
        export(nm, OUT + "SM_ZS_%s_NM.fbx" % gun); export(m, OUT + "SM_ZS_%s_Mag.fbx" % gun)
        textured(gun, [nm, m]); o.hide_render = True
        # The body alone, then the magazine pulled 14 cm clear of it.
        m.location = (0, 0, -0.14)
        side(OUT + gun + "_built_L.png", cx, z - 9.0, 50.0, True, (1200, 1000), False)
        side(OUT + gun + "_built_R.png", cx, z - 9.0, 50.0, False, (1200, 1000), False)
    log("done")
