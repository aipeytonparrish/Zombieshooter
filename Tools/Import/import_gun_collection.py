"""Import the owner's big weapon collection (assault rifles / SMGs / DMRs, the RD-704's artist; FBX parts modelled in place,
SourceArt/ThirdParty/GunCollection/<Gun>/) as static-mesh parts with PBR materials, and write the parts' layout for the
game code.

Output (git-ignored, derived from licensed packs): /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_<Part>, MI_..., textures.
Also writes Source/Zombieshooter/Private/Weapons/ZSGunCollectionParts.inl (versioned): for every gun, its parts with a
role (base part / magazine / optic / reticle / suppressor / muzzle brake / vertical grip / grip / handguard / barrel /
stock) and their bounds in weapon space (X = barrel, Y = right, Z = up, cm), from which AZSWeapon_Collection places the
hands, the sight line and the muzzle.

Parts are classified by name. Skipped: lenses / glass (the reticle carries the optic), loose rounds, lights, bipods,
duplicate "GroupedParts" exports, transparent magazines, iron sights when the gun has an optic, all but one optic and one
magazine per gun. Two texture layouts: "Unreal" (BaseColor / Normal / OcclusionRoughnessMetallic -> M_ZS_PBR_ORM) and
"PBR" (BaseColor / Normal_directX / Metallic / Roughness / Mixed_AO -> M_ZS_PBR_Master).
"""
import os
import re
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "GunCollection")
DEST_ROOT = zs.IMPORT_ROOT + "/Weapons/Collection"
INL = os.path.join(zs.PROJECT_DIR, "Source", "Zombieshooter", "Private", "Weapons", "ZSGunCollectionParts.inl")
ORM_MASTER = zs.IMPORT_ROOT + "/Materials/M_ZS_PBR_ORM"

# Gun -> optic preference (substring of the part folder, first match wins).
SCOPED = ("riflescope", "reiflescope", "scope_mark", "hamr", "pm2")
DOTS = ("red_dot", "reddot", "romeo", "reflex", "aimpoint", "holographic", "eotech", "rmr", "holosun", "acro", "fastfire")
GUNS = {
    "MP7A2": DOTS, "M4A1": DOTS, "Vector": DOTS, "MK47": SCOPED + DOTS, "SA58": ("eotech",) + DOTS, "SCARH": DOTS, "SCARL": DOTS,
    "EVO3": DOTS, "MP9": DOTS, "MPX": None,   # its holographic sight is modelled with a closed window: iron sights
    "RSASS": SCOPED, "MK18": SCOPED, "SR25": SCOPED, "G28": SCOPED, "G28P": SCOPED,
}
SKIP = ("lens", "lems", "glass", "grouped", "transparent", "light", "tactical_device", "bipod", "ammo", "geissele")


def role_of(folder, stem):
    n = (folder + "/" + stem).lower()
    if "reticle" in n:
        return "reticle"
    if any(k in n for k in ("silencer", "suppressor", "moderator")) and "brake" not in n:
        return "suppressor"
    if any(k in n for k in ("brake", "flashhider", "flash_hider")):
        return "brake"
    if any(k in n for k in ("foregrip", "fore_grip", "vertical", "tactical_grip", "rvg", "afg")):
        return "vgrip"
    if "magazine" in n:
        return "magazine"
    if any(k in n for k in ("mechanical_sight", "iron_sight", "iron sight")):
        return "ironsight"
    if any(k in n for k in SCOPED + DOTS) and "mount" not in n:
        return "optic"
    if "grip" in n:
        return "grip"
    if "stock" in n or "buffer_tube" in n:
        return "stock"
    if "handguard" in n:
        return "handguard"
    if "barrel" in n:
        return "barrel"
    if "mount" in n:
        return "mount"
    if "rail" in n:
        return "rail"
    return "receiver"


def find_dir(root, names):
    for n in os.listdir(root):
        if n.lower() in names:
            return os.path.join(root, n)
    return None


VARIANT_DIRS = ("black", "fde", "olive", "white", "grey", "gray", "sand", "tan", "red")


def _first(dp, endings):
    for e in endings:
        for f in sorted(os.listdir(dp)):
            if f.lower().endswith(e.lower()):
                return os.path.join(dp, f)
    return None


