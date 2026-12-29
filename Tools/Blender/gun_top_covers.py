# 28 December: machined top covers for the two guns whose tops were cut open for the iron sights (iron_sight_prep.py closed
# the holes with one smooth patch, and in first person it lies right in front of the eye like melted plastic).
#   MG 42: a stamped feed cover (three long ribs, a hinge across the front, a latch at the back).
#   BAR:   a receiver lid (a serrated panel, a relieved centre strip, screws, a sloped back end).
# Plain parts of our own, in each gun's own space: Saved/Blender/Sights/Parts/SM_ZS_<Gun>_TopCover.fbx, imported by
# Tools/Import/import_gun_top_covers.py. The faces of the chamfers carry u + 4 in their UVs: the steel wears bright there.
# Run: blender -b --factory-startup --python Tools/Blender/gun_top_covers.py -- [folder for pictures]
import bpy, bmesh, sys, os, math
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
PARTS = ROOT + "/Saved/Blender/Sights/Parts/"
PICS = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv and len(sys.argv) > sys.argv.index("--") + 1 else None


def P(x, y, z):   # weapon space cm -> Blender m
    return (-y / 100.0, -x / 100.0, z / 100.0)


class Part:
    def __init__(self):
        self.out = bmesh.new()
        self.uv = self.out.loops.layers.uv.new("UVMap")

    def add(self, bm, chamfer, segments=2):
        """One solid, chamfered, into the part."""
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        worn = set()
        if chamfer > 0:
            sharp = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(28)]
            r = bmesh.ops.bevel(bm, geom=sharp, offset=chamfer / 100.0, offset_type="OFFSET", segments=segments, profile=0.5, affect="EDGES", clamp_overlap=True)
            worn = set(r["faces"])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        m = {}
        for v in bm.verts:
            m[v] = self.out.verts.new(v.co)
        for f in bm.faces:
            try:
                g = self.out.faces.new([m[v] for v in f.verts])
            except ValueError:
                continue
            g.smooth = f in worn
            n = f.normal
            for l in g.loops:
                c = l.vert.co * 10.0
                u, v = (c.x, c.y) if abs(n.z) > 0.6 else ((c.y, c.z) if abs(n.x) > abs(n.y) else (c.x, c.z))
                l[self.uv].uv = (u + (4.0 if f in worn else 0.0), v)
        bm.free()

    def prism_x(self, yz, x0, x1, chamfer=0.05, back=0.0, front=0.0):
        """A profile pulled along the gun; back / front: how far the top leans in at that end (cm at the top)."""
        bm = bmesh.new()
        zs = [z for _, z in yz]; lo, hi = min(zs), max(zs)
        t = lambda z: (z - lo) / max(hi - lo, 1e-6)
        a = [bm.verts.new(P(x0 + back * t(z), y, z)) for y, z in yz]
        b = [bm.verts.new(P(x1 - front * t(z), y, z)) for y, z in yz]
        n = len(a)
        bm.faces.new(a); bm.faces.new(b[::-1])
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([a[j], a[i], b[i], b[j]])
        self.add(bm, chamfer)

    def box(self, x0, x1, y0, y1, z0, z1, chamfer=0.04, back=0.0, front=0.0):
        self.prism_x([(y0, z0), (y1, z0), (y1, z1), (y0, z1)], x0, x1, chamfer, back, front)

    def cyl(self, centre, axis, radius, length, seg=28, chamfer=0.04):
        bm = bmesh.new()
        ax = {"x": 0, "y": 1, "z": 2}[axis]
        ends = []
        for s in (-0.5, 0.5):
            ring = []
            for i in range(seg):
                a = 2 * math.pi * i / seg
                q = [0, 0, 0]
                q[ax] = s * length; q[(ax + 1) % 3] = radius * math.cos(a); q[(ax + 2) % 3] = radius * math.sin(a)
                ring.append(bm.verts.new(P(centre[0] + q[0], centre[1] + q[1], centre[2] + q[2])))
            ends.append(ring)
        bm.faces.new(ends[0]); bm.faces.new(ends[1][::-1])
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new([ends[0][j], ends[0][i], ends[1][i], ends[1][j]])
        self.add(bm, chamfer)

    def screw(self, x, y, z, r=0.26, turn=0.5):
        """A slotted cheese-head screw: two half heads with the slot between."""
        for side in (-1, 1):
            bm = bmesh.new()
            g = 0.045
            a0 = math.asin(g / r)
            pts = [(r * math.cos(a), r * math.sin(a)) for a in [a0 + (math.pi - 2 * a0) * i / 14 for i in range(15)]]
            c, s = math.cos(turn), math.sin(turn)
            pts = [(px * c - side * py * s, px * s + side * py * c) for px, py in pts]
            lo = [bm.verts.new(P(x + px, y + py, z - 0.1)) for px, py in pts]
            hi = [bm.verts.new(P(x + px, y + py, z + 0.09)) for px, py in pts]
            bm.faces.new(lo); bm.faces.new(hi[::-1])
            for i in range(len(pts)):
                j = (i + 1) % len(pts)
                bm.faces.new([lo[j], lo[i], hi[i], hi[j]])
            self.add(bm, 0.025, 1)

    def finish(self, name):
        me = bpy.data.meshes.new(name)
        bmesh.ops.triangulate(self.out, faces=self.out.faces)
        self.out.to_mesh(me); self.out.free()
        o = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(o)
        mat = bpy.data.materials.new("M_ZS_GunSteel"); mat.diffuse_color = (0.09, 0.095, 0.1, 1); mat.metallic = 0.8; mat.roughness = 0.35
        me.materials.append(mat)
        return o


