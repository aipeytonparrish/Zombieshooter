"""New York street pass with the owner's New Pack (2026-12-11): the Abandoned Cars pack's wrecks (plain / rusted /
police / taxi) parked along both curbs, a police stop and a police roadblock as cover islands in the street, plus
blood around the police cars. Cars are scaled to real size (the pack is ~1.3x).

Each car is checked before it goes down: on the street level (ground trace), clear of zombie spawns, doors and the
player start, and not overlapping anything already there (it slides along the curb, else it's skipped).

Run (editor closed): UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
Re-running replaces the previous pass (actors labelled NP_).
"""
import math
import unreal

LABEL = "NP_"
CARS = "/Game/ZS_Imported/Props/Cars/%s"
BLOOD = "/Game/blooddecals/M_blood_%d"
SCALE = 0.78
STREET_Z = -110

# (mesh, x, y, yaw). The street runs along Y between building fronts at x ~-1250 and ~3400; the car meshes' length is Y.
PLACES = [
    # West curb, parked nose to tail with gaps.
    ("SM_Car_Sedan_Taxi", -650, 5000, 3), ("SM_Car_Hatchback_Rust", -650, 1300, -2), ("SM_Car_Minivan", -650, -300, 178),
    ("SM_Car_Pickup_Rust", -700, -3200, 2), ("SM_CAR_CompactSedan", -650, -5300, 181), ("SM_CAR_Van_Rust", -650, -7500, 0),
    # East curb.
    ("SM_CAR_Van_Cargo", 2550, 4600, 180), ("SM_Car_Sedan_Rust", 2550, 3000, 1), ("SM_CAR_Crossover_Rust", 2550, -600, 182),
    ("SM_Car_Minivan_Taxi", 2550, -3000, 0), ("SM_Car_Pickup_Util", 2550, -5600, 178), ("SM_CAR_CompactSedan_Rust", 2550, -7800, 0),
    # A police stop gone wrong mid-street: two cruisers nosed in at angles - a cover island.
    ("SM_Car_Sedan_Police", 1100, 2300, 35), ("SM_CAR_Crossover_Police", 1950, 1950, -20),
    # The roadblock at the south end.
    ("SM_CAR_Van_Cargo_Police", 1500, -6600, -60), ("SM_CAR_CompactSedan_Police", 450, -7300, 25),
    # Abandoned mid-street.
    ("SM_Car_Hatchback", 800, -900, 70),
    # The armored fuel transport (its own pack), slewed across the street south of the overpass: the street's big cover piece.
    ("/Game/ZS_Imported/Props/FuelTruck/SM_FuelTruck", 1100, -2600, 75), ("SM_CAR_Crossover", 1600, 3300, 100), ("SM_Car_Sedan", 1900, -4300, -15),
]
KEEP_CLEAR = ("ZSSpawnPoint", "ZSBuyDoor", "PlayerStart", "ZSBarricade", "ZSAmmoCrate", "ZSWallBuy", "ZSMysteryBox")


