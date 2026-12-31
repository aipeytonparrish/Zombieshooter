# Faces that move: three shapes on every head (Talk = the jaw drops, Blink = the lids close, Brow = a scowl), made from where the mouth
# and the eyes are on each scan, measured by eye from ruled front views. Writes the character's FBX again from its .blend, with the shapes.
#   blender -b --factory-startup --python Tools/Seal/faces.py -- [Recon Marksman ...] [look]
import bpy, sys, os, math
import numpy as np
from mathutils import Vector as V
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); SRC = ROOT + "/Saved/Blender/Meshy/"
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; LOOK = "look" in args; ONLY = [a for a in args if a != "look"]
# cm over the head bone (z) and to the side (x): the lips' seam z, x, half width | the eyes' z, left x, right x (None: behind glass)
FACE = {"Aircrew": (2.45, 0, 2.6, None), "Assault": (4.55, .2, 2.8, (11.5, -3.2, 3.4)), "Breacher": (5.3, 0, 3.0, (12.55, -3.5, 3.3)), "Civ_Man": (4.5, .1, 2.4, (11.6, -3.3, 3.2)),
        "Civ_Elder": (2.15, -1.4, 3.1, (9.7, -4.6, 1.9)), "Civ_Woman2": (1.75, .1, 2.8, (8.9, -3.2, 3.5)), "Civ_Young": (2.9, 0, 2.7, (10.6, -3.8, 3.2)),
        "Civ_Woman": (-.25, 0, 2.4, (6.4, -3.3, 3.4)), "Commander": (-.3, .1, 2.2, (7.4, -3.6, 3.7)), "Corpsman": (4.75, -.15, 3.1, None), "Desert": (2.5, 0, 2.6, None),
        "Fighter_A": (1.55, -.5, 3.0, (9.1, -4.4, 2.7)), "Fighter_B": (.7, -.15, 2.4, (8.35, -3.05, 3.35)), "Fighter_C": (.75, -.3, 3.0, (8.9, -4.3, 3.4)), "Fighter_D": (2.1, -.15, 2.4, (9.1, -3.4, 3.2)),
        "Fighter_E": (-.6, -.3, 2.7, (7.1, -4.0, 3.2)), "Fighter_F": (5.5, -.3, 2.6, (12.5, -4.1, 2.65)), "Fighter_G": (2.2, -.3, 2.6, (10.0, -4.0, 3.1)), "Fighter_H": (5.0, .1, 2.6, (12.65, -3.5, 3.3)),
        "Fighter_I": (3.85, .4, 2.8, (11.4, -3.4, 3.4)), "Fighter_J": (5.15, -.7, 2.7, (12.95, -4.1, 2.5)), "Fighter_K": (3.1, .1, 2.3, (10.0, -3.15, 3.2)), "Fighter_L": (5.2, -.2, 2.8, (12.5, -3.2, 3.5)),
        "Fighter_M": (7.75, .1, 2.7, (14.45, -3.2, 3.15)), "Fighter_N": (2.8, .1, 2.2, (10.4, -3.5, 3.4)),
        "Marksman": (5.2, -.3, 2.6, (12.7, -3.4, 3.1)), "Medic": (4.4, .2, 2.6, None), "Mountain": (6.15, 0, 2.7, (13.35, -3.3, 3.2)), "Night": (4.7, 0, 2.6, (11.6, -3.1, 2.9)), "Recon": (4.85, 0, 2.6, (11.55, -3.4, 3.0))}
