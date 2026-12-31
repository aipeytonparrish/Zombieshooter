# The village's animals (goat, donkey, dog: Meshy models with a four-legged rig and moves of its library) made ready for the engine: one body and one
# file per move, all on the same bones, in centimetres. Meshy puts the body anywhere from 20 cm under the ground to 20 over it, another height in
# every clip: here each move's lowest hoof stands on the ground. Prints how fast the feet go back in the walk and the run (the speed to move at).
#   blender -b --factory-startup --python Tools/Seal/animals.py -- [goat donkey dog] [look]
# Reads SourceArt/ThirdParty/SealAfghan/animals/<name>_<move>.glb; writes Saved/Blender/Seal/animals/. Then glb_extract.py on <name>_idle.glb, import.sh animals.
import bpy, sys, os, glob, math
import numpy as np
from mathutils import Matrix, Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/SourceArt/ThirdParty/SealAfghan/animals/"; OUT = ROOT + "/Saved/Blender/Seal/animals/"; os.makedirs(OUT, exist_ok=True)
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; LOOK = "look" in args; NAMES = [a for a in args if a != "look"] or ["goat", "donkey", "dog"]
# The library's grazing folds a goat's head in under its chest: ours is the quiet stand, twice through, with the neck let down joint by joint (degrees).
GRAZE = {"goat": {"neck_01": 84, "neck1": 0, "neck2": -14, "head": -26}, "donkey": {"neck_01": 68, "neck1": 26, "neck2": 2, "head": -34}}
FACES = {"goat": 14000, "donkey": 20000, "dog": 16000}
def only(*o):
    bpy.ops.object.select_all(action="DESELECT")
    for x in o: x.hide_set(False); x.select_set(True)
    bpy.context.view_layer.objects.active = o[0]
