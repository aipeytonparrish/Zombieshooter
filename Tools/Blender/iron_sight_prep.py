# Round 6 (sights): the 1947 guns' iron sights.
#   measure: per gun, the top profile of the body along its length (max z near the centre line per cm) and across the rear /
#            front sight (max z per 2 mm of y), written to Saved/Blender/Sights/<Gun>/sight.json, plus pictures from the eye
#            down the sights (a perspective camera at a trial eye, looking along the barrel): eye_<n>.png.
#   cut:     lumps that hide the iron sights cut off the one-mesh bodies (the MP 40's and MG 42's moulded reflex sights,
#            the BAR's carry handle), the holes filled: Saved/Blender/Meshy/SM_ZS_<Gun>_Bare/ (imported by
#            Tools/Import/import_iron_sights.py as /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_BodyBare).
#   make:    plain iron-sight parts of our own (a rear notch leaf, a rear aperture with ears, a front post with ears) as
#            Saved/Blender/Sights/Parts/SM_ZS_Iron*.fbx (weapon space: the sight's reference point at the origin).
# Run: blender -b --factory-startup --python Tools/Blender/iron_sight_prep.py -- measure [Gun ...]
#      blender -b --factory-startup --python Tools/Blender/iron_sight_prep.py -- eye <Gun|Gun_Bare> ex ez pitch fov [name]
import bpy, sys, os, math, json
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
MESHY = ROOT + "/Saved/Blender/Meshy/"
OUT = ROOT + "/Saved/Blender/Sights/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
MODE = argv[0] if argv else "measure"

# Weapon space cm. Rear and front sight spans along the gun (read off grid_side.png).
GUNS = {
    "Thompson": {"rear": (-18.0, -11.0), "front": (31.0, 34.5)},
    "BAR": {"rear": (-7.0, -1.0), "front": (48.0, 51.5)},
    "MP40": {"rear": (-8.0, 0.0), "front": (36.5, 39.5)},
    "MG42": {"rear": (4.0, 8.0), "front": (42.5, 45.5)},
    "Garand": {"rear": (-14.0, -3.0), "front": (48.0, 55.0)},
    "G41": {"rear": (-24.0, -8.0), "front": (48.0, 56.0)},
    "G41B": {"rear": (-24.0, -6.0), "front": (48.0, 56.0)},
}
# Lumps to cut: gun -> list of (x0, x1, z above which faces go, |y| limit or None)
CUTS = {
    "MP40": [(-8.2, -0.3, 15.35, None)],
    "MG42": [(-15.5, -6.0, 17.0, None)],
    "BAR": [(-32.5, -12.5, 15.6, None)],
}


def log(*a):
    print("SIGHT", " ".join(str(x) for x in a), flush=True)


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


def verts(o):
    co = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", co)
    return co.reshape(-1, 3)


def weapon(V):
    return np.stack([-V[:, 1] * 100, -V[:, 0] * 100, V[:, 2] * 100], 1)


def tex_for(gun):
    base = gun.replace("_Bare", "")
    d = MESHY + "SM_ZS_" + base + "/SM_ZS_" + base + "_BaseColor"
    return d + ("_Clean.png" if os.path.exists(d + "_Clean.png") else ".png")


