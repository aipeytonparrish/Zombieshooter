# SEALs in Afghanistan (Operations COLD LANTERN, NIGHT HERON, PAPER KITE and LONG DUSK)

The game since 29 December 2026: a photorealistic, hardcore extraction shooter. A Navy SEAL team flies into an Afghan
valley, takes the intel from a walled compound and flies out. In the code the mode is **Seal**
(`Source/Zombieshooter/*/Seal`, class `AZSGameMode_Seal` on top of the raid, map `/Game/ZS/Maps/L_Raid`, URL option
`?game=Seal`). Since 30 December nothing from the 1947 war or the zombie game can be reached: no menu, gun, outfit or text of
theirs is left in play, and their files are kept out of the packaged game. The sources are still on disk.

## 1. The run

1. **Front end.** Your operator stands in front of the valley and wears exactly what you picked. Behind the menu are the
   operator's locker, the armoury, the service record and the settings. The deploy page has the map and four choices: the operation,
   the hour (first light, the end of the day, before dawn, or a dust wind), the opposition (hardcore or standard) and your guns.
   Then one page of orders, read while the valley is made ready.
2. **Insertion.** About 37 seconds: the helicopter comes over the last ridge, then you sit in its open door next to a
   team mate, with the valley and the village below and a second helicopter alongside. You can look around. It lands in the dry river bed, two of the
   team jump off beside you, and you follow them out with control. On the way in the crew chief sees three men at the landing place and
   asks you: the door gun clears them (loud), or it holds fire and you deal with them yourself for $1,500 (`TickDoorCall`).
3. **The fields and the village (GRANITE).** Patrols, men on roofs and in houses, and eight villagers at their work (hoeing,
   tea, a stall, bread, talk). Goats, hens, two donkeys and three dogs wander, step out of your way and bolt from shots,
   and vultures circle overhead by day (`ZSSealAnimal`). Hurting a civilian fails the mission. The compound and the houses along the way are open and furnished, 59 rooms in all.
4. **The gate and the compound (COPPER).** A walled yard, towers, a barracks, a store and the main house. Two jobs here
   are yours to take or leave, and both pay: pull down the **radio mast** (fewer men are sent after you) and blow the
   **arms store**. A squad mate kicks the main house's door in for you.
5. **The house hunt.** The Quartermaster is in one of three houses, new each raid: the main house, the guest house or the barracks
   (`zs.Seal.Hideout`). His room is laid out with his table and records wherever he is. The team calls each house as it is
   cleared. Take him down, take the records.
6. **The way out.** Cross the gully to the farm, mark the pad with violet smoke and **hold the farm** while the helicopter
   flies in (`zs.Seal.HeloEta`). They come from every side in three roles: some keep you pinned, some rush, some go
   round. A pickup with a machine gun on its bed drives up over the plain (`ZSSealTruck`). When it is down, get aboard; the last of the team climbs in after you.
7. **NIGHT HERON** (round 7) is the second operation, chosen on the deploy page (`zs.Seal.Operation 1`). The Quartermaster has taken the
   valley's only doctor and keeps him in whichever house he sleeps in. Find them, deal with the one, cut the other loose. The doctor
   walks behind you from then on, gets low when you do or when there is shooting close by, and cannot fight. Strays hurt him less than they
   would you, but if he dies the mission is lost. The helicopter waits until he is beside you. It pays $7,500 instead of $6,000.
8. **Debrief.** What you earned, line by line, the team's numbers, your level and what you unlock next.

How they fight: a man may go round the side of you or of a team mate (one every 9 seconds at most), machine gunners
fire on where you last were, and a few carry rocket launchers. The debrief's log line counts them.
A man whose group is dead breaks off, once, and runs back to the next group (`zs.Seal.FallBack`).

Names: **Kestrel** is the team, **Anchor** is command, **Longbow** is the helicopter. The enemy is an arms ring led by
the Quartermaster. No real group, nationality or faith is named for them.

**Hardcore** is the default. **Standard** gives the enemy slower, wilder and weaker fire. **Before dawn** is played through night
vision goggles [N]: the guards see far less, the squad's lasers show, and a strobe marks the pickup.

## 1b. The two cities (round 8)

Both are played on the same level as the valley with another plan on it (`Tools/City/plan.py city` and `roof`), and both are in
`ZSGameMode_Ops.cpp`. The people and the cars are `ZSStreetLife`.

