"""The south wing of the Cold War bunker (L_ColdWar), built from the Underground Bunker pack's modular pieces.

The pack's showcase level is one long hall about 26 x 30 m, walled in at y -680 (create_coldwar_map.open_hall_door cuts
the doorway through to here); the space south of that wall is open down to y -1400. This wing joins it there
and roughly doubles the map: a decontamination hall, a mess hall, two side corridors, a big generator hall and six
spawn rooms. Zombies spawn only inside the spawn rooms, behind boarded doorways (AZSBarricade), so they are heard and
seen tearing their way in instead of appearing in front of the player.

Grid: 4 m cells. Column c is at x = X0 + 400 c, row r at y = Y0 - 400 r (rows run south, away from the old hall).
Floors are SM_Floor (400 x 400, top at z 20, level with the hall), walls SM_Wall4x4 (4 m), ceilings SM_Floor flipped
at z 420..460. Doorways between zones are cut as a 1.7 m opening (jambs and a header).
"""
import math
import unreal

M = "/Game/UndergroundBunker/Meshes/"
X0, Y0, CELL = -400.0, -1600.0, 400.0
FLOOR_Z = 20.0          # walking surface
WALL_H = 400.0
CEIL_Z = FLOOR_Z + WALL_H

# Zones: A decon hall, K mess hall, W / E side corridors, G generator hall, Z spawn rooms ('.' = solid rock).
# Rows 0..10, columns -1..6 (columns -1 and 6 hold the side spawn rooms).
PLAN = [
    #  -1   0    1    2    3    4    5    6
    ["Z7", "A", "A", "A", "A", "A", "A", "Z8"],  # r0  open to the old hall on its north side
    [".", "A", "A", "A", "A", "A", "A", "."],   # r1
    [".", "W", ".", "K", "K", ".", "E", "."],   # r2
    ["Z1", "W", ".", "K", "K", ".", "E", "Z2"],  # r3
    [".", "W", "W", "K", "K", "E", "E", "."],   # r4
    [".", ".", "W", ".", ".", "E", ".", "."],   # r5
    [".", "G", "G", "G", "G", "G", "G", "."],   # r6
    ["Z3", "G", "G", "G", "G", "G", "G", "Z4"],  # r7
    [".", "G", "G", "G", "G", "G", "G", "."],   # r8
    [".", ".", "S5", ".", ".", "S6", ".", "."],  # r9  short halls to the back spawn rooms
    [".", ".", "Z5", ".", ".", "Z6", ".", "."],  # r10
]
COL0 = -1   # PLAN column 0 is grid column -1

# Doorways between zones (pairs of (row, col) in grid columns). Spawn rooms get barricades in theirs.
DOORS = [
    ((1, 0), (2, 0)), ((1, 5), (2, 5)), ((1, 2), (2, 2)),          # decon hall -> corridors, mess hall
    ((4, 1), (4, 2)), ((4, 3), (4, 4)),                              # mess hall side doors
    ((5, 1), (6, 1)), ((5, 4), (6, 4)),                              # corridors -> generator hall
    ((8, 1), (9, 1)), ((8, 4), (9, 4)),                              # generator hall -> back halls
]
BARRICADES = [
    ((0, -1), (0, 0)), ((0, 6), (0, 5)),                             # first rooms: open from round 1
    ((3, -1), (3, 0)), ((3, 6), (3, 5)), ((7, -1), (7, 0)), ((7, 6), (7, 5)), ((10, 1), (9, 1)), ((10, 4), (9, 4)),
]


# Which bought area opens each spawn room (AZSSpawnPoint::Zone; AZSBuyDoor opens it).
SPAWN_ZONES = {"Z7": "", "Z8": "", "Z1": "West", "Z2": "East", "Z3": "Generator", "Z4": "Generator", "Z5": "Generator", "Z6": "Generator"}
# Doorways that must be bought (run cash): (cell, cell, label, zone opened, cost). The rest are open.
BUY_DOORS = [
    ((1, 0), (2, 0), "West Corridor", "West", 750),
    ((1, 5), (2, 5), "East Corridor", "East", 750),
    ((1, 2), (2, 2), "Mess Hall", "Mess", 1000),
    ((4, 1), (4, 2), "West Corridor", "West", 750),
    ((4, 3), (4, 4), "East Corridor", "East", 750),
    ((5, 1), (6, 1), "Generator Hall", "Generator", 1250),
    ((5, 4), (6, 4), "Generator Hall", "Generator", 1250),
]
BOARD_MAT = "/Game/IndustrialKit/SM_Ceiling_Beams_2x2/Materials/M_Rust_Heavy"


