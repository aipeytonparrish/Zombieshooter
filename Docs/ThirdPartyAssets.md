# Third-Party Assets — Zombieshooter

Purchased packs supplied by the owner (2026-11-26). They are **not in git** (store licenses + size): every folder
below is listed in `.gitignore`. The original archives on the owner's Desktop are the backup:
`Desktop\Zombie Assets`, `Desktop\Military Assets`, `Desktop\City Assets`.

Our own code, maps, Blueprints and data **may reference** these assets. A fresh clone therefore needs the packs
restored (see the bottom of this file) before maps that use them will look right.

---

## 1. Unreal packs copied into `Content/` (original folder names kept, so internal references stay valid)

| Content folder | Pack | Made in | What's inside | Skeleton | Used for |
|---|---|---|---|---|---|
| `MS_NewYorkCityKitbash_Assets/` | NYC Kitbash (Megascans) | UE 5.3 | 15 modular building bases + ~210 props: street pieces, signs (31), lights (16), trash/cans, AC units, rooftop parts, trees, traffic lights, billboards, stairs, cranes, water tanks, hydrants, benches, bus stops, mailbox, guardrails. Demo map. | — | New York level: buildings 04/06/07/10/12–15 line the street and form the skyline |
| `RoadPack01/` | Road Pack | UE 5.5 | 14+ road / sidewalk / intersection meshes, electricity box. Demo map `RoadPack01Map`. | — | City streets; Rooftop street level (`rooftop_city.py`: SM_Road14 tiles, street lights, signs, power boxes; asphalt textures in `M_ZS_WorldAsphalt`) |
| `ZombieCity01/` | Zombie City 01 | UE 5.0 | Zombie mesh `SK_ZombieCity01` + separated parts (body, hoodie, pants, shirt, t-shirt) | **UE4 Mannequin** (`SKEL_ZombieCity01`) | Walker / Runner bodies (M4), modular variety |
| `ZombieDoctor/` | Zombie Doctor | UE 5.0 | `SK_ZombieDoctor` + separated parts (body, robe, shirt, tie, pants, belt, shoes, accessories) | **UE4 Mannequin** (`SKEL_ZombieDoctor`) | Zombie variant (M4/M11) |
| `Zombie_Animation_Pack_Vol01/` | Zombie Anim Vol 01 (mocap) | UE 5.3 | ~20 idle / twitch / walk anims + demo mannequin | **UE5 Manny** (own copy) | Zombie locomotion (M4) |
| `Zombie_Anim/` | Zombie Anim Vol 02 (mocap) | UE 5.3 | ~120 anims: walks (all directions), runs, idles, turns, attacks | **UE5 Manny** (own copy) | Zombie locomotion + attacks (M4) |
| `Zombie_deaths_crawls/` | Death & Crawl pack | UE 5.3 | ~110 anims: deaths (incl. gunshot deaths), crawls, crawl attacks | **UE5 Manny** (own copy) | Deaths (M4), Crawler + legless zombies (M11) |
| `Zombie_attack_hit_reaction_anim/` | Ultimate Hit Reaction pack | UE 5.3 | ~115 anims: attacks, directional hit reacts, staggers | **UE5 Manny** (own copy) | Hit reacts / attacks (M4) |
| `AAA_FPS_Gloves/` | AAA FPS Gloves & Arms Vol 1 | UE 5.0 | `SK_Arms_01–05` + glove meshes, materials, `BP_Arms_A–E`, demo map `Maps/Main` | **UE5 Manny** | First-person arms (M3), glove outfits (M9) |
| `AAA_FPS_Gloves_Vol2/` (+ its `__ExternalActors__`/`__ExternalObjects__` folders) | AAA FPS Gloves & Arms Vol 2 | UE 5.0 | `SK_Arms_06–11` + gloves, demo maps | **UE5 Manny** | More arms / glove outfits |
| `SurvivorsMegaPack/` | Survivors Mega Pack | UE 4.26 | 5 survivor characters (`SK_Survivor1–5`, each with its own physics asset), demo maps | **UE4 Mannequin** (one skeleton per survivor) | Over-shoulder camera body / character creator reference (M9), possible NPCs |

## 2. FBX / source-only packs in `SourceArt/ThirdParty/` (import in the editor when the milestone needs them)

