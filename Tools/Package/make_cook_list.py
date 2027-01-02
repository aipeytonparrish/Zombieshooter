"""What goes into the packaged game. Plain Python: reads Saved/LoadLists/*.txt (written by "-ZSLoadList=name" test runs), adds the folders the
game picks from by name, drops what belongs to the older games, and writes Saved/LoadLists/cook.json. Run inside the editor's Python it then
makes /Game/ZS/Data/DA_ZS_SealGame out of that. --scan lists the paths named in the code that are in neither (to read through)."""
import glob, json, os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
CONTENT = os.path.join(ROOT, "Content")
LISTS = os.path.join(ROOT, "Saved", "LoadLists")
# Whole folders: the code builds the names inside them.
FOLDERS = ["ZS_Imported/Seal", "ZS_Imported/City", "ZS/Seal", "ZS/Materials", "UltraDynamicSky/Sound/Environment/Forest_Example/Waves/Birds", "UltraDynamicSky/Sound/Environment/Forest_Example/Waves/Insects", "ZS/Audio/Footsteps", "ZS/Audio/Distant", "ZS/Audio/GunEcho", "ZS/Audio/UI", "ZS/Textures/FX", "ZS/Textures/Raid",
           "AAA_FPS_Gloves/Modules", "AAA_FPS_Gloves_Vol2/Modules", "ZS_Imported/Animations/Seal", "ZS_Imported/Animations/Hands", "ZS_Imported/Animations/Deaths", "ZS_Imported/Animations/Deaths_r6",
           "ZS/Audio/Weapons", "ZS/Audio/Breathing", "ZS/Audio/Expedition", "blooddecals", "RealisticBlood/_Commons/Materials/Decals", "GunFX/NiagaraSystem", "GunSoundsPackVol1/Foley/wav", "GunSoundsPackVol1/Bonus",
           "RealWeaponSoundFX/Bullet_Sound_FX", "Dodge_Animations/UE4/Animations/Roll", "textures"]
# Everything these files name (scan(): the rest are the older games' own).
OURS = re.compile(r"^(ZSSeal\w*|ZSGameMode_(Seal|Ops|Lake|Hosp)|ZSLake\w*|ZSHosp\w*|ZSCity(Ride|Taxi)|ZSStreetLife|ZSVoices|ZSBlast|ZSPlayer\w*|ZSWeapon\w*|ZSGun\w*|ZSRaid(GunFX|Soldier\w*|Terrain|Audio|Truck|Casualty|Civilian\w*|Mission|Squad|GunPickup)|ZSGameMode_Raid|ZSHUD\w*|ZSBlood\w*|ZSDroppedMag|ZSGrenade\w*|ZSCoverComponent|ZSForgedRounds|ZSCharacterCatalog|ZSMotionMatch|ZSGoreSubsystem|ZSRain|ZSFrontEndGameMode)\.")
VOICES = re.compile(r"/Audio/(ARM4|ARM4A1|ARM416|ARSCAR|ARAK47|ARAK74M|DMRMK12|DMRM82|DMRSVD|DMRSKS|DMRQBU|MGM249|MGM240|MGRPK74M|MGM60|MGPKP|SGM1014|SMGPP2000|SMGMP7|ARM16|SRM39|ARG3|ARAK74U|PSP\w+?)_")
# The engine's own that nothing else asks for (the sky's clouds take theirs by name).
ENGINE = ["/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst"]
GUNS = re.compile(r"ZS_Imported/Weapons/Collection/SF")
# Never, whatever a run happened to touch.
NEVER = re.compile(r"/worldwartwo/|/Bionic47/|/Zombie|/ZS_Imported/Zombies|/SurvivorsMegaPack/|/PostApoSurvivor/|SK_ZS_(DE|US|Hero)|/ZS_Imported/Gear/|A_ZS_Hand_(WW|Garand|MP40|Thompson)|/WW_|/RD704/|/ZS/Maps/|/ZombieVoices/|Announcer|/CityCore_HongKong/|/MS_NewYork|/SM_ZS_(US|DE)\d|M_ZS_WarGround|M_ZS_CityGround|/L_[A-Z]|T_Map_|SM_TFA_AR_Default", re.I)