def cell_xy(r, c):
    return X0 + CELL * c, Y0 - CELL * r


class Wing:
    def __init__(self, eas):
        self.eas = eas
        self.meshes = {}
        self.cells = {}
        for r, row in enumerate(PLAN):
            for i, z in enumerate(row):
                if z != ".":
                    self.cells[(r, i + COL0)] = z
        self.spawns = []     # (x, y, z, barricade actor)
        self.crates = []
        self.count = 0

    def mesh(self, name):
        if name not in self.meshes:
            self.meshes[name] = unreal.load_asset(M + name)
        return self.meshes[name]

    def put(self, name, x, y, z, yaw=0.0, scale=(1, 1, 1), pitch=0.0, roll=0.0, folder="Wing/Shell"):
        a = self.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(roll, pitch, yaw))
        a.static_mesh_component.set_static_mesh(self.mesh(name))
        if scale != (1, 1, 1):
            a.set_actor_scale3d(unreal.Vector(*scale))
        a.set_folder_path(folder)
        self.count += 1
        return a

    def zone(self, rc):
        return self.cells.get(rc)

    # ---- shell
    def build_shell(self):
        for (r, c), z in self.cells.items():
            x, y = cell_xy(r, c)
            self.put("SM_Floor", x, y, FLOOR_Z - 20)
            self.put("SM_Floor", x, y, CEIL_Z + 20, roll=180)
            for dr, dc in ((0, 1), (1, 0), (0, -1), (-1, 0)):
                n = (r + dr, c + dc)
                nz = self.zone(n)
                if nz == z:
                    continue
                if nz is not None and (dr, dc) in ((0, -1), (-1, 0)):
                    continue    # shared edge: built from the other side
                if r == 0 and dr == -1 and nz is None and z == "A":
                    self.header_to_hall(x, y)
                    continue    # open to the old hall
                pair = ((r, c), n)
                if nz is not None and (pair in DOORS or pair[::-1] in DOORS):
                    self.doorway(x, y, dr, dc)
                elif nz is not None and (pair in BARRICADES or pair[::-1] in BARRICADES):
                    self.doorway(x, y, dr, dc, sill=True)
                else:
                    self.wall(x, y, dr, dc)

    def edge(self, x, y, dr, dc):
        # Edge midpoint and wall yaw for the side of cell (x, y) facing (dr, dc).
        if dc != 0:
            return x + 200 * dc, y, 90.0
        return x, y - 200 * dr, 0.0

    def wall(self, x, y, dr, dc):
        ex, ey, yaw = self.edge(x, y, dr, dc)
        self.put("SM_Wall4x4", ex, ey, FLOOR_Z, yaw)

    def doorway(self, x, y, dr, dc, sill=False):
        ex, ey, yaw = self.edge(x, y, dr, dc)
        if sill:
            # Spawn rooms: a 90 cm sill under the boards (AZSBarricade's blocker starts at 90 cm); zombies climb over.
            self.put("SM_Wall4x4", ex, ey, FLOOR_Z, yaw, scale=(170.0 / 400.0, 1, 90.0 / 400.0))
        # A 1.7 x 2.4 m opening: two jambs and a header cut from the 4 m wall (predictable collision, no door leaf).
        ux, uy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        for side in (-1, 1):
            off = side * (85 + 57.5)
            self.put("SM_Wall4x4", ex + ux * off, ey + uy * off, FLOOR_Z, yaw, scale=(115.0 / 400.0, 1, 1))
        self.put("SM_Wall4x4", ex, ey, FLOOR_Z + 240, yaw, scale=(170.0 / 400.0, 1, 160.0 / 400.0))

    def header_to_hall(self, x, y):
        # Close the gap between this low ceiling and the hall's high one, over the open junction.
        for z in (CEIL_Z, CEIL_Z + 400):
            self.put("SM_Wall4x4", x, y + 200, z, 0.0)

    # ---- spawn rooms: boarded doorway, spawn point inside
    def build_spawns(self):
        for inner, outer in BARRICADES:
            ix, iy = cell_xy(*inner)
            ox, oy = cell_xy(*outer)
            dx, dy = (ix - ox) / CELL, (iy - oy) / CELL       # unit step from the play side into the spawn room
            bx, by = (ix + ox) * 0.5, (iy + oy) * 0.5          # the doorway
            yaw = math.degrees(math.atan2(dy, dx))
            b = self.eas.spawn_actor_from_class(unreal.ZSBarricade, unreal.Vector(bx, by, FLOOR_Z), unreal.Rotator(0, 0, yaw))
            b.set_folder_path("Wing/Barricades")
            b.set_editor_property("opening_size", unreal.Vector2D(165, 150))
            sp = self.eas.spawn_actor_from_class(unreal.ZSSpawnPoint, unreal.Vector(ix + dx * 60, iy + dy * 60, FLOOR_Z + 95), unreal.Rotator(0, 0, yaw + 180))
            sp.set_folder_path("Wing/Spawns")
            sp.set_editor_property("min_player_distance", 500.0)
            sp.set_editor_property("barricade", b)
            sp.set_editor_property("zone", SPAWN_ZONES[self.zone(inner)])
            self.spawns.append((ix, iy))
            # A red work lamp in each spawn room: you see them moving in there through the boards.
            self.light(ix, iy, (1.0, 0.18, 0.1), 2.0, "Wing/Lights")

    # ---- lights: a long ceiling lamp and a soft rect light per cell (shadowless, matching the hall's ~1 cd lamps)
    def light(self, x, y, color, intensity, folder="Wing/Lights", yaw=0.0):
        self.put("SM_LongLight", x, y, CEIL_Z, yaw, folder=folder)
        la = self.eas.spawn_actor_from_class(unreal.RectLight, unreal.Vector(x, y, CEIL_Z - 15), unreal.Rotator(0, -90, yaw))
        lc = la.get_component_by_class(unreal.RectLightComponent)
        lc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        lc.set_editor_property("intensity", intensity)
        lc.set_editor_property("attenuation_radius", 650.0)
        lc.set_editor_property("source_width", 140.0)
        lc.set_editor_property("source_height", 24.0)
        lc.set_editor_property("light_color", unreal.Color(int(color[2] * 255), int(color[1] * 255), int(color[0] * 255), 255))
        lc.set_cast_shadows(False)
        la.set_folder_path(folder)

    def build_lights(self):
        warm, cool = (1.0, 0.86, 0.66), (0.72, 0.88, 1.0)
        for (r, c), z in self.cells.items():
            if z.startswith("Z"):
                continue
            x, y = cell_xy(r, c)
            if z in ("W", "E", "S5", "S6"):
                self.light(x, y, cool, 2.4, yaw=0 if z in ("S5", "S6") or (r, c - 1) not in self.cells else 90)
            else:
                self.light(x, y, warm if z in ("K", "A", "G") else cool, 3.2 if (r + c) % 2 == 0 else 1.6)

    # ---- dressing: cover and clutter, kept to the walls so the lanes stay open
    def build_props(self):
        P = self.put
        f = "Wing/Props"
        def at(r, c, ox=0, oy=0):
            x, y = cell_xy(r, c)
            return x + ox, y + oy
        # Decon hall: pillars, crate stacks and racks as cover.
        for c in (1, 3):
            x, y = cell_xy(0, c)
            P("SM_Pillar", x + 200, y - 200, FLOOR_Z, 90, scale=(1, 1, 4.0 / 3.0), folder=f)
        x, y = at(1, 1, -130, -160); P("SM_MetalRack", x, y, FLOOR_Z, 0, folder=f)
        x, y = at(1, 5, 150, -130); P("SM_MetalRack", x, y, FLOOR_Z, -90, folder=f)
        for (r, c, ox, oy, yaw) in ((0, 2, 60, -40, 10), (1, 4, -40, 60, -20), (1, 1, 80, -100, 35)):
            x, y = at(r, c, ox, oy)
            P("SM_Crate", x, y, FLOOR_Z, yaw, scale=(2.6, 2.6, 2.6), folder=f)
            P("SM_Crate", x + 10, y + 5, FLOOR_Z + 44, yaw + 15, scale=(2.2, 2.2, 2.2), folder=f)
        x, y = at(0, 4, 40, 40); P("SM_Generator", x, y, FLOOR_Z, 180, folder=f)
        x, y = at(1, 3, 0, -120); P("SM_Barrel", x, y, FLOOR_Z, 0, folder=f); P("SM_Barrel", x + 60, y + 10, FLOOR_Z, 30, folder=f)
        # Mess hall: tables, kitchen line along the south wall.
        for (r, c) in ((2, 3), (3, 2), (3, 3), (2, 2)):
            x, y = at(r, c)
            P("SM_Table", x, y, FLOOR_Z, 0 if (r + c) % 2 else 90, folder=f)
            P("SM_Chair", x + 70, y + 40, FLOOR_Z, 200, folder=f)
            P("SM_Chair", x - 70, y - 30, FLOOR_Z, 20, folder=f)
        x, y = at(4, 2, 0, -160); P("SM_Stove", x, y, FLOOR_Z, 0, folder=f)
        x, y = at(4, 3, -60, -165); P("SM_Fridge", x, y, FLOOR_Z, 0, folder=f)
        x, y = at(4, 3, 90, -170); P("SM_Sink", x, y, FLOOR_Z, 0, folder=f)
        x, y = at(2, 3, 170, 120); P("SM_Shelf", x, y, FLOOR_Z, -90, folder=f)
        # Side corridors: lockers and pipes.
        # (the outer walls of rows 2-3 carry the wall buys and the spawn-room doors: lockers go on the inner walls)
        for (r, c, side) in ((2, 0, 1), (3, 0, 1), (2, 5, -1), (3, 5, -1)):
            x, y = at(r, c)
            P("SM_Locker", x + side * 170, y + 40, FLOOR_Z, 90 * side, folder=f)
        for (r, c) in ((2, 0), (3, 0), (4, 0), (2, 5), (3, 5), (4, 5)):
            x, y = at(r, c)
            P("SM_pipe_3", x + 150, y, CEIL_Z - 30, 90, scale=(4, 3, 3), folder=f)
            P("SM_pipe_3", x - 150, y, CEIL_Z - 45, 90, scale=(4, 2, 2), folder=f)
        # Generator hall: two generators, cover lines, pillars.
        for (r, c) in ((6, 1), (6, 3), (7, 1), (7, 3)):
            x, y = cell_xy(r, c)
            P("SM_Pillar", x + 200, y - 200, FLOOR_Z, 0, scale=(1, 1, 4.0 / 3.0), folder=f)
        x, y = at(7, 2); P("SM_Generator", x, y, FLOOR_Z, 0, scale=(1.4, 1.4, 1.4), folder=f)
        x, y = at(7, 4, 0, 40); P("SM_Generator_2", x, y, FLOOR_Z, 180, scale=(1.4, 1.4, 1.4), folder=f)
        for (r, c, ox, oy, yaw) in ((6, 5, -60, 60, 0), (8, 0, 60, 60, 90), (7, 5, -60, 0, 20), (6, 0, 80, -60, 0)):
            x, y = at(r, c, ox, oy)
            P("SM_Crate", x, y, FLOOR_Z, yaw, scale=(2.6, 2.6, 2.6), folder=f)
            P("SM_Barrel", x + 90, y - 30, FLOOR_Z, 0, folder=f)
        x, y = at(8, 4, 150, -120)   # beside the back-hall doorway, not in it
        P("SM_GasTank", x, y, FLOOR_Z, 0, folder=f)
        x, y = at(8, 2, 0, -170); P("SM_WeaponBox", x, y, FLOOR_Z, 0, folder=f)
        # Ammo crates: one in the decon hall, one in the generator hall.
        self.crates = [(*at(1, 3, 0, 120), FLOOR_Z, 0), (*at(8, 3, 150, -100), FLOOR_Z, 0)]

    # ---- the round-based economy: buy doors, guns on the walls, the box, perks, the Forge, the generator
    def build_economy(self):
        eas = self.eas
        mat = unreal.load_asset(BOARD_MAT)
        for a, b, label, zone, cost in BUY_DOORS:
            ax, ay = cell_xy(*a)
            bx, by = cell_xy(*b)
            yaw = math.degrees(math.atan2(by - ay, bx - ax))
            d = eas.spawn_actor_from_class(unreal.ZSBuyDoor, unreal.Vector((ax + bx) * 0.5, (ay + by) * 0.5, FLOOR_Z), unreal.Rotator(0, 0, yaw))
            d.set_folder_path("Wing/Doors")
            d.set_editor_property("cost", cost)
            d.set_editor_property("zone", zone)
            d.set_editor_property("label", label)
            d.set_editor_property("opening_size", unreal.Vector2D(165, 215))
            if mat:
                d.set_editor_property("board_material", mat)

        def put(cls, x, y, z, yaw, folder="Wing/Machines", **props):
            a = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
            a.set_folder_path(folder)
            for k, v in props.items():
                a.set_editor_property(k, v)
            return a

        # Guns on the walls (actor faces +X = out of the wall, 150 cm up).
        guns = [("SMG_MP9", 900, -585, -2000, 0), ("AR_M4", 1000, 1785, -1880, 180),
                ("AR_SCARL", 1250, -585, -2400, 0), ("SMG_VECTOR", 1500, 1785, -2400, 180),
                ("AR_RD704", 1500, 985, -2480, 180), ("DMR_G28P", 2000, -400, -4985, 90), ("AR_SA58", 1750, 850, -4985, 90)]
        for item, cost, x, y, yaw in guns:
            put(unreal.ZSWallBuy, x, y, FLOOR_Z + 150, yaw, "Wing/WallBuys", item_id=item, cost=cost)
        # The mystery box: decon hall first, then it moves to the generator hall and the mess hall.
        spots = [(1200, -2140, 90), (800, -3860, -90), (650, -2265, -90)]
        box = put(unreal.ZSMysteryBox, spots[0][0], spots[0][1], FLOOR_Z + 28, spots[0][2], "Wing")
        box.set_editor_property("spots", [unreal.Transform(unreal.Vector(x, y, FLOOR_Z + 28), unreal.Rotator(0, 0, yaw), unreal.Vector(1, 1, 1)) for x, y, yaw in spots])
        # The generator (turns the perks and the Forge on) by the big generator in the generator hall.
        put(unreal.ZSPowerSwitch, 640, -4400, FLOOR_Z + 45, 0)
        P = unreal.ZSPerk
        for perk, cost, x, y, yaw in ((P.IRON_HIDE, 2500, -560, -3200, 0), (P.QUICK_HANDS, 3000, 1760, -3200, 180),
                                      (P.RAPID_FIRE, 2000, 1000 - 40, -2900, 180), (P.FLEET_FOOT, 2000, 1600, -4960, 90),
                                      (P.SECOND_WIND, 3500, 400, -3840, -90)):
            put(unreal.ZSPerkMachine, x, y, FLOOR_Z + 100, yaw, perk=perk, cost=cost)
        put(unreal.ZSUpgradeStation, 1760, -4720, FLOOR_Z + 100, 180, cost=5000)
        # Fuel drums (they come back every round).
        for i, (x, y) in enumerate(((-300, -4600), (1500, -4200), (200, -1900), (1700, -3000))):
            put(unreal.ZSExplosiveBarrel, x, y, FLOOR_Z, i * 47, "Wing/Props")

    def bounds(self):
        xs = [cell_xy(r, c)[0] for (r, c) in self.cells]
        ys = [cell_xy(r, c)[1] for (r, c) in self.cells]
        return (min(xs) - 200, min(ys) - 200), (max(xs) + 200, max(ys) + 200)

    def build(self):
        self.build_shell()
        self.build_props()
        self.build_lights()
        self.build_spawns()
        self.build_economy()
        return self
