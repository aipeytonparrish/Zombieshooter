"""Build /Game/ZS/Maps/L_Harbor: Operation Last Light, the second open-world extraction map. Ours (versioned): the LZ,
navigation and the operation's name. The art is the CityCore_HongKong pack's night city (dense neon streets, about
420 m x 540 m, its own night sky, moon, fog and grade), streamed in always-loaded from
/Game/CityCore_HongKong/Scenes/HongKong_Night_FinalPrefab and never saved from here.

The PlayerStart carries the operation's identity as tags (read by AZSGameMode_Expedition::BeginPlay):
"ZSOpName=...", "ZSOpRegion=..." and "ZSAreaFromNav" (the play area is this map's NavMeshBoundsVolume).
Re-run to rebuild; pass nothing (the LZ below was chosen from an in-game height map of the streets).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAP = "/Game/ZS/Maps/L_Harbor"
ART = "/Game/CityCore_HongKong/Scenes/HongKong_Night_FinalPrefab"
LZ = (int(os.environ.get("ZS_LZ_X", "9000")), int(os.environ.get("ZS_LZ_Y", "-25000")))
FACE_YAW = float(os.environ.get("ZS_LZ_YAW", "90"))
OP_MIN = (-5000.0, -28000.0)
OP_MAX = (35000.0, 5500.0)
TAGS = ["ZSOpName=OPERATION LAST LIGHT", "ZSOpRegion=HARBOR DISTRICT", "ZSAreaFromNav"]

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if zs.eal.does_asset_exist(MAP):
    zs.eal.delete_asset(MAP)
umap = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "ZS", "Maps", "L_Harbor.umap")
if os.path.exists(umap):
    os.remove(umap)
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/ZS/Maps"], True)
if not les.new_level(MAP):
    raise RuntimeError("new_level failed")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

if not zs.eal.does_asset_exist(ART):
    raise RuntimeError(ART + " missing (CityCore_HongKong not in the project)")
unreal.EditorLevelUtils.add_level_to_world(world, ART, unreal.LevelStreamingAlwaysLoaded)
les.set_current_level_by_name("L_Harbor")
zs.log("city streamed in: " + ART)


def ground(x, y):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 30000), unreal.Vector(x, y, -30000),
                                                 unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[4].z if hit else None


gz = ground(*LZ)
if gz is None:
    gz = 0.0
    zs.log("no ground under the LZ in the editor (the city's instanced pieces have no editor collision): z 0")
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(LZ[0], LZ[1], gz + 100.0), unreal.Rotator(0, 0, FACE_YAW))
ps.set_actor_label("PlayerStart_LZ")
ps.tags = [unreal.Name(t) for t in TAGS]
zs.log("LZ %s ground z %.0f, tags %s" % (str(LZ), gz, TAGS))

cx, cy = (OP_MIN[0] + OP_MAX[0]) * 0.5, (OP_MIN[1] + OP_MAX[1]) * 0.5
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(cx, cy, 1500.0), unreal.Rotator(0, 0, 0))
nav.set_actor_scale3d(unreal.Vector((OP_MAX[0] - OP_MIN[0]) / 200.0, (OP_MAX[1] - OP_MIN[1]) / 200.0, 40.0))   # 200 cm brush
nav.set_actor_label("NavBounds_Operation")

ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.ZSGameMode_Expedition)
cfg = ws.get_editor_property("navigation_system_config")
if cfg:
    cfg.set_editor_property("navigation_system_class", unreal.SoftClassPath("/Script/Zombieshooter.ZSOpenWorldNavigationSystem"))
else:
    zs.log("WARNING: no navigation_system_config on the world settings")

les.save_current_level()
zs.log("Saved " + MAP)
