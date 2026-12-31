"""Where a filmed or written walk repeats: the two moments between which it can loop, best first (for retarget.py --loop a,b).
  blender -b --factory-startup --python Tools/Seal/find_loop.py -- <clip_bare.glb> [shortest] [longest]"""
import bpy, sys
import numpy as np
a = sys.argv[sys.argv.index("--") + 1:]; lo, hi = float(a[1]) if len(a) > 1 else 0.7, float(a[2]) if len(a) > 2 else 2.4
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.fps = 24; bpy.ops.import_scene.gltf(filepath=a[0]); arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
f0, f1 = (arm.animation_data.action or bpy.data.actions[0]).frame_range; hip = [b for b in arm.pose.bones if b.name in ("pelvis", "Hips")][0]; T = np.arange(f0, f1, 0.8); P = []; root = []      # 30 a second
for f in T:
    sc.frame_set(int(f), subframe=f - int(f)); m = arm.matrix_world; h = (m @ hip.matrix).translation; root.append(h[:]); P.append([((m @ b.matrix).translation - h)[:] for b in arm.pose.bones])
P = np.array(P); root = np.array(root); V = np.gradient(P, axis=0) * 3; n = len(T); best = []
for i in range(2, n - 2):
    for j in range(i + int(lo * 30), min(n - 2, i + int(hi * 30))): best.append((np.linalg.norm(P[i] - P[j], axis=1).mean() + np.linalg.norm(V[i] - V[j], axis=1).mean(), i, j))
best.sort(); seen = []
for d, i, j in best:
    if any(abs(i - p) < 4 and abs(j - q) < 4 for p, q in seen): continue
    seen.append((i, j)); g = root[j] - root[i]; print("LOOP %.2f,%.2f  length %.2f s  apart %.1f cm  speed %.2f m/s" % (i / 30, j / 30, (j - i) / 30, d * 100, np.hypot(g[0], g[1]) / ((j - i) / 30)))
    if len(seen) > 7: break
