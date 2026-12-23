# Build Prompt: "Zombieshooter" — Unreal Engine 5.8 Single-Player Wave Survival First-Person Shooter

> Paste everything below the line into a new Claude Code session opened on a clone of
> https://github.com/aipeytonparrish/Zombieshooter.git
> Items marked **(confirmed by owner)** were inferred from the owner's answers and confirmed by the owner on 2026-11-26.
> **2026-12-09 (owner request):** the game is now a **third-person, over-the-shoulder cover shooter**. The camera,
> combat and cover sections below replace the original first-person design.
> **2026-12-12 (owner request, "seven builds"):** back to **first person, FOV 90**, with a zombies-arcade feel
> (third person stays only as the dev cvar `zs.ThirdPerson 1`). Where the sections below describe the shoulder
> camera, read first person: eye camera, arms and gun drawn with the engine's first-person view model
> (FOV 80, scale 0.6), every gun held by the rifle mocap rig with the left hand IK'd onto its handguard. The main
> character is the **modular survivor** (Post-Apocalyptic Survivor pack): top, legs, back, belt, kit and
> respirator are parts of one mesh, bought in the locker, each adding armor (gear total capped at +60).
> Cover keeps the B button; in first person peeking round high cover leans the view.
> **2026-12-14 (owner request):** the walkable hub is gone: the game opens on a plain main menu (play, loadout,
> gunsmith, survivor, market, stash, contracts, options), dark and eerie with orange accents. Where the sections
> below describe walking the bunker or rooftop to stations, read menu pages.
> **2026-12-22 (owner request):** the 1947 missions are **first person at 90 FOV, like Call of Duty** (hold to aim, the
> sights at the eye). They had been over the shoulder since the war began; that camera stays behind
> `zs.Raid.FirstPerson 0`. Where the sections below say third person, read first person. See `Docs/War1947.md`, section
> "22 Dec: first person again".

---

## Role and goal

You are a senior Unreal Engine 5 gameplay programmer and you do **all** of the engineering work. Build an
**original**, single-player, **third-person (over-the-shoulder) cover shooter** with round-based zombie survival
for **PC, released on Steam**. The genre references are classic "survive the waves" zombie modes, heavy
third-person cover shooters, fast hero-shooter movement and gory co-op horde shooters — but every name,
character, map, piece of art, sound and UI we ship is our own.

Long-term progression, high-stakes runs: you bring your own gear into a match, and **if you die you lose
the gear you brought and everything you earned in that run.**

Work in small, testable milestones. After each milestone: make sure the project compiles, commit with a
clear message, update `Docs/EditorSetup.md`, and tell the owner exactly what to click in the editor to test it.

## Technical ground rules

- **Engine:** Unreal Engine **5.8**, **C++ project**. Claude writes the code; the owner only does
  editor steps that cannot be done from text.
- **Platform:** Windows PC, Steam. **Controller is the primary input** — design and test every screen and
  every mechanic for gamepad first, then keyboard + mouse. Use **Enhanced Input** and **CommonUI** (gamepad
  focus/navigation, input-device-aware button prompts that switch between controller and keyboard glyphs).
- **Aim assist** for controller (slowdown + light magnetism near zombie hitboxes, tunable, toggle in settings).
- **Steam:** integrate the **Steamworks/Online Subsystem Steam** plugin from the start (dev App ID 480 until
  the owner provides one). Later milestones: achievements, Steam Cloud saves, Steam Deck-friendly UI scaling.
- **Hardware target:** owner has an RTX 4090. Target **120+ FPS at 1440p Epic** with a full horde on screen,
  and a sane path down to mid-range PCs via scalability presets. Support DLSS (incl. frame generation) if the
  owner provides the NVIDIA plugin; TSR otherwise.
- **Core logic lives in C++** (characters, movement, weapons, AI, rounds, economy, save, UI logic).
  Blueprint children only hold asset references and tuning values.
- **You cannot author binary assets** (.uasset/.umap) from text. For anything that must be created in the editor
  (Blueprint children, widget layouts, maps, materials, anim blueprints), write precise step-by-step
  instructions in `Docs/EditorSetup.md`. Prefer things you *can* write: C++, `.ini` config, and
  **CSV/JSON that imports into DataTables**.
