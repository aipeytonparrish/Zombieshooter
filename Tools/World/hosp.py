"""AMBER WARD: a hospital at the end of a long straight avenue in a desert city, drawn as a plan (metres; x north, y east; flat ground, z 0).

    python Tools/World/hosp.py      ->  Content/ZS/Seal/hosp.json (what stands where, who stands guard), Saved/Blender/Hosp/hosp.npz and plan.png
    then hosp_mesh.py in Blender (the ground), Tools/World/import_hosp.sh

The team comes up the avenue from the south (x -185) to the hospital (front doors at x 8, its middle at 20, 0) and leaves from the open ground behind it (x 95).
"""
import json, math, os, random
import numpy as np
from scipy import ndimage as nd
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Hosp/"; os.makedirs(OUT, exist_ok=True)
import sys; sys.path.insert(0, ROOT + "/Tools/World"); import hosp_city  # noqa: E702,E402
ROOMS = json.load(open(ROOT + "/Tools/World/rooms.json"))["hp_main"]; R = random.Random(91)
PR = "/Game/ZS_Imported/Seal/Props/SM_"; AR = "/Game/ZS_Imported/Seal/Arch/SM_"; AREA = hosp_city.AREA
ss = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def noise(x, y, scale, seed, oct_=4):
    out = 0; amp = 1; tot = 0
    for o in range(oct_): r = np.random.default_rng(seed + o).random((128, 128)) - .5; f = 2 ** o / scale; out = out + amp * nd.map_coordinates(r, [(y * f) % 128, (x * f) % 128], order=1, mode="grid-wrap"); tot += amp; amp *= .5
    return out / tot


inst = {}; posts = []; patrols = []; rooms = []; ramps = []; slabs = []; points = {}; ammo = []; people = []
def put(m, x, y, yaw=0.0, z=0.0, s=1.0, solid=True, shadow=True, cull=0, mats=None, pitch=0.0, roll=0.0, size=None):
    k = (m, solid, shadow, cull, json.dumps(mats or {}, sort_keys=True))
    inst.setdefault(k, []).append([round(x * 100, 1), round(y * 100, 1), round(z * 100, 1), round(yaw % 360, 1), round(pitch, 2), round(roll, 2)] + [round(v, 4) for v in (size or (s, s, s))])
def pr(n, x, y, face=90, **k): put(PR + "hp_" + n, x, y, face - 90, **k)      # (a Meshy piece with yaw 0 looks east)
def man(x, y, face, kind="", gun="ak", z=0.0): posts.append(dict(p=[round(v * 100, 1) for v in (x, y, z + .3)], yaw=face, kind=kind, gun=gun, body=R.randrange(8)))
def pt(n, x, y, f=0, z=0.0): points[n] = [round(x * 100), round(y * 100), round(z * 100), f]

# ---- the hospital: its front to the south ----
HX, HY, YAW = 20, 0, 270; U = 3.65
w = lambda a, b: (HX + b, HY - a)      # (a place inside it: a along its front from west to east as drawn, b in from the front)
put(AR + "hp_main", HX, HY, YAW)
for a, b, c, d, z, n in ROOMS["rooms"]: g = w((a + c) / 2, (b + d) / 2); rooms.append(["hp_main", n, round(g[0], 2), round(g[1], 2), round(z, 2), round(abs(d - b), 2), round(abs(c - a), 2)])
for a, b, c, d, e, f, wd in ROOMS["ramps"]: g, h = w(a, b), w(d, e); ramps.append([round(v * 100, 1) for v in (g[0], g[1], c, h[0], h[1], f, wd)])
def inn(n, a, b, face=90, up=0, **k): g = w(a, b); pr(n, g[0], g[1], face + YAW, z=(U if up else .06), **k)      # (face as in the building's own plan: 0 along +a, 90 into it)
def inm(a, b, face, up=0, kind="i", gun="ak"): g = w(a, b); man(g[0], g[1], (face + YAW) % 360, kind, gun, U if up else .06)
def who(k, a, b, face, up=0): g = w(a, b); people.append([round(g[0] * 100), round(g[1] * 100), round((U if up else .06) * 100), (face + YAW) % 360, k])      # k: 0 doctor, 1 nurse, 2 a man ill, 3 a woman ill
def ward(x0, x1, south, up=0):
    """Beds down both long walls, a drip by every other one, a screen between two."""
    n = max(2, int((x1 - x0 - .6) / 2.1)); y = -10.3 if south else 10.3
    for k in range(n):
        x = x0 + .9 + k * (x1 - x0 - 1.8) / (n - 1); inn("bed", x, y, 90 if south else 270, up); far = -4.6 if south else 4.6
        if k % 2 == 0: inn("drip", x + .75, y + (.5 if south else -.5), 90, up, solid=False)
        elif R.random() < .6: inn("monitor", x + .8, y + (-.5 if south else .5), 90 if south else 270, up)
        if k in (0, n - 1) and abs(x - (x0 + x1) / 2) > 1.2: inn("bed", x, far, R.choice((84, 96, 270)), up)
    inn("screen", (x0 + x1) / 2 + .4, -6.6 if south else 6.6, R.choice((70, 100)), up)
