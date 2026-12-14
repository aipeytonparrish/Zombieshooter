"""Build /Game/ZS/Maps/L_Expedition: Operation Dead City, the open-world extraction map. Ours (versioned): the LZ,
navigation, rules and the valuables. The art is the PostApocalypticPack's demo city (a ruined valley town, about a
square kilometre, its own sky, sun, fog and clouds), streamed in always-loaded from /Game/PostApocalypticPack/Maps/demo
and never saved from here.

The helicopter drops the player at the LZ in a field on the south-east edge of town, facing the city. NavMesh is generated
at runtime only around the player (UZSOpenWorldNavigationSystem + the player's navigation invoker), so the bounds
volume can cover the whole valley. Re-run to rebuild.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAP = "/Game/ZS/Maps/L_Expedition"
ART = "/Game/PostApocalypticPack/Maps/demo"
LZ = (30000.0, -8250.0)     # a flat field (z ~1 m) on the city's south-east edge, east of the elevated highway
FACE_YAW = 135.0            # toward the city (it starts ~30 m away to the north and east)
OP_MIN = (-30000.0, -36000.0)
OP_MAX = (42000.0, 34000.0)

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if zs.eal.does_asset_exist(MAP):
    zs.eal.delete_asset(MAP)
umap = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "ZS", "Maps", "L_Expedition.umap")
if os.path.exists(umap):
    os.remove(umap)
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/ZS/Maps"], True)
if not les.new_level(MAP):
    raise RuntimeError("new_level failed")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

if not zs.eal.does_asset_exist(ART):
    raise RuntimeError(ART + " missing (PostApocalypticPack not in the project)")
unreal.EditorLevelUtils.add_level_to_world(world, ART, unreal.LevelStreamingAlwaysLoaded)
les.set_current_level_by_name("L_Expedition")
zs.log("city streamed in: " + ART)


def ground(x, y):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 30000), unreal.Vector(x, y, -30000),
                                                 unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[4].z if hit else None


gz = ground(*LZ)
if gz is None:
    raise RuntimeError("no ground under the LZ")
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(LZ[0], LZ[1], gz + 100.0), unreal.Rotator(0, 0, FACE_YAW))
ps.set_actor_label("PlayerStart_LZ")
zs.log("LZ ground z %.0f" % gz)

# NavMesh bounds over the whole operation area (generated only near the player at runtime).
cx, cy = (OP_MIN[0] + OP_MAX[0]) * 0.5, (OP_MIN[1] + OP_MAX[1]) * 0.5
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(cx, cy, 1500.0), unreal.Rotator(0, 0, 0))
nav.set_actor_scale3d(unreal.Vector((OP_MAX[0] - OP_MIN[0]) / 200.0, (OP_MAX[1] - OP_MIN[1]) / 200.0, 40.0))   # 200 cm brush
nav.set_actor_label("NavBounds_Operation")

ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.ZSGameMode_Expedition)
cfg = ws.get_editor_property("navigation_system_config")
if cfg:
    cfg.set_editor_property("navigation_system_class", unreal.SoftClassPath("/Script/Zombieshooter.ZSOpenWorldNavigationSystem"))
    zs.log("navigation system: " + str(cfg.get_editor_property("navigation_system_class")))
else:
    zs.log("WARNING: no navigation_system_config on the world settings")

les.save_current_level()
zs.log("Saved " + MAP)