def eye_render(o, tex, path, ex, ez, pitch, fov, res=(960, 540)):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x, scene.render.resolution_y = res
    sh = scene.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"
    pm = bpy.data.materials.get("prev")
    if not pm:
        pm = bpy.data.materials.new("prev"); pm.use_nodes = True
        if os.path.exists(tex):
            tn = pm.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(tex)
            pm.node_tree.links.new(tn.outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
        o.data.materials.clear(); o.data.materials.append(pm)
    cam = bpy.data.objects.get("cam")
    if not cam:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.type = "PERSP"; cam.data.sensor_fit = "HORIZONTAL"; cam.data.angle = math.radians(fov)
    cam.data.clip_start = 0.03; cam.data.clip_end = 50
    cam.location = (0, -ex / 100.0, ez / 100.0)
    # looking along weapon +X (Blender -Y), pitched up by `pitch` degrees
    cam.rotation_euler = (math.radians(90 + pitch), 0, math.radians(180))
    scene.world = scene.world or bpy.data.worlds.new("w")
    scene.render.film_transparent = False
    scene.display.shading.background_type = "VIEWPORT"; scene.display.shading.background_color = (0.55, 0.5, 0.42)
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def fbx_of(gun):
    return MESHY + "SM_ZS_" + gun + "/SM_ZS_" + gun + ".fbx"


if MODE == "measure":
    only = argv[1:]
    for gun, spans in GUNS.items():
        if only and gun not in only:
            continue
        src = gun + "_Bare" if os.path.exists(fbx_of(gun + "_Bare")) and gun in ("Garand", "G41", "G41B") else gun
        o = load(fbx_of(src))
        W = weapon(verts(o))
        out = {"src": src}
        # along the gun: top z per cm near the centre line
        top = []
        for x in range(int(W[:, 0].min()), int(W[:, 0].max()) + 1):
            m = (np.abs(W[:, 0] - x) < 0.5) & (np.abs(W[:, 1]) < 1.0)
            top.append([x, round(float(W[m, 2].max()), 2) if m.any() else None])
        out["top"] = top
        for key in ("rear", "front"):
            x0, x1 = spans[key]
            m = (W[:, 0] > x0) & (W[:, 0] < x1)
            S = W[m]
            prof = []
            for yi in range(-15, 16):
                y = yi * 0.2
                k = np.abs(S[:, 1] - y) < 0.1
                prof.append([round(y, 1), round(float(S[k, 2].max()), 2) if k.any() else None])
            # per half cm of x: top z at the centre (|y| < 0.25) and at the sides (0.5 < |y| < 1.5)
            xs = []
            x = x0
            while x < x1:
                k = (np.abs(S[:, 0] - x) < 0.25)
                c = k & (np.abs(S[:, 1]) < 0.25); s = k & (np.abs(S[:, 1]) > 0.5) & (np.abs(S[:, 1]) < 1.6)
                xs.append([round(x, 1), round(float(S[c, 2].max()), 2) if c.any() else None, round(float(S[s, 2].max()), 2) if s.any() else None])
                x += 0.5
            out[key] = {"span": [x0, x1], "across": prof, "along": xs, "ycentre": round(float((S[:, 1].max() + S[:, 1].min()) / 2), 2) if len(S) else None}
        os.makedirs(OUT + gun, exist_ok=True)
        json.dump(out, open(OUT + gun + "/sight.json", "w"))
        log(gun, src, "rear across", [p[1] for p in out["rear"]["across"]])
        log(gun, "rear along", out["rear"]["along"])
        log(gun, "front across", [p[1] for p in out["front"]["across"]])
        log(gun, "front along", out["front"]["along"])

if MODE == "eye":
    gun = argv[1]; ex, ez, pitch, fov = (float(v) for v in argv[2:6]); name = argv[6] if len(argv) > 6 else "eye"
    o = load(fbx_of(gun))
    base = gun.replace("_Bare", "")
    os.makedirs(OUT + base, exist_ok=True)
    eye_render(o, tex_for(gun), OUT + base + "/" + name + ".png", ex, ez, pitch, fov)
    log(gun, "eye", ex, ez, pitch, fov, "->", OUT + base + "/" + name + ".png")

# ---- Round 6: the cut bodies and our own iron-sight parts ------------------------------------------------------------
# Per gun (weapon space, cm): the lumps cut off the body (x0, x1, faces above z), our rear sight (kind, x, base z, the
# sight line's z: the aperture's centre or the notch's shoulders), our front sight (kind, x, base z, the post tip's z);
# a gun that keeps a sight of its own gives the place of it instead (rearref / tip). relief = the eye behind the rear sight.
# "bare": the body to start from is round 5's SM_ZS_<Gun>_Bare (its moulded optic already cut off).
SPEC = {
    "Thompson": {"cuts": [(-18.9, -12.4, 15.05), (30.6, 34.2, 13.25)], "rear": ("us", -15.4, 15.0, 16.75), "front": ("blade", 32.5, 13.1, 16.3), "post": 0.28, "relief": 13.0},
    "BAR": {"cuts": [(-33.5, -11.3, 15.2), (-6.7, -0.5, 15.5), (47.6, 51.8, 14.7)], "rear": ("us", -3.6, 15.4, 17.2), "front": ("de", 49.8, 14.6, 16.9), "relief": 13.0},
    "MP40": {"cuts": [(-7.7, 2.4, 15.3, 1.7)], "plate": (-8.2, 2.8, 2.0, 14.7, 15.7), "rear": ("de", -2.5, 15.75, 17.05), "tip": (38.0, 16.95), "relief": 13.0},
    "MG42": {"cuts": [(-16.6, -5.4, 16.25)], "rearref": (6.0, 19.1), "tip": (44.3, 19.45), "relief": 14.0},
    "Garand": {"bare": True, "cuts": [(46.4, 50.7, 6.9)], "rear": ("us", -18.3, 8.4, 10.0), "front": ("us", 48.6, 6.6, 9.65), "relief": 12.0},
    "G41": {"bare": True, "cuts": [(46.5, 49.8, 6.95)], "rear": ("de", -15.0, 8.6, 10.3), "front": ("de", 48.2, 6.75, 10.0), "relief": 15.0},
    "G41B": {"bare": True, "cuts": [(46.5, 49.7, 6.2)], "rear": ("de", -14.0, 7.95, 9.8), "front": ("de", 48.2, 5.95, 9.5), "relief": 15.0},
}
if os.path.exists(OUT + "spec.json"):
    # (trial numbers without editing the script: Saved/Blender/Sights/spec.json overrides per gun)
    for k, v in json.load(open(OUT + "spec.json")).items():
        SPEC.setdefault(k, {}).update(v)


def sight_line(sp):
    rx, rz = (sp["rear"][1], sp["rear"][3]) if sp.get("rear") else sp["rearref"]
    fx, fz = (sp["front"][1], sp["front"][3]) if sp.get("front") else sp["tip"]
    pitch = math.degrees(math.atan2(fz - rz, fx - rx))   # the line's own slope (the game turns the gun by minus this)
    k = sp.get("relief", 13.0)
    ex = rx - k * math.cos(math.radians(pitch)); ez = rz - k * math.sin(math.radians(pitch))
    return ex, ez, pitch, (rx, rz), (fx, fz)


def cut_body(gun):
    sp = SPEC[gun]
    o = load(fbx_of(gun + "_Bare") if sp.get("bare") else fbx_of(gun))
    me = o.data
    for cut in sp["cuts"]:
        x0, x1, zc = cut[:3]
        ymax = cut[3] if len(cut) > 3 else None   # (the pressed-down edge also drawn in to this half-width: no flange left standing out)
        nf = len(me.polygons)
        cen = np.empty(nf * 3); me.polygons.foreach_get("center", cen); Wc = weapon(cen.reshape(-1, 3))
        kill = (Wc[:, 0] > x0) & (Wc[:, 0] < x1) & (Wc[:, 2] > zc)
        log(gun, "faces", nf, "cut", int(kill.sum()), (x0, x1, zc))
        bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="DESELECT"); bpy.ops.object.mode_set(mode="OBJECT")
        me.polygons.foreach_set("select", kill.tolist()); me.update()
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.delete(type="FACE")
        bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.delete_loose()
        bpy.ops.object.mode_set(mode="OBJECT")
        # The torn edge the cut leaves (triangles that straddled the cut) is pressed down flat onto the cut's height.
        me = o.data
        V = verts(o); Wv = weapon(V)
        up = (Wv[:, 0] > x0 - 0.6) & (Wv[:, 0] < x1 + 0.6) & (Wv[:, 2] > zc)
        V[up, 2] = zc / 100.0
        if ymax is not None:
            V[up, 0] = np.clip(V[up, 0], -ymax / 100.0, ymax / 100.0)
        me.vertices.foreach_set("co", V.ravel()); me.update()
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="DESELECT")
        bpy.ops.mesh.select_non_manifold(extend=False, use_wire=False, use_boundary=True, use_multi_face=False, use_non_contiguous=False, use_verts=False)
        try:
            bpy.ops.mesh.fill_holes(sides=0)
        except Exception as e:
            log("fill failed", e)
        bpy.ops.object.mode_set(mode="OBJECT")
        me = o.data
        nf = len(me.polygons)
        sel = np.zeros(nf, dtype=bool); me.polygons.foreach_get("select", sel)
        cen = np.empty(nf * 3); me.polygons.foreach_get("center", cen); Wc = weapon(cen.reshape(-1, 3))
        # the fill takes the colour of the bare metal just ahead of the cut, on the top
        ref = np.array([x1 + 1.2, 0.0, zc - 0.2])
        d = np.linalg.norm(Wc - ref, axis=1); d[sel] = 1e9
        ri = int(np.argmin(d))
        uvl = me.uv_layers.active.data if me.uv_layers.active else None
        if uvl is not None and sel.any():
            ruv = uvl[me.polygons[ri].loop_start].uv.copy()
            for pi in np.nonzero(sel)[0]:
                p = me.polygons[int(pi)]
                for li in range(p.loop_start, p.loop_start + p.loop_total):
                    uvl[li].uv = ruv
            log(gun, "fill faces", int(sel.sum()), "uv from face at", Wc[ri].round(1).tolist())
    return o