# below
inn("desk", 2.9, -5.2, 270); inn("chairs", -4.7, -8.6, 0); inn("chairs", -4.7, -5.6, 0); inn("chairs", 4.7, -9.2, 180); inn("gurney", -2.2, -3.1, 12); inn("wheelchair", 1.4, -9.4, 220); inn("trolley", -3.6, -2.4, 90)
for x in (-25.8, -24.2, -22.6): inn("shelf", x + .5, -11.2, 90)
inn("shelf", -24.5, -2.0, 270); inn("oxygen", -21.1, -9, 180); inn("trolley", -22.2, -6, 20); ward(-20.4, -13.6, True); ward(-13.4, -5.6, True); inn("xray", 9.5, -9.6, 90); inn("cabinet", 6.0, -5, 0); inn("desk", 11.4, -3.6, 250); inn("screen", 7.6, -6.5, 60); ward(13.6, 20.4, True)
inn("desk", 23.6, -8.4, 270); inn("cabinet", 21.0, -5, 0); inn("cabinet", 26.1, -5.6, 180); inn("chairs", 23.6, -4.2, 90)
inn("surgery", -17, 6.8, 90); inn("trolley", -15.2, 7.4, 0); inn("monitor", -18.3, 8.2, 270); inn("cabinet", -17, 11.2, 270); inn("oxygen", -14.2, 10.8, 200); ward(-13.4, -5.6, False)
for x in (-4, -1.6, 1.6, 4): inn("shelf", x, 11.3, 270)
inn("trolley", -4.4, 3.6, 0); inn("gurney", 3.9, 7.0, 90); ward(5.6, 13.4, False); inn("surgery", 17, 7.6, 90); inn("cabinet", 14.1, 8.6, 0); inn("drip", 15.4, 8.8, 90, solid=False); inn("oxygen", 18.5, 9.8, 180)
for x, y, f in ((-11.2, -.85, 4), (7.4, .9, 186), (18.6, -.9, 0)): inn("gurney", x, y, f)
inn("wheelchair", -5.9, .9, 40); inn("trolley", 12.6, -.95, 90); inn("rubble" if 0 else "drip", -18.6, .95, 90, solid=False)
# above
inn("desk", -23.7, -8.2, 270, 1); inn("cabinet", -26.1, -4.6, 0, 1); inn("shelf", -21.6, -2.0, 270, 1); ward(-20.4, -13.6, True, 1); ward(-13.4, -5.6, True, 1); inn("chairs", -4.7, -6, 0, 1); inn("chairs", -4.7, -9, 0, 1); inn("chairs", 4.7, -6, 180, 1); inn("wheelchair", 2.6, -3.6, 130, 1)
ward(5.6, 13.4, True, 1); ward(13.6, 20.4, True, 1); inn("desk", 23.6, -8.2, 270, 1); inn("cabinet", 26.1, -4.4, 180, 1); inn("cabinet", -18.4, 8, 0, 1); inn("shelf", -17, 11.3, 270, 1); inn("desk", -16.2, 5.6, 90, 1); ward(-13.4, -5.6, False, 1)
inn("surgery", 0, 8.4, 90, 1); inn("cabinet", -4.9, 8, 0, 1); inn("monitor", 1.9, 9.6, 270, 1); inn("oxygen", 4.9, 10.2, 180, 1); inn("trolley", -2.0, 9.4, 30, 1); ward(5.6, 13.4, False, 1)
for x in (14.4, 16.2, 18.0): inn("shelf", x, 11.3, 270, 1)
inn("oxygen", 18.4, 6, 180, 1); inn("gurney", -9.6, .85, 182, 1); inn("trolley", 9.2, -.95, 90, 1); inn("wheelchair", 15.0, .8, 250, 1)
# where the thing may stand, each with a clear floor in front of it: seen from the side the last number looks from
for n, (a, b, f, up) in enumerate(((0, 8.8, 90, 0), (1.2, -10.2, 270, 1), (0, 5.2, 90, 1), (17, 4.9, 90, 0), (-23.6, -5.4, 270, 1))): g = w(a, b); pt("bomb%d" % n, g[0], g[1], (f + YAW) % 360, U if up else .06)
# the pages of the man who made it: on a desk, on a shelf, and one he carries
for n, (a, b, up, z) in enumerate(((2.6, -5.1, 0, 1.1), (-16.2, 5.5, 1, 1.1))): g = w(a, b); pt("page%d" % n, g[0], g[1], 0, (U if up else .06) + z - .25)
g = w(0, -13.5); pt("door", g[0], g[1], 0); g = w(0, -5); pt("hall", g[0], g[1], 0, .06); g = w(24.5, 0); pt("back", HX, -29.5, 270)
inm(-3.2, -3.4, 270, gun="ak"); inm(3.8, -3.2, 250, gun="pkm", kind="ih"); inm(0.6, -6.6, 270); inm(-15.6, 0, 0); inm(12.4, .2, 180); inm(-24.2, 3.6, 300); inm(24, 3.4, 250); inm(7.2, -3.6, 90); inm(-.8, 3.6, 270); inm(16.4, -3.4, 90)
inm(-18.4, .2, 0, 1); inm(-3.0, .3, 0, 1, gun="pkm"); inm(10.6, 0, 180, 1); inm(21.4, -.2, 180, 1); inm(-2.4, -5.2, 90, 1); inm(3.2, 3.2, 270, 1); inm(-9.5, -3.4, 90, 1); inm(0, -10.9, 270, 1, "iw", "svd"); inm(-17, -10.2, 270, 1, "iw")
pt("officer", *w(16.2, 3.0), (270 + YAW) % 360, U)
for k, a, b, f, up in ((0, -18.9, -5.2, 40, 0), (2, -15.0, -5.4, 200, 0), (1, -11.9, -6.3, 300, 0), (3, -7.2, -4.0, 120, 0), (2, -9.6, -8.3, 90, 0), (1, 15.2, -8.2, 20, 0), (3, 18.8, -7.4, 200, 0), (1, 11.6, 5.3, 200, 0), (2, 7.4, 8.1, 300, 0), (2, -12.0, 8.0, 0, 0), (3, -7.3, 6.6, 220, 0),
                       (0, -12.1, -6.6, 30, 1), (2, -7.1, -7.6, 170, 1), (3, 8.3, -7.8, 60, 1), (1, 12.3, -4.9, 220, 1), (2, -8.3, 7.7, 250, 1), (1, 7.0, 4.8, 30, 1), (3, 11.9, 8.0, 260, 1)): who(k, a, b, f, up)