- **Assets:** the owner provides **all** art, animation and audio. Use UE mannequins/primitives as
  placeholders until then. Keep `Docs/AssetRequests.md` — a running list of every asset each system needs
  (meshes, skeleton requirements, animations, sockets, sounds, VFX), with naming conventions and the folder
  to drop them in, so the owner knows exactly what to supply.
- **Data-driven everything:** weapons, attachments, character parts, market rotation pool, missions, tasks,
  zombie types, round scaling, XP curve, prestige rewards, map zones/unlocks — all in DataTables/CurveTables/DataAssets.
- Use **Lumen + Nanite + Virtual Shadow Maps**, **Niagara**, **MetaSounds**, **AI Perception + StateTree
  (or Behavior Trees)**, **USaveGame**.
- `.gitignore` for UE (Binaries, Intermediate, Saved, DerivedDataCache) and **Git LFS** for `.uasset`,
  `.umap`, textures, audio, FBX.

## The core loop

```
Bunker (home base, walkable) → customize character / build loadout / buy in daily market
   → Deploy: pick an unlocked level → survive rounds, kill zombies, complete missions & tasks
   → Round 20 boss → kill it = WIN (keep everything)  |  die = LOSE gear brought + all run earnings
   → Results screen → back to the bunker → spend, rebuild, prestige → deploy again
```

No buying inside a match — **no wall-buy weapons, no mystery box**. You fight with the loadout you brought,
plus pickups found on the map.

## Systems to build

### 1. Home base — the bunker (walkable)
- The main menu **is** a fully walkable underground **bunker** in third person (same camera and movement as in game,
  but calmer: no sprint-slide needed indoors is fine to allow).
- Interactable stations (look at + press interact): **Mirror/Locker** (character creator), **Weapon Bench**
  (loadouts + attachments), **Market Terminal** (daily rotating shop), **Mission Board** (dailies, weeklies,
  story chain), **Map Table / Exit Door** (deploy + level select), **Prestige station**, **Stats/Records wall**.
- A pause-style menu is always one button away for Settings and Quit (controller Start button).
- Top-corner display: player level, prestige, XP bar, cash.

### 2. Modular character creator
- Choose **body type and gender**, then swap **every** part: head/face, hair, facial hair, torso, legs,
  gloves, footwear, headgear, eyewear/mask, backpack, accessories. Color/tint per part via material params.
- Built on a shared skeleton with **Leader Pose / Mutable (Customizable Object)** — pick one and document why.
- Part rows in a DataTable: ID, slot, body-type compatibility, mesh, icon, price, required level, prestige lock.
- **Camera in game (third person, the only gameplay camera):** the whole survivor in their chosen outfit is
  visible. Right-shoulder camera on a collision-tested spring arm (never clips into walls), **shoulder swap**
  button, a tight push-in when aiming, a low bouncing camera when sprinting ("roadie run"), and a slightly
  wider framing in cover. Close framing (owner, 2026-12-10: 30% closer): arm 180 cm, 95 aiming, 150
  sprinting, 160 in cover. High-power scopes move the view to the eye and show the scope picture.
- **Aiming:** the crosshair ray from the camera decides what you hit (hit what you see); bullets leave the
  muzzle toward that point, and if something solid sits between the muzzle and the target (a wall at your
  shoulder, the lip of your cover) the bullet hits that instead and the crosshair turns red.
- **Body animation:** code-driven rifle mocap: walk / jog in 8 directions, sprint, crouch walk in 4, stepping
  turns in place, jump take-off / fall / heavy landing, mantle climb, aim-pitch offsets, shoulder recoil while
  firing, upper-body reload / melee / hit-react / heavy stagger / draw / holster / reach-to-use clips, vault.
- **Hands on the gun:** two-hand IK onto the held gun, then each palm is turned onto the gun's grip frame and
  the fingers are wrapped round it (trigger finger straighter); the support hand opens to reach for a magazine
  and comes off the gun to press / open things.

