"""The city at street level around the rooftop hub (imported by create_rooftop_map.py).

The hub camp sits ~55 m up on a tower (SM_Building12) on a city-block podium (SM_Building11) at the origin. Below it this
lays out a real street grid: an asphalt ground with a world-aligned texture (no stretched flat colour), city blocks with
the kitbash buildings' own sidewalk bases, road tiles with markings along every street, and the streets dressed with
wrecked and rusted cars, rubble and debris piles, street lights, signs and power boxes. Low and ruined buildings stand
next to the podium (the camp looks down into the streets), towers further out, the tallest at the edge.

Everything repeated (road tiles, lights, cars, rubble) is drawn through one AZSKitInstances actor. Buildings are
shadowless (huge Nanite shadow casters hang this GPU); street props cast shadows only near the podium.
"""
import math
import unreal

KB = "/Game/MS_NewYorkCityKitbash_Assets/Meshes-Buildings/%s"
PA = "/Game/PostApocalypticPack/Models/%s"
RP = "/Game/RoadPack01/Meshes/%s"
CARS = "/Game/ZS_Imported/Props/Cars/%s"
MAT_DIR = "/Game/ZS/Materials"

# Block grid: lot centres every PX along x and PY along y; the gap between two lots' bases is the street.
PX = 16665.0          # 26 m streets between the common 140 m lots
PY = 13000.0          # 31 m (the podium block is deeper, so its streets are ~21 m)
LOT_X = 14065.0       # the common kitbash base size (most lots use one of these as their sidewalk)
LOT_Y = 9920.0
RINGS = 4              # lots from -RINGS..RINGS each way
NEAR_ORDER = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]

# Which buildings stand where, by ring (max(|i|, |j|)). Ring 1 is what the camp looks straight down on: low blocks,
# ruins and one burnt-out shell. Further out the skyline climbs.
NEAR_LOTS = ["pa_ruin", "kb:SM_Building10", "pa_block", "kb:SM_Building15+SM_Building13", "pa_rubble",
             "kb:SM_Building12+SM_Building14", "pa_block2", "kb:SM_Building09"]
MID_LOTS = ["kb:SM_Building06", "kb:SM_Building07", "kb:SM_Building09", "kb:SM_Building10", "pa_tall", "kb:SM_Building04"]
FAR_LOTS = ["kb:SM_Building03", "kb:SM_Building05", "kb:SM_Building02", "kb:SM_Building04", "kb:SM_Building07", "kb:SM_Building06"]


def _h(i, j, k=0):
    """Deterministic hash in 0..1 (the city looks the same every time the map is rebuilt)."""
    v = math.sin(i * 127.1 + j * 311.7 + k * 74.7) * 43758.5453
    return v - math.floor(v)


