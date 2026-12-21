# The owner's two Meshy tanks (the Tiger and the Sherman, each one solid surface) cut into a hull and a turret that
# turns: every face above the hull roof inside the turret's footprint, and the gun barrel, goes to the turret; the hull
# gets a dark plate over the hole the turret leaves, so nothing shows through as it traverses. The turret's origin is
# put on its ring (the point it turns about), and the numbers the game needs - where that ring sits on the hull and
# where the muzzle is - are written to tanks.json in the game's units (cm; Unreal's axes: Blender's Y flipped).
# Run: blender -b --factory-startup --python Tools/Blender/split_tanks.py
# Reads Saved/Blender/Meshy/<name>/<name>.fbx; writes Saved/Blender/Meshy/Tanks/<name>_Hull.fbx, _Turret.fbx, tanks.json
# for Tools/Import/import_tanks.py.
import bpy, bmesh, json, math, os
from mathutils import Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "Saved", "Blender", "Meshy").replace("\\", "/")
OUT = SRC + "/Tanks/"
os.makedirs(OUT, exist_ok=True)

# Per tank (Blender metres, the gun along -Y): the hull roof's height where the turret sits, the turret's footprint
# (half width, front and back along Y, corner rounding), its turning point, and the barrel's corridor (half width,
# lowest point).
TANKS = {
    "SM_ZS_Tiger":   dict(deck=0.235, half_w=0.97, front=-0.86, back=1.36, round=0.30, pivot=(0.0, 0.26), barrel_w=0.30, barrel_z=0.42),
    "SM_ZS_Sherman": dict(deck=0.265, half_w=0.90, front=-1.46, back=0.96, round=0.45, pivot=(0.0, -0.02), barrel_w=0.32, barrel_z=0.40),
}

