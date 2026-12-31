# SEALs in Afghanistan (Operation COLD LANTERN)

The game since 29 December 2026: a photorealistic, hardcore extraction shooter. A Navy SEAL team flies into an Afghan
valley, takes the intel from a walled compound and flies out. In the code the mode is **Seal**
(`Source/Zombieshooter/*/Seal`, class `AZSGameMode_Seal` on top of the raid, map `/Game/ZS/Maps/L_Raid`, URL option
`?game=Seal`). Since 30 December nothing from the 1947 war or the zombie game can be reached: no menu, gun, outfit or text of
theirs is left in play, and their files are kept out of the packaged game. The sources are still on disk.

## 1. The run

1. **Front end.** Your operator stands in front of the valley and wears exactly what you picked. Behind the menu are the
   operator's locker, the armoury, the service record and the settings. The deploy page has the map and three choices:
   the hour (first light, the end of the day, or before dawn), the opposition (hardcore or standard) and your guns.
   Then one page of orders, read while the valley is made ready.
2. **Insertion.** About 37 seconds: the helicopter comes over the last ridge, then you sit in its open door next to a
   team mate, with the valley and the village below. You can look around. It lands in the dry river bed, two of the
   team jump off beside you, and you follow them out with control.
3. **The fields and the village (GRANITE).** Patrols, men on roofs and in houses, and seven civilians. Hurting a
   civilian fails the mission. The compound and the houses along the way are open and furnished, 59 rooms in all.
4. **The gate and the compound (COPPER).** A walled yard, towers, a barracks, a store and the main house. Two jobs here
   are yours to take or leave, and both pay: pull down the **radio mast** (fewer men are sent after you) and blow the
   **arms store**. A squad mate kicks the main house's door in for you.
5. **The study.** The Quartermaster is upstairs in the main house with his guards. Take him down, take the records.
6. **The way out.** Cross the gully to the farm, mark the pad with violet smoke and **hold the farm** while the helicopter
   flies in (`zs.Seal.HeloEta`). They come from every side in three roles: some keep you pinned, some rush, some go
   round. When it is down, get aboard; the last of the team climbs in after you.
7. **Debrief.** What you earned, line by line, the team's numbers, your level and what you unlock next.

How they fight: a man may go round the side of you or of a team mate (one every 9 seconds at most), machine gunners
fire on where you last were, and a few carry rocket launchers. The debrief's log line counts them.
A man whose group is dead breaks off, once, and runs back to the next group (`zs.Seal.FallBack`).

Names: **Kestrel** is the team, **Anchor** is command, **Longbow** is the helicopter. The enemy is an arms ring led by
the Quartermaster. No real group, nationality or faith is named for them.

**Hardcore** is the default. **Standard** gives the enemy slower, wilder and weaker fire. **Before dawn** is played through night
vision goggles [N]: the guards see far less, the squad's lasers show, and a strobe marks the pickup.

## 2. The operator, the guns and the rewards

- **75 pieces in 14 places** (face, headgear, goggles, headset, eyewear, neck, shirt, carrier, pack, belt, holster, trousers,
  gloves, boots), each with its own colours: twelve for cloth, three to seven for the rest. Eight ready-made sets. The gloves and
  sleeves you pick are the ones you see in first person. Code: `ZSSealKit`, list: `ZSSealKitItems.inl`.
- **12 guns, 12 attachments and 12 finishes** (`ZSSealGuns`). Attachments are real parts on the gun: sights you look through,
  suppressors, bipod, grip, laser and light [L].
- **Pay** for the intel, the Quartermaster, each man down, the team home whole and no harm to civilians. Hardcore adds $2,000 and
  a combat load $1,000. Experience raises your level; levels and pay open the rest.
- **Every win also releases one piece** you do not own yet, better for more side jobs and for everybody home.
- The state is its own block in the profile (`FZSSealState`), so nothing from the earlier modes is lost. Tests always run with
  `-ZSNoSave`.

## 3. How the art was made

- **Meshy** made the pictures, models and textures: `text_to_image`, then `image_to_3d`, then `texture_model`.
  Characters were also remeshed and rigged. The 1024 px ground, wall, roof and cloth textures started as Meshy
  pictures and were made to tile (`Tools/Seal/make_tiling.py`).
