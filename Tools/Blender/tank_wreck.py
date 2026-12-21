# Round 6: the Tiger knocked out in front of the drop zone (AZSWarTown::KnockedOutTank) - the pieces a wreck needs that
# the cut tank (split_tanks.py) does not have:
#   SM_ZS_Tiger_HullWreck   the hull with the bottom run of its right-hand track gone (thrown off its wheels)
#   SM_ZS_Tiger_TrackThrown that run of track, its own mesh, origin at its middle on the ground, to lie beside the hull
#   SM_ZS_Tiger_TurretOpen  the turret with the cupola's lid cut away and a dark floor under the hole
#   SM_ZS_Tiger_HatchLid    the lid, in the turret's own frame (the game opens it about its back edge)
# Reads Saved/Blender/Meshy/Tanks/SM_ZS_Tiger_Hull.fbx and _Turret.fbx (the owner's Meshy Tiger as split_tanks.py cut
# it: metres, gun along -Y, the turret's origin on its ring); writes Saved/Blender/TankWreck/*.fbx and wreck.json, and
# check pictures (wreck_*.png). For Tools/Import/import_tank_wreck.py.
# Run: blender -b --factory-startup --python Tools/Blender/tank_wreck.py
import bpy, bmesh, json, math, os
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/Meshy/Tanks/"
OUT = ROOT + "/Saved/Blender/TankWreck/"
os.makedirs(OUT, exist_ok=True)
info = {}


def load(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=SRC + name + ".fbx")
    ob = [o for o in bpy.context.scene.objects if o.type == 'MESH'][0]
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return ob


def split_off(ob, faces, bm, new_name, recentre=None):
    """Copies the given faces (with their UVs and materials) into a new object; returns it."""
    uv = bm.loops.layers.uv.active
    nb = bmesh.new()
    nuv = nb.loops.layers.uv.new("UVMap")
    vmap = {}
    for f in faces:
        vs = []
        for v in f.verts:
            if v.index not in vmap:
                vmap[v.index] = nb.verts.new(v.co)
            vs.append(vmap[v.index])
        try:
            nf = nb.faces.new(vs)
        except ValueError:
            continue
        nf.material_index = f.material_index
        nf.smooth = f.smooth
        for l, nl in zip(f.loops, nf.loops):
            nl[nuv].uv = l[uv].uv
    if recentre is not None:
        for v in nb.verts:
            v.co -= recentre
    me = bpy.data.meshes.new(new_name)
    nb.to_mesh(me)
    nb.free()
    for m in ob.data.materials:
        me.materials.append(m)
    o = bpy.data.objects.new(new_name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def export(o, name):
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.shade_smooth()
    bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={'MESH'}, apply_unit_scale=True,
                             global_scale=1.0, mesh_smooth_type='FACE', path_mode='STRIP')


def bounds(o):
    vs = [v.co for v in o.data.vertices]
    return (Vector((min(v.x for v in vs), min(v.y for v in vs), min(v.z for v in vs))),
            Vector((max(v.x for v in vs), max(v.y for v in vs), max(v.z for v in vs))))


def picture(objs, name, loc, look):
    """A quick look (Workbench, textured) to check a cut."""
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'
    sc.display.shading.color_type = 'MATERIAL'
    sc.render.resolution_x, sc.render.resolution_y = 1000, 700
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.location = loc
    d = Vector(look) - Vector(loc)
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    sc.camera = cam
    sc.render.filepath = OUT + name + ".png"
    bpy.ops.render.render(write_still=True)


# ---- The hull: the bottom run of the +X track thrown off its wheels ----------------------------------------------------
hull = load("SM_ZS_Tiger_Hull")
mn, mx = bounds(hull)
bm = bmesh.new()
bm.from_mesh(hull.data)
bm.faces.ensure_lookup_table()
bm.verts.ensure_lookup_table()
run = []
for f in bm.faces:
    c = f.calc_center_median()
    if c.z < mn.z + 0.10 and c.x > mx.x * 0.58:
        run.append(f)