def exists(pkg):
    p = os.path.join(CONTENT, *pkg[len("/Game/"):].split("/"))
    return os.path.exists(p + ".uasset") or os.path.exists(p + ".umap")


def folder(rel):
    for d, _, fs in os.walk(os.path.join(CONTENT, *rel.split("/"))):
        for f in fs:
            if f.endswith(".uasset"):
                yield "/Game/" + os.path.relpath(os.path.join(d, f), CONTENT).replace("\\", "/")[:-7]


def make():
    seen = set()
    for f in glob.glob(os.path.join(LISTS, "*.txt")):
        seen |= {l.strip().lstrip("\ufeff") for l in open(f, encoding="utf-8-sig") if l.strip()}
    want = set(seen)
    for r in FOLDERS: want |= set(folder(r))
    want |= {p for p in folder("ZS_Imported/Weapons/Collection") if GUNS.search(p)}
    rooms = {re.sub(r"/[A-Z]+/Audio/.*", "", p) for p in seen if "/WeaponVerse1/" in p}      # (the distances and actions a run played)
    want |= {p for p in folder("WeaponVerse1/Source") if VOICES.search(p) and re.sub(r"/[A-Z]+/Audio/.*", "", p) in rooms} | set(folder("GunSoundsPackVol1/Gunshot/wav"))
    want |= {k for k, v in scan(want).items() if OURS.match(v)}
    want |= {"/Game/ZS_Imported/Meshy/%s/%s" % (n, f[:-7]) for n in os.listdir(os.path.join(CONTENT, "ZS_Imported", "Meshy")) if n.startswith("SK_ZS_Seal_") for f in os.listdir(os.path.join(CONTENT, "ZS_Imported", "Meshy", n)) if f.endswith(".uasset")}
    dropped = sorted(p for p in want if NEVER.search(p))
    want = sorted(p for p in want if not NEVER.search(p) and exists(p))
    json.dump({"assets": want, "dropped": dropped}, open(os.path.join(LISTS, "cook.json"), "w"), indent=0)
    return want, dropped


def scan(want):
    old = re.compile(r"[\\/](War|Rounds|Zombies|Dev)[\\/]|ZSRaidCompound|ZSRaidExfil|ZSRaidGarrison|ZSStation|ZSGearCatalog|ZSValuable|ZSBunker|ZSSurvivorNPC|ZSLootCrate|ZSExfil|ZSMystery|ZSWallBuy")
    have, out = set(want), {}
    for d, _, fs in os.walk(os.path.join(ROOT, "Source")):
        for f in fs:
            p = os.path.join(d, f)
            if not f.endswith((".cpp", ".h", ".inl")) or old.search(p): continue
            for n, l in enumerate(open(p, encoding="utf-8", errors="replace"), 1):
                for m in re.findall(r'TEXT\("(/Game/[^"%]+)"', l):
                    k = m.split(".")[0]
                    if k not in have and exists(k): out.setdefault(k, "%s:%d" % (f, n))
    return out


if __name__ == "__main__" or "unreal" in sys.modules:
    want, dropped = make()
    print("%d assets, %d dropped" % (len(want), len(dropped)))
    if "--scan" in sys.argv:
        for k, v in sorted(scan(want).items()): print(k, v)
        for k in dropped: print("DROPPED", k)
    try:
        import unreal
    except ImportError:
        unreal = None
    if unreal:
        path = "/Game/ZS/Data/DA_ZS_SealGame"; eal = unreal.EditorAssetLibrary
        da = eal.load_asset(path) if eal.does_asset_exist(path) else None
        if not da:
            fac = unreal.DataAssetFactory(); fac.set_editor_property("data_asset_class", unreal.ZSCookList)
            da = unreal.AssetToolsHelpers.get_asset_tools().create_asset("DA_ZS_SealGame", "/Game/ZS/Data", unreal.ZSCookList, fac)
        da.set_editor_property("assets", [unreal.SoftObjectPath("%s.%s" % (p, p.rsplit("/", 1)[1])) for p in want + ENGINE])
        eal.save_loaded_asset(da, False)
        unreal.log("cook list: %d assets" % len(da.get_editor_property("assets")))
