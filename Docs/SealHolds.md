# How each gun is held

The owner's rule (31 December 2026): light and medium guns go **upright across the chest** whenever a man is not aiming,
standing, walking and running. Never out in front. Heavy guns sit lower. The right hand is on the grip by the trigger. If there is
a handle under the barrel the left hand grips it; if there is none, it cups the handguard from below. **Every gun has its own
hold.** Only the owner approves one.

## What real shooters do

| Subject | What is done | Where from |
|---|---|---|
| Right hand | High on the grip, web of the hand under the receiver, three fingers round it, index finger straight along the side until he fires | General practice |
| Vertical grip | Four fingers round it, thumb round the back or forward along the handguard | Wing Tactical and Palmetto State Armory foregrip guides; Wikipedia, "Vertical forward grip" |
| Angled grip | The hand wraps the sloped face, closer to the rail, wrist straighter | Same guides |
| Nothing under the barrel | The handguard lies in the palm, fingers up the right side, thumb up the left ("cupping") | General practice |
| Hand stop | Cupped as above, the edge of the hand pulled back against the stop | Same guides |
| Shotgun | Left hand under the fore-end, fingers round it | General practice |
| Bolt rifle, marksman rifle | Cupped nearer the magazine: the balance is there, not at the muzzle | General practice |
| Belt gun | Carried at the waist, weight on the sling, left hand on the carry handle or under the handguard, firing arm drawn back | General practice |
| Pistol | Right hand high, left hand wrapped over the right hand's fingers, thumbs forward; not aiming: both hands, close to the chest, muzzle down | General practice |
| Carry, not aiming | Butt low by the firing side's ribs, muzzle up past the other shoulder ("high" or "tactical" carry): quick, and it does not swing against the legs on the run | The Firearm Blog on carry positions, 8 April 2020; Marine Corps training pages (tactical and alert carry) |

"General practice" means common knowledge that was not checked against a page we could read in full.

## The table

Carry numbers live in `Source/Zombieshooter/Private/Seal/ZSSealHoldTable.inl`: the grip from between the collarbones (forward,
right, up, in cm) and how the gun lies. Left hand places live in `ZSGunHoldTableSeal.inl` and `ZSSealGunFit.inl`.

| Gun | Weight | Left hand | Standing and running | Aiming |
|---|---|---|---|---|
| Mk 18 | light | grips the vertical grip | upright across the chest | shoulder, grips the handle |
| M4A1 | medium | cups the rail; grips a fitted foregrip | upright across the chest | same hand |
| 416 | medium | cups the rail; grips a fitted foregrip | upright across the chest | same hand |
| SCAR | medium | wraps its moulded angled grip | upright across the chest | same hand |
| PDW | light | grips the fold-down grip | upright, closer to the body | same hand |
| Shotgun | medium | under the pump | upright across the chest | under the pump |
| Marksman rifle | medium, long | cups the handguard near the magazine | upright, grip a little further back | same hand |
| Bolt rifle | medium, long | cups the stock's fore-end | upright, grip a little further back | same hand |
| Light machine gun | heavy | under the handguard | at the waist; on the run muzzle up across the body | shoulder |
| Mk 48 | heavy | under the handguard | at the waist; on the run muzzle up across the body | shoulder |
| 9 mm submachine gun | light | cups the round handguard behind the suppressor | upright, close to the body | same hand |
| .300 carbine | light | cups the short handguard | upright across the chest | same hand |
| 7.62 carbine | medium | cups the rail; grips a fitted foregrip | upright across the chest | same hand |
| Long rifle, carrying handle | medium, long | cups the ribbed handguard | upright, grip a little further back | same hand |
| 5.56 marksman rifle | medium, long | cups the rail near the magazine | upright, grip a little further back | same hand |
| 7.62 chassis rifle | medium, long | cups the chassis ahead of the magazine | upright, grip a little further back | same hand |
| Self-loading shotgun | medium | cups the fore-end | upright across the chest | same hand |
| .50 rifle | very heavy | under the front of the receiver | at the waist, muzzle forward and left | shoulder |
| Cut-down machine gun | heavy | grips its own handle under the barrel | at the waist; on the run muzzle up across the body | shoulder, same handle |
| Folding-stock carbine | light | cups the short wooden handguard | upright, close to the body | same hand |
| Pistols: 9 mm, compact, both .45s | light | wrapped over the right hand's fingers | both hands close to the chest, muzzle down | arms out, two hands |
| AK (enemy) | medium | cups the wooden handguard | upright across the chest | same hand |
| SVD (enemy) | medium, long | cups the handguard | upright, grip further back | same hand |
| PKM (enemy) | heavy | under the receiver's front | at the waist | shoulder |
| Rocket launcher (enemy) | medium | round the tube ahead of the grip | slanted across the chest | tube on the shoulder |

## Fitted grips

The left hand goes to what is fitted: it closes round a vertical, stubby or angled grip and round the legs of a grip-pod, rests
against a hand stop, and goes back to cupping the handguard when the part comes off. `zs.Holds.Parts` in the studio fits one.

## Pictures

`ZSRaid holds 9 4` (standing), `10 4` (running) and `11 4` (aiming) photograph every gun on one man from the front, both sides, and
close to each hand. `zs.Holds.Options 0:1:2` adds the other two ways of carrying it, `zs.Holds.Only SF_RPG` limits the guns, and
`Saved/HoldTune.txt` tries numbers without a build. The log says how far each wrist is bent and how the gun lies.

## The owner's answers, 31 December

From the approval page. The pick of each gun is in `Picks` (`ZSSealHold.cpp`); ways A, B and C stay in the table for the page.

| Carried | Way | Guns |
|---|---|---|
| Standing | C, muzzle down across the chest | every rifle and shotgun, the PDW, the PKM, the launcher |
| Standing | B, across the body, muzzle a little up | Mk 46, Mk 48 |
| Running | B, nearly level | Mk 18, M4 bare, 416 with a grip, the shotgun |
| Running | C, muzzle down | M4 with a grip, 416 bare, Mk 17, PDW, Mk 11, Mk 13, the machine guns, AKM, SVD, the launcher |
| Running | A, lifted across the body | PKM |

Guns added since follow their nearest neighbour until the owner has seen them. Marked wrong, and changed: the left arm with the M4's
grip and with the PDW while running, the Mk 48 into the stomach, both pistols, the launcher while running.

**The pointing finger is on the trigger when he aims.** Each gun's trigger was measured on its own model (`ZSGunTriggers.inl`: the
front of the blade, half way down). Aiming, `EaseRight` settles the whole hand down the grip and tips the knuckles forward until the
finger can reach, and `ZSHandGrip::Apply` puts the pad of the finger on the blade. A new gun needs its row in that file; without it
the finger only bends by a fixed amount. Not aiming, the finger lies straight along the guard.
