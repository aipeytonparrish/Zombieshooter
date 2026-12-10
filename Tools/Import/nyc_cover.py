"""Cover for the third-person cover shooter (2026-12): concrete barriers in the compound's indoor fight rooms (start room,
warehouse) so every area has waist-high cover to fight from. The street already has the checkpoint's barrier lines,
sandbag nests and wrecks (nyc_fortify.py). Placed clear of doors, windows and the player start.

Used by create_nyc_map.py; run on its own (nyc_add_cover.py) to add / refresh it in the existing map without a rebuild.
"""
import unreal

import nyc_compound as nc

PACK = "/Game/PostApocalypticPack/Models/GatesWallsBarriers/%s"
FLOOR = nc.FLOOR
LABEL = "Cover_"

# (mesh, x, y, yaw). Start room: x -600..2200, y 6100..7700, player start (800, 6900), doors at (1200, 6100) street and
# (800, 7700) hallway, windows on the side walls at y 6500 / 7100. Warehouse: x -1000..3000, y 10500..12500.
PIECES = [
    ("SM_concrete-barrier1", 250, 6650, 0),
    ("SM_concrete-barrier2", 1550, 7250, 0),
    ("SM_concrete-barrier3", 1850, 6550, 90),
    ("SM_concrete-barrier2", -150, 7300, 90),
    ("SM_concrete-barrier1", 0, 11300, 0),
    ("SM_concrete-barrier3", 1000, 11700, 0),
    ("SM_concrete-barrier1", 2100, 11200, 90),
    ("SM_concrete-barrier2", 1600, 12100, 0),
]


def add_cover(eas, log=print):
    n = 0
    for name, x, y, yaw in PIECES:
        m = unreal.load_asset(PACK % name)
        if not m:
            log("WARNING: cover mesh missing: %s" % name)
            continue
        b = m.get_bounding_box()
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, FLOOR - b.min.z), unreal.Rotator(0, 0, yaw))
        a.static_mesh_component.set_static_mesh(m)
        a.static_mesh_component.set_editor_property("cast_shadow", True)
        a.set_actor_label("%s%s_%d" % (LABEL, name, n))
        a.set_folder_path("Dressing/Cover")
        log("cover %s at (%d, %d) size %s" % (name, x, y, (b.max - b.min)))
        n += 1
    return n