**PAPER KITE** (the city, a cold overcast day). A man somewhere in the streets will set off a bomb with his telephone. Anchor says what he
wears and what he carries, and now and then how near he is to a mark. Other men with telephones look something like him: one thing right
and one thing wrong. Find him, take him when nobody is behind him, take the telephone, go to the planner's yard (one of four), kill him and
the armed men round him, and leave by car. He starts somewhere else every time. Killing any civilian ends it. If he notices the team he runs,
and sets it off some seconds later. Rounds fly straight here.

**LONG DUSK** (the rooftop, another city, dusk). The player stays on one roof and covers three men clearing a bomb in the road. Two
riflemen come at their own times to places drawn from every window and roof edge that sees both the bomb and the player. Their first
shot always misses and gives them away; a glint in the glass comes before each shot. Rounds drop and drift: the glass shows range and wind,
and STANDARD also shows where to hold. At the third miss they have found the player and shoot back. Two men lost at the bomb, or the
clock running out, loses it.

Numbers that are easy to change (console names): `zs.City.Clock` 420 s, `zs.City.Trigger` 14 s, `zs.City.LookAlikes` 11, `zs.City.People` 420,
`zs.City.Cars` 60; `zs.Roof.Clock` 180 s **for both riflemen together** (`zs.Roof.PerSniper 1` starts it again for the second), `zs.Roof.Misses` 3,
`zs.Roof.Wind` (-1 = drawn anew, 2 to 7 m/s), `zs.Roof.Drop` 1, `zs.Roof.Far` 340 m.

**How hundreds of people are cheap.** They are not actors: one instanced skinned mesh for each of five bodies, one animation track each,
worked out on the graphics card. Walkers who are far off and out of sight turn up again round a corner nearer by (`zs.City.Gather`). A round
that meets one of them puts a real civilian in his place, and the rules do the rest. The street's sounds (murmur, panic, traffic, engines,
horns) are made in code by `Tools/Audio/gen_city.py`.

## 2. The operator, the guns and the rewards

- **152 pieces in 14 places** (75 before round 7) (face, headgear, goggles, headset, eyewear, neck, shirt, carrier, pack, belt, holster, trousers,
  gloves, boots), each with its own colours: twenty-two for cloth, three to seven for the rest. Sixteen ready-made sets. The gloves and
  sleeves you pick are the ones you see in first person. Code: `ZSSealKit`, list: `ZSSealKitItems.inl`.
- **24 guns, 27 attachments and 23 finishes** (`ZSSealGuns`; 12, 12 and 11 before round 7). Attachments are real parts on the gun: sights you look through,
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
- **Motion.** Rounds 1 to 5: Higgsfield filmed 23 clips of single performers (`kling_4_0_flash`, 720p). Meshy `video_to_motion` turned
  them into motion, and `Tools/Seal/retarget.py` put them on the game's skeleton. Round 6 filmed more: walking, aiming on the
  move, running, standing, turning, kneeling, a rifle check, a medic at work, guards warming their hands and stretching, and
  villagers at tea, at the hoe and talking. `retarget.py --loop a,b` cuts a step cycle that repeats without a seam. Films that
  failed (reload, crouched walk, side step, walking backward) were not used; the motion pack's versions stay there.
- **Kit** (round 5). Higgsfield drew the pieces, Meshy modelled them, `cut_body.py` cut the operator into parts that fit
  together and `fit_gear.py` fits each piece to him. Camouflage is drawn by `camo.py`, not by an AI.
- **Fit** (round 6). `hand_joints.py` runs after `rig_char.py`: it finds each finger in the sculpted hand and puts the joints
  where the knuckles are, with weights to match. `fit_gear.py` shapes every hat, helmet, mask and vest to the head or chest it
  sits on; vests come in two sizes (`--jacket 1` makes the `_l` one, worn over the soft shell, the insulated jacket and the
  anorak). `make_belt.py` builds a tight belt round the hips and seats Meshy pouches on it. Heads have versions with the hair
  pressed down for caps, gaiters and masks. Which piece goes with which is in `gear.json` and `ZSSealKit::PartMeshes`.
- **Interface art** (round 5). Emblem, map paper and backdrops came from Higgsfield; `pack_ui.py` prepares them. The kit and gun
  cards are pictures of the real models (`kit_thumbs.py`, `gun_thumbs.py`).