# ---- the avenue, what stands along it ----
# (the houses on both sides of it, and the whole city round them: hosp_city.py)
pr("watertower", 62, -46, 0); pr("mast", 30, 40, 0); pr("mast", -85.4, -36, 90)
for x in range(-188, -28, 13):
    if abs(x + 94) < 11: continue
    for y in (-13.2, 13.2):
        if R.random() < .8: pr(R.choice(("palm", "palm", "palm", "palmburnt")), x + R.uniform(-1.5, 1.5), y, R.uniform(0, 360), z=.12, s=R.uniform(.85, 1.15))
for x, y, f in ((-162, -5.5, 20), (-139, 4.0, 165), (-121, -3.5, 250), (-103, 7.5, 95), (-88, -8.0, 60), (-66, 6.2, 190), (-45, -6.6, 15), (-18, 20.5, 80), (-12, -24, 120), (44, 26, 0), (66, 30, 200), (70, -24, 100)): pr("sedan", x, y, f)
pr("tankwreck", -128, 5.8, 150); pr("tank", -58, -2.0, 180); pr("tank", -6, 13.5, 200); pr("armytruck", -34, 8.0, 160); pr("armytruck", 60, 13, 250); pr("armytruck", 1.8, -19, 90); pr("ambulance", -.5, 6.2, 90); pr("ambulance", -3.0, -8.4, 255); pr("ambulance", 42, -12, 30); # (the two hummers they come in are the game's own, ZSHospRide.cpp: points car0 and car1)
for x, y, f in ((-148, -6.5, 180), (-148, 7.0, 180), (-110, 0.5, 180), (-84, -4.5, 180), (-84, 7.5, 180), (-60, 9.0, 180), (-38, -5.0, 180), (-26, 2.5, 180), (-14, -7.5, 180), (-14, 9.0, 180), (-5, -2.8, 180), (35, -9, 0), (40, 6, 0), (78, -19, 90), (88, 18, 270), (108, -8, 180)): pr("sandbagwall", x, y, f)
for x, y, f in ((-170, 1.0, 180), (-97, -6, 195), (-76, 2.0, 172), (-48, 5.5, 180), (-29, -9.0, 180), (-21, 11.5, 160), (50, -3, 90), (102, 12, 20)): pr("barricade", x, y, f)
for x, y in ((-155, -12.6), (-133, -12), (-118, 12.4), (-100, 21), (-91, -20), (-70, -12.5), (-61, 12.5), (-42, 12.6), (36, 31), (74, 40)): pr("rubble", x, y, R.uniform(0, 360), s=R.uniform(.6, 1.1))
for x, y, f in ((-7.5, 4.4, 30), (-6, -11, 200)): pr("gurney", x, y, f)
# the burning wells outside the city, and two fires in it (the smoke over them is the game's: points smoke0..)
for n, (x, y, s) in enumerate(((1750, -900, 2), (2050, 260, 2), (1500, 1350, 2), (-700, 2050, 2), (-1500, -1500, 2))): pr("derrick", x, y, R.uniform(0, 360), s=s, solid=False); pt("smoke%d" % n, x, y, 0, 3)
pt("smoke5", 560, -330, 0, 3); pt("smoke6", -250, 610, 0, 3)
# ---- who waits ----   (kinds: h holds his post, w at a window or on a roof, i indoors, l a lookout)
for x, y, f, k, g in ((-146.5, -6.0, 180, "h", "ak"), (-146.5, 7.6, 180, "", "ak"), (-141, 2, 180, "", "ak"), (-108.4, 0.2, 180, "h", "pkm"), (-113, 14.5, 190, "", "ak"), (-118, -14.5, 170, "", "ak"), (-82.4, -4.8, 180, "", "ak"), (-82.4, 7.9, 180, "h", "ak"), (-74, -10.5, 180, "", "ak"), (-92, 24, 250, "", "ak"), (-95, -26, 90, "", "ak"),
                      (-58.2, 9.4, 180, "", "ak"), (-52, -9, 180, "", "rpg"), (-36.5, -5.2, 180, "h", "ak"), (-41, 11, 190, "", "ak"), (-24.4, 2.6, 180, "h", "pkm"), (-30, -14, 170, "", "ak"), (-12.5, -7.2, 180, "h", "ak"), (-12.5, 9.3, 180, "", "ak"), (-3.5, -2.6, 180, "h", "ak"), (1, 12, 180, "", "ak"), (4, -15, 180, "", "ak"),
                      (37, -9, 0, "", "ak"), (52, 8, 180, "", "ak"), (76, -15, 250, "", "ak")): man(x, y, f, k, g)