def W2B(x, y, z):
    return (-y / 100.0, -x / 100.0, z / 100.0)


class Builder:
    def __init__(self):
        import bmesh
        self.bmesh = bmesh
        self.bm = bmesh.new()

    def box(self, x0, x1, y0, y1, z0, z1):
        self.prism_x([(y0, z0), (y1, z0), (y1, z1), (y0, z1)], x0, x1)

    def _prism(self, a, b):
        n = len(a)
        self.bm.faces.new(a); self.bm.faces.new(b[::-1])
        for i in range(n):
            j = (i + 1) % n
            self.bm.faces.new([a[j], a[i], b[i], b[j]])

    def prism_x(self, yz, x0, x1):
        # a profile in y-z pulled along x
        self._prism([self.bm.verts.new(W2B(x0, y, z)) for (y, z) in yz], [self.bm.verts.new(W2B(x1, y, z)) for (y, z) in yz])

    def prism_y(self, xz, y0, y1, lean=0.0, z0=0.0):
        # a profile in x-z pulled along y; lean: cm of y per cm of height above z0 (an ear splayed outward)
        self._prism([self.bm.verts.new(W2B(x, y0 + lean * (z - z0), z)) for (x, z) in xz], [self.bm.verts.new(W2B(x, y1 + lean * (z - z0), z)) for (x, z) in xz])

    def tube(self, xc, length, zc, R, r, seg=40, a0=0.0, a1=360.0):
        # a hollow ring along x round (y 0, z zc); a0..a1 degrees (0 = straight up) for an open hood
        full = abs(a1 - a0) >= 359.9
        n = seg if full else seg + 1
        rings = []
        for (x, rad) in ((xc - length / 2, R), (xc + length / 2, R), (xc + length / 2, r), (xc - length / 2, r)):
            ring = []
            for i in range(n):
                t = math.radians(a0 + (a1 - a0) * i / seg)
                ring.append(self.bm.verts.new(W2B(x, rad * math.sin(t), zc + rad * math.cos(t))))
            rings.append(ring)
        m = n if full else n - 1
        for k in range(4):
            A, B = rings[k], rings[(k + 1) % 4]
            for i in range(m):
                j = (i + 1) % n
                self.bm.faces.new([A[i], A[j], B[j], B[i]])
        if not full:
            self.bm.faces.new([rings[k][0] for k in range(4)]); self.bm.faces.new([rings[k][-1] for k in range(4)][::-1])

    def finish(self, name):
        if not self.bm.faces:
            self.bm.free()
            return None
        self.bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        # a fine chamfer on every edge: machined steel catches the light along its edges, and the sights read by them
        try:
            self.bmesh.ops.bevel(self.bm, geom=list(self.bm.edges), offset=0.00025, offset_type="OFFSET", segments=1, profile=0.5, affect="EDGES", clamp_overlap=True)
        except Exception as e:
            log("bevel failed", e)
        self.bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        self.bmesh.ops.triangulate(self.bm, faces=self.bm.faces)
        me = bpy.data.meshes.new(name)
        self.bm.to_mesh(me); self.bm.free()
        o = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(o)
        uv = me.uv_layers.new(name="UVMap")
        # a plain box map (the material is plain steel: the map only has to exist)
        for p in me.polygons:
            for li in range(p.loop_start, p.loop_start + p.loop_total):
                co = me.vertices[me.loops[li].vertex_index].co
                uv.data[li].uv = (co.y * 8.0 % 1.0, (co.z * 8.0 + co.x * 8.0) % 1.0)
        mat = bpy.data.materials.get("M_ZS_IronSight") or bpy.data.materials.new("M_ZS_IronSight")
        mat.diffuse_color = (0.045, 0.047, 0.05, 1.0)
        me.materials.append(mat)
        return o


