"""Report a map's real extent and contents (read-only): actor counts by class, static-mesh bounds, the busiest
mesh folders, lights, landscape, nav mesh and player starts. Usage: run as an editor python script with
ZS_MAPS set to a ';'-separated list of map paths (defaults to the candidates for the open world)."""
import os
import sys
from collections import Counter

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAPS = os.environ.get("ZS_MAPS", "/Game/PostApocalypticPack/Maps/demo;/Game/CityCore_HongKong/Scenes/HongKong_Day").split(";")

for path in MAPS:
    world = unreal.EditorLoadingAndSavingUtils.load_map(path)
    if not world:
        zs.log("%s: failed to load" % path)
        continue
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
    classes = Counter(a.get_class().get_name() for a in actors)
    lo = [1e18, 1e18, 1e18]
    hi = [-1e18, -1e18, -1e18]
    folders = Counter()
    meshes = 0
    for a in actors:
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            sm = c.static_mesh
            if not sm:
                continue
            meshes += 1
            folders["/".join(sm.get_path_name().split("/")[:5])] += 1
            o, e = a.get_actor_bounds(False)
            if e.x > 50000 or e.y > 50000:
                continue   # sky domes, ocean planes
            for i, (oc, ec) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
                lo[i] = min(lo[i], oc - ec)
                hi[i] = max(hi[i], oc + ec)
            break
    zs.log("%s: %d actors, %d mesh comps; extent X %.0f..%.0f Y %.0f..%.0f Z %.0f..%.0f (%.0f x %.0f m)" % (
        path, len(actors), meshes, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], (hi[0] - lo[0]) / 100, (hi[1] - lo[1]) / 100))
    zs.log("  classes: %s" % ", ".join("%s=%d" % kv for kv in classes.most_common(14)))
    zs.log("  mesh folders: %s" % ", ".join("%s=%d" % kv for kv in folders.most_common(8)))
    starts = [a.get_actor_location() for a in actors if a.get_class().get_name() == "PlayerStart"]
    zs.log("  player starts: %s" % ["(%.0f,%.0f,%.0f)" % (s.x, s.y, s.z) for s in starts[:4]])