def lid(hw, z0, z1, edge):
    """The lid's profile: upright skirts, a broad shoulder, a flat top."""
    return [(-hw, z0), (hw, z0), (hw, z1 - edge), (hw - edge * 1.3, z1), (-hw + edge * 1.3, z1), (-hw, z1 - edge)]


def mg42():
    p = Part()
    p.prism_x(lid(2.42, 14.9, 16.75, 0.5), -17.0, -6.1, 0.06, back=0.45)
    for y, w in ((-1.15, 0.24), (0.0, 0.34), (1.15, 0.24)):              # the stamped ribs
        p.box(-15.3, -7.3, y - w, y + w, 16.6, 16.98, 0.11, back=0.35, front=0.35)
    p.cyl((-5.65, 0, 16.3), "y", 0.52, 4.3)                                # the hinge: a barrel in three knuckles
    for y in (-1.45, 1.45):
        p.cyl((-5.65, y, 16.3), "y", 0.62, 0.9)
    p.cyl((-5.65, 0, 16.3), "y", 0.2, 5.0, 16)
    p.box(-17.5, -16.2, -0.85, 0.85, 15.5, 16.9, 0.1, back=0.25)           # the latch
    for i in range(4):
        p.box(-17.25 + i * 0.27, -17.12 + i * 0.27, -0.7, 0.7, 16.8, 16.98, 0.03)
    for x, t in ((-15.9, 0.4), (-6.9, 1.9)):
        for y in (-1.62, 1.62):
            p.screw(x, y, 16.76, 0.24, t + y)
    return p.finish("SM_ZS_MG42_TopCover")


def bar():
    p = Part()
    p.prism_x(lid(2.72, 14.35, 15.5, 0.42), -34.6, -10.9, 0.06, back=0.9, front=0.35)
    for y in (-1.2, 1.2):                                                   # two rails, a sunk strip between them
        p.box(-32.6, -19.6, y - 0.42, y + 0.42, 15.4, 15.7, 0.08, back=0.3, front=0.2)
    for i in range(13):                                                     # the serrated panel
        x = -18.6 + i * 0.44
        p.box(x, x + 0.26, -1.55, 1.55, 15.4, 15.68, 0.06, back=0.05, front=0.05)
    p.box(-29.0, -23.5, -0.42, 0.42, 15.42, 15.58, 0.05)
    for x, t in ((-33.0, 0.2), (-19.2, 1.1), (-11.9, 0.7)):
        for y in (-1.95, 1.95):
            p.screw(x, y, 15.5, 0.24, t + y)
    return p.finish("SM_ZS_BAR_TopCover")


for gun, make, look in (("MG42", mg42, -11.0), ("BAR", bar, -23.0)):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    o = make()
    os.makedirs(PARTS, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=PARTS + o.name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    print("COVER", gun, len(o.data.polygons), "triangles", flush=True)
    if PICS:
        fbx = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s_Bare/SM_ZS_%s_Bare.fbx" % (gun, gun)
        bpy.ops.import_scene.fbx(filepath=fbx)
        sc = bpy.context.scene
        sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.show_cavity = True
        sc.display.shading.color_type = "MATERIAL"
        sc.render.resolution_x, sc.render.resolution_y = 1200, 750
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
        cam.data.clip_start = 0.005; cam.data.lens = 40
        for n, eye in (("a", (look - 26, -16, 34)), ("b", (look - 24, 3, 21.5))):
            cam.location = P(*eye)
            cam.rotation_euler = (Vector(P(look, 0, 15.8)) - cam.location).to_track_quat("-Z", "Y").to_euler()
            sc.render.filepath = "%s/cover_%s_%s.png" % (PICS, gun, n); bpy.ops.render.render(write_still=True)
