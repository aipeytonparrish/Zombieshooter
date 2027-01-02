"""Does the helicopter of AMBER WARD come in and go home clear of the houses?  python Tools/World/helo_clear.py (from the project folder): 0 means yes."""
import json, math
J = json.load(open('Content/ZS/Seal/hosp.json')); F = json.load(open('Content/ZS/Seal/flights.json'))
import sys; sys.path.insert(0, 'Tools/World'); sys.path.insert(0, 'Tools/City')
H = {}
import plan
for v in vars(plan).values():
    if isinstance(v, (list, tuple)):
        for k in v:
            if isinstance(k, tuple) and len(k) >= 4 and isinstance(k[0], str) and all(isinstance(q, (int, float)) for q in k[1:4]): H[k[0]] = (k[1], k[2], k[3])
for kit in list(plan.KITS.values()) + list(plan.CORNER.values()):
    for k, w, d, h in kit: H[k] = (w, d, h)
H.update({"hp_block": (17, 17, 16), "hp_souk": (26, 13.9, 16.6), "hp_flats": (23, 20.3, 42), "hp_office": (34.2, 27.1, 56), "watertower": (8, 8, 22), "mast": (4, 4, 40)})
T = []
for e in J["inst"]:
    n = e["m"].split("SM_")[-1]
    if n in H: T += [(t[0] / 100, t[1] / 100, max(H[n][0], H[n][1]) / 2, H[n][2] * t[8] + t[2] / 100, n) for t in e["t"]]
print(len(T), "tall things;", sorted({t[4] for t in T}))
for k in ("hosp_pickup", "hosp_home"):
    R = F[k]; bad = {}
    for a, b in zip(R, R[1:]):
        for i in range(40):
            f = i / 40; x, y, z = (a[c] / 100 + (b[c] - a[c]) / 100 * f for c in (1, 2, 3))
            for tx, ty, r, h, n in T:
                if math.hypot(tx - x, ty - y) < r + 9 and h > z - 5: bad[(round(tx), round(ty), n, round(h))] = (round(x), round(y), round(z))
    print(k, len(bad), list(bad.items())[:14])
