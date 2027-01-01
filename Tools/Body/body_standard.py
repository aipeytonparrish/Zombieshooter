"""The body standard inside the editor (Docs/BodyStandard.md). Every importer of a body, or of anything worn on one, uses these two:

  ready(fbx, put)   before the import: the file with its armature called `root` (fbx_root.py)
  refuse(mesh)      after it: "" when the mesh is right, else what is wrong - then it is not saved

judge(mesh) gives the whole list; audit_bodies.py runs it over everything in the game.
"""
import os
import sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fbx_root

NEED = {"pelvis": "root", "spine_01": "pelvis", "spine_02": "spine_01", "spine_03": "spine_02", "neck_01": "spine_03", "head": "neck_01"}
for s in "lr":
    NEED.update({"clavicle_" + s: "spine_03", "upperarm_" + s: "clavicle_" + s, "lowerarm_" + s: "upperarm_" + s, "hand_" + s: "lowerarm_" + s,
                 "thigh_" + s: "pelvis", "calf_" + s: "thigh_" + s, "foot_" + s: "calf_" + s, "ball_" + s: "foot_" + s})


def judge(mesh):
    m = unreal.SkeletonModifier()
    if not m.set_skeletal_mesh(mesh): return ["cannot be read"], {}
    names = [str(n) for n in m.get_all_bone_names()]; low = [n.lower() for n in names]; bad = []
    if not names: return ["no bones"], {}
    par = {n.lower(): str(m.get_parent_name(n)).lower() for n in names}; tops = [n for n in low if par[n] in ("none", "")]
    if "pelvis" not in low: return None, {}      # (an animal, a vehicle: not a person)
    if low[0] != "root": bad.append("NO ROOT: the first bone is " + names[0])
    if len(tops) > 1: bad.append("more than one top bone: " + ", ".join(tops))
    if low[0] == "root":
        t = m.get_bone_transform(names[0], True); p, r, s = t.translation, t.rotation.rotator(), t.scale3d
        if max(abs(p.x), abs(p.y), abs(p.z)) > 0.1: bad.append("root off the ground point: %.2f %.2f %.2f" % (p.x, p.y, p.z))
        if max(abs(r.roll), abs(r.pitch), abs(r.yaw)) > 0.1: bad.append("root turned: roll %.1f pitch %.1f yaw %.1f" % (r.roll, r.pitch, r.yaw))
        if max(abs(s.x - 1), abs(s.y - 1), abs(s.z - 1)) > 0.001: bad.append("root scaled: %.3f %.3f %.3f" % (s.x, s.y, s.z))
    for n, want in NEED.items():
        if n not in par: bad.append("missing " + n)
        elif par[n] != want: bad.append("%s hangs from %s, not %s" % (n, par[n], want))
    hip = m.get_bone_transform("pelvis", True).translation if "pelvis" in names else None
    return bad, {"bones": len(names), "first": names[0], "hips": round(hip.z, 1) if hip else None, "skeleton": mesh.get_editor_property("skeleton").get_name() if mesh.get_editor_property("skeleton") else None}


def ready(fbx, put=None): return fbx_root.fix(fbx, put)


def refuse(mesh):
    bad, info = judge(mesh)
    return "; ".join(bad) if bad else ""