class City:
    def __init__(self, eas, zs, log):
        self.eas = eas
        self.zs = zs
        self.log = log
        self.meshes = {}
        self.inst = {}        # mesh path -> [(transform, shadow)]
        self.burning = []     # (x, y, height) rooftops that get a fire and a smoke column
        self.count = 0

    # ---- helpers
    def mesh(self, path):
        if path not in self.meshes:
            m = unreal.load_asset(path)
            if m is None:
                self.log("city: missing " + path)
            self.meshes[path] = m
        return self.meshes[path]

    def bounds(self, path):
        m = self.mesh(path)
        return m.get_bounding_box() if m else None

    @staticmethod
    def centred(b, x, y, yaw, scale):
        """Where to put a mesh's origin so its bounds' centre lands on (x, y)."""
        cx, cy = (b.min.x + b.max.x) * 0.5 * scale, (b.min.y + b.max.y) * 0.5 * scale
        r = math.radians(yaw)
        return x - (cx * math.cos(r) - cy * math.sin(r)), y - (cx * math.sin(r) + cy * math.cos(r))

    def add(self, path, x, y, z, yaw=0.0, scale=1.0, ground=True, shadow=False, pitch=0.0, roll=0.0, center=False):
        """Queue an instance. ground=True: its bounds' bottom sits at z."""
        b = self.bounds(path)
        if b is None:
            return
        if ground:
            z -= b.min.z * scale
        if center:
            x, y = self.centred(b, x, y, yaw, scale)
        t = unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll, pitch, yaw), unreal.Vector(scale, scale, scale))
        self.inst.setdefault((path, shadow), []).append(t)
        self.count += 1

    def actor(self, path, x, y, z, yaw=0.0, scale=1.0, label=None, ground=True):
        """A single static mesh actor (buildings: one each, Nanite), its footprint centred on (x, y)."""
        m = self.mesh(path)
        if m is None:
            return None
        b = m.get_bounding_box()
        if ground:
            z -= b.min.z * scale
        x, y = self.centred(b, x, y, yaw, scale)
        a = self.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
        a.static_mesh_component.set_static_mesh(m)
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        a.static_mesh_component.set_editor_property("cast_shadow", False)
        a.set_folder_path("City/Buildings")
        if label:
            a.set_actor_label(label)
        self.count += 1
        return a

    # ---- ground: one big plane with a world-aligned asphalt material
    def ground_material(self):
        path = MAT_DIR + "/M_ZS_WorldAsphalt"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        mel = unreal.MaterialEditingLibrary
        mat = self.zs.asset_tools.create_asset("M_ZS_WorldAsphalt", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
        wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, 0)
        mask = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -750, 0)
        mask.set_editor_property("r", True)
        mask.set_editor_property("g", True)
        mel.connect_material_expressions(wp, "", mask, "")
        tile = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -600, 0)
        tile.set_editor_property("const_b", 1.0 / 900.0)      # one texture repeat every 9 m
        mel.connect_material_expressions(mask, "", tile, "A")
        # A second, larger-scale sample breaks up the repetition (patches of darker, oilier asphalt).
        tile2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -600, 300)
        tile2.set_editor_property("const_b", 1.0 / 5300.0)
        mel.connect_material_expressions(mask, "", tile2, "A")
        tex = unreal.load_asset("/Game/RoadPack01/Textures/T_Asphalt_Base_color")
        nrm = unreal.load_asset("/Game/RoadPack01/Textures/T_Asphalt_Normal_OpenGL")
        rgh = unreal.load_asset("/Game/RoadPack01/Textures/T_Asphalt_Roughness")
        base = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, -200)
        base.set_editor_property("texture", tex)
        mel.connect_material_expressions(tile, "", base, "UVs")
        big = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 300)
        big.set_editor_property("texture", tex)
        mel.connect_material_expressions(tile2, "", big, "UVs")
        patch = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -150, 200)
        patch.set_editor_property("const_a", 0.55)          # darker, oilier patches where the big sample is dark
        patch.set_editor_property("const_b", 1.1)
        mel.connect_material_expressions(big, "R", patch, "Alpha")
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, -100)
        mel.connect_material_expressions(base, "RGB", mul, "A")
        mel.connect_material_expressions(patch, "", mul, "B")
        tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 0, -100)
        tint.set_editor_property("const_b", 0.8)             # dark, dusty asphalt (the sun is warm and strong here)
        mel.connect_material_expressions(mul, "", tint, "A")
        mel.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
        if nrm:
            n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 600)
            n.set_editor_property("texture", nrm)
            n.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            mel.connect_material_expressions(tile, "", n, "UVs")
            mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
        if rgh:
            r = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 900)
            r.set_editor_property("texture", rgh)
            r.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
            mel.connect_material_expressions(tile, "", r, "UVs")
            mel.connect_material_property(r, "R", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.recompile_material(mat)
        unreal.EditorAssetLibrary.save_asset(path)
        return mat

    def ground(self):
        mat = self.ground_material()
        plane = unreal.load_asset("/Engine/BasicShapes/Plane")
        size = (RINGS + 3) * 2 * max(PX, PY)
        a = self.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -12), unreal.Rotator(0, 0, 0))   # well under the road tiles: no shimmer from the roof
        a.static_mesh_component.set_static_mesh(plane)
        a.set_actor_scale3d(unreal.Vector(size / 100.0, size / 100.0, 1))
        a.static_mesh_component.set_material(0, mat)
        a.static_mesh_component.set_editor_property("cast_shadow", False)
        a.set_actor_label("City_Ground")
        a.set_folder_path("City")

    # ---- streets: road tiles with markings down the middle of every street
    def streets(self):
        road = RP % "SM_Road14"     # a 54 x 20.7 m straight two-lane segment
        b = self.bounds(road)
        if b is None:
            return
        seg = b.max.x - b.min.x
        span_x = (RINGS + 0.5) * PX
        span_y = (RINGS + 0.5) * PY
        # Streets running along x sit between lot rows (y = (j + 0.5) * PY); along y between columns.
        for j in range(-RINGS - 1, RINGS + 1):
            y = (j + 0.5) * PY
            x = -span_x
            while x < span_x:
                self.add(road, x + seg * 0.5, y, 0.0, 0.0, center=True)
                x += seg
        # Streets along y stop at the crossings (the x streets run through them): no overlapping tiles to flicker.
        half = (b.max.y - b.min.y) * 0.5
        for i in range(-RINGS - 1, RINGS + 1):
            x = (i + 0.5) * PX
            for j in range(-RINGS - 1, RINGS):
                y0 = (j + 0.5) * PY + half
                length = PY - 2.0 * half
                n = max(1, int(math.ceil(length / seg - 0.05)))
                sc = length / (n * seg)
                for k in range(n):
                    self.add(road, x, y0 + (k + 0.5) * seg * sc, 0.0, 90.0, sc, center=True)

    # ---- lots
    def lot_base(self, i, j, name="SM_Building03-Base"):
        self.actor(KB % name, i * PX, j * PY, 0.0, 0.0, label="Lot_%d_%d_Base" % (i, j), ground=False)

    def lot(self, i, j, kind):
        cx, cy = i * PX, j * PY
        flip = 180.0 if _h(i, j, 1) > 0.5 else 0.0
        if kind.startswith("kb:"):
            names = kind[3:].split("+")
            if len(names) == 1:
                n = names[0]
                base = n + "-Base"
                bb = self.bounds(KB % n)
                if self.mesh(KB % base) is not None:
                    # Kitbash buildings are modelled on their base's origin: centre the base, the building keeps its spot on it.
                    self.actor(KB % base, cx, cy, 0.0, flip, label="Lot_%d_%d_%s" % (i, j, base), ground=False)
                    ox, oy = self.centred(self.bounds(KB % base), cx, cy, flip, 1.0)
                    m = self.mesh(KB % n)
                    a = self.eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(ox, oy, -bb.min.z), unreal.Rotator(0, 0, flip))
                    a.static_mesh_component.set_static_mesh(m)
                    a.static_mesh_component.set_editor_property("cast_shadow", False)
                    a.set_folder_path("City/Buildings")
                    a.set_actor_label("Lot_%d_%d_%s" % (i, j, n))
                    self.count += 1
                else:
                    self.lot_base(i, j)
                    self.actor(KB % n, cx, cy, 0.0, flip, label="Lot_%d_%d_%s" % (i, j, n))
                if bb and _h(i, j, 2) > 0.72:
                    self.burning.append((cx, cy, bb.max.z - bb.min.z))
            else:
                # A row of small buildings along the lot.
                self.lot_base(i, j)
                k = 0
                for x in (-4800, -1600, 1600, 4800):
                    n = names[k % len(names)]
                    k += 1
                    self.actor(KB % n, cx + x, cy, 0.0, flip, label="Lot_%d_%d_%s_%d" % (i, j, n, k))
            return
        self.lot_base(i, j)
        if kind == "pa_ruin":
            # A collapsed block: the ruin, rubble spilling into the street, a broken steel frame.
            self.actor(PA % "Buildings/SM_building8-rubble", cx, cy, 0.0, flip + 15, 1.3, label="Lot_%d_%d_Ruin" % (i, j))
            for k, (dx, dy) in enumerate(((-5200, 3600), (4800, -3300), (-2500, -4200), (5600, 3900))):
                self.add(PA % ("Rubble/SM_rubble%d" % (1 + k % 6)), cx + dx, cy + dy, 0.0, _h(i, j, k) * 360, 1.6, shadow=True)
            self.add(PA % "Rubble/SM_broken-metal-structure", cx + 3000, cy - 1500, 0.0, 30, 1.2)
        elif kind == "pa_rubble":
            # A flattened lot: rubble mounds, debris, a burnt-out car or two.
            self.actor(PA % "Buildings/SM_building8-rubble2", cx, cy, 0.0, flip, 1.4, label="Lot_%d_%d_Rubble" % (i, j))
            for k in range(8):
                ang = k * 0.785 + _h(i, j, k)
                self.add(PA % ("Rubble/SM_rubble%d" % (1 + k % 6)), cx + math.cos(ang) * 5200, cy + math.sin(ang) * 3800, 0.0, k * 47, 1.4, shadow=True)
            for k in range(3):
                self.add(PA % ("Cars/SM_destroyed-car%d" % (1 + k)), cx - 3000 + k * 2600, cy + 3600 - k * 900, 0.0, 20 + k * 65, 1.0, shadow=True)
        elif kind in ("pa_block", "pa_block2"):
            # Low shop blocks along the street front, a courtyard behind.
            row = (["SM_building2", "SM_building5-variant2", "SM_building1-variant2", "SM_building4-variant3"] if kind == "pa_block"
                   else ["SM_building9", "SM_building6-variant2", "SM_building2-variant1", "SM_building7-variant1"])
            x = -LOT_X * 0.5 + 400
            k = 0
            while x < LOT_X * 0.5 - 1500:
                n = row[k % len(row)]
                bb = self.bounds(PA % ("Buildings/" + n))
                if bb is None:
                    break
                w = bb.max.x - bb.min.x
                d = bb.max.y - bb.min.y
                side = -1 if k % 2 == 0 else 1
                self.actor(PA % ("Buildings/" + n), cx + x + w * 0.5,
                           cy + side * (LOT_Y * 0.5 - 300 - d * 0.5), 0.0, 0.0 if side < 0 else 180.0,
                           label="Lot_%d_%d_%s_%d" % (i, j, n, k))
                x += w + 250
                k += 1
            for k in range(4):
                self.add(PA % ("Rubble/SM_rubble%d" % (4 + k % 2)), cx - 3000 + k * 2000, cy + (k % 2 - 0.5) * 1400, 0.0, k * 70, 1.0, shadow=True)
        elif kind == "pa_tall":
            self.actor(PA % "Buildings/SM_building8-variation2", cx, cy, 0.0, flip, 1.0, label="Lot_%d_%d_Tall" % (i, j))
            self.burning.append((cx, cy, 11390.0))

    # ---- street dressing
    def dress(self):
        cars = ["SM_CAR_CompactSedan_Rust", "SM_CAR_Crossover_Rust", "SM_CAR_Van_Rust", "SM_Car_Hatchback_Rust", "SM_Car_Minivan_Rust",
                "SM_Car_Pickup_Rust", "SM_Car_Sedan_Rust", "SM_Car_Minivan_Taxi", "SM_Car_Sedan_Police", "SM_CAR_Van_Cargo"]
        wrecks = ["Cars/SM_destroyed-car%d" % k for k in range(1, 6)]
        rubble = ["Rubble/SM_rubble%d" % k for k in range(1, 7)] + ["Rubble/SM_debris1", "Rubble/SM_debris2",
                  "Rubble/SM_concrete-rock3", "Rubble/SM_concrete-rock7", "Rubble/SM_broken-wall5", "Rubble/SM_broken-wall9"]
        lights = [RP % "SM_StreetLight01", RP % "SM_StreetLight02"]
        street_props = [RP % "SM_ElectricityBox", RP % "SM_StreetSign03", RP % "SM_StreetSign05", PA % "Props/SM_tire_pile",
                        PA % "Props/SM_barrels", PA % "Props/SM_eletric-box"]
        n = 0
        # Streets along x (between rows) and along y (between columns).
        for axis in ("x", "y"):
            lines = range(-RINGS - 1, RINGS + 1)
            for li in lines:
                along = PX if axis == "x" else PY
                across = PY if axis == "x" else PX
                c = (li + 0.5) * across
                half = (RINGS + 0.5) * along
                near = abs(li + 0.5) < 2.0
                step = 900.0 if near else 2200.0
                t = -half
                k = 0
                while t < half:
                    k += 1
                    h = _h(li, k, 7 if axis == "x" else 9)
                    d = abs(t) / along
                    close = near and d < 2.2
                    if h < (0.55 if close else 0.3):
                        # A car abandoned in a lane, a few slewed across or nose to tail in a jam.
                        lane = (-1 if _h(li, k, 3) < 0.5 else 1) * (380 + _h(li, k, 4) * 250)
                        yaw = (0 if axis == "x" else 90) + (180 if _h(li, k, 5) < 0.5 else 0) + (_h(li, k, 6) - 0.5) * (70 if h < 0.15 else 18)
                        path = (PA % wrecks[k % len(wrecks)]) if _h(li, k, 8) < 0.35 else (CARS % cars[k % len(cars)])
                        x, y = (t, c + lane) if axis == "x" else (c + lane, t)
                        self.add(path, x, y, 0.0, yaw, 1.0, shadow=close)
                        n += 1
                    elif h < (0.75 if close else 0.4):
                        # Rubble that fell into the street, small debris round it.
                        x, y = (t, c + (_h(li, k, 2) - 0.5) * 1400) if axis == "x" else (c + (_h(li, k, 2) - 0.5) * 1400, t)
                        self.add(PA % rubble[k % len(rubble)], x, y, 0.0, h * 720, 0.8 + _h(li, k, 1) * 0.9, shadow=close)
                        if close:
                            for q in range(3):
                                self.add(PA % ("Rubble/SM_broken-block%d" % (1 + (k + q) % 7)), x + 160 * (q - 1), y + 120 * (q % 2), 0.0, q * 60, 2.0, shadow=False)
                        n += 1
                    t += step * (0.7 + _h(li, k, 11) * 0.6)
                # Street lights along both kerbs (a few knocked over), power boxes and signs at the corners.
                t = -half
                k = 0
                while t < half:
                    k += 1
                    # Not in the middle of a crossing street.
                    cross = PX if axis == "x" else PY
                    gap = (cross - (LOT_X if axis == "x" else LOT_Y)) * 0.5
                    if abs((t / cross) - math.floor(t / cross) - 0.5) * cross < gap + 200:
                        t += 4200.0
                        continue
                    for side in (-1, 1):
                        off = side * ((across - (LOT_Y if axis == "x" else LOT_X)) * 0.5 - 160)   # on the kerb
                        x, y = (t, c + off) if axis == "x" else (c + off, t)
                        yaw = (90 if side < 0 else -90) + (0 if axis == "x" else 90)
                        if _h(li, k, 21 + side) < 0.12:
                            self.add(lights[k % 2], x, y, 30.0, yaw, 1.0, ground=False, pitch=0.0, roll=82.0)
                        else:
                            self.add(lights[k % 2], x, y, 15.0, yaw, 1.0, shadow=near and abs(t) < along * 1.5)
                        if near and _h(li, k, 31 + side) < 0.3:
                            self.add(street_props[k % len(street_props)], x + 250, y + 250, 15.0, yaw, 1.0, shadow=True)
                    t += 4200.0
        return n

    def build(self):
        self.ground()
        self.streets()
        for i in range(-RINGS, RINGS + 1):
            for j in range(-RINGS, RINGS + 1):
                if i == 0 and j == 0:
                    continue     # the podium's own block (create_rooftop_map.py places it)
                ring = max(abs(i), abs(j))
                pool = NEAR_LOTS if ring == 1 else (MID_LOTS if ring == 2 else FAR_LOTS)
                # Ring 1 (the eight blocks round the podium) gets one of each kind; further out a hashed pick.
                idx = NEAR_ORDER.index((i, j)) % len(pool) if ring == 1 else int(_h(i, j) * 997) % len(pool)
                self.lot(i, j, pool[idx])
        self.lot_base(0, 0, "SM_Building11-Base")
        cars = self.dress()
        # Draw every repeated piece through one instance actor.
        kit = self.eas.spawn_actor_from_class(unreal.ZSKitInstances, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        kit.set_actor_label("City_Street_Instances")
        kit.set_folder_path("City")
        batches = []
        for (path, shadow), ts in self.inst.items():
            m = self.mesh(path)
            if m is None:
                continue
            b = unreal.ZSKitBatch()
            b.set_editor_property("mesh", m)
            b.set_editor_property("instances", ts)
            b.set_editor_property("cast_shadow", shadow)
            b.set_editor_property("collide", False)   # nobody walks the streets: no physics bodies for 3,000+ props
            batches.append(b)
        kit.set_editor_property("batches", batches)
        self.log("city: %d pieces (%d street props), %d batches, %d burning" % (self.count, cars, len(batches), len(self.burning)))
        return self.burning
