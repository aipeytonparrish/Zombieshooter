# Asset Requests — Zombieshooter

Running list of every art / animation / audio asset the game needs, what each must look like technically, and
where to put it. The code works with placeholders until these arrive. Updated every milestone.

**Status key:** ⬜ needed · 🟨 placeholder in use · ✅ delivered

---

## Conventions

### Folders (under `Content/ZS/`)
| Folder | Contents |
|---|---|
| `Characters/Player/` | Player body parts, first-person arms, player animations |
| `Characters/Zombies/<Type>/` | One folder per zombie type (Walker, Runner, …, Boss) |
| `Weapons/<WeaponName>/` | Mesh, materials, anims, sounds for one weapon |
| `Weapons/Attachments/` | Attachment meshes |
| `Bunker/` | Home-base environment |
| `City/` | First level environment |
| `UI/` | Icons, fonts, button glyphs, HUD art |
| `Audio/Music/`, `Audio/SFX/`, `Audio/VO/` | Sound files (imported as Sound Waves; MetaSounds built from them) |
| `VFX/` | Niagara systems and their textures |
| `Materials/` | Shared master materials |

### Naming (Unreal standard prefixes)
`SK_` skeletal mesh · `SM_` static mesh · `SKEL_` skeleton · `A_` anim sequence · `AM_` montage · `BS_` blend space ·
`ABP_` anim blueprint · `T_` texture (`_D` base color, `_N` normal, `_ORM` occlusion/roughness/metal, `_M` mask) ·
`M_` material · `MI_` material instance · `S_` sound wave · `MS_` MetaSound · `NS_` Niagara system · `PHYS_` physics asset.

Example: `Content/ZS/Weapons/SMG_Vandal/SK_SMG_Vandal.uasset`, `A_SMG_Vandal_Reload_Tactical`.

### Technical rules
- **Scale:** 1 unit = 1 cm. Characters ~180 cm tall, feet at origin, facing **+X** (Unreal forward).
- **Export:** FBX (or glTF), Y-up or Z-up is fine — tick *Convert Scene* on import.
- **Skeletons:** player and humanoid zombies share the **UE5 Manny/Quinn skeleton** (`SK_Mannequin`) so retargeted
  animation and modular parts work. Non-humanoid boss can have its own skeleton.
- **Textures:** power-of-two, 2K default (4K for hero items), packed ORM.
- **Audio:** WAV, 48 kHz, 16- or 24-bit. Mono for 3D/positional sounds, stereo for music/UI.
- **Drop raw source files** (FBX/WAV/PSD) anywhere outside `Content/` if you want them versioned — LFS tracks them.

---

## Delivered so far (2026-11-26) — see `Docs/ThirdPartyAssets.md`

Packs received: NYC city kitbash + road pack, 2 zombie characters (City01, Doctor), 4 zombie animation packs
(~370 anims: locomotion, attacks, hit reacts, deaths, crawls), 11 FPS arms + glove sets (2 packs) + modular arms
source, modular RD-704 AK with attachments, first-person M249 animations, muzzle-flash meshes, bullets, 7 ammo-box
types, 5 survivor characters, masks/bandanas, hair cards.

### Biggest gaps right now (in priority order)
> **Done:** first-person animations + gun sounds + muzzle flash are wired in (InfimaGames rifle, ProFPS pistol). Remaining
> gaps: **zombie sounds**, **blood VFX**, **UI hit-marker / kill sound**, SMG first-person animations.
>
> **Update (later the same day):** the owner added Fab packs that cover gaps 1–3 — InfimaGames + ProFPS first-person
> animations (rifle, pistol, knife, grenade), pistol / SMG meshes, and three big gun-sound libraries. They get wired in
> as an M3 upgrade pass. See `Docs/ThirdPartyAssets.md` section 6. Still missing: zombie sounds, blood VFX, UI hit sounds.

1. **First-person weapon animations on the UE5 Manny skeleton** (idle, walk, sprint, fire, ADS, tactical reload,
   empty reload, equip/unequip) for a **pistol**, **SMG** and **assault rifle**. The arm packs have meshes only.
   Without these, Milestone 3 uses procedural motion (code-driven recoil/sway/reload dip) — that works, but real
   reload animations look much better. A Manny-skeleton FPS animation pack (any store) covers this.
