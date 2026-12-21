# Round 5 (gunplay): the owner's Meshy optics as parts of their own on the 1947 guns.
#   measure: each optic's eyepiece and objective (the glass's centre and radius at both ends of the tube) in weapon space
#            (X toward the muzzle, Y right, Z up, cm - as bounds.json; the optics were prepped with their slim end, the
#            eyepiece, toward the muzzle, so the game mounts them turned round), written to <optic>/optic.json, plus an
#            end-on picture of the eyepiece (view_eyepiece.png).
#   cut:     a gun's own sight (a solid lump moulded into the one Meshy body) cut off the top of its receiver, the hole
#            filled, written as Saved/Blender/Meshy/SM_ZS_<Gun>_Bare/SM_ZS_<Gun>_Bare.fbx with a side picture; imported
#            by Tools/Import/import_optic_mounts.py as /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_BodyBare.
# Run: blender -b --factory-startup --python Tools/Blender/optic_mount_prep.py -- measure
#      blender -b --factory-startup --python Tools/Blender/optic_mount_prep.py -- cut
#      blender -b --factory-startup --python Tools/Blender/optic_mount_prep.py -- clean   (the Reich scopes: relief of the
#               painted-out stamps flattened in the normal map, the eyepiece ring plain - it faces the eye)
import bpy, sys, os, math, json
import numpy as np
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
MESHY = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
MODE = argv[0] if argv else "measure"

OPTICS = ["SM_ZS_US4x", "SM_ZS_DE4x", "SM_ZS_US2x", "SM_ZS_DE2x"]
# The sight lump on each gun, weapon space cm: x from..to, cut everything whose face centre is above z (read off the
# profiles in bounds.json: the receiver's top runs at 7.5-8.0 on the captured G41, 8.3-8.7 on the G41, 7.8 on the Garand).
CUTS = {
    "SM_ZS_G41B": (-23.6, -6.4, 8.15),
    "SM_ZS_G41": (-23.6, -8.6, 8.9),
    "SM_ZS_Garand": (-13.6, -3.6, 8.05),
}


def log(*a):
    print("OPTIC", " ".join(str(x) for x in a), flush=True)


def load(fbx):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=fbx)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return o


def verts(o):
    co = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get("co", co)
    return co.reshape(-1, 3)


def weapon(V):
    # Blender -> weapon space cm (as prep_meshy_gun.py's bounds.json)
    return np.stack([-V[:, 1] * 100, -V[:, 0] * 100, V[:, 2] * 100], 1)


