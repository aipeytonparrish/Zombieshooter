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


make_art_level()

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

cx = [(BOUNDS_MIN[i] + BOUNDS_MAX[i]) * 0.5 for i in range(3)]
ex = [(BOUNDS_MAX[i] - BOUNDS_MIN[i]) for i in range(3)]
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(*cx), unreal.Rotator(0, 0, 0))
nav.set_actor_scale3d(unreal.Vector(ex[0] / 200.0, ex[1] / 200.0, ex[2] / 200.0))   # default brush is 200 cm
nav.set_actor_label("NavMeshBounds")

# Invisible walls just outside the bunker (nothing walks out through a gap in the art).
cube = unreal.load_object(None, "/Engine/BasicShapes/Cube.Cube")
for i, (wx, wy, sx, sy) in enumerate([
    (cx[0], BOUNDS_MIN[1] - 50, ex[0] + 200, 100), (cx[0], BOUNDS_MAX[1] + 50, ex[0] + 200, 100),
    (BOUNDS_MIN[0] - 50, cx[1], 100, ex[1] + 200), (BOUNDS_MAX[0] + 50, cx[1], 100, ex[1] + 200),
]):
    w = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(wx, wy, cx[2]), unreal.Rotator(0, 0, 0))
    w.static_mesh_component.set_static_mesh(cube)
    w.set_actor_scale3d(unreal.Vector(sx / 100.0, sy / 100.0, ex[2] / 100.0 + 2))
    w.set_actor_hidden_in_game(True)
    w.static_mesh_component.set_editor_property("cast_shadow", False)
    w.set_actor_label("PlayAreaWall_%d" % i)

for i, (sx, sy, sz) in enumerate(SPAWNS):
    sp = eas.spawn_actor_from_class(unreal.ZSSpawnPoint, unreal.Vector(sx, sy, sz + 95), unreal.Rotator(0, 0, 0))
    sp.set_actor_label("ZSSpawnPoint_%02d" % i)
for i, (cx_, cy_, cz_, cyaw) in enumerate(CRATES):
    c = eas.spawn_actor_from_class(unreal.ZSAmmoCrate, unreal.Vector(cx_, cy_, cz_), unreal.Rotator(0, 0, cyaw))
    c.set_actor_label("ZSAmmoCrate_%02d" % i)

ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.ZSGameMode_Survival)

unreal.EditorLevelUtils.add_level_to_world(world, ART, unreal.LevelStreamingAlwaysLoaded)
les.set_current_level_by_name("L_ColdWar")
les.save_current_level()
zs.log("Saved %s: %d spawns, %d crates" % (MAP, len(SPAWNS), len(CRATES)))