patrols.append(dict(men=2, pts=[[round(a * 100), round(b * 100), 30] for a, b in ((38, 20), (72, 24), (96, 4), (70, -28), (38, -24))])); patrols.append(dict(men=2, pts=[[round(a * 100), round(b * 100), 30] for a, b in ((-62, 2), (-62, 17), (-95, 17), (-95, 2))]))
pt("car0", -192, 3.2, 0); pt("car1", -198.5, -2.2, 0); pt("start", -184, -1, 0); pt("drop", -196, 0, 0); pt("lz", 86, 0, 180); pt("gate", 128, 30, 200); pt("park", 62, 24, 200)
waves = [dict(p=[12500, 5600, 30], n=6), dict(p=[12500, -5600, 30], n=6), dict(p=[-9400, 6000, 30], n=6), dict(p=[5000, 6800, 30], n=5)]
for x, y in ((-150, -10), (-86, -7.5), (-16.5, 5.2)): ammo.append([x * 100, y * 100, 5])
g = w(-4.2, -3.9); ammo.append([round(g[0] * 100), round(g[1] * 100), 11]); g = w(13, .9); ammo.append([round(g[0] * 100), round(g[1] * 100), round(U * 100 + 5)])
for _ in range(260):      # dry scrub on the hospital's own ground
    x, y = R.uniform(-4, 116), R.uniform(-58, 58)
    if abs(y) < 29 and x < 112: continue
    put(AR + "pl_sedge", x, y, R.uniform(0, 360), s=R.uniform(.6, 1.1), solid=False, shadow=False, cull=7000, mats={"0": "/Game/ZS_Imported/Seal/Hosp/MI_dryscrub"})