2. **Pistol and SMG meshes** (spec's 2 test weapons). The AK is here; the M3 test weapons will be **AK + pistol**
   unless an SMG arrives. Placeholder cube-guns are used until then.
3. **Weapon sounds** (fire close/distant/tail, dry fire, mag out/in, bolt, equip) — none yet.
4. **Zombie audio** (groans, attacks, deaths) and **blood VFX / decals** — needed for M4.
5. More zombie bodies (the spec's 7 types + boss) — 2 are here; Runner/Walker can share them with variety in M4.

---

## Milestone 2 — Player movement

| Status | Asset | Spec | Where |
|---|---|---|---|
| ✅ | **First-person arms** — `AAA_FPS_Gloves/Modules/SK_Arms_01–05`, Vol2 `SK_Arms_06–11` (UE5 Manny) | Arms + hands on the Mannequin skeleton (or the UE5 first-person arms rig). Will be tinted/swapped to match the glove/sleeve outfit parts in Milestone 9, so split sleeves and gloves into separate material slots. | `Characters/Player/` |
| ⬜ | FP arms anims: idle, walk, sprint, slide, wall-run (L/R), mantle, dash, jump start/loop/land | Loopable where relevant; root-motion **off**. Can wait until weapons (M3) since arms will mostly hold a gun. | `Characters/Player/Animations/` |
| ⬜ | **Footstep sounds** | 6–8 variations each for concrete, metal, wood, dirt, water puddle; separate sprint set (heavier). | `Audio/SFX/Player/Footsteps/` |
| ⬜ | Movement sounds | Jump, double-jump whoosh, land (soft/hard), slide start + slide loop + slide end, wall-run loop (per surface optional), wall-jump push, mantle grunt + hand grab, dash whoosh | `Audio/SFX/Player/Movement/` |
| ⬜ | Breathing | Heavy breathing loop after long sprints (optional) | `Audio/SFX/Player/` |

Movement VFX (optional, later): dash streak, slide dust/sparks — `VFX/Player/`.

---

## Coming next (so you can plan ahead)

### Milestone 3 — Gunplay (built with the RD-704 rifle + a placeholder pistol)
Still needed, in priority order:
- **FPS animations on the UE5 Manny skeleton** for rifle + pistol: idle, walk, sprint, fire, ADS idle/fire, tactical
  reload, empty reload, equip, unequip. Until then arms are code-posed (works, but real reloads look far better).
- **Pistol mesh** (and an SMG if you want the spec's pistol + SMG pair): skeletal mesh with sockets `Muzzle`, `Eject`,
  `Mag`, `Optic`, or modular static parts like the RD-704.
- **Weapon sounds** per gun: fire close / distant / tail, dry fire, mag out / in, bolt, equip. Plus a hit-marker tick and a
  kill-confirm sound.
- **Muzzle flash**: the supplied flash meshes will be turned into a Niagara effect; a flash texture sheet would help.
- Shell casing: the supplied bullets pack covers it (imported later).

Original M3 list:
Per weapon: skeletal mesh with sockets **`Muzzle`**, **`Eject`**, **`Mag`**, optic rail socket **`Optic`**; FP arm anims
(idle, fire, ADS idle, ADS fire, tactical reload, empty reload, equip, unequip, sprint); sounds (fire close/distant,
tail, dry fire, mag out/in, bolt, equip); muzzle flash Niagara; shell casing mesh; crosshair + hit-marker textures.

### Milestone 4 — Zombies v1 (built with ZombieCity01 + ZombieDoctor and their own animations)
Still needed: **zombie sounds** (idle groans, chase screams, attack, hurt, death — 5–10 variations each) and ideally a
**blood Niagara effect / blood decal textures** (none of the packs has one; code droplets + a procedural decal are used).

Original M4 list:
Mannequin-skeleton zombie meshes with a physics asset; anims: idle, shamble walk, run, attack (2–3), hit reacts,
death (2–3, ragdoll takes over after); groans/attack/death sounds; blood impact Niagara + blood decal textures.

### Milestone 7 — Bunker (placeholder room built from code)
Wanted: a **bunker / underground shelter interior kit** (concrete walls, blast door, pipes, work lights, shelves,
crates, cots), a **map table** prop (city map), a **weapon rack / workbench**, a **shop counter**, a **locker /
mirror**, a **cork mission board**. Any modular "bunker", "shelter" or "military base interior" Fab pack works; the
stations are separate actors, so real props can be dropped in place of the boxes.

### Milestone 8 — Attachments
Wanted: attachment meshes that fit the M4 (TFA) and RD-704: **reflex sight, suppressor, muzzle brake, vertical grip,
extended magazine, light stock**. The RD-704 pack already provides suppressor / brake / grip (used). An attachment
pack on the same skeleton as the TFA rifle would let the M4 show them too (stats already work).

### Milestone 11 — Gore, specials, power-ups (built with placeholders)
Wanted: **gib meshes** (flesh chunks, bone shards, severed arm / leg / head pieces), **blood Niagara** (spray, spurt,
mist), **screen-blood textures**, an **explosion Niagara** for the Bloater, an **acid** Niagara + decal for the Spitter,
**zombie vocal sounds** for each special (Screamer shriek especially), and **power-up pickup models / icons**.
Distinct meshes for the Brute (big mutant) and Spitter would help readability (currently tinted / scaled zombies).

### Milestone 12 — Boss (built with a scaled zombie)
Wanted: a **giant mutant boss mesh** (Mannequin-compatible skeleton is ideal, so the existing clips work) with
animations for: idle, walk, run/charge, two swipes, ground slam (windup + impact), throw, roar, stagger/stunned loop,
death. Plus **boss music**, roar / slam / footstep sounds, a slam shockwave Niagara and a camera shake.

### New York level (built from the owner's post-apocalyptic NY scene)
Rain is our own (instanced streaks + `M_ZS_Rain`). Wanted to finish the mood: **rain ambience loop** (street, with
distant thunder), **rain splash** Niagara / ripple decal for puddles, a **wet-surface** material function or puddle
decals, and the 10 missing Textures.com maps from the .blend (`TexturesCom_Marble_FanPattern_1K_*`,
`TexturesCom_Concrete_WornWall_512_*`, `TexturesCom_Pavement_ExposedAggregate_1K_*`, and the scene's
`window shaders.png` / `window shaders normal .png`) if you still have them.
**Rubble / debris pack** (high-detail concrete rubble piles, broken bricks, rebar; Nanite or high-poly): the
scene's debris piles are low-poly by design and are the roughest-looking thing left in the street.
**Thunder** one-shots (2–4 variations) for the lightning, and a **wood / metal barricade break** sound for the
safehouse door and the window barricades (a board being ripped off, a board being nailed back).
**Camp ambience:** a fire crackle loop and distant city wind for the Rooftop.
**Camp props:** tents, crates, cots, a radio, cooking gear (any survival-camp prop pack).
**Movement foley:** footsteps (concrete, metal grate, dirt), a **slide** scrape loop, landing thumps.
**Props for the compound:** crates / pallets / shelving / lockers / desks / a generator (industrial or warehouse prop
pack) — the warehouse and rooms are mostly bare walls and pillars right now.
**Blood / gore VFX pack** (optional upgrade): our blood is procedural (own textures + particles); a pro pack with
flipbook spurts and wound decals would look even better.

### Later milestones
City block kit (M14), character creator parts on the Mannequin skeleton (M9), all special
zombies + gib meshes (M11), boss (M12), music + UI art (M14). Detailed specs get added here as each milestone starts.

## For the SEAL mission (Operation Ember Tide)

The mission was built from what the project already had; these are the gaps, most visible first. Nothing here has
been downloaded or bought.

1. **Rigged soldier characters** (UE mannequin skeleton if possible): a modern special-operations look for the team
   of four, and irregular fighters for the garrison. Today both sides wear the zombie game's survivor clothes.
2. **A desert compound kit**: mud-brick walls, houses, a gate, watchtowers, doors; tents and camouflage nets; market
   and yard clutter. Today the compound is plain boxes.
3. **Desert ground**: sand and gravel materials, dunes, rocks, dry scrub and a few trees.
4. **Vehicles with moving parts**: a military truck or light tactical vehicle with turning wheels and opening doors,
   or a helicopter for the insertion and extraction. Today it is a static civilian pickup.
5. **Animations**: rifle cover and lean / peek, hand signals, hit reactions, wounded on the ground, helping a man up
   and getting up, seated in and getting out of a vehicle, a grenade throw, a door kick.
6. **Voices**: the commander (Anchor), the driver (Mule) and three team mates; contact calls and orders. Today the
   radio is text.
7. **Recorded sound**: desert wind, a diesel engine, radio static and beeps, bullets cracking past, distant gunfire
   in open country. Today all of these are made in code.
8. **Effects**: a vehicle dust trail, bullet strikes in sand and mud brick, muzzle dust.

## Wanted next (highest impact first)

1. **More guns with first-person animations** — shotgun, SMG, LMG, sniper, a few pistols (any FPS weapon pack with
   arms animations, ideally on the UE5 mannequin). Only three guns exist, which makes the wall buys and the mystery
   box thin.
2. **Realistic blood & gore VFX** — Niagara blood spurts / sprays / mist with flipbooks, wound decals, and if
   possible a dismemberment kit with cut caps (stump meshes). Ours is procedural.
3. **High-detail city buildings** — the Rooftop skyline and New York backdrop use the Megascans kitbash towers; a
   higher-detail city pack (e.g. Epic's free City Sample buildings) would make the skyline far richer.
4. **Smoke / fire / ash VFX pack** — volumetric smoke columns and burning-building fires; ours are sprite puffs.
5. **Camp props** for the Rooftop (tents, crates, cots, radio, cooking gear) and **sounds** (fire crackle, wind,
   footsteps, slide, board break).