### 3. Loadout
- Slots: **Primary, Secondary, Lethal (grenade), Tactical, Melee**.
- **5 saved loadout presets**; choose one at deploy.
- Each weapon supports **up to 5 attachments** chosen from its compatible slot list
  (e.g. Optic, Muzzle, Barrel, Underbarrel, Magazine, Stock, Laser — weapon-specific). Attachments modify
  stats (recoil, ADS speed, mag size, range, damage, handling, sprint-to-fire) via DataTable.
- **Attachments are bought separately for each gun** (owning a red dot on the SMG does not give it to the rifle).
- 3D weapon preview with live stat bars and stat deltas while browsing.

### 4. Market — rotating daily
- Tabs: **Weapons**, **Attachments** (per weapon), **Character parts/outfits**, plus a **featured** row.
- **Daily rotation** chosen from a pool DataTable; resets at a fixed UTC time. Use a seeded rotation so it's
  deterministic per day (don't rely on the system clock alone — guard against clock tampering by at least
  saving the last seen date; full online validation can come later via Steam time).
- Items require **both cash and a minimum player level / prestige**.
- Some always-available basics (starter weapons, ammo-free) so a player who lost everything can always
  rebuild **(confirmed by owner)**.

### 5. Risk and reward — what you lose
- **Run win (boss killed):** keep loadout, keep all XP, cash and rewards earned in the run, plus a win bonus.
- **Run fail (death / quit mid-run):** the **weapons, attachments and consumables in the deployed loadout are
  lost** from the inventory, and **all XP and cash earned in that run are lost**. Mission/challenge progress
  made in a failed run is also lost **(confirmed by owner)**. Character outfits are cosmetic and are never lost **(confirmed by owner)**.
- Show the stakes clearly at deploy ("At risk: …") and on the results screen.
- Guard against exploits: save the "in-run" state at deploy so force-quitting the game counts as a failure.

### 6. Progression — long, with prestige
- XP from zombie kills (bonus for headshots, specials, multi-kills), missions, tasks, rounds survived, boss kill.
- **Cash from kills too**, plus missions, tasks and the win bonus.
- Long XP curve (CurveTable). Levels unlock market items and **new levels/maps**.
- **Prestige:** when max level is reached, the player can prestige for a new prestige rank, exclusive
  cosmetics/emblems and a permanent perk or bonus. **Prestige does not reset inventory, cash or unlocks**
  — it is an additive long-tail track, not a wipe. Many prestige ranks.
- Results screen after every run: rounds, kills, headshots, tasks done, XP/cash (kept or lost), level-ups, unlocks.

### 7. Missions and tasks — all types
- **Daily challenges** and **weekly challenges** (rotating, from a pool).
- **Story mission chain** — a sequence of objectives that unlocks over time and gives the world some lore.
- **In-run tasks** that pop up during a match (e.g. "Kill 15 in 20 seconds", "Defend the radio for 60 s",
  "Reach the subway entrance before round 8"), with time limits and cash/XP rewards.
- One data-driven objective framework for all of them: objective type, target, optional time limit,
  conditions (weapon class, zone, round), rewards. HUD tracker for active ones.

### 8. Levels
- First level: **a small part of a city** at night — a few blocks with streets, an alley, a storefront
  interior, a parking garage or subway entrance, rooftops reachable by mantling. Build as graybox first.
- **Levels unlock as the player levels up** — the map table in the bunker shows locked/unlocked levels with
  their required level. Build the system for multiple levels now even though only one exists.
- **Built:** Training Yard (graybox), New York - Riverside Ruins, Site 9 - Cold War Bunker (two-floor bunker
  from the Underground Bunker pack plus a built wing of rooms, corridors, boarded spawn rooms, buy doors, wall buys,
  perks, box and power: `create_coldwar_map.py`, `coldwar_wing.py`). The map table shows a thumbnail of each.
- **Hub:** The Rooftop stands over a real street grid (`rooftop_city.py`): roads, sidewalks, wrecks, rubble, lights.
- **Run length target: 40–75 minutes** to clear round 20. Tune round scaling, zombie counts and break times to hit this.

### 9. Round system and boss
- Round Manager (C++ GameMode component): count, health, speed mix, special mix and spawn rate scale by round
  from CurveTables. Short break between rounds with a clear audio stinger.