def build_rear(gun, name):
    sp = SPEC[gun]
    b = Builder()
    if sp.get("plate"):
        # a flat base plate over the cut (the MP 40: the cut's edge is ragged where the moulded sight's skirt met the receiver)
        x0, x1, yh, z0, z1 = sp["plate"]
        b.prism_x([(-yh, z0), (yh, z0), (yh, z1 - 0.25), (yh - 0.25, z1), (-yh + 0.25, z1), (-yh, z1 - 0.25)], x0, x1)
    if sp.get("rear"):
        kind, x, zb, zs = sp["rear"]
        if kind == "us":
            # A US aperture: a base, two guard ears splayed outward, the peep ring on its stem.
            R, r = sp.get("ring", (0.55, 0.42))
            b.box(x - 1.5, x + 1.5, -1.15, 1.15, zb - 0.3, zb + 0.4)
            for s in (-1, 1):
                ys = sorted((s * 0.98, s * 1.15))
                b.prism_y([(x - 1.4, zb + 0.35), (x + 1.4, zb + 0.35), (x + 0.6, zs + 0.2), (x - 0.6, zs + 0.2)], ys[0], ys[1], s * 0.22, zb + 0.35)
            b.tube(x, 0.16, zs, R, r, 56)
            b.box(x - 0.08, x + 0.08, -0.2, 0.2, zb + 0.3, zs - r - 0.03)
        else:
            # A German tangent leaf: the notch plate at the eye's end of a short ramp.
            nw, nd = sp.get("notch", (0.36, 0.38))
            b.prism_x([(-0.72, zb - 0.3), (0.72, zb - 0.3), (0.72, zb + 0.5), (0.5, zs), (nw / 2, zs), (nw / 2 * 0.55, zs - nd), (-nw / 2 * 0.55, zs - nd),
                       (-nw / 2, zs), (-0.5, zs), (-0.72, zb + 0.5)], x - 0.1, x + 0.1)
            b.prism_y([(x, zb - 0.3), (x + 4.2, zb - 0.3), (x + 4.2, zb + 0.25), (x, zs - nd - 0.12)], -0.5, 0.5)
            b.box(x + 3.6, x + 4.6, -0.8, 0.8, zb - 0.3, zb + 0.45)
    return b.finish(name)