- **Import.** `sh Tools/Seal/import_kit.sh` brings in the kit, the interface and the guns' parts. `sh Tools/Seal/import.sh` rebuilds everything in the project from `SourceArt/ThirdParty/SealAfghan`.

None of the Meshy or Higgsfield files are in the public repository (`/Game/ZS_Imported` and `SourceArt/ThirdParty` are
ignored). From a clone the mode starts, but without its art.

- **Plants** (round 6). Grass tufts, wheat and scrub are our own: Higgsfield drew the blades (`plant_sheet.py`), `plants.py` builds the
  clumps in Blender.
- **Animals** (round 6). Meshy made, rigged and moved the goat, the donkey and the dog. `animals.py` puts each on one body, sets the
  lowest hoof on the ground and measures how fast the feet go, so that they do not slide. The grazing is our own.
  The hen has no rig of Meshy's: `hen.py` gives her bones and makes her pecking, her walk (the head holds still, then catches up) and her run.
  `layout.py` puts everything in its place.
- **Props.** `prep_props.py` takes `shave` (cuts off the slab Meshy stands small things on) and `sink` from `assets.json`.
- **The gun truck** (round 6): `truck_parts.py` takes Meshy's pickup apart (wheels, gun), `truck_route.py` plans its way over the ground.
- **Sounds made in code** (no recordings, no credits): the truck's engine (`gen_truck_engine.py`), goat bells, bleats, hens and a dog
  (`gen_herd.py`).
- **Bodies** (round 6). Fourteen fighters and five villagers. `weld_weights.py` stops cloth from tearing at a seam, `gun_tone.py`
  sets the guns' colour, `hold_boxes.py` finds where a hand can close on each gun and `find_loop.py` finds a clip's best loop.

- **Holds** (round 7). Every gun, yours and theirs, has its own row: how it is carried standing, how running, and where the left hand goes.
  `Docs/SealHolds.md` explains them and `ZSSealHoldTable.inl` holds them. The left hand follows what is fitted under the barrel: it closes on
  a grip, and cups the barrel's underside when there is none.
- **Clothes that fit each other** (round 7). `fit_legs.py` sets every shoe flat and hangs every trouser leg over every low shoe, or tucks
  it into every tall boot; `waist_fit.py` gives all sixteen tops and trousers one waist; `neck_make.py` (after `neck_fix.py`) builds every head a round neck of
  his own skin, where an open collar used to show a plain pipe with a ragged edge. `neck_paint.py` then paints
  each neck from the head above it, so hair thins out and skin runs on without a line. `fit_check.py` measures what still pokes through, for every pair of pieces, standing, running, crouched and aiming.
- **Cloth in the wind** (round 7). Shirt hems, trouser legs and the fighters' robes stir (`Flutter` in `M_ZS_SealKit`, `M_ZS_SealRobe`).

## 4. Credits used

| Account | Start | Rounds 1-2 | Round 3 | Round 4 | Round 5 | Round 6 | Round 7 | Round 8 | Round 9 | This mode in all | Balance now |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Meshy | 13,804 | 4,862 | 352 | 267 | 846 (kit, guns, attachments) | 1,577 (bodies, kit, plants, animals, truck, motion) | 2,670 (77 pieces of kit, 12 guns, 15 attachments) | 429 (cars, stalls, backpack, tiles) | 6,747 (the lake's and the hospital's buildings, vehicles, props and 21 people; the last 371 for the big city) | 17,750 | 11,649 |
| Higgsfield | 2,118.9 | 235 | 0 | 4.5 | 157 (pictures of kit, interface art, three stance films) | 227.25 (filming, plant and performer pictures) | 170 (pictures of the same) | 0 | 0 | 793.75 | 4,560.9 |

