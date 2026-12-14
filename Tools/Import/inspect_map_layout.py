"""Print a coarse top-down layout of a map (read-only) so gameplay spots can be chosen: one character per cell,
B building, R road, x rubble, C car, G gate/wall/barrier, p prop, . landscape only, blank nothing. Then the ground
height per cell (landscape trace) for the busiest rows. ZS_MAP / ZS_CELL (cm) override the defaults."""
import os
import sys
from collections import defaultdict

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAP = os.environ.get("ZS_MAP", "/Game/PostApocalypticPack/Maps/demo")
CELL = float(os.environ.get("ZS_CELL", "2500"))
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor)
PRI = {"B": 6, "G": 5, "C": 4, "x": 3, "R": 2, "p": 1}
cells = defaultdict(lambda: "")
counts = defaultdict(lambda: defaultdict(int))
xs, ys = [], []
for a in actors:
    sm = a.static_mesh_component.static_mesh if a.static_mesh_component else None
    if not sm:
        continue
    p = sm.get_path_name()
    if "/Buildings/" in p:
        k = "B"
    elif "/Roads/" in p:
        k = "R"
    elif "/Rubble/" in p:
        k = "x"
    elif "/Cars/" in p:
        k = "C"
    elif "/GatesWallsBarriers/" in p:
        k = "G"
    else:
        k = "p"
    o, e = a.get_actor_bounds(False)
    if e.x > 20000 or e.y > 20000:
        continue
    cx, cy = int(o.x // CELL), int(o.y // CELL)
    xs.append(cx)
    ys.append(cy)
    counts[(cx, cy)][k] += 1
    if PRI[k] > PRI.get(cells[(cx, cy)], 0):
        cells[(cx, cy)] = k
x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
zs.log("%s layout, cell %.0f cm, X cells %d..%d (rows), Y cells %d..%d (columns)" % (MAP, CELL, x0, x1, y0, y1))
zs.log("     " + "".join(str(abs(c) % 10) for c in range(y0, y1 + 1)))
for cx in range(x0, x1 + 1):
    zs.log("%4d " % cx + "".join(cells.get((cx, cy), "") or " " for cy in range(y0, y1 + 1)))
# Ground heights along the busiest area, sampled by a downward trace.
for cx in range(x0, x1 + 1, 2):
    row = []
    for cy in range(y0, y1 + 1, 2):
        start = unreal.Vector((cx + 0.5) * CELL, (cy + 0.5) * CELL, 30000)
        end = unreal.Vector((cx + 0.5) * CELL, (cy + 0.5) * CELL, -30000)
        hit = unreal.SystemLibrary.line_trace_single(world, start, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
        row.append("%5d" % int(hit.to_tuple()[4].z / 100) if hit else "    -")
    zs.log("h%4d " % cx + "".join(row))