- **Houses.** Meshy's houses are closed shells and cannot be entered. The buildings you can walk into are cut in Blender
  from a plan (`Tools/Seal/houses.py`) and wear the Meshy textures. Meshy's own houses stand in the distance.
- **Terrain.** Meshy cannot make kilometres of ground. The valley is computed (`make_valley.py`, `valley_mesh.py`) and
  wears the Meshy textures.
- **Trees and leaves** (round 4). Meshy makes a tree as one solid lump. The poplars, fruit trees and bushes are grown in
  Blender (`Tools/Seal/trees.py`): trunk, branches, and leaf cards that stir in the wind near you. The leaves are cut from
  flat pictures made with Higgsfield (`leaf_sheet.py`), because Meshy's picture tool cuts the background away.
- **The ground** wears four surfaces laid by a painted map (`ground_mask.py`): packed lanes with ruts, straw, green by the
  water, plain dust.
- **The helicopter's cabin** (`helo_cabin.py`): lining, floor, straps, pouches, instrument panel and seats, made in Blender
  to fit inside Meshy's hull. The aircrew's suits were dyed green (`flightsuit.py`).
- **Faces** (`faces.py`): every head has a talking, a blinking and a scowling shape, set by hand-measured mouths and eyes.
  The game moves them (`ZSFaces.cpp`). Men behind glasses, goggles or a visor do not blink.
- **Motion.** Higgsfield filmed 23 clips of single performers (`kling_4_0_flash`, 720p). Meshy `video_to_motion` turned
  them into motion, and `Tools/Seal/retarget.py` put them on the game's skeleton.
- **Kit** (round 5). Higgsfield drew the pieces, Meshy modelled them, `cut_body.py` cut the operator into parts that fit
  together and `fit_gear.py` fits each piece to him. Camouflage is drawn by `camo.py`, not by an AI.
- **Interface art** (round 5). Emblem, map paper and backdrops came from Higgsfield; `pack_ui.py` prepares them. The kit and gun
  cards are pictures of the real models (`kit_thumbs.py`, `gun_thumbs.py`).
- **Import.** `sh Tools/Seal/import_kit.sh` brings in the kit, the interface and the guns' parts. `sh Tools/Seal/import.sh` rebuilds everything in the project from `SourceArt/ThirdParty/SealAfghan`.

None of the Meshy or Higgsfield files are in the public repository (`/Game/ZS_Imported` and `SourceArt/ThirdParty` are
ignored). From a clone the mode starts, but without its art.

## 4. Credits used

| Account | Start | Rounds 1-2 | Round 3 | Round 4 | Round 5 | This mode in all | Balance now |
|---|---|---|---|---|---|---|---|
| Meshy | 13,804 | 4,862 | 352 | 267 | 846 (kit, guns, attachments) | 6,327 | 4,314 |
| Higgsfield | 2,118.9 | 235 | 0 | 4.5 | 157 (pictures of kit, interface art, three stance films) | 396.5 | 1,338.4 |

Balances read on 30 December, 21:32 UTC. They fell by more than this mode used, because other work runs on the same accounts.
No credits were bought and no plan was changed. ElevenLabs was not used.

## 5. What is still a stand-in

| Piece | Now | Why |
|---|---|---|
| Grass and field crops | Meadow grass from `/Game/FC_CS_Nature` | Meshy makes solid objects, not thin blades by the thousand |
| Your own arms and gloves | The first-person arms pack, recoloured | The Meshy characters' hands are too coarse this close to the eye |
| Gun, helicopter and ambient sounds | Existing packs | Meshy and Higgsfield do not make game sound; no other account was approved |
| Muzzle flash, sparks, blood, smoke | Existing effect packs | Same |
| The magazine in the pistol, the soft smoke | Made of simple shapes in code | Small and seldom seen |
| Men's walking, running, aiming, reloading | Existing motion packs | Filmed clips cover deaths, hits, guards, civilians and the ride |
| The men who stand and sit in the background | Existing motion packs | Same. The operator's own stance in the menu is filmed |

In play since round 3: our own pistol with a moving slide, the battle rifle's magnified scope, suppressors, night vision
goggles on the team's helmets, the enemy's rocket launcher, and the filmed door kick, intel, signal, radio and boarding
moves. Still unused: the filmed kneel and wounded clips (the packs' versions join up better with the men's other moves).