| Folder | Contents | Used for |
|---|---|---|
| `RD704_ModularAK/` | RD-704 AK, fully modular: receiver, handguard, stock (Magpul Zhukov), grip (Scorpius), mag (FAB Ultimag 30) + 7.62 rounds, Bravo4 scope (lens + reticle meshes), WAWE suppressor + muzzle brake, BCM vertical grip, PBR textures. No animations. | Assault rifle + attachments (M3 / M8) |
| `MachineGunAnims/` | First-person M249 LMG with arms: draw, idle, fire, fire auto, reload (FBX; its own arm rig, not Manny) | LMG reference / retarget (M3+) |
| `MuzzleFlash/` | Two muzzle-flash mesh packs (FBX) | Muzzle flash cards for the Niagara effect (M3) |
| `Bullets/` | Bullet / cartridge models (FBX) | Shell casings, ammo UI, pickups (M3/M5) |
| `AmmoBoxes/` | 14 FBX ammo boxes (9mm, 5.56, 7.62, .50, 12 ga, .300 Mag, 40 mm grenade; open + closed) + textures + the original UE 4.21 project | Unlimited ammo crates (M5) |
| `Masks/` | Mask / bandana collection (FBX) on a male base mesh | Character creator face slots (M9) |
| `FPSArms_CGTrader/` | Modular FPS arms (Blender + `UE4Export` FBX: arms, 7 glove sets, sleeves/shirts, watches, patches, camo) | Extra arm / glove variety (M9) |
| `ZombieAnims_FBX/` | FBX copies of the four zombie animation packs | Only if re-import is needed |

## 3. Not extracted (still only on the Desktop)

| Archive | Why |
|---|---|
| `mega-pack-male-hair-card.zip` (10.8 GB) | Hair cards for the character creator — extract the `unreal file.rar` entries in M9 |
| `mask-mania-pack…zip` (1.9 GB, Marvelous Designer/OBJ/FBX) | Character creator face slots — M9 |
| `Survivor1–5Textures.rar` (~3.3 GB) | High-res source textures for the Survivors pack; the UE project already has usable textures |
| Blender/Max/Maya/Unity/OBJ versions, UE4 projects | Duplicates of what's above |

---

## 4. Skeleton notes (matters for Milestone 4)

- **Zombie animations** (four packs, ~370 anims) are on the **UE5 Manny** skeleton, but each pack ships its **own
  copy** of that skeleton. They must be made compatible (Skeleton → *Compatible Skeletons*) or retargeted onto one
  skeleton so one Anim Blueprint can use all of them.
- **Zombie meshes** (`ZombieCity01`, `ZombieDoctor`) and the **Survivors** use the **UE4 Mannequin** skeleton
  (same bone names as UE5 minus `spine_04/05`, `neck_02`, different proportions). UE5-Manny animations need an
  **IK Retargeter** (UE5 Manny → UE4 Mannequin) to play on them. Planned approach for M4: one IK Rig per skeleton
  plus a retargeter, saved under `Content/ZS/Characters/Zombies/Retarget/` (our own, versioned assets).
- **FPS arms** (`SK_Arms_01–11`) are on the full UE5 Manny skeleton, so any Manny first-person animation drives
  them. **The packs contain no first-person weapon animations** — see the gaps list in `AssetRequests.md`.

## 4b. Generated assets (`Content/ZS_Imported/`, git-ignored)

Some packs are FBX-only, so scripts in `Tools/Import/` convert them into Unreal assets headlessly (no clicking):
`powershell -ExecutionPolicy Bypass -File ToolsImport
un_imports.ps1` (editor closed). Currently: the RD-704 rifle
(`import_rd704.py` - static-mesh parts, PBR materials on `M_ZS_PBR_Master`, glowing Bravo4 reticle). Code references
these paths and falls back to placeholders when they're missing.

## 5. Restoring the packs on a fresh clone / another PC

1. Get the Desktop archives (zips/rars listed above).
2. For each pack in section 1, open its zip, then the inner `Uproject…`/`UE5_…`/non-`_Fbx` archive, and copy the
   folder **inside that project's `Content/`** (e.g. `ZombieCity01/`) into `Zombieshooter/Content/` with the same name.
   For Gloves Vol 2 also copy `Content/__ExternalActors__/AAA_FPS_Gloves_Vol2` and
   `Content/__ExternalObjects__/AAA_FPS_Gloves_Vol2`.
3. For section 2, extract the FBX/texture archives into `SourceArt/ThirdParty/<Folder>/`.
4. Windows' own `tar.exe` (`C:\Windows\System32\tar.exe -xf file.rar -C dest`) opens both .zip and .rar files.
   Note: Git Bash's `tar` is a different program and can't.
5. Or ask Claude: "restore the third-party packs from the Desktop archives".

---

## 6. Fab packs added 2026-11-26 (installed straight into `Content/`, git-ignored)

Restore on another PC by adding them to the project again from Fab / the Epic launcher library.