for name in NAMES:
    files = [(f, os.path.basename(f)[len(name) + 1:-4]) for f in sorted(glob.glob(SRC + name + "_*.glb"), key=lambda p: ("_idle.glb" not in p, p))]
    files = [q for q in files if q[1] != "graze"] + ([(SRC + name + "_idle.glb", "graze")] if name in GRAZE else [])
    for f, move in files:
        bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; s.render.fps = 30
        bpy.ops.import_scene.gltf(filepath=f)
        arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; me = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.vertices))
        for o in list(bpy.data.objects):
            if o.type == "MESH" and o is not me: bpy.data.objects.remove(o)
        for pb in arm.pose.bones: pb.custom_shape = None
        act = arm.animation_data.action; n = max(int(math.floor(act.frame_range[1])), 1); dg = bpy.context.evaluated_depsgraph_get()
        poses, lows, toes = [], [], []
        TOES = [b for b in arm.data.bones.keys() if b.endswith("Toe.L") or b.endswith("Toe.R")]
        for i in range(n + 1):
            s.frame_set(i); poses.append({p.name: (arm.matrix_world @ p.matrix).copy() for p in arm.pose.bones}); toes.append([list(poses[-1][t].translation) for t in TOES])
            e = me.evaluated_get(dg); c = np.empty(len(e.data.vertices) * 3, np.float32); e.data.vertices.foreach_get("co", c); c = c.reshape(-1, 3) @ np.array(e.matrix_world)[:3, :3].T + np.array(e.matrix_world)[:3, 3]; lows.append(float(np.percentile(c[:, 2], 0.15)))
        # (a run has its moment in the air: the ground is where the feet get to, not where they are at any one frame)
        down = float(np.percentile(lows, 4)); lift = Matrix.Translation((0, 0, -down))
        T = np.array(toes); back = []
        for k in range(len(TOES)):
            v = np.diff(T[:, k, 1]) * 30; on = v > 0.35 * max(v.max(), 0.01)      # (the half of the step in which the foot goes back)
            if on.any(): back += list(v[on])
        speed = float(np.median(back)) * 100 if back else 0
        gap = max((poses[0][b].translation - poses[-1][b].translation).length for b in poses[0]) * 100
        if gap > 3 and move in ("run", "walk"): poses.append(poses[0]); n += 1      # (the step closes)
        if move == "graze":
            poses = poses[:-1] * 2 + [poses[0]]; n = len(poses) - 1; kids = {b.name: [c.name for c in b.children_recursive] for b in arm.data.bones}
            for i, P in enumerate(poses):
                P = poses[i] = {b: m.copy() for b, m in P.items()}; w = 2 * math.pi * i / n
                for b, deg in GRAZE[name].items():
                    a = math.radians(deg + 3.0 * math.sin(3 * w) * (b == "neck_01") + 5.0 * math.sin(9 * w) * (b == "head")); at = P[b].translation.copy()
                    R = Matrix.Translation(at) @ Matrix.Rotation(math.radians(7) * math.sin(w) * (b == "neck_01"), 4, "Z") @ Matrix.Rotation(a, 4, "X") @ Matrix.Translation(-at)
                    for c in [b] + kids[b]: P[c] = R @ P[c]
        # centimetres: the rest, the skin and every pose
        arm.animation_data_clear(); arm.data.pose_position = "REST"; bpy.context.view_layer.update(); K = 100.0
        only(me); bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        only(arm); bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        for o in (me, arm): o.scale = (K, K, K)
        only(me, arm); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        for o in list(bpy.data.objects):
            if o not in (me, arm): bpy.data.objects.remove(o)
        s.unit_settings.scale_length = 0.01; arm.name = "Armature"; arm.data.pose_position = "POSE"; me.name = "SK_ZS_Seal_Animal_" + name
        for m in me.modifiers:
            if m.type == "ARMATURE": m.object = arm
        me.parent = arm; rest = {b.name: b.matrix_local.copy() for b in arm.data.bones}
        for p in arm.pose.bones: p.rotation_mode = "QUATERNION"
        prev = {}
        for i, P in enumerate(poses):
            Q = {}
            for b, m in P.items():
                l, r, _ = (lift @ m).decompose(); Q[b] = Matrix.Translation(l * K) @ r.to_matrix().to_4x4()
            for p in arm.pose.bones:
                b = p.bone; bs = (rest[b.parent.name].inverted() @ rest[b.name]).inverted() @ (Q[b.parent.name].inverted() @ Q[b.name]) if b.parent else rest[b.name].inverted() @ Q[b.name]
                l, r, _ = bs.decompose()
                if p.name in prev and prev[p.name].dot(r) < 0: r.negate()
                prev[p.name] = r.copy(); p.location, p.rotation_quaternion, p.scale = l, r, (1, 1, 1)
                p.keyframe_insert("location", frame=i); p.keyframe_insert("rotation_quaternion", frame=i)
        s.frame_start, s.frame_end = 0, n
        print("ANIMAL %s %s: %d frames %.2f s, was %.1f cm off the ground, feet back at %.0f cm/s, ends %.1f cm from where it began" % (name, move, n, n / 30, down * 100, speed, gap), flush=True)
        only(arm, me)
        if move == "idle":
            only(me); mod = me.modifiers.new("less", "DECIMATE"); mod.ratio = min(1, FACES[name] / len(me.data.polygons)); mod.use_collapse_triangulate = True
            while me.modifiers[0] is not mod and me.modifiers[0].name != "less": bpy.ops.object.modifier_move_up(modifier="less")
            bpy.ops.object.modifier_apply(modifier="less"); bpy.ops.object.shade_smooth()
            arm.data.pose_position = "REST"; bpy.context.view_layer.update(); only(arm, me)
            bpy.ops.export_scene.fbx(filepath=OUT + me.name + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False,
                                     apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
            print("BODY", me.name, len(me.data.polygons), "faces", [round(x, 1) for x in me.dimensions]); arm.data.pose_position = "POSE"
        only(arm)
        bpy.ops.export_scene.fbx(filepath=OUT + "A_ZS_Seal_%s_%s.fbx" % (name, move), use_selection=True, object_types={"ARMATURE"}, add_leaf_bones=False, bake_anim=True, bake_anim_use_all_bones=True,
                                 bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0)
        if LOOK:
            s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "TEXTURE"; s.view_settings.view_transform = "Standard"
            c = bpy.data.cameras.new("c"); c.type = "ORTHO"; c.ortho_scale = max(me.dimensions) * 1.45; c.clip_end = 5000; o = bpy.data.objects.new("c", c); s.collection.objects.link(o); s.camera = o
            g = bpy.data.meshes.new("g"); g.from_pydata([(-200, -200, 0), (200, -200, 0), (200, 200, 0), (-200, 200, 0)], [], [(0, 1, 2, 3)]); go = bpy.data.objects.new("g", g); s.collection.objects.link(go)
            o.location = (400, 0, me.dimensions.z * 0.55 + 18); o.rotation_euler = (math.radians(87), 0, math.pi / 2); s.render.resolution_x, s.render.resolution_y = 480, 400
            for k in range(4): s.frame_set(round(n * k / 4)); s.render.filepath = OUT + "look_%s_%s_%d.png" % (name, move, k); bpy.ops.render.render(write_still=True)
