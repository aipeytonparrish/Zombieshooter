# Editor Setup — Zombieshooter

Step-by-step editor instructions for everything that can't be written as code. Each milestone adds a
section. Do them in order. Engine: **Unreal Engine 5.8** (installed at `C:\Program Files\Epic Games\UE_5.8`).

---

## 0. One-time machine setup (needed before anything compiles)

Unreal C++ needs Microsoft's C++ compiler. Install **one** of these (free):

- **Visual Studio 2022 Community 17.14 or newer**, or **Visual Studio 2026 Community** — https://visualstudio.microsoft.com/
  In the installer, tick these workloads:
  - **Game development with C++** (then on the right, also tick *Unreal Engine installer* and *IDE support for Unreal Engine* if shown)
  - **Desktop development with C++**
  - **.NET desktop development**
  Under *Individual components* make sure these are ticked:
  - *MSVC v143 – VS 2022 C++ x64/x86 build tools (Latest)* (VS 2026: *MSVC v145 …*)
  - *Windows 11 SDK (10.0.22621.0)* or newer
  - *.NET Framework 4.8 targeting pack* (or 4.6.2+)
  - *C++ Clang tools for Windows* (optional, used by some tooling)

Restart the PC after installing. Then tell Claude "VS is installed" and it will compile the project.

Git LFS is already set up for this repo (`git lfs install --local` was run). On another PC, run
`git lfs install` once after cloning.

---

## Milestone 1 — Project setup

### Opening the project
1. In File Explorer go to `C:\Users\Owner\Documents\Unreal Projects\Zombieshooter`.
2. Right-click **Zombieshooter.uproject** → **Generate Visual Studio project files** (optional; only needed if you
   want to browse the code in Visual Studio).
3. Double-click **Zombieshooter.uproject**. If asked *"The following modules are missing or built with a
   different engine version… Would you like to rebuild them now?"* click **Yes** (Claude normally builds it for you first).
4. The editor opens on an empty default map. That's expected — no maps exist yet.

### What's already configured (no action needed)
- Plugins enabled: **Enhanced Input, CommonUI, Online Subsystem + Online Subsystem Steam, StateTree, Modeling Tools**.
- Steam dev App ID **480** (Valve's test app). Steam only initialises when the Steam client is running; otherwise the
  game falls back to offline mode and still works. Change `SteamDevAppId` in `Config/DefaultEngine.ini` once you have a real App ID.
- Input actions and controller/keyboard bindings are **built in C++** (`UZSInputSet`) — there are no input assets to make.
- Lumen, Virtual Shadow Maps, TSR anti-aliasing, DX12 / SM6.
- Default game mode for every level: `ZSGameMode_Sandbox` (spawns the ZS player).

### Check the plugins (optional sanity check)
**Edit → Plugins**, search each of: `Enhanced Input`, `Common UI`, `Online Subsystem Steam`. Each should show as enabled.

### Content folder layout
Create these folders in the Content Browser as you start adding assets (right-click → New Folder).
`Docs/AssetRequests.md` lists what goes where.
```
Content/ZS/
  Maps/            Characters/Player/    Characters/Zombies/    Weapons/
  Bunker/          City/                 UI/                    Audio/
  VFX/             Materials/            Data/ (DataTables/CurveTables)
  Blueprints/      Test/
```

---

## Milestone 2 — Movement test map

### Build the test map (about 2 minutes)
1. **File → New Level… → Basic** → **Create**.
2. In the **Outliner**, select the actor named **Floor** and press **Delete** (the course builds its own floor).
3. In the **Place Actors** panel (or the Content Browser with **Settings → Show C++ Classes** turned on),
   go to **C++ Classes → Zombieshooter → Public → World** and drag **ZSMovementCourse** into the viewport.
4. With it selected, in the **Details** panel set **Location** to `X 0, Y 0, Z 0`.
5. Select the **PlayerStart** in the Outliner and set its Location to `X -800, Y 0, Z 100`, Rotation `Z (Yaw) 0`.
   (It must face +X, toward the course.)
6. **File → Save Current Level As…** → create folder `Content/ZS/Maps/Test/` → name it **`L_MovementTest`** → **Save**.
7. Optional, so the editor opens this map every time: **Edit → Project Settings → Maps & Modes** →
   **Editor Startup Map** = `L_MovementTest` and **Game Default Map** = `L_MovementTest`.

The world settings game mode is left blank on purpose — the project default (`ZSGameMode_Sandbox`) is used.

### Quick test without making a map (full screen)
Close the editor first, then run this in PowerShell. It opens the engine's basic template map, spawns the course
at runtime and starts the game full screen. Press Alt+F4 to quit.
```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "C:\Users\Owner\Documents\Unreal Projects\Zombieshooter\Zombieshooter.uproject" "/Engine/Maps/Templates/Template_Default?Course" -game -fullscreen
```

### Test it
1. Plug in the controller **before** pressing Play.
2. Press **Play** (Alt+P). Click into the viewport once so it has focus.
3. A green debug line at the top-left shows the movement state, speed, jumps left and dash cooldown.
   Toggle it with **D-pad Down** (or **F3**).

| Action | Controller | Keyboard / mouse |
|---|---|---|
| Move / look | Left stick / right stick | WASD / mouse |
| Sprint (tap to toggle, stops when you stop) | L3 | Hold Left Shift |
| Jump, double jump, mantle | A | Space |
| Crouch / **slide** (tap while sprinting) | B | Left Ctrl or C |
| Dash (1 in air, refills on landing / wall-run) | LB | Left Alt or Mouse Thumb 2 |
| Movement debug overlay | D-pad Down | F3 |

Lanes, left to right as you face the course:
1. **Dash gaps** – climb the step, sprint, jump, dash across 7 m; 10 m needs slide-hop + jump + double jump + dash.
2. **Mantle** – boxes 0.6 / 1.0 / 1.5 / 1.9 / 2.3 m (mantle), 3.0 m (too high from the ground — jump then press A
   again near the top), and a 2 m wall with a low gap above (mantles into a crouch).
3. **Slide** – sprint then tap B to slide under the 1.15 m tunnel; then go up the ramp and slide down it to gain speed.
   Tap A during a slide to slide-hop (keeps momentum).
4. **Wall-run** – from the platform, sprint and jump toward the tall wall on your right while holding forward. You run
   along it; press A to wall-jump off.
5. **Wall-jump corridor** – chain wall-runs/jumps between the two walls; mantle onto the 4 m ledge at the end.
6. **Steps** – 2.5 m steps: jump + double jump, or jump and mantle the edge.

### Tuning from the console (press ` or ~ on the keyboard during Play)
| Command | Effect |
|---|---|
| `ZSFov 95` | Field of view (70–110, default 80) |
| `ZSSens 1.2 0.8` | Controller look sensitivity, mouse sensitivity |
| `ZSDeadZone 0.1 0.12 0.96` | Right-stick inner, left-stick inner, outer dead zone |
| `ZSCurve 2` | Controller look response curve (1 = linear … 4 = very precise near centre) |
| `ZSHeadBob 0` / `1` | Head bob off / on |
| `ZSInvertY 1` | Invert look Y (controller + mouse) |
| `ZSToggleSprint 0` | L3 must be held instead of toggled |
| `ZSToggleCrouch 0` | Crouch button must be held |
| `ZSMoveDebug` | Toggle the debug overlay |

These save to `Saved/Config/Windows/GameUserSettings.ini` and are the same values the settings menu (Milestone 14) will edit.

### Tuning movement values
All movement numbers (speeds, slide, wall-run, mantle, dash, double jump) are properties on
**ZSMovementComponent** under the **ZS|Movement** categories. To tune them without code:
1. Content Browser → `Content/ZS/Blueprints/` → right-click → **Blueprint Class** → **All Classes** → search
   `ZSPlayerCharacter` → name it **`BP_ZSPlayerCharacter`**.
2. Open it, select **CharacterMovement (ZSMovementComponent)** in Components, edit values in Details, Compile, Save.
3. To make the game use it: create a Blueprint child of `ZSGameMode_Sandbox` named **`BP_ZSGameMode_Sandbox`**, set its
   **Default Pawn Class** to `BP_ZSPlayerCharacter`, then in **Project Settings → Maps & Modes** set **Default GameMode**
   to `BP_ZSGameMode_Sandbox`.
   Camera-feel values (head bob, tilt, landing dip, FOV kicks) are on the **FirstPersonCamera** component in the same Blueprint.

Tell Claude what feels off (e.g. "slide too short", "wall-run drops too fast") and it will change the defaults in code.

### Known placeholders
- No arms or weapon are visible yet (arms mesh slot exists: `FirstPersonArms`; see `Docs/AssetRequests.md`).
- Weapon sway / inertia: done in Milestone 3.
- `Escape` stops Play-In-Editor; it becomes the pause menu in a packaged build / later milestone. Use **Shift+F1** to free the mouse in PIE.

---

## Milestone 3 — Gunplay

### Before the first Play (one time per PC)
The rifle is built from the owner's RD-704 pack, which has to be converted into Unreal assets once:
1. Close the editor.
2. Run in PowerShell (from the project folder):
   `powershell -ExecutionPolicy Bypass -File Tools\Import\run_imports.ps1`
   (~1 minute; it creates `Content/ZS_Imported/`, which is git-ignored.)
3. If you skip this the game still runs — the rifle just shows as grey placeholder boxes.

The first-person arms come from the **AAA FPS Gloves** pack (`Content/AAA_FPS_Gloves/`). If that folder is missing
(fresh clone), the guns still work but no arms are shown — restore the packs (`Docs/ThirdPartyAssets.md`).

### Test it
Use the quick-test command from Milestone 2 (or your `L_MovementTest` map), then type `ZSRange` in the console
(` key) to jump to the **shooting range** (lane 7, far right of the course).

| Action | Controller | Keyboard / mouse |
|---|---|---|
| Fire | RT | Left mouse |
| Aim down sights | LT (hold) | Right mouse (hold) |
| Reload | X | R |
| Switch weapon (rifle / pistol) | Y | Mouse wheel |
| Fire mode (auto / burst / semi) | D-pad Up | B |

The range has targets at 10 / 20 / 35 / 50 m, one strafing target (aim-assist test), a 20 cm wall the rifle
shoots through and a 60 cm wall it can't. Targets show their health, flash when hit, fall over at 0 and stand up
again after 3 s. Headshots (the ball) do double damage.

What you should feel:
- **Recoil** climbs as you hold the trigger; pull down on the stick/mouse to fight it. When you let go, the view
  settles most of the way back (not past where you aimed).
- **Hip-fire spread** grows while moving / jumping / firing — the crosshair opens to show it. Aiming tightens it.
- **Aim assist (controller only):** the stick slows down over a target, aiming in near a target snaps toward it,
  and it gently follows a moving target while you move or look. It never moves your aim when you're idle.
- **Reloads:** tactical (rounds left, faster, keeps one in the chamber: 31/30) vs empty (slower, racks the gun).
  Firing cancels a tactical reload that hasn't inserted the mag yet.
- Sprinting lowers the gun; pulling the trigger or aiming ends the sprint. Rumble on every shot, stronger on kills.

### Console commands
| Command | Effect |
|---|---|
| `ZSRange` | Teleport to the shooting range |
| `ZSGiveAmmo` | Refill all weapons |
| `ZSAimAssist 1` | Aim-assist strength (0 = off, 1 = default, 1.5 = strong) |
| `ZSDamageNumbers 0` / `1` | Floating damage numbers off / on |
| `zs.ShowImpacts 0` / `1` / `2` | Impact dots off / on / dots + tracers |

### Known placeholders
- No first-person animations exist yet, so the arms are **posed by code** (IK onto the grips) and reloads are a
  procedural tilt + magazine drop. Real animations replace this when an FPS animation pack arrives.
- The pistol is grey boxes (no pistol mesh supplied yet). No weapon sounds, muzzle-flash effect or shell casings yet
  — only a muzzle light. See `Docs/AssetRequests.md`.
- The RD-704's front sight post shows inside the scope (it's part of the receiver mesh).

---

## Milestone 4 — Zombies v1 (Walker + Runner)

### One-time
- Run `Tools\Import\run_imports.ps1` again (editor closed) — it now also creates the blood decal material
  (`Content/ZS/Materials/M_ZS_BloodDecal`, committed to git, so on this PC it's already there).
- Zombies use the owner's **ZombieCity01** and **ZombieDoctor** packs with their own animations — no setup needed.

### NavMesh for your test map (so zombies path around obstacles)
In `L_MovementTest` (or any map): **Place Actors → search "Nav Mesh Bounds Volume"** → drag it in → in Details set
**Brush Settings X 12000, Y 12000, Z 2000** and Location `X 3000, Y 2000, Z 0` so it covers the whole course →
press **P** in the viewport to see the green walkable area → Save. Without a NavMesh (e.g. the quick-test command)
zombies walk straight at you and can get stuck on walls — that's expected.

### Test it
In Play, open the console (`) and type:

| Command | Effect |
|---|---|
| `ZSZombies 8` | Spawn 8 zombies 12–25 m ahead (mix of walkers and runners) |
| `ZSZombies 6 0` / `ZSZombies 6 1` | Walkers only / runners only (third number = spread in degrees, default 55) |
| `ZSKillZombies` | Remove all zombies |
| `ZSGod` | Toggle invulnerability |

- **Walkers** shamble (95–140 cm/s), 110 HP. **Runners** often roar first, then sprint (390–470 cm/s), 75 HP.
- Random character (hoodie or doctor) and skin (3 colour variants each).
- They attack in melee (20 damage); your health regenerates after 4 s without damage. In this sandbox you respawn 3 s
  after dying (the round system in Milestone 5 turns that into game over).
- Shooting: headshots (×2) hit the real head bone; they flinch when hit (always on headshots); on death they go
  **ragdoll** and get shoved by the killing shot. Blood droplets spray on every hit, splats land on walls / floor behind
  them, and a pool forms under bodies. Bodies are removed after 25 s.

### Known placeholders
- Basic blood only (code droplets + decal). Niagara blood spray, screen blood and dismemberment come in Milestone 11.
- No zombie sounds yet (none supplied). The new Mocap_Zombie / Hitreact packs add variety in Milestone 11.

---

## Gunplay upgrade — real first-person animations (after Milestone 4)

The guns now use the owner's Fab packs when they are installed:
- **M4 Tactical (slot 1)** — InfimaGames *Tactical FPS Animations*: idle / walk / sprint, iron-sight aim pose, semi + aimed
  fire, tactical + empty reloads with the pack's own reload sounds, quick equip / holster, AR gunshot + tail, muzzle flash.
- **P9 Sidearm (slot 2)** — ProFPS *Pistol V2*: idle / walk / sprint, ADS, fire, tactical + empty reloads (slide lock),
  draw / holster; RealWeaponSoundFX pistol shots (5 variations) with timed mag-out / mag-in / slide sounds.
- **RD-704 (slot 3)** — the owner's modular AK, still code-posed (no animation pack for it).

Y / mouse wheel cycles the three. Your gloved arms (AAA FPS Gloves) copy the animated pose, so outfits still swap arms.
If a pack is missing on a PC, that gun falls back to grey placeholder boxes with code-posed arms — the game still runs.

Known: the InfimaGames muzzle smoke renders slightly pink (effect colour parameter not set yet); weapon sprint / jump
transition clips are not used yet (loops only).

---

## Milestone 5 — Rounds, crates, pickups, game over

### The test map (no setup needed)
`Content/ZS/Maps/Test/L_ZSTest` is generated by `Tools/Import/create_test_map.py` and is now the **default map** for
the editor and the game. It has the movement course, a **NavMesh** (built at runtime), 18 zombie spawn points around
the course, 3 unlimited ammo crates and the **Survival** game mode (World Settings → GameMode Override). Just press
**Play** in the editor, or launch the game normally. To rebuild it: `Tools\Import\run_imports.ps1` (editor closed).

### How a run plays
- 8 s **GET READY**, then **ROUND 1**. Each round has a zombie budget; zombies spawn out of your sight (behind walls
  or outside your view) and walk in. Kill them all → **ROUND N SURVIVED** + 12 s break → next round.
- Rounds scale from `Data/ZSRounds.csv` (→ CurveTable `CT_ZSRounds`): round 1 = 9 zombies, round 10 = 44,
  round 20 = 106; health +10 % per round, a little faster each round, runners from round 3 up to 60 %, faster
  spawns, up to 32 alive at once. Edit the CSV and re-run the import script to retune.
- **Ammo crates** (your ammo-box meshes): look at one and press **X** (controller) / **E** (keyboard) → full reserve
  for every gun, any number of times. X still reloads when you're not looking at a crate.
- **Pickups:** ~7 % of kills drop a spinning **green box (+50 health)** or **blue plate (+1 armor plate)**. They blink
  and vanish after 30 s. Armor holds up to 3 plates (shown as 3 blue segments above the health bar) and soaks 70 %
  of incoming damage until it runs out. Health still regenerates after 4 s without damage.
- **Game over** when you die: round reached, kills, headshots, time; the run restarts after 8 s.
  (Milestone 6 adds XP / cash / losing your deployed gear and a proper results screen.)

### Console commands (survival)
| Command | Effect |
|---|---|
| `ZSRound 10` | Jump to round 10 |
| `ZSZombieInfo` | Log every zombie's distance / state / pathing to the Output Log |
| `ZSKillZombies` | Kill all zombies (they still count toward the round) |
| `ZSGod` | Invulnerable |

The old quick-test command still works and is a **sandbox** (no rounds); add `?game=Survival` to get rounds there too:
`"/Engine/Maps/Templates/Template_Default?Course?game=Survival"`.

### Placing survival things in your own levels
Place Actors → search **ZSSpawnPoint** (red capsule = zombie size), **ZSAmmoCrate**, **ZSPickup** (set Type and
Lifetime 0 for a permanent one), plus a **Nav Mesh Bounds Volume** covering the playable area, and set the level's
**World Settings → GameMode Override** to `ZSGameMode_Survival`.

### Known placeholders
- Round start / end stingers use explosion sounds from GunSoundsPackVol1 until proper music stingers exist.
- Pickup visuals are simple glowing shapes; lethal / tactical refills arrive with grenades, power-ups in Milestone 11.
- The round-20 boss is Milestone 12 — rounds currently continue past 20.

---

## Milestone 6 — Profile, economy, risk

### What's saved
`Saved/SaveGames/Profile0.sav` (UZSProfileSubsystem): level + XP (55 levels, curve in `Data/ZSLevels.csv` →
`CT_ZSLevels`), cash, owned weapons (each a unique instance, ready for per-gun attachments), the deployed loadout and
lifetime stats (runs, wins, kills, headshots, best round, play time, weapons lost). A new profile starts with the
starter guns (M4 Tactical + P9 Sidearm). Saved at deploy and at the end of every run.

### Earning
| Event | XP | Cash |
|---|---|---|
| Kill (walker) | 10 | $10 |
| Runner | +5 | +$5 |
| Headshot | +5 | +$5 |
| Multi-kill (each extra kill within 1.2 s) | +10 | — |
| Round survived | 100 + 25 × round | $50 × round |
| **Win** (clear round 20 until the boss exists) | +2,500 | +$1,000 |

Run earnings show top-right, marked **AT RISK**; popups appear next to the crosshair.

### The risk rules
- **Win:** keep your loadout, bank all run XP / cash plus the win bonus.
- **Fail** (death, *Abandon Run*, quitting, or force-quitting the game): the deployed guns are **removed from your
  inventory** and the run's XP / cash are **not banked**. Force-quit is caught on the next launch (the deploy writes an
  "active run" flag to the save) and the get-ready screen tells you what was lost.
- At deploy the get-ready screen lists what is **AT RISK**.
- Until the market exists (Milestone 8), missing starter guns are re-issued for free at deploy so a loss can't leave
  you unarmed. Stopping Play-In-Editor mid-run counts as a force quit too (intended).

### Results screen
After every run: outcome, round, kills, headshots, time, XP / cash (kept with the win bonus, or LOST), gear lost,
level bar, level-ups and profile cash. **A / Enter** continues (restarts the run; the bunker replaces this in M7).

### Pause menu
**Start** (controller) / **Esc** (packaged game) → Resume, **Abandon Run** (asks twice, counts as a fail), Quit Game
(also a fail mid-run). D-pad / arrows to move, A / Enter to select, B / Backspace back.

### Console commands
| Command | Effect |
|---|---|
| `ZSProfile` | Log level, XP, cash, weapons, stats |
| `ZSGiveCash 5000` / `ZSGiveXP 10000` | Debug grants |
| `ZSResetProfile` | Wipe the save |
| `ZSWinRun` | End the current run as a win |

## Milestone 7 — The bunker

The game now **starts in the bunker** (`/Game/ZS/Maps/L_Bunker`, also the editor startup map). It's a placeholder
concrete room (`AZSBunkerLayout` builds it from code, so the map just stores the actor) with five stations. Walk up to
one and press **Interact** (X on controller / E):

| Station | What it does |
|---|---|
| **MAP TABLE** | Pick a level (Training Yard now; Midtown Block and Lexington Line show as coming soon / locked by level), see what's **AT RISK**, **DEPLOY** |
| **ARMORY** | 5 loadout presets, pick primary / sidearm, attachments, sell |
| **MARKET** | Today's guns for sale |
| **LOCKER** | Character creator (Milestone 9) |
| **MISSION BOARD** | Missions (Milestone 10) |

No weapons in the bunker. Top-left shows level, XP bar, cash and the active loadout. After a run, **Continue** on the
results screen brings you back here. If the previous run was force-quit, the bunker says what was lost.

**To rebuild the bunker map:** close the editor, then run `Tools/Import/run_imports.ps1` (or delete
`Content/ZS/Maps/L_Bunker.umap` and run `create_bunker_map.py` with the editor's `-run=pythonscript`).
To play survival directly in the editor, open `L_ZSTest` and press Play as before.

## Milestone 8 — Loadouts, attachments, market

- **5 loadout presets** (Armory → LOADOUT 1–5). Choose *Deploy with this loadout* to make one active. Only the active
  one is taken on a run (and risked).
- **Attachments are bought for one specific gun** (Armory → pick a gun). Up to 5 per gun, one per slot (optic, muzzle,
  underbarrel, magazine, stock). They change the gun's stats (shown in the panel) and are lost with the gun. Removing
  one scraps it. On the RD-704 the suppressor, muzzle brake and vertical grip also show on the model; the M4 uses its
  animated pack mesh, so its attachments are stats-only for now.
- **Market:** starters (P9, M4) are always stocked; other guns rotate daily (UTC midnight, same stock for everyone on a
  given day) and one item is the **deal of the day** at 25 % off. Guns have unlock levels (RD-704: level 4).
- **Sell** any gun at the armory for 40 % of what it and its attachments cost.
- The free starter re-issue from Milestone 6 is gone: losing a gun is real now. If you own **no** weapons at all, the
  quartermaster lends you a P9 at deploy so you can never be stuck.

| Attachment | Slot | Price | Level | Effect |
|---|---|---|---|---|
| Reflex Sight | Optic | $450 | 2 | −12 % ADS time, a bit more zoom |
| Suppressor | Muzzle | $700 | 3 | −10 % recoil, −15 % damage range |
| Muzzle Brake | Muzzle | $550 | 2 | −18 % vertical recoil |
| Vertical Grip | Underbarrel | $500 | 2 | −12 % recoil, −10 % hip spread |
| Extended Mag | Magazine | $650 | 5 | +50 % mag, +10 % reload time |
| Light Stock | Stock | $400 | 6 | −15 % ADS time and moving spread, +5 % recoil |

Prices, levels and stats live in `Source/Zombieshooter/Private/Weapons/ZSWeaponCatalog.cpp` (DataTables later).

## Milestone 9 — Character creator

Bunker → **LOCKER**. The camera swings to your survivor standing next to the bench.

- **Survivor:** 5 bodies from the Survivors Mega Pack (Gas-Mask Scout, Street Runner, Salvager, Hazmat Worker, Night
  Watch). Some unlock with level (3, 6, 10).
- **Match gloves to outfit:** ON picks gloves + tint that suit the body. Turn it OFF to choose your own:
- **Gloves:** the 11 AAA FPS Gloves arm sets (more unlock at levels 2, 5, 8).
- **Glove tint:** Factory, Blackout, Olive, Desert Tan, Navy, Blood Red, Arctic, Urban Grey.

Your choice is saved in the profile and is **never lost** on a failed run. In a run your first-person arms use the
chosen gloves and tint, and the survivor body casts your shadow.

**Camera:** (22 December: the missions are in first person again - see the end of this file.) Since the third-person conversion (end of this file) the shoulder camera is the only camera; the glove
choice is kept in the profile but the survivor's own hands are what you see.

### Bunker art (Bunker Fab pack)
The bunker now uses the **Bunker** pack you supplied (`Content/Bunker`, UE 4.25 content, gitignored like the other
packs — the backup is `Desktop/Enviorments Assets/Bunker.rar`). `create_bunker_map.py` streams the pack's
`/Game/Bunker/Maps/Demo` level into `L_Bunker` (always loaded) and places the five stations along its main pipe
corridor; you spawn at the pack's own start. Without the pack the script falls back to the code-built placeholder
room. **Never save the Demo map itself** — L_Bunker only references it.

The other archives in that folder: Shelter (split .rar, UE content), Underground_Tunnel (UE), V2Bunker 4.26 (UE),
cold-war-underground-bunker (UE 5.0) are good candidates for later levels; Bunker_pack is a Unity package and the
.blend files need a Blender export before Unreal can use them.

## Milestone 10 — Missions and timed tasks

**Mission board** (bunker): 3 **dailies** (new set every day at 00:00 UTC), 2 **weeklies** (every Monday UTC) and the
**story chain** (7 chapters, one at a time, ending with "win a run"). Rewards (XP + cash) are paid automatically.
**Progress only counts when you win the run** — die or abandon and that run's mission progress is lost (the results
screen says so). During a run, up to 3 unfinished missions are tracked on the left with live progress.

**Timed tasks** in a run (every 3rd round, a few seconds in; types rotate):
| Task | Goal |
|---|---|
| Kill Rush | Kill 8 + round zombies in ~40 s |
| Hold the Zone | Stand inside the orange ring for 20 s (total) within 60 s |
| Supply Beacon | Reach the blue beacon within 30 s |

A diamond with the distance points to the ring / beacon (at the screen edge when it's behind you). Completing a task
pays 150 + 25 × round XP and $100 + 10 × round (run earnings, at risk) and counts toward missions.

Console: `ZSTask 1|2|3` starts a task now.

## Milestone 11 — Gore, special zombies, power-ups

### Special zombies (join from round 4; chances grow with the round)
| Zombie | From round | What it does | Tell |
|---|---|---|---|
| **Crawler** | 4 | Legless, low to the ground, slow, bites | crawling |
| **Bloater** | 5 | Rushes you, swells and bursts at close range (or when killed): big area damage that also kills other zombies | orange glow |
| **Spitter** | 7 | Lobs acid from range; the glob leaves a burning pool | green glow |
| **Screamer** | 9 | Shrieks: nearby zombies get 45 % faster for 7 s | purple glow |
| **Brute** | 10 | Huge (900 HP), never flinches, charges, knocks you back (max 2 alive) | dark red glow, 1.4× size |

Any walker or runner that loses a leg drops to the ground and becomes a crawler. Crawling uses the mannequin crawl
clips from *Zombie_deaths_crawls* (the zombie skeletons are marked compatible at runtime — same bone names).
Specials pay +20 XP/cash (Brute +150).

### Gore
- Arms (forearm / upper arm) and legs (calf / thigh) come off after enough damage to that limb or from a heavy killing
  shot; heads pop on big headshot kills. Severed stumps pump blood for a few seconds; flesh chunks fly.
- Blood decals build up for the whole run (up to 256 on Full).
- **Screen blood** when gore happens right in front of you (Bloater bursts especially).
- **Gore setting:** `ZSGore 0` off (no blood at all), `ZSGore 1` reduced (blood, no dismemberment), `ZSGore 2` full
  (default). Saved in GameUserSettings; the options menu gets it in Milestone 14.

### Power-ups (2.2 % per kill, one on the ground at a time)
| Power-up | Effect |
|---|---|
| **OVERKILL** | Double damage, 20 s |
| **ONE SHOT** | Every hit kills, 15 s |
| **PAYDAY** | Double run XP and cash, 30 s |
| **SCORCHED EARTH** | Kills every zombie on the map (you get the kills) |

They float as glowing orbs with their name; active ones show as timer bars bottom-centre.

Console: `ZSZombies <count> <type>` (3 crawler, 4 bloater, 5 spitter, 6 brute, 7 screamer, 8 one of each),
`ZSPowerUp 1-4`, `ZSHurtBone <bone> <damage>` (gore testing).

## Milestone 12 — The boss and the win

**Round 20 is the boss round.** *The Abomination* (16,000 HP, 2.3× size) arrives with a small escort; the round
ends only when it dies. A health bar with phase marks sits at the top of the screen and callouts tell you what it's
doing.

| Phase | Health | New moves |
|---|---|---|
| 1 | 100–66 % | Swipes (knockback) and the **Ground Slam**: a red ring appears around it for ~1.3 s — jump or get out. After a slam it's **stunned for 3 s: weak points (head, chest) take triple damage** (bar turns gold) |
| 2 | 66–33 % | Roars in adds (armoured while roaring), **hurls debris** at an orange ring where you're standing |
| 3 | < 33 % | Enraged: faster, slams more often, **charges** |

Killing it: slow motion, "THE ABOMINATION IS DEAD", every remaining zombie drops, +2,000 XP / $1,000, then the
results screen as a **win** (loadout kept, everything banked, win bonus, mission progress banked).
One Shot is capped against the boss; Scorched Earth doesn't touch it.

### Run length (target 40–75 min)
Rounds 1–19 now total ~1,130 zombies (counts ×1.25) and breaks are 20 s. At ~1.5 s per zombie (strong player) that
is ~38 min plus breaks and the boss ≈ 45 min; at ~2.5 s per zombie ≈ 60 min. Tune in `Data/ZSRounds.csv` (re-run
`create_core_materials.py` to rebuild `CT_ZSRounds`) and `BreakDuration` on the round manager. The boss model is a
scaled zombie until a mutant mesh arrives (see AssetRequests).

Console: `ZSBoss` jumps to the boss round.

## Milestone 13 — Prestige and long progression

**Levels 1–55.** A won run banks roughly 35–40k XP (kills, rounds, tasks, boss, win bonus, missions), and the curve
(`Data/ZSLevels.csv` → `CT_ZSLevels`) needs ~1.05M XP for level 55, so the first climb is ~28 wins (25–35 hours of
winning play, more with losses, since failed runs bank nothing). Levels unlock market guns, attachments, survivors,
gloves and maps; the results screen lists each unlock as it happens.

**Prestige** (mission board, top entry). At level 55 the entry says READY:
- Your level goes back to 1 and your prestige rank goes up (1–25).
- **Nothing is taken away:** weapons, attachments, cash, outfits and every unlock are kept (unlocks stay open once
  you have prestiged at least once).
- Climbing back to 55 takes 60% of the normal XP (~14 hours per rank).

| Each rank gives | |
|---|---|
| Permanent bonus | +2% XP and cash on every won run (max +40% at rank 20) — shown as a line on the results screen |
| Payout | $2,500 × rank |
| Emblem | Bronze (1–4), Silver (5–9), Gold (10–14), Platinum (15–19), Obsidian (20–24), Master (25), shown in the bunker panel and the menu headers |
| Exclusive glove tints | Bronze Rank (1), Hazard Orange (3), Silver Rank (5), Toxic (8), Gold Rank (10), Bone (12), Platinum Rank (15), Ember (18), Obsidian Rank (20), Master Crimson (25) — Locker → GLOVE TINT |

The bunker panel shows "PRESTIGE READY - MISSION BOARD" at level 55. Selecting PRESTIGE shows the next rank's
rewards; confirm on the second page.

Console: `ZSGiveXP 2000000` (to level 55), `ZSPrestige` (prestige now), `ZSPrestige 7` (set the rank directly).

## New York level — Riverside Ruins (from your post-apocalyptic NY scene)

Map table → **New York - Riverside Ruins** (level 1). A ruined street by the river on a grey, stormy afternoon:
brownstones, rusted cars, debris piles, dead trees and street lamps along the riverbank, Megascans NYC buildings
along the east side and the north end. Play area ~42 × 140 m along the street (invisible walls at the river and
the far facades), 3 ammo crates.

**The compound (classic round-based layout):** you start in the start room at the north end of the street; behind it
is a 40 x 60 m compound built from your industrial modular kit (`Tools/Import/nyc_compound.py` has the floor plan):

| Area | How you get in | Cost |
|---|---|---|
| Start room | — | — |
| Hallway + Offices + Storage | HALLWAY door (start room, north wall) | $750 |
| Locker room | LOCKER ROOM door (offices or hallway) | $1000 |
| Generator room | GENERATOR ROOM door (storage or hallway) | $1000 |
| Warehouse (6 m high) | WAREHOUSE door (locker room, hallway or generator room) | $1250 |
| Courtyard — outdoor fight area 2 | LOADING BAY (warehouse, north wall) | $1500 |
| The street — outdoor fight area 1 | STREET DOOR (start room, south wall) | $350 |

- **Zombies come from outside**, like the classic mode: each room has boarded windows (`AZSBarricade`, 19 in all) with
  a spawn point outside. Zombies walk up, rip the boards off one by one and climb in. Stand at a window and press
  **Interact** to nail a board back (+$10 each). The street and courtyard also have ground spawns.
- Ammo crates: offices, warehouse, courtyard, start room (plus the three on the street).
- Reusable pieces: `AZSBuyDoor`, `AZSBarricade` (opening size, sill height, boards, repair reward),
  `AZSSpawnPoint` **Zone** / **Min Player Distance** / **Barricade**, and `AZSKitInstances` (draws thousands of kit
  pieces as a handful of instanced meshes).

**Intensity (all maps):** denser rounds from round 1 (14 alive at once, quicker spawns, sprinters from round 2,
faster zombies later); **horde surges** from round 3 — about 9 s into a round and then every 30 s a burst of
4 + round/3 zombies pours in with a "HORDE INCOMING" warning, a quarter more of them sprinters; zombies spawn
closer (9–35 m). Zombies that make no progress for 8 s (stuck on debris, lost behind a wall) are moved to a fresh
spawn point out of view.

Weather (all in `L_NYC`, rebuild with `Tools/Import/create_nyc_map.py`):
- **Clouds:** storm-coverage volumetric clouds (`MI_ZS_OvercastClouds`), weak soft sun, real-time sky light.
- **Fog:** light height fog with volumetric fog, cool grey grade, slight negative exposure.
- **Rain:** `AZSRain` (our C++ actor): 4,000 streaks simulated around the camera in world space. Tune it on the
  `ZSRain` actor (count, box size, speed, streak size, opacity, colour, wind). **Shelter Boxes** keep it out of
  the safehouse.
- **Lightning:** `AZSRain` also flashes the sun and sky light every 14–35 s, with thunder a moment later
  (a big explosion sound pitched way down until there's a real thunder sound).

Rebuilding the art (only needed on a new PC or after changing the scene) is in `Docs/ThirdPartyAssets.md`
("New York level"). Layout helper: console `ZSHeightMap -7000 5000 -9000 9000 250` writes a floor-height grid to
`Saved/ZSHeightMap.txt` (used to place the play area, spawns and crates).

Known: the art was a render scene. The rubble piles are low-poly by design (the scene calls them
"debrispilelowres"); they need a rubble pack to replace (Docs/AssetRequests.md). The river surface is solid
(the walls keep you off it).

Test helpers: `ZSRunCash 400` (run cash for this run only), `ZSUseDoors` (uses every buy door, i.e. opens the
whole compound). Launches with
`-ZSAutoShot=` never write your save any more (they used to count as force-quit runs).

## Combat feel, gore, HUD pass

- **Melee:** right stick click (V / mouse thumb button on keyboard). The AR plays its rifle-butt bash, other guns a
  quick jab. 150 damage (kills early-round zombies in one hit), shoves survivors back, works as a panic button.
- **Hits:** every bullet physically jolts the body part it hits (head snaps back, legs buckle), stutters the zombie's
  stride and shoves it on heavy hits; a tick on every hit and a heavy thud on kills; a camera punch on every shot.
- **Impacts:** bullet holes, dust and chips on concrete / dirt / wood, sparks off metal, and an impact sound per surface
  (the surface is guessed from the material / mesh name). The orange debug dots are off (`zs.ShowImpacts 1` brings
  them back for tuning).
- **Blood:** our own procedural splatter textures and particles: exit mist, droplets, splats that run out on walls and
  floors, pools that spread under bodies, wet gibs that trail blood and splat where they land. Rebuild the textures and
  materials with `Tools/Import/gen_fx_textures.py Saved/GeneratedFX` (plain Python) then `create_gore_fx.py` (editor).
- **Movement:** sprint (left stick click) then crouch (B) to slide; slides are longer and faster, jump out of one to
  keep the speed, and if a slide runs out while you're still pushing forward you're straight back into the sprint.
- **HUD:** Left 4 Dead style plates — survivor card (name, level, big health number and bar in green / yellow / red,
  white damage trail, armour plates), weapon card (name, fire mode, big magazine count, reserve, a pip per round),
  the round number painted over a blood smear; the screen drains to black and white near death.
- **Home base:** a mood volume over the bunker (a stop darker, more contrast, cooler, vignette, grain) and the stations
  are worn-steel benches (they rendered plain white before).

## The Rooftop — the new safe house

The hub between runs is now **The Rooftop** (`L_Rooftop`, built by `Tools/Import/create_rooftop_map.py`): a survivors'
camp on top of a New York tower at golden hour, ~55 m above the dead city (`L_Bunker` is still there but no longer
used). It's the game's default map and where runs return to.

- **The camp:** a camp fire with benches, fire barrels, string lights, tarp canopies with bedrolls, a rooftop garden,
  a water tower, antennas, a flag and a billboard, the closed-off stair house, and the city skyline all round.
- **The people** (`AZSSurvivorNPC`): Marcus the quartermaster (armory), Rosa the trader (market), Sarge (map table),
  Doc Avery (medic), Jonah on lookout, Vic the mechanic, and Lena, Teddy and Milo round the fire. Each one idles with
  a life-like loop from the MC Idles pack (warming hands, arms crossed, wall lean, smoking, music), shows a name tag up
  close and says a line when you walk up. Bodies are the Survivors Mega Pack; the idle pack's mannequin drives their
  pose (leader pose), so any MC Idles loop works on any survivor.
- The five stations work exactly as before (walk up, Interact).

## New York — outside, and the window climb

- Street dressing (`Tools/Import/nyc_dressing.py`): street lights (a few still burning), traffic lights, signs,
  hydrants, trash, benches, a bus stop, guardrails along the river, dead trees, burning barrels and fires in the rubble,
  old blood on the street and through the compound.
- The rubble piles rendered as black shards; their material now uses the Megascans concrete
  (`import_postapoc_ny.py --materials-only`).
- Zombies climbing through a window dive through head-first (a standing body clipped through the wall above it).
- Every local light in the New York and Rooftop maps is shadowless: shadowed point lights with Nanite virtual shadow
  maps hung the GPU on load.
- Test helpers: `-ZSAutoAim` keeps the view on the nearest visible zombie (with `-ZSAutoBursts` for damage tests);
  `ZSZombieInfo` now prints health and hit-box drift.

## Guns: levels, camos, wall buys, the mystery box

- **Gun levels:** every gun type starts at level 1 (max 30). Kills with it level it up (100 XP, 150 for a headshot)
  whether it's your own gun, a wall buy or a box gun, and the level is kept even if you lose the gun. Levels unlock
  that gun's attachments (Reflex 2, Brake 4, Grip 6, Suppressor 8, Extended Mag 10, Light Stock 12) and camos
  (Woodland 3, Desert 6, Urban 9, Arctic 12, Tiger 15, Crimson 18, Blood-Soaked 21, Gold 25, Dark Matter 30).
- **Customising** happens at home only: Armory → a gun → attachments / CAMO, or Armory → WEAPON LEVELS & CAMOS for
  every gun type. In a run you can't customise, but you can buy guns.
- **Wall buys** (`AZSWallBuy`): P9 in the start room ($250), M4 in the hallway and the warehouse ($1000), RD-704 in
  storage and the courtyard ($1500). Buying a gun you carry buys its ammo (half price). With two guns, the one in your
  hands is swapped out.
- **Mystery box** (`AZSMysteryBox`, warehouse, $950): spins, then offers a random gun, sometimes with up to three
  random attachments; take it within ~8 s. The blue light beam shows where it is.
- The HUD's weapon card shows the gun's level and XP bar; a level-up toasts what it unlocked.
- Only three guns exist so far (P9, M4, RD-704) — more gun packs make the walls and the box far more interesting.

## Combat fixes (this pass)

- Body shots now always register: the physics-driven hit reaction could pull the zombie's hit boxes off its body; the
  jolt is now purely visual (the mesh rocks about the hips on a spring).
- Round 1 is easier: walkers 70 hp (3 pistol body shots), runners 50; +16 % health per round after that.
- Slides: a tap of crouch while sprinting is a full slide even with hold-to-crouch; letting go only stands you up when
  the slide ends; jump or crouch again to cancel.
- Gore: severed heads and limbs are the zombie's real body parts flying off; zombies soak with blood as they're shot.
- Smoke columns, embers and ash (`AZSSmokeColumn`, the Rooftop's ash is an `AZSRain` set to slow grey flakes); burning
  towers on the Rooftop skyline.
- Test helpers: `-ZSAutoPlay` (soak test: stats every 10 s, ammo, doors), `-ZSAutoAim[Bone=]`, `-ZSAutoSlide[=hold]`,
  `zs.LogHits 1`, `ZSBuyWall <id>`, `ZSUseBox`.

### Stability notes (soak tests)

- Long automated runs (`-ZSAutoPlay`, 9-10 minutes, rounds 1-5) found and fixed: a crash when the gore cap recycled a
  severed body part's carrier (the part was left attached to a destroyed component), zombie spawns failing when a
  spawn point overlapped geometry (they now nudge free), and a first-frame GPU hang in Nanite shadow culling.
- `r.Nanite.Tessellation=0` (Config/DefaultEngine.ini): the hang's last pass was Nanite tessellation, which nothing of
  ours uses. Keep local lights shadowless in the big maps for the same reason.

## Hits, wounds and the camp (this pass)

- **Every body shot counts.** Bullets test a set of capsules built from the zombie's skeleton (torso, shoulders,
  arms, legs, head) as well as its physics asset, which has gaps (no shoulder bodies, a thin torso). Things that used
  to swallow shots without a hit no longer block bullets: pickup trigger spheres (75 cm, dropped where zombies die),
  flying gibs, flung door boards, spit. Corpses take a splash of blood but don't cost the bullet its penetration or
  damage. `zs.LogHits 1` logs every hit, including the ones only the skeleton test caught ("Skeleton hit ...").
- **Wounds.** Blood appears where each bullet went in and where it came out, running down from the wound; up to 8 wounds
  per zombie, nearby hits open the same wound wider. (This replaces the full-body soak that looked the same on every
  zombie.) `M_ZS_BloodOverlay` also carries the special zombies' rim glow. Rebuild only it with
  `create_gore_fx.py overlay`.
- **Headshots:** a killing shot to the head always takes the head off.
- **Muzzle flash:** our own short white-hot spark star. The pack's Niagara flame rendered as a big pink cloud in
  daylight; `zs.MuzzleFX 1` brings the pack's flame back, `2` its smoke too.
- **The camp** (`create_rooftop_map.py`, Hong Kong city pack props): stations are real furniture (gunsmith's bench with
  the rifle, trader's counter of produce and rounds, a clothes-rack wardrobe, ops desk and chalkboard, planning table);
  a dining corner under paper lanterns, a produce stall and cart, a kitchen table by the fire, a scavenge store of
  pallets and boxes, a washing line, a bike, planters, lamps under the tarps. Nadia (cook) and Eli (scavenger) joined.
- Test helpers: `-ZSAutoBurstsAt=6` (hold fire until 6 s), `-ZSAutoZombieDist=450` (spawn test zombies that close).
- **Severed limbs:** a hidden (cut) bone drops out of the animated pose and keeps a stale transform, frozen where it was
  cut. Never read one directly: `UZSGoreSubsystem::JointTransform` rebuilds the joint from the nearest visible
  ancestor. Hit capsules that end at a cut bone (a thigh after the calf is gone, an upper arm after the forearm) and
  stump blood both use it. Crawler legs are hidden with their physics bodies terminated (invisible calves used to stop
  bullets).
- **Station signs** turn to face the player (a fixed sign was edge-on from half the camp).
- **Playtest, 2026-11-28:** four 15-minute AutoPlay soaks on New York (aimed at chest, pelvis with the P9, shoulder,
  thigh), up to round 10 with 270 kills: no crashes, 90-200 fps. Plus 10 load loops on New York and the Rooftop. The
  one stall was the test bot aiming at a cut-off leg's stale bone (`-ZSAutoAim` now aims at the nearest visible
  parent). The Rooftop's rare first-frame Nanite shadow hang came back once in 23 loads after the camp dressing.

## Hit what you see, a faster pace, a bigger start room (next pass)

- **Bullets hit the drawn zombie.** `AZSZombieBase::TraceMesh` tests the zombie's own animated triangles (CPU-skinned
  from the LOD being drawn, once per frame and only when a shot passes near; ~40-50k triangles per zombie, grouped by
  body part with a box per part so a ray only tests the parts it crosses). Each triangle knows its body part (dominant
  skin weight, mapped up to the main bone: fingers count as the hand, toes as the foot, the jaw as the head), so head /
  limb damage and dismemberment still work; cut-off parts don't stop bullets. A hit on a physics body moves to the exact
  spot on the mesh, and one that misses the drawn body passes by (no more hits on thin air). The skeleton capsules are
  only used if a mesh's CPU data can't be read.
  Measured with the dev command `ZSHitCoverage` (a dense grid of rays from the camera over every zombie within 25 m):
  the old capsules + physics bodies caught only 84-96% of the visible body (the misses were thighs, chest edges,
  shoulders: the "shots that do nothing"); the mesh test catches all of it.
- `zs.LogBlocked 1` logs every bullet stopped by scenery while a live zombie stood behind it (what ate the shot);
  `ZSProbeWindows` fires a grid of bullet traces through every boarded window and lists anything in the way.
- **Pace:** jog 600 cm/s (was 520), sprint 900 (780), crouch 345 (300), snappier acceleration; every gun aims down
  sights 25% faster, swaps 20% faster, reloads 10% faster (scaled in `AZSWeaponBase::BeginPlay`, clips play at the
  fitted rate). Breaks between rounds 15 s (20).
- **Economy / difficulty:** $20 a kill (10), +$10 headshot and runner (5); zombies have ~20% less health (walker 55,
  runner 40, crawler 55, exploder 70, spitter 65, screamer 80, brute 700) - a walker drops to two body shots from the P9.
- **Start room** (`nyc_compound.py`): 28 x 16 m (was 16 x 16), four boarded windows (two per side) instead of three,
  four pillars for cover, more lights. It can't grow south: the street art's rubble pile sits there.
- **Shadows: cascaded shadow maps** (`r.Shadow.Virtual.Enable=0` in DefaultEngine.ini). The GPU hang (DXGI_ERROR_DEVICE_HUNG
  in RenderVirtualShadowMaps(Nanite) NodeAndClusterCull) came whenever virtual shadow maps had to draw a whole new view of
  the city at once: the first frames after a load, and after a camera jump (a teleport hung it too). Holding VSM off for
  the first second only moved the hang to the first VSM frame, so VSM is off; it hasn't hung since.

## The war zone (owner's new packs, 2026-11-28)

- **New York** (`nyc_fortify.py`, called by `create_nyc_map.py`): a fallen army checkpoint across the street at y ~4100
  (concrete barrier runs with gaps, a broken gate, a car rammed through, sandbag nests, a watchtower with a floodlight
  raking the street, anti-tank hedgehogs, chain-link and barbed wire, a billboard); a collapsed highway overpass across the
  street at y ~-2000; burned-out cars and the Camaro wreck by the start building; ruined skyscrapers on the skyline
  (no collision / shadows); the courtyard fortified (watchtower, sandbag nest, razor wire on the wall tops); fresh blood
  from the decal pack. Two street spawn points moved clear of the overpass, two clear of the wider start room.
- **The Rooftop** (`create_rooftop_map.py`): razor wire along the parapet, a sandbag lookout post with a searchlight at
  Jonah's spot, barrels, tires, spare hedgehogs, ruined towers among the city around the camp.
- **New zombies** (`import_dismember_zombies.py`): the Modular Zombie Dismemberment Pack's five bodies on the UE5
  mannequin skeleton of `/Game/Zombie_Anim`, so they play that pack's clips (idles, walk / aggressive walk, run, attacks,
  hit reactions, scream) directly and borrow the crawl clips like the others. Normal / toxic / burned skins (`_Skin1/2/3`,
  the random skin swap picks them; bloaters and spitters are always toxic, brutes burned) on `M_ZS_Zombie_UDIM2` (the
  body textures are two UDIM tiles; the master samples both and picks by U, so no virtual texturing is needed). Separate
  skinned clothes (t-shirts, vests, hoodie, jeans, pants, shorts) follow the body as leader-pose components; wounds show
  on them too. The owner's two original zombies are weighted 3:1 so they keep a good share of the horde.
- Props: `import_fortifications.py` (sandbag stacks and bags in green / grey / red; the Camaro on `M_ZS_PBR_ORM`, its dirt
  patch alpha-cut on `M_ZS_PBR_ORM_Masked`).

## The weapon collection: 15 new guns

- `import_gun_collection.py` imports the owner's 22 GB gun pack (the RD-704's artist; parts modelled in place) from
  `SourceArt/ThirdParty/GunCollection/<Gun>/` into `/Game/ZS_Imported/Weapons/Collection/<Gun>/`: every part with its own
  PBR material (the pack's "Unreal" ORM textures on `M_ZS_PBR_ORM`, or its "PBR" separate maps on `M_ZS_PBR_Master`;
  colour variants and oddly spelt folders are matched), the optic's reticle on the glowing reticle material (no mips: a
  2 mm dot vanished under mip filtering). Parts are classified by name (receiver, barrel, handguard, stock, grip,
  magazine, one optic + reticle, suppressor, muzzle brake, vertical grip); lenses, loose rounds, lights, bipods and spare
  optics / mags are skipped. It writes `Source/.../Weapons/ZSGunCollectionParts.inl` (versioned): each part's role and
  bounds in weapon space.
- `AZSWeapon_Collection` builds a gun from that table: the sight line through the reticle (iron sights for the MPX - its
  holographic sight is modelled with a closed window), the muzzle on the bore line where the suppressor mounts, the
  procedural hands on the pistol grip and under the handguard (or the foregrip spot; SMGs with grips built in have the
  right hand set by hand), the hip position anchored at the grip hand like the RD-704 with the sight kept in the same
  screen band. Suppressors / brakes / vertical grips show when those attachments are fitted. Handling by class (SMG,
  rifle, marksman) scaled by each gun's damage, rate of fire and magazine; every gun has its own gunshot from the owner's
  RealWeaponSoundFX pack (the RD-704 had none - it was silent; fixed).
- The guns (catalog id, unlock level): MP9 (`SMG_MP9`, 2), MP7A2 (3), SCAR-L (4), Scorpion EVO 3 (5), SIG MPX (7),
  M4A1 Drum (8, 60-round drum), Vector .45 (9), Mk47 Mutant (10, HAMR scope), G28 Patrol (11), SA-58 FAL (12), SR-25 (13),
  SCAR-H (14), R11 RSASS (15), HK G28 (17), Mk18 Mjolnir .338 (20). MP9 and SCAR-L are always in the market; all are in
  the mystery box; New York has new wall buys (MP9 in the start room, SCAR-L, Vector, SA-58, G28 Patrol).
- Dev: `ZSGun <ItemId> [attachment] [attachment]` puts a catalog gun in your hands for the run (never saved).
- Not imported: the Barrett M107A1 (a single combined mesh, no separate parts or magazine).

### Fixes from the second audit and the soaks

- **Rounds stalled at round 3-4** (four 12-minute soaks): zombies pressed against the outside of a window. The NavMesh runs
  through the boarded windows, so a street zombie's path can end at one; a zombie that stops making progress outside a
  window now takes that window and climbs in. The walk-to-window rescue measures progress, not speed (sliding along a lamp
  post isn't progress), and its snap places the zombie even when the swept teleport fails (the spot outside was in
  rubble). The west wing window by the start room (it faced a rubble mound) is gone.
- The new zombies' masters (`M_ZS_Zombie_UDIM2`, `M_ZS_PBR_ORM`) are flagged for skeletal meshes - without it a packaged
  / -game build draws the default material on them and their clothes.
- Camo never paints over reticles, red dots or the scoped crosshair. Each collection gun only offers the suppressor /
  brake / vertical grip it has a model for. New profiles don't get free guns from the collection.
- Sandbag stacks (3-6 m across) were blocking the street door and overlapping the checkpoint fire and Jonah's spot: the
  door has single bags, the rooftop lookout single bags along the parapet.
- Boss glow reaches the clothes; `SetBarricade()` resets the window-progress tracking.
- Known, not fixed: the mystery box loads each gun's parts synchronously while it rolls (a hitch on the first roll); shots
  on loose clothing that miss the body pass by; a severed limb flies off without its sleeve.

## Clear sights, real gore, and the power loop (next pass)

### Aiming down the sights
- A survey of all 18 guns aimed in (range screenshots) found most optics left a pinhole: the pack's sights are deep tubes
  and boxes, and from 6-17 cm behind them you saw the inside of the housing, not the target. Optic housings now squash
  flat against their rear face over the last part of aiming in (`FZSWeaponPart::bFlattenWhenAiming`): from the eye
  nothing changes but the whole rear window is clear. The red dots are smaller (2 mm).
- High-power scopes (ScopeFOV < 0.5: SR-25, RSASS, G28, Mk18 and now the G28 Patrol) switch to a scope picture once fully
  aimed in: the gun drops out of view and the HUD draws a round field with a duplex crosshair and a red centre dot
  (`AZSWeaponBase::bScopeOverlay`, `AZSHUD::DrawScopeOverlay`). The 3D hairlines are gone.
- The SIG MPX's flip-up irons are modelled folded down (the rear one sat over the target); it carries the MP9's Holosun
  red dot instead (collection guns can borrow parts from another gun, moved into place).

### Gore and corpses
- **Corpses frozen standing:** the dismemberment pack's five bodies had no physics asset, so a dead one couldn't ragdoll
  and stood frozen in its last pose. `import_dismember_zombies.py physics` generates one per body (borrowing the
  mannequin's made the ragdoll explode: its joint frames don't match these bodies). The zombie code still falls back to
  the mannequin's physics asset (with a warning) if a body has none.
- **Corpses toppling like planks:** the original packs' physics assets hold joints stiff, so a body tipped over in one
  piece over a second or more. On death every joint gets a loose limit and no motor, damping is low, and the shins kick
  forward while the hips drop: bodies fold to the floor in about half a second.
- Head pops: more bits of skull and flesh and a burst of blood out of the neck; limbs too. Gibs are lopsided flesh lumps
  (the cubes read as toy blocks) with pale bone shards from heads.
- Blood on the lens uses the blood decal pack's splatter textures (`M_ZS_ScreenBlood`, a UI material fed the pack's
  textures at run time; plain shapes if the pack is missing).

### The power loop (New York)
- **The generator** (`AZSPowerSwitch`, generator room): pull-start it (the interaction pack's generator and its
  pull-cord animation) and the power is on for the rest of the run. Until then the compound's lights (tagged
  `ZSPowerLight` by `nyc_compound.py`; the red emergency lights aren't) burn at 30% and stutter; when the power comes on
  they flicker up to full.
- **Blitz rounds** (every 5th round before the boss, any map): the whole round sprints, about 30% fewer zombies but more
  at once, no specials or surges; survive it for $500, 150 XP and every gun refilled.
- **Perk machines** (`AZSPerkMachine`, need power, kept for the run, shown as badges above the survivor card):
  Iron Hide $2500 (double health, locker room), Quick Hands $3000 (reload and swap 40% faster, offices), Rapid Fire $2000
  (a third faster fire rate, storage), Fleet Foot $2000 (run 12% faster, aim 30% faster, warehouse), Second Wind $3500
  (the next killing blow is shrugged off with a shockwave that tears apart everything close; then it's gone; start room).
- **The Forge** (`AZSUpgradeStation`, warehouse, needs power, $5000): the gun in your hands comes out as "<name> MK II":
  1.8x damage, 1.5x magazine, 2x reserve, deeper penetration, a molten glowing finish. Once per gun.
- **Fire traps** (`AZSFireTrap`, need power): a lever by the hallway ($1000), the loading bay ($1250) and outside the
  street door ($750) floods that doorway with fire for 20 s, then cools down for 45 s. Zombies burn fast; it singes you.
- **Fuel drums** (`AZSExplosiveBarrel`, no power needed): a few bullets and they go up (fireball, 5 m blast that tears
  limbs off, nearby drums chain). Eight in the compound and courtyard, eight down the street and checkpoint. They're back
  every round.
- Dev (run only, never saved): `ZSPower`, `ZSPerk <0-4>`, `ZSForge`, `ZSTraps`, `ZSBoom [range]`; `zs.ForceAppearance <n>`
  makes every new zombie that body (gore tests); `-ZSAutoSeq=N -ZSAutoSeqStep=s` adds a film strip of screenshots before
  an auto-shot.
- **The mystery box moves** every 4-7 rolls (`AZSMysteryBox::Spots`): New York's goes between the warehouse, the
  courtyard, the locker room and storage; a toast says so and its light beam shows where.
- Fixes from the Fable audit of this pass: fire traps burn four times a second with plain damage (a point hit every frame
  sprayed blood and stagger-locked zombies); ragdolls also drop SLERP and linear drives; machine and wall-buy purchases
  play their sound again (wrong cue path); screen-blood splats never share a material (they popped back to full
  opacity); a perk can't stack; the path-loaded content is in `DirectoriesToAlwaysCook` so a map-list cook keeps it.
- Rounds 2 and 4 without power, a tip says where the generator is and what it powers. Zombie clothing no longer casts its
  own shadow (the body's covers it) and uses the body's bounds: cheaper with 30+ zombies alive.

### Soaks this pass (New York, bot player)
- 20 min, god mode, MP7 + Quick Hands + Rapid Fire: round 16, 665 kills, no stalls, crashes or GPU hangs; 135-185 fps
  with dips to 45-60 when 30+ zombies are alive.
- 25 min, real damage, forged SCAR-L + Iron Hide + Second Wind + Quick Hands: died in round 11 (the run ended, results,
  back to the safe house as it should; the test can't write the save).
- Known, not fixed: ~1 "null world context" script warning a minute (no gameplay effect; source not found yet) and
  occasional "simulate physics but collision incompatible" warnings on corpses.
- 30 min, god mode, Vector + Rapid Fire + Fleet Foot: round 19, 1,009 kills, no crashes or hangs - but round 19 stalled:
  the player had been knocked out into the street (a brute's swing launches you, and it landed through the wall) and 24
  zombies stood inside the start room swinging at the wall. Fixed: zombies only start or land an attack with a clear line
  to you (walls checked five times a second), and one standing still against a wall near you for 7 s is moved like any
  other straggler. Late-round frame rate (40-55 with 30 alive): corpses stop casting shadows once settled and only the
  newest 18 stay.
- 30 min verification soak (god mode, forged Mk47): reached the round-20 boss, 1,060 kills, 82-145 fps with 30+ alive
  (was 40-55). The boss (2.3x scale) couldn't fit through the compound's doors and stood at its courtyard spawn: after
  ~16 s getting nowhere it now bursts in at a reachable spot 6-14 m from you, in sight (not behind a wall). Retested:
  boss killed, run won.
- Second Fable audit fixes: interaction boxes are WorldDynamic and the zombies' wall check ignores query-only shapes (at a
  trap lever you were immune to melee); the attack-landing wall check is fresh, not cached from the swing start;
  fire-trap kills aren't counted as headshots; the corpse cap only removes bodies down for 2 s+ and never an unexploded
  bloater; blitz keeps runners out of no-runner windows and the alive cap; the mystery box won't land on anyone.

---

## Third-person conversion (2026-12-09)

The game is now a **third-person, over-the-shoulder cover shooter**: in the bunker and in every match you see your
survivor (the look from the mirror) from behind the right shoulder. Nothing to set up in the editor: the rifle
animations come from `Content/RifleAnimsetPro` (gitignored pack - if it's missing the body falls back to the survivor's
own idle / run and the log says so).

**Controls (pad / keyboard)**

| Action | Pad | Keyboard |
| --- | --- | --- |
| Take cover / leave cover (crouch / slide when there's no cover in reach) | B | C or Ctrl |
| Take / leave cover only | - | F |
| Pop up / step out and aim (in cover) | LT | RMB |
| Blind fire (in cover) | RT without LT | LMB without RMB |
| Vault low cover | A | Space |
| Roll out of cover | LB | Alt |
| Leave cover | push the stick away / sprint | push away / Shift |
| Swap shoulder | D-pad right | X |

**How it plays**
- The camera rides a collision-tested arm (no clipping into walls), pushes in tight when you aim, drops low and bounces
  when you sprint ("roadie run"), and pulls a little wider in cover. Sniper scopes still go to the scope picture.
- The crosshair decides what you hit (hit what you see). If something solid is between your gun's muzzle and the
  target - a wall at your shoulder, the top of your cover - the crosshair turns red and a small red X marks what the
  bullet will hit instead.
- The body faces the crosshair while you aim, fire or melee (and for a moment after), and its running direction
  otherwise. Interact still works by looking at things; standing close and facing something also works.
- Cover: walls, concrete barriers, sandbags and wrecks from waist height up. Move along it with the stick (you stop at
  the ends). Low cover: you crouch; aim to pop up over it. High cover: you stand; at an end, aim to step out round it.
- The movement kit is unchanged outside cover: sprint, slide (and slide into cover), wall-run, double jump, dash, mantle.

**Dev commands:** `ZSCover 0/1/2` (take / leave / vault, logs what it found), `ZSShoulder`, `zs.LogHeld 1` (where the
held gun and hand targets are), `zs.ShowImpacts 2` (muzzle line: cyan clear, red blocked).
- In the safe house (no gun) the survivor uses their own relaxed idle / run; the rifle set is for matches.

**Dev commands (more):** `-ZSAutoGuns=AR_M4,AR_SCARL` carries those guns in a test launch, `-ZSAutoTeleport=x,y,z,yaw`,
`-ZSAutoCover=3 [-ZSAutoCoverAction=2]`, `-ZSAutoLeftShoulder`, `-ZSNoBodyAnim`. Any `-ZSAuto...` flag keeps the save
read-only.

### Test pass after the conversion (2026-12-09, ~50 min of play)
- New York, god mode, bot player with M4 / SCAR-L / P9, 16 min: round 14, 483 kills, no crashes or stuck rounds, clean
  exit. 129 fps average over the run, ~98 fps with 25+ zombies alive, worst 10-s window 20 fps (one frame), 6 hitches
  over 50 ms (4 of them while loading), memory 5.9-6.5 GB and flat.
- New York, real damage, fighting from the start-room barrier with SCAR-L: rounds 1-6 in 5.5 min, 119 kills, died in
  round 6; the run ended, the deployed gear and run earnings were lost and you went back to the safe house as designed
  (the test can't write the save, and it didn't). ~159 fps average.
- Rooftop: 7 loads, all clean (load and exit), ~145 fps.
- Fixed from the test: the test bot shot at zombies between the camera and the player (impossible from the shoulder, it
  fired into the floor for minutes) - it now swings the view round first, which is what a player has to do too.
- Fixed from the Fable audit: vaults check the whole path and only go over thin cover, and land with the standing
  capsule; cover and vaults reset on death / respawn; zombies between you and the wall no longer kick you out of cover;
  a sprint press cancels the post-shot "keep facing the crosshair" hold so you can turn and run at once; the camera hide
  no longer un-hides scope-only parts; a muzzle blocked by part of the same mesh as the target still counts as blocked;
  no flinch animation over a vault; running past a wall at an angle stays a slide instead of grabbing cover.
- Open: the hands keep the rifle clip's grip (the support hand can look open on some guns); ~1 "null world context"
  script warning a minute (old, harmless); Windows Smart App Control sometimes blocks a freshly built game DLL on its
  first load (error 4551) - launching again a few minutes later works.

### Hands, mocap and a closer camera (2026-12-10)
- **Hands grip the gun.** The rifle clips' fingers hold an imaginary rifle at the clip's own hand angle, which
  left open hands on the real guns. Now, after the arm IK, each palm is turned onto the gun's grip frame and the
  fingers are wrapped round it (`FZSBodyAnimProxy::PostBlend`). Grip frames: pistols use their hand-set grip;
  every long gun uses the angles the animated M4's rig holds its rifle with (`AZSWeaponBase::PrepareThirdPerson`).
  Checked up close on the M4, SCAR-L and P9.
- **More mocap (all from RifleAnimsetPro):** 8-way walk / jog (the 45 / 135 diagonals), stepping turns in place
  (`Rifle_TurnL/R_90Loop`), jump take-off then the fall loop, a landing after big drops from standing, the 1 m
  climb while mantling, the shoot loop on the upper body while firing, holster / equip on weapon swaps, the
  open-door reach (support hand off the gun) on a successful Use, and `Rifle_Hit_L_2` as a stagger on 30+ damage.
- **Camera 30% closer:** arm 255 -> 180, aiming 135 -> 95, sprint 215 -> 150, cover 230 -> 160 (cm).
- **Dev switches:** `zs.CamInspect 1-4` puts the camera on the hands (right / front-left / above / left),
  `zs.CamInspectDist`; `zs.BodyGrip 0` shows the clip's own hands; `zs.GripCurlSign`, `zs.GripFlip` for tuning.
- **Smart App Control** was turned off on this PC (owner's decision, 2026-12-10): it was blocking every fresh
  build of the game DLL.

## New Pack builds (2026-12-11): arcade layer, director, loot, gear, feel

Four build / test / review cycles (a Fable model reviewed each build's code and design).

- **Build 1 - arcade layer.** Announcer voice lines generated with Windows speech (`Tools/Audio/gen_announcer.ps1`,
  `process_announcer.py`, imported by `Tools/Import/import_announcer.py` to `/Game/ZS/Audio/Announcer`). Call-outs
  in `AZSGameMode_Survival::Announce`; HUD: `DrawAnnouncement`, `DrawWorldPopups` (cash from kills), `DrawEnemyBars`.
  Zombies' glowing eyes (`AZSZombieBase::AddGlowingEyes`; `zs.EyeOffset`, `zs.EyeGlow`, `zs.EyeUE4Extra`).
  Native resolution in full screen (`ZSGameUserSettings`, `AZSPlayerController::BeginPlay`) - a saved 1600x900
  window size had made it blurry.
- **Build 2 - New York + pacing.** `import_abandoned_cars.py`, `import_fuel_truck.py`, then `nyc_newpack.py`
  (re-runnable; actors labelled `NP_`) puts 17 cars and the fuel truck on the street. Each spot is checked: on
  street level, clear of spawns / doors / buys, not overlapping props, nothing over its roof, no wall (including
  the invisible play-area walls) through it. Horde director: `UZSRoundManagerComponent::TickDirector`; combo meter:
  `RewardKill` + `AZSHUD::DrawCombo`. The bot test log line shows `int=` (intensity), `dir=` (0 build-up, 1 horde,
  2 relief) and `combo=`.
- **Build 3 - loot.** `Profile/ZSLoot.h` (rarity, rolls, gear score, bonuses), `EZSPickupType::Loot` (beam),
  `MaybeDropLoot`, `AZSGameState_Survival::RunLoot` -> `FZSRunStats::Loot` -> banked in `EndRun` on a win (salvaged
  for cash if the 24-gun inventory is full). `zs.LootDropScale` multiplies the drop chance (tests).
- **Build 4 - gear and feel.** `Core/ZSGearCatalog.h`: face / head pieces from `import_headwear.py`, bought and
  worn in the locker (FACE GEAR / HEAD GEAR), shown on the player and the locker preview, +armor in a run.
  Fit: `zs.GearOffset`, `zs.GearRot`, `zs.GearScale`; test launches can wear gear with `-ZSGear=FACE_..,HEAD_..`.
  Fit is computed from the head bone's rest pose (any skeleton); all five survivors wear hoods and respirators, so
  head pieces are sized to sit over the hood and face pieces show as neck scarves.
  Kill feel: `UZSWeaponComponent::KillFeel` (knock-back lifted off the floor, `AddKillPunch` zoom), headshot kills hold
  their pose 60 ms before going limp (`AZSZombieBase::HandleDeath`), the kill thud climbs in pitch with the combo,
  combo 10 / 25 / 50 call-outs give +25 armor, and the last kill of a round plays in slow motion for 0.4 s.
  Armor bar: gear armor shows as a shorter last plate. Test flags: `-ZSBody=N`, `zs.LootMagnet <cm>`.
- **Dev cameras:** `zs.CamInspect 5` nearest zombie's face, `6` overhead (`zs.CamInspectDist`), `7` / `8` the
  player's head from the front / side.

## Seven builds (2026-12-12): first person again, modular survivor, bunker map, new HUD and menus

Each build was tested with screenshots / bot soaks and reviewed by a Fable model before the next.

- **First person.** `AZSPlayerCharacter::bFirstPerson` (shipping is always first person; dev: `zs.ThirdPerson 1`).
  View model: `zs.ViewModelFOV` (80), `zs.ViewModelScale` (0.6), per-rig hip offset `FZSWeaponAnimSet::HipViewOffset`
  (dev override `zs.VMOffset x,y,z`). Effects that sit on the gun use `AZSPlayerCharacter::ViewModelVisualLocation`
  (the engine draws the arms with their own FOV and depth squash).
- **Hands.** Code-built guns borrow the rifle mocap rig (`AZSWeaponBase::BorrowRifleRig`). The left hand is
  two-bone IK'd onto the gun's `LeftHand` grip in `FZSFPAnimProxy::PostBlend` (slid along the barrel to where the
  clip's hand is, faded out when out of reach, off while reloading, sprinting, drawing or meleeing).
- **Modular survivor.** `/Game/PostApoSurvivor` (git-ignored; `import_postapo_survivor.py` moves the pack's
  /Game/Models, /Materials, /Textures there). `ZSGearCatalog` slots Top / Legs / Back / Belt / Kit (+ the
  respirator in Face) show material sections and swap colourways (`ApplyOutfit`); without the respirator the
  `_Maskless` mesh is used (`OutfitMesh`). Saves move onto it once (`FZSCharacterLook::LookVersion`), only if the
  pack is installed. Test: `-ZSBody=5 -ZSGear=BACK_RIG,KIT_FULL,FACE_RESPIRATOR`.
- **Cold War bunker.** `Tools/Import/create_coldwar_map.py` copies the pack's showcase level to
  `/Game/UndergroundBunker/Levels/L_ZS_ColdWar_Art` (cameras removed, all 115 local lights shadowless) and builds
  `/Game/ZS/Maps/L_ColdWar` (start, spawns, crates, NavMesh, bounds) from `coldwar_layout.py`, which came from
  the in-game floor map: `ZSFloorMap -700 1950 -1550 3450 100 330` (writes `Saved/ZSFloorMap_330.txt`). The hall's
  rooms at y 1650 are sealed vaults (zombies spawned there never got out) and (0, 550) sits inside the stair mesh:
  neither is a spawn any more. The showcase hall is walled in at y -680: `open_hall_door()` cuts a 2 x 2.3 m doorway
  in its south-east wall (`SM_Wall82`, x 1260-1560), clears the crates stacked against it and lights the passage, so
  the wing joins the hall. Check with the dev command `ZSNavCheck` (logs whether the NavMesh joins the player to every
  spawn point and barricade).
- **Bunker wing** (`coldwar_wing.py`, built by `create_coldwar_map.py`): a 4 m-grid plan south of the hall (`PLAN`,
  rows 0-10): decon hall, two side corridors, mess hall, generator hall, two back halls and eight boarded spawn rooms
  (Z1-Z8; Z7/Z8 off the decon hall are open from round 1, the rest open with the buy door of their zone). Doorways
  are jambs + header cut from `SM_Wall4x4` (1.7 x 2.4 m); spawn-room doorways add a 90 cm sill under the boards
  (`AZSBarricade` blocks 90-240 cm). CoD-style economy in `build_economy`: buy doors (750-1250), seven wall buys,
  a moving mystery box, power switch, five perk machines, the Forge. Lights are shadowless rect lights (~1-3 cd,
  matching the art level's +4 exposure bias).
- **Window climbs.** One zombie at a time per barricade (`AZSBarricade::ClimbFreeAt`); it lands at a clear spot
  (`FindTeleportSpot`) before its collision comes back on (two landing together once squeezed one through the floor).
  A zombie more than 20 m below where it last stood is put back at a spawn point (or killed), so a round can't wait
  on one falling under the map (its ground height is reset on spawn and after every teleport). If the landing spot is
  taken it tries 60-180 cm further in; a zombie killed mid-climb frees the window.
- **Bunker spawns.** Every zombie comes from the wing's boarded rooms (`coldwar_layout.SPAWNS` is empty: the open hall
  spawn put them in plain view). Straggler relocation never starts the new-spawn grace clock and only uses a visible
  point when forced.
- **Zombie meshes preload** at map start (`AZSZombieBase::PreloadMeshes`, held by the round manager), so a spawn
  mid-fight never waits on a synchronous load.
- **Map light scale.** `ZSMapLightScale(World)` (ZSWeaponBase.h): 1, or 2^-bias for a map whose unbound post-process
  volume raises exposure. Muzzle flash and loot beams/glow use it so the bunker doesn't white out.
- **Spawning out of sight.** `UZSRoundManagerComponent::PickSpawnLocation` waits (`SpawnOne` returns false, retry in
  0.25 s) instead of using a spawn point the player can see; after `VisibleSpawnGrace` (8 s) blocked it takes a boarded
  room first, else the farthest open point.
- **Muzzle flash.** The flash light is 24 cd x `MapFlashScale` (undoes an unbound post-process volume's exposure bias,
  1/16 in the bunker), smaller in ADS (`MuzzleFlashScale`).
- **Bullet magnetism.** First person: `UZSWeaponComponent::MagnetizeShot` bends a trigger pull that just missed a
  zombie (head cone 0.35 x, body 1 x `MagnetAngleHip/ADS`) to just inside its edge, once per pull; pellets and spread
  scatter around that.
- **Blood-brush HUD type.** `T_BloodDigits` (round number, 11 cells: 0-9 + splatter) and `T_BloodLetters` (A-Z ! - ' . ?,
  8 x 4 cells of 224 x 320) are generated by `Tools/UI/blood_digits.ps1` / `blood_letters.ps1` (System.Drawing,
  Roboto Bold Condensed, sheared, distressed, drips) and imported with `Tools/UI/import_ui_textures.py`
  (`ZS_UI_DIR=<folder>`; UI group, no mips). `AZSHUD::DrawBloodNumber` / `DrawBloodText` (the letter edge table comes
  from the generator's output). Used for the round number (slams in, drips, flies to the dial), GET READY, SURVIVED,
  YOU DIED / RUN ABANDONED.
- **Gunsmith preview.** The armory's weapon page puts the gun, with its fitted attachments and camo, on display in
  front of the armory station's preview camera (`AZSStation::ShowWeaponPreview`), turning slowly in the lower right;
  it updates as parts are fitted. Dev: `ZSPreviewGun AR_RD704 MUZ_SUPPRESSOR UB_VGRIP` (no args puts it away).
- **Map thumbnails.** In-game shots taken after `ZSThumb` (hides HUD, arms, guns), scaled to 1024x576, imported by
  `import_map_thumbs.py` (`ZS_THUMBS_DIR=<folder>`) to `/Game/ZS/UI/Thumbs/T_Map_<LevelId>`;
  `ZSLevelCatalog::FEntry::Thumbnail`, drawn by the menu's picture card (`FZSMenuItem::Image`).
- **HUD / menus.** Fonts: `ZSFonts` (engine Roboto Black Italic / Bold Condensed / Medium, rasterised at 72 px; the
  HUD's `DrawText` scales them). Round dial top left, weapon card and cash bottom right, one centre band for
  call-outs (`PostBand`), challenges only between rounds. Menus (`AZSHUD::DrawPauseMenu`): slanted red selection,
  picture card on the right.
- **Rooftop.** `create_rooftop_map.py`: thin low haze with directional inscattering, volumetric fog and god rays,
  higher clouds, deeper grade.
- **Rooftop street level** (`rooftop_city.py`, called by `create_rooftop_map.py`): a 9 x 9 block street grid round the
  podium (lots every 166.65 x 130 m), a world-aligned asphalt ground (`M_ZS_WorldAsphalt`, two samples of the road
  pack's asphalt), `SM_Road14` tiles down every street, kitbash buildings on their own `-Base` sidewalk plates (low
  ruins and shop blocks from the post-apocalyptic pack in the ring round the podium, towers further out), and the
  streets dressed with rusted and burnt-out cars, rubble and debris, street lights (some knocked over) and street
  furniture. Repeated pieces are one `AZSKitInstances` actor with collision off; buildings are shadowless.
- **Save safety.** A save that exists but fails to load is copied to `Profile0.unreadable-<time>.sav` before a new
  profile is made.

## Black Ops pass (2026-12-13): play area, pace tiers, hit cash, tracers, omni-movement, pipe charges

- **Play area** (Survival maps only). `UZSMovementComponent::IsReachableGround` = the spot projects onto the zombies'
  NavMesh and has a full path (16k-node search) to the nearest `PlayerStart` (the anchor). Mantles onto anything else
  (car roofs, awnings, rooftops) are refused. `AZSPlayerCharacter::UpdatePlayBounds` keeps the last safe footing; a
  second off reachable ground at a different height (> 70 cm) puts the player back ("Out of bounds"), and falling 7 m
  below it with no floor under them puts them back at once. Teleports, death and respawn reset it. Survival is ground
  only: one jump, no wall-run, no air dash (`bSurvivalMoveset`).
- **Dev:** `ZSHoleScan [step]` logs visible floor near the NavMesh with no player collision; `ZSLineup [n] [dist]`
  stands one zombie of each look in a row; `ZSThrow` throws a pipe charge; `-ZSAutoTeleportAt=6` delays the test
  teleport.
- **Zombies.** Only the City and Doctor bodies (the dismemberment pack's bodies render flat and patchy; `zs.DismemberBodies 1`
  brings them back). Bodies vary 0.94-1.06 in height (mesh only). Pace tiers: walkers, **joggers** (205-255 cm/s, from
  round 3, 8 % a round up to 45 % of walkers) and runners. Vocals: synthesized groans / snarls / screams / death rattles
  (`Tools/Audio/gen_zombie_voices.py` -> `SourceArt/Generated/ZombieVoices` -> `import_zombie_voices.py` ->
  `/Game/ZS/Audio/ZombieVoices`), at most 6 at once across the horde, groans only within 32 m.
- **Economy.** $5 per damaging hit (8 per zombie), shown ticking up beside the cash; knife kills +$35 ("KNIFE KILL").
  Knife lunge: a zombie 1.4-3 m ahead within ~25 degrees pulls you in.
- **Power-ups** now also: Fortify (every board back, +$200), Clearance (box $10 for 30 s), Resupply (every gun full).
- **Tracers** (`UZSTracerSubsystem`): a pooled glowing streak from the drawn muzzle to the hit at 320 m/s, every shot
  on semi guns, every other on full auto, three pellets of a shotgun; violet on forged guns. `zs.Tracers 0` turns
  them off, `zs.TracerSpeedScale` slows them for screenshots.
- **Omni-movement.** Sprint in any direction (0.9 sideways, 0.8 backwards). Dive: crouch within 0.45 s of jumping out
  of a sprint throws you flat (860 cm/s) and lands in a slide.
- **Pipe charges** (`AZSGrenade`, G / RB): 2 at the start, +2 each round, carry 4; 2.2 s fuse, 750 damage over 4.8 m
  with falloff, walls block it, limbs come off up close; shown as pips on the weapon card.
- **Hit jolt** (`UZSZombieAnimInstance::AddHitPunch`, `FZSZombieAnimProxy::PostBlend`): every bullet snaps the spine
  (or head, on headshots) away from the shot on a stiff spring, on top of whatever clip plays; bosses and brutes move
  less. `zs.HitPunch` scales it (0 = off).
- **Aiming.** A gear rustle as the sights come up (softer going down), and the screen edges darken a little at full ADS.
- **Forged rounds** (`ZSForgedRounds`): the Forge rolls each gun Cinder (sets a zombie alight: four burn ticks over 2 s,
  each ~9 % of its health, licking zombies pressed against it) or Arc (jumps to the three nearest zombies within 7.5 m
  for 70 % of the shot). 14 % / 11 % a hit, a third of that per shotgun pellet, at most every 0.35 s.
- **Power-up pacing.** 3 % a kill, at most 4 a round, forced after 45 kills without one; types come from a shuffled
  cycle (the common four twice, Scorched Earth / Fortify / Clearance once) so every kind turns up before repeats.
- **Health curve.** Linear to round 9, then x1.1 a round (round 10 x2.0, 15 x3.2, 20 x5.1).
- **Ammo crate.** In a run it costs $250 + $50 a round (cap $1500) and restocks for 30 s; free in training and the hub.
- **Movement.** A zombie's swipe slows you to 55 % for half a second; sprinting backwards is 65 % speed; the dive needs
  a real jump and has a 1.5 s cooldown; the knife lunge only reaches zombies on the same floor with floor all the way.
- **Round change.** A bell toll as a round is cleared and a rising drone into a hit as the next begins
  (`Tools/Audio/gen_round_stings.py` -> `SourceArt/Generated/RoundStings` -> `/Game/ZS/Audio/Rounds`, imported by
  `import_zombie_voices.py`). Mid-round horde surges keep the low boom.
- **Render detail.** `DefaultEngine.ini` [SystemSettings]: 4096 cascaded shadow maps over 4 cascades at 1.25x distance,
  static mesh LODs held 25 % further, skeletal LOD bias -1, view distance 1.25x.
- **Build 5 (review fixes).** A power-up from a zombie shot outside its window lands just inside the window; the
  45-kill guarantee only counts kills that could have dropped one. Cinder / Arc damage is `UZSForgedDamageType`: it
  kills and pays the kill, but no hit cash and no wound; Cinder burns don't stack (`AZSZombieBase::BurningUntil`). The
  paid crate refuses when every reserve is full and refills spare ammo only (so does Resupply, like a max-ammo drop).
  The last one or two zombies of a round break into a run (~340 cm/s) after 20 s.

## Ten builds (2026-12-14): pace, fluid deaths, gun weight, mood lighting, menus

- **Game pace** (`zs.Pace`, default 0.8, read by `ZSGamePace()` in `ZSMovementComponent`): every player speed
  (jog, sprint, crouch, slide, dive, dash, mantle, wall-run), both accelerations and jump height (sqrt) are scaled at
  `InitializeComponent`; zombie speeds (round tuning `SpeedMultiplier`, brute and boss charges, boss walk, straggler
  hurry) and spawn gaps scale with it too. Guns (ADS, reload, swap, fire rate) and zombie wind-ups stay at full speed.
  Set it before the level loads (the player reads it once).
- **Slide / get-up.** Slide friction eases (light while fast, firmer as it slows) so the slide bleeds speed smoothly into
  a jog; eye height rides a critically damped spring (faster down than up), and the camera's slide-in / stand-up
  kicks are softer. Head-bob cadence follows the pace.
- **Deaths** (`zs.DeathBlend`, default 1). A killed zombie plays one of its pack's death clips while the ragdoll blends
  in over 0.35 s (`AZSZombieBase::UpdateRagdollBlend`), so it buckles and drops where it stood; crawlers and the boss
  go straight to physics. The killing shot nudges the body (70 / 90 cm/s, level) instead of throwing it, and the
  whole-body hit rock is gentler (the per-bone jolt carries each hit).
- **Gun weight.** View-model look sway is a damped spring (`UZSWeaponComponent::StepSway`, slight overshoot, sub-stepped);
  the last 20 % of a magazine (3-8 rounds) ticks with a rising mechanical click before the dry fire.
- **Mood lighting** (`UZSAtmosphereSubsystem`, `zs.Mood`, `zs.MoodFog`): at level start, volumetric fog (the bunker
  gets a transient height fog), local light scattering (spots and the bunker's downward rect panels throw beams), sun
  light shafts on the hub, and a transient unbound post volume (priority 50) per map: bunker = warm lamp pools against
  cool shadow, film grain; streets = cool contrasty grey; hub = warm golden hour. Map assets are unchanged.
- **Menus.** `AZSHUD::DrawPauseMenu` uses painted art from `Tools/Import/gen_menu_textures.py` ->
  `Saved/GeneratedFX` -> `import_menu_textures.py` -> `/Game/ZS/Textures/UI` (brush stroke, grunge, splatter): pages
  slide in, rows deal in one after another, the highlight is a red brush stroke that glides between rows, the title
  sits on a splatter over a stroke, pictures get a pinned-photo frame and a stroke name banner, and a level / cash
  chip sits top right.
- **Zombies up close.** Zombie bodies and garments stream their 4K textures at full resolution from the moment they
  spawn (`bForceMipStreaming`); glowing eyes are pinpricks (`zs.EyeGlow` 55, smaller spheres) instead of headlights
  under the new bloom.
- **Real planks** (`ZSPlanks`). Window barricades and buy-door boards are the post-apocalyptic pack's weathered
  `SM_plank2-7` (160 / 300 cm boards picked by opening width), not stretched cubes. The planks have no collision, so a
  torn-off or kicked-out board flies on an invisible box body the size of the plank (`ZSPlanks::Fling`).
- **HUD, nothing stacked.** Messages (unlocks, purchases, prompts) queue in one slot at 68 % height, one at a time, on a
  dark brush-stroke card (2.2 s alone, 1.4 s when others wait, never cut short of a fade); the run's AT RISK warning is
  one compact card at 80 %; the interact prompt has a key chip and sits below the reload bar.
- **Heartbeat.** Below ~30 % health a low heartbeat fades in and quickens as the screen drains of colour.
- **Ambience and music** (`Tools/Audio/gen_ambience.py` -> `SourceArt/Generated/Ambience` -> `import_ambience.py` ->
  `/Game/ZS/Audio/Ambience`, all synthesized): bunker ventilation hum, air and distant knocks; street wind and rumble;
  rooftop wind; a 48 s D minor pad with a music-box line in the hub (keeps playing under the menus). `zs.Ambience` /
  `zs.Music` scale them (read at map start).
- **Menu sounds** (`Tools/Audio/gen_ui_sounds.py` -> `SourceArt/Generated/UI` -> `import_ui_sounds.py` ->
  `/Game/ZS/Audio/UI`): a tick to move, a latch to select, a click back, a brush whoosh when a menu opens and a buzz
  when something is locked, unaffordable or refused. They play while the game is paused.
- **Dead-city skyline** (`zs.DeadCity`, default 2): at hub start the kitbash towers more than 90 m out swap their
  showroom materials for the pack's dark ones: black glass (power's out), grey and black metal, sooty concrete
  (1 = windows and trim only, 0 = as shipped).
- **Cook list** gained `PostApocalypticPack/Models/Other` (planks), the kitbash `Materials` and
  `GunSoundsPackVol1/Foley/cue` (low-ammo click), which are loaded by path.
- **Dev:** `-ZSAutoShotOnKill=0.15,0.35,0.8` screenshots after the first gun kill (and logs the camera for 1.5 s);
  `-ZSAutoExec2=` / `-ZSAutoExec2At=` is a second timed console batch.

## Expedition builds (2026-12-14): open-world extraction, Operation Dead City

The game moved from round survival to an open-world extraction mode. One operation for now; the round maps (New York,
Site 9) stay in the project but are off the map table.

- **The map** (`Tools/Import/create_expedition_map.py` -> `/Game/ZS/Maps/L_Expedition`): a persistent level of ours that
  streams the PostApocalypticPack's demo city in (always loaded; about 1 km x 1 km, its own landscape, sky, sun, fog and
  clouds; the demo map itself is never saved). PlayerStart = the LZ, a flat field on the south-east edge of town at
  (30000, -8250), facing the city. A NavMesh bounds volume covers the whole valley; World Settings select
  `UZSOpenWorldNavigationSystem` (NavMesh built only around navigation invokers, i.e. the player's 75 m circle,
  dropped past 95 m). Re-run the script to rebuild (open it with `?game=Expedition`; the alias is in DefaultEngine.ini).
- **The run** (`AZSGameMode_Expedition`, on the survival mode): the helicopter drops you (fade from black, rotor
  loop fading away, letterbox + typed location line); objective = kill `KillTarget` (1,000) OR recover `ValueTarget`
  ($10,000) in valuables; then use the field radio at the LZ (`AZSExfilPoint`: radio on a weapons crate, green flare
  beam) to CALL EXFIL and hold within `ExfilRadius` (22 m) for `ExfilHold` (30 s) while the horde converges on the LZ
  (siege). Leave the LZ for `ExfilAbortTime` (20 s) and the exfil is called off (call again after 20 s). Extracting =
  a won run (everything banked + `CompletionCash`/`CompletionXP` if the objective was met); calling early is allowed
  but pays no completion bonus. Dying or abandoning loses the deployed weapons, the bought gear you wore, the haul and
  everything earned.
- **Open-world spawning** (`UZSRoundManagerComponent::bOpenWorld`): endless; zombies spawn on the NavMesh 26-52 m
  from the player, mostly ahead of where they're heading, never in view, only where there's a full path to the player
  (no roof or basement islands). Threat level (the HUD's THREAT chip; reuses `Round`) rises every 210 s (health,
  speed, runners, spawn rate, max alive; capped at 12). Zombies more than 80 m away and out of sight are recycled (no
  kill, no reward); the live count is re-counted every 2 s.
- **Play area:** the operation area box (`OperationMin/Max`) turns you back at the valley edge; the "reachable ground"
  test re-anchors every 30 m of confirmed street (the NavMesh only exists near the player), so roofs are still out.
- **Valuables** (`ZSValuableCatalog`, `AZSLootItem`): 21 kinds in three tiers (scrap $25-200, valuable $250-1,300,
  rare $1,800-5,000: gun cases, arms crates, data cores, gold). `ValuableCount` (170) are scattered at random street
  spots every run (against walls, kerbs and wrecks, a few in the open, none within 15 m of the LZ); rare ones are
  likelier deeper into the city and glint gold. Take one with Interact; the HUD tags near loot (tier colour, name and
  value; rare ones from 35 m) and the operation card tallies the haul (lost if you die).
- **The camp** (Market > SELL VALUABLES): extracted valuables go into the stash (`UZSSaveGame::Stash`); sell them by
  kind or all at once at full value, or keep them. The hub reminds you of an unsold stash.
- **HUD:** compass strip (heading, the LZ with distance), operation card (objectives with bars, threat chip, carried
  haul), LZ marker, exfil hold countdown (big, pulses in the last 5 s; GET BACK TO THE LZ when you stray), results
  screen EXTRACTED / MISSING IN ACTION with the haul.
- **Sounds** (`Tools/Audio/gen_expedition_audio.py` -> `SourceArt/Generated/Expedition` -> `import_expedition_audio.py`
  -> `/Game/ZS/Audio/Expedition`, synthesized): a looping utility-helicopter hover (rotor slap, turbine whine), and
  pick-up sounds per tier (rustle, clink, a two-note chime for rare finds).
- **Lurkers** (`AZSZombieBase::bLurker`, state `Lurking`): about 30% of open-world spawns (`LurkerShare`) are packs of
  2-4 standing idle in the streets ahead (shuffling now and then, groaning) instead of hunting you. They notice you up
  close (4.5 m always, 9 m in sight, 16 m if facing you) and wake their pack (11 m). Gunfire wakes every lurker
  within 32 m (`AlertNoise`, at most every 0.3 s), a pipe charge 45 m, being hit wakes that one, and calling the exfil
  wakes them all. Lurkers are capped at 40% of the live count (never during a surge or the exfil siege), so hunters
  keep coming; specials never lurk.
- **Ammo caches:** an ammo crate beside the LZ plus `SupplyCount` (14) against walls round the city (30 m apart, 25 m
  or more from the LZ); each paid as usual. The compass shows the nearest three (amber squares, distance under the
  nearest) and an AMMO marker appears 2.5-25 m out.
- **Unreachable loot:** once a second, while the NavMesh is idle and you stand on reachable ground, up to 6 unchecked
  valuables (and caches) within 45 m are path-tested; one that fails 8 times (inside closed rubble) is removed.
- **Insertion:** 7 s letterbox with the operation title card (objectives, then "call the exfil at the LZ") and a
  typed location line; the rest of the HUD waits until it ends.
- **Debrief** (`AZSHUD::DrawExpeditionResults`): EXTRACTED or YOU DIED / MISSING IN ACTION, stat tiles (time,
  kills, headshots, threat, haul), the haul listed by value (struck through if lost), earnings banked or lost with the
  operation bonus, the gear you lost, and the level bar filling in. `FZSRunResult::Haul` carries the items.
- **Gear loss:** bought (price > 0) gear worn on an expedition is lost with the run, also on a force-quit
  (`UZSSaveGame::bRunExpedition`, `UZSProfileSubsystem::LoseWornPaidGear`). Free gear and round-mode runs keep it.
- **Market shortcuts:** OUTFITS & GEAR opens the locker, ATTACHMENTS & CAMOS opens the armory.
- **Look** (`UZSAtmosphereSubsystem`, mood `DeadCity`): low dusty volumetric haze (thicker in the streets), sun shafts
  with light-shaft bloom, sun shadows to about 310 m in 4 cascades (VSM stays off) with contact shadows, a darker graded
  look (warm highlights, cool shadows, vignette, grain) and the street ambience bed.
- **Fires** (`AZSFireSpot`, spawned by `AZSGameMode_Expedition::SpawnFires`): `FireCount` (10) per run, about two
  thirds on the city's own burnt-out cars and the rest as debris fires in the street, 45 m apart, none near the LZ:
  RealisticFireFX flames, a flickering shadowless orange light and a smoke column with embers (half the smoke and no embers past 200 m). Five tall smoke
  columns rise from deeper in the city for the skyline, and ash drifts down round the player (not under a roof).
- **Dev:** `ZSWarp X Y`, `ZSExfil`, `ZSAddValue 2500`, `ZSTour 40` (warp to a random open-ground spot every 40 s, to soak
  the whole map), `ZSLootWarp tier` (stand at the nearest valuable of that tier or better; -1 = an ammo cache, -2 = a
  fire), `ZSTakeLoot` (take the nearest valuable within 9 m), `ZSDie`, `ZSFaceLurker` (log lurking/hunting counts).

## Ten builds (2026-12-14, part 2): minimap, crates, hordes, the exfil roof, the new front-end

Ten more builds on the extraction mode, each reviewed by an advisor before the next. Nothing here needs editor work.

- **Balance:** pistols have unlimited reserve ammo (`AZSWeaponBase::HasInfiniteReserve`); zombies have more health
  and walk a little faster; a swipe deals 40 (`AZSZombieBase::AttackDamage`).
- **Minimap and full map** (`AZSHUD::DrawMinimap`, `DrawFullMap`, both drawn from a top-down capture taken at run
  start): the radar sits in the corner with the LZ, ammo caches and unsearched crates; **M** opens the full map.
- **Crates** (`AZSLootCrate`): `CrateCount` (42) supply boxes, military crates and lockers spawn round the city every
  run. Interact searches one (stay close); 2-5 finds go straight into the haul, better deeper in the city. Searched
  crates stay, emptied, and show as searched on the map.
- **Hordes and a bigger crowd:** every `HordeInterval` (300 s) a mob of 100-200 comes from one side, warned
  `HordeWarning` (20 s) ahead with a banner and a compass block; at most `HordeAliveCap` (75) of it alive at once.
  The steady crowd is about three times larger than before. Dev: `ZSHorde`.
- **The exfil roof** (`AZSExfilTower`): a building of IndustrialKit pieces at the LZ (30388, -9699, yaw 135), roof at
  Z 838 with two walkable ramps. You land on the roof; the radio and the hold zone are up there, so the last 30 s
  are held at the top of the ramps. The exfil can be called at any time (early = no operation bonus), and the
  marker stays over the LZ while you're near.
- **Front-end** (`ZSBunkerMenus::OpenFrontEnd`, `AZSHUD::DrawPauseMenu`): the rooftop is no longer walked. The game
  opens on a main menu over a graded shot of the rooftop: PLAY (map card), LOADOUT, GUNSMITH, SURVIVOR, MARKET,
  STASH, CONTRACTS, OPTIONS, QUIT. Dark panels, orange selection, letter-spaced headings, a survivor card (level,
  XP, cash, stash value), a field-report card and key-chip hints. The root page can't be closed by Back; Start only
  closes down to it. `-ZSWalkHub` brings back the walkable rooftop for testing.
- **Gunsmith stat bars:** every weapon row shows DAMAGE, FIRE RATE, RANGE, ACCURACY, HANDLING and CAPACITY bars,
  normalised over the catalog; attachment rows show the change (green better, red worse) before you fit it.
- **Kill call-outs:** double kill to excommunicated, streaks and headshots on a skewed orange bar (red for the top
  tiers) with the reward beside it; events (hordes, exfil) on a plain letter-spaced banner; the combo meter, health
  colours and every HUD panel use the menu's palette. Dev: `ZSCallout 0..5`.
- **Debrief:** EXTRACTED / YOU DIED in the menu's palette (orange or red accents, bone text, gold money), with a
  key-chip CONTINUE hint; the health panel no longer shows through it.
- **Blood:** bigger, slower-spreading pools under bodies, bigger wall splats, and 160 blood decals kept (was 96).
- **Sharper image:** `r.MipMapLODBias=-0.5` and `r.Streaming.Boost=1.5`; the 89 CityCore textures behind the main menu
  had their LOD bias removed (local only, see `Docs/LocalTextureTweaks.txt`).
- **Options:** `UZSGameUserSettings::SaveSettings` does nothing under `-ZSNoSave`, so test launches can't change
  your settings file either.
- **Dev:** `ZSMenuPick i [select]`, `ZSPause`, `ZSCallout n`, `ZSTowerView 0..4`, `ZSThumb` (hide HUD and pawn).

## Fifteen builds (2026-12-15): stash houses, armour, alphas, blackout, ammo, gunsmith try-on

Fifteen builds on the extraction mode, each reviewed by an advisor before the next. Nothing here needs editor work
except re-running the import scripts listed at the end on a fresh clone.

- **Pace and balance:** the kill objective is 500 (`AZSGameMode_Expedition::KillTarget`); zombies have 20 % more health
  and move a little faster; the aim assist is softer. The open world drops no power-ups (ammo drops only).
- **Stash houses** (`AZSLootHouse`): enterable buildings round the city with a door, a dark interior and crates and
  lockers inside, placed only where navigation reaches the door (`TestPathSync`). They show on the map. Dev: `ZSLootWarp -4`
  (outside the nearest door) / `-5` (inside).
- **Surges in the open world:** every 60-90 s a rush of 10-20 (runners among them) comes from one side (forced after
  100 s of calm), on top of the five-minute horde.
- **Armoured walkers:** plated zombies (`AZSZombieBase::bArmored`): body shots spark off the plate until it breaks (a
  burst of sparks and a stagger); headshots go straight through; blasts and fire are split half and half.
- **Alphas** (`bAlpha`): the first zombie of a surge (threat 2+, or half the time at threat 1) is a burned, slightly
  larger, plated runner with 2.2x health. Zombies within 10 m run faster while it lives; when it dies the pack round it
  staggers. +120 bonus, "ALPHA" over its bar. Dev: `ZSZombies N 10`.
- **The blackout** (`UZSRoundManagerComponent::TickBlackout`, `UZSAtmosphereSubsystem::SetBlackout`): once a run, at a
  random point between 330 and 470 s (never during a horde, within 30 s after one, or in the exfil hold; the horde
  clock holds while the power is out), the power fails: 8 s of soft flicker (at most two or three eased dips a second;
  OPTIONS > REDUCE FLASHES makes it a smooth dim; the banner names the flashlight key), then 60 s of dark (sun and sky down to 5 % / 12 %, cold grade, slow eye adaptation). A rush led by an alpha comes with it,
  runners spawn more often, and every valuable found in the dark is worth double. The debrief marks it as a blue band.
  Tuning: `zs.BlackoutSun`, `zs.BlackoutSky`, `zs.BlackoutBias`. Dev: `ZSBlackout`.
- **Flashlight** (L / D-pad down) and **rail devices**: Tactical Light, Laser Sight, Light + Laser Module (the
  Laser / Light slot). Devices are real meshes from the weapon collection, mounted on the left rail
  (`ZSGunCollectionDevices.inl`, generated by `Tools/Import/import_gun_devices.py`). The laser draws a beam and a dot at
  the hip (off when aiming, sprinting, reloading); the light makes the flashlight brighter and marks zombies in its
  beam (+10 % damage). The MP7's Extended Mag swaps in its 40-round magazine.
- **Optics and camos:** Micro Dot and Holographic optics swap the collection guns' sight; 17 camos, 11 of them real
  patterns (`M_ZS_CamoTex`, tiles from `Tools/Import/import_camos.py`).
- **Ammo** (the new Ammo slot, every gun): Hollow-Point (+15 % flesh, half damage to plates), Armour-Piercing (plates
  strip 2.2x faster, +1 penetration, -10 % flesh), Incendiary (15 % of hits set zombies alight, -5 %). The gunsmith
  has one AMMO row that opens the three loads; the weapon card shows AP / HP / INC. The knife ignores the ammo.
- **Gunsmith try-on:** highlighting an attachment shows the gun on the bench with it on (or off); the camo page paints
  the highlighted camo. The P9 and M4 Tactical are single pack models and say so ("the stats still change").
- **Reloads:** every gun uses its animated pack rig. A staged reload (magazine out, a physics copy dropped, a fresh one
  from the vest, a slap and a rack, with our own sounds `ZS_Mag_Out/In/Drop`, `ZS_Bolt_Rack`) is the code-posed fallback
  only. Dev: `ZSReload n`, `zs.DebugReloadT`, `zs.ReloadPose`.
- **Main menu NEXT UP:** under the survivor card, each loadout gun's next unlock with its XP bar, the survivor's next
  market unlock, and the daily or weekly contract closest to done.
- **Contracts for the open world:** alphas, armour plates, crates and lockers searched, and dollars extracted replace
  the round-based dailies (survive rounds, power-ups, timed tasks). Reaching a threat level counts as reaching that
  round. Story chapters 3, 4 and 6 are now put down 3 alphas, search 12 crates and extract $15,000 (new ids S03X,
  S04X, S06X so old round progress can't tick them off).
- **Debrief timeline:** kills every 30 s as bars (the busiest one labelled), hordes as orange lines, alphas as red pips,
  the blackout as a blue band.
- **Level-up toasts** are a headline and a gold line of unlocks on a solid plate.
- **Dev:** `ZSGunSheet [interval] [aim]` gives every gun in turn, aimed, with a screenshot each (the ADS audit).
- **Scripts (re-run on a fresh clone, in the editor's Python):** `Tools/Import/import_camos.py`,
  `Tools/Import/import_gun_devices.py`, `Tools/Import/create_laser_material.py`, `Tools/Import/import_weapon_handling.py`
  (after `Tools/Audio/gen_weapon_handling.py`).

## Cosmetics builds (2026-12-15): real magazines, a simpler HUD, camos, charms, try-on

- **Real magazine reloads:** the Infima reload animations carry cues for when the gun's magazine is hidden, when the
  fresh one shows in the support hand and when the old one is dropped (`ANS_TFA_HideMainMag`,
  `ANS_TFA_ShowReserveMag`, `AN_TFA_DropMagazine`). `UZSFPAnimInstance` reads them each frame and the weapon hides its
  own magazine, shows a spare on the rig's `Magazine_Reserve` bone and throws a physics copy (`AZSDroppedMag`, with the
  gun's camo). The M4 Tactical uses the pack's full / empty magazine meshes. Dev: `ZSReloadSheet ids|all shots` films
  reloads as screenshot strips.
- **Simpler screens:** the main menu keeps the survivor in the clear middle (`zs.MenuCamY`; the NEXT UP and FIELD
  REPORT panels are behind `zs.MenuExtras 1`). In a run the top left is one card (kills, loot) with a threat chip, and
  one money card ($, XP, level, loot); the horde line only shows in its last minute, the exfil hint after 90 s. The
  results screen is four tiles (cash, XP, level, loot value), the top six finds, and one line on what next or what was
  lost.
- **Camos:** eight original procedural patterns (`Tools/Art/gen_camos.py` writes the PNGs to
  `SourceArt/Generated/Camo`; `Tools/Import/import_gen_camos.py` imports them to `/Game/ZS/Textures/Camo`). Splinter,
  Rust, Boneyard and Carbon are earned at weapon levels 6 / 10 / 14 / 17; Hive, Toxic, Ember and Foldsteel are premium
  ($1,500-$5,000, bought once, any gun). The camo page sorts earned then premium.
- **Charms:** a trinket on a short chain hung from the gun's left side (`AZSWeaponBase::ApplyCharm`, a pendulum spring
  in `TickCharm`): Lucky Round, Buckshot, Fifty and Brass Tag, $300-$750, bought once and hung on any gun. Its own
  CHARM row in the gunsmith. On the pack's skinned guns it rides the gun body's bone. Dev: `ZSCharm ID`, `zs.CharmFwd`,
  `zs.CharmUp`. The two shell meshes come from ProFPSAnimationBundleV2 (added to the cook list).
- **Gunsmith layout:** the weapon, camo and charm pages put the stats card in the right column and the gun large in
  the middle (`FZSMenuPage::bShowcase`).
- **Try before you buy:** highlighting a piece on a locker gear page dresses the survivor in it; leaving the page puts
  their own gear back (`AZSStation::PreviewLook`). Every cosmetic purchase (camo, charm, gear) asks "BUY X FOR $N?"
  first.
- **Per-map operations:** an expedition map names itself on its PlayerStart with tags `ZSOpName=...`,
  `ZSOpRegion=...`, and `ZSAreaFromNav` (the play area is the map's NavMeshBoundsVolume, not Dead City's numbers).
- **Second operation, Last Light (`/Game/ZS/Maps/L_Harbor`):** the CityCore_HongKong night city streamed in
  always-loaded (`Tools/Import/create_harbor_map.py`, re-run to rebuild; `ZS_LZ_X` / `ZS_LZ_Y` / `ZS_LZ_YAW` move the
  LZ). The play area is the dense northern blocks (x -5000..35000, y -28000..5500); the LZ sits on the city's southern
  edge facing the shop streets, with the exfil building behind it. Its mood (`EMood::NightCity`): the pack's lights
  made movable, a dim cold moon (`zs.NightMoon`), sky light `zs.NightSky`, a fixed night exposure (`zs.NightEVMin` /
  `zs.NightEVMax`, EV100), blue haze, lamps scattering in it, strong bloom on the neon. On the map table as
  "Operation Last Light - Harbor District" (thumbnail `T_Map_Harbor`).
- **Wrecks on a clean city:** `SpawnWrecks` (expedition game mode) puts `WreckCount` PostApocalypticPack wrecked cars
  and `BarrierCount` barriers in the streets of a map that has none of its own (Dead City has, so it skips). Each one
  keeps 35 m from the exfil building, stands on flat ground under its middle and both ends, and leaves 1.5 m clear at
  one end so it never closes an alley. Fires then burn in some of them.
- **Front-end menu layout:** every front-end page puts its detail card in the right column, under the survivor card;
  row labels shrink to 3/4 then cut short with "..." before they reach their value; `FZSMenuItem::Accent` draws a
  colour stripe (a gun's rarity). Test helpers: `-ZSAutoSteps=A|B,C -ZSAutoStepsAt=8 -ZSAutoStepsEvery=1.6` runs one step
  per interval ('|' between steps, ',' within a step, '+' for spaces), and `ZSMenuBack` backs out of a page - together
  they screenshot every menu page in one launch.
- **Operation tuning:** each level-catalog entry (`ZSLevelCatalog.cpp`) has `LootScale` (every valuable rolled in that
  operation is worth this much more: street loot, crates, stash houses) and `StartThreat` (the threat level the run
  opens at). The game mode finds its entry by map package (`FindByMap`) and copies both to the game state; the
  insertion card shows them in gold. Last Light: x1.35, threat 2 - keep its map-card text in step.
  The value goal scales with it (`ScaledValueTarget`: base x LootScale, to the nearest $500).
  `LootRegion` (Last Light: "Harbor") adds that district's own finds: `ZSValuableCatalog` entries with a matching
  `Region` join the pool for street loot, crates and stash houses, twice as likely as the common finds (about a third
  of a harbor run's valuables). Entries with no mesh are painted blocks (`Paint`, `PaintSize`): the gold bar, the jade
  seal. Dev: `ZSLootWarp 9` (nearest regional find), `ZSDropValuables Id,Id,...` (lay finds in a row to look at them).
- **Camo tracers:** `FCamo::Tracer` / `TracerName` (set at the end of `Camos()` in `ZSWeaponCatalog.cpp`). The weapon
  keeps its camo's tint (`AZSWeaponBase::GetTracerTint`) and `UZSTracerSubsystem::Fire` makes one material per colour
  (at most 16). Forged rounds keep their own violet. The camo page says which camos colour tracers and tints the row.
- **Weapon inspect:** `FZSWeaponAnimSet::Inspect` / `WeaponInspect` / `InspectSoundMontage` (the rifle rig sets the
  Infima AR inspect, so every rifle on that rig has it; the pistol has none). `UZSWeaponComponent::Inspect()` plays
  it when idle at the hip; aiming, firing, sprinting, reloading or switching cuts it short. In first person the shoulder
  swap button (X / D-pad right) inspects. Dev exec `ZSInspect`.
- **Bench gun by hand:** in the gunsmith the look input (mouse / right stick) turns the gun on the bench
  (`AZSStation::SpinWeaponPreview`: yaw all round, roll +-40 deg); the slow sway pauses and eases back after ~2 s.
  The controller binds the look actions itself because the pawn's input is off in menus. Dev exec `ZSBenchSpin Yaw Roll`.
  The page decides what turns: `FZSMenuPage::bTurnSurvivor` (the SURVIVOR page and its gear pages) turns the locker's
  survivor (`AZSStation::TurnSurvivor`, eased back to facing the camera when the page closes); otherwise a `bShowcase`
  page turns the bench gun. Mouse movement turns them with no button held (menus have no cursor).
- **Gunsmith part framing:** an attachment row's `OnFocus` calls `AZSStation::SetPreviewFocus(slot)`; the bench eases
  the point of the gun it holds at the screen spot (`ViewOffset`) and its distance (`ViewZoom` 1 -> 0.5) to that part.
  The points are rough spots on the gun's bounds (`FocusPointFor`: optic top-middle, muzzle front, grip/rail under or
  beside the front half, magazine/ammo bottom-middle, stock rear). Other rows call `SetPreviewFocus(-1)`.
  `PreviewCamo` / `PreviewCharm` also go back to the whole gun (a finish is judged on all of it).
- **Weapon card rarity:** in a run the HUD weapon card gets a coloured left edge and name in the loot rarity colour
  (`ZSLoot::RarityColor`); Common guns stay plain, and Exotic keeps a plain name (its orange would read as the
  low-ammo warning). Dev exec `ZSRarity 0-4` shows the gun in hand as a rarity (display only).
- **Banners:** the game state holds one announcement (no queue). Event and loot banners (horde, blackout, threat,
  exfil, exotic drop) stay up 3 s. While one is up, a kill call-out of the same or a lower tier is skipped (text and
  voice; the XP and combo still count) and a lower-tier event waits it out; a higher tier still replaces it (BOSS
  DOWN and SCORCHED EARTH borrow kill lines at tier 6). A warning or event (horde, exfil, objective complete) always
  replaces a loot plate (EPIC / EXOTIC DROP, BOSS LOOT: the "Exotic" line), whatever its tier. The horde also has state-driven cues that can't be dropped: the countdown line under the
  objective, the red screen-edge pulse and the compass marker.

## Picture builds (2026-12-15): item pictures, a fuller city, the field, street life

- **Item pictures (icon studio):** `ZSCaptureIcons Kind[,Kind...]` (run from the front-end map, `L_Rooftop`) shoots
  every item of a kind alone in a studio high above the level (`AZSIconStudio`, `Private/Dev/`, never in a shipping
  build): its own three lights on lighting channel 2, a transparent background, written to
  `Saved/Icons/<Kind>/<Id>.png`. Then `Tools/Import/import_icons.py` imports them to `/Game/ZS/UI/Icons/<Kind>/T_Icon_<Id>`
  (versioned). Kinds: Weapons, Attachments, Camos, Charms, Gear, Gloves, Bodies, Valuables, Zombies (CITY, DOCTOR and
  `*_HEAD` close-ups). `UI/ZSIcons.h` maps an item to its picture path (`ZSIcons::Weapon`, `Valuable`, `Zombie`,
  `Misc`...). Re-shoot and re-import after adding an item; an item with no picture falls back to its name or a swatch.
  The camo overlay materials use forward (per-pixel) lighting (`Tools/Import/camo_forward_lighting.py`; the camo
  generators set it too) so camos light correctly in the studio.
- **Picture menus:** a page with `FZSMenuPage::GridCols > 0` draws its items as picture tiles on the right
  (`TileAspect` sets their shape) and the highlighted item's picture, name, price and stats on the left: the market,
  gunsmith gun list, attachments and camos, loadout and armory, the survivor's gear pages (`OpenLookPage`), the stash
  (valuables grouped, xN, SELL EVERYTHING last behind a confirm) and contracts (a picture by contract type, DAILY /
  WEEKLY / STORY tag). Colours with no picture (tints) draw as a swatch. A long tile name shrinks to 4/5 size before it
  is cut short with "...".
- **Pictures in a run:** the pickup prompt shows the valuable's picture in its rarity frame; picking something up
  shows a PICKED UP card with its picture (further pickups and a crate search add rows to the same card, six at most,
  then "+ N MORE", with a running total); the debrief lists every find with its picture.
- **Exfil only when done:** `AZSGameMode_Expedition::CanCallExfil` needs the operation's objective met (500 kills or
  the value goal). Dev: `ZSExfil` forces it.
- **The field:** `UZSRoundManagerComponent::FieldCount` (500) zombies placed over the whole operation area as the
  run starts, in packs of 1-5 (some among the abandoned traffic), a few per frame during insertion
  (`TickField`). Asleep beyond `FieldSleepDistance` (45 m), awake inside 35 m. Never within 45 m of the LZ or 35 m of
  the player. The hunters (the ones that keep coming) are fewer on top: 36 alive at threat 1, up to 80. Dev:
  `zs.Field.Count N`, `ZSLineup Count Distance` (a row of idle zombies to look at), `zs.ForceIdle N` (which idle clip;
  City and Doctor have four).
- **Dead City's added streets:** `Tools/Import/expedition_city_fill.py` adds paved roads, rows of ruined houses and
  shops with alleys, street furniture, signs and billboards, and a fenced edge (chain-link, wall runs, watchtowers) as
  one `AZSKitInstances` actor labelled `ZSCityFill` in `L_Expedition` (fixed seed; re-run after
  `create_expedition_map.py`; `ZS_FILL_DRY=1` counts without saving).
- **Instancing flags:** `Tools/Import/flag_city_materials.py` sets the instanced-mesh (and, for the industrial kit,
  Nanite) usage flags on the materials of the kits drawn as instances: PostApocalypticPack, RoadPack01, the New York
  kitbash, IndustrialKit and `/Game/ZS_Imported/Props`. Without them a piece draws as the grey grid. Re-run after
  re-importing any of those packs (the flags live in the git-ignored packs).
- **Edge fence (runtime):** `SpawnEdgeFence` closes a map's open edges with barrier runs (the harbor; Dead City has its
  own from the fill).
- **Street life (runtime, `AZSGameMode_Expedition`, in this order):** `SpawnStreetClutter` (wall clutter, bags,
  barrels, bins, tyres, and 4-14 rubble heaps that need 9 m of clear street; the harbor only, Dead City's fill dresses
  its kerbs), `SpawnCheckpoints` (sandbag lines, ammo boxes, a work lamp), `SpawnTraffic` (jams of abandoned cars
  that leave one lane open, ambush spots for the field, and blood scenes: a pool, sometimes a drag trail and a smear on
  the wall), then `SpawnStreetLitter` (paper, boxes and cans on hard ground, no collision, culled past 70 m).
  Each kit is tagged (`ZSStreetClutter`, `ZSStreetHeaps`, `ZSCheckpoint`, `ZSTraffic`, `ZSStreetLitter`);
  `FindStreetSpot` never puts loot or zombies on a car or a heap. Dev: `ZSGoJam N`, `ZSGoBlood N` (a blood scene;
  -1, -2... a heap), `ZSGoCheckpoint N`.
- **Decal rotation:** `ADecalActor`'s decal component carries its own -90 pitch, and spawning with a rotation folds it
  in twice (the stain projects sideways as a striped bar). Spawn at the identity and call `SetActorRotation` after.
- **City life (`AZSCityLife`, spawned by `UZSAtmosphereSubsystem` on the open-world maps; `zs.CityLife 0` off):**
  far-off happenings heard from a real direction 60-160 m away every 14-32 s (sirens, car alarms, someone else's
  gunfire, collapses, glass, a blast, crows; synthesized by `Tools/Audio/gen_distant_events.py`, imported by
  `Tools/Import/import_distant_events.py` to `/Game/ZS/Audio/Distant`), crows circling by day, and litter the gusts
  tumble along. Dev: `ZSFaceCrows`.
- **Corpses take hits:** a bullet into a body on the ground jerks the part it hits and bleeds there
  (`AZSZombieBase::OnCorpseShot`).

## Five feel builds (2026-12-16): bodies, the pack, gunfire, hunted, momentum

Five builds, three areas each, all in C++ plus our own generated sounds. Nothing to set up in the editor; the sounds
are already imported. To rebuild them: run the generator, then the importer in the headless editor.

| Sounds | Generator (plain Python, standard library) | Importer (editor Python) | Lands in |
|---|---|---|---|
| Footsteps by surface | `Tools/Audio/gen_footsteps.py` | `Tools/Import/import_footsteps.py` | `/Game/ZS/Audio/Footsteps` |
| Dread drone, breath, runner sting | `Tools/Audio/gen_dread.py` | `Tools/Import/import_dread.py` | `/Game/ZS/Audio/Dread` |
| Gunshot echo tails (open / street / room) | `Tools/Audio/gen_gun_echo.py` | `Tools/Import/import_gunfeel.py` | `/Game/ZS/Audio/GunEcho` |
| Winded breathing loop | `Tools/Audio/gen_breathing.py` | `Tools/Import/import_gunfeel.py` | `/Game/ZS/Audio/Breathing` |

- **Build 1 - bodies that react.** The whole `Mocap_Zombie` set plays on the UE4-skeleton zombie bodies at runtime
  (compatible skeleton plus a root lock): gaits per type, ten more swings, a walking attack when you back away. Hit
  reactions are picked by bone and direction, big frontal hits knock back, crippled arms swing weaker, a runner's leg
  hit trips it, deaths fall away from the shot. Player footsteps by surface (a sprint is loud and wakes lurkers, a
  crouch-walk is silent), landings, slides, and budgeted zombie footfalls.
- **Build 2 - the pack.** `UZSPackSubsystem` (a tickable world subsystem) hands chasers approach slots so a group
  closes as a crescent; a couple of walkers hang back and circle until you reload, turn away or shoot them; runners
  weave. Goals are measured from the NavMesh under the player and pulled in to the near side of walls. Dread: bodies
  close behind you desaturate the view and bring a drone in. HUD: damage arcs round the crosshair, edge chevrons for
  runners outside the view. cvars `zs.Pack`, `zs.Pack.Spread`, `zs.Pack.Debug` (or `-ZSPackDebug`), `zs.Dread.Audio`.
- **Build 3 - gunfire and the body.** `ZSGunAcoustics` reads the space round the shooter's head (open / street /
  room) and answers each shot with an echo tail; heavy shots shake grit from a low ceiling and fan dust; a hot barrel
  smokes. Aim sway grows with exertion; the sprint key while aimed holds your breath (4 s, then a winded lockout).
  Exertion model, tactical sprint (double-tap sprint: x1.22 for 3.5 s, 7 s to recover), audible breathing. HUD: breath
  strip and sprint chevrons by the health card, hold-breath bar by the sight; menu: ash and embers, a sheen on the
  selection bar. cvars `zs.GunEcho`, `zs.AimSway`. Dev: `ZSExert`, `ZSTacSprint`, `ZSRun [s]`, `ZSAim 1/0`,
  `ZSBreath 1/0`.
- **Build 4 - hunted.** Grab and struggle: a walker whose planted swing lands can hang on for 2.6 s and bite; melee
  or a ready dash throws it off (`AZSPlayerCharacter::TryBeginGrab` / `EndGrab`, `AZSZombieBase::StartGrab`;
  `zs.Grab` 0 off, 1 normal, 2 every landed swing for testing). Noise investigation: `AZSZombieBase::AlertNoise` now
  takes a wake fraction - lurkers in the outer part of a noise's reach walk to it, look and give up
  (`zs.Investigate`). Gather then rush (Expedition maps only): the walkers on you hold in a ring, the drone falls
  silent, then all come at once, the nearest dozen at a sprint; never while you are under 55% health (`zs.Pack.Rush` 0 off, 1 normal, 2 as soon as six are on you). Melee shoves up to five
  more zombies in reach (`AZSZombieBase::Shove`, 2 s immunity each); the blade does triple damage to a zombie reeling
  from a wound or crawling. Blood trails behind the badly wounded (`zs.BloodTrails`), GRABBED / BROKE FREE read-outs.
  Dev: `ZSNoise [radius]`, `ZSHerd` (counts lurking / investigating / hunting / watching / grabbing), `ZSMelee`,
  `ZSDash`.
- **Build 5 - momentum.** The body is a weapon (`AZSPlayerCharacter::TickBodyHits`, `zs.BodyHits`): a slide into
  zombies is a TACKLE, a dash or dive a BARGE, a drop of about three metres or more onto them a SLAM. Each throws
  them aside, has the tactical sprint back within a second, and leaves them **exposed**: for 1.25 s after any shove every
  bullet does half as much again (`AZSZombieBase::IsExposed`, orange EXPOSED hit marker). Menu: the backdrop gradient
  no longer shows seams, embers are soft glows, firelight washes up from the street, the corners close in. Dev:
  `ZSSlide` (use while `ZSRun` has you sprinting), `ZSDrop [cm]` (throws you up for a hard landing).
- **Testing these without touching the save:** every automated launch carries `-ZSNoSave`; staged proofs use
  `-ZSAutoGod -ZSAutoShot=T "-ZSAutoSteps=cmd+arg|cmd|shot..."`. The Harbor street at `ZSWarp 15000 -6500 135` is an
  open spot for crowd tests (`ZSZombies N 0 Spread` spawns walkers; add `-ZSAutoZombieDist=cm` to place them close).

## Gloves on the survivor's body (2026-12-16)

The glove set picked in SURVIVOR > GLOVES used to change the first-person arms only. It is now also worn on the
survivor's own hands - at the locker, in the menu, and in a match (your shadow, the third-person dev camera).

- `UZSBodyGlovesComponent` (`Player/`): the glove packs' hands-only mesh (`/Game/AAA_FPS_Gloves[_Vol2]/Modules/_Meshes/
  SK_Gloves_NN`), posed from the body every frame, bone by bone by name, so it fits all six bodies whatever their
  skeleton. It is deliberately not a leader-pose follower: a follower shares the leader's hidden bones.
- `ZSCharacterCatalog::ApplyBodyGloves(Body, Gloves, Look)` makes / updates it, applies the glove tint and hides the
  body's own `hand_l` / `hand_r` (bare hands, or the Scavenger's built-in gloves). Call it after every change of the
  body's mesh (hidden bones are per mesh). Used by `AZSPlayerCharacter::ApplyLook` and `AZSStation::RefreshPreview`.
- `zs.BodyGloves 0` turns it off (bare hands again). The camp's other survivors (`AZSSurvivorNPC`) are unchanged.
- To look at it in a match: launch with `-dpcvars=zs.ThirdPerson=1`, then `zs.CamInspect 1` (2, 4: other sides).

## The SEAL mission: Operation Ember Tide (2026-12-16, twenty builds)

A third-person, close over-the-shoulder squad mission in a desert at dusk, added beside the zombie modes (which are
untouched). The design, the research behind it and what each of the twenty builds did are in `Docs/SealMission.md`.
Code lives in `Source/Zombieshooter/{Public,Private}/Raid`; the mode's code name is **Raid**.

- **Launch:** `UnrealEditor.exe Zombieshooter.uproject "/Game/ZS/Maps/L_Raid?game=Raid" -game`. The map is an empty
  shell (a PlayerStart, a NavMesh volume, the game mode); everything else is built in code when the level starts, so
  the map never needs re-saving. Rebuild the shell and our own sand / mud materials with
  `Tools/Art/gen_raid_textures.py` (plain Python) then `Tools/Import/create_raid_assets.py` (headless editor).
- **Nothing is at risk in this mode.** `AZSGameMode_Raid` derives from the sandbox mode, not survival: it never
  calls `BeginRun`, so the guns of the active loadout are carried but cannot be lost.
- **Safe test launches:** `powershell -ExecutionPolicy Bypass -File Tools\Test\raid_test.ps1 -Name <label> -Shot <seconds> -Extra '<flags>' -Out <folder>`
  always adds `-ZSNoSave -ZSAutoShot`, refuses to start while the owner's own game or editor is open, checks the
  save's hash before and after, and copies the new screenshots to the folder.

### Build 1: the ground, the dusk, the camera

- `AZSRaidTerrain` builds the desert as a procedural mesh: one analytic height function (`HeightAt(X, Y)`), so
  anything can be placed on the ground without a trace. +X is north. The compound's flat pad is at the origin; the
  team is dropped 125 m south behind a low ridge (240 m until 17 December); the extraction point is 200 m east
  (`Raid/ZSRaidLayout.h`).
  The same actor carries the sun (cascaded shadows only), sky, sky light, dust haze, clouds and the grade.
- The player is always in third person here (`AZSPlayerCharacter::IsRaid()`), with one jump and no wall-run or dash.
- cvars (all live): camera `zs.Raid.CamDist` 128, `zs.Raid.CamSide` 56, `zs.Raid.CamUp` 15, `zs.Raid.CamAimDist` 66,
  `zs.Raid.CamAimSide` 58, `zs.Raid.CamAimUp` 8, `zs.Raid.CamFOV` -6; light `zs.Raid.SunPitch` 2.5, `zs.Raid.SunYaw` 58,
  `zs.Raid.SunLux` 7, `zs.Raid.SkyLight` 1.7 (1.15 until the night's last review: the open desert went near black in the dunes' shade), `zs.Raid.Haze` 0.011, `zs.Raid.Clouds` 1, `zs.Raid.Exposure` 0.2 (-0.5 until the night's last review; see `zs.Raid.GroundBright`).

### Build 2: body cam and quicker feet

- `UZSCameraComponent::UpdateBodyCam` (raid only; exactly zero elsewhere): the wearer's breathing and weight shifts
  (slow noise on pitch, yaw and roll), a drop and rock on each footfall, a roll into turns with a little trail, a
  jolt when hit - all steadier while aiming - plus a worn camera's lens (grain, colour fringe, darker corners).
  `zs.Raid.BodyCam` 0.5 (0 = a steady camera, 1 = full); also scaled by the Camera Effects setting, and the footfall
  part obeys the Head Bob setting.
- The crosshair in this mode is drawn where the shots will go (the aim ray projected to the screen), so the moving
  frame never makes it lie.
- `UZSMovementComponent::ApplyRaidAgility`: jog +8%, sprint +6%, crouch +20%, 30% quicker to start and 20% quicker to
  stop. `zs.Raid.Agility` 1 (0 = the zombie modes' movement), read when the player spawns.
- Dev / tests: `ZSRaid where` (position, height above the ground function, speeds), `ZSRaid cam` (how far the frame
  is off the aim, distance from the head, FOV), `ZSRaid turn <degrees> [seconds]` (swings the view). The optional numbers only default in editor builds (which is what the tests run); in a packaged development build give all three, e.g. `ZSRaid where 0 0 0`.

### Build 3: lean and peek

- Hold **Q** / **D-pad left** to lean left, **E** / **X** / **D-pad right** to lean right (E still interacts when
  there is something to use in front of you; in this mode the old shoulder-swap button is the right lean). The camera
  goes to that shoulder and out past the corner, the picture tilts, the upper body tips (three spine bones, in
  `FZSBodyAnimProxy::PostBlend` from `FZSBodyHandIK::Lean`), and you move at a careful shuffle. No lean at a sprint,
  in the air, sliding or in the cover system's own peek.
- cvars: `zs.Raid.LeanCam` 38 (cm the camera goes out), `zs.Raid.LeanBody` 22 (degrees the body tips),
  `zs.Raid.LeanRoll` 6 (degrees the picture tilts; 0 = level).
- Dev / tests: `ZSRaid lean -1|0|1` (hold a lean), `ZSRaid wall -1|1` (a 3 m test wall in front, covering your left
  or right), `ZSRaid aim` (logs where the shot would land).

### Build 4: armed fighters, and how fast everyone dies

- `AZSRaidSoldier` (`Raid/ZSRaidSoldier.*`): one class for the guards and the squad. A survivor body on the player's
  own rifle animation, a real catalog gun in its hands (IK), an `AAIController` on the NavMesh, all behaviour in Tick.
  Sight = range + cone + a line-of-sight trace, with a build-up before an unalerted guard is sure (`GetNotice`);
  hearing = `AZSGameMode_Raid::ReportNoise` (the player's shots carry 90 m, 18 m suppressed); a guard who spots you
  shouts to those within 30 m (`ReportContact`). Shots are rolled against an accuracy model (range, movement, being
  shot at, hurried first rounds), misses are real traces into the scenery, and nobody fires through a friend.
  Deaths are ragdolls (the rifle set has no death clip).
- Lethality: guards do `zs.Raid.EnemyDamage` 22 a round against your 100 health with no armor (the fifth hit kills);
  guards have `zs.Raid.EnemyHealth` 100 against rifles that do 32-34 (three or four rounds; a head shot is one).
  Your health only starts back after `zs.Raid.RegenDelay` 7 s, at `zs.Raid.RegenRate` 9 a second.
  `zs.Raid.EnemyAccuracy` 1 scales how often the guards hit.
- Tests: `zs.Raid.AIFire 0` (nobody but you shoots), `zs.Raid.AISight 0` (the guards see nothing);
  `ZSRaid spawn <0 squad|1 guards> <metres> <count>` (facing you) / `spawnback` (facing away), `ZSRaid soldiers`
  (logs everyone's state), `ZSRaid bot 1|0` (the view tracks and shoots the nearest guard in sight). The log line
  "Raid: you are hit (N since last healthy)" counts the hits it takes to kill you.

### Build 5: the compound

- `AZSRaidCompound` (`Raid/ZSRaidCompound.*`), spawned by the raid game mode after the desert: the whole compound is
  built in code from instanced engine cubes under three tints of `M_ZS_RaidMud` (walls, the paler main house, dark
  wood), plus cars, barrels and crates from the packs (each skipped quietly if its pack is missing) and small warm
  lamps that cast no shadows. Nothing is placed in the map file, so the layout is edited in `Build()`.
- The layout: a walled yard 70 m x 60 m at the world origin. Compass as in `ZSRaidLayout.h`: +X is north, +Y east, so the
  team comes up from the south. Ways in: the gate (south wall), a back door (north wall, east end), a collapsed
  stretch (west wall). Inside: gatehouse, a three-room barracks, garage, kitchen, east store, two
  watchtowers, low walls and crates to fight from, and the main house (two rooms below, an outside stair up the west
  side to a roof terrace, and the Broker's room above). Broken walls outside give cover on the way in.
- For the mission: `AZSRaidCompound::GuardPosts()` (35 posts: where, facing, high ground, inner guard),
  `PatrolRoutes()` (two yard loops, two walks outside the wall), `BrokerSpot()`.
  `AZSGameMode_Raid::SpawnSoldier` now takes a height, so a post can be a roof or a tower's deck.
- Test: `ZSRaid nav` logs, for 17 places (every building, the stair, the terrace, the Broker's room, each way in,
  the drop-off, the extraction point), whether it is on the NavMesh and whether a man can walk there from the gate;
  then, for each of the three ways in, whether a man can walk through that opening itself ("Raid way in: ... open").

### Build 6: the mission, start to finish

- `Raid/ZSRaidMission.cpp` (still `AZSGameMode_Raid`): half a second after the level starts it mans the compound
  (35 guards at `AZSRaidCompound::GuardPosts()`, the Broker with a pistol in his room) and puts Mako, Brick and Doc
  round the player, then runs the phases in `EZSRaidPhase`: **Approach** (to the gate; BRASS at 65 m, COPPER inside
  the wall) -> **Assault** (find the Broker) -> **Confirm** (stand within 2.4 m of his body for 1.6 s: JACKPOT) ->
  **Exfil** (DELTA outside the wall; within 7 m of `ZSRaidLayout::Extraction`: EMBER) -> **Success**. The player
  dying at any point is **Failed** (`HandlePlayerDeath` returns true: no respawn in this mode). Killing the Broker
  from anywhere, at any time, moves the mission to Confirm.
- `AZSGameState_Raid` carries what the HUD shows (`Private/UI/ZSHUD_Raid.cpp`, `AZSHUD::DrawRaid`): the objective
  line and world marker, the last radio line (7 s), the last code word (4 s), the confirm bar, and the end screen
  (result, time, Broker, guards down, squad up). On the end screen ENTER / A goes back to the bunker, R / Y starts
  the mission again. Nothing is written to the profile by this mode (no cash, no XP, nothing lost on death).
- Tests: `-ZSRaidEmpty` on the command line = an empty desert (no garrison, no squad, no mission; the sandbox's
  respawn) for tests of one thing. `ZSRaid bot 2` plays the mission: it walks the NavMesh to the objective, stops to
  shoot any guard it can see within 70 m (leaving one it cannot hit after 6 s), stands over the Broker, and runs to
  the extraction point. It logs "Raid bot: ..." every 5 s; the mission logs "Raid phase: ...", "Raid code word: ..."
  and "Raid radio: ...".

### Build 7: guards that defend the place

- **Who goes, who stays** (`AZSGameMode_Raid::ReportNoise`): a noise is heard by every guard in earshot, but only the
  nearest few go to look (never more than five out looking at once, and only from within 55 m); the rest **stand to**
  where they are, facing it (`AZSRaidSoldier::StandTo`). Guards with `bHoldsPost` (the towers, the roofs, the Broker's
  bodyguards, the Broker) never leave their post. Nobody chases more than 45 m from his post, or closes on a man who
  is far outside his own ground: they shoot from where they are.
- **The alarm** (`RaiseAlarm`): unsuppressed gunfire that any guard hears, or a guard who sees the team, raises it;
  3.5 s later every guard in the compound is standing to (alerted: they see farther). A suppressed shot is heard only
  within 18 m, as a noise to go and look at, and raises no alarm.
- **Cover** (`AZSRaidSoldier::FindCover`, in `ThinkCombat`): a guard in a fight looks (every 4-7 s until he has one)
  for a spot within 9 m (3.8 m of his post for a post holder) where something close hides a kneeling man from the
  enemy and a standing man can shoot over it: a low wall, a crate, a parapet, a window sill. He runs to it, then
  works from it: up to shoot, down to reload and for a breather. No such spot: he drops to a knee or shifts sideways
  as before.
- **Rounds going past** (`NotifyPlayerShot` -> `Suppress`): a guard within 1.7 m of the line of one of your shots
  ducks for a second and a half and shoots worse while he does.
- **Whose turn** (`ClaimAimedShot`, `zs.Raid.AimedShooters` 3): at most three guards at a time shoot to hit any one
  man (each for up to 6 s, then a 4 s rest while another takes it); everyone else's rounds are fired at where he is
  and go wide. 0 = everybody shoots to hit (thirty rifles: nobody survives showing himself).
- Tests: `ZSRaid soldiers` now marks guards `in-cover` and `ducked`; the death log says `inside the wall` or
  `outside the wall`; "Raid alarm: ..." is logged when it goes up.
- Also here (from the review of Build 6): the end screen keeps the controls (no pause menu over it; ENTER / A goes
  through the controller's menu-confirm), `-ZSRaidEmpty` is compiled out of shipping builds, the tally counts the 35
  guards apart from the Broker, the mission cannot hang if the Broker's body ends up somewhere unreachable or he is
  removed, and falling off the edge of the map kills.

### Build 8: the squad moves as a team

- `Raid/ZSRaidSquad.cpp` (`AZSGameMode_Raid::TickSquad`): the game mode keeps a place for each partner round the
  team leader, five times a second. The formation follows the way the leader is **walking** (smoothed), not the way
  he is looking, so it does not swing round him when he turns his head. Open ground: a wedge behind him (two men
  2.3 m back and 2.7 m out to each side, one 4.8 m back). Within 3 m of the compound wall or inside it: a file close
  behind him. A place that is in a wall, off the NavMesh, on another level or out of his sight is swapped for one
  straight behind him. When a man goes down the others close up.
- `AZSRaidSoldier::ThinkFollow`: each man goes to his place at the leader's own pace, faster the farther he has
  dropped behind (up to 1.6x his run), so the team stays closed up at a sprint. Stopped, each watches his own arc
  (left, right, the way they came); after the leader has been still 2.5 s, or when he crouches, they take a knee.
  In a fight a partner who finds the leader 13 m away breaks off and comes after him, shooting as he goes. A man
  more than 45 m away for 12 s is brought up to the team (logged) rather than lost.
- cvar: `zs.Raid.SquadSpacing` 1 (the wedge's spread; 0.7 tight, 1.5 loose).
- Tests: `ZSRaid squad` logs each partner's distance from you and from his place, and the running "Raid squad
  stats" (mean and furthest distance from the leader, share of time more than 15 m away, share of time a partner
  stood in the leader's line of fire). The stats are logged again with "Raid result".

### Build 9: the squad fights and talks

- In a fight a partner now uses the same cover search as the guards (`AZSRaidSoldier::FindCover`), kept within 11 m
  of the team leader: he runs to something he can kneel behind and shoot over, comes up to shoot and goes down to
  reload. He still breaks off and follows when the leader moves on (Build 8).
- Who a partner shoots at (`Perceive`): first a guard who is shooting at the team leader, and not a guard two other
  partners are already on.
- Radio callouts (`ZSRaidSquad.cpp`: `Callout`, `CalloutContact`, `CalloutDeath`), shown on the HUD's radio line and
  logged as "Raid radio: NAME: line". One voice at a time; a more urgent line may cut in after 0.8 s, otherwise 3.2 s
  apart. Contact with a count, a direction off the way you face and a distance ("Two, front left, 35 metres", "up
  high" for roofs and towers); a kill ("Tango down."); a word now and then for your own kills; "Reloading!"; "I'm
  hit!"; "One's hit! Covering!" when you take a round; "<name> is down! Man down!"; "Clear." when nobody on the team
  has seen a guard for 7 s.
- No voices: the lines are text (there are no voice recordings in the project; see the missing-assets list).
- From Build 7's review: a guard's cover is checked again every 2-3.5 s against the man he is fighting (he leaves
  it when you walk round it); cover must hide a kneeling man's head from the enemy's eye height and be something
  close (under 1.9 m); a spot he cannot path to is not picked again; suppression is tested for every round and
  stops at the first wall; at most five guards are out looking for you at once (`CountLooking`, investigating or
  chasing); a guard keeping his head down no longer bobs up between rounds; the aimed-fire turn is given up only
  when another guard is waiting for it.

### Build 10: orders, doorways and the line of fire

- Orders (`AZSGameMode_Raid::GiveOrder`, `TickOrders` in `ZSRaidSquad.cpp`). Keyboard: **1** follow me, **2** hold
  here, **3** move up to the place you are looking at, **4** breach at the place you are looking at. Pad: **View**
  tapped switches follow/hold; held 0.35 s it is move up, or breach if you are aiming. (Read straight from the keys,
  not through the input set: they are not rebindable yet.) A partner answers each order on the radio.
- Hold: each man stays where he is (moved off a doorway if he was in one), kneeling, and fights from there.
  Move up: a line abreast at the place, at a run, and they keep going through a fight until they are there.
  Breach: they stack short of the place, either side; when all are set (or after 12 s) they go through and fan out
  5-8 m past it to both sides, then hold what they took. There are no doors to open in the compound, so a breach is
  a stack and an entry, at any gap: the gate, the hole in the wall, a house door.
- Nobody stops in a doorway: a place with something solid within 1.25 m on both sides (`IsNarrowPlace`) is never
  a formation place, an order place or cover, and a partner who finds himself fighting from one moves on.
- Line of fire: while you aim or shoot, a partner standing within a metre of the line in front of your rifle steps
  out of it (`MakeWay`), and formation places in that line are moved beside it. Walking into a partner makes him
  step aside; and you and your partners pass through each other, so a partner can never block a doorway.
- HUD: "KESTREL  ON YOU / HOLDING / MOVING UP / BREACHING" under the objective with the four keys, and a marker
  where they were sent.
- Tests: `ZSRaid order <0 follow | 1 hold | 2 move up | 3 breach>` gives the order from where the player looks.

### Build 11: the mission's HUD

- `AZSHUD::DrawRaid` (`UI/ZSHUD_Raid.cpp`) now draws, on top of the objective and the radio line:
  - the squad panel under the objective: the standing order, then one row a man (a pip, call sign, a bar for how
    hurt he is, and ON YOU / HOLDING / MOVING / IN CONTACT / IN COVER / RELOADING / DOWN), then the four order keys;
  - call signs over your partners' heads within 45 m, and a marker where a man is down (`zs.Raid.SquadTags` 1);
  - a compass tape across the top (world +X is north) with the objective (amber) and the squad's order (white)
    marked on it;
  - under the tape: UNDETECTED on the approach, COMPOUND ALERTED (loud for five seconds, then small) once the alarm
    is up;
  - a body-camera stamp top right: REC, "KESTREL 1  CAM 04" and a clock that starts at 18:40 local and runs with
    the mission (`zs.Raid.BodyCamOverlay` 1; 0 hides it).
- The squad rows come from `AZSGameState_Raid::Mates` (`FZSRaidMate`), filled five times a second in `TickSquad`.
- From Build 9's review: "man down" is always said (it could be swallowed by the line before it); mission lines
  stay up 5 s before chatter may replace them; the cover search tries its three best spots for one he can walk to
  (FindPathSync, no garbage); a kneeling man's cover is tested from 88 cm; a spot he could not reach in time is
  not picked again; cover is dropped only after two failed checks running; rounds suppress the man 2.8 m behind
  what they hit; one aimed-fire holder steps down per man waiting; partners do not take the leader's crate, duck
  only to reload or when hit, and shoot the man in their face first; the same contact is not called twice;
  "Clear" waits until no one on either side has a man in sight and the leader has stopped shooting; "up high"
  means on a roof or tower.

### Build 12: the briefing from Anchor

- The mission now opens on the commander's briefing (`Raid/ZSRaidIntro.cpp`, `UI/ZSHUD_RaidBriefing.cpp`): three
  pages (SITUATION, MISSION, YOUR TEAM) read out a line at a time beside a map of the compound drawn from the
  compound's own numbers (`AZSRaidCompound::MapShapes`: change it together with the `Building()` calls). ENTER / A
  finishes the page being read out, then turns it; after the last page the mission starts (a fade up from black
  for now; Build 13 puts the drive in here). The player cannot move or shoot during it; ESC still pauses.
- Two new phases in front of the others: `EZSRaidPhase::Briefing` and `Insertion`. The garrison and the squad are
  spawned when they end, as before.
- "Go again" from the end screen skips the briefing (`AZSGameMode_Raid::SkipIntroNextTime`).
- Tests: any launch with a `-ZSAuto...` flag skips the briefing; add `-ZSRaidIntro` to see it, and turn its pages
  with `ZSRaid next` (`ZSRaid next 1` skips the rest). `-ZSRaidNoIntro` skips it without automation.
- From Build 10's review: a refused order no longer wipes the standing one; MOVE UP ends in HOLD once the men are
  there (or after 30 s), and a man who has arrived fights from cover as he sees fit instead of being pulled back
  to his exact place; the place you point at is dropped to the floor and must be somewhere the men can walk to;
  order places are never the far side of a wall; BREACH finds the first doorway or gap on your line of sight
  (sampled every 25 cm on the NavMesh, a gap up to 6.4 m wide, not the middle of a small room) and starts from
  your feet; a man whose order place is in front of your rifle stands beside it while you aim; partners are only
  moved out of your line of fire when you could actually hit them (same floor, nothing between) and a man in
  cover more than 5 m off is left there; a partner standing inside you steps out; no kneel-stand bobbing at a
  halt, no crouching when you slide; the follow goal leads further so a man behind a walking leader does not
  stop and start; cover on HOLD / MOVE UP stays within 7 m of the man's place; the pad's View button is forgotten
  when a menu opens.
- From Build 11's review: call signs over partners follow them every frame (they were stepping five times a
  second); SPOTTED shows from the moment a guard sees you (it said UNDETECTED for the 3.5 s before the alarm); an
  order's answer is never held back by the last radio line; contacts are remembered by man, not by place, so new
  men coming round the same corner are called, and "Clear" resets it; "up high" only when he is above you; a
  partner's status reads IN CONTACT for 3 s after his man ducks instead of flickering; a failed cover check is
  repeated after 0.8 s, and a new cover starts with a clean count; your rounds only keep down men behind what
  they hit if those men are in cover or ducked (not anyone standing behind a wall).

### Build 13: the drive in

- `AZSRaidTruck` (`Raid/ZSRaidTruck.h/.cpp`) is "Mule": the pickup prop (`/Game/ZS_Imported/Props/Cars/SM_Car_Pickup`,
  0.78 scale) driven along a curve of world points. It sits on the dunes (`AZSRaidTerrain::HeightAt` under each
  axle and side), pitches and rolls with them, bounces a little with speed, gets up to speed and brakes to stop
  at the last point. `StartRun(points, speed, bStartMoving)`, `FinishRun()`, `IsStopped()`, `Seat(character, 0..3)`
  / `Unseat(character, feet, yaw)` (a seated man is attached, kneeling, with his movement and collision off).
  A steam effect from the bunker pack stands in for wheel dust (there is no dust effect in the project).
- After the briefing, `AZSGameMode_Raid::BeginInsertion` (`Raid/ZSRaidIntro.cpp`) spawns the truck 228 m down the
  track with the player and the three partners in the bed, and a camera actor the player looks through. Four
  shots: a long lens from beside the track (title card), from the bed over the cab at the compound on the horizon,
  from ahead as it brakes, and from behind the team once they are out. Radio: Mule at 6 s, Anchor at 10.5 s, Mule
  again at the dismount. The truck then turns for home and hides itself; the view blends to the player's own
  camera and the mission starts as before (about 21 s in all).
- ENTER / A skips to the dismount (`SkipInsertion`); in tests `ZSRaid next` does the same during the ride.
- The partners are now spawned by `SpawnSquad()` (the ride needs them before the mission starts) and are held
  still with `AZSRaidSoldier::SetRiding` until `StartMission`.
- HUD: `EZSRaidPhase::Insertion` draws only the letterbox bars, the title card, the radio line and the skip hint.

### Build 14: extraction

- `Raid/ZSRaidExfil.cpp` (`TickExfil`, `SpawnPursuit`, `UpdateOutroCamera`) is the way out, in stages:
  1. **DELTA** when you are 3 m clear of the wall with the Broker confirmed: Mule starts its run to the extraction
     point (322 m, there about 23 s later) and a patrol comes in off the desert.
  2. **The patrol**: `zs.Raid.ExfilPatrol` men (8; 0 = none) in two groups, spawned at the two of four fixed places
     that you cannot see from where you are and that are more than 60 m off. They are "hunters"
     (`AZSRaidSoldier::SetHunter`): told where you are every 4 s while they cannot see you, and they come however
     far it is. They are not part of the 35 and do not count in "guards down".
  3. **Mule is waiting**: the objective becomes GET IN THE TRUCK with the marker on it. Stand within 5.6 m of the
     truck for 1.8 s (MOUNTING UP bar); a squad on HOLD is called to follow.
  4. **EMBER**: you and every partner still up are put in the bed, the truck drives off, a camera on the sand
     watches it go for 5.5 s (bars, the code word, no game panels), then the MISSION COMPLETE screen.
- The objective line shows "MULE 20 S OUT" / "MULE IS WAITING" beside it during the exfil.
- Test command: `ZSRaid exfil` takes the Broker as confirmed and puts you and the team outside the south wall.
- From Build 12's review: an order is judged complete by the game mode against the order's own places (a man could
  be marked "there" from a stale place and end MOVE UP at once); closing the pause menu no longer gives you your
  controls back during the briefing or the ride; the screen is black from the first frame until the briefing (it
  showed the desert for 0.3 s), and behind the pause menu; `-ZSRaidEmpty` skips the intro; partners in front of
  your rifle are found in three dimensions (down a dune, over a low wall); a sidestepped order place never goes
  through a wall; a man far from his ordered place uses the cover near him; the breach search does not start at
  your own feet; the briefing shrinks to fit screens narrower than 16:10; "Clear" also forgets which men were
  called; "man down" is not talked over for 3 s.

### Build 15: the garrison

- `Raid/ZSRaidGarrison.cpp` (`SpawnGarrison`, `TickGarrison`) now places the 35 and runs the alarm. Who does what is
  set on the posts in `AZSRaidCompound::GuardPosts()` (`bGate`, `bTower`, `bReserve`, `Route`, `RouteStart`).
  - **Patrols** (`zs.Raid.Patrols`, 1; 0 = everyone stands at a post): six men walk `PatrolRoutes()`: a pair round
    the south yard, a pair round the north yard (each pair half a lap apart), and one man outside the wall on each
    side.
  - **Tower lookouts** (2, shown as "Sentry"): they see 80 m in a 170 degree arc (a man at a door: 55 m), and when
    it is a lookout who sees the team the alarm goes round in 1.2 s instead of 3.5.
  - **The Broker's own** (10, "Bodyguard", in and round the main house): `zs.Raid.BodyguardToughness` (1.35) times
    a guard's health (135: four or five rifle rounds to the body, still one to the head), better shots (0.42
    against 0.34), and they never leave the house.
  - **The reserve** (4, at the barracks): sent to where the alarm was raised 5 s after it has gone round (no
    further than 5 m outside the wall).
- **The alarm's stages** (`AZSGameState_Raid::AlarmStage`, the word under the compass):
  0 UNDETECTED; 1 SUSPICIOUS (somebody has gone to look; back to 0 after 6 s with nobody looking); 2 SPOTTED;
  3 COMPOUND ALERTED (everyone stands to); 4 LOCKDOWN, when the team is inside the wall or 25 s after the alarm:
  the two gate guards fall back behind the yard wall, the two walkers outside come in to the south yard's round,
  the Broker moves to the far corner of his room, and Anchor says so.
- Test command: `ZSRaid alarm [1]` raises the alarm where you stand (1: as if a tower lookout had seen you).
- From Build 13's review: the squad's formation heading is taken when the mission starts, not while sitting in
  the truck (it was 27 degrees off after every full intro); the truck's path no longer starts and ends at a
  standstill (it surged and crept), and it pulls away straight ahead instead of pivoting on the spot; each change
  of shot tells the renderer it is a cut; riders and the bed camera tick after the truck; a missing truck model
  means no ride instead of men kneeling on air; however the ride ends nobody is left in the truck; the garrison is
  placed on the dismount's cut instead of the first frame of play; the bunker's particles are in the cook list
  (the dust would have been missing from a packaged build); the skip hint goes once the team is out.

### Build 16: the mission's own sounds

- The project has no wind, radio, engine or bullet-crack sound files, so `Raid/ZSRaidAudio.cpp` makes them in
  code: one stereo voice (`USoundWaveProcedural`, 24 kHz) filled on the audio thread from a few numbers the game
  sets each frame. Nothing is loaded from disk and nothing is added to the project's content.
  - **Wind**: filtered noise that rises and falls in gusts; half as loud and duller under a roof; louder in the
    back of the moving truck; quiet behind the briefing and the pause menu. `zs.Raid.WindVolume` (1).
  - **Radio**: every radio line (Anchor, Mule, the team, the code words) opens with a click and a short tone, hisses
    for about as long as the line takes to say, and closes with a burst of static. `zs.Raid.RadioVolume` (1).
    The lines themselves are still text: there are no voice recordings.
  - **Truck engine**: a low four-cylinder note that rises with the truck's speed (27 Hz idling, about 80 at full
    speed), louder near it, panned to the side it is on. `zs.Raid.EngineVolume` (1).
  - **Near misses**: a guard's round that passes within 5.2 m of the camera cracks, louder the closer it went, on
    the side it went by. `zs.Raid.CrackVolume` (1).
  - `zs.Raid.Sound 0` turns all four off. Test command: `ZSRaid sound` logs how much has been made, the loudest
    sample so far, and how many radio lines and near misses there have been.
- Gunfire itself is unchanged: the game's existing open / street / room echo sets already pick "open" in the
  desert and "room" inside the buildings.
- From Build 14's review: the MOUNTING UP bar is now drawn (it was filled but never shown); you have no controls
  during the ride out, whatever the pause menu does, and orders are not read then; guards stop shooting at the
  truck once you are aboard; the patrol no longer uses up the garrison's "five men looking" allowance; with no
  intro a menu opened in the first instant cannot leave you without controls; the screen cannot stay black for
  ever if there is no player; an ordered man who was moved aside out of your line of fire still counts as arrived;
  "in your line of fire" is measured from the line the rounds take in three dimensions; partners drop what they
  were doing as they board; when every patrol place is in view the furthest is used; the last shot keeps following
  the truck behind the debrief and the mission clock stops at boarding; Anchor's "Copy EMBER" is said in the shot;
  the truck stops short of a man standing where it is about to pull up.

### Build 17: men down, your own fire, grenades

- `Raid/ZSRaidCasualty.cpp`.
- **Men down** (`zs.Raid.Revive`, 1; 0 = a partner shot down is dead): a partner whose health runs out falls where
  he was hit and lies wounded (the squad panel shows DOWN and the seconds he has left; a red marker stands over
  him). He has `zs.Raid.BleedOut` seconds (90; the second time down 60% of that). To help him up: stand within
  2.4 m of him for 3 s (HELPING MAKO UP bar; he gets up with half his health), or leave it to the nearest partner,
  who goes to him when nobody is shooting at him, kneels for 4 s and gets him up with 40%. A man can be helped up
  twice; the third time he is shot down he is lost (LOST on the panel). Men still lying wounded when you board the
  truck are carried aboard. Nobody shoots at a man who is down. The mission still only fails when you die.
- **Your own fire** (`zs.Raid.FriendlyFire`, 0.35; 0 = off, 1 = full): your rounds and your grenades hurt your
  partners at that share of their damage (a rifle round takes about 12 of a partner's 320), and the man says so
  ("Check your fire!"). Partners never hurt you or each other; the guards never hurt each other.
- **Grenades**: the existing thrown charge (G / RB, two carried) now works on the raid's men
  (`AZSGameMode_Raid::GrenadeBlast`, called from `AZSGrenade::Explode`): lethal to a guard within about 4 m, less
  further out to 5.5 m, stopped by walls; it raises the alarm. The garrison has `zs.Raid.EnemyGrenades` (3; 0 =
  none) between them: once the alarm is up, if you stay within 3.8 m of one spot for 6 s with a fighting guard
  7-23 m away who has a clear lob, he throws one (no more often than every 16 s). A partner shouts "Grenade!", a
  flashing GRENADE marker shows where it is, and it goes off 2.2 s after it is thrown: at your feet it kills, 3 m
  off it takes about 30.
- Test commands: `ZSRaid down <0-2>` (shoot a partner down; `down <i> 1` helps him up), `ZSRaid goto <0-2>` (stand
  beside a partner), `ZSRaid ff <0-2>` (one of your rounds into a partner), `ZSRaid frag` (the nearest guard, or a
  new one 12 m ahead, lobs a grenade at you), `ZSRaid frag 1` (one of yours goes off 4 m ahead).
- From Build 15's review: no alarm staging once the Broker is confirmed down (Anchor was saying "he is not
  leaving" after JACKPOT, and the exfil patrol showed as SUSPICIOUS); LOCKDOWN waits 6 s at ALERTED so the squad's
  "they know we're here" is not talked over; the reserve is timed off the alarm's own delay, takes post at the
  trouble instead of walking back to bed, and does not use up the "five men looking" allowance; walkers and men
  moving to a post run once the alarm is up; the two walkers who come in from outside are half a lap apart; the
  garrison can only ever be placed once.

### Build 18: the front end - PLAY, the pause menu, the debrief

- **PLAY offers the mission first.** `ZSLevelCatalog` has a new first entry, `EmberTide` ("Operation Ember Tide",
  `/Game/ZS/Maps/L_Raid?game=Raid`, thumbnail `/Game/ZS/UI/Thumbs/T_Map_EmberTide`, shot in the game with `ZSThumb`
  and imported by `import_map_thumbs.py`). The main menu's PLAY card describes it and shows its picture; the map
  table lists it first, above Dead City, Last Light and the Training Yard, which are untouched. Its deploy page says
  what you are taking in and that nothing is at risk (the mission reads the active loadout and writes nothing).
  Nothing else in the menus was restyled.
- **Pause menu in the mission:** RESUME, RESTART MISSION, BACK TO THE BUNKER, QUIT GAME. The two middle ones ask
  twice and cost nothing (`AZSGameMode_Raid::AbandonMission`). A restart skips the briefing and the ride.
- **The debrief** (the end screen, `ZSHUD_Raid.cpp`, fed by `FZSRaidTally` on the game state): result and reason;
  THE MISSION (time on the ground, when you got inside the wall, when the Broker was confirmed, the garrison and the
  patrol down, when the alarm went up, kills by you and by the team); KESTREL (you: hits taken; each partner: home,
  shot down once or twice, carried out, lost; rounds fired and the share on target; men helped up; grenades; your
  fire into your own men); and one line from Anchor that depends on what it cost. ENTER / A back to the bunker,
  R / Y go again.
- **Guns with the over-the-shoulder camera:** checked with a pistol (P9), an SMG with a red dot and suppressor
  (MP7), a scoped rifle (SR-25: the scope picture takes over the screen as in the other modes) and a SCAR-H with a
  holo sight and grip, hip and aimed, as well as the M4 the mission was built with. The mission takes whatever the
  active loadout holds; the gunsmith's attachments show on the gun in the hand.
- **Grenades in the mission:** G / RB now throws in the raid too (it was only allowed in the zombie modes), from
  the hand, not from the camera behind the shoulder; the "none left" message says grenades.
- **Your rifle and your own men:** rounds used to pass through partners. Now a round that hits a partner who is on
  his feet stops in him and takes `zs.Raid.FriendlyFire` of its damage (about 11 of his 320 for an M4 round); with
  the cvar at 0, or a man lying wounded, it passes through as before. No hit marker, no kill credit.
- Test commands: `ZSRaid ff <0-2> 1` (look at a partner and fire real rounds), `ZSRaid debrief` (the tally to the
  log), `ZSRaid restart` and `ZSRaid leave` (the pause menu's two ways out; once a launch), `ZSThrow` (throw one).
  A front-end test: launch `/Game/ZS/Maps/L_Rooftop?game=Bunker` with steps `ZSMenuPick 0` three times (PLAY,
  Operation Ember Tide, DEPLOY NOW).
- From Build 16's review: the made sounds drop to a quarter while the game is paused (the audio thread notices the
  game has stopped talking to it; the game mode does not tick while paused); an order's "there" is no longer
  judged by the places worked out for the order before it (a breach could start with nobody at the door); the roof
  check ignores the truck and wants two readings; the engine's half-speed lope has its own phase (no steady
  offset); Mule stops only for a man who stays in its way, and brakes rather than stops dead.
- From Build 17's review: the three above (rifle rounds, G key, and a dead guard's grenade no longer hitting you
  twice), and: a man lying wounded no longer blocks his partners' fire; a helper gets up and runs to the casualty,
  gives the job back if pinned for six seconds, and cannot help through a floor; "Moving to Mako" is said once;
  LOCKDOWN is called 11 s after the alarm inside the wall (it talked over the reserve's line); SUSPICIOUS no
  longer sticks after the Broker is down; three men lying wounded is not "NOBODY LEFT", and a wounded man's
  marker is on his body.

### Build 19: balance from real-damage runs, ammunition, frame rate

- **What the runs showed.** With real damage (no god mode) the test bot died on the approach in 29 and 32 seconds:
  five hits inside 1.6 to 4.6 seconds from guards 60 m and more away. After this build the same bot reaches the
  compound every time: one run finished the mission (152 s, hit five times in all), one died inside the wall at
  99 s with its ammunition gone (five hits in seven seconds from 13 to 20 m). The bot stands in the open and never
  misses, so it is a measure, not a player: difficulty still needs a person's hands.
- **Lethality is unchanged:** `zs.Raid.EnemyDamage 22` (the fifth hit kills you), `zs.Raid.EnemyHealth 100`.
- **New cvars:**
  - `zs.Raid.RangeFalloff 1.5`: how fast a guard's aim falls away past 15 m (1 = as it was). At 30 m about a third
    of his 15 m chance, at 60 m an eighth, from 75 m the floor (one round in twenty-five before the other rules).
  - `zs.Raid.HitSpacing 1`: the least time between two hits on you, by the shooter's distance: 0.25 s under 15 m,
    0.8 s at 30 m, 1.8 s at 45 m, 3.1 s at 60 m, 4.7 s at 75 m, 6 s past 90 m. 0 = no limit. This is what gives
    you time to do something about being shot at from the wall; up close it changes nothing.
  - `zs.Raid.MinRoundDamage 26`: the least one of your single rounds does to a guard (a hit in the hand at long
    range used to do 13: six rounds). Measured after: 3.4 to 3.6 of your rounds for each man you put down. Not
    applied to shotgun pellets, grenades or the knife.
  - `zs.Raid.BodyguardToughness` default 1.35 -> 1.25 (five rounds at most, with the floor above).
- **Ammunition in the compound.** Two pairs of pale tins on crates: in the west yard by the garage (-2230, 1280)
  and in front of the main house (700, 400). Stand within 2.5 m for two seconds (the bar says TAKING AMMUNITION):
  spare magazines full, grenades back to two. As often as you like. A marker (AMMUNITION) shows within 45 m when
  you have room for any. It is the mission's own code, not the zombie modes' ammo crate (that one counts toward
  contracts, which the mission must not touch). `AZSRaidCompound::AmmoPoints()`, `AZSGameMode_Raid::TickResupply`.
- **Frame rate** (1600x900 window, frame cap off, this machine): 129 to 156 a second through the whole mission,
  136 to 146 with 39 soldiers alive; the worst frames are the first second after the level loads (about 0.85 s,
  once) and one 0.28 s hitch mid-fight. Nothing needed doing. `ZSRaid fps` logs the rate since the last call
  (average, worst frame, soldiers alive); the mission's end logs it for the whole run.
- **The balance line.** At the end of a mission the log has `Raid balance: N of your rounds into the M men you put
  down (x each); you fired ..., ... on target; you were hit ... times; alarm at ..., gate at ...`. While you play
  (not in shipping builds) each hit on you logs who and from how far: `Raid: Guard hits you from 74 m.`
- Test commands: `ZSRaid ammo <0|1>` (to an ammunition point with no grenades), `ZSRaid fps`. The launcher's
  `-MaxFPS 0` takes the frame cap off.
- From Build 18's review: only your rounds count as rounds on target (a grenade or the knife used to); your fire
  into your own men counts once a pull (a shotgun counted every pellet) and one grenade once; an armed CONFIRM
  RESTART is cancelled by Back or by moving off it, like the others; a partner who gives up helping because he is
  pinned is passed over for ten seconds so a free man goes, and being pinned no longer eats the time allowed for
  the run; INSIDE THE WALL is stamped when you are inside the wall, whatever the phase (it read NEVER if the Broker
  died first); "cannot help through a floor" measures from the feet; the debrief's last line no longer says the
  team is bringing you home when nobody is left; an empty loadout's deploy page says the team's rifle and pistol.

### Build 20: the last pass

- **The whole thing in one launch.** A test now goes the way a player does: the bunker, PLAY, Operation Ember
  Tide, DEPLOY NOW, the briefing, the ride, the mission, the debrief:
  `raid_test.ps1 -Name x -Shot 360 -Map '/Game/ZS/Maps/L_Rooftop?game=Bunker' -Extra '-ZSAutoGod -ZSRaidIntro
  -ZSAutoStepsAt=5 -ZSAutoStepsEvery=3 "-ZSAutoSteps=ZSMenuPick+0+1|ZSMenuPick+0+1|ZSMenuPick+0+1|ZSRaid+next+1|ZSRaid+bot+2,ZSRaid+quitwhenover|..."'`.
  (The step list starts again in the new level; the three menu picks there find no menu and say so as warnings.)
- **The test bot fetches ammunition.** With no spare magazines and a third of one in the gun, `ZSRaid bot 2` walks
  to the nearest tins, past whoever is in the way, and gives up after 40 s. Logged: `Raid bot: out of ammunition`.
- **The debrief's last line** is made smaller on a narrow screen instead of running off it.
- From Build 19's review: a guard whose turn to aim it is not now has a floor of 4 in 1000 on his chance, not 2 in
  100 (thirty men firing "in your direction" from the far wall had become the whole of the danger at range, and
  the three-shooter rule counted for nothing there); the mission's frame-rate line starts at the dismount, not at
  the level load; the round flag is taken at the top of `TakeDamage`.
- `zs.Raid.MinRoundDamage` applies to every single-bullet gun, pistols and SMGs included (the rule is three or four
  bullets, not three or four rifle bullets); pellets, grenades and the knife are left alone.

### After build 20: the SEAL front end, pace and gunfire (17 December)

- **The front end:** `AZSFrontEndGameMode` (`Bunker/ZSFrontEndGameMode.*`, alias `FrontEnd`) on `L_Raid`: builds the
  mission's terrain and compound, a staging area at the landing zone (the operator on the locker station, Mako, Brick
  and Doc posed with their rifles, the M1134 armored vehicle or else the truck, ammunition, crates, a generator, four
  shadowless lights) and the
  gunsmith bench out of shot; the mission's made wind at 0.55 (`ZSRaidAudio::StartWindBed`); then the bunker's menus
  open as before. Launch:
  `UnrealEditor.exe Zombieshooter.uproject "/Game/ZS/Maps/L_Raid?game=FrontEnd" -game`. With no map on the command
  line the game opens it too (`GameDefaultMap=/Game/ZS/Maps/L_Raid`, `LocalMapOptions=?game=FrontEnd`). The rooftop
  safe house (`L_Rooftop?game=Bunker`, the editor's start map) sends you to it unless `-ZSWalkHub` is given.
- cvars: `zs.MilitaryFrontEnd` 1 (0 = the zombie game's menus and rooftop; the desert front end then sends you to the
  rooftop - to keep it, put `zs.MilitaryFrontEnd=0` under `[ConsoleVariables]` in `Config/DefaultEngine.ini`),
  `zs.FrontEnd.Yaw` 45 (degrees from north the menu camera looks; -80 = into the dusk with the compound on the
  horizon; read when the front end opens), `zs.FrontEnd.Squad` 1 (0 = the operator alone), `zs.Raid.SealKit` 1
  (Mako, Brick and Doc in the field kit; 0 = their old survivor bodies), `zs.Military.TeamIssue` 1 (the operator shown
  in the team's issue at base until OWN LOOK is picked; `ZSBunkerMenus::WornLook`, used by `AZSStation::RefreshPreview`
  only), `zs.FrontEnd.Vehicle` 1 / `VehicleYaw` -12 / `VehicleF` 2100 / `VehicleR` -380 (the armored vehicle and
  where it stands), `zs.FrontEnd.TeamFill` 14 (candelas on the team), `zs.FrontEnd.DeployHold` 0.6 (seconds the
  deploying card shows before the load), `zs.FrontEnd.Drift` 1 (the menu camera's hand-held drift; 0 = still), `zs.FrontEnd.Sandbags` 1,
  `zs.FrontEnd.BagLines` "230,210,340,460;650,-600,600,-60" (walls F0,R0,F1,R1 in the staging frame: cm forward of
  and right of the operator; ':' and '|' also work, for -dpcvars), `zs.FrontEnd.BagTint` "0.95,0.8,0.6". `zs.MenuSquad` 1 (the SQUAD list on the main menu), `zs.FrontEnd.Drone` 1 (the menu's low drone; the log line
  "Front end sound: ..." twelve seconds in gives its level), `zs.Military.IssueHead` HEAD_HOOD_BLK and
  `zs.Military.IssueFace` FACE_SHEMAGH (the team issue's head and face pieces). The log
  line "Front end: the menu camera is at F .. R .. up .." gives the camera in that frame (F -358 R -30 up 146 today,
  62 degree field of view), for placing things in the shot.
- Going home: `ZSLevelCatalog::OpenBase(Ctx)` opens `BunkerURL()` with its options split off (the raid's end screen
  and pause menu and the survival modes' end of run). Test: `-Extra '-ZSAutoStepsAt=10 -ZSAutoStepsEvery=4
  "-ZSAutoSteps=ZSRaid leave|shot"'` on the mission; the log shows `Game class is 'ZSFrontEndGameMode'`.
- **The armored vehicle:** `Tools/Import/import_m1134.py` (editor closed:
  `UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=<abs path> -unattended -nullrhi`) imports
  `SourceArt/ThirdParty/M1134/m1134 Clean.fbx` and its `textures/textures/*.jpg` (both extracted from
  `Desktop\Zombie Assets\m1134-armored-vehicle-pack-damaged-and-clean-versions-game-ready.zip`) to
  `/Game/ZS_Imported/Props/M1134/SM_M1134` (7.5 m long, 3.8 m tall; OpenGL normals flipped). Both folders are
  git-ignored. Without it the front end parks the pickup.
- Menu drawing (`AZSHUD::DrawPauseMenu`): when `zs.MilitaryFrontEnd` is on, the palette is olive-black panels, cool
  white text, olive-grey rules and a sand signal colour (226, 186, 102); the title, kicker, subtitle and the card's
  words are the SEAL game's; the main menu's first row is drawn as a picture card (its item's `Image`); a page with
  `bTheatreMap` draws the theatre map under its list, marking items with a `MapAt` (latitude, longitude); the
  front end's bottom right has the status line; `AZSHUD::ShowDeployCard` draws the deploying card.
  `ZSBunkerMenus::RankFor(Level)` gives the rank names. The page code is unchanged apart
  from the main menu's items, OPERATIONS (the map table's title and list when the switch is on), the operator page's
  TEAM ISSUE / OWN LOOK tile and the QUARTERMASTER without the loot item.
- **The mission:** `zs.Raid.BodyCam` default 0.475 (was 0.5); `zs.Raid.Pace` 0.9 (speed of you and every soldier;
  read when each is made); `ZSRaidLayout::DropOff` (-16000, 0) (was (-24000, 0)), the truck's route re-laid on the
  track; `zs.Raid.GunVolume` 1.35 (your gun's shot), `zs.Raid.TheirGunVolume` 1.25 (everyone else's),
  `zs.Raid.ShotWeight` 1.3 (your shots' echo, dust and camera jolt), `zs.Raid.ShotBoom` 1 (the made thump and
  rolling echo under every shot and grenade, in `ZSRaidAudio.cpp`; the end-of-mission sound line counts the
  "shots given weight").
- Test commands: front end pictures
  `-Map '/Game/ZS/Maps/L_Raid?game=FrontEnd' -Extra '-ZSAutoStepsAt=7 -ZSAutoStepsEvery=3 "-ZSAutoSteps=shot|ZSMenuPick 0 1|shot"'`
  with `Tools/Test/raid_test.ps1`; a camera direction with `-CVars 'zs.FrontEnd.Yaw=-80'`.

### Hands on every gun, bugs, five additions (17 December, evening)

- **Grip:** the guns' grip bars are in `ZSWeapon_*.cpp`; `AZSWeaponBase::MakeHolds` and `FillBodyHandIK` turn them
  into hand targets, and `FZSBodyAnimProxy::PostBlend` closes the fingers.
  - Settings: `zs.Grip.*` (Wrap, Pad, Loose, Thumb, ThumbSplay 45, OffTrigger, TriggerReach, LeftPalm, RightPalm,
    RightBehind 0, RightAlong 0.72, GuardAngle 60, GuardTilt 25, LeftAlong 0.72, ...).
  - `zs.Grip.Debug 1` draws the bars, targets and palms.
- **Holding:**
  - `zs.Hold.LowReady` sets the long guns' low ready; the default was `4_15_-30_-34_12_-6` (now the low port, below).
  - `zs.LogHeld 1` logs the held gun every second, with its sprint, equip, state and lower blends.
- **Test views:**
  - `zs.CamInspect` 10/11/12 show the nearest partner's hands from the right, left and front; 13/14 show the nearest
    guard's from the right and left.
  - `ZSGunSheet <seconds> <aim 0|1>` gives every gun in turn and takes a picture of each.
- **Mission:** `zs.Raid.Suppression` 1, `zs.Raid.Awareness` 1, `zs.Raid.BreachFlash` 1, `zs.Raid.SirenVolume` 1,
  `zs.Raid.Searchlights` 1.
- **Test commands:**
  - `ZSRaid flash [metres]` sets off the breach's flashbang ahead of you (6 m if not given).
  - `ZSRaid alarm` raises the alarm (siren and searchlights).
  - `ZSRaid order 3` gives the breach order (the flashbang goes in with it).
  - `ZSDie` without `-ZSAutoGod` shows the death camera.

### The twelve-hour pass (18 to 19 December)

What it does for the player is in `Docs/SealMission.md` section 9. Changed defaults: `zs.Raid.Pace` 0.82 (was 0.9);
the camera's overall movement is now `zs.Raid.CameraMotion` 0.72 on top of `zs.Raid.BodyCam` 0.475.

**Scripts** (run with the editor closed, through the Python commandlet: `UnrealEditor-Cmd.exe <project> -run=pythonscript
-script=<path> -unattended -nullrhi -nosplash`):
- `Tools/Import/import_m1134_parts.py`: the owner's M1134 FBX in separate parts (hull, eight wheels) for Mule.
- `Tools/Import/create_raid_hd_materials.py`: the 4K sand, rock and wall materials from FC_CS_Nature.
- `Tools/Import/import_modular_guns.py`: the six bundle guns (AKS-74, AKS-74 Tactical, A15, T21, MP5, UMP45) as
  Blueprint parts lists, written to `Source/Zombieshooter/Private/Weapons/ZSGunModularParts.inl`. A gun's parts can be
  swapped as it is read (the A15's drum for its 30-round magazine).

**Test commands** (`ZSRaid <what> [a] [b] [c]`):
- `ZSRaid gun N`: gives the catalog's gun number N (0 = P9, 1 = M4, 2 = RD704, 3 = MP9, 4 = MP7, 5 = AKS-74,
  6 = AKS-74 Tactical, 7 = MP5, 8 = A15, 9 = UMP45, 10 = T21, then the rest).
- `ZSRaid take`: interacts with what you are looking at, as the key does but without the hold (tests: take a dead
  fighter's rifle or his magazines). It logs what was in reach.
- `ZSRaid civ [A] [B]`: puts one of your rounds into the nearest civilian (tests of the rules of engagement): A 1 = a
  killing round, else a graze; B 1 = stand you beside him first, looking at him.
- `ZSRaid at X Y Z`: stands you at X, Y on the floor at height Z (inside a building, where `ZSWarp` lands on the roof:
  the main house's ground floor is 0, its upper room 355).
- `ZSRaid face Yaw Pitch`: turns your view.

**Camera, pace and handling**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.CameraMotion` | 0.72 | Raid: how much the camera moves at all - head bob, sway, tilt, the kick of each shot, the body cam, hits and landings (1 = as it was; 0.72 = the default, 28% steadier). The lens look (grain, fringing, dark corners) is kept. |
| `zs.Raid.Handling` | 1.2 | Raid: how heavy the guns handle - aiming in, firing out of a sprint and reloading take this many times as long (1 = as the gun's stats say; 1.2 = the default; reloads take half the extra). |
| `zs.Raid.CoverCamPull` | 1.45 | Raid camera: how far the camera stands off in cover, as a share of its usual distance (1.45 of 205 cm = the body against the wall in full view; 1.75 of 162 before round 4). |
| `zs.Cover.BackToWall` | 1 | Cover stance: 1 = side-on with the back to the wall, looking along it (the classic cover-shooter stance); 0 = square to the wall. |
| `zs.Cover.BackAngle` | 32 | Cover: how far the body turns its back to the wall from looking straight along it (degrees; 0 = along the wall, 90 = back flat to it). |
| `zs.Cover.TurnSpeed` | 6 | Cover: how quickly the body turns to face along the wall (higher = snappier; 8 before round 4). |
| `zs.Cover.WallLean` | 9 | Cover: degrees the spine leans into the wall while settled (the shoulder pressed to it). |
| `zs.Raid.CamDist` / `CamSide` / `CamUp` / `CamFOV` | 205 / 52 / 12 / -14 | Round 4, the Division 2 framing: a longer lens (76 degrees at the default 90) from further back, the man the same size on screen (162 / 58 / 6 / -6 before). |
| `zs.Raid.CamLag` | "12 35 20" | Raid camera: it follows the body - lag speed, the most it trails (cm), lag speed while aiming ("22 60 22" before: bolted on). |
| `zs.Raid.CamSprintArm` | 1.04 | Raid camera: distance at a sprint, times the usual (0.9 before: in closer). |
| `zs.Raid.CoverCamTime` | 0.45 | Raid camera: seconds to ease out to the cover place and back, on a critically damped spring (0 = the old exponential). |
| `zs.Move.Weight` | 1 | Mission player: 1 = the weight model (`UZSMovementComponent::CalcVelocity`): speed along the stick rises and falls at set rates and the sideways part bends over time; 0 = the engine model as before. |
| `zs.Move.StartTime` / `SprintBuild` / `StopTime` / `TurnTime` | 0.34 / 0.45 / 0.3 / 0.22 | Weight: seconds from rest to a jog, from a jog to a sprint, from a jog to rest (about 50 cm), and for the sideways push to reach jog speed (before: about 0.1, 0.05 and 0.06 s). |
| `zs.Move.FaceTurn` | "6.5 40" | Mission: the body's turn to the stick while moving - share of the gap a second, plus degrees a second (a sprint 1.3x); "11 60" before. |
| `zs.Move.AimTurn` | 18 | Mission: how quickly the body follows the camera while aiming (24 before: the chest now leads, the hips a beat behind). |
| `zs.Cover.SprintReach` | 380 | Cover: how far ahead (cm) a wall is taken at a run (480 before; below 0 = the component's own value). |
| `zs.Move.Lean` / `LeanMax` / `LeanSpring` | 4.5 / "6 4" / "1.5 0.45" | The body leans into its own acceleration (degrees per 1000 cm/s2; most forward-back and sideways; spring Hz and damping - it rocks back once on a stop). Spine only, before the hand IK; never the camera. 0 = off. |
| `zs.Anim.RunBand` | "130 300" | cm/s where the legs go from the walk cycle to the run cycle ("200 430" before: the jog was a walk/run mix, short quick steps). |
| `zs.Anim.Stops` / `StopFoot` | 1 / 0 | The rifle set's stopping steps (10 clips: four ways and the sprint, each foot), distance-matched to the braking; StopFoot 1 swaps the foot. |
| `zs.Anim.Warp` | 30 | Round 5, the mission's player: the legs' run from the nearest of eight directions, the hips turned up to this many degrees (1.5x at a sprint) toward the real path, the spine turning the chest back onto the aim (`FZSBodyAnimProxy::PostBlendHands`, before the lean and the arms). 0 = the old two-clip blend. |
| `zs.Anim.DirTime` / `DirHyst` | 0.14 / 8 | Warp: seconds the eight-way blend takes to move to a new direction; degrees past the half-way line before it does (no flicker). |
| `zs.Anim.TurnInPlace` / `TurnAt` / `TurnRate` / `TurnSettle` | 1 / "70 100" / 1.2 / "40 1.2" | Turn in place: the feet stay put while the body turns; past the first angle (or the second, at most) he steps round with the rifle set's 90 / 180 turn clips (crouch turns crouched) at this rate; left this far off for this long, he steps round anyway. 0 = he spins on the spot as before. |
| `zs.Move.LookTurn` | "3.5 40" | Mission, standing and not aiming: the body's turn to the camera once it is past 110 degrees (share of the gap a second, degrees a second; "5 60" before). |
| `zs.Anim.Starts` | 1 | The rifle set's start clips from standing (forward, back, left, right, sprint), matched to the ground covered, handed over to the run on the same foot. Not aiming with the stick 60+ degrees off his facing: the 90 / 180 turn-starts, played to how far the body has turned. 0 = off. |
| `zs.Anim.Pivots` / `PivotAngle` | 1 / 120 | The run-turn clips (MovementAnimsetPro's 180 degree turns, each foot) on a reversal past this many degrees at a run, timed to how far the body has turned. 0 = off. |
| `zs.Move.Pivot` | "120 1.7" | The plant: with the stick more than A degrees off the way he goes at a run, he brakes B times as hard as a stop ("120 1" = as before). |
| `zs.Move.StepSmooth` | 0.1 | Stairs, rubble, kerbs: a step the capsule takes in one frame, the body takes over this long (s), and the feet IK plants each foot on the step under it. Slopes are not lagged (only the height the floor's slope does not explain counts). The player only. 0 = the body pops with the capsule (before). |
| `zs.Anim.Crouch8` | 1 | Crouched with the warp on: the rifle set's eight crouch-walk directions (0 = the four). |
| `zs.Move.AimWalk` | 0.86 | Mission: the walk on the sights is this share of the gun's own aiming speed (rifle 0.72 x 0.86 = 0.62 of the jog; 1 = before). |
| `zs.Move.SprintSide` / `SprintBack` | 0.85 / 0 | Mission: the sprint's speed to the side / behind; back 0 = no backward sprint, it falls to the jog (0.9 / 0.65 before). |
| `zs.Anim.MotionLog` | 0 | Tests: log the legs' state (warp, turn, start, pivot) every N seconds ("Motion:" lines). |
| `zs.Dev.Stick` | "0 0" | Tests: hold the move stick at (right, forward) from the camera, as the keys would; "0 0" lets go. |
| `zs.Anim.Bounce` | 0.6 | Round 5, the player moving: the share of the run's up-and-down the chest, head and gun keep (the hips and legs keep all of it, measured from the hips' slow mean height, at most 3.5 cm): a heavier, level carriage. 1 = as the clips. |
| `zs.Anim.CrouchStride` | 1.3 | Round 5, the player crouch walking (with the warp): the strides drawn this much longer by the leg IK and the clip played that much slower, at the same ground speed - about 2.7 steps a second instead of 3.5 at full crouch speed. 1 = as the clips. |
| `zs.Cover.Corner` / `CornerHold` | 0.6 / 0.3 | Cover: at the end of a face, pushing on into it this long (s) takes him round the corner onto the cover's next face on a curve in this long (s), low behind low cover; a thin wall's end stays an edge; the stick held as it was is ignored until let go (no pull-out). 0 = off. |
| `zs.Cover.C2CMarker` | 1 | Cover: settled in cover, a small diamond on the cover the cover button would run him to (and on it while he runs there); the number is its size. 0 = off. |
| `zs.Dev.CoverBox` [1] | - | Tests: two boxes of cover by the player - one ahead with a corner to go round, one 5 m to the right (1 = high). |
| `zs.Dev.Stairs` [rise] [steps] | - | Tests: a flight of steps 1.5 m ahead the way the view faces (default 6 of 17 cm, 30 cm treads), a 2 m landing and steps down the far side. Engine cubes, not saved. |
| `zs.CamInspect` 15 / 16 / 17 | - | Tests: a camera that goes with him at a fixed angle in the world (above and behind / his left / the front, as he faced when it was set), aimed at his hips - the body and legs turn in the frame instead of the frame turning with them. |
| `zs.Roll.Distance` / `Time` / `Steer` / `Recover` | 360 / 1.05 / 40 / 0.8 | The roll: cm carried along the clip's own root curve (the clips cover 362) over its whole length (s), how far the stick bends it (deg/s), and the share after which the stick has him again (before: about 2 m in 0.16 s, the clip playing on for 0.85 s). |
| `zs.Roll.BlendIn` / `BlendOut` / `FOVKick` | 0.16 / 0.32 / 1.5 | The roll's blend into and out of the run (s, smooth-stepped; 0.12 / 0.2 linear before), and how much the view widens (12 before). `zs.Roll.Legacy 1` = the old dash; `zs.Roll.UseClip 0` = a plain ease curve. |
| `zs.Roll.CamDrop` / `CamBack` | 50 / 75 | The roll: cm the camera drops with him and stands back (35 / 45 before; at 20-35 the rolling body left the bottom of the longer round-4 lens). A slide takes 40% / 60%. |
| `zs.Cover.Smooth` | 1 | Cover: 1 = the eased way in (from his own speed to rest on the wall, crouching on the way), a soft push off on the way out, an eased step out round an edge; 0 = the old 900 cm/s and a dead stop. |
| `zs.Cover.EnterSpeed` / `Thump` / `ExitPush` | 430 / 0.35 / 150 | Cover: the slowest pace in (cm/s), how much of the old camera jolt is left on arrival, the push off the wall leaving it (cm/s). |
| `zs.Cover.PeekTime` / `PopSpeed` / `CamRoll` | 0.12 / 8 / 3 | Cover: the step round a high edge on a spring (s), the pop up / lean out speed (12 before), the view's tilt on a peek (8 before). |
| `zs.Cover.TurnEase` / `zs.Anim.CoverBlend` | 0.35 / 0.28 | Cover: the body's turn in and out comes up to speed over this long; the whole pose crossfades into and out of the cover pose over this long (0 = a cut). |
| `zs.Cover.C2CRange` | 1000 | Cover to cover: in cover, the cover button with the camera on another cover this near (cm; along the wall or out from it) runs him there and takes it (round the end of this cover first, if that is the way; a blocked way = no move); otherwise it leaves cover. `ZSCover 3` does it from the console. 0 = off. |
| `zs.Raid.Lefty` | 1 | Raid: swapping to the left shoulder also swaps hands - the gun goes to the left shoulder, held left-handed (0 = right-handed on either shoulder). |
| `zs.Raid.LeftyTime` | 0.3 | Raid: seconds the hand swap takes (the gun dips across the chest). |
| `zs.Raid.LeftyAxis` | 1 | Dev: the body mesh's side-to-side axis for the left-handed mirror (1 = X, 2 = Y, 3 = Z). |

**Picture**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.Grit` | 1 | Raid: the grade's grit - film grain, contrast, a little less colour, warm highlights over cool shadows, sharper detail (0 = the plain grade it had, 1 = the default, 1.5 = heavy). |
| `zs.Raid.Anamorphic` | 1 | Raid: an anamorphic lens - bright lights (the sun, muzzle flashes, headlights, fire) throw a long thin horizontal streak, and lens flares. 0 = the standard bloom. |
| `zs.Raid.Sharpen` | 0.65 | Raid: the tonemapper's sharpening (r.Tonemapper.Sharpen) while the mission runs: crisper texture detail at a distance (the project's default is 0.4). |
| `zs.Raid.HDMaterials` | 1 | Raid: the ground and the mud walls in their 4K versions (FC_CS_Nature's sand, rock and grain) when they have been made. 0 = the first, plainer ones. Read when the mission loads. |
| `zs.Raid.CloseLOD` | 1 | The player's own body is always drawn at its full detail (LOD 0). 0 = the engine picks by distance. |
| `zs.Raid.DetailRange` | 3000 | Raid: fighters closer than this to the camera (cm) are drawn at full detail (LOD 0); the team always is. 0 = the engine picks by distance. |

**Guns: sound and effects**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.Recorded` | 1 | Raid: 1 = gunshots are the owner's WeaponVerse recordings (close, 25, 100 and 300 m, each with its own echo); 0 = the Gun Sounds pack as before. |
| `zs.Raid.RecordedVolume` | 1 | Raid: loudness of the WeaponVerse gunshots (1 = about 2 dB hotter than the older shots they replace). |
| `zs.Raid.SoundDelay` | 1 | Raid: 1 = a far shot's report arrives late, at the speed of sound (0.3 s from 100 m); 0 = at once. |
| `zs.Raid.GunPack` | 1 | Raid: shots, tails, bullet strikes and falling brass from the Gun Sounds pack (0 = the game's own gun sounds). |
| `zs.Raid.GunFX` | 1 | Raid: muzzle flashes, brass and bullet strikes from the Realistic Gun VFX pack (0 = the game's own effects). |
| `zs.Raid.MuzzleScale` | 1 | Raid: size of the pack's muzzle flashes (1 = as made). |
| `zs.Raid.ImpactScale` | 1 | Raid: size of the pack's bullet strikes (1 = as made). |
| `zs.Raid.ImpactAxis` | 0 | Dev: which axis of the pack's strike effects points out of the surface (0 = X, 1 = Z). |
| `zs.Raid.SandImpact` | 0.5 | Raid: size of a round's strike in open sand against the pack's own (which stands taller than a man). Only with `zs.Raid.DustLook` 0. |
| `zs.Raid.DustLook` | 1 | Raid: a round striking the sand or a mud-brick wall throws the pack's brown dirt spurt; its own sand and sandstone strikes are big cream-white puffs that read as cotton at dusk. 0 = the pack's own for each surface. |
| `zs.Raid.ImpactSurface` | (empty) | Raid tests: every bullet strike uses this pack surface (Sand, Dirt, Gravel, Sandstone, Concrete...). With `ZSRaid puff` (five strikes in a row where you aim) to compare them. |
| `zs.Raid.HitVolume` | 1 | Raid: loudness of the pack's bullet strikes (1 = as tuned, 0 = off). |
| `zs.Raid.BrassVolume` | 1 | Raid: loudness of your brass landing (1 = as tuned, 0 = off). |
| `zs.Raid.PackBlood` | 1 | Raid: 1 = blood pools and splatter use the owner's RealisticBlood pack (wet, glossy) when it is installed; 0 = the game's own. |
| `zs.Raid.Pickups` | 0 | Raid: 1 = a dead fighter's rifle can be taken (Interact over it swaps it for the gun in your hands, for this mission only). Round 6: 0 by default - no guns from the battlefield (the owner); a pickup already lying there refuses too. |
| `zs.Ammo.Unlimited` | 1 | Round 6: 1 = every gun's spare ammunition is unlimited (the HUD shows an infinity sign; magazines and reloads stay, for the feel; the ammunition points then only give grenades back, marked GRENADES); 0 = only sidearms, as before. Live. |

**Deaths**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.DeathAnims` | 1 | Raid: 1 = a man shot dead (or down) falls through a death clip picked by where the round came from, then settles; 0 = straight to physics (with a light push). |
| `zs.Raid.DeathSettle` | 1 | Raid: after the death clip, 1 = the body goes limp (physics, no push) to settle on the ground; 0 = it holds the clip's last frame. |

**People**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.Civilians` | 1 | Raid: the village outside the wall and the compound's workers (civilians). 0 = nobody but fighters. |
| `zs.Raid.CivilianHealth` | 60 | Raid: a civilian's health (a rifle round is 30 to 40 of it). |
| `zs.Raid.CheckFires` | 1 | Raid: how many of your rounds may wound a civilian (each one a 'check fire!') before the next ends the operation. A civilian killed by you always ends it. |
| `zs.Raid.MuzzleWarn` | 1 | Seconds your sights may rest on a partner or a civilian (within 30 m) before the team tells you to get your muzzle off him. 0 = never. |
| `zs.Raid.EnemyChatter` | 1 | The garrison's shouts to each other, close by, as subtitles in translation (contact, reloading, grenade, man down, pinned). 0 = off. |
| `zs.Raid.MilitiaKit` | 1 | Raid: 1 = the Sarab Network's fighters wear local clothes on the modular body (face wraps, shemaghs, pouch belts); 0 = the survivor bodies (gas masks, hazmat) they wore before. Read as each one spawns. |
| `zs.Raid.TeamLasers` | 0 | Raid: your partners' rifles show a faint green aiming laser while the gun is up. Off by default: reviews read them as green beams, and a real team's lasers are infrared. 1 = on. |
| `zs.Raid.TeamLaserGlow` | 0.09 | Raid: how bright the partners' aiming lasers are. |

**The compound and the village**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.Dressing` | 1 | Raid: 1 = the buildings get their trim (lintels, sills, window bars, shutters, awnings, air conditioners, lamps, meter boxes), the power line and the washing line; 0 = bare boxes. Read when the compound is built. |
| `zs.Raid.Furnish` | 1 | Raid: 1 = the main house and the outbuildings are furnished (rugs, mattresses, a low table, ammunition crates, racks, the Broker's desk and files); 0 = empty rooms. Read when the compound is built. |
| `zs.Raid.PoleArm` | 0.93 | Raid: height of a power pole's cross-arm, as a share of the pole's height (where the wires hang from). Read when the compound is built. |
| `zs.Raid.Campfire` | 0.6 | Raid: size of the village's fire (the pack's own is a bonfire, which bloomed white at dusk). Read when the compound is built. |

**The vehicle**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.Vehicle` | 1 | Raid: Mule is the M1134 armoured vehicle with turning wheels (1, when its parts are imported) or the pickup (0). |
| `zs.Raid.VehicleLength` | 695 | Raid: the M1134's length in cm (it is drawn to this size whatever the model's units). |
| `zs.Raid.WheelSpin` | 1 | Raid: the vehicle's wheel turning (1 = rolling with the ground, -1 = the other way if a model's axes are flipped, 0 = still). |
| `zs.Raid.WheelTravel` | 11 | Raid: how far (cm) each of the vehicle's wheels rides up and down over the ground under it. |
| `zs.Raid.WheelDust` | 1 | Raid: the dust the armoured vehicle's back wheels throw up as it drives (size; 0 = none). |
| `zs.FrontEnd.VehicleF` | 2100 | SEAL front end: how far behind the operator the armored vehicle stands, cm. |
| `zs.FrontEnd.VehicleR` | -380 | SEAL front end: the armored vehicle's offset to the right of the camera line, cm. |
| `zs.FrontEnd.VehicleYaw` | -12 | SEAL front end: the armored vehicle's turn from the camera's facing, degrees. |

**Later the same night: lethality, checkpoints, flanking, haze**

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.HeadshotKills` | 1 | Raid: 1 = one of your rounds in a fighter's head or neck kills him, whatever the gun (a rifle's headshot did 64 of 100 and left him standing). 0 = the gun's own headshot damage. |
| `zs.Raid.EnemyHealth` | 64 | Raid: a guard's health when he spawns (rifles do 32-34: 64 = two rounds to the body, three to a limb or from a light gun; was 100, three or four). The Broker's bodyguards have a quarter more. |
| `zs.Raid.EnemyDamage` | 26 | Raid: damage of one guard's bullet on the player (100 health: 26 = the fourth hit kills; was 22, the fifth). Lethal both ways: cover matters. |
| `zs.Raid.MinRoundDamage` | 26 | Raid: the least one of the team leader's rounds does to a guard, wherever it lands and however far it has flown (26 of a guard's 64: never more than three rounds). 0 = the gun's own numbers. |
| `zs.Raid.Checkpoints` | 1 | Raid: 1 = each new objective is a checkpoint: go down and you are back there a few seconds later, the team with you, the fight as it stands (the debrief counts it). 0 = going down ends the mission. |
| `zs.Raid.CheckpointGrace` | 3 | Raid: seconds back at a checkpoint in which nothing hurts you (to get into cover), counted from when the picture has faded back in (the shield itself starts 1.6 s earlier, at the revive). A checkpoint is saved only in a quiet moment: nobody has hit you for 4 s, no guard within 9 m, none within 25 m with a clear line to you; until then it waits, up to 60 s. |
| `zs.Raid.Flanking` | 1 | Raid: 1 = once you have stayed put a while, a guard goes round to take you from the side (one at a time; the team warns you which side). 0 = they hold their own cover. |
| `zs.Raid.FlankAfter` | 6 | Raid: seconds you stay within a few metres of one place before a guard goes round your side. |
| `zs.Raid.FlankGap` | 18 | Raid: least seconds between one guard going round your side and the next. |
| `zs.Raid.VolumetricFog` | 1 | Raid: 1 = the haze is volumetric near the camera: the low sun throws shafts through it past the walls, and the compound's lamps glow in it. 0 = the flat haze. Read when the mission loads. |
| `zs.Raid.FogScatter` | 0.4 | Raid: how strongly the volumetric haze throws light forward (0 = evenly every way, 0.9 = a bright glow only looking toward the light). |
| `zs.Raid.FogThickness` | 0.5 | Raid: how thick the volumetric haze is near you, against the distant haze (1 = the same; 0.5 = the default: a room is not filled with it). |
| `zs.Raid.LampHaze` | 1.2 | Raid: how much the compound's lamps light the haze around them (with zs.Raid.VolumetricFog 1; 1 = the engine's own, 0 = none). Read when the compound is built. |
| `zs.Raid.Dust` | 1 | Raid: dust hanging in the air in the main house's rooms, the outbuildings and over the yard (the owner's EasyAtmos pack), catching the lamp light. 0 = none. Read when the compound is built. |
| `zs.Raid.PackDump` | 0 | Dev: log every setting of the pack actors (EasyAtmos) the compound spawns. |

`AZSRaidCompound::SpawnAtmos` places one of the EasyAtmos pack's actors and sets its type ("Dust", "Smoke",
"Local Fog", "Bug Swarm"...) and preset by reflection before its construction script runs; `zs.Raid.PackDump 1`
logs every one of its settings. A test that dies on purpose: `ZSDie` without `-ZSAutoGod` (with a checkpoint taken,
you are back 3.6 s later).

| Setting | Default | What it does |
|---|---|---|
| `zs.Raid.BreachSlowMo` | 0.45 | Raid: how fast the world runs for a moment as the breach flashbang goes off with you at the door (1 = no slow motion). |
| `zs.Raid.BreachSlowMoTime` | 1.8 | Raid: how long (seconds you sit through) the breach slow motion lasts before the world eases back. |
| `zs.Raid.VillageLife` | 1 | Raid: cooking smoke off two of the village's roofs and insects round its fire (EasyAtmos). 0 = none. |
| `zs.Raid.Scatter` | 1 | Raid: what lies about the desert from FC_CS_Nature: stone patches (sunk so a boot goes over them), about 95 waist-high rocks that block movement and can be used as cover, dead branches, and dry poplars by the village. Seeded, so the same desert every time; clear of the track (7 m), the compound, the village, the drop-off and the landing zone. 0 = bare sand, 2 = twice as much. Read when the compound is built. |
| `zs.Raid.LensBoost` | 1.5 | Raid: how much the anamorphic lens boosts the very brightest pixels before spreading them (the engine's Boost Mult, 15 by default). At 15 your own muzzle flash was a white blob with a streak across half the screen. |
| `zs.Raid.OwnFlash` | 0.45 | Raid: your own gun's muzzle flash against everyone else's (1 = the same). A partner's flash within 4.5 m of the camera is also dimmed, to about a third at 1 m. |
| `zs.Raid.MotionBlur` | 0.1 | Raid: motion blur amount (the engine's 0.5 smeared every turn and ghosted One). |
| `zs.Raid.PlayerFill` | 0.3 | Raid: a soft cool fill light by the camera that lights only One and his kit (lighting channel 1), so he is not a black shape against the dusk sky. 0 = off; 1 already turns the cloth grey-white. |
| `zs.Raid.Headlights` | 0 | Raid: Mule's two shadowless headlights (0 = off - a vehicle on a raid runs dark; 0.3 = dim; 1 = full road lights). Three reviews running saw them as a white pool or streak on the sand, even at 0.3. Read when the truck is made. |
| `zs.Raid.PointMan` | 1 | Raid squad, among the buildings: the first man of the file walks point, 2.5 m ahead of you and 1.9 m left (in the frame). While your aim comes within about 30 degrees of him he steps out to the side of it (40 degrees off, 5 m out, or half that when a wall is in the way), not back across it; backing away, he drops behind you. On open ground both flankers do the same. 0 = he walks first in the file behind you. |
| `zs.Raid.SunGlare` | 1.2 | Raid: stops taken off the exposure while you look into the low sun (full within 20 degrees of it, half as much again within 10, none past 45; not while the sun is behind a wall). 0 = off. |
| `zs.Raid.CamWallSlide` | 1 | Raid camera: with a wall at the shoulder (measured over 1.3 m), the camera slides in toward the middle, and back out slowly when there is room, instead of the arm squeezing up against the wall. 0 = off. |
| `zs.Raid.ConfirmCam` | 1 | Raid camera: while you confirm the Broker and take his ledger, the camera eases back and up and looks down on you and the body, with 2:1 letterbox bars. 0 = off (bars too). |
| `zs.Raid.LampLevel` | 0.4 | Raid: the compound's lamps against their first brightness (1 burnt out the wall round each one). Read when the compound is built. |
| `zs.Raid.WhiteTemp` | 5200 | Raid: the camera's white balance in kelvin. 6500 (the engine's daylight) left the low sun's desert maroon and the dunes pink; lower cools the whole picture. Live. |
| `zs.Raid.IndoorFloor` | -7 | Raid: the lowest exposure (EV100) the camera adapts down to: in a dark room it stops opening up there, so the room stays a little dimmer than the yard. The dusk yard sits near -4 to -2 and the lamp-lit rooms near -6; -5 blacked out the Broker's room, -2 or above darkens the yard too. -10 = no limit. Live. |
| `zs.Raid.GroundVariety` | 1 | Raid: how much the desert floor varies: greyer gravel flats, paler crests, darker hollows. 0 = one sand everywhere. Read when the mission loads. |
| `zs.Raid.GroundBright` | 1.7 | Raid: the desert ground's brightness - its sand tint, shifted from red-brown toward khaki as it rises (1 = the material as made). Raise it with `zs.Raid.Exposure`: the eye meters the whole picture, so a brighter ground alone mostly darkens the sky. With exposure 0.2, the ground at your feet measured 77 of 255 (it was 41). Live. |
| `zs.Raid.BrokerSlowMo` | 0.4 | Raid: the world's speed for the beat as the Broker drops with you within 30 m (1 = none); about 0.7 s of real time, then it eases back. Not while the breach's slow motion runs. Live. |
| `zs.Raid.GroundKhaki` | 1 | Raid: how far the desert ground's colour is pulled from red-umber toward khaki (0 = the sand as made). At 1 the ground at your feet went from 92,67,54 to 90,74,57. Live. |
| `zs.Raid.ShowMate` | 6 | Raid squad: when no partner has been in your view (3-15 m off, within 38 degrees of where you look, measured from the camera) for this many seconds while they follow you, the nearest moves up 6.5 m ahead and a little to the left, watching forward, for 6 seconds. Not while you aim or fire, not past a wall or into a doorway. 0 = never. Live. |
| `zs.Raid.DustRate` | 160 | Raid: motes a second in each hanging-dust volume in the compound (the pack's own 1000 read as gold glitter in the lamplight). Read when the compound is built. |
| `zs.Raid.Precompile` | 1 | Raid, run from the editor: compile every gun, strike and grenade effect at load (about 7 s more behind the deploy card) so first contact and the first grenade do not stutter for a quarter of a second. 0 = compile each on first use. A packaged game has them compiled already. |
| `zs.Raid.SquadAbreast` | 1 | Raid squad in open ground: the two flankers walk abreast of you, 3 m out to each side and 3 m ahead (moved aside if they would be in front of your rifle), so the team is in the frame; the third man trails 4 m behind. 0 = the old wedge with everyone behind you. Inside the compound they close up into a file as before. |

`AZSWeaponBase::SeatMagazinesForStill` (the icon studio calls it) puts a borrowed-rig gun's magazines back where its
parts put them and poses a skinned gun with its resting animation. `RigFittedMags`: the magazine fitted to a skinned
gun whose mesh has none (the M4). To re-shoot gun pictures: `ZSCaptureIcons Weapons` on `L_Rooftop` (from Git Bash,
run the launcher with `MSYS_NO_PATHCONV=1` or the map path is rewritten), then `Tools/Import/import_icons.py`.

### Bug-fix round: deaths, feet, posture, HUD (19 December, afternoon)

What it does for the player is in `Docs/SealMission.md` section 10.

**Scripts:**
- `Tools/Blender/make_deaths.py` (Blender 5.3: `blender.exe -b --factory-startup --python Tools/Blender/make_deaths.py`):
  builds the four collapse clips from the rifle idle's first frame and writes FBX files to `Saved/Blender/Deaths`.
  Needs `Saved/Blender/Deaths/Rifle_Idle.fbx`, written by `import_deaths.py export`.
- `Tools/Import/import_deaths.py` (Python commandlet): with `export`, writes the idle FBX for Blender; with no argument,
  imports `A_ZS_Death_*.fbx` onto the UE4 mannequin skeleton in `/Game/ZS_Imported/Animations/Deaths`.

**Test commands:**
- `ZSRaid steep A B C`: stands you on the steepest sand within A m of X B, Y C, facing along the slope (feet tests).
- `ZSRaid duck A`: every guard still standing ducks for A seconds (deaths from a crouch).
- `ZSRaid kill A B` (already there): kills the nearest A guards; B 1 = a head shot.

| Setting | Default | What it does |
|---|---|---|
| `zs.Anim.DeathClip` | -1 | Tests: play this death for every death (0-24, the table in ZSPlayerBodyAnimInstance.cpp; 14-22 are the Blender collapses). -1 = pick by where the round came from. |
| `zs.Anim.FootIK` | 1 | Feet planted on slopes and steps: each leg bends to meet the ground under it, the hips lower for the lower foot (SEAL mission only). 0 = off. |
| `zs.Anim.SprintUpright` | 14 | Degrees the spine comes back up while sprinting (0 = the clip's own, nearly flat over the gun). |

## 1947: tanks, blasts, debris and menu poses (19 to 20 December)

The whole war game (story, map, mission, every setting and test command) is written up in `Docs/War1947.md`. What
this round needs in the editor:

**Imports (each is run once, with the editor closed):**
- **Tanks:**
  1. `Tools/Blender/split_tanks.py` (Blender, `-b --factory-startup --python`) cuts the Meshy Tiger and Sherman into
     a hull and a turret.
  2. `Tools/Import/import_tanks.py` (`-run=pythonscript`) imports them to `/Game/ZS_Imported/Meshy/Tanks`.
- **Menu poses:**
  1. `Tools/Blender/make_menu_poses.py` makes the four relaxed poses.
  2. `Tools/Import/import_menu_poses.py` imports them to `/Game/ZS_Imported/Animations/Menu`.
- **Scorch:** `Tools/Import/create_blast_materials.py` makes `/Game/ZS/Materials/M_ZS_Scorch`.

**Lights:**
- Every light added this round is shadowless, like every other local light here (see GPU hangs).
- The flashes are set against a rifle's 24 cd and a burning house's 100-300 cd:

| Light | Peak |
|---|---|
| Grenade flash | 1,400 cd |
| Shell flash | 3,400 cd |
| Heavy blast flash | 8,750 cd |
| Tank's gun | 2,400 cd |
| Burning tank | 420 cd |
| Fire left by a blast | 85 cd per size |

- The first versions were 10 to 30 times brighter and lit the street and the smoke white from 20 m.

**Settings and test commands:** see `Docs/War1947.md` sections 4 and 5:
- `zs.War.Tanks`, `zs.Tank.*`, `zs.Blast.*`, `zs.War.LooseProps`, `zs.Menu.Hold*`;
- `ZSWar tank`, `ourtank`, `tankfire`, `killtank`, `blast`, `blastnear`, `propview` and `blastprop`.

**Fixed after the code review and the bot runs:**
- **Tanks:**
  - A tank that can't safely shoot its target leaves it for 4 s, picks another and drives on. Before, it stopped and
    stared at the same man for good.
  - Living men in the road step out of it for 4 s (`AZSRaidSoldier::ClearRoadFor`). The hull passes through bodies.
  - Tank shells hitting a tank no longer use the wall effect.
  - A grenade on the far side of a wall no longer hurts a tank.
- **Blast debris:**
  - Thrown stones pass through bodies and don't block rounds.
  - Scorches and fires are only left on ground that stays put.
- **Decals:** helmets and other worn gear take no blood or bullet-hole decals, including gear put on after spawn.
- **Menu:** the crate seat is only placed when the sitting clip is imported and the man has a gun to hold.
- **Crates:** loose crates are not placed inside rubble, sandbags or each other.
- **Gate stage:** it clears with none of theirs within 26 m (was 32 m). Two pillboxes out of sight of the gate held
  it untaken for a whole run. While it isn't clear the squad says where the nearest defender is every 20 s, and the
  test bot goes after him.
- **Test bot:** in the war mission it heads for the landing zone, not the old raid's pickup point in the desert
  (`AZSGameMode_Raid::BotExfilGoal`, overridden by the war mode).
- **NavMesh:** `L_Raid`'s NavMeshBoundsVolume was sized for the desert raid and stopped at X = 7,500 (105 m up the
  street, with nothing at all past about X = 10,500). The plaza, the landing zone, the cathedral and the drop behind
  it had no NavMesh, so nothing could find a way there. The war mode now stretches that volume over the whole town
  at the start (X -18,300 to 21,000, Y +/-16,000) and tells the navigation system. The level itself is unchanged.
  `ZSWar navprobe` maps the street every 5 m (`#` reachable from the gate, `p` partial, `x` no path, `.` no
  NavMesh); `ZSWar navat X` lists what blocks a man across the street X m up.
- **Test commands:** `ZSWar tank` and `tankfire` with no distance use 40 m and 25 m; `killtank` kills whatever its
  armour.

**Look fixes from the frame review** (`eval-war-b32.md` in the shared notes):
- **Skyline:** the Post-Apocalyptic pack's steel-frame high-rises (buildings 8 and 10) are gone. Burnt-out five-storey
  blocks (building 9, at most 1.25 scale) and roofless shells (buildings 1 and 2) stand in their places.
- **Ground:** the war tint is cooler, (0.84, 0.87, 0.95) times the brightness. The soil texture's orange read as
  desert sand in the square.
- **Tank strips:** `zs.Tank.Glow` (0.4) scales the Meshy material's glow. Each tank also dims its strips to 30% as
  the camera comes within 3.5 m, and is back to full at 12 m. Beside the hull in cover they had lit two thirds of the
  screen cyan.
- **Colour fringing:** the body cam's share is now 0.06 per unit, at most 0.15 (it was 0.4, at most 0.9). It split
  every edge at the frame's sides into rainbows.
- **HUD:** objective marker labels have a dark plate behind them, and the quiet squad panel fades to 55% (it was 30%).
- **Test commands:** `ZSWar suns` lists every directional light and sky; `ZSWar ourtank` can now be as close as 5 m.
- **Still open from that review:**
  - Desert hills seen between buildings at the town's edge.
  - A lamp post can sit between the camera and you in cover.
  - Two sun discs in one frame. Only one sun and one sky exist, so it's probably a smearing artifact on a fast turn.
  - Red boot prints on a crate stack. They aren't any of the blood pack's six splats, and the source is unknown.
  - Some rubble pieces look fake: a smooth dome with a wall texture, and a pale green boulder.

## 1947: tank fights, breaches, the sight view, the city's edge, the glass HUD (20 December)

The game side is written up in `Docs/War1947.md` ("Added 20 December", and sections 4 and 5).

**Import (run once, with the editor closed):**
- `Tools/Import/create_rubble_material.py` (`-run=pythonscript`) makes `/Game/ZS/Materials/M_ZS_RubbleWorld`.
  - It is our own material for the Post-Apocalyptic pack's rubble pieces, the blast slabs and the breach heaps.
  - It projects the KitBash3D damaged-brick textures and the pack's concrete from the world on three sides, so it
    ignores each piece's UVs.
  - The KitBash3D materials used before were laid out for the kit's own meshes. On the pack's pieces they came out
    stretched or one flat pale colour.
  - Without this material, `zs.War.RubbleMat 1` falls back to the kit's materials.

**Lights:**
- Every light added this round is shadowless, as before (see GPU hangs).
- The muzzle light takes the gun's colour and goes out when a dead soldier's gun stops ticking.
- Tank cook-offs use the existing blast flashes.

**Code-side notes:**
- **Town root:** `AZSWarTown`'s root component is static.
  - The town's static meshes and HISMs couldn't attach to a movable root. That gave 223-286 "AttachTo ... is not
    static ... Aborting" warnings a run, and the pieces were left loose.
  - Those warnings are now gone.
- **Lamp posts:** `KB3D` lamp posts ignore the camera channel. The shoulder camera hides any thin prop (a post, pole
  or sign) that stands between it and you; its shadow stays (`zs.Raid.ThinFade`).
- **1947 gun sights:** each gun has a sight-view eye of its own (`FZSWeaponStats::SightViewEye`, `bSightScope`), set in
  `AZSWeapon_Collection::InitGun`.
  - These are single meshes, so their sights are solid lumps.
  - On a reflex sight the eye sits just ahead of the lump and the HUD draws the scope.
  - On iron sights the eye sits 14 cm behind the rear notch, past the 5 cm near clip.
- **Frame-rate report:** `ZSRaid fps` now logs the last frame's game-thread, render-thread and GPU times.
- **Deprecated calls replaced:**
  - `ClearIgnoredActors` becomes `ClearIgnoredSourceObjects`;
  - `UFont::CompositeFont` becomes `GetMutableInternalCompositeFont()`;
  - `bUsedWithInstancedStaticMeshes` becomes `GetUsageByFlag`.

  The build has no warnings now.

**Fixed after the code review:**
- **Dying in the sight view:**
  - It left the death camera pinned at the sights and the body headless.
  - `UZSWeaponComponent::DropSightView` now clears it on death.
- **The aim ray:** in the sight view the gun aimed along the shoulder camera's line, about 10° off at 3 m. The eye now
  stays valid while the aim point is worked out.
- **Holding breath:** it works in the sight view on a high-power scope. On every other gun, sprint still leaves the
  sight view.
- **Grenade, shell and rifle-butt hits:** they no longer throw bullet sparks, hit kicks or gun jolts. Only the
  player's rounds and soldiers' rounds count.
- **Tanks:** a tank never fires through one of its own side's tanks. A wreck in the way counts as a wall.
- **Debris cap:** breach slabs now count toward the 140-chunk cap.
- **Smaller fixes:**
  - the hit-kick speed is capped while a soldier is off screen;
  - the coloured flash at size 0 spawns nothing;
  - the tank debug sweep skips zero-length legs.

**Soldier hands (rigged again, 20 December):**
- `Tools/Blender/rig_meshy.py` has a new step, 6b, "the hands".
  - The outline-based fit put each wrist about a palm's length up the sleeve, so the heat weights gave the whole hand
    to one fingertip bone.
  - The new step finds the hand from those first weights: the arm's lowest point and the arm's surface joined up with
    it.
  - It moves the hand and finger bones onto that hand, turned and scaled together, each bone's twist kept.
  - It weights the palm to `hand_*`, each finger to its two nearest joints, and shares the cuff with the forearm.
  - `--hands 0` gives the old result.
- **Re-rig all five soldiers:** `bash Tools/Blender/rig_all_meshy.sh`, about 40 s each.
- **Re-import only the soldiers:** run `Tools/Import/import_meshy.py` with the argument `SK_ZS_`.
  - The project path has a space in it, so give the commandlet a one-line wrapper script that sets
    `sys.argv = ["import_meshy.py", "SK_ZS_"]` and runs the file with `runpy.run_path`.
  - The bounds came out unchanged.
- The bodies play every bone with its own length (`Skeleton` translation retargeting, set in
  `ZSPlayerBodyAnimInstance`). That is why moving the hand bones in Blender moves them in the game.
- Not used: the outline-time hand follow (`--handfollow 1`). It wandered down the thigh or a holster on some bodies.

**Frame rate in tank fights (20 December):**
- **The problem:** the street's navmesh is built at runtime (`RuntimeGeneration=Dynamic`). Every stone a blast threw
  went into the navmesh and came out again. In a 45 s tank fight that was about 51,000 rebuild requests. The tiles
  were rebuilt 13-16 ms a frame, and the fight dropped to 16-36 fps on the game thread.
- **Thrown stones and breach slabs** (`AZSDebrisChunk`) never touch the navmesh now.
- **Loose crates** leave it when physics wakes them, and rejoin it when they come to rest
  (`OnComponentWake` / `OnComponentSleep`).
- **Result:** the same fight runs 54-60 fps (the tests cap at 60), with the game thread at 9-14 ms.
- **Finding what dirties the navmesh:** `log LogNavigationDirtyArea VeryVerbose` lists every object that does.
- **Warm-up:** the war mode loads the blast, breach, fire and tank effects as the mission starts (`ZSBlast::Preload`,
  `AZSWarTank::Preload`), not on the first grenade.
  - In the editor, Niagara systems still compile on first load. A packaged build doesn't compile them.

**Rubble material:** `M_ZS_RubbleWorld`'s top-face dust is darker (it read as snow on the big slabs). Rebuild it with
`Tools/Import/create_rubble_material.py`.

**Fixed after the second code review (20 December):**
- **Scope view (`UpdateScopeHide`):**
  - It now runs after the camera's own head and body hides.
  - When it ends, the body, gloves and gear go back to what the camera wants *now*. It used to restore what was true
    when the scope came up. A long frame could leave the helmet or the body invisible until the next time on the
    sights.
  - It also puts back each part's hidden-shadow flag. Left on, it gave a holstered gun a stray shadow.
  - A gun swap while scoped takes a fresh picture.
- **Objective marker over your own man:** it no longer fades when the body is hidden from the camera. The fade box is
  capped at a fifth of the screen; up close behind the head it used to cover the whole screen.
- **One-mesh iron sights:** the eye uses the *first* sight part (the rear one), as the aim point does.

## 1947: the overnight build chain (20 December, night)

The game side is written up in `Docs/War1947.md` ("Added 20 December, night", and sections 4, 5 and 6). Everything
below is imported to `/Game/ZS_Imported` (git-ignored). Run the commandlets with the editor and the game closed:

```
UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript "-script=<abs path to the script> [args]" -unattended -nullrhi
```

Blender steps run as `blender -b --factory-startup --python <script> -- <args>`.

**Bionic 47 UI kit (menus and HUD):**
- Run `Tools/Import/import_bionic47.py`.
- It imports the pack's plates, frames, icons and crosshairs as UI textures to `/Game/ZS_Imported/Bionic47`.
- Skipped on purpose:
  - the `05_Faction_Badges_and_WW2_Flags` folder (real WWII flags, some with Nazi-era symbols);
  - the layout previews.

**Bionic 47 cars:**
1. `Tools/Blender/prep_bionic_cars.py` (Blender) prepares each car.
   - It converts each of the ten GLBs in `SourceArt/ThirdParty/Bionic47/.../06_Cars_1940s copy/GLB` to
     `Saved/Blender/Bionic47Cars/SM_B47_Car_<Name>/`.
   - That folder gets an FBX with the front at -X, plus the colour, normal and roughness/metallic maps.
   - It also writes `cars.json` with each car's size.
   - Name stems after `--` limit it to those cars.
2. `Tools/Import/import_bionic_cars.py` (commandlet) imports the cars.
   - Each goes to `/Game/ZS_Imported/Bionic47/Cars/<Name>/SM_B47_Car_<Name>`.
   - Each gets a material instance of `M_ZS_MeshyPBR`, Nanite, and a box for collision.
   - In a commandlet `StaticMeshEditorSubsystem` is None, so the script uses `unreal.EditorStaticMeshLibrary`.

**The US fighter:**
1. Prepare it in Blender:

   ```
   prep_meshy_gun.py -- --in Saved/Blender/MeshyIn/PlaneUS/PlaneUS.fbx --name SM_ZS_PlaneUS --length 1100 --tris 150000 --bake 1 --axis x
   ```

   Use `--axis x`: the wingspan is a little longer than the fuselage, and without it the plane is laid along its
   wings.
2. Import it with `Tools/Import/import_meshy.py SM_ZS_PlaneUS`.
3. The town loads the plane as it is built, so the first flight doesn't stall the game while the mesh is readied.
4. The German plane from the same Meshy set (round 4, the air war) carries a swastika, crosses and eagles. They are
   painted out before it is imported:
   1. Unzip `Meshy_AI_German_Dieselpunk_Fighter_Plane` into `Saved/Blender/MeshyIn/PlaneDE/`.
   2. Clone every mark out of all four maps with one plan (Blender 5.3, `-b --factory-startup --python`):

      ```
      Tools/Blender/clean_plane_marks.py -- <in.png> <out.png> <spots.json> <plan.json> [sheet.png]
      ```

      Run it on the colour map first: it picks a source patch for each spot and writes `plan.json`. Then run the
      same plan on the normal, roughness and metal maps. Spots are in 4096-pixel coordinates (36 on this plane).
   3. Look at every cleaned map close up. Then prepare the mesh in `Saved/Blender/MeshyIn/PlaneDEClean/`:

      ```
      prep_meshy_gun.py -- --in Saved/Blender/MeshyIn/PlaneDEClean/PlaneDE.fbx --name SM_ZS_PlaneDE --length 1100 --tris 150000 --bake 1 --axis x
      ```

   4. Import it with `Tools/Import/import_planes.py` (`-run=pythonscript`, editor closed). It goes to
      `/Game/ZS_Imported/Meshy/Planes` with a material instance of `M_ZS_MeshyPBR` with a red glow, and Nanite.
   5. Check the baked normal and AO again: they are baked from the cleaned maps.
   6. If the import is missing, the air war flies the US plane for both sides and logs "Reich MISSING".

**The hero (`SK_ZS_Hero`):**
1. Rig it:

   ```
   rig_meshy.py -- --in <Saved/Blender/MeshyIn/Hero/Hero.fbx> --name SK_ZS_Hero --height 1.83 --bake 1 --weights direct --fingercut 1 --cuffpalm 0.025
   ```

2. Import it with `Tools/Import/import_meshy.py SK_ZS_Hero`.

What `--cuffpalm 0.025` does (20 December):
- A finger's share of each hand vertex fades to the palm over the first 2.5 cm past the wrist line, and is none
  behind it.
- Behind the wrist joint itself (the hand bone's head, along the forearm), no finger weight at all, and the hand's
  own share fades out between 2 and 5 cm up the forearm; both go to the forearm. (The wrist line above comes from the
  old weights and sits up the sleeve of the joint: some 340 vertices a side 3 to 12 cm up the forearm still followed
  the thumb.) About 1000 vertices a side change. A Blender check with the wrist bent 70 degrees and the hand closed:
  the old cuff tore into fins and spikes under the wrist; the new one stays whole.
- What it fixes: the thumb's first bone starts close to the wrist, and the nearest-bone rule gave it some 290 cuff
  vertices a side; when the game closed the hand on a grip, the thumb dragged them out into fins and shards under the
  glove cuff.
- Then import (`import_meshy.py SK_ZS_Hero`) and put the gloves back (`import_clean_textures.py`): the import
  reads the unpainted colour.

What `--fingercut 1` does:
- Each vertex of the skin Meshy moulded between two fingers follows its nearest finger alone.
- The faces joining two fingers past their first joint are cut (160 on the hero).
- What it fixes: when the game curled one finger and left the next straight, the shared skin stretched into a sheet.
- What it doesn't fix: a thin fin can still show beside the trigger finger in close views.
- Tried and dropped: pulling that skin in onto each finger left shards.
- What it needs: the model's fingers re-modelled.

**The Dread Commander:**
- He is rigged with `--rigidcut 0.03`.
- That deletes the faces joining his sword to his coat, which streaked across the screen when he swung.

**Markings painted out:**
1. `Tools/Blender/paint_out_marks.py` writes `<mesh>_BaseColor_Clean.png` beside each texture.
   - The marks it covers: the Tiger's crosses, and the eagle stamps on the G41 (2), the captured G41 (2) and the
     MG42 (2; the second, on the right of the receiver, was found in a close-up on 20 December, 03:10).
   - It also writes `<mesh>_Normal_Clean.png`: the marks are engraved, and their outlines showed in the light from
     the normal map with the colour painted out.
   - Spots, pixels in the 4096 textures (x, y, radius; several circles where one does not cover the shape):
     - MG42: colour and normal (335, 3101, 76), (995, 3683, 76) and the wing tips.
     - G41 normal: (582, 1361) and (500, 2500), about 60 each with side circles; G41B normal: (620, 2219), (2803, 1486).
     - Tiger normal: (258, 2703), (1258, 3846), (1442, 2377), (1515, 3752), (1752, 3368), about 50 each.
   - The source files keep the originals.
2. `Tools/Import/import_clean_textures.py` imports each clean copy (colour and normal) over the texture its material
   uses. The commandlet does not run a `-script=` path with a space in it: run it through a one-line wrapper elsewhere
   (`runpy.run_path(<this file>)`).

**Folded bipods** (`Tools/Blender/fold_bipod.py`): the MG42's and the BAR's bipod legs were modelled hanging open.
1. The script turns every vertex in a box under the barrel about the bipod's hinge, legs level and pointing back at the
   stock, takes the splay out (a straight-line fit per leg) and draws the feet in. The fold blends in over 2.5 cm below
   the cut, so the faces crossing it do not tear into spikes.
2. Numbers used (weapon space, cm, from each gun's `bounds.json` profile and side picture):
   - MG42: `--x0 38.5 --x1 46.5 --zcut 5.0 --px 40.7 --pz 4.0`
   - BAR: `--x0 44.5 --x1 54 --zcut 6.0 --px 46.6 --pz 5.0`
3. The first run keeps the original as `<name>_Unfolded.fbx` and always works from it.
4. Then `Tools/Import/import_meshy.py SM_ZS_MG42 SM_ZS_BAR`, and `import_clean_textures.py` again: the gun import
   re-reads the original textures, the MG42's stamps included.

**Code-side notes:**
- **Gun holds** (`AZSWeaponBase`):
  - `bLeftHoldFromSpec`: a gun whose table gives a `LeftHand` holds its handguard at that point. Before, it went
    38% along for every gun.
  - `bForeGripFixed`: a gun can carry an upright part of its own, `~Housing` on the MP40 (its magazine housing). The
    support hand closes round it as round a fitted vertical grip.
- **The pad's prone:**
  - `IA_ProneHold` is the crouch button (B) with a 0.5 s hold trigger, one-shot.
  - It only lies you down. A press while flat gets you up to a crouch, and holding it on doesn't put you back down.
- **`ZSRaid tp`** turns the body as well as the view, and cuts the camera. Before, the body kept its old facing, so
  `ZSWar tank D` put the tank behind you, and the jump smeared the next frame with motion blur.
- **Test screenshots stall the game:** each 2560x1440 test screenshot costs a 330 ms frame. The log reports it as a
  "Raid hitch" right after "Tracing Screenshot". It is not a game stall.
- **The dodge roll** uses the Dodge Animations pack already in `Content/Dodge_Animations`, so nothing needs importing:
  - `UE4/Animations/Roll/A_Roll_F_L`, `A_Roll_L`, `A_Roll_R` and `A_Roll_B_L`.
  - Their skeleton is the pack's own copy of the UE4 mannequin. The body adds it as a compatible skeleton the first
    time a roll plays, the same way it handles the death clips.
  - The roll layer pins the root bone (`FZSAnimLayerSample::bLockRoot`), so the clip's travel is not added to the
    dash's.
- **Weather** (`AZSRaidTerrain::SetWarWeather`): the war game mode picks dusk, rain, dawn or night from the territory
  before it spawns the terrain, and spawns an `AZSRain` (no lightning) for rain. The front end sets dusk.
- **The test bot** (`ZSRaid bot`): on its way to the ship it only stops for enemies within 15 m. In the last mission
  the drops kept coming, and it stood in the square shooting until the test ran out.
- **The slide** plays UltimateTraversals' `AnimSeq_Traversal_Movement_Run_n_Slide_Start` and `_Loop` (InPlace_Version).
  They are on that pack's own UE4 mannequin skeleton, which is added as compatible like the others.
- **The player's fill light** uses lighting channel 1. Every mesh on the player and on what is attached to him is moved
  onto channels 0 and 1 twice a second, so new gear picks it up.
- **The test bot unsticks itself:** after 2 s without getting anywhere it steps sideways and back for 2.5 s, and logs
  "Raid bot: stuck at ...; stepping round." Our own tank parked across its path to the gate had held it for minutes.
- **Per-gun cheek height:** `FZSWeaponStats::TPCheekUp` (the collection table's `CheekUp`: Thompson 4, Garand 2)
  raises the gun at the cheek weld in third person.
- **Slide extras:** the GunFX low dirt impact (`/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_Low`) is thrown
  up from behind the knees every 0.16 s (`zs.Slide.Dust`). The sand impacts ignore their scale and buried him. The
  rifle is carried up across the chest with the body leaning back (`zs.Slide.Port`).
- **Street fires:** a fire smaller than 1.2 never picks the Pyro pack's rolling fireball (`NS_Fire_FX_System_02`); on
  the bare street it was a glowing orb with nothing under it.
- **The hero's gloves:** `Tools/Blender/paint_gloves.py -- --name SK_ZS_Hero` paints near-black leather over every
  face skinned to the hand and finger bones in his colour texture. It keeps the texture's own shading, and it also
  catches the skin-coloured bleed margins round those pieces, which would otherwise leave a pink rim. It writes
  `Saved/Blender/Meshy/SK_ZS_Hero/SK_ZS_Hero_BaseColor_Clean.png`, and `import_clean_textures.py` puts that in place
  of `/Game/ZS_Imported/Meshy/SK_ZS_Hero/SK_ZS_Hero_BaseColor`. A first try in brown read as dark skin.
- **Each territory its own town** (`AZSWarTown::Seed`): the war game mode adds a number made from the territory's name
  to the seeds of what the mission does not fix: which lots stand, are gutted or are heaps, the cars, the loose props,
  the debris and the skyline. The streets, the square and every objective stay where they are. Alsace keeps seed 0,
  the town as first laid out. The log says "War: the town for <territory>, seed N."
- **Anti-aircraft fire beyond the roofs** (`AZSWarTown::TickFarTracers`, `zs.War.FarTracers`): a burst of 8 to 18
  rounds 200 to 450 m off, climbing at 42 to 72 degrees, drawn by the tracer pool in red-orange. The pool's
  `Fire(..., MinThick)` keeps them at least 14 to 45 cm thick, or they would be thinner than a pixel at that range.
- **Gun-flash light:** the flash is a powder flash with 30% of the side's colour (it was the bolt colour lightened).
  The US blue thrown on the reddish street at every shot came out as a lilac patch round whoever fired.
- **The test bot leaves soldiers it cannot get at:** in the garrison stage, if it has stood within 5 m of the same
  soldier for 8 s without putting him down (inside a wall, up on a roof), it leaves him for a minute and goes for the
  next. It logs "Raid bot: cannot get at the soldier at ...". A whole-mission test had stood for minutes 3 m from one.
- **Searchlights** (`AZSWarTown::BuildSearchlights`, `zs.War.Searchlights`): seven of the engine's cones
  (`/Engine/BasicShapes/Cone`, scaled to 650 m long and 30 m across at the far end) round the town, 250 to 450 m out,
  aimed up over the roofs and swept slowly. They are drawn with `/Game/ZS/Materials/M_ZS_Beam`, made by
  `Tools/Import/create_beam_material.py`: unlit and additive, soft at the edges (fresnel), fading along the beam
  (`SourceZ`/`FarZ`, the mesh's local Z), into walls (depth fade), and when seen end-on (by the angle between the view
  and the beam's axis). Without that last fade a beam aimed at the camera piled up into a glaring blob. Brightness
  follows the weather: night full, dusk 0.3, rain 0.22, dawn none.
- **The standing stance** (`zs.Stance.Narrow`, the body's feet pass): standing still (speed under 25, not crouched,
  lying, sliding or in the air), each foot is brought in to 22 cm from the hips' centre line, measured across the
  hip joints. The hero's rig faces another way from the mannequin, so the first try along X did nothing. Each knee's
  pole moves in with its foot (80%), or the legs bow out. The log reports the first two measurements ("Body: foot N
  is ... cm across from the hips").
- **The test bot when wedged:** the second time it steps round in the same place (within 2 m) it also jumps. The
  fifth time it is put on the next point of its path ("Raid bot: wedged at ...; put on his path"). The test bot
  only: the player never is.
- **Sirens** (`zs.War.Sirens`): the town loads `/Game/ZS/Audio/Distant/dist_siren_1` and `_2` and, at dusk and at
  night, plays one every 70 to 140 s as a 2D sound (0.24 at night, 0.16 at dusk). It logs "War town: a siren across
  the city."
- **Night light** (`ZSRaidTerrain.cpp`, the night entry in `GWarWeathers`, and `ZSWarSmoke.cpp`): at night the sky
  atmosphere's luminance factor is (0.5, 0.44, 0.36), darker and less blue; the haze's inscatter colour is warm
  (0.036, 0.024, 0.016, the same brightness as the cold blue it was); the moon is 0.1 of the dusk sun, not 0.08. The
  smoke's `Lit` colour is a third as bright and warmer at night, and 0.85 in the rain.
- **Flak bursts** (`AZSWarTown::TickFarTracers`): about one round in five (one in three at night) of each
  anti-aircraft stream bursts 45 to 70% of the way along, 1.6 to 2.6 s after it is fired, with the distant salvos'
  `NS_Explosion_Big_2` at a small scale (distance / 90 m, 4 to 9). At night the streams come about twice as often.
- **Aimed hold** (`zs.Aim.Shoulder`, `UZSWeaponComponent::UpdateViewModel`): where a long gun's sight anchor
  (`TPEyeAnchor`) sits from the head bone when aimed, in the body's frame: forward, right, up; each gun's `CheekUp`
  is added to the height. 9 5 3, from 9 7 -3.
- **Stock-wrist hold** (`zs.Grip.StockWrist`, `AZSWeaponBase::MakeHolds`): a grip bar raked flatter than about 40
  degrees from level is a rifle's stock wrist (the Garand, the G41, the captured G41; not the BAR or the pistol grips).
  On it the right hand's palm point goes 3 cm further down the bar, the palm turns about 29 degrees round under it, and
  the fingers lean 26 degrees back from the trigger guard.
- **The MP 40's stamps:** `paint_out_marks.py` with the spots 1661,3500 / 1661,3588 (r 47) and 2898,1240 / 2898,1318
  (r 54), filled whole, on both the colour and normal maps; `import_clean_textures.py` now lists the MP 40.
- **More markings painted out** (`paint_out_marks.py`, then `import_clean_textures.py`, which now lists them): the
  heavy German soldier (`SK_ZS_DE_Heavy`), the German scopes (`SM_ZS_DE2x`, `SM_ZS_DE4x`), the German drone
  (`SM_ZS_DEDrone`) and the German rocket launcher (`SM_ZS_DERocket`), colour and normal maps. The spots were found
  by a scan of each 4096 texture in 1024 px tiles, then checked again after painting.
- **The town kit's flags** (`AZSWarTown::CleanFlags`): `Tools/Blender/clean_kb_flags.py` covers the emblems on a copy
  of the kit's `KB3D_WWT_AtlasFlags_basecolor` and `KB3D_WWT_UniqueFlagsSniper_basecolor` (exported from the editor),
  written to `Saved/Blender/KB3D/`. `Tools/Import/import_kb_flags.py` brings them in as
  `/Game/ZS_Imported/KB3D/T_ZS_KB3D_AtlasFlags_Clean` and `T_ZS_KB3D_UniqueFlagsSniper_Clean`. When the town is
  built, and once more 3 s in, every mesh in the world using `KB3D_WWT_AtlasFlags` or `KB3D_WWT_UniqueFlagsSniper`
  gets a dynamic copy of that material with `base_color` set to the clean texture. The log says "War town: N flags
  and banners given the clean cloth" (13 in Alsace). Nothing in `/Game/worldwartwo` is changed.
- **The test bot off a roof** (`ZSRaidMission.cpp`, `BotHighSince`): war only. More than 2.5 m above
  `AZSRaidTerrain::HeightAt`, with the goal within 1.5 m of the ground and more than 3 m away, and no nearer it by
  1 m for 6 s: it is put on the first navigable point near the ground found 2 to 20 m out, toward the goal first and
  then round. It logs "Raid bot: up N m with no way down".
- **Per-gun cheek offset** (`FGunSpec::CheekFwd` -> `FZSWeaponStats::TPCheekFwd`, added to `zs.Aim.Shoulder`'s
  forward value in `UZSWeaponComponent::UpdateViewModel`): the anchor is the gun's sight, so a gun whose sight sits
  further from its butt needs it further forward, or the butt rides over the shoulder. Garand 7.5, captured G41 5,
  Thompson -2 (its `CheekUp` is now 0.5, was 4). Measure a new gun from its `ZS_GUN_PART` boxes: (reticle X - body
  min X) against the Gewehr 41's 42 cm.
- **MG 42 support hand**: when a gun's spec `LeftHand` is set below the handguard box (Z under its bottom),
  `AZSWeaponBase::MakeHolds` puts the left hand there on a 4.8 x 3.2 cm bar (the folded bipod legs) instead of on
  the handguard. The MG 42's is (28, -4.5, 2.5).
- **Under-fire lens split**: `AZSPlayerCharacter`'s dread/suppression post process set `SceneFringeIntensity` to 1.8
  per unit, which the camera then kept (it takes the larger). Now 0.22 per unit. If rainbow edges come back, look
  for a post process that sets the fringe above about 0.25.
- **Plaza clutter** (`zs.War.PlazaClutter`, `AZSWarTown::PlazaClutter`): a hand-placed list between the drop zone
  and the gate (X -16900 to -12000), kept off the way up the middle (Y -700 to 300). Kit church debris pieces and
  the post-apocalyptic pack's debris and barbed wire are placed without collision; the wagon, barrels
  and crates go through `Place` (solid). Logs "N pieces on the open ground before the gate".
- **Wet rain** (`zs.War.RainWet`): in weather 1 the ground material's `WaterLevel` drops from 1.12 by 0.24 per unit
  (more standing water, a wider wet fringe) and `Ripple` goes from 0.18 to 0.4.
- **Night bursts**: the distant salvo bursts are 0.55 the size at night, and the flak bursts along the far tracer
  streams are scaled by distance / 160 m, 2.5 to 5.5 (was / 90 m, 4 to 9). The smoke columns' lean varies 0.45 to
  1.5 and turns up to 30 degrees off the wind (was 0.65 to 1.35, and 18).
- **Wrist twist** (`zs.Grip.WristTwist`, end of `FZSBodyAnimProxy::PostBlendHands`): the hero's skin at the wrist
  is weighted only to `lowerarm_*` and `hand_*` (the mannequin's twist bones are non-deforming in
  `rig_meshy.py`), so a hand turned far round its forearm from the bind pose wrung the cuff. After the hand and
  finger IK, the hand's twist from its reference-pose rotation about the forearm axis (its own reference offset) is
  measured, that share of it is added to the forearm bone about its length, and the hand's component-space
  transform is put back, so the hand and fingers do not move.
- **Old road** (`ZSWarLayout::OldRoad`, in `Cobbles` and `Rubble`): a paved strip about 9 m wide along Y -150 from
  35 m short of the drop zone to the gate, broken by Perlin noise (30 to 100% paved), with 55% less rubble on it.
  It is only the ground material's mask and a few centimetres of levelling (`WarHeightAt` evens out paving).
- **Hero fill by distance**: `UpdateHeroFill` (every 0.2 s) scales the fill by (camera distance / 260 cm) squared,
  0.04 to 1.44, so the light on the player stays the same when the camera comes in.
- **Night fire and smoke**: in weather 3 the fire lights are 1.4 times brighter (radius is now 1100 + 800 x size
  for all weathers), and `AZSWarSmoke` lights puffs from below: light 0.42 falling to 0.06 up the column, fire
  glow 0.75 over the lowest 30%, 0.15 on plumes that are not fires.
- **Prone spread** (`zs.Prone.Spread`, `FZSBodyAnimProxy`, `LyingW`): settled prone (not getting down or up; half
  while crawling), each foot is moved out across the hips' line to at least that distance, through the leg IK.
- **Contact callouts** past 300 m from the player are dropped (`CalloutContact`).
- **Flip a texture patch** (`Tools/Blender/flip_patch.py`): mirrors one rectangle of a PNG in place (with
  `--normal 1`, also negates the normal map's channel across the flip). Used for the MP 40's left-side lettering:
  `--x0 1595 --y0 3760 --x1 1705 --y1 3945 --axis y` on `SM_ZS_MP40_BaseColor_Clean.png` and `_Normal_Clean.png`
  (the unflipped copies are kept as `*_Clean_preflip.png`), then `import_clean_textures.py`.
- **Night smoke shadow**: `AZSWarSmoke` also sets the puff material's `Shadow` colour, 0.3 of its (0.05, 0.046,
  0.043) at night: the material is unlit, so the night exposure had lifted the dark side to cream.
- **Elbow follow** (`zs.Grip.ElbowFollow`, the arm `Solve` in `PostBlendHands`): the two-bone IK's pole is drawn
  from the clip's elbow (nudged 12 cm down), 0.4 of the way for the right arm and 0.2 for the left, toward the point one forearm length back from the hand along the hold's
  `Fingers` direction (the hand's wrist-to-knuckle axis), where a straight wrist would put the elbow.
- **Gun glow** (`zs.Gun.Glow` 0.1 - at 0.55 it looked the same as 1, far past white, and at 0.2 the Thompson's strip still clipped; `AZSWeaponBase::SetSightGlow`): every glowing material slot of the gun in hand
  gets `GlowStrength` = its own value x this x (1 - 0.82 x the sight view); made on the first call, not only on the
  first look down the sights.
- **Test bot, no nearer** (`AZSGameMode_War::NearestEnemyForBot`): besides leaving a soldier it stood within 5 m of
  for 8 s, the test bot leaves (for a minute) one within 15 m that it got no 1 m nearer to in 12 s - a whole-mission
  test stood minutes 6 m from a soldier behind a crate stack, its navigation path ending where it stood.
- **Test bot watchdog** (`AZSGameMode_Raid::TickBot`, top): playing the mission before the exfil, more than 4 m from
  its goal and no 1.5 m from where it was in 20 s, whatever branch it was in, the test bot is put on the navigation
  mesh 3 to 6 m on toward its goal. A whole-mission test stood against a squad mate at the gate in a branch the
  stuck check never reached.
- **War result line** (`AZSGameMode_War::ApplyWarResult`): names whoever held the territory going in
  (`ZSWar::FResult::bTheirs`); a contract won in Normandy, the United States' own, read "THE REICH IN NORMANDY".
- **Pistol-grip hand height** (`zs.Grip.RightDown` 3.6; 4.2 at first, 2.7 from 06:15; `AZSWeaponBase::MakeHolds`): the right palm's
  centre down the grip bar from its top. At 2.7, with the finger on the trigger, the fist sat over the receiver above an
  empty guard; 2.7 and 3.6 were compared on the Thompson, MP 40 and BAR, and at 3.6 the finger goes into the guard. The Garand's stock-wrist hold adds `3 x zs.Grip.StockWrist` (now 1) to it.
- **Night smoke size** (`zs.War.NightSmokeSize` 2, `AZSWarSmoke::Tick`): at night (weather 3) each puff is drawn
  this much larger and a little thinner, darker (`Light` 0.18 at its base), the fire glow only on the lowest eighth,
  the top fading from 35% of its climb; the night tint is (0.5, 0.38, 0.3) at 0.28 of `zs.War.SmokeLit`.
- **Night fill** (`zs.War.HeroFillNight` 1, `AZSPlayerCharacter::UpdateHeroFill`): the hero's fill light at night,
  of the day's.
- **Squad cuffs** (06:20): `SK_ZS_US_T1`, `T2`, `T4` and `SK_ZS_DE_Heavy` re-rigged as `Tools/Blender/rig_all_meshy.sh`
  does, plus `--cuffpalm 0.025`; joints identical, colour and AO bakes byte-identical, the old normal maps kept.
  `SK_ZS_US_T3` kept its old rig (its flared gauntlet split into shards). The backups are
  `Saved/Blender/Meshy/<name>_bak_0615/`; the rejected T3 rig is `SK_ZS_US_T3_cuffpalm_rejected/`. To redo, re-run
  `Tools/Import/import_meshy.py <names>` and then `import_clean_textures.py` (the German heavy's painted-out crosses).
- **Test bot on a ledge** (`AZSGameMode_Raid::TickBot`): in the war the watchdog finds the navigation mesh on the
  ground under each candidate point (`AZSRaidTerrain::HeightAt`), not round the bot's middle; the off-roof rule acts
  from 1.7 m over the ground (was 2.5 m).
- **Support-hand angles** (06:45, `AZSWeaponBase::MakeHolds`): `zs.Grip.GuardAngle` 45 (was 60) and
  `zs.Grip.GuardTilt` 12 (was 25), picked from side-by-side shots with `zs.Grip.Debug 1` (the green rings are the
  bar each hand closes on). `zs.War.HeroFillNight` 2.
- **MG 42 support hold** (`ZSWeapon_Collection.cpp`, the MG42 spec's second vector): `(16, -4.5, 2.5)`, was 28 cm
  ahead. With `zs.Grip.Debug 1` the hip hold's rings sat under the jacket's front half, beyond the arm's reach.

## 1947: arms, sights, the brief and the war map (20 December, day)

A day round after the owner's note on the hero's right arm ("his elbow is in the sky... his shoulder looks dislocated...
his elbow needs to be inside near his hip, his shoulders down and relaxed"). Before-and-after pictures are made with
fixed, rerunnable steps and kept in `Saved/AB/` (git-ignored; `Saved/AB/INDEX.md` lists them).

### Arms on the gun (`FZSBodyAnimProxy::PostBlendHands`, ZSPlayerBodyAnimInstance.cpp)

- **The elbow hangs** (`zs.Grip.ElbowDown` 0.9, `zs.Grip.ElbowDownL` 0.8): the arm solver's elbow hint is drawn to a
  point half way from the shoulder to the hand, an upper arm's length down, tipped out from straight down by
  `zs.Grip.ElbowAngle` (18 degrees for the firing arm, `zs.Grip.ElbowAngleL` 20 for the support arm; 35 and 25 were tried side by side). With the hand
  low - the gun at the ready or at the hip, 40 cm or more under the shoulder - it blends to
  `zs.Grip.ElbowAngleLow` (10): the elbow at the side. `zs.Grip.ElbowIn` (0) pulls it toward the chest as well.
  Plumb (0 degrees) was tried first: with the hand at the cheek the forearm folded back up past the chest.
- **The shoulders drop** (`zs.Grip.ShoulderDrop` 20; 8 and 14 left the aimed shoulder riding up against the helmet): each collarbone is turned this many degrees down before the arms
  reach for the gun (the left at 0.6 of it), so the shoulders read relaxed, not shrugged. With the gun up at the cheek
  the firing shoulder drops less, `zs.Grip.ShoulderDropAim` (10), blended by the hand's height like the elbow: at the
  full 20 a review of the B pictures saw the butt float over a sunken shoulder (BAR, G41, G41B). 20, 14, 10 and 6 were
  compared on the BAR, G41 and Garand; under 10 the shrug of before comes back.
- **`zs.Grip.ElbowFollow` 0** (was 0.4): the old pull toward where a straight wrist would put the elbow - it was what
  lifted the firing elbow out level with the shoulder. The same two lines serve the player, the squad, the enemies
  and the front end's operator (one anim instance).
- **Fingers that miss the gun** (`zs.Grip.Loose` 65; 30 at first, 48 at midday): curl further, so the support hand closes
  round the fore-end instead of cupping it with the fingers splayed (48 and 65 compared on the Thompson).
- WWII manuals taught a high firing elbow for the standing M1 shot; the owner asked for it down, and it is down.
- **The support hand well out** (`zs.Grip.SupportFwd` "Garand:17 BAR:16 G41:16 G41B:16 Thompson:9 MG42:0,-5"): each 1947 gun's
  listed hold moved this many centimetres along its handguard, after the owner's reference pictures (the left hand
  far out on the handguard, the arm long, its elbow under the gun). 0, the default and 6 more were compared per gun from
  four sides; at 0 the hand was at the back of the handguard, by the receiver. The plain G41 has a listed hold now
  (9, -4.5, 2) like the captured one, so the setting moves it too. Read when the gun is made. A second number after a
  comma (or a slash, in test steps, which split on commas) moves the hand up or down: the MG 42's goes 5 cm down, from
  lying on top of the receiver by the drum to wrapped round its side (as listed, 0/-5 and 4/-8 compared). The MP 40 keeps its
  housing hold.
- **The shooting hand on the grip, the finger on the trigger, always** (the owner, 20 Dec: the right hand on the handle
  by the trigger in every stance, idle, walking, running and aiming, the finger on the trigger): `zs.Grip.TriggerAlways`
  (1, `AZSWeaponBase::FillBodyHandIK`) puts the index on the trigger for the player, the squad, the enemy and the front
  end's soldiers alike; 0 lays it along the receiver until the gun comes up, as before. On the trigger it is hooked
  forward into the guard by `zs.Grip.TriggerHook` (1) to `zs.Grip.TriggerBend` ("18 42 22": its knuckle, middle and
  last joint, degrees from straight). Wrapped round the grip with the other fingers (`TriggerHook` 0, the old way, and
  `zs.Grip.TriggerReach`) its knuckle was already inside the grip, so it took the plain curl and went into the fist; 8
  30 20 was compared and lay along over the guard. The arm reaches the grip in every stance: `zs.Grip.ReachLog` 1 logs
  (twice a second at most) whenever the player's hand ends more than 1.5 cm short of it, with the stance and move. Seven
  guns through idle, aimed up and down, crouched, prone, walking, jogging, sprinting and moving aimed logged it twice,
  1.7 cm on the aimed MG 42; after the change, none. `zs.Grip.Stretch` (1 = off, up to 1.15) would let the arm stretch
  that last bit; it is left off.

### The sight view (tap aim) on 1947 guns (`AZSWeapon_Collection` gun specs)

- **Reflex and frame sights, looked through** (`FZSWeaponStats::bSightWindow`, `zs.Aim.SightWindow` 1; the Garand,
  the MG 42, the Gewehr 41 and the MP 40): the owner, 20 Dec, "we have to be able to actually see through the
  scopes". The guns are one mesh each and a sight's glass is a solid part of it (one material, no slot to clear), so
  the eye goes on the sight's own axis (the reticle's line) `zs.Aim.WindowFwd` (1 cm) ahead of the front of the
  sight's solid lump, `zs.Aim.WindowGun` ("Gun:forward,up"; "MG42:10", past its tall rear sight, whose guard ears filled the window) per gun. The view runs down the gun: the receiver
  ahead of the sight, the handguard, the barrel and the support hand stay in view; nothing is hidden. The HUD
  (`AZSHUD::DrawSightReticle`) draws the sight round the eye: its steel housing round a clear window (a mini reflex's
  rounded window narrowing to its hood on a body and mount, or the Gewehr 41's square open frame on two posts,
  `Stats.SightWindowStyle`), the glass's faint tint, coated rim and sheen, and the reticle in the window, lit once the
  sight is up. `zs.Hud.WindowSize` (1) scales the window. Everything comes up with the eye (the sight alpha).
- **Over the top** (`FZSWeaponStats::bSightOver`, only with `zs.Aim.SightWindow` 0): the eye `zs.Aim.SightBack`
  (20 cm) behind the sight and `zs.Aim.SightUp` (0.2 cm) over its top, the reticle floating over a sight you could not
  see through - what the owner turned down. Before it, the eye was inside the lump with the whole gun hidden.
- **One gun's own height** (`zs.Aim.SightUpGun` "MP40:-2.4"): a further eye height for a named gun. The MP 40's sight
  is an open notch with a ring foresight, and at the plain height the reticle floated over the ring's post.
- **Iron sights**: the eye `zs.Aim.IronBack` (27 cm, was 14) behind the rear sight and `zs.Aim.IronUp` (2.8 cm, was
  1.8) over its top; at 14 the BAR's rear ring filled 40% of the screen, and at 1.8 the Thompson's rear block hid the
  front post.
- **The HUD reticle** (`AZSHUD::DrawSightReticle`): drawn over the sight view on a reflex sight, in the side's
  colour; its style comes from the gun's record (`ZSWarProgress::ReticleFor`, unlocked by gun level) or
  `zs.Hud.Reticle` (0-3, -1 = the gun's own).
- A magnifying scope (the captured G41 with its magnifier, ScopeFOV under 0.65, `Stats.bSightScope`) is a real scope
  view: `zs.Aim.ScopeZoom` (3) times magnification (1.5-5; 0 = the gun's own aiming zoom), the gun and the body hidden
  once the eye is in (`AZSPlayerCharacter::UpdateScopeHide`), and the HUD (`AZSHUD::DrawSightScope`) black round the
  glass with a soft inner shadow, the lit ring, the chevron reticle and its stadia. No machine gun or SMG has one (the
  zoom is refused on a machine gun too).
- **Held aim** (third person): `zs.Raid.CamAimDist` 96, `zs.Raid.CamAimSide` 60, `zs.Raid.CamAimUp` 11 (were 104 /
  54 / 2): the camera further out to the side and up, so the helmet no longer covers the gun and the aim point.

### The front end's hero (`AZSRaidSoldier::UpdateMenuPose`)

- **A hold by the gun** (`zs.Menu.HoldByClass` 1): rifles at port arms (`zs.Menu.HoldPort` "20:2:126:50:-70:-22":
  across the chest, muzzle past the left shoulder, the right hand at the small of the stock, the elbow at the side),
  machine guns at the hip (`zs.Menu.HoldHip` "24:8:104:-4:-24:-6"), the rest at a low ready across the body
  (`zs.Menu.HoldEase` "22:6:120:-24:-58:-38", was "20:14:122:-30:-40:-28" with the elbow out). F:R:U:Pitch:Yaw:Roll
  from his feet and facing; live (set it in the console and he changes).
- **Hero fill into the sun** (`zs.War.HeroFillIntoSun` 8, was 12 until round 4: his back read pale grey-white facing the sun; 1.4 and 4 left him black, compared side by side): the hero's fill light is 1 + this x how squarely the
  camera faces the sun (up to 16), so he is not a black shape when you look into the glare. Only while the sun itself
  is in view (a trace from the camera toward it, 150 m), eased over about a second: up a street with the low sun behind
  the roofs the full boost turned his olive suit chalk white (the whole-mission test, build 17).

### The briefing in the Bionic 47 look (`AZSHUD::DrawWarBriefingB47`, ZSHUD_RaidBriefing.cpp)

Under `zs.Hud.B47`: the pack's war painting drifting behind, darker under the words; the side's emblem and the
operation; the three pages as the pack's tab plates; the page on its riveted dialog panel (body text 1.2, typed out);
at the panel's foot the page in a few lines - WHAT IS AT STAKE (win, lose, lives), OBJECTIVES (numbered as on the
map, from the mission's checklist), ORDERS (the squad keys); the rules as lit chips (one life, 8-15 minutes, their
strength); the way on as a lamp plate (amber while the page is read out, green when it is). The town map is in the
side's lamp-lit frame, inked in sepia and brass, its marks the pack's tokens and markers (the one the page is about
pulses), scanlines and a slow sweep.

### The war map, alive (`zs.WarMap.Table` 1, ZSHUD.cpp, `Page->bWarMap`)

The pack's war-room table round the map (rails, radio, glasses, compass, rolled maps, its lamp over the top edge,
the map set in from the screen's edges so none of it is cut off); each territory's ground in its holder's colour
(the land nearer its mark than any other's, out to 1.15 map units, deeper at its mark and thinning to its edge; only
the borders between territories are drawn, not the outer rims, which drew every territory as a ring),
front lines marching, a token on each territory on the front (infantry, armour, artillery or air; the capitals
armour), a turning capture ring on the one picked, our attack arrow sliding onto it with a battle marker, their last
strike's arrow onto ours, a warm sweep and the lamp's breathing glow. 0 = the plain riveted panel.

### The first map's cover (`AZSWarTown::BuildStreetCover`, `zs.War.StreetCover` 1)

Something to run to every ten metres or so up the street, a side at a time: sandbag walls standing across the street
(they stop fire coming down it), tank traps, crates, carts; two at a time on the market square; nine more across the
open ground from the drop to the gate. Each piece keeps out of anything already standing, out of the shell holes, and
out of a 4.4 m lane down the middle of the street where the tanks drive (a piece that reaches into it is taken away).
0.5 = half as much, 2 = twice.

### The war's rules and the soldier's level

Merged from the day's helper (its notes: `Docs/War1947.md`, "20 Dec round: one life, levels and unlocks"): one life a
mission; a win takes 30% off, a loss gives 30% back, at 100% a loss makes them strike your nearest ground for 30-40%;
levels 1-30 with stat points; unlocks by level instead of the market; gun levels 1-10 with reticles, finishes and
perks; the old save is migrated once and nothing owned is lost. The hooks in this round: the HUD's reticle style
(`ReticleStyleFor`), the debrief's THEY HIT BACK / EXPERIENCE / YOUR GUN rows, the top panel's ONE LIFE, the pause
menu's restart / back-to-base wording (and QUIT GAME counts as leaving), the root card's war level, XP and stat
points, and the barracks hero holding the gun he carries.

### The briefing's objectives with no checklist yet

The MISSION page's objectives box lists the four jobs when the mission's checklist is still empty (the brief can come
up before the game state has filled it): 1 the gate, 2 the flak guns, 3 the garrison and its orbs, 4 the landing zone.

### Test pictures with the game window minimised (`RunTestLine`, ZSPlayerController.cpp)

The test runner's `shot` / `HighResShot` steps are skipped, with a warning, while the game window is under 64 pixels:
minimised, its back buffer is 8 x 8 and copying a 1920 x 1080 picture from it stopped the game (a D3D12 assertion).

### The gunsmith (1947, `ZSWarMenus::OpenGunsmith`, the main menu's GUNSMITH)

After the owner's reference pictures (big modern shooters' gunsmith screens): every gun shown, picked from pictures,
then the gun itself big on screen to turn round, its parts called out.

- **GUNSMITH** (the main menu's fourth row; it was UNLOCKS, which is still on the OUTFITTER page for the helmets and
  rigs): every gun of the war as a picture, four to a row - its level, EQUIPPED or LOCKED (and the level that unlocks
  it) - with the highlighted gun's bars, class, level and record on the left, and the hero behind holding it.
- **Live pictures** (`AZSIconStudio::LivePicture`, the HUD's `live:<gun>:<finish>` images): each tile is the gun in its
  own finish, shot in the level by a studio far above it that leaves the level's lights alone and stays for the level
  (about half a second a gun, the first time it is asked for; nothing is written to disk). The 1947 guns had no
  imported pictures, and these follow the finish picked.
- **The bench** (`OpenGunBench`; any gun, locked ones to look at): the front end's armory bench as a studio
  (`AZSStation::SetStudio`): the gun in the middle of the screen over a dark table, a dark wall behind it, a warm lamp
  and a cool rim light (no shadows). The right stick or the mouse turns it; it sways slowly when left alone. Round it,
  callouts with a line to the part: STOCK, OPTIC, FINISH above; ACTION, MAGAZINE, TRIGGER below (the places come
  from the gun's part list, `AZSWeapon_Collection::PartPoint`). OPTIC and FINISH open their choices; the four perks show
  FITTED or the gun level that fits them, and highlighted, the bars show what each adds (green). Bottom left: gun
  level, experience, PERKS n / 4 and the bars; bottom right: CARRY IT and the highlighted part's words. Left and right
  move round the callouts as well as up and down.
- **The choices** (`OpenGunPart`): tiles beside the gun - the reticles (the camera closes in on the sight) and the
  finishes (each tile the gun in that finish; highlighted, the gun on the bench wears it).
- **Finishes on the 1947 guns** (`AZSWeaponBase::PaintNaniteParts`): these guns are Nanite meshes, and Nanite draws no
  overlay material, so the patterned camos never showed on them. A finish is painted on through the guns' own material
  (M_ZS_MeshyPBR's Tint, Saturation, Contrast, RoughnessScale, MetalScale): WOODLAND olive paint on the steel, WINTER WHITE a
  matt whitewash, RUST burnt orange, GOLD bright polished gilt; the factory finish puts the gun's own values back. The
  barracks hero's gun wears the finish too (it did not), and the mission gun already did (`ZSWarProgress::TuneWeapon`).
- Settings: `zs.Gunsmith.Fill` 1.9 (how big the gun is: smaller = bigger), `zs.Gunsmith.Key` 60 (the lamp, candelas),
  `zs.Gunsmith.Wall` 0.012 (the wall's grey; the table twice it). `zs.Gunsmith.Tall` 0.28: the most of the screen's height the
  gun may take - a tall gun (the MP 40 and its magazine) stands further back so it stays between the callout rows. On
  the optic and finish pages the gun stands 1.85 times further back, between the words and the tiles.
- Test switch: `-ZSGunLevel=N` puts every gun at level N in memory, only with `-ZSNoSave` (like `-ZSWarLevel=N`).

## 1947: back to the market (20 December, evening)

### Loot, the market and implants (`ZSWarMarket`, `AZSWarLoot`, `ZSWarMenus::OpenMarket`)
- **Code**: `Public/War/ZSWarMarket.h` holds the loot table (17 kinds, 5 rarities), the implants (9, up to 3 ranks),
  the merchants' names, the deal of the day, buying and selling. `AZSWarLoot` is the piece on the ground with its
  pillar of light. `AZSGameMode_War` drops loot (`DropLoot`), counts what the hero carries (`CarriedLoot`), and on the
  way out banks it and pays the contract (`ApplyWarResult`), or loses it.
- **The save**: `FZSWarState` gained `Stash`, `Implants`, `LootBanked`, `CreditsEarned`. `ProgressVersion` 2 turns
  everything a profile's level had unlocked into owned gear, once (`ZSWarProgress::MigrateToMarket`). `ZSWarGear::Owns`
  is now "bought (or free)": the Garand is the only free gun.
- **Menus**: main menu > MARKET: the deal of the day, then Magpie's Pawn (sell), Rusty's Guns, the Quartermaster,
  Doc Voss's Clinic. The gunsmith's locked guns show their price and point at Rusty's.
- **Settings**: `zs.Loot.DropChance` 0.34, `zs.Loot.Reach` 190, `zs.Market.DealOff` 0.25, `zs.Loot.Glow` 2.2 (how bright the loot pillars glow; above about 8 the bloom turns every colour white).
- **Tests**: `ZSWar loot N` drops N pieces in front of you. `-ZSWarStash=N` (only with `-ZSNoSave`) fills the stash in
  memory. The test bot detours to loot within 12 m, and gives up on a piece after 15 s.
- **Main menu**: DEPLOY is the first row (the next contract's drop, straight away); then CONTRACTS, MARKET, LEVEL,
  OUTFITTER, GUNSMITH, SQUAD, OPTIONS. DEPLOY is hidden while the President is in danger (his rescue comes first).
- **The deal of the day** is drawn from every priced piece by the contract count, so buying does not move it; if the
  drawn piece is already yours there is no deal that day. **A new war with the same soldier** keeps implants, the
  stash and his record as well as his level, guns and gear.

### One carry for everyone (`zs.Hold.LowReady`, `zs.Hold.Sprint`)
- `zs.Hold.Sprint` (new) is the long guns' sprint carry, six numbers like `zs.Hold.LowReady` (forward, right, up from
  the head; pitch, yaw, roll).
- The squad and the Reich's soldiers (`AZSRaidSoldier::UpdateGunAndAnim`) now read both settings too, so one change
  of the carry moves every man; before, they had their own fixed numbers.
- **The defaults are now the period low port** (from the research note gun-holds-research-2): `zs.Hold.LowReady`
  `12_9_-46_4_-15_-5` and `zs.Hold.Sprint` `16_8_-44_0_-20_-10` - the gun level across the belt, butt by the right hip,
  muzzle to the left, both elbows at the ribs, the right hand on the grip. Of five candidates (A the old muzzle-down low
  ready, B-E port at different heights) D left the shooting hand short of the grip 5 times in 30 shots (each a single
  frame at a gun switch) against 127 for B (too low, at the thigh) and 29 for E; pictures in `Saved/AB/sheets/`.
- **16:40, F replaces D** (a Fable review of the D pictures against the same research: D still hung the gun at the
  crotch 20-30 cm ahead, arms nearly straight, a tray carry; sprinting a wheelbarrow push; crouched the gun at the shin):
  `zs.Hold.LowReady` `4_12_-36_8_-25_-5` (8 cm back, 10 up, more muzzle-up and across), `zs.Hold.Sprint`
  `6_12_-34_10_-30_-10`, and two new settings: `zs.Hold.Crouch` `-8_0_12` (added to the low ready as he crouches, not
  aimed: above the raised thigh) and `zs.Grip.LeftBack` 10 (the left hand 10 cm back along the handguard, so the aimed
  left arm bends under the gun; the MG 42's bipod hold is left alone). Reach misses in the 46-shot A/B: F 2 (both a
  single frame at a Thompson switch). Sheets `AB_carry_D_vs_F.jpg`, `F_sprint_aim_crouch.jpg`.

### The QA pass (20 December, evening)
Four read-only review agents (the code of the war mission, the player and pause, the front end, the market) and one
that read every test log; each finding checked in the code before it was fixed.
- **Mission** (`AZSGameMode_War`): `SetStage` does nothing once the mission is over (the last flak gun's blast could kill
  the hero and the next stage restarted the lost mission). `BeginInsertion` no longer spawns the garrison for Defend.
  `TickDrops`: a rider shot on the way down falls the rest in 0.8 s and is not `Landed` (no capsule left standing);
  `NotifySoldierDied` drops his orb and loot at the drop's `Feet`. `ApplyWarResult` calls `UpdateChecklist` first.
  `MakeVerdict`: a Defend loss says who fell. `Finish` destroys the loot still lying and takes the pawn's input.
  `ForfeitMission` in stage 4 (the lift) settles a win quietly (it also runs from `EndPlay`).
- **Loot** (`AZSWarLoot`): a second, wider nav projection (7 m) when the first (2.5 m) finds nothing; the flak gun's
  drop comes after the gun is tipped, 4.5 m off.
- **Player** (`AZSPlayerCharacter::DisableInput`): also lets go of the trigger, the aim, the breath, sprint and a
  hold-mode crouch. (Only a crouch key really down - `UZSMovementComponent::bCrouchHeld` - so a man in low cover or
  prone is not stood up for a frame on RESUME; found by a second review.) `AZSPlayerController::ApplyMenuInputMode` flushes the pressed keys when the last menu closes and
  keeps the input off during the war's lift (`AZSGameMode_War::IsLifting`). The breath key no longer becomes a sprint on
  a dead man.
- **Front end**: BACK keeps the highlight on the same row by label (`ZSRefreshKeepingFocus`); START OVER asks first
  (BACK under the cursor); ARMOUR shows `ZSWarMarket::TotalArmour` (gear + DERMAL PLATING); the hero's own tier (SQUAD)
  now adds 15% health a tier above the first (`ZSWarMarket::ApplyToHealth`); the soldier card's third column is CREDITS;
  Berlin's map row says one win ends the war.
- **Save**: `UZSProfileSubsystem::Save` also stays read-only for any `-ZSWar...` test switch, not only `-ZSAuto...` and
  `-ZSNoSave`.
- **Performance and sound**: the soldiers' carry settings are parsed once, not every frame (`ZSReadHold`); the
  Garand's suppressed shot maps to the SKS recording; the spent case's sound waits on a timer (StartTime skipped into the
  sound instead). Hitch lines print the mission clock.
- **Camera**: `AZSWarTown::PlaceMesh` gives decorative props of 70 cm radius or more (`zs.War.PropCamera`) a
  camera-only collision.
- **Not fixed** (test-only or minor): the NavMesh probe line still checks the SEAL map's extraction point in the war;
  "ZSRaid spawn" still gives the SEAL kit; dead pages from the level-unlock days (OpenUnlocks, OpenArmoury,
  OpenSides) are still in ZSWarMenus.cpp, unreachable.
- **Fixed at 17:40**: the drop confirm page builds its rows in `Refresh`, so its ARMOUR figure is the new one after
  OUTFITTER FIRST; a squad tier-up at the market calls `AZSFrontEndGameMode::RefreshWarSquad`, which re-spawns that
  posed man on the sand (`SpawnSquadMan(Slot)`, same place, pose and seat) in his new body.
- **Fixed at 17:45**: the Dread Commander's kill now counts in the debrief's DOWN IN ALL (you / the squad) as well as the
  war's total (`AZSGameMode_War::LeaderDown`; Berlin read 74 against 75); `zs.Grip.LeftBack` slides the left hand back
  along the handguard, not straight back in X (the same on a level handguard; on a sloped one the hand stays on it).
- **Berlin, the last mission, played through by the test bot** (god mode, `-ZSWarMission=Final -ZSWarTerritory=Berlin`):
  the gate, the flak, the Dread Commander on the square killed by the player, the landing zone, the lift - WON in 560 s,
  "BERLIN IS TAKEN", "The war is won" on the debrief, 18 pieces $5,610 banked; 0 log errors.
  On the last build (17:52) both again: Alsace WON (72 kills, war and debrief agree), Berlin WON (87 kills: 70 / 17);
  0 log errors.

### The war ground and the texture audit (20 December)
- `M_ZS_CityGroundHD` (`/Game/ZS_Imported/Materials/`, made by `Tools/Import/create_city_ground_hd.py` with the editor
  commandlet: `UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=<absolute path> -unattended -nullrhi`)
  replaces `M_ZS_CityGround` on the war ground: the mud keeps its fine tile at every distance (the old one faded into a
  7.6x magnified copy from 20 m), two soil layers against the repetition, broad light/dark patches, a detail layer at
  your feet. It only reads the pack textures. `zs.War.GroundHD 0` (read at mission load) brings back the old material;
  `zs.War.GroundMacro` 0.3, `zs.War.GroundDetail` 0.6, `zs.War.GroundLayerTone` 0.9 are live.
- `zs.TexAudit [radius m = 60] [rows = 60]` (dev builds): logs the streaming pool, the components near you with their
  largest texture (resident mips, LODBias, texels per metre) and every texture in use, those held below full size first.
- What it found: the streamer is not short (about 450 of 6000 MB). The KitBash3D WW2 and FC_CS_Nature textures are 4096
  but carry **LODBias 1 in their own assets**, so the game shows them at 2048; `r.Streaming.UseAllMips 1` does not lift
  that (tried 20 Dec). Lifting it means editing the pack's assets: not done, the owner's call. The Post-Apocalyptic
  pack's gutted shells have about 42 texels/m (one 4K atlas over a 47 m building): soft up close.

### Round 4: scopes, recoil and blood (20 December, evening)
- **Scope** (`AZSHUD::DrawSightScope`, ZSHUD.cpp, `zs.Hud.ScopeLook` 1): the captured G41's x3 is drawn as a real glass -
  the German post reticle (Absehen 1: a thick post up to a fine point, two heavy side bars), its tip lit in the gun's
  colour, the lens's faint cool tint, a smooth vignette, a blue-amber fringe on the edge, glare on the upper left, the
  eye-relief shadow, a dull steel eyepiece lip. All drawn as vertex-coloured triangles (`ZSSight::FTris`) with soft,
  anti-aliased edges at the screen's own resolution. The picture in the glass is the game's own view (no render target;
  screen percentage 100) sharpened while the eye is on the sights (`zs.Aim.SightSharpen`); the body cam's film grain
  drops to 15% on the sights (one line in `UZSCameraComponent::GetCameraView`).
- **The sight moves with the gun** (`ZSSight::Step`, `zs.Hud.SightKick`): a damped spring kicked by each round (by the
  gun's `VisualKickPitch` / `VisualKickBack`) plus the breath (still when the breath is held) and the walk. The scope's
  tube and the reflex sights' housing ride it; the reticle stays on the point of aim. Reflex reticles are anti-aliased too.
- **Recoil** (`AZSWeapon_Collection::InitGun`, `zs.Gun.Feel`): a table per 1947 gun - first-shot and follow-up pitch,
  climb, drift, random yaw, sight-view scale, recovery speed and share, visual kick. The aim's return eases
  (`UZSWeaponComponent::UpdateRecoil`).
- **Barrel smoke and impacts**: `zs.Gun.BarrelSmoke` (a wisp off a hot muzzle after a long burst);
  `zs.Gun.ImpactExtras` (grit and haze off brick and earth, sparks off metal, splinters off wood) on top of the GunFX
  pack's strike (`UZSBloodSubsystem::SpawnImpact`).
- **Blood** (`UZSBloodSubsystem::SpawnRichHit` / `TickVictims`, `zs.Blood.Rich` 1, the mission only): the player's
  round tells the blood the bone, damage and a head shot (`NoteRound`, one hook in `TraceBullet`). Pack sprays from
  `/Game/RealisticBlood/Hit` and `/Burst` (NS_BulletHit_Low/Med/High, NS_BloodBurst on head shots); exit splatter from the
  owner's `/Game/blooddecals/M_blood_1..20` (and the pack's splatters) on the wall / ground behind, stretched by the
  angle; drops under him; a wound on his body and clothes via `/Game/ZS/Materials/M_ZS_BloodOverlay` (8 slots, the
  zombies' overlay); a drip trail while he bleeds; a pool (`RealisticBlood` puddles) spreading under the body over
  `zs.Blood.PoolTime`. Reich soldiers: oil mixed in (runtime instances of `MI_ZS_BloodSplat` / `MI_ZS_BloodPool`, no new
  assets) and sparks. Pooled: decals `zs.Blood.MaxDecals` (280), sprays `zs.Blood.SprayRate` (16 a second), victims
  64. `zs.Blood.Gallery 1` lays every decal on the ground for a look.
- **Exit spatter on open ground**: when nothing stands within reach behind the man, the spatter falls to the ground a
  step or two behind him instead of being lost.
- **Brass** (`UZSWeaponComponent::EjectCasing`, with `zs.Gun.Feel`): down the sights the casing leaves low and to the
  right, off the sight picture, instead of rising through the window in front of the eye; the MG 42 throws it down.
- **Pools** (`zs.Blood.PoolLook`, live): the pack puddles are run as dynamic instances (nothing saved), so their shine,
  darkness and refraction can be scaled. Default `0.5_1.5_1` (redder, less sheen).
- **The gun's kick spring** (`SpringStep`, ZSWeaponComponent.cpp) now steps at most 1/60 s at a time: one long frame
  (a hitch) used to blow it up and fling the gun across the sight picture in a long MG 42 burst.
- **Tests**: `zs.Gun.TestBurst S` holds the trigger S seconds; with `zs.Gun.TestAim` 1 / 2 it holds the aim on the
  nearest live enemy's chest / head (within 30 m), with 0 it logs how far the burst walked the aim and where it sits
  0.8 s later ("Test burst: ..."). `zs.Blood.Log 1` logs every hit, pool and trail drip. Settings rows: Docs/War1947.md.
- No new assets were written; nothing in the packs was changed.

### Round 5: the owner's 3D scopes, a real picture in the glass, iron sights lined up (20-21 December, night)
- **The scopes are parts now** (`MountOptic` in ZSWeapon_Collection.cpp, `zs.Optic.Mount`): the owner's Meshy scopes
  (`/Game/ZS_Imported/Meshy/Props/SM_ZS_US4x`, `SM_ZS_DE4x`, `SM_ZS_US2x`, `SM_ZS_DE2x`) sit on the gun as their own
  part (`Optic_<Id>`, no camo) on a body with its moulded-in sight cut off
  (`/Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_BodyBare`: G41B, G41, Garand). Defaults: the G41B wears the US
  4x, the G41 the Reich 4x, the Garand the US 2x. The scope's glass centres, radii and feet were measured in Blender
  (`Tools/Blender/optic_mount_prep.py -- measure`, `Saved/Blender/Meshy/<scope>/optic.json`); the bodies were cut with
  the same script (`-- cut`) and imported with `Tools/Import/import_optic_mounts.py`. The prep took each scope's slim end
  for a muzzle: the US 4x, Reich 4x and Reich 2x are mounted turned round; the US 2x's eyepiece is its big flared end.
  The hold is not touched (the sight point / cheek weld stays where the old sight's was).
- **Through the lens** (`AZSHUD::DrawOpticPIP`, `zs.Optic.PIP` 1): the sight view puts the eye `zs.Optic.EyeRelief`
  behind the eyepiece (0: each scope's own, so its glass is about 640 px across at 1080p). A scene capture owned by the HUD (made on first use, rendered by hand only while the eye is on
  the glass, `zs.Optic.PIPRes` square) looks from the eye along the aim with the field of view that makes the picture the
  scope's power times the plain view, and the HUD draws it into the eyepiece's glass where it projects this frame - so
  the glass kicks and sways with the scope; the picture follows a share of the gun's quick movement off the aim
  (`zs.Optic.PictureKick`: a shot throws the sight picture and it settles back onto the mark). The view round it closes only a little (`zs.Optic.ViewZoom`) and darkens
  (`zs.Optic.OuterDim`); the look slows by `zs.Optic.Look` / power. The picture opens out of black as the eye comes on,
  a black crescent comes in when the front glass sits off the eyepiece's middle (kick, sway, a fast turn), then the
  eyepiece's housing shaded dark and soft (`zs.Optic.RimShade`; it is out of focus to an eye on the glass), the
  vignette, coated rim, glare and the reticle (US: a fine cross with heavy outer posts, a lit blue centre and three range
  ticks; Reich: the post with a red tip). `zs.Optic.PIP 0` (read when the gun is made) = the round-4 full-screen scope at
  the mounted scope's power, the gun hidden.
- **What the picture costs, and the cheap picture** (1080p, `t.MaxFPS 60`, `zs.Optic.Log 1`, the G41 + Reich 4x
  from the same spot, test g5_optic3): off the glass GPU 10.4-11.2 ms, render thread 8.3-8.7 ms. The full picture
  (`zs.Optic.PIPLite 0`, every frame) GPU 15.7-16.2, render 16.5-17.5 (58 fps) - over a 60 fps frame. It is the second
  view's fixed work, not its size (`PIPRes` 448 or 512 saved 0.3 ms). Now:
  `zs.Optic.PIPLite 1` drops what a small magnified picture does not show (Lumen GI and reflections - screen-space ones
  instead - volumetric fog, AO, contact and capsule shadows, bloom, local exposure, grass; level of detail x2) and
  `zs.Optic.PIPEvery 2` renders the picture every other frame (and at once when the eye comes back onto the glass; the
  glass itself follows the gun every frame), and `zs.Optic.PIPShadows 0` leaves out the picture's own shadows (about
  3 ms of GPU; the ground in the glass is sunlit throughout - the dark eyepiece ring hides the seam). Confirmed in
  g5_optic4 from the same spot: frames alternate GPU 10.6-11.2 / 12.8-13.6 ms (mean about 11.9) and render thread
  7.9-8.1 / 10.4-11.1 ms (mean about 9.4), against 10.5-10.9 and 8.0-8.7 off the glass. With the shadows
  (`PIPShadows 1`): GPU 10.7-11.2 / 14.7-16.5, render 7.7-8.9 / 11.3-12.8 - a picture frame near 16.7 ms. Main 01:25: `PIPShadows` defaults to 1, because without its shadows the glass showed a flat-lit ground and a tank in black speckle (g5_optic4 picture 2).
  `zs.Optic.PIPEvery 1` = the picture every frame (lite with shadows: GPU 15.2-15.8, render 11-12). The overlay
  (`zs.Optic.PIP 0`, GPU 10.2-11.1, render 7.5-9.3) is one CVar away. At 2560x1440 the main view costs more; the
  picture's share does not grow (it is 640 px whatever the screen).
- **The eye rides the kick** (`zs.Optic.EyeRide` 0.75, UpdateViewModel): in a mounted scope the head moves back with the
  stock by this share of a shot's kick, so the eyepiece no longer swells toward the eye on every shot.
- **Breath, sway and the eye coming on** (`UZSWeaponComponent::CanHoldBreath`, `UpdateAimSway`, `UpdateADS`): the eye in a
  mounted scope counts as a scope - the sprint key holds the breath, the sway is the scope's, plus a resting drift
  (`zs.Optic.Sway`, a few pixels each way at x4; the held breath takes it to a tenth). The sight view comes on a little
  slower the higher the power (`zs.Optic.InTime`). Hit markers sit on the scope's reticle (`GetAimScreenPoint`).
- **HUD over the glass** (`zs.Hud.GlassClear`): the compass and its word step aside while a sight's glass or window is
  up under them (ZSHUD_Raid.cpp, DrawRaid). The tank focus banner was already hidden on the sights.
- **Iron sights lined up** (`zs.Aim.IronEye`, `UZSWeaponComponent::UpdateViewModel`): per gun, the eye's height and a
  zero (degrees, the gun turned nose-up about the eye) so the line from the eye over the rear sight to the front post's
  tip is the line of aim. Measured in the sight view: the Thompson's post was hidden behind its rear block, its tip about 3
  degrees under the aim; raising the eye (18.2) hid the target behind the rear block, so the eye stays and the gun is
  zeroed (now `,2.6`: at 1.8 the tip still sat about 0.8 degrees low); the BAR's post sat 0.55 degrees under it (`,0.55`: the eye kept). The rounds
  always went to the aim; now the post shows where. In test steps write `Gun:eye/zero` (a comma splits the steps).
- **The Reich scopes' eyepieces face the eye**: `optic_mount_prep.py -- clean` flattens the normal map wherever round 4
  painted a stamp out of the colour (an eagle over a wreath still showed embossed on the DE 4x's eyepiece ring) and makes
  the eyepiece ring plain steel; `Tools/Import/import_optic_clean.py` puts the textures in place (same names).
- **Tests**: `zs.Optic.Log 1` logs, each second on the glass, the glass's size on screen, the capture's size and field
  of view, the game-thread cost of the capture and the last GPU frame.

### Gun holds, round 4: the Blender reference and `zs.Hold.Period` (20 December, evening)
- **`Tools/Blender/hold_reference.py`** poses the game's own rigged soldier (`Saved/Blender/Meshy/SK_ZS_US_T1`) with the six
  1947 guns (`Saved/Blender/Meshy/SM_ZS_<Gun>`) the way the period manuals and photographs hold them (the research note
  gun-holds-research-2), closes the hands on each gun with the game's own grip geometry (the `~Grip`, `~Handguard`,
  `~Housing` parts and `AZSWeaponBase::MakeHolds` ported to Python, with today's `zs.Grip.*` values), searches each hand's
  turn about its palm for the straightest wrist, and renders idle (low port), walk, sprint, aimed and crouched from the
  game's test cameras (right side as `zs.CamInspect 1`, front-left as `zs.CamInspect 2`, behind the shoulder).
  Run: `blender -b --factory-startup --python Tools/Blender/hold_reference.py -- [--out dir] [--guns Garand,BAR]
  [--rows idle,aimed] [--views side,front,shoulder] [--res 960x540] [--carry "Gun:ub,uo,fd,fi,pitch,yaw,roll"]`.
  Writes `<Gun>_<n><row>_<v><view>.png` and `hold_numbers.json` (the grip from the pelvis, the sight from the head, the
  gun's angles, the right elbow's angles, both wrists' bend, how far each hand fell short) to `Saved/AB/blender_r4`.
- **`zs.Hold.Period`** (0 = carry F, 1 = B, the reference's numbers): the long gun's grip placed from the root of the
  right collarbone (`clavicle_r`), so the arm hanging from the shoulder keeps the reference's elbow and forearm angles
  whatever the stance's lean, scaled by the body's own arm (upper arm + forearm) against the reference's 58.3 cm, by kind of
  gun - `zs.Hold.PeriodRifle` (Garand, Gewehr 41s) `17.5_1.9_-41.3_2_-28_-8`, `zs.Hold.PeriodSMG` `17.7_6.8_-44.8_-5_-15_-4`,
  `zs.Hold.PeriodAR` (BAR) `17.1_5.2_-49_-3_-20_-6`, `zs.Hold.PeriodMG` `20.4_-5.2_-40.2_0_-34_-4` (grip forward, right, up
  cm from the collarbone in the facing; pitch, yaw, roll), plus `zs.Hold.PeriodSprint` `-1.1_0_6.7_0` and
  `zs.Hold.PeriodCrouch` `-6.1_0_4.8`; `zs.Grip.ReachLog 2` also logs each body's arm, collarbone, pelvis and shoulder
  from the head once a second; each hand turned about its palm by `zs.Grip.PeriodTurn` `40_55_-10_35_35_55_-30_20` (right on a stock wrist
  carry / aimed, right on a pistol grip, left under a handguard, left round the MP 40's housing; blended by the trigger
  alpha), and the left hand `zs.Grip.PeriodLeftBack` `6_11` cm further back along the handguard at the carry (long guns;
  the BAR and MG 42). The player (`UZSWeaponComponent::UpdateViewModel`) and every soldier
  (`AZSRaidSoldier::UpdateGunAndAnim`) read it through `ZSPeriodCarry` in `ZSWeaponBase.cpp`; the hands in
  `AZSWeaponBase::FillBodyHandIK`.
- The A/B (20 December, 20:45): `Saved/AB/sheets/r4_holds_<gun>.jpg` (Blender reference | A = carry F | B; idle, walk,
  sprint, aimed, crouched; right side, front-left, over the shoulder), `r4_holds_overview.jpg`, `r4_holds_hands.jpg`,
  `r4_holds_soldiers.jpg`. Placed from the collarbone, B comes out close to F: the butt by the right hip, the gun across the
  belt. It adds the left hand at the balance and the turned hands. The default stays F (`zs.Hold.Period 0`). B was not
  clearly better in the pictures. Note: the test step `ZSRaid sprint 1` sprints only with `ZSRaid walk 1`.

### Round 4: the armour battle, shell blasts and tank bars (20 December, night)

- **Tank against tank** (`AZSGameMode_War::TickArmour` / `SendTank` / `ArmourRoute` / `FreePost`, one hook in
  `TickMission`; the battle starts in `SetStage(1)`): `zs.War.OurTanks` 2 / `TheirTanks` 3 on the field, reserves
  `zs.War.OurReserve` 2 / `TheirReserve` 3 sent `zs.War.TankRelief` (35 s) after a loss; seven posts a side (cm, the
  `ZSWarLayout` frame) in the main street's lanes and the square, a move every `zs.War.TankShift` (28 s). Routes are
  waypoints: ours through the gate passage, theirs down the north cross street or in from the cathedral plaza. No
  navmesh. `AZSWarTank::LegBlocked` sweeps a box along the leg ahead every 1.5 s; `ClearRoute` slides the leg's end
  aside or adds a point round what it found. Tanks back up to a post less than 22 m behind them.
- **Fairness to the player** (`AZSWarTank::Fire`): `zs.Tank.PlayerGap` (14 s) between their tanks' shots at you, all of
  them together; the warning round (11 m short of you, beyond 26 m) and the bracketing count per tank, kept 40 s.
- **Shell blasts** (`ZSBlast::Explode`): a Shell with a tank as its context is drawn `zs.Tank.BlastSize` (3) times
  bigger (`zs.Tank.BlastBall` 1: the big fireball; its first-frame flash disc and lens streak left out (`zs.Tank.BlastCut` "impact", `SetEmitterEnable` on that one component, spawned outside the pool, which would keep it); its scorch and crater core count against `zs.Tank.ScorchCap` (48 decals, the oldest faded), the core fading after about a minute and its flash light `zs.Tank.BlastLight` 0.5, so it peaks as an orange fireball, not white; `zs.Tank.BlastGlow` scales an `Emissive` user parameter when it is a float, colour or vector - in this pack it is a curve); the tank's death blast `zs.Tank.DeathBlast` (1.4). The burst's damage
  reach `zs.Tank.ShellReach` (1.2 x 4.8 m) in `AZSWarTank::TickShells`. Grenades are unchanged.
- **Small arms** (`AZSWarTank::TakeDamage`): tanks carry the `ZSShootable` tag (without it the weapon component never
  damaged them); a round takes `MaxHealth * zs.Tank.MagChip / (MagSize * Pellets)` (LMG class `zs.Tank.MGChip`), the
  engine deck `zs.Tank.DeckChip` (8) times that.
- **Bars** (`AZSHUD::DrawTankBars`, ZSHUD_Raid.cpp, the same one call): `zs.Raid.TankBarRange` (150 m),
  `zs.Raid.TankFocusBar` (1, the bar at the top under the compass: enemy tanks only, under the crosshair within
  `zs.Raid.TankFocusRange` 120 m or struck by you within `zs.Raid.TankFocusHold` 6 s; hidden when
  `UZSWeaponComponent::GetSightAlpha` > 0.2 or the gun `IsScopedView`). Our tanks' small bars only when hurt or within 60 m.
- **Cost** with 4-8 tanks: target candidates ranked and only the best 6 traced, look times jittered, track dust skipped
  beyond `zs.Tank.FXRange` (90 m), wrecks burn `zs.Tank.WreckBurn` (100 s; at most four at once) and stop ticking
  when cold.
- **Tests:** `ZSWar duel D`, `ZSWar armour`, `zs.Tank.Burst D Side`, `zs.Tank.Trigger S`, `zs.Tank.State`.
- No new assets.

### Round 4: the Reich's men and our infantry (20 December, night)

- **Who fights** (`ZSWar::PickTier` / `PickRole` / `DamageFor` / `HitChanceFor` / `ToughnessFor`, ZSWar.cpp;
  `AZSGameMode_War::PickWarTier` / `SpawnWarSoldier`, ZSGameMode_War.cpp):
  - `zs.War.ReichMix` "55 30 12 4": their tier weights
  - `zs.War.AllyMix` "50 30 15 5": ours
  - `zs.War.KnightsMax` 4: tier 4 men a mission, at most; more become tier 3
  - `zs.War.TierDamage` "1 1.1 1.25 1.6": damage a shot by tier
  - `zs.War.MixJitter` 0.9: the mix is kept close over a mission (`ZSWar::PickTierEven`): each man is the tier most
    behind its share of those sent so far, plus 0..this of luck; a garrison of 38 is 20-21 / 10-12 / 4-5 / 1-2
  - `zs.War.Launchers` 0.25: the share of their tier 2 and 3 men with the Meshy anti-tank launcher slung across the back
    (`SlingLauncher`, a look only; `SM_DERocket_Body`; the blast shield by the left hip, the tube's mouth over the
    right shoulder)
  - `zs.Raid.ArmouredHead` 2.5: one of your rounds in the head of their tier 3 or 4 (toughness 1.9 and up) does this many
    times its damage instead of killing outright (`AZSRaidSoldier::TakeDamage`; 0 = killed like anyone)
  - Their health: `zs.Raid.EnemyHealth` x the tier's toughness (1 / 1.4 / 2 / 4); their damage `zs.Raid.EnemyDamage` x
    `TierDamage`.
- **Bodies** (`ZSCharacterCatalog::Bodies()`): rows 13-15 are the Reich's men, `/Game/ZS_Imported/Meshy/SK_ZS_DE_T1..T3`;
  tier 4 stays row 10 (`SK_ZS_DE_Heavy`). A row's `Fallback` is worn when its mesh is not imported on this PC (the US
  model, graded field grey in code by `ZSCharacterCatalog::ApplyWarGrade`; tier 2 gets a red eye light):
  - `zs.War.ReichGrade` "0.42 0.86 0.92 0.97": saturation and tint of the graded fallback
  - `zs.War.EyeAt` "3.2 9.5 9": the fallback eye's place from the head bone (cm)
- **Making the Reich's men:**
  1. `blender -b --factory-startup --python Tools/Blender/reich_men.py -- --src SK_ZS_US_T1 --name SK_ZS_DE_T1 --kind grenadier`
     (and `SK_ZS_US_T2` / `SK_ZS_DE_T2` / `converted`, `SK_ZS_US_T3` / `SK_ZS_DE_T3` / `ironguard`), 40-90 s each. It
     repaints the rigged US soldier's maps:
     - a green-grey field grey, black leather, the cyan lights red, the bionic forearm's panel lines lit red;
     - the US stars, patches and letters found in the original colour (white paint), filled from the colour round them
       in the colour map and flattened in the normal map (some were in relief), then a second pass for what was left;
     - the Converted's left half face steel with a red eye (`--eyexz` "0.037,-0.16": metres from the top of his head).
     It writes `Saved/Blender/Meshy/SK_ZS_DE_T<n>/` with check pictures (`check_front`, `check_head_q`, `check_head_back`,
     `check_head_top`).
  2. `UnrealEditor-Cmd ... -run=pythonscript -script=<abs>/Tools/Import/import_reich_men.py -unattended -nullrhi`
     (it runs `import_meshy.py` for the three; red glow).
- **Our infantry** (`AZSGameMode_War::SpawnAllies` / `SpawnAllySection` / `TickAllies` / `AllyMarkerPlace`; hooks in
  `StartMission` and `TickMission`): each section follows an invisible marker the mission moves up the street every
  1.5 s (`SetFollow`), so the men fight from cover like your squad.
  - `zs.War.Allies` 2: sections at the start (0 = none)
  - `zs.War.AllySize` 4: men a section
  - `zs.War.AllyDrops` 4: fresh sections a mission, for ones wiped out
  - `zs.War.AllyEvery` 45: seconds before a lost section is replaced
  - `zs.War.AllyHealth` 96: their health at tier 1 (x the tier's toughness)
  - `zs.War.AllyLead` 1: how far ahead of you they keep (x 6 m for the lead section)
  - Only your squad talks on your radio (`Callout`), and only their deaths are called (`CalloutDeath`).
- **Tests:**
  - `ZSWar lineup [m]`: their four tiers and our four, posed side by side that far in front of the camera (7 m)
  - `ZSWar lineupde [m]`: theirs only (4 m)
  - `ZSWar units`: the count by tier in the log ("War units")
  - `ZSWar allies`: a fresh section of ours dropped in now
  - `ZSWar allycam [n]`: you stand behind section n's living men (the first with any), looking past them at the nearest of
    theirs; `ZSWar hideme 1|0` takes you out of the picture

### Round 4: the map opened and the stuck spots (20 December, night)
- **How it works** (`AZSWarTown`, `ZSWarLayout`):
  - `OpenGateRoad` hides and switches off collision and navigation on the checkpoint kit's pieces standing in its road. It picks them by name: TankBrick, Barricade, AAgun, AACannon, Crate, Mortar, Rifle, SandBags, Barrel, Ammo. The kit's assets are not edited.
  - `OpenWays` does the same for small pieces in the two ways through the gate's line, keeps any piece over 5.2 m tall or 14 m across (a shell or a wall), and dresses the edges.
  - `SmoothHeap` sets a heap mesh to ignore `ECC_Pawn` and stop affecting navigation, then adds `/Engine/BasicShapes/Cone`. The cone is hidden in game, casts no shadow and blocks only `ECC_Pawn`.
  - In `OpenGateRoad`, the footbridge is checked with traces against its own triangles: one finds the deck, one finds the underside. If its collision is hulls and the underside is over 2.3 m up, the bridge ignores Pawn and Vehicle, and a hidden `/Engine/BasicShapes/Cube` slab blocks Pawn at the deck.
  - `QuietClutter` sets `ECC_Pawn` to Ignore on components of Bldg* kit actors that are either knee-high (top 45-75 cm, under 6 m across) or junk by name and small (Bike, Debris, Planks, Lantern ...; top under 1.7 m, under 1.8 m across). It never touches Building, Wall, Floor, Roof, Stair, Stones, Bridge, SandBags, Crate, Barrel, Fence, Door or Window pieces.
- **Settings**, read when the town is built:

  | Setting | Default | Does |
  |---|---|---|
  | `zs.War.OpenMap` | 1 | 0 = the map as before round 4 |
  | `zs.War.LetOut` | 1 | 1 = a player boxed in on every side is put back where he last walked freely, 0 = never (test: `zs.War.BoxMe`) |
  | `zs.War.SmoothHeaps` | 2 | what blocks men at a heap of brick: 2 = a smooth shape read from its bricks (round 6), 1 = a smooth cone, 0 = the bricks themselves |
- **Dev commands** (`ZSWarTown.cpp`, not in shipping):

  | Command | Does |
  |---|---|
  | `zs.War.Probe [cell] [draw s] [X0 X1 Y0 Y1 m]` | Snag, unseen, heap and pocket counts, the top blockers, the worst cells; it then runs the lane check |
  | `zs.War.Reach [cell] [draw s]` | The flood from the drop zone |
  | `zs.War.LaneCheck` | Solid things in the tank lanes and crossings |
  | `zs.War.Parts X Y R` | Solid parts near a point |
  | `zs.War.MapCam X Y Z [Yaw] [Pitch] [FOV]` / `off` | A camera for pictures; the HUD is hidden |

  Draw colours: Probe red = snag, magenta = unseen, yellow = heap, orange = pocket; Reach green = reached, blue = cut off. The probe stands its capsule on a floor up to one step above the ground (the checkpoint's paving).

### Round 5: the soldiers' motion (20 December, night)
How it works: see War1947.md, "Round 5: how the soldiers move". The code is in ZSRaidSoldier.cpp. The body animation
has two soldier-only inputs, `Hunch` and `Lower`.

| Setting | Default | Does |
|---|---|---|
| `zs.Soldier.Motion` | 1 | Master switch. 0 = round 4's soldiers exactly |
| `zs.Soldier.TurnRate` | 240 | Degrees a second a standing soldier turns in a fight (round 4: 420) |
| `zs.Soldier.TurnDeadband` | 28 | Degrees the gun swings before the feet step round. 0 = the body always follows |
| `zs.Soldier.Rush` | "13 11" | Running between covers: degrees bent forward, cm lower |
| `zs.Soldier.RushSpeed` | 360 | Top speed running between covers in a fight (cm/s) |
| `zs.Soldier.Bound` | 4.5 | Seconds each pair moves while the other covers. 0 = all move at once |
| `zs.Soldier.Reload` | 1 | The hand-to-belt reload and a knee in the open |
| `zs.Soldier.Idles` | 1 | Weight shift, arc scan, gun check |
| `zs.Soldier.Wounded` | 0.45 | Below this share of health: slower, hunched, limping. 0 = never |
| `zs.Soldier.Stagger` | 0.5 | Seconds of stagger after a heavy hit. 0 = none |
| `zs.Soldier.Tiers` | 1 | Gaits by tier (tier 1 quick and low, tier 4 lumbering) |
| `zs.Soldier.Signals` | 1 | The squad's lead signals your orders |
| `zs.Soldier.BlindFire` | 0.3 | Chance every few seconds that a Reich soldier ducked in cover fires a blind burst over it. 0 = never |

Dev (pictures):

| Command | Does |
|---|---|
| `zs.Soldier.Cam N` | A camera on one soldier: 1 theirs (in a fight first), 2 our sections, 3 your squad, 4 their tier 4, 5 theirs in cover, 6 your squad's lead (who signals your orders); 0 = back to you. It stays on him 7 s after he falls, then takes the next man |
| `zs.Soldier.CamView "D H R"` | The camera's distance and height (cm) and how far round from his front (deg, + = his right). Spaces, commas or underscores between (`430_115_-65` in a test step). Default "380 120 70". It looks for a clear line (other sides, then higher) and stays 1.4 m over the ground |
| `zs.Soldier.Demo N` | The soldier on camera acts at once: 1 reload, 2 a heavy hit, 3 killed, 4 a gun check, 5 a point, 6 a fist. It resets to 0 |

### QA round 5: loading ahead, the light grid (20-21 December, night)
- `ZSWarPreload::Start` (`War/ZSWarPreload.cpp`, called first in `AZSGameMode_War::InitGame`; the handle is
  `AZSGameMode_War::PreloadHandle`, held for the mission) asks `FStreamableManager` for every loot mesh
  (`ZSWarMarket::LootTable`), the mission's blood (`UZSBloodSubsystem::EnsureRich` / `PackBlood`: the owner's 20 decals,
  the oil, the pack's pools, splatters and sprays), the 1947 bodies (`ZSCharacterCatalog::Bodies`, US and Reich) and, in
  Berlin, the Dread Commander's body and moves; the 1947 guns' bodies, the four scopes and the `A_ZS_Hand_<Gun>` clips.
  Paths not on this PC are skipped. Log: `War preload: N assets in the
  background (loot, blood, bodies, guns; M not on this PC)` and `War preload: done in X s`.

  | Setting | Default | Does |
  |---|---|---|
  | `zs.War.Preload` | 1 | 0 = each loaded on the frame it is first wanted (the 0.5 s freezes at the first blood and the rifle case) |
  | `r.Forward.MaxCulledLightsPerCell` (DefaultEngine.ini) | 64 | was the engine's 32: "Building light grid exceeded number of available entries" ~3 min into Alsace |

- Tests: the first `shot` of a run costs ~590 ms (later ones ~200 ms). Put the first screenshot after the window you
  measure, or read a "Raid hitch" at the first shot's time as the test's. Find a stall's cause with the log: lines of
  the same frame number with a jump in the clock between them (`FlushAsyncLoading`, `Waiting on static mesh ... being
  ready`, `Waiting for skinned assets`) are a load on the game thread.
- If the background load is not done when the mission starts (a test that skips the briefing), `BeginInsertion` /
  `StartMission` wait for the rest there (`FinishWarPreload`, at most 5 s): `War preload: not done at the start -
  waited N ms for the rest.` Otherwise the first blood's sync load flushed the whole half-done preload in the fight.

  | Command / setting | Default | Does |
  |---|---|---|
  | `zs.Raid.HitchMs` | 150 | frames longer than this are logged as `Raid hitch: N ms, T s into the mission`; 50-60 lists the small stutters |
  | `ZSPause 3` | - | opens the pause menu, takes a picture of it halfway, and picks RESUME 3 s later on the real clock. `-ZSAutoSteps` run on world timers, which stop while the game is paused: a test step after a plain `ZSPause` never ran |
  | `zs.War.DropClear` | 1 | their drop men land only under open sky with room to stand (a trace from 30 m up and a capsule test; up to 5 other spots round the same centre). 0 = wherever the circle puts them |

### Round 5: each gun's own hold, and hands made in Blender (20-21 December, night)
- **What it is.** Until now a hold was worked out per *kind* of gun (rifle, SMG, automatic rifle, MG), and the fingers
  were closed by rule round an ellipse standing in for the grip. Now each of the seven 1947 guns (Garand, Thompson, BAR,
  MP 40, MG 42, Gewehr 41, Gewehr 41 B) has its own row in a table and its own pair of hands, both made in Blender from
  the game's soldier and the game's gun mesh.
- **The Blender side** (`Tools/Blender/hand_poses.py`, which runs `hold_reference.py` as a library):
  `blender -b --factory-startup --python Tools/Blender/hand_poses.py` stands `SK_ZS_US_T1` with each gun at the carry and
  aimed, then (1) puts each palm on the mesh's real surface (ray casts), (2) moves the right hand up or down its grip
  until the index pad reaches the trigger's face, (3) closes the middle, ring and little fingers joint by joint until
  each segment meets the mesh, (4) searches the index onto the trigger without passing through the guard, (5) lays the
  thumb over the stock's wrist / round the pistol grip / along the handguard's left, (6) turns each hand about its palm,
  inside what still holds the thing, for the least wrist bend. It writes
  `Source/Zombieshooter/Private/Weapons/ZSGunHoldTable.inl` (the table: do not edit by hand),
  `Saved/Blender/Hands/A_ZS_Hand_<Gun>.fbx` (two frames - the carry, aimed - of finger bones), `hand_table.json`
  (the measurements) and close-ups in `Saved/AB/blender_r5`.
- **Into the editor**: `Tools/Import/import_hand_poses.py` (commandlet, as the other import scripts) imports the seven
  clips onto the UE4 mannequin skeleton at `/Game/ZS_Imported/Animations/Hands` (derived, git-ignored) and logs a few
  finger bones to `Saved/Blender/Hands/import_log.txt`.
- **In the game**:
  - `AZSWeaponBase::FindGunHold` / `GunHold` (set in `AZSWeapon_Collection::InitGun`): the gun's row. `MakeHolds` uses it
    for the right hand's place along the grip, each palm's distance from the bar, the Gewehr 41s' real stock wrist
    (`WristBar5`: their `~Grip` box sits on the trigger guard), the MP 40's housing and the MG 42's folded bipod legs as
    the mesh has them. `FillBodyHandIK` takes each hand's turn about its palm (carry -> aimed) and the support hand's
    place at the carry from it. `ZSPeriodCarry` takes the row's carry for the guns named in `zs.Hold.PerGunCarry`.
  - `AZSWeaponBase::LoadHandPose` (BeginPlay) reads the 60 finger-bone rotations out of the gun's clip once and turns
    them into each joint's bend from a straight finger (`FZSHandPoseData::Bend`). `FZSBodyAnimProxy::PostBlendHands`
    closes the middle, ring and little fingers of the right hand (and, with `zs.Hold.PerGunLeft` 1, the left hand's four) by those bends, through the same hinge
    the wrap uses, in place of the wrap's own solve against the stand-in ellipse; blended carry -> aimed as the gun
    comes up. The trigger finger keeps its hook (`zs.Grip.TriggerBend`) and the thumbs their own lay. (Laying the
    clip's rotations straight on the bones was tried first: the left hand came out open on every body - the hand bone
    is turned by the hold code, not as in Blender - so the pose is carried as bends, which hold whichever way the bones
    are turned.) Every body on the mannequin skeleton gets
    them: the hero, the squad, the Reich's tiers. No clip imported = the wrap as before (the log says so:
    "Hand pose <Gun>: ...").
  - The support hand: `zs.Grip.LeftSlide` brings it back along the handguard when the arm cannot reach, then
    `zs.Grip.LeftShoulderReach` (22 degrees at most) brings the left shoulder forward; `zs.Grip.ReachLog 3` logs both hands' gaps and the
    slide every half second ("Grip reach, left: ...").
- **The left hand is not switched over** (`zs.Hold.PerGunLeft` 0): with the table's left turn (35-45 degrees about the
  palm) the game's left hand came out open under the fore-end at the carry on the Garand and Thompson, with the rule
  wrap (a straight finger already touches the bar and is lifted off it) and with the Blender bends alike, though it sat
  right on the Gewehr 41. The game's left hand does not land where Blender's does; that is the open item. With 0 the
  left hand keeps its turn, its wrap and its place, on the table's corrected holds (MP 40 housing, MG 42 bipod legs),
  and `FZSBodyHandIK::bPoseLeft` is false.
- **A / B**: `zs.Hold.PerGun 0` + `zs.Grip.LeftSlide 0` is the hold exactly as it was (A). `zs.Grip.Pose 0` keeps the
  table but wraps the fingers by rule.
- **Cheek weld under a mounted scope** (`zs.Aim.OpticCheek` 1, `AZSWeaponBase` where `TPEyeAnchor` is set): with a 3D
  scope mounted (`Stats.OpticPower > 0`) the third-person cheek point's height is the eyepiece's
  (`Stats.OpticEyepiece.Z`), not the old `SightPoint`'s - G41 + Reich 4x 14.2 against 10.5, Garand + US 2x 12.1 against
  10.0, G41B + US 4x no change. The sight view is computed from the cheek point, so it does not move. The whole gun
  sits that much lower against the body with a high scope, at the carry too.

### Round 6: blood and deaths (21 December)
How it works: see War1947.md, "21 Dec, round 6: blood and deaths". The death code is in ZSRaidSoldier.cpp
(`StartHitDeath`, `SettleBody`, `TickHitDeath`), the blood in ZSBloodSubsystem.cpp. The clips come from
`Tools/Blender/make_deaths_r6.py` (Blender 5.3, writes `Saved/Blender/Deaths_r6/`; add `-- sheet` for the contact
sheet's tiles) and `Tools/Import/import_deaths_r6.py` (into `/Game/ZS_Imported/Animations/Deaths_r6`, git-ignored).

| Setting | Default | Does |
|---|---|---|
| `zs.Death.R6` | 1 | Master switch: the hit-and-fold deaths. 0 = round 5's deaths exactly |
| `zs.Death.Push` | 1 | The round's push on the one part it struck as the ragdoll takes over (1 = about 1 m/s on the chest, 1.5 on the head, 1.9 on a limb). 0 = none |
| `zs.Death.MaxSpeed` | 260 | No part of a dying man starts the ragdoll faster across the ground than this (cm/s); his hips are held under 1.25 x this while he falls (1.5 x for a running man); never more than 0.4 m/s upward at the start, 0.6 after |
| `zs.Death.Limp` | 1 | Scales the moment the ragdoll takes over from the clip (each clip's own: 0.24-0.46 s after the hit). Higher = more of the clip shown |
| `zs.Death.Blend` | 0.12 | Seconds over which the body goes from the clip to the ragdoll. 0 = at once |
| `zs.Death.BoneVel` | 1 | 1 = at the hand-over every part of the body keeps the speed the clip gave it (capped); 0 = the whole body at the hips' speed |
| `zs.Death.Depen` | 40 | The fastest (cm/s) a part of the new ragdoll is pushed out of the ground or another part it starts inside. It did not cure the test guards' 18 cm hop (see War1947.md) |
| `zs.Blood.More` | 1 | "A little bit more blood" on top of round 4's: more mist and drops, one more splat behind, the killing wound spurting on as he falls, a bigger pool and a second one from the wound. 0 = round 4's amounts exactly; 2 = twice the extra |
| `zs.Blood.MaxDecals` | 360 | Was 280: blood marks stay until this many are down, then the oldest is reused |

Dev / tests:

| Setting | Does |
|---|---|
| `zs.Death.Test <bone> <degrees> [hurt]` | Shoots the nearest standing enemy within 40 m in that bone (`head`, `spine_03`, `spine_01`, `thigh_l`, `calf_r`, `upperarm_r` ...) from that many degrees round him (0 = from his front, 90 = from his right, 180 = from behind). Kills him; with `hurt` takes a third of his health. Blood as from a real round |
| `zs.Death.Clip N` | Every death takes clip N (0 HeadBack, 1 HeadFwd, 2 ChestBack, 3 GutFold, 4 LegL, 5 LegR, 6 ShoulderL, 7 ShoulderR, 8 BackArch, 9 RunTumble, 10 KneelSlump, 11 SideL, 12 SideR). -1 = picked by the hit |
| `zs.Death.Log 1` | Logs the hips' height and speed for the first 0.6 s of every new ragdoll ("Death trace: ...") |
| `zs.Death.Slomo <0.05-1>` | The world's speed, for looking at a death by eye. Not with a picture every frame: the ragdoll breaks (test artefact) |
| Log lines | "Death r6: X takes clip ..." at the hit; "Death r6: X at rest N s after the hit, his hips N cm along the ground from where he stood ... (peak speed, rose, held back N times)" when the body sleeps; with `zs.Blood.Log 1` "Blood spurt: ..." and "Blood pool: ..., the second pool from ..." |

### Round 6: the UI (21 December)
How it works: see War1947.md, "21 Dec, round 6: the UI". The code is in ZSHUD.cpp (`DrawPauseMenu`: the bench, the
grid, the war map, the page headings and the pause panel; plus `DrawToasts`, `DrawHealth` and `DrawWorldMarker`),
ZSHUD_Raid.cpp (`DrawRaid`, `DrawWarDebriefB47`, `DrawKillFeed`), ZSHUD_RaidBriefing.cpp (`DrawWarBriefingB47`) and
ZSStation.cpp (`SetStudio`). It draws only with the Bionic 47 pack's textures already imported under
`/Game/ZS_Imported/Bionic47`; there are no new assets. The menu changes follow `zs.Menu.B47`, and the HUD changes
follow the 1947 HUD's Bionic 47 look.

| Setting | Default | Does |
|---|---|---|
| `zs.Hud.DebriefB47` | 1 | The 1947 debrief on the pack's plates: loot / pay / experience as lit plates that count up, the mission and the squad on riveted panels with lamps, HQ's word on a band, the pack's buttons. 0 = round 5's two columns |
| `zs.Hud.KillFeed` | 1 | The kill feed under the war panel, top right (your kills, the squad's, the squad's own men down or killed). 0 = none |
| `zs.Hud.KillFeedHold` | 5 | Seconds a kill-feed line stays |
| `zs.Hud.HealthB47` | 1 | The health bar in the riveted track with the heart gauge. 0 = round 5's slim bar |
| `zs.Hud.LootNoteB47` | 1 | Pick-up notes on the riveted tooltip plate. 0 = the dark strip |
| `zs.Hud.BossBarB47` | 1 | The Commander's and the President's bars in the riveted track. 0 = the flat bar |
| `zs.Hud.MarkerB47` | 1 | The objective marker pinned to the screen edge as the compass's framed diamond. 0 = the flat diamond |
| `zs.Hud.ObjCardB47` | 1 | The NEW OBJECTIVE card on the pack's riveted plate. 0 = the grey glass card |
| `zs.Hud.ToastB47` | 1 | Banners (FITTED, SOLD, unlocks) on the pack's lamp plate. 0 = the brush-stroke plate |
| `zs.Hud.TitleShade` | 1 | Strength (0..1) of the shade behind the drop's place and clock title |
| `zs.Hud.BriefFit` | 1.5 | The largest briefing text size, as a multiple of the screen scale; the words grow up to it while they fit (1.2 = round 5) |
| `zs.Menu.PauseMission` | 1 | Paused in a 1947 mission: the mission panel under the rows. 0 = the rows alone |
| `zs.Menu.MapLabels` | 1 | War map names placed clear of each other after the marks and arrows. 0 = round 5's fixed sides |
| `zs.Gunsmith.Warm` | 1 | The gunsmith studio in warm umber with a lamp-warm rim light. 0 = round 5's cool grey with a blue rim |

### Round 6: the map (21 December)
How it works: see War1947.md, "21 Dec, round 6: the map". The code is in ZSWarTown.cpp (`KnockedOutTank`, `Wreck`,
`FixGhosts`, `GroundScars`, `ShellHD`, `ExplainStuck`) and ZSRaidTerrain.cpp (`WarWaterLevel`). The wreck's pieces come
from `Tools/Blender/tank_wreck.py` (Blender 5.3; reads `Saved/Blender/Meshy/Tanks/SM_ZS_Tiger_Hull.fbx` and `_Turret.fbx`,
writes `Saved/Blender/TankWreck/` with two check pictures). `Tools/Import/import_map_r6.py` runs
`import_tank_wreck.py` (into `/Game/ZS_Imported/Meshy/Tanks`) and `create_shell_hd.py` (into
`/Game/ZS_Imported/Materials/Shell`); both outputs are git-ignored. Without them the game falls back to the cut hull and
turret and the pack's own shell materials.

| Setting | Default | Does |
|---|---|---|
| `zs.War.KnockedOut` | 1 | The Tiger 45 m ahead of the drop zone is a knocked-out, burning wreck, the clutter under it is cleared, and no wreck's strips glow. 0 = round 5's intact Tiger with its red strips lit. Read when the map is built |
| `zs.War.WreckNavCut` | 45 | The knocked-out Tiger is cut out of the navigation mesh: a hidden box (no collision) round its hull, this many cm wider each way, so the test bot and the guards path round it instead of into its side. 0 = not cut (its triangles still stop men). Read when the map is built |
| `zs.War.GhostFix` | 1 | Half a second after the town is built, sweep the player's capsule over it (up to five looks, about 0.1 s each, during the load, until one changes nothing). It fixes every invisible wall found: the mesh collides with its own triangles; a small piece lets men through; every kit wall card (`.._Decal..`) lets men through, before the first look; a heap's hidden cone is drawn in by three quarters of how far short it stopped him (10-40% a look, never below 55%). 2 = also measure again after the fix and log it (tests). 0 = off. Read once, when the map is built |
| `zs.War.GhostGap` | 30 | How far short (cm) of the first thing a man can see a sweep must stop to count as an invisible wall |
| `zs.War.GhostCell` | 150 | The sweep's grid (cm) |
| `zs.War.GroundScars` | 90 | Blast scorches on the main street, the square and the open ground before the gate (some with a flat spread of brick, no collision). 0 = none |
| `zs.War.ShellHD` | 1 | The gutted shells wear their sharper material (fine concrete grain and bumps within a few metres). 0 = the pack's own |
| `zs.War.Puddles` | 0.2 | Standing water in the dry streets (1 = round 5's small white sky-glints all over the cobbles; 0 = only the deepest hollows). Live. The rain's is `zs.War.RainWet` |

Dev / tests:

| Command | Does |
|---|---|
| `zs.War.Ghosts [cell cm = 150] [draw s] [X0 X1 Y0 Y1 m]` | The invisible-wall sweep, logged: "Map ghosts (probe): N points ... INVISIBLE WALLS n" with the pieces (name, where, how far short of anything seen, size, pawn response) and the worst 10 m squares. With draw: cyan marks (magenta for hidden pieces) and a line to where he would have expected to be stopped |
| Log lines | "War town: N heaps of brick give men a smooth shape instead of their bricks, M of them read from the bricks in .. s (K squares left open under or between them)"; "War town: invisible walls (zs.War.GhostFix ...) - N sweeps stopped short ..., M meshes now collide with their own triangles (...); K small pieces and wall cards let men through (...); C heap cones drawn in; after: ..."; also "Map ghosts (found when the town was built / second look / after the fix): ..."; "War town: N things taken from under the knocked-out Tiger (...)" and "War town: the knocked-out Tiger cut out of the navigation - W x L m round (X, Y) m" at the start; "War town: N of the kit's wall cards (.._Decal..) let men through"; "War town: the Tiger knocked out at ..."; "War town: N blast scorches ..."; the test bot's "Raid bot:   stuck against X - A MAN / A TANK / THE GROUND / a thing he can see / AN INVISIBLE WALL ..." after each "stuck at" |

### Round 6: the holds - each gun's stance (21 December)

Full account: `Docs/War1947.md`, "21 Dec, round 6: the holds". Code: `ZSHoldR6Stance` / `ZSHoldR6Row` / `ZSPeriodCarry`
(`ZSWeaponBase.cpp`), `FZSBodyAnimProxy::PostBlendHands` (`ZSPlayerBodyAnimInstance.cpp`: the chest's turn, the lean
back, both elbows), one call each in `UZSWeaponComponent::UpdateViewModel` and `AZSRaidSoldier::UpdateGunAndAnim`.
Blender check: `Tools/Blender/hold_reference.py --r6 "MG42:<row>;BAR:<row>"` with the new row `hip`.

- `zs.Hold.R6` (1): 1 = each 1947 gun takes its stance row; 0 = round 5's holds (the A of the sheets).
- `zs.Hold.R6.MG42` ("3 18 12 -3 -40 -4 1 4 15 16 1 16 3 40 8 0 6 1 1 -10 -10"), `zs.Hold.R6.BAR` ("9 15 12 2 -36 -6 1 6 16 19 1 8 1 24 4 12 6 0.6 1 -8 0"), `zs.Hold.R6.Garand` ("9 14 12 7 -42 -8 1 28 -4 -2 2 8 0 10 2 12 6 0.6 0 35 55"),
  `zs.Hold.R6.G41` and `zs.Hold.R6.G41B` ("9 14 12 4 -42 -8 1 28 -4 -2 2 8 0 10 2 12 6 0.6 0 60 60"), `zs.Hold.R6.Thompson` ("10 13 13 2 -32 -4 1 6 18 15 1 6 0 16 4 10 6 0.6 1 -8 -8"),
  `zs.Hold.R6.MP40` ("12 11 13 0 -34 -4 1 6 18 15 1 8 0 16 4 10 6 0.6 1 -5 -8"): 21 numbers a gun.
  - 0-5: the carry - the right palm's place on the grip forward, right, up (cm), then the gun's pitch, yaw, roll.
  - 6: what the carry is measured from: 0 = round 5's table carry is kept, 1 = the pelvis (the gun hangs at the hip
    whatever the chest does), 2 = the right collarbone.
  - 7-9 and 10: fired without the sights - the grip's place, and how: 1 = from the hip or under the arm (measured from
    the pelvis), 2 = the butt in the shoulder with the head up (measured from the right shoulder joint), 0 = round 5's
    place in front of the chest.
  - 11 12: at the carry, the chest's turn (degrees, + = the left shoulder forward) and the lean back.
  - 13 14: fired unsighted, the chest's turn and the lean forward. 15 16: shouldered, the turn and the added lean.
  - 17 18: the firing elbow drawn back behind the ribs (0-1) at the carry / fired unsighted; the support elbow goes
    out to its own side by the same number.
  - 19 20: degrees the right hand turns about its palm at the carry / fired unsighted (shouldered, the table's).
- `zs.Hold.R6Crouch` ("8 -3 16"): crouched, a gun carried from the hips comes this far forward, right and up (cm), over
  the raised knee.
- `zs.Hold.R6Sprint` ("5 0 3 0"): running, the same: forward, right, up (cm), and the pitch (degrees).
- `zs.Hold.R6LeftBack` (11): at the carry, how far (cm) back along the handguard the left hand sits.
- `zs.Hold.Posture` ("0.85 0.4 0.5 0.5 0.5"): how far the back, neck and head come up straight (0-1): at rest and walking, sprinting,
  crouched, shouldered, fired from under the arm. 0 0 0 0 0 = the clip's own back.
- `zs.Stance.Rest` ("22 16"): standing still with the gun down, the most the hips turn off the way he faces (degrees)
  and how far they rise toward straight legs (cm). "180 0" = the clip's own hips.
- `zs.Grip.PoleL` ("0.45 0.55 0.7"), `zs.Grip.PoleR` ("0.5 0.3 0.9"): which way each elbow points with the hand low (back, out, down).
- `zs.Grip.ElbowBack` (1): scales the firing elbow's draw back (0 = it hangs as in round 5).
- `zs.Grip.LeftElbowOut` (0.8): how far the support elbow goes out to its own side at those stances, only as the arm is stretched (a folded arm, as on the MP 40, is left alone) (0 = it hangs
  under the arm and the forearm lies across the top of a gun held at the hip).
- `zs.Hold.R6Log` (0): 1 = once a second, "Hold R6 <gun>: aim, hip; wrists bent R L, turn; chest, lean; where the
  wrists are from the pelvis and the shoulders".
- `zs.Soldier.CamGun` (""): dev pictures - with `zs.Soldier.Cam`, only a man holding this gun (MG42, BAR, MP40,
  GARAND, THOMPSON, G41). Set it before `zs.Soldier.Cam`.
- A / B: `zs.Hold.R6 0` is round 5. Steps for the sheets: eight states (idle, walk, sprint, aimed, hip fire, crouch,
  cover, reload at 45 %) from `zs.CamInspect` 0, 1, 4, 2 at `zs.CamInspectDist 135`.
- **Always look at the whole body too**: `zs.CamInspect` 20-27 go round him every 45 degrees from the front by his left,
  28 is above, 29 the back close, at `zs.CamInspectDist 215`. The hand cameras cut off the head and the back, and a
  twisted spine at rest went unseen for a round.

### Round 6: the iron sights (21 December)

Real sights on every 1947 gun, the eye on the sight line (War1947, "21 Dec, round 6: the iron sights"). Assets:
`Tools/Blender/iron_sight_prep.py -- build` (cuts the moulded sight lumps off, makes the sight parts; `-- measure` and
`-- preview` to look first), then `Tools/Import/import_iron_sights.py` (into `/Game/ZS_Imported/Weapons/Collection/<Gun>/`).
A gun whose assets are not there keeps round 5 sights. Console settings:

| Setting | Default | What |
|---|---|---|
| `zs.Aim.Irons` | 1 | round 6: real iron sights on the 1947 guns - the moulded sight lumps cut off, our own rear and front sights as parts, the eye on the sight line (0 = round 5's sights and sight view; read when the gun is taken) |
| `zs.Aim.IronTune` | "" | round 6: move a gun's eye, "Gun:relief,up,zero" (cm behind the rear sight; cm up; degrees of zero added; `*` = every gun; `/` for the comma in test steps; read when the gun is taken) |
| `zs.Aim.IronZoom` | "1.15 1.3 1.25 1.3" | round 6: the iron sights' magnification - submachine guns, rifles, automatic rifles, machine guns |
| `zs.Aim.IronIn` | "0.2 0.28 0.32 0.42" | round 6: seconds to come onto the iron sights, same four classes |
| `zs.Aim.IronReturn` | 0.75 | round 6: the share of a burst's climb that comes back down in a sight view (0 = the gun's own share) |
| `zs.Aim.DOF` | 12 | round 6: the eye's focus down the irons - the blur of the rear sight in pixels of a 1920 screen (the post and target stay sharp; 0 = off) |
| `zs.Aim.DOFFocus` | 40 | round 6: the distance the eye focuses at, metres |
| `zs.Aim.DOFOptic` | 0 | round 6: the same blur around a mounted scope's eyepiece, as a share of `zs.Aim.DOF` (0 = scopes sharp) |
| `zs.Aim.GunLift` | 0 | round 6: a soft light of the eye's own on the held gun down the sights, candelas (off by default: the sights read without it; 0.04 is a slight lift, 0.15 strong) |
| `zs.Aim.IronPaint` | "" | round 6 (main): empty = the iron sights' own rear and front parts wear their imported steel; three numbers (linear R G B) = painted that colour with the game's paint material instead. Read when a gun is built |
| `zs.Hud.IronPin` | 0.55 | round 6: the faint centre pin left on the iron sights (0 = none); the hip crosshair is hidden as the sights come up |

- A / B: `zs.Aim.Irons 0` before the gun is taken is round 5. Scope off for the three scope guns: `zs.Optic.Mount none`.
- Trial eye moves without rebuilding: `zs.Aim.IronTune "Thompson:14,0.1,0"` (in test steps `Thompson:14/0.1/0`).

### First person again (22 December)

- **The camera:** missions start in first person at 90 degrees (`zs.Raid.FirstPerson` 1, read when the player spawns). Every
  note above about the shoulder camera, the held aim and the cheek weld is about `zs.Raid.FirstPerson 0`, and about how
  other men and your own shadow hold their guns.
- **After a big import, once:** run `Tools/Import/warm_asset_cache.py` in the full editor (the command is at the top of the
  file; as a `-run=pythonscript` commandlet it scans but writes no list). It leaves the engine's list of the project's assets in `Intermediate/`, which `-game` reads and never writes; without
  it every start of the game reads 52,700 file headers again, 17 s or more. `Intermediate/` is not in git: run it once on a new PC.
- **Guns in first person** need nothing new: the eye goes to each gun's own sight line (`IronSpecs` in
  `ZSWeapon_Collection.cpp`, or the scope's eyepiece), and the hands to its own holds and finger pose. To tune one while
  playing: `zs.Aim.IronTune "MP40:10,0,0"` (eye relief, up, zero).
- **`NearClipPlane=2`** in `Config/DefaultEngine.ini`: the arms and guns are drawn at 0.6 scale close to the lens, and at
  5 cm the back of a gun at the cheek was cut open.