| Folder | What | Skeleton | Needs plugin | Use |
|---|---|---|---|---|
| `InfimaGames/TacticalFPSAnimations` | AAA first-person assault-rifle set: fire (semi/auto/aimed/empty), tactical + empty reloads (+aimed, quick), equip/holster, ADS in/out, walk/run/sprint/jump, inspect, mag check, melee, grenade throw, heal; modular AR mesh, AR audio, muzzle-flash Niagara | `SKEL_TFA_Mannequin` (UE5 Manny bones) | ControlRig | **Rifle FP animations + sounds + muzzle flash (M3 upgrade)** |
| `ProFPSAnimationBundleV2` | 13 FP sets: rifle v1/v2, **pistol v1/v2** (idle, walk, sprint, fire, ADS, reload + empty reload, draw, holster), revolver, sawed-off, sniper, **knife**, blade, **grenade**, katana, FP zombie arms; pistol / rifle / grenade meshes; hands + gloves | Per-set `SK_Mannequin_Arms_Skeleton` (UE5 Manny bones) | GameplayCameras, NiagaraAnimNotifies | **Pistol, knife, grenade, shotgun FP animations (M3/M8)** |
| `ExcellentProceduralRecoils` | Procedural recoil/ADS/idle system, ~33 presets; skeletal example guns incl. **SMG**, pistol, AK, shotgun, sniper, LMG; muzzle flash | Own Manny copy; per-gun skeletons | GameplayCameras, MetasoundEditor | Recoil reference, SMG mesh |
| `RealWeaponSoundFX` | 1,313 sounds: per-gun single / loop / silenced shots, mag in/out, reload, equip (AR ×7, pistol ×6, SMG ×8, shotgun, MG, sniper, revolver…); bullet impacts incl. flesh | — | — | **Gun sounds + impact sounds** |
| `WeaponVerse1` | 18,350 sounds: ~60 named guns, shots at 5/25/100/200 m in field/room, silenced, bolts, mags, draws, drops, sonic booms | — | — | **Premium gunshots + distance tails** |
| `GunSoundsPackVol1` | 19 gunshots, dry fire, load/unload, pump, hammer, safety; 3 explosions | — | — | Dry fire / foley, explosions |
| `Mocap_Zombie` | 45 zombie anims (10 attacks, walk → sprint, grab/struggle pairs, hit reactions), UE4 + UE5 versions | UE5 Manny copy / UE4 Mannequin | — | **More zombie variety (M4/M11)** |
| `Hitreact_Content` | 118 directional hit reacts + stun + hit-react component | UE5 Manny (`/Game/Characters`) | **Chooser** | Zombie hit reacts (M11) |
| `InteractionAnimation` | Door kick/shoulder, cabinet, drawer, chest, generator, lever, valve + props | UE5 Manny | — | Interactions (M5/M7) |
| `RealisticFireFX` | ~50 fire / spark Niagara systems | — | — | Burning city (M14), Exploder / boss (M11/M12) |
| `CityCore_HongKong` | 5.4 GB city kit: buildings, roads, sidewalks, market, pipes, trash, poles; day/night maps | — | GeometryScripting (editor tools) | Street filler props (M14); signage is Asian, not NYC. **Operation Last Light** (`L_Harbor`) streams its `Scenes/HongKong_Night_FinalPrefab` as the whole map; PostApocalypticPack wrecked cars and barriers are scattered in its streets at run time. Its market props are the harbor's own valuables (hanging lamp, tea cup, lychee box, stacked clothes; `Models/Market` and `Models/Props` are always cooked) |
| `UltimateTraversals` | Vault / climb / ladder / window traversal anims (UE4 + UE5) | UE4 / UE5 Manny | ControlRig | Possible mantle polish later |
| `MC_Idles_Pack`, `MaleLocomotionSet`, `MovementAnimsetPro`, `RifleAnimsetPro`, `RifleMotionMatchingLoco` | Third-person civilian idles / locomotion / rifle motion matching | various | RifleMotionMatchingLoco needs PoseSearch, Chooser, MotionWarping, AnimationWarping, BlendStack | **RifleAnimsetPro is used**: the third-person player body (locomotion, aim offsets, reload, melee, hit reacts, vault). **RifleMotionMatchingLoco is used** since 28 December: the soldiers' legs (373 of its clips, matched by our own C++, none of its plugins needed). The others are unused |
| `ModularSciFi`, `FastParallaxOcclusionMapping` | Sci-fi gun parts; parallax material functions | — | — | Probably unused (maybe boss ray gun); material polish |
| `Characters`, `Input`, `LevelPrototyping`, `ThirdPerson` | UE5 third-person template content pulled in by the packs | UE5 Manny | — | Dependency of Hitreact etc. — leave in place |