def tex_maps(tex_root, folder, stem):
    """{param: (path, kind)} for the part, Unreal ORM layout or PBR layout; {} if none found. Texture folders are matched
    to the FBX folder by name (exact, then by similarity: the pack spells some differently), colour variants
    (_BaseColor_BLACK, black/ sub-folders) prefer the plain / black version."""
    import difflib
    if not tex_root:
        return {}, None
    for layout in ("unreal", "unreal_engine", "pbr"):
        lroot = find_dir(tex_root, (layout,))
        if not lroot:
            continue
        # Candidate part folders: (identity name, dir holding BaseColor, basecolor path, variant score).
        cands = []
        for dp, _, files in os.walk(lroot):
            low = dp.lower()
            if "lens" in low or "reticle" in low or "unity" in low:
                continue
            ident = os.path.basename(dp)
            vscore = 0
            if ident.lower() in VARIANT_DIRS:
                vscore = 0 if ident.lower() == "black" else 1
                ident = os.path.basename(os.path.dirname(dp))
            for f in files:
                fl = f.lower()
                k = fl.find("_basecolor")
                if k < 0 or not fl.endswith(".png"):
                    continue
                rest = fl[k + len("_basecolor"):-4]
                score = vscore * 10 + (0 if rest == "" else (1 if rest in ("_black", "_gray", "_grey") else 2))
                cands.append((ident, dp, os.path.join(dp, f), score, f[:k]))
        if not cands:
            continue

        def match(c):
            ident = c[0].lower()
            if ident == folder.lower() or c[4].lower() == stem.lower():
                return 2.0
            return max(difflib.SequenceMatcher(None, ident, folder.lower()).ratio(), difflib.SequenceMatcher(None, c[4].lower(), stem.lower()).ratio())

        best = max(cands, key=lambda c: (match(c), -c[3]))
        if match(best) < 0.6:
            continue
        _, dp, basecolor, _, prefix = best
        # Normal / ORM / masks live next to the BaseColor, or one folder up (variant sub-folders).
        dirs = [dp, os.path.dirname(dp)]

        def find(endings):
            for d in dirs:
                r = _first(d, endings)
                if r:
                    return r
            return None
        if layout != "pbr":
            return {"BaseColor": (basecolor, "color"), "Normal": (find(("_Normal.png",)), "normal"),
                    "ORM": (find(("_OcclusionRoughnessMetallic.png",)), "mask")}, "orm"
        return {"BaseColor": (basecolor, "color"), "Normal": (find(("_Normal_directX.png", "_Normal.png")), "normal"),
                "Metallic": (find(("_Metallic.png",)), "mask"), "Roughness": (find(("_Roughness.png",)), "mask"),
                "AO": (find(("_Mixed_AO.png", "_AO.png")), "mask")}, "pbr"
    return {}, None


def reticle_tex(tex_root, folder, stem):
    if not tex_root:
        return None
    best = None
    for dp, _, files in os.walk(tex_root):
        if "unity" in dp.lower():
            continue
        for f in files:
            fl = f.lower()
            if "reticle" in fl and (fl.endswith("_emissive.png") or fl.endswith("_opacity.png")):
                # Emissive first: a scope's opacity map is white across the glass and blew the view out to a white disc.
                score = (stem.lower().split("_reticle")[0] in fl) * 2 + ("1x" in dp.lower()) + fl.endswith("_emissive.png") * 4
                if best is None or score > best[0]:
                    best = (score, os.path.join(dp, f))
    return best[1] if best else None


_tex = {}


def tex(path, dest, kind):
    if path in _tex:
        return _tex[path]
    t = zs.import_texture(path, dest, kind) if path and os.path.exists(path) else None
    _tex[path] = t
    return t


