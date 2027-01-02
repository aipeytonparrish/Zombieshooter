# The body standard

Read this before you make, import, animate or judge a person in this game. It is the owner's order of 31 December 2026: one
framework for body shape, body motion and body placement, so that floating and folded-up men do not come back.

## Why it exists

Twice in two days people were seen floating. The cause was not the animation. 171 of the 279 bodies and pieces of clothing had
no proper root bone: 34 had none at all, 137 had one with a wrong name (`root_001` and the like). A clip moves a man in two
parts: the **root** is his place on the ground, the **hips** go up and down over it. The game takes the root's travel away,
because the capsule does the travelling. On a body whose first bone was the hips it took the hips' movement away instead. They
stood at full standing height, whatever the clip did, and a man who bent low hung 20 to 45 cm over the ground.

## The skeleton

One skeleton for every person, player, team, enemy, villager and crew: `UE4_Mannequin_Skeleton`, 68 bones.

    root                      on the ground between the feet, 0 0 0, not turned, scale 1
      pelvis                  the hips
        spine_01 02 03        then neck_01, head; clavicle, upperarm, lowerarm, hand and the fingers from spine_03
        thigh, calf, foot, ball   left and right
      ik_foot_root, ik_hand_root

Rules:

1. The first bone is `root`, spelled so. No body without one, no `Armature`, no `root_001`.
2. The mesh faces +Y, the feet stand at height 0, 1 unit is 1 cm.
3. Clothes, gear and heads that are worn on a body carry the same full skeleton, in the same place.
4. Never change the skeleton asset itself: hundreds of the packs' clips hang on it.

## Who moves what

| Part | Moved by | Never |
|---|---|---|
| Capsule | the movement code | by a clip |
| root | nothing but the code's turn of the legs; a clip's travel is taken off it (`LockRoot`) | pinned on a body that has none |
| pelvis | the clip, scaled to this body (`HipsOf`), then the feet pass | held at its rest height |
| legs | the clip, then the feet pass puts the boots on the ground | stretched to reach |
| spine | the clip, straightened, turned to the gun | bent over 55 degrees on his feet |
| hands | the gun: each hand is put on its place on that gun (`Docs/SealHolds.md`) | left where the clip had them |

A clip made for another skeleton gets its hips through `HipsOf`. Do not play one any other way.

## The three gates

**1. The file, before it comes in.** `Tools/Body/fbx_root.py`. The importers call it through `body_standard.ready()`; it puts a
wrong armature name right and touches nothing else. A new importer must call it too, and `body_standard.refuse()` after the
import: a body that breaks the standard is not saved.

**2. The asset, in the project.** With the game and the editor closed (about a minute):

    sh Tools/Body/check_bodies.sh

It must end in `BODY FILES PASS` and `BODY ASSETS PASS`. Run it after any import of a body or of something worn.

**3. The man, in the game.** `UZSBodyWatch` looks at every person near the camera in every automated run (`-ZSNoSave`), or in any
run with `zs.Body.Watch 1`. It writes to the log:

    BODY WRONG: <who> (<body>), <doing what>: <fault> <number>; <clip>; at <where>
    BODY CHECK PASS (end): ... or BODY CHECK FAIL (end): ...

| It asks | A fault is |
|---|---|
| Is something of him on the ground? | nothing nearer than 5 cm for a whole stride |
| Is he in the ground? | both feet more than 9 cm under it all the time |
| Do his hips move when he walks? | less than 0.7 cm up and down |
| Are his hands on the gun? | more than 3 cm off, right or left |
| Aiming, is his pointing finger on that gun's trigger (`ZSGunTriggers.inl`)? | more than 1.5 cm off |
| Do planted feet stay where they are? | more than 45 cm a second; 65 at a run, where the toe is already leaving |
| Is his back straight? | more than 55 degrees over |
| Going on steadily, do his hips tip to and fro as a person's do? (a walk: 3 degrees, a run: 9) | more than 22 degrees from end to end |
| Does any layer fold him at the belt? | his hips more than 9 degrees away from what the clip itself does |

Any body with a wrong skeleton fails the run at once; so does more than 2 looks in 100 with a fault.

A raid in which nobody was near the camera proves nothing: read the number of looks too.

## Feet

`PlantFeet` (`ZSPlayerBodyMatch.cpp`) holds a foot that is down where it came down. A foot that no longer fits under him is picked
up and set down again, one foot at a time, from where it really stood. A foot that travels clears the ground by 3 to 5 cm, and no
foot goes into the ground. To see why a foot slides: `zs.Body.Trace 1` writes every frame of every man's feet to the log, and
`ZSRaid kill 200` then `zs.Soldier.Course 1` runs one man through starts, stops, turns and pivots and measures them.

Measured on the flat course on 31 December: 15.6 cm of slide a step before, 3.7 cm after.

## Hips

The bodies have proper hips: the same `pelvis` and thighs as the clips were recorded on, and sound weights round them. What looked
wrong (round 9) was the choice of clip: between a walk and a run there was no clip for the speed the team goes at, and the picker began
"run, slowing to a walk" again and again, which threw the hips 46 degrees to and fro. Now a jog plays the run at that speed, and the
forward lean is made in the chest, not at the belt. `zs.Soldier.CourseSteady 1` runs one man round at set speeds;
the game's log has his hips' height, tip, turn and sway beside the clip's own.

Running between covers had a second fault. The filmed run leans by itself (hips 11 degrees, chest 25). On top of it came a bend for running low,
another for going fast, and the hips were let down 18 cm: 30 and 51 degrees in the game, and the hips rolled 35 degrees from side to side where the
film has 17. Now the bends do not add up (`zs.Soldier.MMRush` 0.45): 14 and 31 degrees, and a roll of 16. The check holds a running man to 44 degrees of
lean, and to no more tipping of the hips than 5 degrees over what his own film has.

To see it: `ZSRaid look N 2 90` puts a camera beside the Nth of the team that goes along with him (180 = behind, 0 = before him).

## Where people are put

A person never stands on or in something loose. `AZSGameMode_Raid::BesideLoose` puts whoever was to stand on pots, a table or a
crate on the floor beside it. In `ZSSealMap.cpp` the list `Loose` names the furniture nobody may walk on. New furniture goes on
that list. `ZSRaid look N 0` (soldier) or `ZSRaid look N 1` (villager) puts a camera on the person the check named and says what is
under his feet.

## Before you say a body is right

1. Both checks above pass, and you have said how many looks the game run had.
2. You have looked at pictures of him standing, walking, running, crouched and aiming (`ZSRaid holds MODE WHO`: 9 standing,
   10 running, 11 aiming, 16 walking and aiming, 17 crouched and aiming, 18 creeping; who: 1 the team, 2 the enemy, 4 every gun).
3. You have seen it in the packaged game, not only in the editor.
4. Whether a hold looks right is the owner's decision, on the approval page. Numbers do not replace it.