def textured_cam_render(o, tex, path, loc, rot, ortho):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x = 800; scene.render.resolution_y = 800
    sh = scene.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"
    pm = bpy.data.materials.new("prev"); pm.use_nodes = True
    if os.path.exists(tex):
        tn = pm.node_tree.nodes.new("ShaderNodeTexImage"); tn.image = bpy.data.images.load(tex)
        pm.node_tree.links.new(tn.outputs["Color"], pm.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    o.data.materials.clear(); o.data.materials.append(pm)
    cam = bpy.data.objects.get("cam")
    if not cam:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.type = "ORTHO"; cam.data.ortho_scale = ortho
    cam.location = loc; cam.rotation_euler = rot
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def end_ring(W, x0, inward):
    # The glass at one end: the slab 0.6 cm deep from the end; the centre is the middle of its box in y and z, the radius
    # the largest distance in y-z of its vertices from that centre (the rim's outside).
    m = np.abs(W[:, 0] - x0) < 0.6
    s = W[m]
    cy, cz = (s[:, 1].max() + s[:, 1].min()) / 2, (s[:, 2].max() + s[:, 2].min()) / 2
    r = np.sqrt((s[:, 1] - cy) ** 2 + (s[:, 2] - cz) ** 2)
    # the inner edge: the smallest radius among the slab's outer-facing ring is not reliable on a soup; report quantiles
    return {"x": round(float(x0), 2), "y": round(float(cy), 2), "z": round(float(cz), 2), "r_out": round(float(r.max()), 2),
            "r_q50": round(float(np.quantile(r, 0.5)), 2), "r_q10": round(float(np.quantile(r, 0.1)), 2), "n": int(m.sum())}


if MODE == "measure":
    for name in OPTICS:
        fbx = MESHY + name + "/" + name + ".fbx"
        if not os.path.exists(fbx):
            continue
        o = load(fbx)
        V = verts(o)
        W = weapon(V)
        mn, mx = W.min(0), W.max(0)
        out = {"min": [round(float(v), 2) for v in mn], "max": [round(float(v), 2) for v in mx],
               "eyepiece": end_ring(W, mx[0], -1), "objective": end_ring(W, mn[0], 1)}
        # the tube's axis along its length: the middle of each 1 cm slice's box between the two ends, where it is round
        axis = []
        for x in range(int(math.ceil(mn[0])), int(math.floor(mx[0])) + 1):
            m = np.abs(W[:, 0] - x) < 0.5
            if m.sum() > 20:
                s = W[m]
                axis.append([x, round(float((s[:, 1].max() + s[:, 1].min()) / 2), 2), round(float(s[:, 2].min()), 2), round(float(s[:, 2].max()), 2)])
        out["slices"] = axis
        json.dump(out, open(MESHY + name + "/optic.json", "w"), indent=1)
        log(name, json.dumps({k: out[k] for k in ("min", "max", "eyepiece", "objective")}))
        # End-on: looking at the eyepiece (from the muzzle end in Blender: -Y), and at the objective.
        ext = float(max(mx[1] - mn[1], mx[2] - mn[2])) / 100.0 * 1.15
        tex = MESHY + name + "/" + name + "_BaseColor" + ("_Clean" if os.path.exists(MESHY + name + "/" + name + "_BaseColor_Clean.png") else "") + ".png"
        cz = float(out["eyepiece"]["z"]) / 100.0
        textured_cam_render(o, tex, MESHY + name + "/view_eyepiece.png", (0, -1.0, cz), (math.radians(90), 0, 0), ext)
        textured_cam_render(o, tex, MESHY + name + "/view_objective.png", (0, 1.0, cz), (math.radians(90), 0, math.radians(180)), ext)
        textured_cam_render(o, tex, MESHY + name + "/view_side_clean.png", (-1.0, 0, cz), (math.radians(90), 0, math.radians(-90)), float(mx[0] - mn[0]) / 100.0 * 1.1)

if MODE == "cut":
    only = argv[1:]
    for name, (x0, x1, zc) in CUTS.items():
        if only and name not in only:
            continue
        fbx = MESHY + name + "/" + name + ".fbx"
        o = load(fbx)
        me = o.data
        nf = len(me.polygons)
        cen = np.empty(nf * 3); me.polygons.foreach_get("center", cen); cen = cen.reshape(-1, 3)
        Wc = weapon(cen)
        kill = (Wc[:, 0] > x0) & (Wc[:, 0] < x1) & (Wc[:, 2] > zc)
        log(name, "faces", nf, "cut", int(kill.sum()))
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="DESELECT")
        bpy.ops.object.mode_set(mode="OBJECT")
        sel = kill.tolist()
        me.polygons.foreach_set("select", sel)
        me.update()
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.delete(type="FACE")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.delete_loose()
        bpy.ops.mesh.select_all(action="DESELECT")
        bpy.ops.mesh.select_non_manifold(extend=False, use_wire=False, use_boundary=True, use_multi_face=False, use_non_contiguous=False, use_verts=False)
        try:
            bpy.ops.mesh.fill_holes(sides=0)
        except Exception as e:
            log("fill failed", e)
        bpy.ops.object.mode_set(mode="OBJECT")
        # The fill (left selected) takes the colour of the receiver's bare steel just ahead of the cut, not the stretched
        # texture of the hole's edge (it read as a smeared patch of glow on the receiver's top).
        me = o.data
        nf = len(me.polygons)
        sel = np.zeros(nf, dtype=bool); me.polygons.foreach_get("select", sel)
        cen = np.empty(nf * 3); me.polygons.foreach_get("center", cen); Wc = weapon(cen.reshape(-1, 3))
        ref = np.array([x1 + 1.5, 0.0, zc - 0.4])
        d = np.linalg.norm(Wc - ref, axis=1); d[sel] = 1e9
        ri = int(np.argmin(d))
        uvl = me.uv_layers.active.data if me.uv_layers.active else None
        if uvl is not None and sel.any():
            ruv = uvl[me.polygons[ri].loop_start].uv.copy()
            for pi in np.nonzero(sel)[0]:
                p = me.polygons[int(pi)]
                for li in range(p.loop_start, p.loop_start + p.loop_total):
                    uvl[li].uv = ruv
            log(name, "fill faces", int(sel.sum()), "uv from face at", Wc[ri].round(1).tolist())
        out_name = name + "_Bare"
        outd = MESHY + out_name + "/"
        os.makedirs(outd, exist_ok=True)
        o.name = out_name
        if not o.data.materials:
            o.data.materials.append(bpy.data.materials.new("M_" + name))
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.fbx(filepath=outd + out_name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                                 global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        W = weapon(verts(o))
        log(out_name, "tris", sum(len(p.vertices) - 2 for p in o.data.polygons), "box", W.min(0).round(1).tolist(), W.max(0).round(1).tolist())
        tex = MESHY + name + "/" + name + "_BaseColor" + ("_Clean" if os.path.exists(MESHY + name + "/" + name + "_BaseColor_Clean.png") else "") + ".png"
        L = float(W[:, 0].max() - W[:, 0].min()) / 100.0
        textured_cam_render(o, tex, outd + "view_side.png", (-5, 0, 0), (math.radians(90), 0, math.radians(-90)), L * 1.1)
        # a close look at the cut from above and behind
        textured_cam_render(o, tex, outd + "view_cut.png", (-0.5, (-(x0 + x1) / 2) / 100.0 + 0.0, 0.5), (math.radians(45), 0, math.radians(-90)), 0.35)

if MODE == "clean":
    # The Reich scopes' eyepieces face the eye now: round 4 painted their eagle stamps out of the colour texture, but the
    # relief was left in the normal map (an eagle over a wreath showed embossed on the DE 4x's eyepiece ring, end-on in the
    # sight view). Here the normal map goes flat wherever round 4 painted the colour (BaseColor vs BaseColor_Clean), and
    # the eyepiece's rear face (the ring round the glass) is made plain steel, colour and relief. The round-4 clean
    # textures are kept as *_Clean_r4.png; the new ones are written as *_Clean.png (imported by
    # Tools/Import/import_optic_clean.py).
    def img_np(path, noncolor):
        im = bpy.data.images.load(path)
        if noncolor:
            im.colorspace_settings.name = "Non-Color"
        w, h = im.size
        a = np.empty(w * h * 4, dtype=np.float32); im.pixels.foreach_get(a)
        return im, a.reshape(h, w, 4)

    def save_np(a, path, noncolor):
        h, w = a.shape[:2]
        im = bpy.data.images.new(os.path.basename(path), w, h, alpha=True)
        if noncolor:
            im.colorspace_settings.name = "Non-Color"
        im.pixels.foreach_set(np.ascontiguousarray(a, dtype=np.float32).ravel())
        im.filepath_raw = path; im.file_format = "PNG"; im.save()

    def box(a, k):
        # separable box blur (2k+1), edges clamped
        for ax in (0, 1):
            p = np.concatenate([np.repeat(a.take([0], ax), k + 1, ax), a, np.repeat(a.take([-1], ax), k, ax)], ax)
            c = np.cumsum(p, ax, dtype=np.float64)
            n = a.shape[ax]
            a = ((c.take(range(2 * k + 1, 2 * k + 1 + n), ax) - c.take(range(0, n), ax)) / (2 * k + 1)).astype(np.float32)
        return a

    import shutil
    for name in [n for n in OPTICS if n.startswith("SM_ZS_DE")]:
        d = MESHY + name + "/"
        for kind in ("BaseColor", "Normal"):
            if not os.path.exists(d + name + "_" + kind + "_Clean_r4.png"):
                shutil.copyfile(d + name + "_" + kind + "_Clean.png", d + name + "_" + kind + "_Clean_r4.png")
        _, base = img_np(d + name + "_BaseColor.png", False)
        _, base_c = img_np(d + name + "_BaseColor_Clean_r4.png", False)
        _, nrm_c = img_np(d + name + "_Normal_Clean_r4.png", True)
        h, w = base.shape[:2]
        # A: where round 4 painted the colour (its stamps), grown a little
        painted = (np.abs(base[..., :3] - base_c[..., :3]).max(-1) > 0.04).astype(np.float32)
        painted = (box(painted, 6) > 0.02).astype(np.float32)
        del base
        # B: the eyepiece's rear face, from the mesh's UVs
        o = load(d + name + ".fbx")
        me = o.data
        opt = json.load(open(d + "optic.json"))
        ep = opt["eyepiece"]
        nf = len(me.polygons)
        cen = np.empty(nf * 3); me.polygons.foreach_get("center", cen); Wc = weapon(cen.reshape(-1, 3))
        nor = np.empty(nf * 3); me.polygons.foreach_get("normal", nor); nor = nor.reshape(-1, 3)
        Wn = np.stack([-nor[:, 1], -nor[:, 0], nor[:, 2]], 1)
        rad = np.sqrt((Wc[:, 1] - ep["y"]) ** 2 + (Wc[:, 2] - ep["z"]) ** 2)
        face = (Wc[:, 0] > ep["x"] - 0.9) & (Wn[:, 0] > 0.35) & (rad > ep["r_q10"] * 0.95) & (rad < ep["r_out"] * 1.03)
        uvl = me.uv_layers.active.data
        ring = np.zeros((h, w), dtype=np.float32)
        for pi in np.nonzero(face)[0]:
            p = me.polygons[int(pi)]
            uv = np.array([uvl[li].uv[:] for li in range(p.loop_start, p.loop_start + p.loop_total)]) * [w, h]
            for t in range(1, len(uv) - 1):
                tri = uv[[0, t, t + 1]]
                x0, y0 = np.floor(tri.min(0)).astype(int) - 1; x1, y1 = np.ceil(tri.max(0)).astype(int) + 1
                x0, y0 = max(x0, 0), max(y0, 0); x1, y1 = min(x1, w - 1), min(y1, h - 1)
                if x1 < x0 or y1 < y0:
                    continue
                yy, xx = np.mgrid[y0:y1 + 1, x0:x1 + 1] + 0.5
                (ax, ay), (bx, by), (cx, cy) = tri
                den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
                if abs(den) < 1e-9:
                    continue
                l1 = ((by - cy) * (xx - cx) + (cx - bx) * (yy - cy)) / den
                l2 = ((cy - ay) * (xx - cx) + (ax - cx) * (yy - cy)) / den
                inside = (l1 >= -0.02) & (l2 >= -0.02) & (1 - l1 - l2 >= -0.02)
                ring[y0:y1 + 1, x0:x1 + 1][inside] = 1.0
        ring = (box(ring, 3) > 0.01).astype(np.float32)
        log(name, "eyepiece faces", int(face.sum()), "ring px", int(ring.sum()), "painted px", int(painted.sum()))
        # The normal map: flat (0.5, 0.5, 1) wherever either, the edge feathered.
        m = np.clip(box(np.maximum(painted, ring), 4) * 1.5, 0, 1)[..., None]
        flat = np.array([0.5, 0.5, 1.0, 1.0], dtype=np.float32)
        nrm = nrm_c * (1 - m) + flat * m
        save_np(nrm, d + name + "_Normal_Clean.png", True)
        del nrm, nrm_c
        # The colour: the eyepiece ring plain - its own median steel with a faint grain of the texture round it.
        mr = np.clip(box(ring, 3) * 1.5, 0, 1)[..., None]
        sel = ring > 0.5
        med = np.median(base_c[sel][:, :3], axis=0) if sel.any() else np.array([0.08, 0.08, 0.09])
        grain = base_c[..., :3] - box(base_c[..., :3], 5)
        plain = np.concatenate([med[None, None, :] + 0.25 * grain, base_c[..., 3:]], -1)
        out = base_c * (1 - mr) + plain * mr
        save_np(np.clip(out, 0, 1), d + name + "_BaseColor_Clean.png", False)
        # a preview of what was changed (the mask over the colour), and the eyepiece end-on with the new colour
        prev = out.copy(); prev[..., 0] = np.maximum(prev[..., 0], m[..., 0] * 0.8)
        save_np(box(prev, 1)[::4, ::4], d + "clean_mask_preview.png", False)
        del base_c, out, prev, grain
        cz = float(ep["z"]) / 100.0
        ext = float(max(opt["max"][1] - opt["min"][1], opt["max"][2] - opt["min"][2])) / 100.0 * 1.15
        textured_cam_render(o, d + name + "_BaseColor_Clean.png", d + "view_eyepiece_r5.png", (0, -1.0, cz), (math.radians(90), 0, 0), ext)
