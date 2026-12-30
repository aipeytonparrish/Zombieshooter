"""The valley's plan in metres (X north, Y east): one place for the river, the paths, the fields, the houses and the LZs.
make_valley.py shapes the ground round it, layout.py puts things on it, houses.py builds the house designs."""
import math

INNER = 354          # half size of the playable ground (1 m grid); the mountains outside are on a 6 m grid
LZ = (-226, -34)     # where the helicopters put the team down: a gravel bar in the dry river
EXTRACT = (34, 168)  # the flat threshed field where they come back
GATE = (74, 4)
COMPOUND = (74, 136, -30, 38)      # x0, x1, y0, y1 of the outer wall's centre line
FARM = (-122, -52)

# name, design, x, y, yaw (0 = its door looks south, toward the river; 90 = its door looks west)
HOUSES = [
    ("A", "two", -62, -17, 180, 0), ("B", "yard", -56, 24, 90, 0), ("C", "one", -36, -34, 180, 0), ("D", "tall", -30, 14, 90, 0),
    ("E", "two", -12, -16, 270, 0), ("F", "yard", -6, 40, 90, 0), ("G", "one", 10, -46, 0, 0), ("H", "tall", 18, -14, 270, 0),
    ("I", "one", 20, 18, 90, 0), ("J", "yard", 44, -38, 270, 0), ("K", "two", 44, 42, 90, 0), ("L", "one", 48, 14, 90, 0),
    ("M", "shed", -34, 56, 0, 0), ("N", "one", -18, -64, 270, 0), ("P", "yard", FARM[0], FARM[1], 180, 0),
    ("Q", "ruin", -156, 26, 20, 0), ("R", "shed", 60, 96, 180, 0), ("S", "ruin", 6, 104, 340, 0),
    ("V1", "tall", -1.4, 19.8, 90, 0), ("V2", "two", 18.1, -4.7, 0, 0), ("V3", "two", -14.7, -52.1, 180, 0), ("V4", "one", -39.6, 28.4, 180, 0), ("V5", "shed", -19.2, 32.5, 0, 0), ("V6", "one", -29.8, -54.2, 0, 0),
    ("V7", "one", 16.3, 9.6, 180, 0), ("V8", "two", -39.7, -47.1, 0, 0), ("V9", "two", 64.0, 54.7, 90, 0), ("V10", "shed", 31.1, -7.1, 0, 0), ("V11", "one", -45.6, -35.5, 0, 0), ("V12", "two", -44.7, 18.2, 90, 0),
    ("V13", "one", 32.3, 36.5, 180, 0), ("V14", "one", 45.1, -18.2, 90, 0), ("V15", "one", -28.8, -12.5, 90, 0),
    ("MAIN", "main", 117, 2, 0, 0), ("BARR", "barracks", 92, -20, 270, 0), ("STORE", "store", 96, 28, 90, 0), ("GUEST", "two", 122, -20, 270, 0), ("GARAGE", "shed", 124, 28, 0, 0)]
SIZES = {"one": (6.2, 5.0), "two": (10.0, 5.6), "yard": (13, 14), "tall": (7.4, 6.4), "shed": (8, 5), "ruin": (9, 7), "main": (12, 17), "barracks": (13, 6), "store": (9, 6)}   # x, y before turning

PATHS = [   # (half width m, points)
    (1.3, [(-222, -28), (-205, -20), (-188, -14), (-170, -4), (-150, 2), (-128, -6), (-104, -10), (-84, -4), (-74, 2)]),
    (1.0, [(-128, -6), (-120, -28), (-114, -40)]),
    (1.8, [(-84, -4), (-66, 2), (-48, -6), (-24, -4), (-4, 4), (14, 4), (34, 0), (54, -2), (74, 4), (90, 4)]),       # the main lane
    (1.4, [(-48, -6), (-46, -24), (-28, -48), (-4, -40), (14, -30), (34, -20), (54, -2)]),                           # the west lane
    (1.4, [(-24, -4), (-14, 26), (6, 26), (28, 32), (34, 0)]),                                                       # the east lane
    (1.3, [(-66, 2), (-42, 36), (-22, 50), (12, 58), (40, 62), (70, 64), (100, 62)]),
    (1.6, [(105, 40), (104, 62), (86, 84), (66, 104), (52, 126), (40, 150), (34, 168)]),                             # to the extraction field
    (1.2, [(12, 58), (12, 92), (30, 130), (34, 160)]),
    (2.2, [(-240, -354), (-214, -240), (-205, -150), (-196, -80), (-188, -14), (-186, 60), (-196, 150), (-206, 260), (-214, 354)]),  # the valley track along the bank
]
RIVER = [(-262, -354), (-246, -260), (-236, -170), (-232, -90), (-229, -30), (-234, 40), (-244, 120), (-250, 220), (-252, 354)]
GULLY = [(176, 96), (140, 92), (112, 100), (84, 112), (44, 116), (4, 124), (-60, 118), (-120, 128), (-180, 132), (-240, 128)]
DITCH = [(-8, 204), (0, 180), (1, 150), (8, 138.5), (30, 137), (58, 138.5), (66, 148), (67, 172), (72, 196)]      # round the threshing farm: the way they come at it, and something to be down in
FIELDS = (-184, -82, -112, 96)     # x0, x1, y0, y1: the terraces between the river track and the village


def seg_dist(px, py, pts, np):
    """Distance to a polyline, and how far along it (0..1), over arrays."""
    best = None; along = None; total = sum(math.dist(a, b) for a, b in zip(pts, pts[1:])); run = 0
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy
        t = np.clip(((px - ax) * dx + (py - ay) * dy) / L, 0, 1)
        d = np.hypot(px - ax - t * dx, py - ay - t * dy); a = (run + t * math.sqrt(L)) / total; run += math.sqrt(L)
        if best is None:
            best, along = d, a
        else:
            along = np.where(d < best, a, along); best = np.minimum(d, best)
    return best, along


def footprint(h):
    """Half sizes of a house on the ground, after its turn, and its centre."""
    sx, sy = SIZES[h[1]]
    if round(h[4] / 90) % 2:
        sx, sy = sy, sx
    return h[2], h[3], sx / 2, sy / 2