import sys as _s, os as _o; _s.path.insert(0, _o.path.dirname(_o.path.abspath(__file__))); from weld_weights import weld
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
for short, (mz, mx, mw, eyes) in FACE.items():
    if ONLY and short not in ONLY: continue
    NAME = "SK_ZS_Seal_" + short; bpy.ops.wm.open_mainfile(filepath=SRC + NAME + "/" + NAME + ".blend")
    arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; lo = [o for o in bpy.data.objects if o.type == "MESH" and any(m.type == "ARMATURE" for m in o.modifiers)][0]; arm.data.pose_position = "REST"
    weld(lo)      # (no cracks where the skin is cut into islands)
    H = arm.matrix_world @ arm.data.bones["head"].head_local; M = np.array(lo.matrix_world); n = len(lo.data.vertices)
    co = np.empty(n * 3, np.float32); lo.data.vertices.foreach_get("co", co); co = co.reshape(-1, 3).astype(np.float64); w = co @ M[:3, :3].T + M[:3, 3]
    p = (w - np.array(H)) * 100; gi = lo.vertex_groups["head"].index; hw = np.array([sum(g.weight for g in v.groups if g.group == gi) for v in lo.data.vertices])      # cm, face towards -Y
    near = (np.abs(p[:, 0] - mx) < 1.2) & (np.abs(p[:, 2] - mz) < 0.5) & (hw > 0.5) & (p[:, 1] < -7); front = np.percentile(p[near, 1], 25) if near.any() else -12.0
    x, y, z = p[:, 0], p[:, 1] - front, p[:, 2] - mz; keys = {}      # (y: 0 at the lips, positive into the head)
    # the jaw turns about its hinge in front of the ear; the lips part along the seam, the corners stay
    arc = 0.22 * np.clip(np.abs(x - mx) / mw, 0, 1.4) ** 2; corner = 1 - 0.80 * ss(0.55 * mw, 1.35 * mw, np.abs(x - mx)) * (1 - ss(-3.6, -1.2, -np.abs(z)) * 0) * ss(-3.2, -0.6, z)
    low = ss(-0.02, 0.16, -(z + arc)) * corner * (1 - ss(5.2, 9.5, -z)) * (1 - ss(5.5, 9.0, y)) * (1 - ss(5.0, 7.2, np.abs(x - mx))) * ss(-1.7, -0.8, y) * np.clip(hw, 0, 1)
    a = math.radians(6.6); hy, hz = 8.5, 4.2; dy, dz = y - hy, z - hz; d = np.zeros((n, 3)); d[:, 1] = (dy * math.cos(a) - dz * -math.sin(a) - dy) * low; d[:, 2] = (dz * math.cos(a) + dy * math.sin(a) - dz) * low
    up = np.exp(-((z - 0.45) / 0.45) ** 2) * (z > -0.02) * (1 - ss(0.5 * mw, 1.1 * mw, np.abs(x - mx))) * (np.abs(y - 0.3) < 1.6) * hw; d[:, 2] += 0.16 * up; keys["Talk"] = d
    b = np.zeros((n, 3)); br = np.zeros((n, 3))
    if eyes:
        ez = eyes[0] - mz
        for ex in eyes[1:]:
            q = (np.abs(x - ex) < 1.0) & (np.abs(z - ez) < 0.4) & (hw > 0.5); ey = np.percentile(y[q], 30) if q.any() else 1.5
            u = (x - ex) / 1.75; side = np.clip(1 - u * u, 0, 1) ** 0.5 * (np.abs(y - ey) < 1.7) * np.clip(hw, 0, 1); hh = 0.52 * np.clip(1 - 0.55 * u * u, 0.2, 1); t = z - ez
            lid = -hh * 0.75      # (where the lids meet: low, as they do)
            new = np.where(t > hh, t - (hh - lid) * np.exp(-((t - hh) / 0.55) ** 2), np.where(t > lid, lid + (t - lid) * 0.04, t))
            b[:, 2] += (new - t) * side; b[:, 1] -= 0.10 * side * np.exp(-(t / 0.6) ** 2)
            br[:, 2] -= 0.42 * np.exp(-((t - 1.75) / 0.85) ** 2) * np.exp(-((np.abs(x - mx) - 2.0) / 1.7) ** 2) * (np.abs(y - ey) < 2.6) * hw * 0.5
        br[:, 2] = np.maximum(br[:, 2], -0.45)
    keys["Blink"] = b; keys["Brow"] = br
    Mi = np.linalg.inv(M[:3, :3]); lo.shape_key_clear() if lo.data.shape_keys else None; lo.shape_key_add(name="Basis", from_mix=False)
    for k, v in keys.items():
        s = lo.shape_key_add(name=k, from_mix=False); s.data.foreach_set("co", (co + (v / 100) @ Mi.T).astype(np.float32).ravel()); s.value = 0
    print("FACE", short, "lips' depth %.1f" % front, {k: (int((np.abs(v).max(1) > 0.01).sum()), round(float(np.abs(v).max()), 2)) for k, v in keys.items()})
    if LOOK:
        s = bpy.context.scene; s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "TEXTURE"; s.render.resolution_x = s.render.resolution_y = 420; s.view_settings.exposure = 1.2; s.render.film_transparent = False
        cam = bpy.data.cameras.new("c"); cam.type = "ORTHO"; cam.ortho_scale = 0.22; c = bpy.data.objects.new("c", cam); s.collection.objects.link(c); s.camera = c; K = lo.data.shape_keys.key_blocks
        for o in bpy.data.objects: o.hide_render = o not in (lo, c)
        dv = V((0.45, -1, 0.08)).normalized(); c.location = H + V((0, 0, 0.065)) + dv * 2; c.rotation_euler = (-dv).to_track_quat("-Z", "Y").to_euler()
        for i, (ta, bl, bw) in enumerate(((0, 0, 0), (1, 0, 0), (0.4, 1, 0), (0.75, 0.55, 1))):
            K["Talk"].value, K["Blink"].value, K["Brow"].value = ta, bl, bw; s.render.filepath = ROOT + "/Saved/AB/seal/faces3/%s_%d.png" % (short, i); bpy.ops.render.render(write_still=True)
        for k in K: k.value = 0
        for o in bpy.data.objects: o.hide_render = False
    lo.data.materials[0].name = "M_" + NAME
    for o in bpy.data.objects: o.select_set(o in (arm, lo)); o.hide_set(False) if o in (arm, lo) else None
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=SRC + NAME + "/" + NAME + "_face.fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                             use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