def run(log=print):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level("/Game/ZS/Maps/L_NYC"):
        raise RuntimeError("load L_NYC failed")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    old = [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith(LABEL)]
    for a in old:
        eas.destroy_actor(a)
    keep = [a.get_actor_location() for a in eas.get_all_level_actors() if any(k in a.get_class().get_name() for k in KEEP_CLEAR)]

    def ground(x, y):
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 600), unreal.Vector(x, y, -1500),
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
        t = hit.to_tuple() if hit else None
        return t[4].z if t and t[0] else None

    def blocked(x, y, yaw, half, gz):
        if any(math.hypot(k.x - x, k.y - y) < 450 for k in keep):
            return "near spawn/door"
        ext = unreal.Vector(half.x * 0.9, half.y * 0.9, 60)
        hits = unreal.SystemLibrary.box_overlap_actors(world, unreal.Vector(x, y, STREET_Z + 120), ext,
                                                       [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], None, [])
        if isinstance(hits, tuple):
            hits = hits[-1]
        hits = [h for h in (hits or []) if h.get_class().get_name() == "StaticMeshActor" and not h.get_actor_label().startswith("Landscape")]
        # The street surface itself overlaps the box's bottom only if the ground is raised; ignore huge art chunks
        # (ground / building meshes) whose bounds dwarf a car.
        real = []
        for h in hits:
            o, e = h.get_actor_bounds(False)
            if e.x < 1500 and e.y < 1500:
                real.append(h.get_actor_label())
        if real:
            return ", ".join(real[:3])
        # Nothing solid over the car's footprint (rubble mounds, overhangs) and no wall (incl. the invisible play-area
        # walls) cutting through it at waist height.
        yr = math.radians(yaw)
        fwd = unreal.Vector(-math.sin(yr), math.cos(yr), 0)     # the meshes' length runs along local Y
        side = unreal.Vector(math.cos(yr), math.sin(yr), 0)
        top = gz + half.z * 2 + 10
        for fx in (-1.0, 0.0, 1.0):
            for fy in (-1.0, 0.0, 1.0):
                px = x + side.x * half.x * fx + fwd.x * half.y * fy
                py = y + side.y * half.x * fx + fwd.y * half.y * fy
                h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(px, py, top + 900), unreal.Vector(px, py, top),
                                                           unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
                t = h.to_tuple() if h else None
                if t and t[0]:
                    return "covered by " + (t[9].get_actor_label() if t[9] else "?")
        mid = gz + half.z
        for d, ext in ((fwd, half.y), (side, half.x)):
            for sgn in (1, -1):
                h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, mid),
                                                           unreal.Vector(x + d.x * ext * sgn * 1.1, y + d.y * ext * sgn * 1.1, mid),
                                                           unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
                t = h.to_tuple() if h else None
                if t and t[0]:
                    return "wall " + (t[9].get_actor_label() if t[9] else "?")
        return None

    n = 0
    for name, x, y, yaw in PLACES:
        m = unreal.load_asset(name if name.startswith("/") else CARS % name)
        scale = 1.0 if name.startswith("/") else SCALE
        if not m:
            log("missing " + name)
            continue
        b = m.get_bounding_box()
        half = (b.max - b.min) * 0.5 * scale
        placed = False
        for dy in (0, 250, -250, 500, -500, 800, -800):
            gz = ground(x, y + dy)
            if gz is None or gz > STREET_Z + 130:
                log("  %s at (%d, %d): ground %s" % (name, x, y + dy, gz))
                continue
            why = blocked(x, y + dy, yaw, half, gz)
            if why:
                log("  %s at (%d, %d): %s" % (name, x, y + dy, why))
                continue
            a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y + dy, gz - b.min.z * scale), unreal.Rotator(0, 0, yaw))
            a.static_mesh_component.set_static_mesh(m)
            a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
            a.set_actor_label("%s%s_%d" % (LABEL, name.split("/")[-1], n))
            a.set_folder_path("Dressing/NewPack/Cars")
            if "Police" in name:
                d = eas.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(x + 120, y + dy - 160, gz + 5), unreal.Rotator(-90, 0, yaw))
                mat = unreal.load_asset(BLOOD % (1 + n % 20))
                if mat:
                    d.decal.set_editor_property("decal_material", mat)
                d.set_actor_scale3d(unreal.Vector(0.4, 1.6, 1.6))
                d.set_actor_label("%sBlood_%d" % (LABEL, n))
                d.set_folder_path("Dressing/NewPack/Blood")
            log("car %s at (%d, %d) yaw %d" % (name, x, y + dy, yaw))
            n += 1
            placed = True
            break
        if not placed:
            log("SKIPPED " + name)
    les.save_current_level()
    log("done: removed %d, placed %d of %d" % (len(old), n, len(PLACES)))


run(lambda s: unreal.log_warning("[ZSImport] " + s))
