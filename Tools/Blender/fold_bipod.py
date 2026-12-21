# Folds a Meshy gun's bipod back under the barrel, the way it is carried and fired from the hip (the MG42's and the
# BAR's legs were modelled hanging open, which reads wrong in assault fire and with the gun slung).
# Works on the game mesh prep_meshy_gun.py wrote: Saved/Blender/Meshy/<name>/<name>.fbx. The first run keeps the
# original as <name>_Unfolded.fbx and always reads from that, so it can be run again with other numbers.
# Weapon space (X forward, Y right, Z up, cm - bounds.json's space): the bipod is every vertex with X in [x0, x1] and
# Z below zcut. It turns -90 degrees about the gun's right axis through (px, pz), legs down -> legs pointing back,
# and the two legs are drawn in side by side (their splay taken out) to sit within `half` cm of the centre line.
# Run: blender -b --factory-startup --python Tools/Blender/fold_bipod.py -- --name SM_ZS_MG42 --x0 38.5 --x1 46.5
#      --zcut 5.0 --px 40.7 --pz 4.0 [--half 2.4]
# Then re-import the gun (Tools/Import/import_meshy.py SM_ZS_MG42) and its clean textures (import_clean_textures.py).
import bpy, sys, os, shutil, json
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
A = {"name": "", "x0": "0", "x1": "0", "zcut": "0", "px": "0", "pz": "0", "half": "2.4"}
for i in range(0, len(argv) - 1, 2):
    A[argv[i].lstrip("-")] = argv[i + 1]
NAME = A["name"]
X0, X1, ZCUT, PX, PZ, HALF = (float(A[k]) for k in ("x0", "x1", "zcut", "px", "pz", "half"))
DIR = ROOT + "/Saved/Blender/Meshy/" + NAME + "/"
SRC = DIR + NAME + "_Unfolded.fbx"
OUT = DIR + NAME + ".fbx"
if not os.path.exists(SRC):
    shutil.copyfile(OUT, SRC)


def log(*a):
    print("FOLD", *a, flush=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
objs = [o for o in bpy.data.objects if o.type == "MESH"]
assert len(objs) == 1, "expected one mesh, got %d" % len(objs)
o = objs[0]
bpy.context.view_layer.objects.active = o
o.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
me = o.data
co = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
# Blender (metres): barrel along -Y, +X is the gun's left.  Weapon (cm): X = -Y, Y = -X, Z = Z.
W = np.stack([-co[:, 1] * 100.0, -co[:, 0] * 100.0, co[:, 2] * 100.0], axis=1)
ref = json.load(open(DIR + "bounds.json"))
log("bounds now", np.round(W.min(0), 1).tolist(), np.round(W.max(0), 1).tolist(), "bounds.json", [round(v, 1) for v in ref["min"]],
    [round(v, 1) for v in ref["max"]])
if np.abs(W.min(0) - np.array(ref["min"])).max() > 0.5 or np.abs(W.max(0) - np.array(ref["max"])).max() > 0.5:
    raise SystemExit("FOLD: the imported mesh is not in weapon space as bounds.json says - stopping")

sel = (W[:, 0] >= X0) & (W[:, 0] <= X1) & (W[:, 2] < ZCUT)
log("bipod vertices", int(sel.sum()), "of", len(W))
P = W[sel].copy()
# How much of the fold each vertex gets: none at the cut, all of it 2.5 cm below (a hard cut tore the faces that
# cross it into long spikes).
t = np.clip((ZCUT - P[:, 2]) / 2.5, 0.0, 1.0)
wgt = t * t * (3.0 - 2.0 * t)
depth = PZ - P[:, 2]
# Take the splay out first: each leg's centre line, fitted as a straight line |Y| = a + b * depth per side (a
# per-centimetre median moved neighbouring slices by different amounts and sawed the edges), is drawn in to HALF.
for side in (-1.0, 1.0):
    m = (np.sign(P[:, 1]) == side) & (np.abs(P[:, 1]) > 0.3) & (depth > 2.0)
    if m.sum() < 20:
        continue
    b, a = np.polyfit(depth[m], np.abs(P[m, 1]), 1)
    c = a + b * np.clip(depth, 0.0, None)
    shift = np.clip(c - HALF, 0.0, None) * wgt
    s = np.sign(P[:, 1]) == side
    P[s, 1] -= side * shift[s]
    log("side", side, "splay |Y| = %.1f + %.2f * depth" % (a, b))
# The feet (their pads were wide plates across the leg: folded, they stood out across the barrel like a fin):
# drawn in to a third of their width about the leg's line over their last 4 cm.
dmax = float(depth.max())
k = 1.0 - 0.67 * np.clip((depth - (dmax - 5.5)) / 1.5, 0.0, 1.0)
for side in (-1.0, 1.0):
    s = np.sign(P[:, 1]) == side
    P[s, 1] = side * HALF + (P[s, 1] - side * HALF) * k[s]
log("feet squeezed below depth %.1f (deepest %.1f)" % (dmax - 5.5, dmax))
# Then turn the legs back so their own line (pivot to the centre of everything 5 cm or more below it - the legs may
# rake forward) lies level under the barrel, pointing at the stock.
deep = depth > 5.0
vx, vz = float((P[deep, 0] - PX).mean()), float((P[deep, 2] - PZ).mean())
ang = np.pi - np.arctan2(vz, vx)
log("legs' line %.1f deg from level; turning %.1f deg" % (np.degrees(np.arctan2(vz, vx)), np.degrees(ang) - 360.0))
a_v = ang * wgt
dx = P[:, 0] - PX
dz = P[:, 2] - PZ
P[:, 0] = PX + dx * np.cos(a_v) - dz * np.sin(a_v)
P[:, 2] = PZ + dx * np.sin(a_v) + dz * np.cos(a_v)
W[sel] = P
co = np.stack([-W[:, 1] / 100.0, -W[:, 0] / 100.0, W[:, 2] / 100.0], axis=1)
me.vertices.foreach_set("co", co.reshape(-1))
me.update()
# (The file's normals came in as custom normals; dropped, the turned legs are shaded from their own faces again.)
try:
    bpy.ops.object.mode_set(mode="OBJECT")
    with bpy.context.temp_override(object=o, active_object=o, selected_objects=[o]):
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
except Exception as e:  # noqa: BLE001
    log("custom normals kept:", e)
log("folded bounds", np.round(W.min(0), 1).tolist(), np.round(W.max(0), 1).tolist())
bpy.ops.export_scene.fbx(filepath=OUT, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                         global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
log("wrote", OUT)