def material_for(gun, dest, part, maps, layout):
    if not maps:
        return None
    textures = {p: tex(path, dest + "/Textures", kind) for p, (path, kind) in maps.items()}
    name = "MI_%s_%s" % (gun, part)
    if layout == "orm":
        parent = unreal.load_asset(ORM_MASTER)
        if not parent:
            zs.log("M_ZS_PBR_ORM missing - run import_fortifications.py first")
            return None
        path = dest + "/" + name
        if zs.eal.does_asset_exist(path):
            zs.eal.delete_asset(path)
        mi = zs.asset_tools.create_asset(name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        zs.mel.set_material_instance_parent(mi, parent)
        for p, t in textures.items():
            if t:
                zs.mel.set_material_instance_texture_parameter_value(mi, p, t)
        zs.eal.save_loaded_asset(mi)
        return mi
    return zs.make_pbr_instance(name, dest, textures)


def reticle_material(gun, dest, path):
    parent = zs.ensure_reticle_material()
    t = tex(path, dest + "/Textures", "mask") if path else None
    if t:
        # No mips: a 2 mm dot is a few texels; mip filtering averaged it below the opacity cut and it vanished.
        t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        zs.eal.save_loaded_asset(t)
    name = "MI_%s_Reticle" % gun
    p = dest + "/" + name
    if zs.eal.does_asset_exist(p):
        zs.eal.delete_asset(p)
    mi = zs.asset_tools.create_asset(name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    zs.mel.set_material_instance_parent(mi, parent)
    if t:
        zs.mel.set_material_instance_texture_parameter_value(mi, "Opacity", t)
    zs.eal.save_loaded_asset(mi)
    return mi


def safe(s):
    return re.sub(r"[^A-Za-z0-9]+", "_", s).strip("_")


def import_gun(gun, prefs):
    root = os.path.join(SRC, gun)
    fbx_root = next((os.path.join(root, d) for d in os.listdir(root) if d.lower().startswith("separ") and not d.lower().endswith("_new")), None)
    tex_root = find_dir(root, ("textures",))
    if not fbx_root:
        zs.log("%s: no separated FBX" % gun)
        return []
    dest = DEST_ROOT + "/" + gun
    found = []
    for dp, _, files in os.walk(fbx_root):
        for f in files:
            if not f.lower().endswith(".fbx"):
                continue
            folder = os.path.basename(dp)
            stem = f[:-4]
            if any(k in (folder + "/" + stem).lower() for k in SKIP):
                continue
            found.append((role_of(folder, stem), folder, stem, os.path.join(dp, f)))
    # One optic (by preference) and its reticle; iron sights only when there's no optic; one magazine (the standard one).
    optics = [p for p in found if p[0] == "optic"] if prefs is not None else []
    chosen = None
    for k in prefs or ():
        chosen = next((p for p in optics if k in (p[1] + p[2]).lower()), None)
        if chosen:
            break
    if not chosen and optics:
        chosen = optics[0]
    mags = sorted([p for p in found if p[0] == "magazine"], key=lambda p: (not re.search(r"(20|30|33|35)", p[2]), len(p[2])))
    keep = []
    for p in found:
        r = p[0]
        if r == "optic" and (p is not chosen or prefs is None):
            continue
        if r == "reticle" and (not chosen or p[1] != chosen[1] or ("deltapoint" in p[2].lower() and "hamr" in chosen[1].lower())):
            continue
        if r == "ironsight" and chosen:
            continue
        if r == "magazine" and mags and p is not mags[0]:
            continue
        keep.append(p)
    out = []
    used_names = set()
    for role, folder, stem, fbx in keep:
        part = safe(stem)[:40]
        while part in used_names:
            part += "_b"
        used_names.add(part)
        objs = zs.import_files([fbx], dest, zs.static_mesh_fbx_options(combine=True))
        meshes = [o for o in objs if isinstance(zs.eal.load_asset(o), unreal.StaticMesh)]
        if not meshes:
            zs.log("%s: FAILED %s" % (gun, fbx))
            continue
        target = "%s/SM_%s_%s" % (dest, gun, part)
        if meshes[0].split(".")[0] != target:
            if zs.eal.does_asset_exist(target):
                zs.eal.delete_asset(target)
            zs.eal.rename_asset(meshes[0].split(".")[0], target)
        mesh = zs.eal.load_asset(target)
        if role == "reticle":
            mi = reticle_material(gun, dest, reticle_tex(tex_root, folder, stem))
        else:
            maps, layout = tex_maps(tex_root, folder, stem)
            mi = material_for(gun, dest, part, maps, layout)
            if not mi:
                zs.log("%s: no textures for %s/%s" % (gun, folder, stem))
        if mi:
            for i in range(len(mesh.static_materials)):
                mesh.set_material(i, mi)
        zs.eal.save_loaded_asset(mesh)
        b = mesh.get_bounding_box()
        # Weapon space: the parts are modelled along +Y; yaw -90 puts the barrel on +X: (x, y) -> (y, -x).
        mn = (b.min.y, -b.max.x, b.min.z)
        mx = (b.max.y, -b.min.x, b.max.z)
        out.append((part, role, mn, mx))
        zs.log("%s %-10s %-40s min(%.1f %.1f %.1f) max(%.1f %.1f %.1f)" % (gun, role, part, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]))
    return out


def write_inl(all_parts):
    lines = ["// Generated by Tools/Import/import_gun_collection.py - the owner's weapon collection, part by part.",
             "// Bounds are in weapon space (X = barrel, Y = right, Z = up), cm. Re-run the script to regenerate.",
             "// clang-format off"]
    for gun, parts in all_parts.items():
        lines.append("ZS_GUN_BEGIN(%s)" % gun)
        for part, role, mn, mx in parts:
            lines.append("\tZS_GUN_PART(%s, TEXT(\"%s\"), EZSGunPartRole::%s, FVector(%.2ff, %.2ff, %.2ff), FVector(%.2ff, %.2ff, %.2ff))" % (
                gun, part, role.capitalize(), mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]))
        lines.append("ZS_GUN_END(%s)" % gun)
    lines.append("// clang-format on")
    with open(INL, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines) + "\n")
    zs.log("Wrote " + INL)


def main():
    zs.ensure_master_material()
    results = {}
    only = [a for a in sys.argv[1:] if a in GUNS]
    for gun, prefs in GUNS.items():
        if only and gun not in only:
            continue
        if os.path.isdir(os.path.join(SRC, gun)):
            results[gun] = import_gun(gun, prefs)
    missing = [g for g in GUNS if not results.get(g)]
    if only:
        pass
    elif missing:
        zs.log("NOT writing the parts table - no parts for: " + ", ".join(missing))
    else:
        write_inl(results)


# import_gun_devices.py loads this file for its helpers (ZS_GUN_LIB=1) without re-importing every gun.
if not os.environ.get("ZS_GUN_LIB"):
    main()