def build_front(gun, name):
    sp = SPEC[gun]
    b = Builder()
    if sp.get("front"):
        kind, x, zb, zt = sp["front"]
        pw = sp.get("post", 0.24)
        if kind == "blade":
            # The M1A1 Thompson's: one plain blade on a sloped foot. (Round 7: the ears of the Garand's sight, seen from the
            # eye as the gun tips up in a reload, looked like a hand with its fingers spread on the muzzle.)
            b.box(x - 1.3, x + 1.3, -0.6, 0.6, zb - 0.3, zb + 0.4)
            b.prism_y([(x - 1.2, zb + 0.35), (x + 1.2, zb + 0.35), (x + 0.35, zt), (x - 0.25, zt)], -pw / 2, pw / 2)
        elif kind == "us":
            # A US blade between two guard ears (splayed outward) on a block.
            ped = max(zb + 0.45, zt - 1.45)
            b.box(x - 1.2, x + 1.2, -0.85, 0.85, zb - 0.3, zb + 0.45)
            if ped > zb + 0.46:
                b.prism_y([(x - 1.0, zb + 0.4), (x + 1.0, zb + 0.4), (x + 0.6, ped), (x - 0.6, ped)], -0.6, 0.6)
            b.prism_y([(x - 0.32, ped - 0.05), (x + 0.32, ped - 0.05), (x + 0.1, zt), (x - 0.22, zt)], -pw / 2, pw / 2)
            for s in (-1, 1):
                ys = sorted((s * 0.5, s * 0.66))
                b.prism_y([(x - 1.0, ped - 0.05), (x + 1.0, ped - 0.05), (x + 0.4, zt + 0.12), (x - 0.4, zt + 0.12)], ys[0], ys[1], s * 0.42, ped - 0.05)
        else:
            # A German hooded barleycorn.
            b.box(x - 0.9, x + 0.9, -0.7, 0.7, zb - 0.3, zb + 0.4)
            hood_z = zt - 0.15
            b.prism_x([(-0.5, zb + 0.35), (0.5, zb + 0.35), (0.35, hood_z - 0.75), (-0.35, hood_z - 0.75)], x - 0.6, x + 0.6)
            b.prism_x([(-pw * 1.5, hood_z - 0.8), (pw * 1.5, hood_z - 0.8), (pw / 2, zt), (-pw / 2, zt)], x - 0.15, x + 0.15)
            b.tube(x, 1.5, hood_z, 1.0, 0.88, 40, -150.0, 150.0)
    return b.finish(name)