def inside(x, y, t):
    """Inside the turret's footprint: a rounded rectangle."""
    hw, f, b, r = t["half_w"], t["front"], t["back"], t["round"]
    if abs(x) > hw or y < f or y > b:
        return False
    cx = min(max(x, -hw + r), hw - r)
    cy = min(max(y, f + r), b - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r

def to_ue(v):
    return [round(v.x * 100.0, 2), round(-v.y * 100.0, 2), round(v.z * 100.0, 2)]

info = {}
for name, t in TANKS.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath="%s/%s/%s.fbx" % (SRC, name, name))
    src = [o for o in bpy.context.scene.objects if o.type == 'MESH'][0]
    bpy.context.view_layer.objects.active = src
    src.select_set(True)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    me = src.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.faces.ensure_lookup_table()
    uv = bm.loops.layers.uv.active
    deck = t["deck"]
    turret_faces = []
    for f in bm.faces:
        c = f.calc_center_median()
        if c.z > deck and inside(c.x, c.y, t):
            turret_faces.append(f)
        elif c.z > t["barrel_z"] and abs(c.x - t["pivot"][0]) < t["barrel_w"] and c.y < t["front"]:
            turret_faces.append(f)
    # The roof colour, for the plate: the hull face nearest the middle of the footprint, just under the deck.
    mid = Vector((t["pivot"][0], t["pivot"][1], deck))
    best, roof_uv = 1e9, (0.5, 0.5)
    tset = set(turret_faces)
    for f in bm.faces:
        if f in tset:
            continue
        c = f.calc_center_median()
        if c.z > deck + 0.05 or c.z < deck - 0.25:
            continue
        d = (Vector((c.x, c.y, deck)) - mid).length + abs(c.z - deck) * 3.0
        if d < best and uv is not None:
            best = d
            roof_uv = tuple(f.loops[0][uv].uv)
    # Split: the turret's faces into their own mesh.
    tb = bmesh.new()
    vmap = {}
    for f in turret_faces:
        vs = []
        for v in f.verts:
            if v.index not in vmap:
                vmap[v.index] = tb.verts.new(v.co)
            vs.append(vmap[v.index])
        try:
            nf = tb.faces.new(vs)
        except ValueError:
            continue
        nf.material_index = f.material_index
        nf.smooth = f.smooth
    tb.verts.ensure_lookup_table(); tb.faces.ensure_lookup_table()
    tuv = tb.loops.layers.uv.new("UVMap")
    for f, nf in zip([f for f in turret_faces], tb.faces):
        for l, nl in zip(f.loops, nf.loops):
            nl[tuv].uv = l[uv].uv
    bmesh.ops.delete(bm, geom=turret_faces, context='FACES_ONLY')
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context='VERTS')
    # The plate over the turret's hole: a rounded rectangle a little inside the footprint, just under the deck.
    segs = []
    hw, f0, b0, r = t["half_w"] * 0.97, t["front"] + 0.03, t["back"] - 0.03, t["round"]
    corners = [(hw - r, b0 - r, 0.0), (-hw + r, b0 - r, 90.0), (-hw + r, f0 + r, 180.0), (hw - r, f0 + r, 270.0)]
    for cx, cy, a0 in corners:
        for k in range(7):
            a = math.radians(a0 + 90.0 * k / 6.0)
            segs.append(Vector((cx + r * math.cos(a), cy + r * math.sin(a), deck - 0.015)))
    centre = bm.verts.new(Vector((t["pivot"][0], t["pivot"][1], deck - 0.015)))
    ring = [bm.verts.new(p) for p in segs]
    uvl = bm.loops.layers.uv.active
    for i in range(len(ring)):
        a, b = ring[i], ring[(i + 1) % len(ring)]
        try:
            pf = bm.faces.new((centre, a, b))
        except ValueError:
            continue
        for l in pf.loops:
            l[uvl].uv = roof_uv
        if pf.normal.z < 0:
            pf.normal_flip()
    hull_me = bpy.data.meshes.new(name + "_Hull")
    bm.to_mesh(hull_me)
    bm.free()
    turret_me = bpy.data.meshes.new(name + "_Turret")
    # The turret's origin on its ring: everything moved so the pivot is (0,0,0).
    pv = Vector((t["pivot"][0], t["pivot"][1], deck))
    for v in tb.verts:
        v.co -= pv
    tb.to_mesh(turret_me)
    # The muzzle: the middle of the barrel's last 6 cm (the far end along -Y), in the turret's frame.
    tip_y = min(v.co.y for v in tb.verts)
    tip = [v.co for v in tb.verts if v.co.y < tip_y + 0.06]
    muzzle = sum(tip, Vector()) / max(1, len(tip))
    muzzle.y = tip_y
    tb.free()
    mats = list(me.materials)
    for nm, mesh in ((name + "_Hull", hull_me), (name + "_Turret", turret_me)):
        for m in mats:
            mesh.materials.append(m)
        ob = bpy.data.objects.new(nm, mesh)
        bpy.context.scene.collection.objects.link(ob)
    bpy.data.objects.remove(src, do_unlink=True)
    for nm in (name + "_Hull", name + "_Turret"):
        ob = bpy.data.objects[nm]
        bpy.ops.object.select_all(action='DESELECT')
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.shade_smooth()
        bpy.ops.export_scene.fbx(filepath=OUT + nm + ".fbx", use_selection=True, object_types={'MESH'}, apply_unit_scale=True,
                                 global_scale=1.0, mesh_smooth_type='FACE', path_mode='STRIP')
    hv = len(hull_me.vertices); tv = len(turret_me.vertices)
    info[name] = {"pivot_cm": to_ue(pv), "muzzle_cm": to_ue(muzzle), "turret_faces": len(turret_me.polygons),
                  "hull_faces": len(hull_me.polygons), "roof_uv": list(roof_uv), "hull_verts": hv, "turret_verts": tv}
    print("TANKSPLIT", name, json.dumps(info[name]))
json.dump(info, open(OUT + "tanks.json", "w"), indent=1)