## 6. The playable build

`Tools/Package/package.ps1` makes it in `Builds/Kestrel/Windows` (about 6 GB, git-ignored: it holds packs that may not be
passed on). It first makes the list of what goes in (`make_cook_list.py`): what test runs were seen to load
(`-ZSLoadList=name`), the folders the code picks from by name, and nothing of the older games. A new gun, sound or piece of
kit that the code names in full is found by itself; `make_cook_list.py --scan` shows what it does not know.

- **Always play the packaged game before handing it over.** What the editor forgives can stop the packaged game: switching off a part of
  a particle effect while running ended the first package in the middle of the helicopter ride. The code now leaves the
  effect whole and gives its light no radius.
- It is a Development build, so the test commands work in it. It keeps its own save, apart from the editor's.
- Packaging copies the player's `SaveGames` and `Config` to `Builds/KestrelSaved/<date>` first and puts them back after; it will not start
  while the game is open.
- The `shot` pictures leave out Unreal's own on-screen text, so a developer read-out went out in the first build. Look at the real screen once
  before handing a build over. The movement read-out is now off until F3.
- Start it with `Builds/Kestrel/Windows/Kestrel.exe`. The copy handed to the owner began with a copy of their progress and settings
  (`Zombieshooter/Saved` beside it); from then on the two go their own ways.

## 7. Testing

- `Tools/Test/build.ps1` builds, `Tools/Test/seal.ps1` runs one launch with pictures, `Tools/Test/perf.ps1` measures
  the frame rate at 2560x1440 and `Tools/Test/sheet.py` puts the pictures of a run on one sheet.
- `ZSRaid+bot+2` lets a test player do the whole mission (`ZSRaidBotFight.cpp`). It moves at the team's pace, gets behind
  cover, reloads down there, waits for a wound to close and helps men up. It is still no person: it does not listen, plan
  or throw grenades. With `-ZSAutoGod` it cannot be hurt, and a win only proves the mission can be finished.
- `ZSRaid+parade+0|1|2` stands the team, the fighters or the outfits in a row, `ZSRaid+bring` puts the squad behind you.
- Rendering rules: virtual shadow maps off, `r.Lumen.AsyncCompute=0`, no Nanite tessellation, render scale 100%.
- Light: a lantern on a wall is one spot light with one shadow map and a small glow, and only the nearest five burn
  (`zs.Seal.LampsLit`). When each lantern shone every way, the main house ran at 30 frames a second.
  A lantern throws shadows only while you are within 9.5 m of it (`zs.Seal.LampShadows`).
- `r.RDG.ParallelExecute=0`: one run in about ninety ended in a crash inside the engine's own parallel drawing of the
  sun's light. Drawing in order costs nothing we could measure. It has not come back, but once in ninety cannot be
  called fixed.
- Blast effects are loaded and compiled before the raid starts, and the guns load one by one while you read the briefing.
  Both used to stop the picture in the middle of play.
- `au.ForceSyncAudioDecodes=1`: the sound thread unpacks its own sounds. Before that, a busy PC made the gunfire cut out
  (28 times in one run, once for 2 seconds). Switched on and off through one raid it made no measurable difference to
  the frame rate.
- **Sound can be measured, not only played.** `ZSRaid+rec` and `ZSRaid+recstop` save what the speakers get, `Tools/Test/sound.py` gives
  its loudness and tone, and `Tools/Test/mute.ps1` keeps the PC quiet meanwhile (it must finish before the game closes:
  Windows remembers a mute). Numbers do not say whether it sounds good.
- `ZSRaid+pinch+R` tries a person's body in every place within R metres and reports any it could not leave.
- `zs.Raid.FacesTest=1|2|3` holds every face talking, wincing or with its eyes shut.
- Close other heavy programs before measuring the frame rate. With Unity, Roblox Studio, Blender and a video encoder
  working at the same time, the same raid fell from 85 frames a second to 55, and once to 30.
- Look at faces at full size, not on a contact sheet. Until 30 December every body wore dark blotches on its skin and
  clothes, because the shading map had been baked with two copies of the body on top of each other.
  `Tools/Seal/rebake_ao.py` made the maps again, `clean_ao.py` takes the cracks off the seams, and `import.sh ao` brings
  them in. A body made with `rig_char.py` needs `clean_ao.py` too.