def export(o, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)


if MODE in ("build", "preview"):
    # build: the cut body and the sight parts written out, with pictures down the sights. preview: the pictures only.
    only = [a for a in argv[1:] if not a.startswith("fov=")]
    fov = 62.0
    for a in argv[1:]:
        if a.startswith("fov="):
            fov = float(a[4:])
    for gun, sp in SPEC.items():
        if only and gun not in only:
            continue
        o = cut_body(gun)
        o.name = "SM_ZS_" + gun + "_Bare"
        if not o.data.materials:
            o.data.materials.append(bpy.data.materials.new("M_SM_ZS_" + gun))
        os.makedirs(OUT + gun, exist_ok=True)
        if MODE == "build":
            # (the three scope guns' new cut goes beside round 5's, which is read again on a re-run: SM_ZS_<Gun>_Bare6)
            out_name = "SM_ZS_" + gun + ("_Bare6" if sp.get("bare") else "_Bare")
            o.name = out_name
            export(o, MESHY + out_name + "/" + out_name + ".fbx")
        for which, fn in (("IronRear", build_rear), ("IronFront", build_front)):
            part = fn(gun, "SM_ZS_" + gun + "_" + which)
            if part and MODE == "build":
                export(part, OUT + "Parts/SM_ZS_" + gun + "_" + which + ".fbx")
        ex, ez, pitch, rear, front = sight_line(sp)
        info = {"eye": [round(ex, 2), round(ez, 2)], "zero_pitch": round(-pitch, 3), "rear": rear, "front": front, "relief": sp.get("relief", 13.0)}
        json.dump(info, open(OUT + gun + "/irons.json", "w"))
        log(gun, json.dumps(info))
        eye_render(o, tex_for(gun), OUT + gun + "/sightview.png", ex, ez, pitch, fov)
        eye_render(o, tex_for(gun), OUT + gun + "/sightview_zoom.png", ex, ez, pitch, 14.0)
        # from behind-above, to see the cut and the parts on the gun
        scene = bpy.context.scene
        cam = bpy.data.objects["cam"]
        cam.data.type = "ORTHO"; cam.data.ortho_scale = 0.3
        cam.location = (-0.25, -(rear[0] - 20) / 100.0, rear[1] / 100.0 + 0.16); cam.rotation_euler = (math.radians(65), 0, math.radians(-128))
        scene.render.resolution_x, scene.render.resolution_y = 1000, 700
        scene.render.filepath = OUT + gun + "/rear34.png"; bpy.ops.render.render(write_still=True)
        cam.location = (-0.25, -(front[0] - 20) / 100.0, front[1] / 100.0 + 0.16)
        scene.render.filepath = OUT + gun + "/front34.png"; bpy.ops.render.render(write_still=True)
