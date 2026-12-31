"""Points of the skin that lie in the same place must be pulled by the same bones, or the skin opens there when a joint bends.
Meshy's meshes come cut into islands (one per patch of the picture), and each copy of a point was weighted by itself.

  from weld_weights import weld;  weld(mesh_object)        (hand_joints.py, faces.py and cut_body.py call it)
"""
import numpy as np


def weld(me, near=0.00035):
    from mathutils import kdtree
    M = me.matrix_world; vs = me.data.vertices; n = len(vs); co = [M @ v.co for v in vs]
    kd = kdtree.KDTree(n)
    for i, c in enumerate(co): kd.insert(c, i)
    kd.balance(); up = list(range(n))
    def root(i):
        while up[i] != i: up[i] = up[up[i]]; i = up[i]
        return i
    for i, c in enumerate(co):
        for _, j, _ in kd.find_range(c, near):
            if j > i:
                a, b = root(i), root(j)
                if a != b: up[max(a, b)] = min(a, b)
    sets = {}
    for i in range(n): sets.setdefault(root(i), []).append(i)
    fixed = 0; vg = me.vertex_groups
    for g in sets.values():
        if len(g) < 2: continue
        W = {}; rows = []
        for i in g:
            w = {e.group: e.weight for e in vs[i].groups if e.weight > 0}; t = sum(w.values()) or 1.0; w = {k: x / t for k, x in w.items()}; rows.append(w)
            for k, x in w.items(): W[k] = W.get(k, 0.0) + x / len(g)
        if max(sum(abs(W.get(k, 0) - w.get(k, 0)) for k in set(W) | set(w)) for w in rows) < 0.004: continue
        top = sorted(W.items(), key=lambda x: -x[1])[:4]; t = sum(x for _, x in top); fixed += 1
        for i in g:
            for k in [e.group for e in vs[i].groups]:
                vg[k].remove([i])
            for k, x in top: vg[k].add([i], x / t, "REPLACE")
    print("WELD", me.name, "%d places made to agree" % fixed); return fixed
