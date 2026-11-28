"""Log length and root / pelvis travel of the UE5 zombie clips (/Game/Zombie_Anim) used by the dismemberment zombies."""
import unreal

AL = unreal.AnimationLibrary
for n in ["A_Zombie_idle_1", "A_Zombie_idle_2", "A_Zombie_idle_3", "A_Zombie_walk_forward", "A_Zombie_aggressive_walk_1",
          "A_Zombie_run_forward", "A_Zombie_Scream_1", "A_Zombie_Scream_2", "A_Zombie_Attack_1", "A_Zombie_Attack_2", "A_Zombie_Attack_3",
          "A_Zombie_Attack_4", "A_Zombie_Attack_5", "A_Zombie_Hit_reaction_1", "A_Zombie_Hit_reaction_2", "A_Zombie_Hit_reaction_3",
          "A_Zombie_Hit_reaction_4", "A_Zombie_Hit_reaction_5", "A_Zombie_Hit_reaction_6"]:
    a = unreal.load_asset("/Game/Zombie_Anim/Animations/%s" % n)
    if not a:
        unreal.log_warning("[ZSAnim] missing " + n)
        continue
    L = a.get_play_length()
    out = []
    for bone in ("root", "pelvis"):
        try:
            p0 = AL.get_bone_pose_for_time(a, bone, 0.0, False).translation
            p1 = AL.get_bone_pose_for_time(a, bone, L, False).translation
            out.append("%s d=(%.0f,%.0f,%.0f)" % (bone, p1.x - p0.x, p1.y - p0.y, p1.z - p0.z))
        except Exception as e:  # noqa: BLE001
            out.append("%s err %s" % (bone, e))
    unreal.log_warning("[ZSAnim] %s len=%.2f rootmotion=%s %s" % (n, L, a.get_editor_property("enable_root_motion"), " ".join(out)))

# Stride: how far a foot travels front-to-back (component space) through the loop - the clips are in place.
for n in ["A_Zombie_walk_forward", "A_Zombie_aggressive_walk_1", "A_Zombie_run_forward"]:
    a = unreal.load_asset("/Game/Zombie_Anim/Animations/%s" % n)
    L = a.get_play_length()
    for bone in ("foot_l", "foot_r"):
        ys, xs = [], []
        for i in range(31):
            t = L * i / 30.0
            # component-space: walk the parent chain
            chain = []
            b = bone
            tr = unreal.Transform()
            names = ["root", "pelvis", "thigh_" + bone[-1], "calf_" + bone[-1], bone]
            for nm in names:
                tr = AL.get_bone_pose_for_time(a, nm, t, False).multiply(tr) if False else tr
            p = None
            acc = unreal.Transform()
            for nm in names:
                local = AL.get_bone_pose_for_time(a, nm, t, False)
                acc = local.multiply(acc)
            p = acc.translation
            xs.append(p.x)
            ys.append(p.y)
        unreal.log_warning("[ZSAnim] %s %s x range %.0f y range %.0f len %.2f" % (n, bone, max(xs) - min(xs), max(ys) - min(ys), L))