Gaps that remain: **no blood Niagara effect** in any pack (Milestone 4 uses the code-driven droplets + the project's own
blood decal), **no UI hit-marker / kill-confirm sound**, and only one SMG mesh (no SMG FP animations).

Note: packs that need plugins we haven't enabled (Chooser, PoseSearch, GameplayCameras, …) will log warnings if their
demo assets are opened in the editor. Nothing in our code references them; plugins get enabled when a pack is put to use.

## Bunker environment (Milestone 7 art pass)
`Content/Bunker/` — from `Desktop/Enviorments Assets/Bunker.rar` (Fab "Bunker" pack, UE 4.25). Restore by extracting
`Bunker/Content/Bunker` from the archive into `Content/`. Used by `L_Bunker` (streams `/Game/Bunker/Maps/Demo`).

## New York level (owner's "post-apocalyptic abandoned city New York" scene)
Source: `post-apocalyptic-abandoned-city-new-york.zip` (Desktop / Downloads): a Blender render scene
(`Post-apocalyptic_NY.blend`, 1,350 objects, 9.3M polys) plus `textures.rar`. Pipeline (all scripted, re-runnable):
1. Extract the zip and the textures rar into `Desktop/Enviorments Assets/_extract/PostApocNY/`.
2. `blender -b --disable-autoexec Post-apocalyptic_NY.blend --python Tools/Import/blender_export_postapoc_ny.py -- <textures> <export dir>`:
   relinks textures, drops the sky dome / grass particles / camera, merges everything into ~70 meshes (per
   collection and 25 m cell) at full detail (no decimation: Nanite renders it), exports glTF.
3. `Tools/Import/import_postapoc_ny.py` imports it (Nanite, complex collision) into `Content/NYC_PostApoc/`
   (git-ignored) and places it in `/Game/NYC_PostApoc/Maps/L_NYC_Art`.
   It also removes the scene's "Buildings out of scene" placeholder shells and gives the materials whose textures
   are missing (windows, cables, tanks) flat colours (`--tune-only` / `--materials-only` re-run just those steps).
4. Safehouse kit: unpack `industrial-survival-horror-modular-kit.zip` and its `..._glTF.zip` into
   `Desktop/Enviorments Assets/_extract/IndustrialKit/`, then `Tools/Import/import_industrial_kit.py <glTF dir>`
   → `Content/IndustrialKit/` (git-ignored, complex collision).
   Then `Tools/Import/kit_instancing_flags.py` (the compound draws the kit as instanced meshes).
5. `Tools/Import/prepare_kitbash_buildings.py`: Nanite + collision on the Megascans NYC kitbash buildings.
6. `Tools/Import/create_nyc_map.py` builds our `L_NYC` (weather, safehouse, kitbash backdrop buildings, gameplay
   actors) which streams the art level.
10 small Textures.com maps referenced by the .blend were not in the archive (a marble floor, a worn wall); those
surfaces import without them.

---

## 6. Packs added 2026-11-28

Archives on the Desktop (`Zombie Assets`, `Military Assets`, `Enviorments Assets`), catalogued without running anything
from them. Extracted copies live in `Desktop\Enviorments Assets\_extract\<Pack>`.