rb_min = Vector((min(v.co.x for f in run for v in f.verts), min(v.co.y for f in run for v in f.verts), min(v.co.z for f in run for v in f.verts)))
rb_max = Vector((max(v.co.x for f in run for v in f.verts), max(v.co.y for f in run for v in f.verts), max(v.co.z for f in run for v in f.verts)))
mid = Vector(((rb_min.x + rb_max.x) / 2, (rb_min.y + rb_max.y) / 2, rb_min.z))
track = split_off(hull, run, bm, "SM_ZS_Tiger_TrackThrown", recentre=mid)
bmesh.ops.delete(bm, geom=run, context='FACES_ONLY')
loose = [v for v in bm.verts if not v.link_faces]
bmesh.ops.delete(bm, geom=loose, context='VERTS')
bm.to_mesh(hull.data)
bm.free()
hull.name = "SM_ZS_Tiger_HullWreck"
hull.data.name = "SM_ZS_Tiger_HullWreck"
info["track"] = {"faces": len(run), "min_m": list(rb_min), "max_m": list(rb_max), "length_m": rb_max.y - rb_min.y, "width_m": rb_max.x - rb_min.x}
print("TANKWRECK track", json.dumps(info["track"]))
export(hull, "SM_ZS_Tiger_HullWreck")
export(track, "SM_ZS_Tiger_TrackThrown")
track.hide_render = True
picture([hull], "wreck_hull", (5.0, -1.5, -0.6), (0.0, 0.3, -1.2))

# ---- The turret: the cupola's lid cut away ------------------------------------------------------------------------------
tur = load("SM_ZS_Tiger_Turret")
bm = bmesh.new()
bm.from_mesh(tur.data)
bm.faces.ensure_lookup_table()
# The cupola: the round raised top (about 0.9 m up) behind the ring and to the right of the periscope tower (1.1 m).
guess = Vector((0.20, 0.38, 0.0))
top = [f for f in bm.faces if 0.84 < f.calc_center_median().z < 0.97 and (Vector((f.calc_center_median().x, f.calc_center_median().y, 0.0)) - guess).length < 0.34
       and f.calc_center_median().x > -0.04]
cx = sum(f.calc_center_median().x for f in top) / max(1, len(top))
cy = sum(f.calc_center_median().y for f in top) / max(1, len(top))
cz = max(f.calc_center_median().z for f in top) if top else 0.9
C = Vector((cx, cy, 0.0))
R = 0.21
lid = [f for f in bm.faces if f.calc_center_median().z > cz - 0.125 and f.calc_center_median().z < 0.99
       and (Vector((f.calc_center_median().x, f.calc_center_median().y, 0.0)) - C).length < R]
lid_obj = split_off(tur, lid, bm, "SM_ZS_Tiger_HatchLid")
# The dark floor under the hole (any texel: the wreck is burnt near black), 8 cm below the lid's underside.
uv = bm.loops.layers.uv.active
uv0 = lid[0].loops[0][uv].uv.copy() if lid else (0.5, 0.5)
lid_low = min(v.co.z for f in lid for v in f.verts) if lid else cz - 0.05
bmesh.ops.delete(bm, geom=lid, context='FACES_ONLY')
loose = [v for v in bm.verts if not v.link_faces]
bmesh.ops.delete(bm, geom=loose, context='VERTS')
centre = bm.verts.new(Vector((cx, cy, lid_low - 0.08)))
ring = [bm.verts.new(Vector((cx + R * math.cos(a), cy + R * math.sin(a), lid_low - 0.08))) for a in [2 * math.pi * k / 24 for k in range(24)]]
for i in range(24):
    try:
        f = bm.faces.new((centre, ring[i], ring[(i + 1) % 24]))
    except ValueError:
        continue
    for l in f.loops:
        l[uv].uv = uv0
    if f.normal.z < 0:
        f.normal_flip()
bm.to_mesh(tur.data)
bm.free()
tur.name = "SM_ZS_Tiger_TurretOpen"
tur.data.name = "SM_ZS_Tiger_TurretOpen"
info["hatch"] = {"centre_m": [cx, cy, cz], "radius_m": R, "lid_faces": len(lid), "top_faces": len(top)}
print("TANKWRECK hatch", json.dumps(info["hatch"]))
export(tur, "SM_ZS_Tiger_TurretOpen")
export(lid_obj, "SM_ZS_Tiger_HatchLid")
lid_obj.hide_render = True
picture([tur], "wreck_turret", (cx + 1.2, cy + 1.6, 2.2), (cx, cy, 0.8))
json.dump(info, open(OUT + "wreck.json", "w"), indent=1)
print("TANKWRECK done")