Meshy's balance read on 1 January 2027 at 18:39: 456 less than round 9's own count explains, so another project on the same account may have used those (Higgsfield's on 31 December; round 8 has not used it). Round 6 is the fall from 23,909 (Meshy) and 5,149.65 (Higgsfield) at its start. Credits were added to
both accounts between the rounds, not by this work: it bought none and changed no plan. ElevenLabs was first used in round 9.

**ElevenLabs** (the owner approved it on 1 January 2027; the plan gives 131,000 credits a month): 32,927 were used before this work began, 66,369 at 12:15 on 1 January, 79,177 at 14:45 (so round 9 has used 46,250 so far: the team, the radio, the crews, civilians and three sets of enemies, and the sounds of the city, the lake and the hospital). Round 10: 84,798 before it began, 3,621 used in five readings (the nudges, command's last words, the valley's "house is clear" lines, the true descriptions of the man in PAPER KITE), about 88,355 after; then the music of the main menu, 1,350, and the account stood at 89,769 of 131,000 at 02:15 on 2 January.
Of the 33,442 between, all is this round's: 12 designed voices, 606 spoken lines (570 in the game's own words, the rest the same line said by another man)
and 13 world sounds. The voices are designed, none is a copy of a person. The files stay out of the public repository (`SourceArt/ThirdParty/Voice`, `Content/ZS_Voice`).
Round 7's numbers are the sum of its own jobs. The balances fell by 3,051 and 361.5 over the same hours: the rest went on something else
on the same accounts, not on this game's round.

## 5. What is still a stand-in

| Piece | Now | Why |
|---|---|---|
| Your own arms and gloves | The first-person arms pack, recoloured | The Meshy characters' hands are too coarse this close to the eye |
| Gun, helicopter and ambient sounds | Existing packs | Meshy and Higgsfield do not make game sound; until round 9 no other account was approved; since then ElevenLabs makes what was missing |
| Muzzle flash, sparks, blood, smoke | Existing effect packs | Same |
| The magazine in the pistol, the soft smoke | Made of simple shapes in code | Small and seldom seen |
| Men's walking, running, aiming, reloading | Existing motion packs (recorded from real people) | Filmed versions were made and compared side by side; the packs' were better on the move. Films cover deaths, hits, guards, villagers, the medic, the rifle check and the ride |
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
- **Joints and holds.** `ZSRaid+holds+MODE+WHO` photographs every gun in a man's hands from eight sides (0 carry, 1 aim, 2 and 3 the
  same crouched, 4 reload, 5 heads, 6 to 8 legs and feet, 9 to 11 the approval pictures standing, running and aiming, 12 to 15 whole outfits
  standing, running, crouched and aiming: one outfit a line in `Saved/WearRow.txt`; `zs.Holds.Parts=UB_ANGLED` fits a part to every gun); `Tools/Test/stack.py` lays the pictures side by side. `zs.Soldier.Course+1`
  runs a man through starts, stops, side steps and turns and measures how far his feet slide
  (round 6: 35 cm a step to 15 standing, 28 to 12 crouched). `Tools/Test/strip.py` turns pictures of it into a film strip.
- Do not run Blender jobs while the game takes test pictures: starved of the processor it loads too slowly and the test's own timer ends it.
- `ZSRaid+leanclick+-1|1` presses the lean button, `ZSRaid+doorcall+1|2` answers the crew chief (1 fire, 2 hold).
- On ground steeper than about 23 degrees nobody kneels, and the hips of a crouched man settle between his feet.
- `ZSRaid+parade+3` shows the whole wardrobe, `ZSRaid+steep+R` finds a slope to stand him on, `-ZSRaidEmpty -ZSRaidPeople` leaves only
  the villagers and animals.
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
- **A sound asked for by the wrong name is silent, not an error.** Look for `Gun voice: missing` in the log. Round 6 found the AK's reload and
  the suppressed M4 and Mk 18 that way. `ZSRaid+trigger+SECONDS` holds your trigger, and `zs.Gun.Record` saves and measures the burst.
- **What a part costs:** `ZSRaid+hide+N` takes our plants (1), the animals (2) or the men (4) out of the picture, between two
  `ZSRaid+fps`. Frame rates from different days do not compare when other programs are busy; switching a part off and on in one run does.
- `ZSRaid+pinch+R` tries a person's body in every place within R metres and reports any it could not leave.
- `zs.Raid.FacesTest=1|2|3` holds every face talking, wincing or with its eyes shut.
- Close other heavy programs before measuring the frame rate. With Unity, Roblox Studio, Blender and a video encoder
  working at the same time, the same raid fell from 85 frames a second to 55, and once to 30.
- Look at faces at full size, not on a contact sheet. Until 30 December every body wore dark blotches on its skin and
  clothes, because the shading map had been baked with two copies of the body on top of each other.
  `Tools/Seal/rebake_ao.py` made the maps again, `clean_ao.py` takes the cracks off the seams, and `import.sh ao` brings
  them in. A body made with `rig_char.py` needs `clean_ao.py` too.
