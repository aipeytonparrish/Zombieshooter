"""Writes Source/Zombieshooter/Private/Weapons/ZSGunSealParts.inl from Tools/Seal/guns.json: the raid's guns as the game's
gun collection wants them (one body each; "~" parts are places on it). Run after editing guns.json.   python Tools/Seal/gun_parts.py"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
G = json.load(open(ROOT + "/Tools/Seal/guns.json"))
ROLE = {"Vgrip": "Mount"}
NAME = {"Vgrip": "Housing"}      # (the support hand closes round it, as round the MP 40's magazine housing)
SKIP = {"SFSCAR": ("Vgrip",), "SFPistol": (), "SFRPG": ()}


def v(p):
    return "FVector(%s)" % ", ".join("%gf" % c if "." in "%g" % c else "%g.f" % c for c in p)


out = ["// The SEAL raid's guns: scans made with the owner's Meshy account, prepared by Tools/Blender/prep_meshy_gun.py and",
       "// gun_mag_prep.py, imported by Tools/Seal/import_seal.py. Written by Tools/Seal/gun_parts.py from Tools/Seal/guns.json:",
       "// do not edit by hand. Weapon space, cm: X toward the muzzle, Y right, Z up. \"~\" parts are places on the body, not meshes.", ""]
for gun in ("SFCQB", "SFSCAR", "SFDMR", "SFLMG", "SFShot", "SFAK", "SFPKM", "SFSVD", "SFRPG", "SFM4", "SF416", "SFMK48", "SFBolt", "SFPDW", "SFSMG", "SFSPR", "SFEBR", "SFAR10", "SFBLK", "SFLong",
            "SFAuto", "SFFifty", "SFMG60", "SFAKS"):
    g = G[gun]
    b = g.get("body") or [g["bounds"]["min"], g["bounds"]["max"]]
    out.append("ZS_GUN_BEGIN(%s)" % gun)
    out.append('ZS_GUN_PART(%s, TEXT("Body"), EZSGunPartRole::Receiver, %s, %s)' % (gun, v([round(c, 1) for c in b[0]]), v([round(c, 1) for c in b[1]])))
    parts = dict(g["parts"])
    if g.get("rail") and "Rail" not in parts:
        parts["Rail"] = [[-13, -1, g["rail"] - 1], [20, 1, g["rail"]]]
    if g.get("optic") == "none":
        parts.pop("Rail", None)
    for n, (mn, mx) in parts.items():
        if n in SKIP.get(gun, ()):
            continue
        out.append('ZS_GUN_PART(%s, TEXT("~%s"), EZSGunPartRole::%s, %s, %s)' % (gun, NAME.get(n, n), ROLE.get(n, n), v(mn), v(mx)))
    out += ["ZS_GUN_END(%s)" % gun, ""]
out += ["// The holographic sight on their rails: hollow, so the eye looks through it. Its rail groove's roof is at Z -2.38.",
        "ZS_GUN_BEGIN(SFHolo)",
        'ZS_GUN_PART(SFHolo, TEXT("Body"), EZSGunPartRole::Optic, FVector(-4.8f, -2.1f, -2.38f), FVector(4.8f, 2.1f, 2.93f))',
        'ZS_GUN_PART(SFHolo, TEXT("Reticle"), EZSGunPartRole::Reticle, FVector(-1.6f, -0.17f, 1.03f), FVector(-1.5f, 0.17f, 1.37f))',
        "ZS_GUN_END(SFHolo)", ""]
open(ROOT + "/Source/Zombieshooter/Private/Weapons/ZSGunSealParts.inl", "w", newline="\n").write("\n".join(out))
print("ok", len(out))
