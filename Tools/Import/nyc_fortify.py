"""The New York level's war-zone pass (used by create_nyc_map.py), built from the owner's UE5 Post-Apocalyptic City pack
(/Game/PostApocalypticPack), the sandbag fortifications and the Camaro wreck (import_fortifications.py) and the blood
decal pack (/Game/blooddecals):

- a fallen army checkpoint across the street (y ~4100): concrete barrier lines with gaps, a broken gate, a car rammed
  through it, a sandbag gun nest, a watchtower with a floodlight, anti-tank hedgehogs, chain-link and barbed wire;
- a collapsed highway overpass spanning the street (y ~-2000);
- burned-out cars down the street and the Camaro wreck outside the start building;
- ruined skyscrapers on the skyline (no collision, no shadows);
- the courtyard fortified: watchtower, sandbag nest, barbed wire along the wall tops;
- fresh blood from the decal pack on the street and through the compound.

Big Nanite pieces don't cast shadows (shadowed huge Nanite casters hung this GPU's virtual shadow maps on load). Every
piece is skipped quietly if its pack is missing.
"""
import math

import unreal

import zs_import_common as zs

PACK = "/Game/PostApocalypticPack/Models/%s"
SANDBAGS = "/Game/ZS_Imported/Props/Sandbags/%s"
CAMARO = "/Game/ZS_Imported/Props/Camaro/SM_Camaro"
BLOOD = "/Game/blooddecals/M_blood_%d"
STREET_Z = -110


class Fortifier:
    def __init__(self, dresser):
        self.d = dresser          # nyc_dressing.Dresser: ground traces, lights, decals, rng
        self.eas = dresser.eas
        self.n = 0

    def place(self, path, x, y, yaw=0.0, z=None, scale=1.0, shadow=True, collide=True, folder="Dressing/WarZone", pitch=0.0, roll=0.0):
        m = unreal.load_asset(path)
        if not m:
            return None
        b = m.get_bounding_box()
        gz = self.d.ground_z(x, y, STREET_Z) if z is None else z
        a = self.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, gz - b.min.z * scale), unreal.Rotator(roll, pitch, yaw))
        a.static_mesh_component.set_static_mesh(m)
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        smc = a.static_mesh_component
        smc.set_editor_property("cast_shadow", shadow)
        if not collide:
            smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            smc.set_editor_property("can_ever_affect_navigation", False)
        a.set_actor_label("War_%s_%d" % (path.split("/")[-1], self.n))
        a.set_folder_path(folder)
        self.n += 1
        return a

    def kit(self, rel, x, y, yaw=0.0, **kw):
        return self.place(PACK % rel, x, y, yaw, **kw)

    def spot(self, x, y, z, yaw, pitch, color, cd, radius, angle):
        sl = self.eas.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(x, y, z), unreal.Rotator(0, pitch, yaw))
        c = sl.spot_light_component
        c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
        c.set_editor_property("intensity", cd)
        c.set_editor_property("attenuation_radius", radius)
        c.set_editor_property("outer_cone_angle", angle)
        c.set_editor_property("inner_cone_angle", angle * 0.6)
        c.set_editor_property("light_color", unreal.Color(r=color[0], g=color[1], b=color[2], a=255))
        c.set_editor_property("cast_shadows", False)   # shadowed local lights + Nanite VSM hang this GPU
        sl.set_folder_path("Dressing/Lights")


def checkpoint(f, rng):
    """The army checkpoint that didn't hold, across the street north of the crossing at y 4100."""
    y0 = 4100
    barriers = ["GatesWallsBarriers/SM_concrete-barrier1", "GatesWallsBarriers/SM_concrete-barrier2", "GatesWallsBarriers/SM_concrete-barrier3"]
    # Three runs of barriers with gaps to walk (and for the horde to pour) through.
    for i, x in enumerate((-900, -700, -500, 100, 300, 500, 1750, 1950, 2150, 2600, 2800)):
        f.kit(barriers[i % 3], x, y0 + rng.uniform(-25, 25), rng.uniform(-9, 9))
    # The vehicle lane: one gate leaf hanging, one torn off; a car rammed through.
    f.kit("GatesWallsBarriers/SM_demaged-gate-l", 760, y0, 8)
    f.kit("GatesWallsBarriers/SM_demaged-gate2-r", 1580, y0 + 160, 64)
    f.kit("Cars/SM_destroyed-car3", 1150, y0 - 300, 28)
    # Sandbag gun nest behind the line (east of the lane), and a second post on the west.
    # (The stacks are 3-6 m across: kept to open ground clear of the barrel fire at (2300, 4600) and spawn (2500, 4500).)
    for x, y, yaw, n in ((1750, 4500, 0, "SM_Sandbags_02"), (-150, 4550, 180, "SM_Sandbags_03")):
        f.place(SANDBAGS % n, x, y, yaw)
    f.kit("Props/SM_barrels", 2750, y0 - 250, 15)
    f.kit("Props/SM_tire_pile", 2650, 5000, 40)
    # Watchtower on the west sidewalk with a floodlight raking the street.
    tower = f.kit("Buildings/SM_watchtower1", -700, 4600, 15)
    if tower:
        top = tower.get_actor_location().z + 780
        f.spot(-650, 4550, top, -35, -28, (215, 228, 255), 9000, 5200, 24)
    # Anti-tank hedgehogs in front of the line.
    for x, y, k in ((250, 3650, 1), (950, 3500, 2), (1750, 3650, 3), (2400, 3450, 1), (-300, 3350, 2)):
        f.kit("Props/SM_metal-spikes%d" % k, x, y, rng.uniform(0, 360))
    # Chain-link with wire down the west sidewalk past the tower.
    for k in range(3):
        f.kit("Fence/SM_chainlink-fence-with-wire", -1080, 4350 + k * 312, 90)
    # A billboard over the east sidewalk.
    f.kit("Props/SM_billboard1", 3060, 5050, 180, shadow=False)