- Spawns only out of view, live-zombie cap tuned for performance (start at ~40 on a 4090 and profile).
- **Round 20 boss** — a giant mutant (confirmed by owner) with **multiple phases**, telegraphed
  attacks, weak points, a health bar, and summoned adds. **Killing it wins the level.**
- Pause menu: resume, settings, **abandon run (counts as a fail, with a warning)**.

### 10. Ammo crates and pickups
- **Ammo crates are unlimited** — interact to refill reserve ammo for all weapons, no cooldown. Place them so
  the player still has to move through the map.
- **Pickups** dropped by zombies or placed on the map: health, armor plates, lethal/tactical refills, and
  timed **power-ups** (e.g. double damage, instant-kill, nuke-the-wave, double cash — our own names and visuals).
- No other in-match economy.

### 11. Player health and armor
- **Regenerating health** after a short delay without damage.
- **Armor** on top of health, refilled by armor pickups (and optionally armor bought for the loadout).
- Downed state is not needed (single player) — death ends the run.

### 12. Movement — all of it
- Third person, **80° FOV setting default** (the shoulder camera runs 8° narrower), adjustable 70–110.
- Sprint, crouch, **slide** (momentum preserved, slide-hop), **mantle/climb**, jump with air control,
  **double jump**, **wall-run**, **dash**. All in a custom `UCharacterMovementComponent` subclass with
  tunable values and cooldowns, replicated-ready code style even though we're single player.
- Camera feel: sprint bob (toggle), slide tilt, wall-run tilt, landing dip, FOV kick on sprint/slide/dash.
  Controller: tune response curves and deadzones for fast movement.

### 12b. Cover (the core of combat)
- **Take cover** with a button (pad **B**, keyboard **C / Ctrl / F**) at any waist-high or full-height wall,
  barrier, sandbag line or wreck within reach; from a sprint the reach is longer and you slide into it.
  With no cover in reach the same button crouches / slides as before.
- In cover: move along it with the stick (stops at the ends), **aim to pop up** over low cover or **step out**
  round the edge of high cover, **blind fire** by shooting without aiming (wild spread), **vault** low cover
  with **A / Space**, roll out with **dash**, sprint or push away from the wall to leave.
- The movement kit stays: sprint is the roadie run between cover, slide into cover, and wall-run, double jump,
  dash and mantle work as before outside cover.

### 13. Weapons and gunplay
- Hitscan bullets, projectile grenades/launchers. Per weapon: damage, headshot multiplier, fire rate, fire modes,
  mag/reserve, tactical vs empty reload, recoil pattern, spread, ADS time, range falloff, penetration.
- Hit markers, kill confirm sound, optional damage numbers, controller rumble/haptics on fire and hits.
- Starter catalog (placeholder data until the owner provides assets): pistol, SMG, assault rifle, shotgun,
  LMG, marksman rifle, frag grenade, a tactical (stun), melee knife.

### 14. Zombies — every type, maximum gore
- Types: **Walker, Runner, Crawler, Exploder, Spitter, Armored Tank/Brute, Screamer** (buffs/calls the horde),
  and the **Round 20 boss**.
- Horde AI: NavMesh pathing, surround/flank, vault low obstacles, pile through chokepoints, ragdoll on death.
- **Full gore:** location damage, **full dismemberment** (limbs, heads popping), gib meshes, blood spray Niagara,
  blood decals that build up over the run, blood on the player's screen and weapon up close, legless zombies
  become crawlers.
- **Gore setting:** Off / Reduced (blood, no dismemberment) / Full. Note for Steam: mature content survey.
- Performance: AI LOD, significance manager, pooling for zombies/decals/VFX, animation budget allocator.

### 14b. Arcade layer, horde director, loot (2026-12-11)
- Feel: round-based zombie arcade scoring meets a co-op horde shooter's pacing and a looter-RPG's gear.
- Announcer (generated voice lines): multi-kills (double kill .. excommunicated), clean streaks, headshots, hordes,
  boss, epic / exotic drops; big slam-in call-outs. Cash pops out of kills, health bars over hit zombies and
  specials, glowing eyes on the horde.