CITY = hosp_city.build()

# ---- the ground: red = oil-black sand, blue = street; else sand ----
NEAR, FAR, CELL = 440, 2600, 40; ax = np.arange(-NEAR, NEAR + 1, 2.0); X, Y = np.meshgrid(ax, ax, indexing="ij"); n1 = noise(X, Y, 14, 5)
def strip(a, b, c, d, hw): t = np.clip(((X - a) * (c - a) + (Y - b) * (d - b)) / ((c - a) ** 2 + (d - b) ** 2), 0, 1); return np.maximum(np.hypot(X - a - t * (c - a), Y - b - t * (d - b)) - hw, 0)
street = np.minimum.reduce([strip(30, -34, 30, 34, 14), strip(50, 0, 104, 0, 24), strip(104, 0, 125, 0, 8), strip(40, -50, 112, -50, 8), strip(40, 50, 112, 50, 8), strip(40, -50, 40, 50, 4)]
                           + [np.maximum(np.abs(X - q.at) - q.road / 2 - 1.5, 0) for q in hosp_city.XS] + [np.where((X > -7) & (X < 118) & (q.at == 0), 99, np.maximum(np.abs(Y - q.at) - q.road / 2 - 1.5, 0)) for q in hosp_city.YS])
blue = 1 - ss(0, 1.6, street)
red = ss(.16, .36, noise(X, Y, 60, 31)) * .55; Z = np.zeros_like(X) - .004
for q in hosp_city.XS: Z = np.where((np.abs(X - q.at) < q.road / 2 + 1) & ~((X > -9) & (X < 120) & (np.abs(Y) < 62)), -.07, Z)      # (the asphalt lies over it)
for q in hosp_city.YS: Z = np.where((np.abs(Y - q.at) < q.road / 2 + 1) & ~((X > -9) & (X < 120) & (np.abs(Y) < 62)), -.07, Z)
fx = np.arange(-FAR, FAR + 1, CELL, dtype=float); FX, FY = np.meshgrid(fx, fx, indexing="ij"); FZ = noise(FX, FY, 420, 51) * 16 * ss(1620, 2300, np.hypot(FX, FY)); W = np.stack([red, np.ones_like(red), blue, np.ones_like(red)], -1).clip(0, 1); FR = ss(.05, .3, noise(FX, FY, 300, 61)) * ss(1500, 1700, np.hypot(FX, FY)); FB = (1 - ss(1480, 1600, np.hypot(FX, FY))) * .85
np.savez_compressed(OUT + "hosp.npz", X=ax, Z=Z.astype(np.float32), W=W.astype(np.float32), FX=fx, FZ=FZ.astype(np.float32), FR=FR.astype(np.float32), FB=FB.astype(np.float32))
J = dict(points=points, posts=posts, patrols=patrols, civs=[], people=people, ammo=ammo, loot=[], waves=waves, lights=[], rooms=rooms, ramps=ramps, slabs=[[round(v * 100, 1) for v in (HX - 12, HY - 27, HX + 12, HY + 27, .06)]] + CITY.slabs, area=[v * 100 for v in AREA],
         ground=dict(tiles=[dict(m="/Game/ZS_Imported/Seal/Hosp/SM_HospNear", c=0), dict(m="/Game/ZS_Imported/Seal/Hosp/SM_HospFar", c=0)], mat="/Game/ZS_Imported/Seal/Hosp/MI_HospGround"), inst=[dict(m=k[0], c=int(k[1]), sh=int(k[2]), cull=k[3], mats=json.loads(k[4]), t=v) for k, v in inst.items()] + hosp_city.entries(CITY), life=hosp_city.life(CITY))