def overpass(f):
    """A highway overpass across the street, part of it down in the road."""
    f.kit("Roads/SM_broken-highway6", 900, -2000, 90, shadow=False)
    f.kit("Roads/SM_broken-highway-end", 2300, -2500, 115, shadow=False)
    f.kit("Rubble/SM_concrete-rock7", 1800, -2900, 30)
    f.kit("Rubble/SM_debris1", -200, -1300, 75)


def wrecks(f):
    f.place(CAMARO, 2250, 5450, 200)
    for rel, x, y, yaw in (("Cars/SM_destroyed-car1", 200, 2600, 80), ("Cars/SM_destroyed-car2", 2300, 1000, 10),
                           ("Cars/SM_destroyed-car4", 500, -4600, -30), ("Cars/SM_destroyed-car5", 1800, -3600, 120)):
        f.kit(rel, x, y, yaw)
    for rel, x, y in (("Rubble/SM_concrete-rock3", -700, -3800), ("Rubble/SM_debris2", 2500, -4800), ("Rubble/SM_concrete3", 1400, 1900)):
        f.kit(rel, x, y, x * 0.07)


def skyline(f):
    """Ruined towers beyond the river and over the east rooftops (backdrop only: no collision, no shadows)."""
    for rel, x, y, yaw in (("Buildings/SM_building8-variation2", -8500, -1500, 25), ("Buildings/SM_building10", -7500, 6500, -10),
                           ("Buildings/SM_building8-rubble", 7500, 2500, 60), ("Buildings/SM_building10-variant1", 8500, -5500, 35),
                           ("Buildings/SM_building8-variation1", -9500, -9000, 70), ("Buildings/SM_building8", 9000, 11000, -20)):
        f.kit(rel, x, y, yaw, z=-300, shadow=False, collide=False, folder="Dressing/Skyline")


def courtyard(f, wx, wy):
    z = -100
    f.kit("Buildings/SM_watchtower1", wx(17), wy(25.9), 0, z=z, folder="Dressing/Compound")
    for x, y, yaw, n in ((9, 26.6, 0, "SM_Sandbags_04"), (11, 26.6, 0, "SM_Sandbags_06"), (8.2, 27.3, 70, "SM_Sandbags_08")):
        f.place(SANDBAGS % n, wx(x), wy(y), yaw, z=z, folder="Dressing/Compound")
    # Barbed wire along the top of the courtyard's open-sky walls.
    top = z + 300
    for k in range(7):
        f.kit("Fence/SM_barbeed-wire1", wx(1.5 + k * 2.85), wy(30), 0, z=top, folder="Dressing/Compound")
    for k in range(2):
        for x in (wx(0), wx(20)):
            f.kit("Fence/SM_barbeed-wire1", x, wy(25.5 + k * 3), 90, z=top, folder="Dressing/Compound")
    # A few loose sandbags by the street door (single bags: the stacks blocked the doorway).
    for x, dy, yaw, n in ((wx(10.3), -120, 10, "SM_Sandbag_03"), (wx(10.6), -180, 70, "SM_Sandbag_05"), (wx(12.7), -130, -20, "SM_Sandbag_07")):
        f.place(SANDBAGS % n, x, wy(-8) + dy, yaw, folder="Dressing/Compound")


def barrels(f):
    """Fuel drums (AZSExplosiveBarrel) at the checkpoint and down the street: shoot them when the horde bunches up."""
    if not hasattr(unreal, "ZSExplosiveBarrel"):
        return
    for i, (x, y) in enumerate([(300, 5150), (1500, 4750), (2650, 3350), (-450, 3850), (1150, 900), (-200, -1100), (2200, -3000), (700, 6050)]):
        a = f.eas.spawn_actor_from_class(unreal.ZSExplosiveBarrel, unreal.Vector(x, y, f.d.ground_z(x, y, STREET_Z)), unreal.Rotator(0, 0, (x + y) % 360))
        a.set_actor_label("ZSBarrel_Street_%d" % i)
        a.set_folder_path("Dressing/WarZone")


def blood(f, rng, rooms):
    if not unreal.load_asset(BLOOD % 1):
        return
    for i in range(36):
        x, y = rng.uniform(-1000, 2800), rng.uniform(-5800, 7500)
        f.d.decal(x, y, f.d.ground_z(x, y, STREET_Z), BLOOD % (1 + i % 20), rng.uniform(70, 200), "Dressing/Blood")
    for (xa, ya, xb, yb) in rooms:
        for i in range(3):
            f.d.decal(rng.uniform(xa + 150, xb - 150), rng.uniform(ya + 150, yb - 150), -100, BLOOD % (1 + (i * 7 + int(xa)) % 20),
                      rng.uniform(60, 140), "Dressing/Blood")


def fortify(dresser, wx, wy, rooms):
    if not unreal.load_asset(PACK % "Buildings/SM_watchtower1"):
        zs.log("WARNING: /Game/PostApocalypticPack missing - no war-zone pass")
        return
    f = Fortifier(dresser)
    rng = dresser.rng
    checkpoint(f, rng)
    overpass(f)
    wrecks(f)
    skyline(f)
    courtyard(f, wx, wy)
    blood(f, rng, rooms)
    barrels(f)
    zs.log("War-zone pass: %d pieces" % f.n)