| Pack | Format | Where it went | Used for |
|---|---|---|---|
| UE5 Post-Apocalyptic City (`ue5-post-apocalyptic-city.zip`) | UE 5.0/5.1 project | `Content/PostApocalypticPack/` (git-ignored, copied as-is) | ~280 meshes: ruined buildings 1-10, broken highway + pillars, wrecked cars, concrete barriers, chain-link / barbed wire, gates, watchtower, spikes, billboards, rubble. New York checkpoint / overpass / skyline, Rooftop razor wire and lookout (`nyc_fortify.py`, `create_rooftop_map.py`); Rooftop street level ruins, shop blocks, wrecked cars and rubble (`rooftop_city.py`) |
| Modular Zombie Dismemberment Pack | FBX + UDIM PNG | `SourceArt/ThirdParty/ZombieDismember/` -> `/Game/ZS_Imported/Zombies/Dismember/` (`import_dismember_zombies.py`) | 5 new zombie bodies (UE5 mannequin skeleton), normal / toxic / burned skins, 9 clothing pieces. The ~80 gore pieces (4 damage variants per limb segment + wound caps) are not used yet |
| Sandbags & Fortifications | FBX + TGA | `SourceArt/ThirdParty/Sandbags/` -> `/Game/ZS_Imported/Props/Sandbags/` (`import_fortifications.py`) | Gun nests, lookout posts; the SEAL front end's two low walls |
| Post-Apocalyptic Camaro | FBX + PNG (Unreal ORM set) | `SourceArt/ThirdParty/Camaro/` -> `/Game/ZS_Imported/Props/Camaro/` | Hero wreck outside the start building |
| Blood Decals Pack | UE 5.0 project | `Content/blooddecals/` + `Content/textures/` (its own root folder names, so its references hold; git-ignored) | 20 blood decals on the street and in the compound |
| Post-Apocalyptic Survivor | UE 5.2 project (+ UE 4.22) | `Content/PostApoSurvivor/` (git-ignored; moved there by `import_postapo_survivor.py`) | The modular main character: 14 material-slot parts (hoodie x4, pants x3, waist pack x5 colourways, pack, ropes, axe, shovel, radio, flashlight, respirator) + a maskless face mesh |
| Gun pack (22 GB collection) | FBX parts + Unreal / PBR textures | `SourceArt/ThirdParty/GunCollection/<Gun>/` (extracted from `Desktop\Military Assets\_extract_guns`) -> `/Game/ZS_Imported/Weapons/Collection/` (`import_gun_collection.py`) | 15 guns in the game (`AZSWeapon_Collection`): MP9, MP7A2, Scorpion EVO 3, SIG MPX, Vector, SCAR-L, M4A1 Drum, Mk47, SA-58, SCAR-H, G28 Patrol, SR-25, RSASS, G28, Mk18 .338. Not used: the Barrett M107A1 (one combined mesh) and the RD-704 copy (already in) |
| Post-Apocalyptic Barriers | FBX, textures only inside the .blend | not imported | The city pack covers barriers / wire / fences |
| Abandoned Cars (New Pack, 2026-12-11) | FBX + PNG (BlendKit) | `SourceArt/ThirdParty/AbandonedCars/` -> `/Game/ZS_Imported/Props/Cars/` (`import_abandoned_cars.py`) | 22 of the 48 variants (plain / rusted / police / taxi sedans, hatchbacks, crossovers, minivans, pickups, vans), placed on the New York street as cover (`nyc_newpack.py`, 0.78 scale) |
| Armored Fuel Transport Pickup (New Pack) | FBX (mm) + V-Ray PNG | `SourceArt/ThirdParty/FuelTruck/` -> `/Game/ZS_Imported/Props/FuelTruck/SM_FuelTruck` (`import_fuel_truck.py`) | Big cover piece south of the overpass |
| M1134 armored vehicle (Zombie Assets, CGTrader, 2026-12-15 download) | FBX + PBR JPG (OpenGL normals) | `SourceArt/ThirdParty/M1134/` -> `/Game/ZS_Imported/Props/M1134/SM_M1134` (`import_m1134.py`) | Parked behind the team in the SEAL front end (2026-12-17). The clean version only; the damaged one and the wrecked UH-1H helicopter in the same folder are not imported. Licence not confirmed (the store page could not be read) |
| Basemesh mask / bandana headwear (Military Assets) | FBX, untextured | `SourceArt/ThirdParty/Headwear/` -> `/Game/ZS_Imported/Gear/Headwear/SM_Mask_NNN` (`import_headwear.py`) | Wearable face / head gear (`ZSGearCatalog`), tinted cloth |
| Scavenger armor 4K, tactical vanguard, hair cards part 05 (New Pack) | unrigged garment in T-pose (Marvelous), unrigged character, Genesis-8 hair cards | extracted only | Would need skinning to the survivors' skeleton before they can be worn |
| New Pack duplicates | NY blend scene, UE5 post-apoc city, blood decals, V2 bunker, the 22 GB gun pack, muzzle flash, sandbags, `M_blood_1.uasset` | already in the game | |
| Animated blood splashes, blood-splash-explodes | Alembic / Blender sims | not imported | No game-ready (Niagara / flipbook) form |
| 20 Bloody Gore textures | 4K tiling textures | not imported yet | Gore materials later |
| Hooded nomad / mercenary / tactical vanguard, service bot, sci-fi pack 11 | unrigged or off-theme | not used | |
| AM265 ruined buildings | C4D / Max / OBJ, **incomplete download** (`AM265_Cover_001.7z` parts .005-.007 missing) | not used | |
| Duplicates | `1944-v2-factory-bunker-ue4.zip` (= `V2Bunker+4.26.zip`), `underground-tunnel-blender-source-files.zip` (= Tunnel zips), the `(1)` copies, the second gore-texture and Camaro copies | | |

## 7. Seven builds (2026-12-12)

