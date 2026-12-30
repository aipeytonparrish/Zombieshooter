# SEALs in Afghanistan (Operation COLD LANTERN)

The game since 29 December 2026: a photorealistic, hardcore extraction shooter. A Navy SEAL team flies into an Afghan
valley, takes the intel from a walled compound and flies out. In the code the mode is **Seal**
(`Source/Zombieshooter/*/Seal`, class `AZSGameMode_Seal` on top of the raid, map `/Game/ZS/Maps/L_Raid`, URL option
`?game=Seal`). The 1947 war still works from its own entry in the front end (`zs.War 1` makes it the default again).

## 1. The run

1. **Front end.** The team stands by the helicopter on the pad: you, Mako, Brick and Doc. You choose your outfit, your
   guns and their looks, and deploy.
2. **Insertion.** About 37 seconds: the helicopter comes over the last ridge, then you sit in its open door next to a
   team mate, with the valley and the village below. You can look around. It lands in the dry river bed, two of the
   team jump off beside you, and you follow them out with control.
3. **The fields and the village (GRANITE).** Patrols, men on roofs and in houses, and seven civilians. Hurting a
   civilian fails the mission.
4. **The gate and the compound (COPPER).** A walled yard, towers, a barracks, a store and the main house.
5. **The study.** The Quartermaster is upstairs in the main house with his guards. Take him down, take the records.
6. **Extraction.** Call the helicopter and cross the gully to the pickup zone. It takes 85 seconds
   (`zs.Seal.HeloEta`), and men keep coming for you until the door gunner covers you out.
7. **Debrief.** What you earned, line by line, the team's numbers, your level and what you unlock next.

Names: **Kestrel** is the team, **Anchor** is command, **Longbow** is the helicopter. The enemy is an arms ring led by
the Quartermaster. No real group, nationality or faith is named for them.

## 2. Rewards

Pay for the intel, the Quartermaster, each man down, the team home whole and no harm to civilians. Experience raises
your level, and levels plus pay open outfits and guns. The state is its own block in the profile (`FZSSealState`), so
nothing from the earlier modes is lost. Tests always run with `-ZSNoSave`.

## 3. How the art was made

- **Meshy** made the pictures, models and textures: `text_to_image`, then `image_to_3d`, then `texture_model`.
  Characters were also remeshed and rigged. The 1024 px ground, wall, roof and cloth textures started as Meshy
  pictures and were made to tile (`Tools/Seal/make_tiling.py`).
- **Houses.** Meshy's houses are closed shells and cannot be entered. The buildings you can walk into are cut in Blender
  from a plan (`Tools/Seal/houses.py`) and wear the Meshy textures. Meshy's own houses stand in the distance.
- **Terrain.** Meshy cannot make kilometres of ground. The valley is computed (`make_valley.py`, `valley_mesh.py`) and
  wears the Meshy textures.
- **Motion.** Higgsfield filmed 23 clips of single performers (`kling_4_0_flash`, 720p). Meshy `video_to_motion` turned
  them into motion, and `Tools/Seal/retarget.py` put them on the game's skeleton.
- **Import.** `sh Tools/Seal/import.sh` rebuilds everything in the project from `SourceArt/ThirdParty/SealAfghan`.

None of the Meshy or Higgsfield files are in the public repository (`/Game/ZS_Imported` and `SourceArt/ThirdParty` are
ignored). From a clone the mode starts, but without its art.

## 4. Credits used

| Account | Start | Read 29 Dec | Used |
|---|---|---|---|
| Meshy | 13,804 | 8,942 | 4,862 |
| Higgsfield | 2,118.9 | 1,883.9 | 235 |

The balances are the record. My own list of jobs comes to about 250 Meshy and 50 Higgsfield credits less, which I
could not trace job by job. No credits were bought and no plan was changed.

## 5. What is still a stand-in

| Piece | Now | Why |
|---|---|---|
| Grass and field crops | Meadow grass from `/Game/FC_CS_Nature` | Meshy makes solid objects, not thin blades by the thousand |
| Your own arms and gloves | The first-person arms pack, recoloured | The Meshy characters' hands are too coarse this close to the eye |
| Pistol | The P9 already in the game | The Meshy pistol is imported but has no moving slide |
| Gun, helicopter and ambient sounds | Existing packs | Meshy and Higgsfield do not make game sound; no other account was approved |
| Muzzle flash, sparks, blood, smoke | Existing effect packs | Same |
| Men's walking, running, aiming, reloading | Existing motion packs | Filmed clips cover deaths, hits, guards, civilians and the ride |
| Front end poses | Existing menu poses | Same |

Imported but not used in play yet: the rocket launcher, the magnified scope, the separate suppressor, the night vision
goggles, and the filmed kneel, signal, radio, door kick, intel, wounded and boarding clips.

## 6. Testing

- `Tools/Test/build.ps1` builds, `Tools/Test/seal.ps1` runs one launch with pictures, `Tools/Test/perf.ps1` measures
  the frame rate at 2560x1440 and `Tools/Test/sheet.py` puts the pictures of a run on one sheet.
- `ZSRaid+bot+2` lets a simple test player do the whole mission. It takes no cover, so it says little about how hard
  the raid is for a person. With `-ZSAutoGod` it cannot be hurt, and a win only proves the mission can be finished.
- Rendering rules: virtual shadow maps off, `r.Lumen.AsyncCompute=0`, no Nanite tessellation, render scale 100%.
- Light: a lantern on a wall is one spot light with one shadow map and a small glow, and only the nearest five burn
  (`zs.Seal.LampsLit`). When each lantern shone every way, the main house ran at 30 frames a second.