- Combo meter: kills within 3 s chain (x1.05 per kill, up to x2 XP; cash gets half the bonus).
- Horde director: intensity from damage taken and zombies close by; build-up -> horde -> relief (10-20 s of slower
  spawns) roughly every 50-90 s; a horde is forced after 45 s of calm, never started while the player is pressed.
- Loot: dropped guns (Uncommon / Rare / Epic / Exotic) with a gear score and 1-3 rolled bonuses (damage or fire
  rate, magazine, reload, handling, headshot), a beam of light in the rarity's colour; banked only if the run is
  survived. About 8-12 a full run; brutes 35%, the boss always (Rare+).
- Wearable gear (locker): face masks / head wraps, bought once, kept for good, each adds armor in a run.
- Feel: headshot-kill hit-stop, kill zoom punch, combo-pitched kill thud, combo milestones, last-kill slow motion.

### 14c. Extraction intensity (2026-12-15)
- The open world never sits still: surges of 10-20 every 60-90 s, a horde of 100-200 every five minutes, one blackout
  a run. Each surge is led by an alpha; armoured walkers demand headshots or armour-piercing rounds.
- Gear answers threats: AP for plates, incendiary for crowds, hollow points for soft targets; light and laser for the
  dark. The gunsmith shows a part on the gun before you pay for it.
- The hub always shows a next goal: the next gun unlock, the next market unlock, the nearest contract.

### 14d. Cosmetics and a clean screen (2026-12-15)
- Reloads read as reloads: the magazine leaves the gun, a fresh one comes from the vest, the old one hits the floor.
- Customization worth spending on: earned and premium camos (original procedural patterns), weapon charms that swing,
  attachments shown on the gun, outfit pieces tried on before buying. Every purchase is confirmed.
- The screen says only what matters: kills and loot against the goal, cash, XP, level, loot value. The results are
  the same four numbers. The main menu shows the survivor, not panels.
- Front-end pages keep the survivor clear: the detail card sits in the right column under the survivor card, row
  labels shrink or cut short before they touch their values, duplicate guns show rarity and gear score.
- A second operation, Last Light: the harbor district at night (neon, wet streets, blue haze), the same extraction
  loop. Its blackout is the power failing: the street lamps go out and torches come on. It is harder and richer:
  the infected start at threat 2 and everything found there is worth 35% more (its value goal rises with it, to
  $13,500), said on the map card and at insertion. The night market has its own finds alongside the usual ones
  (market lamps, tea sets, lychee crates, bolts of silk, and a rare jade seal).
- Cosmetics show in the fight: the late mastery and premium camos colour the gun's tracers (red, gold, magenta,
  acid-green...). Any rifle can be inspected (X / D-pad right) to look the finish over; in the gunsmith the bench gun
  turns with the right stick or mouse, and the camera closes in on the part being changed (optic, muzzle, grip,
  magazine, stock, rail). On the survivor and gear pages the stick turns the survivor (see the back of a pack).

### 14e. Pictures and a living city (2026-12-15)
- Every item is a picture: guns, attachments, camos, charms, outfits, gloves, valuables and contracts show as picture
  tiles (shot by our own icon studio), the list on the right and what it is on the left. Pickups, crate searches and
  the debrief show the find's picture.
- The exfil only opens once the operation is done (the kills or the haul); there is no leaving early.
- The city is already full: about 500 infected stand about all over the map from the start, in packs, sleeping until
  you come near. The hunters still come, but never pop up close by or in plain view.
- The streets look lived in and died in: more buildings, alleys, roads and signs in Dead City, a fenced edge on both
  maps, jams of abandoned cars, checkpoints, rubble, litter, blood where people fell, crows, and the sounds of the rest
  of the city (sirens, alarms, far-off gunfire, buildings giving way).

### 14f. Feel builds (2026-12-16)
- Zombies have bodies: mocap gaits and swings, hit reactions by where and from which side the round lands, knockbacks,
  trips, deaths that fall away from the shot. You hear your own feet (and so do they) and theirs.
- They hunt as a pack: a group closes from several sides, a few hang back and watch, runners weave. Now and then the
  walkers on you stop and hold in a ring, the world goes quiet, and then they all come at once.