| Pack | Format | Where it went | Used for |
|---|---|---|---|
| Cold War Underground Bunker (`Enviorments Assets/_extract/ColdWar/UndergroundBunker_5.0.zip`) | UE 5.0 project | `Content/UndergroundBunker/` (git-ignored, 1.1 GB, copied as-is) | Second survival map, Site 9 (`L_ColdWar` streams `L_ZS_ColdWar_Art`, our edited copy of its showcase level) |

## 8. Generated audio (2026-12-13, ours)

- **Zombie voices** (`Tools/Audio/gen_zombie_voices.py`, standard-library Python synthesis, no recordings): 6 groans,
  4 snarls, 3 screams, 3 death rattles -> `SourceArt/Generated/ZombieVoices` -> `/Game/ZS/Audio/ZombieVoices`.
- **Round stings** (`Tools/Audio/gen_round_stings.py`): a bell toll and a rising drone into a hit ->
  `SourceArt/Generated/RoundStings` -> `/Game/ZS/Audio/Rounds`.
- Reused from installed packs: GunSoundsPackVol1 foley (aim-in rustle), RealisticFireFX (pipe charge, Cinder burn,
  Arc sparks).

## 10. Generated audio (2026-12-14, ours)

- `Tools/Audio/gen_ambience.py` synthesizes the ambience beds (bunker, streets, hub), the hub music bed and the
  low-health heartbeat; `Tools/Audio/gen_ui_sounds.py` the five menu sounds. Pure standard-library Python, no samples
  or recordings. WAVs in `SourceArt/Generated/Ambience` and `SourceArt/Generated/UI`, imported to `/Game/ZS/Audio/...`
  (all tracked).
- The barricade and buy-door planks are the UE5 Post-Apocalyptic City pack's `SM_plank2-7` (already listed above).

## 9. Generated menu art (2026-12-14, ours)

- `Tools/Import/gen_menu_textures.py` paints the front-end art procedurally (no third-party images): a dry-brush stroke,
  a tiling grunge / scratch overlay and a splatter -> `Saved/GeneratedFX` -> `import_menu_textures.py` ->
  `/Game/ZS/Textures/UI` (tracked). The death animations now played on kills are the ZombieCity01 / ZombieDoctor
  packs' own Death1-3 clips (already listed above).

## 11. Expedition (2026-12-14)

- **The city:** the UE5 Post-Apocalyptic City pack's demo map (`/Game/PostApocalypticPack/Maps/demo`, already in the
  project) is streamed, unchanged, into our `/Game/ZS/Maps/L_Expedition`. Nothing of the pack is copied or saved.
- **Valuables** are existing meshes from packs already listed: UndergroundBunker (cans, bottle, ration box, books,
  clock, phone, mug, radios, fuel can, computer, evidence box, devices, weapons crate), InfimaGames Tactical FPS
  Animations (syringe, rifle case), our imported ammo boxes and the Post-Apocalyptic pack's bag. The gold bar is an
  engine cube with our paint material.
- **Sounds** (helicopter loop, pick-ups) are synthesized by `Tools/Audio/gen_expedition_audio.py` (ours, tracked).
- No helicopter model is in the project (none of the installed packs has one); the drop-off is sound, fade and camera.
- **Fires:** the street fires use RealisticFireFX's `NS_CampFire_01` (the pack already supplies the
  pipe charge and Cinder burn effects); the smoke, embers and ash are our own particle sprites. Ammo caches are our `AZSAmmoCrate`.

## 12. Ten builds, part 2 (2026-12-14)

- **Exfil building** (`AZSExfilTower`): IndustrialKit walls, floors and stairs plus a Post-Apocalyptic pack prop,
  placed by code at run start. Nothing new imported.
- **Crates** (`AZSLootCrate`): UndergroundBunker crate and locker meshes, GunSoundsPackVol1 sounds and our own
  materials. Nothing new imported.
- **Main-menu thumbnail** `/Game/ZS/UI/Thumbs/T_Map_DeadCity` is our own screenshot of the expedition map (tracked).
- **CityCore_HongKong** (git-ignored): 89 textures used behind the main menu had their LOD bias set to 0 on this
  machine; the list and the re-apply script are in `Docs/LocalTextureTweaks.txt` and `Docs/Tools/`.

## 13. Fifteen builds (2026-12-15)

- **Camo tiles** (`/Game/ZS_Imported/Camo`, git-ignored): cut from the camo textures already in the owner's weapon
  collection by `Tools/Import/import_camos.py`. Laid on the guns by our own `M_ZS_CamoTex`.
- **Rail devices** (weapon light, laser module, holosun LS321, MP7 40-round magazine): meshes already in the owner's
  weapon collection, placed by code (`Tools/Import/import_gun_devices.py` writes their positions). Laser material
  `M_ZS_Laser` is ours (`Tools/Import/create_laser_material.py`).
