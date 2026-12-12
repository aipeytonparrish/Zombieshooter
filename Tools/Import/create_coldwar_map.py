"""Build /Game/ZS/Maps/L_ColdWar: the second survival map, a Cold War command bunker underground.

The art is the owner's "Underground Bunker" pack (git-ignored /Game/UndergroundBunker). Its showcase level is copied
once to /Game/UndergroundBunker/Levels/L_ZS_ColdWar_Art (the pack's own level is left untouched) with the pack's
cameras removed and every local light shadowless (performance; see Docs/EditorSetup.md), then streamed into this map.
This map is ours (versioned): player start, spawn points, ammo crates, NavMesh, invisible bounds, game mode.

Spawn and crate positions come from an in-game floor map (console: ZSFloorMap -700 1950 -1550 3450 100 <topZ>), so
zombies come out of the bunker's far rooms and stairwells, never inside the start room. Re-run to rebuild.
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAP = "/Game/ZS/Maps/L_ColdWar"
SRC_ART = "/Game/UndergroundBunker/Levels/L_Showcase"
ART = "/Game/UndergroundBunker/Levels/L_ZS_ColdWar_Art"

# The pack's own player start (ground floor, by the entrance) faces into the bunker.
PLAYER_START = (1177, -206, 190, 90)
# Bunker bounds (from the art): x -620..1879, y -1500..3390, z -99..960.
BOUNDS_MIN = (-650, -1550, -150)
BOUNDS_MAX = (1950, 3450, 1000)
# Filled in from the floor map (x, y, floor z). Spawns sit in the far rooms; crates by the main corridor.
SPAWNS = []
CRATES = []
import coldwar_wing  # noqa: E402
try:
    import coldwar_layout   # noqa: E402  (written after the floor-map pass)
    SPAWNS = coldwar_layout.SPAWNS
    CRATES = coldwar_layout.CRATES
    PLAYER_START = getattr(coldwar_layout, "PLAYER_START", PLAYER_START)
except ImportError:
    pass

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def make_art_level():
    if zs.eal.does_asset_exist(ART):
        zs.log("art copy exists: " + ART)
        return
    if not zs.eal.duplicate_asset(SRC_ART, ART):
        raise RuntimeError("duplicate failed: " + SRC_ART)
    built = SRC_ART + "_BuiltData"
    if zs.eal.does_asset_exist(built) and not zs.eal.does_asset_exist(ART + "_BuiltData"):
        zs.eal.duplicate_asset(built, ART + "_BuiltData")
    if not les.load_level(ART):
        raise RuntimeError("cannot open " + ART)
    removed = shadowless = 0
    for a in eas.get_all_level_actors():
        if isinstance(a, (unreal.CameraActor, unreal.PlayerStart)):
            eas.destroy_actor(a)
            removed += 1
            continue
        for lc in a.get_components_by_class(unreal.LocalLightComponent):
            if lc.get_editor_property("cast_shadows"):
                lc.set_cast_shadows(False)
                shadowless += 1
    les.save_current_level()
    zs.log("art level %s: removed %d cameras/starts, %d lights made shadowless" % (ART, removed, shadowless))


def place_box(mesh, yaw, lo, hi, label):
    """A mesh piece stretched to fill the world box lo..hi (its own bounds measured, then moved into place)."""
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, yaw))
    a.static_mesh_component.set_static_mesh(mesh)
    o, e = a.get_actor_bounds(False)
    sc = a.get_actor_scale3d()
    # The wall runs along x in the world (yaw 0 / 180) or y (yaw 90): scale its local axes to the box.
    want = unreal.Vector(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2])
    have = unreal.Vector(max(1.0, 2 * e.x), max(1.0, 2 * e.y), max(1.0, 2 * e.z))
    along_x = abs(round(yaw / 90.0)) % 2 == 0
    sx = (want.x / have.x) if along_x else (want.y / have.y)
    sy = (want.y / have.y) if along_x else (want.x / have.x)
    a.set_actor_scale3d(unreal.Vector(sc.x * sx, sc.y * sy, sc.z * want.z / have.z))
    o, e = a.get_actor_bounds(False)
    a.set_actor_location(unreal.Vector((lo[0] + hi[0]) * 0.5 - o.x, (lo[1] + hi[1]) * 0.5 - o.y, lo[2] - (o.z - e.z)), False, False)
    a.static_mesh_component.set_editor_property("cast_shadow", False)
    a.set_actor_label(label)
    return a


def open_hall_door():
    """The showcase hall is walled in at y -680: cut a doorway in its south-east wall so the south wing joins it."""
    if not les.load_level(ART):
        raise RuntimeError("cannot open " + ART)
    actors = eas.get_all_level_actors()
    # Clear the crates and barrels stacked against that wall, inside the hall.
    cleared = 0
    for a in actors:
        if not isinstance(a, unreal.StaticMeshActor) or a.get_actor_label().startswith(("ZS_", "SM_Wall", "SM_Floor", "SM_Ceiling")):
            continue
        o, e = a.get_actor_bounds(False)
        if 1200 < o.x < 1620 and -700 < o.y < -330 and o.z + e.z < 260 and e.z > 5:
            eas.destroy_actor(a)
            cleared += 1
    if cleared:
        les.save_current_level()
        zs.log("hall door: cleared %d props" % cleared)
    if any(a.get_actor_label().startswith("ZS_HallDoor") for a in eas.get_all_level_actors()):
        zs.log("hall door already cut")
        return
    actors = eas.get_all_level_actors()   # again: the props above are gone
    # The south wall segment nearest x 1410, y -680 (SM_Wall82 in the showcase).
    best, best_d = None, 1e9
    for a in actors:
        if not isinstance(a, unreal.StaticMeshActor) or not a.get_actor_label().startswith("SM_Wall"):
            continue
        o, e = a.get_actor_bounds(False)
        if e.x < e.y or e.z < 100:
            continue   # runs along y, or too low
        d = abs(o.x - 1410) + abs(o.y + 680) * 4
        if d < best_d:
            best, best_d = a, d
    if best is None or best_d > 300:
        raise RuntimeError("hall door: the south wall at x 1410, y -680 was not found - the wing would be sealed off")
    wall = best
    mesh = wall.static_mesh_component.static_mesh
    yaw = wall.get_actor_rotation().yaw
    o, e = wall.get_actor_bounds(False)
    x0, x1, y0, y1, z0, z1 = o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z
    eas.destroy_actor(wall)
    # 2 m wide, 2.3 m high opening in the middle of the 3 m segment.
    cx = (x0 + x1) * 0.5
    place_box(mesh, yaw, (x0, y0, z0), (cx - 100, y1, z1), "ZS_HallDoor_JambW")
    place_box(mesh, yaw, (cx + 100, y0, z0), (x1, y1, z1), "ZS_HallDoor_JambE")
    place_box(mesh, yaw, (cx - 100, y0, z0 + 230), (cx + 100, y1, z1), "ZS_HallDoor_Header")
    # Light the passage behind it (the showcase left it dark).
    for i, ly in enumerate((-900.0, -1200.0)):
        la = eas.spawn_actor_from_class(unreal.RectLight, unreal.Vector(cx, ly, z1 - 15), unreal.Rotator(0, -90, 0))
        lc = la.get_component_by_class(unreal.RectLightComponent)
        lc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        lc.set_editor_property("intensity", 2.0)
        lc.set_editor_property("attenuation_radius", 650.0)
        lc.set_editor_property("source_width", 140.0)
        lc.set_editor_property("source_height", 24.0)
        lc.set_editor_property("light_color", unreal.Color(200, 225, 255, 255))
        lc.set_cast_shadows(False)
        la.set_actor_label("ZS_HallDoor_Light%d" % i)
    les.save_current_level()
    zs.log("hall door cut at x %.0f y %.0f" % (cx, (y0 + y1) * 0.5))


make_art_level()
open_hall_door()

if zs.eal.does_asset_exist(MAP):
    zs.eal.delete_asset(MAP)
umap = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "ZS", "Maps", "L_ColdWar.umap")
if os.path.exists(umap):
    os.remove(umap)
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/ZS/Maps"], True)
if not les.new_level(MAP):
    raise RuntimeError("new_level failed")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

x, y, z, yaw = PLAYER_START
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
ps.set_actor_label("PlayerStart")

# The south wing (its own walls close it; the hall's invisible walls stop where it starts).
wing = coldwar_wing.Wing(eas).build()
(wx0, wy0), (wx1, wy1) = wing.bounds()
HALL_SOUTH = -1400.0
zs.log("wing: %d pieces, %d spawn rooms, bounds x %.0f..%.0f y %.0f..%.0f" % (wing.count, len(wing.spawns), wx0, wx1, wy0, wy1))
NAV_MIN = (min(BOUNDS_MIN[0], wx0), min(BOUNDS_MIN[1], wy0), BOUNDS_MIN[2])
NAV_MAX = (max(BOUNDS_MAX[0], wx1), BOUNDS_MAX[1], BOUNDS_MAX[2])
cx = [(NAV_MIN[i] + NAV_MAX[i]) * 0.5 for i in range(3)]
ex = [(NAV_MAX[i] - NAV_MIN[i]) for i in range(3)]
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(*cx), unreal.Rotator(0, 0, 0))
nav.set_actor_scale3d(unreal.Vector(ex[0] / 200.0, ex[1] / 200.0, ex[2] / 200.0))   # default brush is 200 cm
nav.set_actor_label("NavMeshBounds")

# Invisible walls just outside the old hall (nothing walks out through a gap in the art). The south side is the wing.
cube = unreal.load_object(None, "/Engine/BasicShapes/Cube.Cube")
hx = (BOUNDS_MIN[0] + BOUNDS_MAX[0]) * 0.5
hy = (HALL_SOUTH + BOUNDS_MAX[1]) * 0.5
hlen = BOUNDS_MAX[1] - HALL_SOUTH
hz = (BOUNDS_MIN[2] + BOUNDS_MAX[2]) * 0.5
for i, (wx, wy, sx, sy) in enumerate([
    (hx, BOUNDS_MAX[1] + 50, BOUNDS_MAX[0] - BOUNDS_MIN[0] + 200, 100),
    (BOUNDS_MIN[0] - 50, hy, 100, hlen), (BOUNDS_MAX[0] + 50, hy, 100, hlen),
]):
    w = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(wx, wy, hz), unreal.Rotator(0, 0, 0))
    w.static_mesh_component.set_static_mesh(cube)
    w.set_actor_scale3d(unreal.Vector(sx / 100.0, sy / 100.0, (BOUNDS_MAX[2] - BOUNDS_MIN[2]) / 100.0 + 2))
    w.set_actor_hidden_in_game(True)
    w.static_mesh_component.set_editor_property("cast_shadow", False)
    w.set_actor_label("PlayAreaWall_%d" % i)

for i, (sx, sy, sz) in enumerate(SPAWNS):
    sp = eas.spawn_actor_from_class(unreal.ZSSpawnPoint, unreal.Vector(sx, sy, sz + 95), unreal.Rotator(0, 0, 0))
    sp.set_actor_label("ZSSpawnPoint_%02d" % i)
for i, (cx_, cy_, cz_, cyaw) in enumerate(list(CRATES) + wing.crates):
    c = eas.spawn_actor_from_class(unreal.ZSAmmoCrate, unreal.Vector(cx_, cy_, cz_), unreal.Rotator(0, 0, cyaw))
    c.set_actor_label("ZSAmmoCrate_%02d" % i)

ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.ZSGameMode_Survival)

unreal.EditorLevelUtils.add_level_to_world(world, ART, unreal.LevelStreamingAlwaysLoaded)
les.set_current_level_by_name("L_ColdWar")
les.save_current_level()
zs.log("Saved %s: %d spawns, %d crates" % (MAP, len(SPAWNS), len(CRATES)))