json.dump(J, open(ROOT + "/Content/ZS/Seal/hosp.json", "w"), separators=(",", ":"))
from PIL import Image, ImageDraw
S = 3; PX = 2 * NEAR + 1; im = np.stack([.45 - W[..., 0] * .3 - W[..., 2] * .2, .38 - W[..., 0] * .25 - W[..., 2] * .12, .28 - W[..., 0] * .2], -1); I = Image.fromarray((im.clip(0, 1) * 255).astype(np.uint8)[::-1]).resize((PX * S, PX * S)); D = ImageDraw.Draw(I); px = lambda x, y: ((y + NEAR) * S, (NEAR - x) * S)
SZ = dict(block=(17, 17), shop=(8, 15), villa=(9.6, 11.6), sedan=(2.1, 5.4), tank=(3.6, 9), tankwreck=(4.8, 9), armytruck=(2.9, 6.8), ambulance=(2.3, 5), hummer=(2.6, 4.7), sandbagwall=(2, 4), barricade=(2.8, 4.3), hp_main=(54, 24), bed=(1, 2.1), gurney=(.8, 2), desk=(1.4, 3), shelf=(.44, 2.1), surgery=(1.5, 2.2), rubble=(5.8, 6.2), xray=(1.8, 2.3), cabinet=(.5, 1.2), chairs=(.6, 2.1), watertower=(17, 17))
for k, v in inst.items():
    nm = k[0].split("SM_")[1].replace("hp_", "", 1) if "hp_main" not in k[0] else "hp_main"
    for t in v:
        c, yw = (t[0] / 100, t[1] / 100), math.radians(t[3])
        if nm in SZ:      # (min x along its own x: length of SZ[1] for a Meshy piece)
            L, B = (SZ[nm][1], SZ[nm][0]) if nm != "hp_main" else SZ[nm]; P = [px(c[0] + a * L / 2 * math.cos(yw) - b * B / 2 * math.sin(yw), c[1] + a * L / 2 * math.sin(yw) + b * B / 2 * math.cos(yw)) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; D.polygon(P, outline=(255, 255, 255) if nm != "hp_main" else (255, 220, 60))
        elif "pl_" not in k[0]: q = px(*c); D.ellipse([q[0] - 3, q[1] - 3, q[0] + 3, q[1] + 3], fill=(60, 140, 60) if "palm" in nm else (200, 200, 160))
for q in posts: c = px(q["p"][0] / 100, q["p"][1] / 100); D.ellipse([c[0] - 4, c[1] - 4, c[0] + 4, c[1] + 4], fill=(255, 50, 50) if q["p"][2] < 300 else (255, 140, 200))
for q in people: c = px(q[0] / 100, q[1] / 100); D.ellipse([c[0] - 3, c[1] - 3, c[0] + 3, c[1] + 3], fill=(70, 200, 255))
for r in rooms:
    if r[4] < 1: a = px(r[2] + r[5] / 2, r[3] - r[6] / 2); b = px(r[2] - r[5] / 2, r[3] + r[6] / 2); D.rectangle([a[0], a[1], b[0], b[1]], outline=(255, 220, 60)); D.text((a[0] + 2, a[1] + 2), r[1], fill=(255, 220, 60))
for k, v in points.items(): c = px(v[0] / 100, v[1] / 100); D.text(c, k, fill=(120, 255, 255))
for h in CITY.houses:
    c, n_ = math.cos(math.radians(h["face"])), math.sin(math.radians(h["face"])); D.polygon([px(h["x"] + u * h["d"] / 2 * c - v * h["w"] / 2 * n_, h["y"] + u * h["d"] / 2 * n_ + v * h["w"] / 2 * c) for u, v in ((1, 1), (1, -1), (-1, -1), (-1, 1))], outline=(255, 255, 255) if not h["kind"].startswith("hp_") else (120, 255, 160))
I.save(OUT + "plan.png"); I.crop((int((NEAR - 75) * S), int((NEAR - 135) * S), int((NEAR + 75) * S), int((NEAR + 30) * S))).resize((1350, 1485)).save(OUT + "plan_h.png"); I.crop((int((NEAR - 150) * S), int((NEAR - 140) * S), int((NEAR + 150) * S), int((NEAR + 215) * S))).resize((1500, 1775)).save(OUT + "plan_a.png")
print("hosp: %d men on posts, %d walking, %d people, %d pieces" % (len(posts), sum(p["men"] for p in patrols), len(people), sum(len(v) for v in inst.values())))