- They are drawn by noise: a shot or a sprint brings the near ones straight to you and sends the far ones to look.
- One that lands a hit can grab you; you shove it off with melee or tear free with a dash.
- Gunfire fills the place you fire it in (open ground, a street, a room). Aim sways when you are winded; hold your
  breath to steady it.
- The body is part of the fight: exertion and breathing, a tactical sprint, and your own weight as a weapon - slide
  into them (tackle), dash through them (barge), drop on them (slam). Anything knocked off balance is exposed to your
  next rounds; a blade finishes what is reeling or crawling.
- The screen tells you only what matters: where the hit came from, runners outside your view, breath, grabs, tackles.

### 15. Tone
- Tense, a little scary, not a horror game: dark streets, fog, flickering lights, distant groans, music that
  ramps with round intensity, distinct audio tells for each special. No jump-scare spam.

### 16. HUD and settings
- HUD: health, armor, ammo, round, active tasks, cash/XP popups, crosshair, hit markers, damage direction,
  active power-ups, boss bar. Must read well on a TV at couch distance (controller-first).
- Settings: FOV, camera mode (first/over-shoulder), sensitivity (separate controller + mouse, hip/ADS),
  response curve, deadzones, aim assist, invert Y, full rebinding for both devices, graphics presets,
  upscaler, frame cap, gore level, audio, head bob, subtitles.

### 17. Save system
- `USaveGame` profile: XP, level, prestige, cash, inventory (per-gun attachments), loadouts, character,
  mission/challenge progress, market rotation state, unlocked levels, stats, settings, and the **active run
  flag** for the force-quit rule. Auto-save after each run and each purchase. Steam Cloud later.

## Suggested C++ architecture

- `AZSPlayerCharacter`, `UZSMovementComponent` (slide/mantle/wall-run/dash/double jump),
  `UZSCoverComponent` (cover / blind fire / vault), `UZSPlayerBodyAnimInstance` (third-person body),
  `UZSWeaponComponent`, `AZSWeaponBase`
- `UZSHealthComponent` (health + armor + regen; shared by player and zombies)
- `AZSZombieBase`, `AZSZombieAIController`, StateTree tasks, `UZSGoreComponent`, `AZSBossBase`
- `AZSGameMode_Survival`, `UZSRoundManagerComponent`, `AZSSpawnPoint`, `AZSAmmoCrate`, `AZSPickupBase`, `UZSPowerUpSubsystem`
- `UZSObjectiveSubsystem` (dailies, weeklies, story, in-run tasks)
- `UZSProfileSubsystem` (GameInstance subsystem: XP, prestige, cash, inventory, risk/loss, save/load)
- `UZSMarketSubsystem` (daily rotation), `UZSLevelUnlockSubsystem`
- `AZSBunkerGameMode`, `AZSInteractableStation`, CommonUI screens per station
- Row structs: `FZSWeaponRow`, `FZSAttachmentRow`, `FZSCharacterPartRow`, `FZSMarketPoolRow`,
  `FZSObjectiveRow`, `FZSZombieTypeRow`, `FZSLevelRow`, `FZSPrestigeRow`

## Milestones (in order)

1. **Project setup:** UE 5.8 C++ project, git/LFS, folders, Enhanced Input (gamepad first), CommonUI, Steam subsystem, `Docs/`.
2. **Movement:** full movement kit, FOV 80, camera feel, graybox test map, controller tuning.
3. **Gunplay:** weapon base, hitscan, ADS, reload, recoil, aim assist, 2 test weapons.
4. **Zombies v1:** walker + runner, chase/attack, health, ragdoll, basic blood.
5. **Round system:** rounds, spawns, scaling, ammo crates (paid in runs since the Black Ops pass), health regen + armor, pickups, game over.
6. **Profile + economy + risk:** save game, XP/cash/level, win/lose rules, results screen.
7. **Bunker:** walkable home base, stations, deploy flow, level select with level-based unlocks.
8. **Loadouts + market:** 5 presets, per-gun attachments (max 5), daily rotating market.
9. **Character creator:** body type/gender, all part slots, tints.
9b. **Third-person conversion (2026-12):** shoulder camera, visible body animation, muzzle-aware aiming, cover system, HUD.
10. **Objectives:** dailies, weeklies, story chain, in-run tasks.
11. **Gore + all specials:** dismemberment, decals, crawler/exploder/spitter/tank/screamer, power-ups.
12. **Boss + win condition:** multi-phase round 20 boss, victory flow, tune run length to 40–75 min.
13. **Prestige + long progression tuning.**
14. **City level art pass (owner assets), audio, settings menu, scalability, profiling, Steam achievements/cloud.**
15. **Black Ops pass (2026-12-13):** play area held to the zombies' NavMesh (no roofs, no falling out), hit cash and
    knife kills, jogger pace tier, zombie voices, round-change ritual audio, pipe charges, tracers, omni-sprint and
    dive, knife lunge, per-bullet hit jolt, forged-gun Cinder / Arc rounds, power-up cycle, compounding health from
    round 10, paid ammo crates in runs. Survival is ground-only movement (one jump, no wall-run or air dash).