- **Stash houses:** UndergroundBunker and IndustrialKit pieces and props already listed. Nothing new imported.
- **Reload sounds** `ZS_Mag_Out`, `ZS_Mag_In`, `ZS_Mag_Drop`, `ZS_Bolt_Rack`: synthesized by our own
  `Tools/Audio/gen_weapon_handling.py` (tracked, standard library only).
- **The blackout, alphas, armour, ammo, contracts and menus:** code only.

## 14. Picture builds (2026-12-15)

- **Item pictures** (`/Game/ZS/UI/Icons`, versioned): screenshots our own icon studio takes of meshes already in the
  project (the guns, attachments, camos, charms, outfits, valuables and the two zombie packs). Nothing new imported.
- **Dead City fill** (`Tools/Import/expedition_city_fill.py`): PostApocalypticPack, RoadPack01 and New York kitbash
  pieces already listed, placed as instances in `L_Expedition`.
- **Street life at runtime:** abandoned cars and checkpoint props from `/Game/ZS_Imported/Props` (already listed),
  PostApocalypticPack clutter and rubble (`Models/Rubble` added to the cook list), New York kitbash litter, and our own
  blood decals (`MI_ZS_BloodSplat`, `MI_ZS_BloodPool`).
- **Distant sounds** (`/Game/ZS/Audio/Distant`): synthesized by our own `Tools/Audio/gen_distant_events.py`
  (standard library only); the WAVs are in `SourceArt/Generated/Distant`.
- **Crows and blown litter:** the engine's basic shapes painted with our `M_ZS_Paint`.
- **Open item:** the harbor map uses the `CityCore_HongKong` pack, which is not on the owner's list of approved
  "no AI" packs; its Fab licence still needs checking with the owner.

## Original art made by our scripts (2026-12-15)
- `Tools/Art/gen_camos.py`: eight seamless 512 px camo patterns (Splinter, Hive, Boneyard, Toxic, Rust, Ember, Carbon,
  Foldsteel), pure Python noise, written to `SourceArt/Generated/Camo` and imported by `Tools/Import/import_gen_camos.py`
  to `/Game/ZS/Textures/Camo`. Ours; no third-party source.
- Weapon charms reuse pack meshes: the Infima AR cartridge and casing material (Lucky Round, Brass Tag), the
  ProFPSAnimationBundleV2 sawed-off shell and sniper round (Buckshot, Fifty; that pack already drives the pistol, knife
  and grenade animations).

## 15. Feel builds (2026-12-16)

- **Nothing new downloaded, bought or imported from outside.**
- **Our own generated audio** (plain Python, standard library; WAVs in `SourceArt/Generated/<Set>`, imported to
  `/Game/ZS/Audio/<Set>`): `Footsteps` (`Tools/Audio/gen_footsteps.py`), `Dread` (`gen_dread.py`), `GunEcho`
  (`gen_gun_echo.py`), `Breathing` (`gen_breathing.py`). Ours; no third-party source.
- **Pack content used at runtime (already listed above):** the `Mocap_Zombie` clips now drive the UE4-skeleton
  zombies' gaits, swings, hit reactions and falls; the Infima melee impact cue is also the thud of a tackle, barge
  or slam. Both packs were already in the project; no pack asset was edited.
- **Open item (unchanged):** the harbor map's `CityCore_HongKong` pack is flagged "no AI" on Fab and still needs the
  owner's decision. These builds added no more pieces from it.

## 16. 1947: the futuristic Second World War (2026-12-19 to 20)

- **Nothing downloaded or bought by Claude.** The owner added these packs to the project and the six Meshy AI zips to
  the desktop.
- **The owner's own models (Meshy AI exports):** the soldiers by tier, guns, drones, optics and two tanks (a Tiger and
  a Sherman). The tanks are cut into a hull and a turret by `Tools/Blender/split_tanks.py` and imported by
  `Tools/Import/import_tanks.py` to `/Game/ZS_Imported/Meshy/Tanks` (git-ignored).
- **KitBash3D World War II** (`/Game/WorldWarTwo`, KB3D_WWT): the old town's buildings, checkpoint, crates, ammunition
  boxes and barrels. These are placed as they are, scaled (`zs.War.HouseScale`) or made into rigid bodies
  (`AZSLooseProp`). The pack is not edited. Two of its textures, the flags and the sniper tower's banners, are
  copied with their German emblems covered (`/Game/ZS_Imported/KB3D`, git-ignored) and put on the flags at runtime.
