# The ground of the hospital's quarter, as game meshes.   blender -b --factory-startup --python Tools/World/hosp_mesh.py
# Saved/Blender/Seal/hosp/HospNear.fbx (2 m grid) and HospFar.fbx; vertex red oil-black sand, green sand, blue street (Tools/World/hosp.py).
import os, sys
import numpy as np
_h = os.path.dirname(os.path.abspath(__file__)); sys.argv = [sys.argv[0], "--", "nothing"]; __file__ = os.path.join(_h, "lake_mesh.py"); exec(compile(open(__file__, encoding="utf-8").read(), __file__, "exec"))
OUT = SEAL + "hosp/"; os.makedirs(OUT, exist_ok=True); D = np.load(ROOT + "/Saved/Blender/Hosp/hosp.npz")
def grid(name, ax, Z, C, hole=None):
    c = float(ax[1] - ax[0]); gx, gy = np.gradient(Z, c); N = np.stack([-gx, gy, np.ones_like(Z)], -1); N /= np.linalg.norm(N, axis=-1, keepdims=True); n = len(ax); X, Y = np.meshgrid(ax, ax, indexing="ij"); co = np.stack([X, -Y, Z], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(n - 1), indexing="ij"); a = (i * n + j).ravel(); q = np.stack([a, a + 1, a + n + 1, a + n], -1)
    if hole is not None: q = q[~hole.ravel()]
    t = np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]); used, inv = np.unique(t, return_inverse=True); mesh(OUT + name, co[used], inv.reshape(-1, 3), co[used][:, :2] * .01, "M", N.reshape(-1, 3)[used], C.reshape(-1, 4)[used])
ax, fx = D["X"].astype(float), D["FX"].astype(float); grid("HospNear", ax, D["Z"].astype(float), D["W"])
I = ax[-1]; ins = (fx[:-1] >= -I + 2) & (fx[1:] <= I - 2); low = np.maximum(np.abs(fx)[:, None], np.abs(fx)[None, :]) < I + (fx[1] - fx[0]); C = np.zeros(D["FZ"].shape + (4,)); C[..., 0] = D["FR"]; C[..., 2] = D["FB"]; C[..., 1] = 1; C[..., 3] = 1
grid("HospFar", fx, np.where(low, D["FZ"] - .6, D["FZ"]).astype(float), C, ins[:, None] & ins[None, :])