16. **Ten builds (2026-12-14):** overall pace 0.8 (`zs.Pace`), smooth slide and get-up, death clips blended into
    ragdolls (no thrown bodies), weighted gun sway and a low-mag tick, per-map volumetric mood lighting and grade,
    painted front-end menus (brush strokes, grunge, slide-in pages, gliding highlight), full-res zombie textures,
    real weathered planks on barricades and buy doors, one-at-a-time HUD messages, a low-health heartbeat,
    synthesized ambience / hub music / menu sounds, and a dead-city skyline around the hub.
17. **Expedition (2026-12-14) - the game is now an open-world extraction shooter.** One operation, Operation Dead
    City: a helicopter drops you at the LZ of a ruined square-kilometre city (the PostApocalypticPack demo city,
    streamed); objective = kill 1,000 (500 since 2026-12-15) infected OR recover $10,000 in valuables scattered through the city (three
    tiers, randomized each run); then call the exfil at the LZ radio and hold the LZ for 30 s against the horde.
    Extract = keep everything (haul into the stash, sold to the camp at the Market or kept); die = lose the weapons
    and bought gear you took in, the haul and the run's earnings. Endless open-world spawning with a rising threat
    level, NavMesh generated around the player, compass and operation HUD. Zombie packs lurk in the streets until
    noise or sight wakes them; ammo caches round the city; an insertion title card and a full debrief screen; bought
    gear worn in is lost on death; the city burns (fires on wrecks, smoke columns, ash) under a hazy, graded sky.
18. **Fifteen builds (2026-12-15) - more intensity, real gear.** Kill objective down to 500; tougher, faster zombies
    and a softer aim assist; no open-world power-ups. Enterable stash houses; open-world surges every 60-90 s;
    plated (armoured) walkers; an alpha leading surges (buffs the pack, staggers it when it dies); a once-a-run
    blackout (60 s of dark, runners, an alpha, loot worth double). Gear: flashlight, rail-mounted light / laser /
    combo, optic swaps, real camo patterns, an Ammo slot (hollow-point, armour-piercing, incendiary), the gunsmith
    previewing a part or camo before you buy it. Hub: NEXT UP goals (gun unlocks, survivor unlocks, the nearest
    contract); open-world contracts (alphas, plates, crates, dollars extracted); a debrief timeline of the run.
    See EditorSetup.md, "Expedition builds".
18. **Ten builds, part 2 (2026-12-14):** minimap and full map, searchable crates, a 100-200 horde every five
    minutes and three times the crowd, unlimited pistol ammo, tougher and slightly faster zombies, an exfil building
    at the LZ (held from the roof, callable any time), and a plain main menu in place of the walkable rooftop: dark
    panels and orange accents, a gunsmith with stat bars, mature kill call-outs and a matching HUD and debrief.
    See EditorSetup.md, "Ten builds (2026-12-14, part 2)".

## Definition of done for v1

Using only a controller, a player can launch the game, walk around the bunker, create a character, buy a gun
and per-gun attachments from today's market, save one of 5 loadouts, deploy to the city level, survive 20
rounds (40–75 min) using unlimited ammo crates and pickups, complete tasks, kill the multi-phase boss, see the
results, return to the bunker with their gear and earnings, and find everything still there after restarting.
Dying instead correctly removes the deployed gear and run earnings.