- **Explosions (All)** (`/Game/AllExplosions`): the medium fireballs for tank shells, the big ones for a tank or flak
  gun going up.
- **PyroVFX** (`/Game/PyroVFX`): the grenade fireballs (`NS_Grenade_Ex_01/02`), the burning bits of big blasts
  (`NS_Debris_FX`) and a burning wreck (`NS_Fire_FX_System_01`).
- **RealisticFireFX** (already listed): the city's fires, and `NS_FireFloor_01/03/05` for the small fires a blast
  leaves.
- **GunFX** (already in the project): dirt, brick and plank impacts at blasts, tank track dust, tank muzzle flash, and
  the plank shards of broken crates.
- **UE5 Post-Apocalyptic City** (already listed): `Models/Rubble` bricks, concrete rocks and broken blocks, shrunk, as
  the lumps blasts throw.
- **Realistic Lasers**, **Dodge Animations**, **Ultra Dynamic Sky**: installed by the owner for this round.
- **Our own:**
  - `/Game/ZS/Materials/M_ZS_Scorch`, the scorch decal (`Tools/Import/create_blast_materials.py`);
  - the four relaxed menu poses, made in Blender from the rifle idle (`Tools/Blender/make_menu_poses.py`) and imported
    to `/Game/ZS_Imported/Animations/Menu`.
- **Licence flags (Fab, `isAiForbidden`):** KitBash3D World War II, Realistic Lasers, Dodge Animations, Ultra Dynamic
  Sky and Explosions (All) are flagged; PyroVFX is not. The owner asked for these packs to be used. No pack asset was
  edited.

## 17. Not on GitHub: the packs of the 1947 rounds (2026-12-21)

The GitHub repository is public, so these packs are listed in `.gitignore` and never pushed. Restore them from Fab or
from the owner's own downloads before opening the project from a clone:

- From the owner's Fab library:
  - Explosions (All) (`/Game/AllExplosions`)
  - Dodge Animations (`/Game/Dodge_Animations`)
  - Easy Atmos, Easy Fog, Easy Rain and Easy Snow (`/Game/EasyAtmos`, `/Game/EasyFog`, `/Game/EasyRain`,
    `/Game/EasySnow`)
  - the nature pack (`/Game/FC_CS_Nature`)
  - GunFX (`/Game/GunFX`)
  - Gun Sounds Collection (`/Game/Gun_Sounds_Collection_SFX`)
  - Menu System (`/Game/MenuSystem`)
  - Modular Gun Bundle (`/Game/ModularGunBundle`)
  - PyroVFX (`/Game/PyroVFX`)
  - Realistic Blood (`/Game/RealisticBlood`)
  - Realistic Lasers (`/Game/Realistic_Lasers`)
  - Ultra Dynamic Sky (`/Game/UltraDynamicSky`)
  - Ultra Volumetrics (`/Game/UltraVolumetrics`)
  - KitBash3D World War II (`/Game/worldwartwo`)
- Also ignored are files that arrived with those packs on 2026-12-19 and are not ours: `/Content/Localization`,
  `/Content/Splash` and `/Content/Main.umap`. The project's default maps are set in `Config/DefaultEngine.ini` and are
  not affected.
- `/Game/ZS_Imported` stays ignored as before. It holds the owner's Meshy models and copies made from licensed packs.
- What is pushed: the C++ source, configs, docs, Tools scripts (Blender and import), and our own `/Game/ZS` assets
  (materials and the weapon icons rendered in the Icon Studio).

## SEALs in Afghanistan (29-30 December 2026)

- **Made on the owner's own Meshy and Higgsfield accounts** for this mode: people, guns, helicopter, props, distant
  houses, textures, 23 filmed motion clips, 75 pieces of kit, gun parts, the menu's pictures and
  emblem, and the filmed stance of the menu. Sources are in `SourceArt/ThirdParty/SealAfghan`, imports in
  `/Game/ZS_Imported/Seal`, `/Game/ZS_Imported/Meshy` and `/Game/ZS_Imported/Animations/Seal`. All of these folders are
  git-ignored until the owner says they may be public.
- **In the repository:** our own code, tools, materials (`/Game/ZS/Materials/M_ZS_Seal*`), the computed terrain and layout
  (`Content/ZS/Seal`) and `dust.uasset`, which our own `Tools/Seal/make_dust.py` draws.
- Stand-ins from existing packs are listed in `Docs/SealAfghanistan.md`, section 5.
- Also from a pack already in the project: the night insects (Ultra Dynamic Sky's forest example).
- The packaged game (`Builds/`, git-ignored) contains packs under their own licences. It is for the owner to play, not to
  put online, until each pack's terms have been checked.
