# The raid: a Navy SEAL squad mission (Operation Ember Tide)

> **Replaced on 29 December 2026** by Operation COLD LANTERN ([SealAfghanistan.md](SealAfghanistan.md)). Kept as a record.

Started 2026-12-16 20:12, built overnight as one round of 20 builds. In the code the mode is called **Raid**
(`Source/Zombieshooter/*/Raid`, classes `ZSRaid*`, map `/Game/ZS/Maps/L_Raid`, URL option `?game=Raid`).
The zombie modes, their maps and menus are untouched and still reachable; the raid is the first thing PLAY offers.

---

## 1. What we took from how SEAL teams work

Public sources only (Wikipedia, US Army battle-drill handouts, the SOF reference manual, a declassified patrol
leader's handbook, defence journalism; list at the end). This is game flavour, not a manual.

**The four-man element.** A SEAL platoon is 16 men, split into two squads or four elements. The jobs are skills,
and one man can hold two:
- **Point man (#1)**: navigates, leads the movement, first through the door.
- **Team leader (#2)**: second in the stack because he makes the first decision inside; carries the radio; calls the
  room clear. *This is the player.*
- **Breacher (#3)**: tools or charges, shotgun or launcher; opens the door.
- **Automatic weapons / rear security (#4)**: suppressive fire, last in the stack, watches the back. The corpsman
  (medic) and communicator duties ride on one of the four.

**Formations.** The wedge is the basic one (leader at the apex, about 10 m between men, tightening with the terrain).
The file is for night, alleys and wall lines: easy to control, fast, weak to the front. The line puts every gun
forward for the assault. Security is always all-round: at a halt each man takes a knee facing out and owns a slice of
the clock that overlaps his neighbour's. The more likely contact is, the slower and more careful the movement:
travelling, travelling overwatch, then bounding overwatch (one pair covers, one pair moves, never both at once,
rushes of three to five seconds from cover to cover).

**Doors and rooms.** The stack forms quickly and only for a moment; each man signals ready. The doorway is the
"fatal funnel": nobody stops in it. Breaches are mechanical, ballistic or explosive. Through the door #1 takes the
easiest corner, #2 the opposite one, #3 and #4 alternate; each stops at his "point of domination" within a metre of a
wall, never in front of a door or window, and owns a sector that stops short of his teammate. "Frag out", "short
room", and finally "clear" from the team leader. A man whose weapon stops takes a knee to stay out of the line of
fire. "Slow is smooth, smooth is fast."

**Under fire.** Return fire, take cover, call direction and distance ("contact, three o'clock, one hundred metres").
Breaking contact is bounding in reverse: a base of fire suppresses while the others move back.

**Words.** Prowords: roger, wilco, say again, standby, out. Common calls: contact, moving / set / covering,
reloading, last man, tango down. Raid words: every step of the plan has a code word on an execution checklist;
"jackpot" is the generic word for the target being found; "dry hole" means he was not there; "squirter" is someone
running from the objective; EKIA is enemy killed in action; PID is positive identification.

**Hand signals.** Halt (open palm, the team kneels facing out), freeze (raised fist), take cover (arm swept down),
rally (arm circling overhead), enemy in sight (weapon shouldered and pointed).

**The phases of a raid.** Warning order and the five-paragraph order (situation, mission, execution, sustainment,
command and signal) with a brief-back; insertion by helicopter or vehicle to an offset drop-off; movement on foot to
the objective by rally points; isolation (blocking positions and overwatch seal the target); the assault, usually 30
to 45 minutes on target; site exploitation and positive identification of the target (photo match, then evidence is
taken); exfiltration to a primary or alternate extraction point; debrief. Plans carry a turn-around time, a lost-comms
plan and a quick reaction force.

**Kit.** Suppressed short carbines with a reflex sight, laser, light and foregrip; a 9 mm sidearm; night vision;
fragmentation and stun grenades; plate carrier, helmet, headset radio, medical kit. In the desert the teams have used
patrol buggies, modified trucks and ATVs as well as helicopters.

**Tone and names.** "The only easy day was yesterday." Operations get two-word names, objectives come in themed sets,
blocking positions are numbered, call signs are a word and a number.

### How that shapes the game

| From the research | In the game |
|---|---|
| Four-man element, leader is #2 | You are the team leader with three AI partners: point, breacher, rear security / corpsman |
| Wedge in the open, file along walls | The squad follows in a wedge on open sand and closes to a file inside the compound |
| All-round security at a halt | When you stop, partners take a knee facing outward in their own sectors |
| Never stop in the fatal funnel | Partners never idle in a doorway or in your line of fire; they sidestep out of both |
| Stack, breach, points of domination | The BREACH order stacks the team on the door you point at, then they flow to opposite corners |
| Contact report: direction and distance | Partners call contacts by clock direction and range on the radio line of the HUD |
| Bounding overwatch | MOVE UP sends them forward to cover while you cover; they fire while you move |
| Execution checklist with code words | Mission phases each have a code word spoken by the commander |
| Jackpot, PID, site exploitation | Killing the leader is not enough: you confirm him at the body before "jackpot" is called |
| Offset drop-off, primary extraction point | The truck drops the team short of the compound; extraction is a different point |
| Suppressed carbines, dusk raid | Your own loadout and gunsmith stay; enemies hear unsuppressed fire from much further |

---

## 2. The mission

**Operation Ember Tide.** Afghanistan, the southern desert, dusk. (Chosen over Iraq, Iran and Kuwait because a
high-walled mud-brick compound standing alone on open sand is the picture of that war, and it is a compound that plain
original geometry can build honestly; night and dusk raids on such compounds are what SEAL teams were known for there.)

- **Your side:** a Navy SEAL team, call sign **Kestrel**. You are **Kestrel One**. Partners: **Mako** (point man),
  **Brick** (breacher), **Doc** (corpsman, rear security). The commander on the radio is **Anchor**. The truck is
  **Mule**.
- **The enemy:** an invented arms-trafficking militia, the **Sarab Network**. Its leader is known only by his
  alias, **the Broker** (objective name GARNET). 35 guards hold his compound. Everything about them is fictional; no
  real people, organisations, nationality or religion are depicted.
- **Code words (execution checklist):** AMBER (dismounted), BRASS (at the wall), COPPER (inside the compound),
  JACKPOT (the Broker confirmed), DELTA (moving to extraction), EMBER (extracted).

**Flow.** Briefing from Anchor, then the drive in at dusk and the dismount 125 m short of the compound (240 m until
17 December), the approach
on foot, the assault on the compound, confirming the Broker at his body, and the move to the extraction point where
Mule picks the team up. Success and failure screens. You die after four to five hits; ordinary guards die to three
or four rifle rounds; headshots kill.

**Defaults chosen for the owner (all easy to change):**
- The raid does not put your guns at risk: dying fails the mission but takes nothing from the armory.
- The old zombie modes stay in the game, below the raid on the PLAY page.
- Squad mates who go down can be helped up. Since 19 December you go back to the last checkpoint when you die
  (`zs.Raid.Checkpoints 0` makes your death end the mission, as it did before).

---

## 3. The 20 builds

Ordered so the game is playable end to end early (build 6), then deepened. Each build: code, compile, a real launch
with the test bot (`-ZSNoSave -ZSAutoShot=T`), a Fable review of the diff, fixes, a local commit.

| # | Build | State |
|---|---|---|
| 1 | The ground to stand on: raid game mode, desert at dusk, close over-shoulder camera with aim zoom | done |
| 2 | Body-cam feel: sway, step bob, turn weight (cvars), and lighter, quicker movement | done |
| 3 | Lean and peek: look and shoot round corners | done |
| 4 | Armed human fighters who shoot back; lethality both ways | done |
| 5 | The compound: walls, gate, houses, towers, cover | done |
| 6 | The mission end to end: phases, 35 guards and the Broker, confirm, extraction, success / failure, test bot | done |
| 7 | Guards that fight: cover, noise, alarm, search | done |
| 8 | The squad: three partners who follow in formation | done |
| 9 | The squad fights: cover, fire, contact calls | done |
| 10 | Orders: follow, hold, move up, breach; out of your doorways and your line of fire | done |
| 11 | HUD: squad plates, objectives, compass, radio line | done |
| 12 | The briefing from Anchor | done |
| 13 | The drive in: vehicle cinematic and dismount | done |
| 14 | Extraction: the truck returns, the fight to it | done |
| 15 | The garrison: posts, patrols, tower sentries, the Broker's bodyguard, the alarm's stages | done |
| 16 | Sound: radio voices, gunfire in the open desert, wind | done |
| 17 | Men down: partners can be dropped and helped up; friendly fire rules; grenades | done |
| 18 | Front end: PLAY offers the raid first; loadout and gunsmith with the new camera; debrief | done |
| 19 | Balance from real-damage bot runs; frame rate | done |
| 20 | Polish, full run-through, documents | done |

(What each build actually did is in section 4; where it all stands is in section 6.)

## 4. Build notes

Proof pictures for every build are in the shared notes folder (`proof/bNN_*.png`). "Tested" below means an
automated launch with `-ZSNoSave`, no errors in the log, and the save file's hash unchanged afterwards.

**Build 1 - the ground to stand on.** `AZSGameMode_Raid` (on the sandbox mode: no rounds, no zombies, nothing at
risk), the map shell `L_Raid`, and `AZSRaidTerrain`: a 1.3 km square of desert built in code from one height
function - dunes, a ridge between the drop-off and the compound, a flat pad for the compound, a track in from the
south, hills round the rim - with the sun 2.5 degrees up in the south-west, sky, clouds, dust haze and a grade.
Our own sand and mud-plaster textures and materials. The player is forced into third person with a much closer
shoulder camera that pushes in further on aim, keeps one jump and loses the wall-run and air dash, and carries the
active loadout without deploying it. Tested: spawns on the sand at the drop-off, NavMesh under all four probe
points, sprint 576 cm/s across the ridge, warps to the ridge and the extraction point land on the ground.
Not proven by test: how the camera distance feels in the hand.

**Build 2 - body cam.** The camera now moves like one worn on the body: slow breathing drift, a drop and rock on
each footfall, a roll into turns, a jolt when you are hit, grain / fringe / dark corners from the lens. It steadies
when you aim, and the crosshair is drawn on the true aim so it never lies. `zs.Raid.BodyCam` (default 0.5, the
owner's "half body cam") scales all of it and 0 turns it off. Movement is a little quicker: jog +8%, sprint +6%,
crouch +20%, faster starts and stops (`zs.Raid.Agility`). Tested: with the default the frame sits up to about half a
degree off the aim on the run and about a degree of roll, near zero while aiming; with the cvar at 0 it is exactly
zero; speeds 415 / 611 / 265 against 384 / 576 / 221. (After a last tuning pass the sprint figure is nearer one degree, a few tenths standing still.) Not proven by test: whether the amount feels right or queasy
to a person - that is a taste call for the owner (the cvar is live).

**Build 3 - lean and peek.** Hold Q / D-pad left or E / D-pad right and the survivor leans out that side: the
camera slides past the corner with the head, the picture tilts 6 degrees, the body tips 22, movement drops to a
shuffle. Tested against a wall placed in front of the player: standing square the shot lands on the wall 1.4 m away;
leaning (either side) the same aim lands 200 m downrange, i.e. you can look and shoot round a corner with only your
head and gun out. Not proven by test: how it feels on the stick, and whether E doubling as interact ever gets in the
way (it interacts whenever a prompt is showing).

**Build 4 - armed fighters and lethality.** Human fighters with rifles now exist: they stand a post, notice you
(slower at range, from behind not at all unless you are within a few metres), shout to each other, shoot in bursts
with tracers and muzzle flash, miss realistically, reload, shift position and drop to a knee, and go down as
ragdolls. Tested: three guards 12 m ahead with their backs turned never noticed a still player in 9 s; the test bot
then killed all three in about 3 s with 14 rounds (3-4 body hits each). Without god mode two guards at 15 m killed a
standing player in 2-4 s, five times out of five on exactly the fifth hit (100 -> 78 -> 56 -> 34 -> 12 -> dead).
Not proven by test: whether that pace is fair or just punishing once there are 35 of them (Build 19 tunes it;
`zs.Raid.EnemyAccuracy` is the dial), and the guards look like the survivors because no soldier models exist.

**Build 5 - the compound.** The Broker's compound now stands at the end of the approach: a mud-brick wall round a
70 m x 60 m yard with a gate, a back door and a collapsed stretch of wall as the three ways in; a gatehouse, a
barracks, a garage, a kitchen, a store and two watchtowers; low walls, crates and parked pickups to fight from; and
the main house, with an outside stair to a roof terrace and the Broker's room above. It is all built in code from
plain blocks in the mud-plaster material (there is no Middle-East building pack in the project: see the missing-assets
list), so it reads as mud brick at dusk but has no doors, furniture or detail. Tested: a path exists from the gate to
all 17 places that matter, including up the stair to the Broker's room; each of the three ways in is walkable
through its own opening; and the player can run up the stair.
The 35 guard posts and four patrol routes are laid out for Build 6 to man.

**Build 6 - the mission, end to end.** The mission can now be played from the drop-off to the end screen. The
compound is manned (35 guards at their posts and the Broker in his room), Mako, Brick and Doc start round you and
follow, and the mission moves through approach, assault, confirm and exfil with the code words passed on the radio
(AMBER, BRASS, COPPER, JACKPOT, DELTA, EMBER), an objective line and a marker on the HUD, and a plain result screen
for success and for failure. Dying ends the mission; there is no respawn. Tested: a test bot ("ZSRaid bot 2") played
the whole mission with god mode on, start to "MISSION COMPLETE", in 99 seconds with no errors; a second run took five
guard rounds' worth of damage and got "MISSION FAILED" with no respawn. What that bot run also showed, and Build 7
has to fix: at the first shot every guard in the compound, the Broker included, ran out of the gate toward the noise
and was shot down in the open in about 30 seconds, so the mission as it stands in this build is far too easy and
the Broker was confirmed outside his own wall. Not in this build: the briefing, the drive-in and the truck at the
extraction point (Builds 12-14); the squad only follows and shoots (Builds 8-10).

**Build 7 - guards that defend the place.** The guards no longer pour out of the gate. A noise sends only the
nearest few to look; the rest stand to at their posts facing it; the towers, the roofs, the bodyguards and the Broker
never leave; and nobody chases across the desert. Gunfire (or a guard who sees the team) raises an alarm that reaches
the whole compound a few seconds later; a suppressed shot is only a noise to investigate. In a fight a guard looks for
something to kneel behind and shoot over (a low wall, a crate, a parapet, a window sill), runs to it and works from
it, ducks when your rounds go past him, and only three guards at a time shoot to hit any one man while the rest fire
wide. Tested with the mission bot: before this build all 36 died outside the gate in about 30 s; now 34 of 38 deaths
were inside the wall, the dump shows guards "in-cover" and "ducked", the Broker was killed in his own room, and the
mission still completes (146 s with god mode; 142 s without it, the bot taking three hits). That last number says the
compound is now too easy for a bot that never misses and aims in a tenth of a second; it says nothing about a person.
Difficulty is Build 19's job (`zs.Raid.AimedShooters`, `zs.Raid.EnemyAccuracy`, `zs.Raid.EnemyDamage`), and it needs
the owner's play to judge. Patrol routes are laid out but not walked yet (Build 15).

**Build 8 - the squad moves as a team.** Mako, Brick and Doc now keep a formation instead of each chasing a
fixed spot beside you: a wedge behind you in the open, a file close behind you among the buildings, following the way
you walk rather than the way you look. They match your pace, close up when you sprint, each watch an arc when you
stop, and take a knee when you have been still a few seconds or crouch. In a fight they no longer get left behind:
a partner who finds you 13 m away breaks off and comes. Tested over a whole bot-played mission (2,691 samples): on
average 6.5 m from the leader, never more than 15.2 m, more than 15 m away 0.2% of the time; before the fixes in
this build the same run had them a mean 13.7 m away and up to 46.6 m. At a walk each man was within about a metre
of his place and kneeling when the leader stopped. A partner stood in the leader's line of fire 1.15% of the time
(Build 10 is about that and doorways). Not proven by test: how the formation looks and feels from over the
shoulder; that is the owner's to judge.

**Build 9 - the squad fights and talks.** In a fight the partners now use cover the way the guards do (kept
close to you), share out the targets instead of all shooting the same man, and go first for a guard who is shooting
at you. They talk on the radio line: contacts with a count, a direction off the way you are facing and a distance
("Two, front, 60 metres", "up high" for the roofs and towers), kills, reloads, being hit, you being hit, a man
down, and "Clear" when it has gone quiet. One voice at a time; urgent lines cut in. Tested with a bot-played
mission (god mode): 22 radio lines in 140 s, of every kind except "man down" (nobody went down), a partner seen in
cover in the fighter dump, team a mean 7.2 m from the leader, mission complete. The lines are text only: there are
no voice recordings in the project. This build also carries the fixes from Build 7's review (cover is re-checked as
you move round it, a truer test of what hides a kneeling man, suppression per round and not through walls, a real
cap on how many guards come looking). Those made the compound deadlier: the same bot without god mode, which got
through in Build 7, was killed at the gate in 38 s (five hits in eight seconds, standing in the open). Whether that
is right for a person is the owner's call; Build 19 tunes it.

**Build 10 - orders, doorways and the line of fire.** You can now tell the team what to do: 1 follow me, 2 hold
here, 3 move up to where I am looking, 4 breach where I am looking (pad: View tapped for follow/hold, held for move
up, held while aiming for breach). A partner answers on the radio and the HUD shows the standing order and a marker
where they were sent. A breach finds the way in between you and the place you pointed at (look through the gate and
it is the gate), stacks the team short of it, sends them through and out to both sides, and has them hold what they
took. Nobody is ever placed in a doorway, a partner who ends up fighting from one moves on, partners step out of
your line of fire while you aim or shoot and out of your way when you walk into them, and you and they pass through
each other so a partner can never block a door. Tested by script: hold (team stayed 26 m back, kneeling, 0.0 m from
their places), follow (back to within a metre of formation), move up (in place 24 m ahead, "Set."), a man 22 m
ahead in the line of fire stepped out of it when the leader aimed, and a breach at the gate (stacked, "Breaching!",
through, held). The three of them breaching a 35-man compound alone, with the leader standing back, were all
killed inside a minute: sending them in without you is a way to lose them, as it should be, but how survivable the
partners ought to be is a balance question for Build 19 and the owner. This build also carries Build 8's review
fixes: no stop-and-start behind a walking leader (they hold his pace), they crouch-walk with a crouch-walking
leader instead of bobbing down at every halt, backing away from a contact no longer swings the team in front of
your rifle, formation places stick instead of jumping along a wall, the stair no longer breaks the formation, and
a man who is brought up to the team arrives out of your sight at a place known to be clear.

**Build 11 - the mission's HUD.** The screen now tells you what a team leader needs and no more: under the
objective, the squad's standing order and a row for each man (how hurt he is and what he is doing: on you, holding,
moving, in contact, in cover, reloading, down) with the four order keys; call signs over your partners' heads when
they are near and a marker where a man is down; a compass tape across the top with the objective and the squad's
order marked on it; UNDETECTED or COMPOUND ALERTED under it; and a small body-camera stamp top right (REC, KESTREL 1
CAM 04, a clock that starts at 18:40 and runs with the mission). No guard count and no enemy markers: you find them
with your eyes and your team's callouts. Checked in pictures at 1600x900 on the approach, with the squad sent
forward, in a fight (rows showing IN CONTACT and RELOADING, the alarm word) and on the failure screen, which is now
clean (the old death text is gone). The first pass was too small to read; the text was enlarged. Not proven: how it
reads on the owner's screen and at 4K; the size and look are his to judge (the menus' look is not chosen yet, so
this is plain and in the game's existing fonts).

**Build 12 - the briefing from Anchor.** Pressing play on the mission now opens on the commander. Three pages,
read out a line at a time: SITUATION (the Sarab Network, the Broker, a walled compound, about thirty-five men),
MISSION (in, find him, confirm, out; where Mule drops you; the three ways through the wall; where he will be; the
extraction point; the code words) and YOUR TEAM (who they are, the four orders, how fast everyone dies, use the
walls and lean). Beside the text is a map of the compound from above, north up, drawn from the same numbers the
compound is built from: the wall, each building named, the main house in amber, the two towers in red, the three
ways in, the drop-off and the extraction. ENTER or A finishes the page, then turns it; after the last one the
mission begins. "Go again" from the end screen skips it. Checked: pictures of all three pages, then the mission
starting behind it; a normal test launch skips it. Carries the fixes from the reviews of Builds 10 and 11 (listed
in `Docs/EditorSetup.md`); after them, a move up order ended in a hold with all three men within 0.9 m of their
places, a breach ordered 35 m from the gate was placed at the gate, "man down" was said, and a full bot mission
still completes. Not proven: whether the briefing is the right length and tone (it is the owner's to read), and
there is no voice for Anchor, only text.

**Build 13 - the drive in.** After the briefing you are in the back of Mule, a pickup, with Mako, Brick and Doc,
crossing the dunes at dusk with the lights off. It is a short film in four shots: the truck coming up the track
through a long lens with the place and time on screen (SOUTHERN AFGHANISTAN, 18:38 LOCAL, OPERATION EMBER TIDE);
from the bed, over the team's heads and the cab, at the compound small on the horizon while Mule says two minutes;
from ahead as it brakes behind the last ridge while Anchor confirms the target is still there; and from behind the
team once they are on the sand, the truck beside them, as Mule says "This is you. Call DELTA and I come and get
you." The truck pulls away, the picture becomes your own over-the-shoulder view, and the mission begins exactly as
before. About 21 seconds; ENTER or A skips to the dismount. Checked in pictures of every shot (`b13_*`): the truck
follows the ground, the team rides in the bed, the hand-over to your own camera is clean, and skipping it lands
you on the ground with the team in its wedge. Not proven and for the owner to judge: the pacing and the camera
moves in motion (only stills were looked at). Honest limits: the truck is a civilian pickup prop with wheels that
do not turn, the men kneel in the bed in their ordinary crouch (there are no seated or climbing-out animations, so
the dismount is a cut), the dust is a borrowed steam effect, and there is no engine sound yet (Build 16).

**Build 14 - extraction.** Getting out is now the second half of the mission, not a walk. When the Broker is
confirmed Anchor tells you to get clear of the wall and call DELTA. The moment you are outside it Mule starts its run
to the extraction point 200 m east, and a patrol of eight comes in off the desert in two groups, from places you
cannot see, and keeps coming at you: the fight to the truck. Mule is on the point about 23 seconds after DELTA; the
objective becomes GET IN THE TRUCK. Stand at it for two seconds and you and every partner still on his feet are in
the back; the truck pulls away over the dunes while the camera watches from the sand, the word EMBER comes up, and
then the debrief. Checked with the bot in god mode, twice: a full mission from the drop-off (complete in 162 s; the
patrol appeared out of sight 127 and 130 m away and three of its men were shot on the way; Mule arrived 23 s after
DELTA; all four aboard) and a direct test of the way out (`ZSRaid exfil`); pictures `b14_*` and `b14x_*`. Not
proven: how hard the run to the truck is with real damage (the bot was invulnerable; Build 19 tunes it), and what
it feels like to be chased. A default taken for the owner: the patrol is eight men beyond the thirty-five, because
without them a team that has cleared the compound simply jogs to the truck; `zs.Raid.ExfilPatrol 0` removes them.
Also noticed: the bot had fired all 240 of its rounds by the end, so ammunition may be tight for a player too.

**Build 15 - the garrison.** The thirty-five are no longer thirty-five men standing at marks. Six walk rounds:
a pair in each yard and one man outside the wall on each side, so the way in changes from minute to minute. The two
towers hold lookouts who see further than anyone and, if it is they who see you, have the whole compound awake in
a second. Ten are the Broker's own: in and round the main house, harder to put down (four or five rounds, not three
or four), better shots, and they do not leave him. Four rest at the barracks and are sent to wherever the alarm was
raised. And the alarm now climbs in stages you can read under the compass: UNDETECTED, SUSPICIOUS (one of them has
gone to look at a noise, and a partner tells you so), SPOTTED, COMPOUND ALERTED, and LOCKDOWN once you are inside
the wall: the gate guards fall back, the men outside come in, the Broker goes to the corner of his room, and Anchor
tells you he is going to ground. Checked: a launch that listed every man (35: 6 on patrol and walking, 2 lookouts,
10 bodyguards at 135 health, 4 reserve), raised the alarm as a lookout would and watched the stages go by in the
log (alerted 1.2 s later, reserve sent, lockdown), and a full bot mission from the briefing to the truck. Not
proven: whether sneaking past patrols is actually possible or fun, and whether the lookouts are fair at dusk; both
need the owner's play.

**Build 16 - sound.** The mission was silent apart from gunfire, because the project owns no desert wind, no
radio noise, no engine and no bullet crack. Rather than leave it silent until those are bought, the game now makes
all four itself, in code, as it runs: a wind that gusts (and dulls when you step under a roof), the click, hiss and
closing static of a radio round every line anyone says, the truck's engine rising and falling with its speed, and
a sharp crack on the correct side when a guard's round goes past your head. Checked in a full bot mission from the
briefing: the log shows the sound running the whole time at a sane loudness (loudest sample two thirds of full),
the engine at speed during the ride, 22 radio lines keyed and 276 rounds cracking past in the fight. Not proven,
and it cannot be by a test: what any of it sounds like. These are synthesised stand-ins; the wind and the crack
should be believable, the engine is the weakest. The owner should listen and either turn each one up or down
(`zs.Raid.WindVolume`, `RadioVolume`, `EngineVolume`, `CrackVolume`) or replace them with real recordings. Still
missing and only recordings can fix it: voices for Anchor, Mule and the team.

**Build 17 - men down.** Until now a partner who ran out of health was simply dead. Now he goes down wounded:
he lies where he fell with a clock running (a minute and a half), the team calls it, and either you get to him and
stay beside him for three seconds or one of the others does it when the shooting lets him. A man can be put back
on his feet twice; the third time he is gone. Anyone still lying wounded when you reach the truck is carried
aboard. Your own fire now counts: your rounds and grenades hurt your partners (about a third of their damage, so a
careless burst costs something but does not kill), and they tell you. And grenades work in both directions: yours
kill guards within about four metres and wake the compound, and the garrison has three to throw at you if you sit
behind the same piece of cover for too long, with a shouted warning, a marker, and two seconds to move. Checked by
launches that shot partners down through the real damage path: one was helped up by a partner (6 s), one by the
player standing beside him (3 s, bar in the picture `b17_03`), three left alone bled out on time; one of the
player's rounds took 11.9 off a partner; a guard's grenade landed, hurt two partners and would have taken 44 from
the player (he was invulnerable for the test); pictures `b17b_01` (a man down, a partner kneeling over him) and
`b17b_02` (all three up again). Not proven: how any of it plays in a real fight, whether 90 seconds and three
grenades are the right numbers, and a fall-and-get-up that has no animation (he drops like a rag doll and is then
simply standing again). Defaults taken for the owner: friendly fire on at 35%; partners can be revived twice;
enemies have three grenades. Each is one console variable to change.

**Build 18 - the front end.** The mission can now be reached the way a player reaches it: PLAY on the main menu
shows Operation Ember Tide with its own picture, the map table lists it first (the zombie operations follow,
untouched), and its deploy page says plainly that nothing is at risk. In the mission the pause menu can restart it
or go back to the bunker. The end screen became a debrief: two columns, the mission and the team, and a last line
from Anchor that changes with what it cost ("Four out, four back..." down to "it cost us Mako"). Other guns were
tried with the close camera (pistol, SMG, scoped rifle, SCAR). The independent review of Build 17 found two things
its own tests had missed because they called the rules directly instead of playing them: the player's rifle rounds
passed straight through his partners, so friendly fire never happened in real play, and the grenade key did nothing
in this mode. Both are fixed and were then proven the real way: four real rounds took 44.8 off Brick with his
"Watch your fire, One!", and a thrown grenade went off as the player's. Checked by launches: the real menu path
(PLAY, Operation Ember Tide, DEPLOY NOW) into the briefing; the pause menu picture; restart; back to the bunker; a
full mission with the briefing and the ride ending on the debrief. Pictures `b18play_02` (map table), `b18play_03`
(deploy page), `b18pause_01`, `b18guns_02/05/06`, and the debrief at the end of `b18run`. Not proven: how the
debrief reads after a bad mission in real play (the verdict lines for lost men were not reached by the bot), and
whether the owner wants this mission to pay cash and XP (it pays nothing: a default taken for the owner).

**Build 19 - balance, ammunition, frame rate.** Measured first, then changed. The bot with real damage died on the approach twice running (29 s, 32 s), shot five
times in a few seconds from 60 m and more: the owner's rule is that four or five hits kill, not that the walk to the
gate cannot be made. So the rule stayed and the long shots changed: a guard's aim now falls away faster with distance
(`zs.Raid.RangeFalloff`), and there is a least time between two hits on the leader that grows with the shooter's
distance (`zs.Raid.HitSpacing`: a quarter of a second up close, about five seconds from 75 m). Up close nothing
changed: the bot that reached the house with empty magazines was dead in seven seconds.

The other half of the rule: three or four bullets for an ordinary guard. The log showed 4.5 rounds a man, because
limbs and distance cut a rifle round to as little as 13. A floor of 26 on each of the leader's single rounds
(`zs.Raid.MinRoundDamage`) brought it to 3.4 to 3.6; bodyguards went from 1.35 to 1.25 times a guard (five at most).

A person who hits with a third of his rounds cannot clear 35 men with 240 rounds, so the garrison's own ammunition
is on two crate stacks inside the wall: two seconds standing at one fills the spare magazines and gives back the two
grenades.

Frame rate with the cap off was 129 to 156 a second with up to 39 soldiers: nothing to fix. Test results after the
changes: real damage, run one SUCCESS in 152 s (hit five times in all, 34 of 35, squad 3 of 3); run two FAILED at
99 s inside the wall with 29 of 35 down and no ammunition left. Build 18's review fixes are in this build's commit.

**Build 20 - the last pass.** No new feature: the run a player makes, the last two reviews, and the papers. One
launch now starts in the bunker and presses PLAY, Operation Ember Tide and DEPLOY NOW, sits through the briefing
and the ride, plays the mission and reads the debrief: SUCCESS in 158 s, 34 of 35 down, the squad three of three
(pictures `b20final_*`). The test bot learned to fetch ammunition from the garrison's tins when it runs dry, which
is what a person would do, so the real-damage runs measure the fight and not the magazine count: with the final
code, one run FAILED at 89 s inside the wall (seven hits taken in all), one was a SUCCESS in 174 s (four hits,
filled up twice), and a third FAILED at 111 s with 34 of the 35 down. One in three for a bot that stands in the
open is about where a hard mission should be; a person's own number is for the owner to find. Dead City was also
deployed from the map table in a test, to see that the zombie operations still start as they did. From Build 19's review: the three-shooter rule now holds at long range too (a guard out of turn
has a floor of 4 in 1000 on his chance, not 2 in 100), the mission's frame-rate line starts at the dismount, and
the round flag is taken at the top of the damage function. The debrief's last line shrinks to fit a narrow screen.
Build 20's own review was done before its commit (no must-fix; two points about the test bot's dry state, applied).
Section 6 below is where the whole thing stands.

## 5. Sources read for section 1

en.wikipedia.org: Fireteam, Bounding overwatch, Close-quarters battle, Five paragraph order, United States Navy
SEALs, Door breaching, Procedure word, Multiservice tactical brevity code, Military call sign, Raid (military),
Sensitive site exploitation, SOPMOD, Desert Patrol Vehicle, Battle of Mogadishu (1993), Operation Red Dawn, Killing of
Osama bin Laden. irp.fas.org SOF reference manual chapter 4. US Army ROTC handouts on room clearing, movement
formations and common battle drills (boisestate.edu, elon.edu, uakron.edu). The US Navy SEAL Patrol Leader's Handbook
(archive.org). arsof-history.org on Objective Beaver. pewpewtactical.com on hand signals. wearethemighty.com on room
clearing. hppr.org on military slang.

---

## 6. Where it stands after the 20 builds

### How to play it
OPERATIONS on the main menu, then **Operation Ember Tide**, then DEPLOY NOW. Anchor briefs you
(three pages and a drawn map; ENTER / A to go on), Mule drives you in (about 21 s; ENTER / A skips it), and you get out
125 m short of the gate, behind the ridge, with Mako, Brick and Doc. (Section 7 has what changed on 17 December.)

| | Keyboard | Pad |
|---|---|---|
| Lean left / right | Q / E (E leans when there is nothing to use) | D-pad left / right |
| Aim (the camera comes in tighter) | right mouse | LT |
| Orders: follow, hold, move up, breach | 1, 2, 3, 4 | View: tap = follow / hold; hold = move up (breach while aiming) |
| Grenade (two; more at the ammunition tins) | G | RB |
| Help a man up | stand by him three seconds | the same |
| Ammunition | stand at the pale tins two seconds | the same |
| Pause: resume, restart, back to the bunker | Esc | Start |

### Proven by test (automated launches; the save file's hash unchanged after every one)
- Every build compiled with no errors and ran with no log errors, crashes or falls through the map.
- The whole path in one launch: PLAY, the map table, DEPLOY NOW, the briefing, the ride, the dismount, the approach,
  the assault, the Broker confirmed at his body, the move to extraction, the ride out, the debrief.
- With real damage the test bot has both finished the mission and died in it; with damage off it finishes every time
  (35 guards, usually 33 to 35 down, the squad three of three).
- Lethality: the fifth guard hit kills you; a guard takes 3.2 to 3.6 of your rounds on average (bodyguards up to five).
- The squad: follows in a wedge or a file (about 7 m from you on average), takes cover, shoots, calls contacts,
  obeys the four orders, clears doorways for you, and was in your line of fire 0.2% of the time in a bot run.
- Partners go down, are helped up by you or by each other, and are lost the third time or when they bleed out.
- Your rounds and grenades hurt your own men at 35%, and the debrief counts it.
- The garrison: posts, six men walking rounds, two tower lookouts, ten bodyguards, four in reserve, the alarm in five
  stages, three grenades, a patrol of eight that cuts in on the way out.
- The front end: the mission first on PLAY, the zombie operations listed after it and deploying as before; the pause
  menu's restart and back-to-the-bunker; the debrief with Anchor's last word.
- Pistol, SMG, scoped rifle and battle rifle with sights and attachments work with the over-the-shoulder camera.
- Frame rate with the cap off: 129 to 156 a second with up to 39 soldiers.
Checked by reading the code and by an independent review, not by a test (test launches cannot write the save at
all, so an unchanged hash proves nothing about this): the mission writes nothing to the profile - no cash, XP,
contract progress, or loss of weapons. Worth one look by the owner: note the cash and a weapon's level, play the
mission once, and see that both are the same.

### Not proven: needs the owner's hands
- **Camera feel**: how close is right (`zs.Raid.CamDist`, `CamSide`, `CamUp`, and the `CamAim*` three for the zoom).
- **Body cam**: `zs.Raid.BodyCam 0.5` is half; 0 is none, 1 is all of it. Whether half is comfortable for an hour.
- **Lean**: how far the camera and the body go (`zs.Raid.LeanCam`, `LeanBody`, `LeanRoll`), and E doubling as use.
- **Difficulty**: the bot never misses and never hides, so it is a measure, not a player. The dials are
  `zs.Raid.EnemyAccuracy`, `RangeFalloff`, `HitSpacing`, `AimedShooters`, `EnemyDamage`, `EnemyHealth`.
- **The squad as company**: whether they feel like partners or like followers; how often they say things.
- **The ride in**: it is a camera on a moving truck with fixed wheels; nobody is animated sitting or getting out.
- **Sound**: every mission sound is made in code (wind, radio click and hiss, engine, rounds cracking past). The
  radio is text only: nobody speaks.
- **A pad** in the mission (the bindings are the game's own; the orders on View were tested only by command).

### Every default chosen on the owner's behalf
- Country and hour: Afghanistan, the southern desert, dusk. Operation name: Ember Tide.
- Names: team Kestrel (you are Kestrel One), partners Mako, Brick, Doc; commander Anchor; the truck Mule; the enemy
  an invented militia, the Sarab Network, led by "the Broker"; code words AMBER, BRASS, COPPER, JACKPOT, DELTA, EMBER.
- The vehicle is a civilian pickup from a pack already in the project (no military truck or helicopter exists).
- The old zombie modes stay, listed after the mission. Removing them is the owner's decision; nothing was removed.
- The mission pays nothing and risks nothing: it reads the active loadout (or hands out an M4 and a P9) and writes
  nothing to the profile.
- The mission fails only when you die. Partners can be helped up twice (90 s to reach them the first time, 54 s
  the second); the third time they are lost. Men lying wounded are carried aboard at extraction.
- Friendly fire from you: 35% (`zs.Raid.FriendlyFire`); partners never hurt you or each other.
- Two grenades for you; three for the garrison, thrown at a man who stays put behind something for six seconds.
- A patrol of eight beyond the 35 comes for the extraction.
- You regain health after seven seconds without a hit (the owner asked for four to five hits, not for no recovery).
- Ammunition can be taken from the garrison's tins inside the wall as often as you like.
- The catalog's first entry and the PLAY card's text and picture changed; nothing else in the menus was restyled.
  (Superseded on 17 December: the whole front end is now the SEAL game's - section 7.)
- Orders are read from keys 1 to 4 directly and are not in the rebinding screen.

### Known limits
- The fighters and the team wear the survivors' clothes from the zombie game (hoods, gas masks): there are no
  soldier models in the project. The buildings are plain mud-coloured boxes; the ground is one sand material.
- No animations for leaning the body fully, being wounded, getting up, sitting in or leaving a vehicle, throwing a
  grenade, or kicking a door: poses are blended from what exists.
- The dust behind the truck is the bunker's steam effect, tinted.
- A revived man stands up without a get-up animation. Partners can be walked through (so they cannot trap you in a
  doorway), and the truck does not avoid a partner standing in front of it.
- Each build's independent review landed after its commit, so its fixes are in the next build's commit (each
  commit message says which review it carries).
- Files shared with the zombie modes that were touched (every change is guarded to the mission or additive):
  `ZSWeaponComponent.cpp`, `ZSWeaponBase.cpp`, `ZSGrenade.cpp`, `ZSHealthComponent.h`, `ZSPlayerCharacter.*`,
  `ZSPlayerController.*`, `ZSCameraComponent.*`, `ZSMovementComponent.*`, `ZSPlayerBodyAnimInstance.*`,
  `ZSInputSet.*`, `ZSHUD.*`, `ZSLevelCatalog.cpp`, `ZSBunkerMenus.cpp`, `Zombieshooter.Build.cs`,
  `Config/DefaultGame.ini` (one cook line) and `Config/DefaultEngine.ini` (two lines).

### Assets worth getting (nothing was downloaded or bought tonight)
See `Docs/AssetRequests.md`, "For the SEAL mission". In order of what it would change most: rigged soldier
characters; mud-brick compound buildings and desert ground; a military truck or helicopter with moving parts; cover,
lean, wounded, get-up, vehicle and grenade animations; recorded voices for Anchor, Mule and the team; recorded
desert wind, engine, radio and bullet-crack sounds; a dust-trail effect.

## 7. The SEAL front end, pace and gunfire (17 December, afternoon)

The owner asked for the menus to feel like a Navy SEAL game with nothing of the zombie game or the apocalypse left in
them, the body cam's motion a little less, the drop-off closer to the compound, a slower and more tactical pace, and
gunfire that hits hard. What was done:

**The front end** (`Bunker/ZSFrontEndGameMode.*`, `ZSBunkerMenus.cpp`, `ZSHUD.cpp`'s menu drawing):
- The main menu now stands over a staging area in the mission's own desert at dusk (`L_Raid?game=FrontEnd`): your
  operator in the middle, Mako and Doc standing and Brick behind him, an eight-wheeled armored vehicle parked behind
  them (the owner's M1134 model; the pickup if it is not imported), ammunition cans, crates, a generator and a work
  light on the sand, and a fill light on the team. The camera looks north-east with the low sun behind it, so the
  team and the dunes are lit (`zs.FrontEnd.Yaw`; -80 looks into the dusk with the compound on the horizon instead).
- The same layout as before (a list on the left, the operator card top right, a detail card under it) in field
  colours: near-black olive panels, cool white capitals, olive-grey rules and one sand-coloured signal for the
  selection and headings. No firelight or embers. The title is KESTREL (the team's name) under NAVY SEAL OPERATIONS,
  with a small two-chevron mark of our own; the subtitle is TASK UNIT KESTREL / SOUTHWEST ASIA.
- Main menu: OPERATIONS (a picture card at the top, the way modern military shooters lead with their main mode),
  LOADOUT, GUNSMITH, OPERATOR, QUARTERMASTER, OPTIONS, QUIT. The zombie game's stash,
  contracts and operations are out of sight (nothing deleted). OPERATIONS lists Ember Tide (Afghanistan, playable)
  and three marked CLASSIFIED and in development: Night Lantern (Baghdad), Stone River (Anbar, Iraq) and Glass Harbor
  (the Kuwait coast), each with a two-line brief. Under the list a theatre map of Southwest Asia (drawn in code: the
  Gulf and Makran coasts, dashed borders round Iraq and Afghanistan, a 5-degree grid) marks the four places; the
  selected one pulses and its coordinates show in the corner.
- The DEPLOY page's detail is a MISSION DOSSIER: objective, intel, insertion, time and orders.
- The menu camera drifts slowly by a few centimetres and under a degree, like a hand-held shot (`zs.FrontEnd.Drift`).
- Two low sandbag walls make the staging area a position: one in the right foreground beside the kneeling Brick, one
  behind Mako (`zs.FrontEnd.Sandbags`, `zs.FrontEnd.BagLines`, `zs.FrontEnd.BagTint`). They are the checkpoints'
  single bags, laid three courses high, matte and tinted desert tan in the menu only (the pack's "roughness" map is
  really a glossiness map, so its bags look wet everywhere else; the shared material is unchanged).
- The quartermaster, gear and body pages say operator, field and quartermaster instead of survivor, run and camp. In
  the SEAL menus the bodies are CBRN Scout, Plainclothes, Contractor, CBRN Tech, Night Watch and Modular, and the
  zombie-flavoured gear is renamed or reworded (Assault Pack, Climbing Rig, Breaching Axe, Respirator; no rot or
  raiders); the armor figures stay. The catalogs keep their old names for the zombie modes.
- DEPLOY NOW on Ember Tide shows a title card (DEPLOYING / OPERATION EMBER TIDE / SOUTHERN AFGHANISTAN) for a moment
  before the mission loads. Bottom right of the front end: a status line (secure link, FOB Sandpiper, the local time).
  Over it on the main menu, the SQUAD: Kestrel One (team leader), Mako (point), Brick (breacher) and Doc (corpsman),
  all READY (`zs.MenuSquad`).
- The card top right is KESTREL ONE with a Navy enlisted rank by level (Seaman to Master Chief Petty Officer), XP,
  FUNDS and ARSENAL (weapons owned). Every menu's breadcrumb reads KESTREL; the pause menu in the mission uses the
  same look. The QUARTERMASTER no longer offers to buy the zombie game's loot.
- Mako, Brick and Doc wear a field kit on the modular body (balaclava or head wrap, shemagh or face wrap, dark top,
  field cargo, pouches, radio) instead of the gas-mask survivor bodies, in the menu and in the mission
  (`zs.Raid.SealKit`). (Fixed after an independent review: the kit's face version of that body has its own
  skeleton, so putting it on replaced the animation the soldier steers; until the fix the partners did not walk,
  aim, kneel or hold their rifles.)
- At base your operator is shown in the team's issue (black head wrap, long shemagh, dark top, field cargo, pouch
  belt, radio) instead of the gas mask. Nothing is saved by it. OPERATOR's first tile switches between TEAM ISSUE and
  OWN LOOK (your saved look, which you can change piece by piece as before; the choice is kept in the look's
  `LookVersion`, 2 = own look). (Since section 8 you wear the team issue in the mission too, with both hands on
  every gun; before that the mission kept your saved look, because the modular body's rifle hold was wrong.)
  The issue's head and face pieces can be tried without a build (`zs.Military.IssueHead`, `zs.Military.IssueFace`,
  gear ids); the night balaclava was tried and turns lilac under the menu's key light, so the black wrap stays.
- How it opens: a game launched without a map opens the desert front end directly (`GameDefaultMap` and
  `LocalMapOptions`); the editor still starts on the rooftop, and the rooftop safe house sends Play to the desert.
  `zs.MilitaryFrontEnd 0` brings back the zombie game's front end on the rooftop (the desert front end sends you
  there). Coming back from the mission lands in the desert front end; the mission's pause menu and end screen say
  "back to base" instead of "bunker". (Fixed on the way: the way home checked for a map named with its
  `?game=FrontEnd` option, found none and restarted the mission instead; `ZSLevelCatalog::OpenBase` now splits the
  option off. The zombie modes' end of run uses it too.)
- The mission briefing's map said the drop-off was 200 m south; it now says 125 m.
- Sound: the desert wind from the mission (made in code) blows under the menus, and under it a low drone made in code
  (A and E low down with a faint minor third, swelling slowly through a low-pass, and a far-off thump every 2.6
  seconds): tension, not a tune (`zs.FrontEnd.Drone`, 1 = as tuned, 0 = off). Measured twelve seconds in: peak 0.34
  of full scale with it, 0.31 without (the wind's gusts are the loudest thing). There is still no music.

**The mission:**
- The body cam moves 5% less (`zs.Raid.BodyCam` 0.475, was 0.5).
- Mule drops the team 125 m south of the gate, 25 m short of the ridge crest (it was 240 m); the truck's road in is
  re-laid on the worn track.
- Everyone moves at 90% of the old speed - you (jog, sprint, crouch) and every soldier on both sides
  (`zs.Raid.Pace` 0.9; 1 = as before; read when each man is made, so it takes effect on the next mission).
- Gunfire: your gun is 35% louder (`zs.Raid.GunVolume` 1.35) and every other gun 25% louder
  (`zs.Raid.TheirGunVolume` 1.25). Each of your shots weighs 30% more (`zs.Raid.ShotWeight` 1.3: a deeper, louder
  echo, more dust off the ground from heavy guns, a harder camera jolt). Under every shot in the mission - yours, the
  team's and the enemy's - a layer made in code adds a low thump that drops in pitch, a short body, the long roll of
  the report off the dunes and a slap from the nearest dune face; other men's shots arrive late by their distance
  (sound crosses a kilometre in three seconds), quieter, darker and from their side. Grenades get a long, low roll
  (`zs.Raid.ShotBoom`, 1 = as tuned, 0 = off).

Two smaller fixes from the same review: the DEPLOYING card gives way to the menu if the mission has not opened
after 8 seconds (it could stay up for good), and a station dressed for the desert hides its furniture even when the
Hong Kong pack is missing.

**Checked by test runs** (all with the save untouched): the front end, every page named above, the theatre map, the
switch between team issue and own look, deploying from the menu into the mission (it starts 125 m from the gate),
and whole missions won by the test bot with the new gunfire (peaks at 0.73 of full scale, so no clipping); after the review fixes,
Brick kneeling with the rifles in the partners' hands, a mission with the squad taking 11 of the 35, leaving the
mission for base from the pause path, the squad list, the renamed bodies and gear, the drone's level, and a last
run from the menu through OPERATIONS and DEPLOY NOW to a won mission (160 s, all three partners up).

**Not proven:** how the new gunfire sounds on the owner's speakers (the tests can only check that it plays and how
loud its peaks are); the uniform switch on the owner's real profile (tests never save); the M1134 model's licence
(it came from the owner's own CGTrader download; the store's page could not be read to confirm the licence).

## 8. Hands on every gun, bugs, and five additions (17 December, evening)

**The uniform in the mission.** You now wear the team issue in the mission as at base (OWN LOOK still gives your
saved look). The modular body holds every gun properly:
- **The hold is worked out from the gun.** Each gun names its grip bars (pistol grip, handguard, vertical grip). Each
  hand's wrist goes where the palm meets its bar, and each finger joint bends until it touches the bar, so the fingers
  close round it. The trigger finger lies along the frame and goes onto the trigger when you fire; the thumbs close
  too.
- **All 18 guns** were photographed aimed and at the low ready, on the uniform and on the survivor body.
- **Finger bends are counted from a straight finger, not the rest pose.** The survivor body rests with its fingers
  half closed, so they used to be lifted off the handguard. A thumb resting more than 45 degrees off the line of the
  hand is laid in first (`zs.Grip.ThumbSplay`).
- **New grip defaults:**

  | Setting | Was | Now |
  |---|---|---|
  | `zs.Grip.RightBehind` | 0.35 | 0 |
  | `zs.Grip.RightAlong` | 0.4 | 0.72 |
  | `zs.Grip.GuardAngle` | 35 | 60 |
  | `zs.Grip.GuardTilt` | 35 | 25 |
  | `zs.Grip.LeftAlong` | 0.45 | 0.72 |

  `zs.Grip.Debug 1` draws the bars, the hand targets and each palm.
- **Low ready, pulled in:** the long guns' low ready sits 10 cm higher and 14 cm closer, muzzle 34 degrees down (was
  24), and the support elbow bends instead of the arm reaching out straight. It can be tuned without a build:
  `zs.Hold.LowReady 4_15_-30_-34_12_-6` gives the sight's place from the head (forward, right, up, cm), then pitch,
  yaw and roll. Underscores, because the console keeps only the first word of a list. Was `18_17_-40_-24_16_-8`.
- **The pistol's low ready:** both hands hold it low in front of the chest, muzzle down and ahead. Before, it hung
  behind the hand. This applies to you and to every soldier.
- **The partners' rifles sit in their hands.** Collection guns carried by soldiers were drawn about 22 cm off their
  hands: their parts rode a hidden first-person rig that kept playing its own idle. Soldiers' guns no longer use that rig.

**Bugs fixed:**
- **Mission HUD:**
  - The ammo card no longer shows loot rarity or gun level and XP.
  - The grenade pips show the mission's two, not four.
  - Low health reads "CRITICAL - GET TO COVER", not "BLEEDING OUT".
- **Debrief and verdict:**
  - On a failed mission, a partner still down is listed as DOWN, not "DOWN, CARRIED OUT".
  - Anchor's verdict on a failure is a whole sentence and says when the Broker was hit but not confirmed.
- **The squad:**
  - It calls "We're in. Clear." only when every man reached his place.
  - A partner who kept up on his knees with a sprinting leader no longer crawls at sprint pace once stopped.
- **Grenades:** in the mission they leave no blood pool.
- **Front end:**
  - The zombie hub's card no longer flashes for a fifth of a second before the front end opens.
  - The menus lose their last zombie and market wording: the quartermaster, no "rarer guns drop from zombies", no
    "plated infected".

**Five additions:**
1. **Suppression.** Every enemy round that cracks past your head closes the view in, smears the lens edges, brings up
   the heartbeat and jolts the body cam; the nearer it passed, the harder. It holds while the fire keeps coming and
   lets go about a second after it stops (`zs.Raid.Suppression`, 1; 0 = off).
2. **Guards noticing you.** A guard who has started to notice someone gets a chevron over his head, filling from
   white through amber to red as he grows sure. Off screen it is a wedge round the sight, pointing his way. It goes
   when he raises the alarm (`zs.Raid.Awareness`, 1; 0 = off).
3. **A flashbang on the breach.** On the breach order the team calls "Flash out!" and one goes in about five metres
   past the way in. 1.2 s later it bangs: a white flash, and every guard who had it in view is blind for 2 to 4.5
   seconds (he neither sees nor shoots), then keeps his head down. Your screen whites out if you were facing it
   close by (`zs.Raid.BreachFlash`, 1; 0 = off).
4. **The alarm.** When the alarm goes up, a siren made in code winds up and down from the compound for about a minute,
   quieter under a roof (`zs.Raid.SirenVolume`, 1). Searchlights on the two watchtowers come on and sweep the
   ground outside the wall (`zs.Raid.Searchlights`, 1; 0 = off). They cast no shadows.
5. **"Kestrel One is down."** When you die the body falls and the rifle drops beside it. The camera rises off you and
   turns slowly above the body for 2.8 s, under a red wash with the words and the team's radio call, before the
   debrief comes up.

**Checked by test runs** (the save untouched on every one):
- The hold on all 18 guns, aimed and relaxed, on both bodies.
- The partners kneeling with their rifles.
- The pistol held both ways.
- The suppression and the guard chevrons with test guards.
- The siren and lights on a raised alarm (logged), and the flashbang from a breach order (logged) and close up.
- The death camera to the debrief.
- The front end opening straight onto its menu.
- A whole mission played by the test bot.

**Not proven:**
- How the siren sounds on the owner's speakers.
- Whether the searchlights read at dusk from the drop-off: at 125 m they did not show in the pictures, so they were
  raised to 600,000 candela; not yet seen close up.
- Whether the new low ready suits the owner's eye.
- Reloads with the new grip. The left hand still goes to the magazine as before, but no reload was photographed.


## 9. The twelve-hour pass (18 to 19 December)

The owner played the mission and asked for: a left-handed hold on the left shoulder, Gears-style cover with the back
to the wall, bodies that no longer look like "gremlins", proper death falls instead of bodies flying, much better
graphics, 25 to 30% less camera movement, a slower, more tactical pace (70% realism, 30% arcade), a mission that says
what to do at every step, a real vehicle with turning wheels, civilians who must not be hit, and more guns. Call of
Duty campaign footage was studied by watching it in the browser (downloading YouTube videos breaks its rules); the
notes are in the shared notes folder as `cod-study.md`.

**The mission now tells you what to do.** Every step has an objective, a "NEW OBJECTIVE" banner and a marker:
move up on the compound, clear the main house, find the Broker and take him down (the marker says "upstairs" when he
is a floor above you), take the Broker's ledger off the floor beside him, get the team to the extraction point, get
aboard Mule. If you stall, a partner tells you where to go ("He's not on this floor. He went up - take the stairs.").
Radio lines are subtitles at the bottom of the screen.

**Camera, pace and handling.**
- Camera movement is 28% lower overall (`zs.Raid.CameraMotion` 0.72): bob, sway, tilt, shot kick, the body cam,
  hits and landings. The lens look (grain, fringing, dark corners) stays.
- Everyone moves at 82% of the old speed (`zs.Raid.Pace` 0.82, was 0.9).
- Guns handle heavier: aiming in, firing out of a sprint and reloading take 1.2 times as long (`zs.Raid.Handling`).

**Cover.** In cover you turn side-on with your back to the wall, looking along it, and the shoulder leans into it
(`zs.Cover.BackToWall`, `BackAngle` 32, `WallLean` 9). You ease in rather than snap (`zs.Cover.TurnSpeed` 8). The
camera pulls out so the body against the wall is in full view (`zs.Raid.CoverCamPull` 1.75). A prompt shows when a
wall is in reach.

**Left-handed on the left shoulder.** Swapping shoulders also swaps hands: the gun dips across the chest for 0.3 s
and comes up on the left shoulder, held left-handed; swap back and you are right-handed again (`zs.Raid.Lefty`).

**Deaths.** A man shot dead falls through a death clip picked by where the round came from, then goes limp to settle
(`zs.Raid.DeathAnims`, `zs.Raid.DeathSettle`). No push sends him flying. Grenade blasts throw bodies and blood
outward along the ground, not up.

**Bodies.** The thin, stretched "gremlin" look came from every body being stretched to the stock mannequin's bone
lengths; each body now keeps its own proportions. Your body and your team are always drawn at full detail, and so is
every fighter within 30 m (`zs.Raid.CloseLOD`, `zs.Raid.DetailRange`). The Sarab Network's fighters wear local
clothes on the modular body (face wraps, shemaghs, pouch belts) instead of survivor gas masks (`zs.Raid.MilitiaKit`).

**Picture.** A grittier grade: film grain, more contrast, a little less colour, warm highlights over cool shadows
(`zs.Raid.Grit`). An anamorphic lens: bright lights throw long thin horizontal streaks (`zs.Raid.Anamorphic`).
Sharper texture detail at a distance (`zs.Raid.Sharpen` 0.65). The ground and the mud walls use 4K materials made
from the owner's landscape pack (FC_CS_Nature) by `Tools/Import/create_raid_hd_materials.py`
(`zs.Raid.HDMaterials`). Your own muzzle flash is 45% of everyone else's, because a flash a metre from the camera
washed out a quarter of the screen (`zs.Raid.OwnFlash`).

**Guns.**
- **Sound:** gunshots are the owner's WeaponVerse recordings, each gun at close range and at 25, 100 and 300 m, each
  with its own echo (`zs.Raid.Recorded`). A far shot's report arrives late, at the speed of sound
  (`zs.Raid.SoundDelay`).
- **Effects:** muzzle flashes, ejected brass and bullet strikes per surface (sand, stone, concrete, metal, wood,
  flesh) come from the owner's Realistic Gun VFX pack (`zs.Raid.GunFX`). Blood pools and splatter use the
  RealisticBlood pack (`zs.Raid.PackBlood`). The sounds and effects are loaded with the mission, so the first shot
  does not stall.
- **Six new guns** from the Ultimate Modular Guns bundle, imported by `Tools/Import/import_modular_guns.py`, each with
  its own grip fitted and checked in pictures:

  | Gun | Kind | Armory price | Level |
  |---|---|---|---|
  | AKS-74 | rifle | 1400 | 3 |
  | AKS-74 Tactical | rifle, 60-round drum | 2000 | 6 |
  | MP5 | submachine gun | 900 | 1 |
  | A15 Carbine | rifle | 1200 | 2 |
  | UMP45 | submachine gun | 1500 | 4 |
  | T21 Bullpup | rifle | 1900 | 5 |

- **Taking a dead fighter's rifle:** look at it and **hold** Interact (about half a second; a bar fills under the
  prompt). It swaps for the gun in your hands for this mission only. If you already carry that gun, the prompt says
  "HOLD: TAKE HIS MAGAZINES" and gives you two. On a gamepad X is both reload and interact, so a tap still reloads.
  `zs.Raid.Pickups`.
- **Your partners' rifles** show a faint green aiming laser while the gun is up (`zs.Raid.TeamLasers`).

**The vehicle.** Mule is the owner's M1134 armoured vehicle, imported in separate parts by
`Tools/Import/import_m1134_parts.py`, so its eight wheels turn with the ground, the front ones steer, and each rides
up and down over the ground under it. The back wheels throw up dust. The team rides inside and steps out of the
back (`zs.Raid.Vehicle`; 0 = the old pickup).

**Civilians.** A village of five houses with a fire, beside your approach, and three workers inside the compound:
about a dozen people. When shooting starts they run indoors or get down. Your team will not fire with one in the
line, and "CIVILIAN / HOLD FIRE" shows under your crosshair when you aim at one. Your first hit on a civilian gets
"CHECK YOUR FIRE"; killing one, or a second hit, ends the operation: "RULES OF ENGAGEMENT VIOLATED, BADGE REVOKED"
(`zs.Raid.Civilians`, `zs.Raid.CheckFires`). If your sights rest on a partner or a civilian for a second, the team
tells you to get your muzzle off him (`zs.Raid.MuzzleWarn`).

**The enemy talks.** The garrison shouts to each other when they spot you, raise the alarm, reload, throw a grenade,
lose a man or get pinned. Lines from men within 35 m (60 m for the alarm) show as subtitles in translation, tagged
[PASHTO], above the radio line (`zs.Raid.EnemyChatter`).

**The compound is lived in.**
- The buildings have trim: lintels, sills, window bars, shutters, awnings, air conditioners, lamps and meter boxes,
  a power line on wooden poles that feeds the main house, and a washing line (`zs.Raid.Dressing`).
- The rooms are furnished from the owner's Cold War bunker pack (`zs.Raid.Furnish`): in the guards' room a rug, a low
  table with tea things and cushions, mattresses and ammunition boxes; a store with a rack, drums and a radio table;
  the Broker's room upstairs with a desk, laptop, phone and papers, a filing cabinet, a sofa and his mattress; a
  kitchen table in the outbuilding by the gate; ammunition in the store across the yard. Doorways, the stair and the
  Broker's place are kept clear.

**Lethal both ways.** One of your rounds in a fighter's head or neck kills him, whatever the gun (a rifle's headshot
did 64 of his 100 and left him standing: `zs.Raid.HeadshotKills`). Two rifle rounds to the body put a guard down,
three to a limb or from a light gun (`zs.Raid.EnemyHealth` 64, was 100; the Broker's bodyguards have a quarter
more). Their rounds hit harder too: the fourth kills you, not the fifth (`zs.Raid.EnemyDamage` 26, was 22). Cover
matters.

**Checkpoints.** Every new objective is a checkpoint: a small "CHECKPOINT" shows under the team's panel. Go down and
the camera rises off you as before, the screen goes black, and you are back where you stood when the objective came
up: full health, full magazines, the rifle in your hands, the team beside you, and three seconds in which nothing
hurts you, to get into cover. The fight goes on as it stands: the men you killed stay dead. The debrief counts the
times you went back (`zs.Raid.Checkpoints`, `zs.Raid.CheckpointGrace` 3; 0 = going down ends the mission, as
before). Shot off a ledge or mid-vault, the checkpoint waits until you are on your feet.

**Guards go round your side.** Stay within a few metres of one place for six seconds and a guard leaves his cover
to take you from the side: 80 degrees round, behind cover of his own. He shouts for it ("Go round! Go round the
side!") and the nearest of your team warns you: "Flanker, left side! Watch your left!" One man at a time, at least
18 seconds apart (`zs.Raid.Flanking`, `FlankAfter` 6, `FlankGap` 18).

**Haze you can see light in.** The dusk haze is volumetric near you (`zs.Raid.VolumetricFog`): the low sun throws
shafts past the walls, the compound's lamps glow in the air around them (`zs.Raid.LampHaze` 1.2), and the tower
searchlights show as beams once the alarm is up. Dust hangs in the rooms and over the yard from the owner's
EasyAtmos pack (`zs.Raid.Dust`). Explosions light the haze briefly. The haze near you is half as thick as the
distant haze, so a room is not filled with it (`zs.Raid.FogThickness` 0.5).

**The breach, slowed.** Give the breach order (4) at the main house's door and stay at it: as the team's flashbang
goes off, the world runs at a little under half speed for under two seconds while the team goes through, then eases
back (`zs.Raid.BreachSlowMo` 0.45, 1 = off; `zs.Raid.BreachSlowMoTime` 1.8). With you at the door it is a bang you
were braced for: a hard flash through the doorway and a glare, not a white screen (its light a fifth as strong and
shorter; the glare fades at your eye's pace, not the slowed world's). From across the yard it is as before.

**Every rifle has its magazine.** The M4, the rifle you start with, had none: the pack's gun mesh leaves the magazine
out (the pack fits a separate one to the gun's magazine bone), so the magwell was empty in your hands and your
partners'. It now carries the pack's full magazine on that bone; reloads take it out, drop it and seat a fresh one as
they did the bone. The armory's pictures of the six new guns are taken (the AKS-74s, A15, T21, MP5 and UMP45), and
the M4's again with its magazine. The picture studio seats the magazines of guns on a borrowed reload rig where their
own parts put them (unposed, the rig's magazine bone sat elsewhere: the MP5's magazine floated over its barrel).

**Life in the village.** Thin cooking smoke rises off two of the village's roofs, and insects circle the fire
(`zs.Raid.VillageLife`).

**The desert is no longer bare sand.** The approach, the ground round the compound and the village now have stone
patches, dead branches and about 95 waist-high rocks, all from the owner's countryside pack (FC_CS_Nature). The rocks
block movement, so you and the team can use them as cover. Dry poplars stand by the village's houses, the way village
trees are planted for shade and timber.
- The layout is seeded, so it is the same desert every time and a rock beside a checkpoint is still there after a
  retry.
- Nothing is placed on the track, in the compound or village, at the drop-off or at the landing zone.
- The pack's largest rock is a 46 m hillside, so it is left out. The "small" rock is really an 18 m outcrop and is
  used at a third of that size.
- Setting: `zs.Raid.Scatter` (0 = bare sand).

**Brick's face.** His sand face wrap read as a blank pale mask against the low sun; he wears the olive one.

**Fixed after the night's second review:**
- A player who died while holding Interact over a rifle took it from the floor as a corpse; menus and death now let
  go of the hold.
- Your own muzzle light was dimmed only for the first frame of each flash; it now stays at `zs.Raid.OwnFlash`.
- A dropped rifle's pickup box stood hip-high in front of doors and caches and took the look from them; it is now a
  low box over the rifle.
- The team's "muzzle off him" warning came while the rifle was at the low ready (looking at your own men is half of
  moving as a team); it now counts only while you aim.
- A guard's "man down" shout named one particular man for anyone, the Broker included.
- The MP5's description promised a suppressor it cannot take.

**Fixed after the night's third review** (checkpoints, flanking, magazines, village life):
- **Revived, then limp.** A death from the front plays a fall animation, and its "go limp" timer was never
  cancelled. With the longer falls it fired after the checkpoint had stood him up, about half the time: the body went
  to ragdoll on his feet and stayed at the checkpoint while you walked an invisible man. The timer is cancelled on the
  revive and checks that he is still down.
- **Weapon state through a revive.** A reload cut off by the fall left the M4's magazine hidden until the next reload,
  and a shot asked for as he fell went off just after the revive, still in the dark. Both are cleared.
- **Pausing while down** gave the controls back to a dead man. A man who is down no longer gets them back from a menu.
- **The grace after a checkpoint** started while the screen was still black, so most of it was spent unseen, and the
  controls came back 0.8 s before the picture. The controls now come back as the picture fades in, and the 3 s grace
  runs from when you can see.
- **Checkpoints in the middle of a firefight.** A checkpoint is now saved only when nobody has hit you for 4 s, no guard
  is within 9 m, and none within 25 m can see you. Until then it waits, up to a minute. One that comes due while you
  are down is no longer lost.
- **Partners on a retry** could be put on the far side of a wall or off a roof's edge. Each now goes to a spot on the
  NavMesh that One can see, a nearer one if that fails, and stays where he is if none will do. Their standing order
  goes back to Follow, so a Hold or Breach order doesn't walk them back into the fight.
- **Flanking.**
  - The spot round the side was worked out 90 cm too high, which favoured ledges and missed spots below you. It now
    starts from your feet.
  - Guards past about 27 m asked for a flank that could never be found. The limit is now 27 m.
  - A guard whose flank failed was left standing out of cover. He now keeps his cover and doesn't try that spot again.
- **Impact sounds** read the material by the collision shape's number, not the face that was hit. They now use the
  face when the trace knows it, and "indoor" no longer counts as a door.
- **First-shot stutter.** Your own guns' recordings, plain and suppressed, and the glass, plastic, brick and rock
  strikes are now loaded before the shooting starts.
- **Extraction stall.** The M1134's parts loaded from disk the moment it came back for you, a half-second freeze; the
  Broker's papers did the same when the objective changed. All of them load at the start now.
- **The test bot** shot a compound worker who was standing behind a guard: it only checked the line up to its target.
  It now checks 15 m past him too.

**Fixed after the night's fourth review** (a frame-by-frame look at a whole run against the Call of Duty notes):
- **Your own muzzle flash blinded the screen.** The anamorphic lens boosted the brightest pixels fifteen times before
  spreading them, so every burst put a white blob and a streak across half the frame. The boost is now 1.5
  (`zs.Raid.LensBoost`), your own flash is a little smaller (`zs.Raid.OwnFlash` 0.45), and a partner's flash within
  4.5 m of the camera is dimmed (to about a third at a metre), which was the likely white-out in the exfil.
- **The grade.** Half the picture sat under 8 % brightness with maroon shadows. The shadows are lifted a hair and
  cooled, contrast and saturation a touch lower. Motion blur is down to 0.2 (it smeared every turn), the colour fringe
  is a quarter of what it was (it turned far fires into rainbows), the vignette and the lens flares are softer.
- **One was a black shape against the sky.** A soft, cool fill light by the camera now lights only him and his kit (its
  own lighting channel), so the cloth reads (`zs.Raid.PlayerFill`, 0.3).
- **Markers.**
  - The objective marker hides while you aim and when you are standing on it.
  - The ammunition marker showed from 45 m and sat on top of the objective for most of the fight. It is now a small
    "AMMO" within 25 m, never over the objective's marker, and not while you aim or confirm the Broker.
  - The Broker's marker followed him through the walls. It now marks where the team says he went (the upper room's
    door, or the room he was last seen in) and goes away once you can see him or are on the spot.
- **The objective line.** "MULE 20 S OUT" ran over the last word of the objective. When Mule reached the point before
  the team, "Get the team to the extraction point" was ticked DONE with the team 150 m away; it no longer is. And the
  big NEW OBJECTIVE banner no longer comes up in the middle of the screen once the compound is alerted (the line top
  left glows instead).
- **HUD.**
  - The health card shows only while you are hurt, and for 5 s after a hit.
  - "SPRINT: HOLD BREATH" read as an order to sprint; it is now "HOLD SPRINT TO STEADY".
  - "TAKE COVER" came up indoors at every wall and under the confirm bar. It now shows only in a fight, outdoors, with
    no progress bar up.
  - The magazine count turns amber at three tenths and red at one tenth.
- **Radio.** The reminder said "one floor up" for a point up a dune; floors are now named only inside the compound.
  Anchor's "call DELTA: Mule will meet you..." is two plain sentences.
- **Mule has headlights** (`zs.Raid.Headlights`), so the team can find it on the point at dusk.
- **The camera indoors.** With a wall at the shoulder the arm squeezed up against it and the wall filled the frame. The
  camera now slides in toward the middle, and back out slowly when there is room (`zs.Raid.CamWallSlide`).
- The laser dot read the view from a rotation that was never set when its holder had no controller.

- **The confirm is a shot of its own.** Standing over the Broker, and then over his ledger, the camera eases back and
  up and looks down on One and the body, with letterbox bars, instead of a full screen of floor
  (`zs.Raid.ConfirmCam`).
- **A mate firing beside the camera** lit One's hood and the wall white: his muzzle light (and flash) now dims the
  nearer it is to the lens, to a tenth at 60 cm.
- **The ammunition cache** is three real ammunition cans (the owner's ammo box pack) on the crate, not pale boxes.
- **Exposure** adapts to a bright moment at half the engine's speed, so a burst no longer darkens the scene after it.
- **Hit markers** in the mission are four short ticks, small and brief; a kill is the same mark tinted red.
- The longest radio lines are shorter, in radio brevity ("Foot patrol inbound off the desert, moving to cut you off.").

**Fixed after the night's fifth review** (the code of the above, and the frames of a fresh run):
- The wall slide followed the wanted offset itself, so a shoulder swap, a lean or going into cover crept out at a
  third of the speed. It now measures the room over a fixed reach.
- A marker out on the sand said "/ BELOW" from a dune; floors are named only inside the compound, at the radio's
  heights.
- The hunt replacing "Clear the main house" ticked that step DONE when it wasn't.
- The near-lens dimming of mates' muzzle lights only worked with the pack effects on; it now always does in the
  mission. The magazine colours had changed in every game mode; they are back as they were outside the mission.
- The AMMO marker could still sit on an objective marker pinned to the screen's edge.
- The front end's fallback truck got Mule's headlights.
- **Tracers.** One round in four is a tracer, as in a loaded magazine, and the streak is shorter: streams of long
  streaks read as lasers.
- **Lights.** The compound's door lamps burnt out the wall round them: a third as bright (`zs.Raid.LampLevel` 0.4).
  Mule's headlights made hard white pools: dimmer, wider, and the beam shows in the dust. The lens's ghost flares are
  off (the anamorphic streak stays), the colour fringe halved again, and the picture a little less red.
- **Bullet strikes.** Side by side at dusk, the pack's sand and sandstone strikes were big cream-white puffs that read as
  cotton; its dirt strike is a brown spurt that sinks back. Rounds into the desert floor and the mud-brick walls now
  throw dirt (`zs.Raid.DustLook`; `ZSRaid puff` with `zs.Raid.ImpactSurface` compares the pack's surfaces).
- **Searchlights.** At 70,000 candela their pool on the sand was a hard white streak that blew out One and his rifle
  when it crossed him. Under a twentieth of that (2,500), with a soft edge, aimed steeper so the pool is round, not a
  streak.
- **Camera.** Two reviews in a row found One's hood filling a fifth to a quarter of the frame. The shoulder camera sits
  a little further back, out and up (`zs.Raid.CamDist` 128, `CamSide` 56, `CamUp` 15; aiming `CamAimDist` 66,
  `CamAimSide` 58), still close: the hood sits lower and takes less of the view.
- **The team in the frame.** The review counted partners in 2 of 22 frames: in open ground they walked 2 to 5 m behind
  One, where the shoulder camera never looks. The two flankers now walk abreast of him, under 3 m out each side and
  a little ahead, and the third man trails (`zs.Raid.SquadAbreast`; 0 = the old wedge). While he aims or fires, or
  backs away from what he faces, they drop back level with his shoulders, out of his line of fire.
- **Words.** Mule said "thirty seconds" while the timer read 20: it now says the timer's number. Its marker sits over
  the roof, not on the hull, and its timer fits inside the objective's band. The checkpoint screen no longer shows a
  count in brackets. The health card stays hidden above 90 unless you were hit in the last 5 s.

**Fixed after the night's sixth review** (the code above, and the frames of a fresh run):
- **Your own tracers never drew in the mission.** The tracer code ran only for the first-person camera, and the
  mission is always over the shoulder. One round in four of yours is now a short plain streak, counted by the rounds
  left in the magazine so it holds at any rate of fire (the last round is always one). A guard's or partner's first
  round of every burst is a tracer, so a man firing at you always shows where from.
- **Your muzzle flash** drew a lens streak across most of the frame and lit the rifle white-hot: the streak is less
  than half as bright and shorter, your own muzzle light is half what it was, and the lens's colour fringe stays out
  of the middle of the frame, where it split the hood and rifle into rainbows.
- **The open desert still read as Mars.** The camera's white balance is cooler (`zs.Raid.WhiteTemp` 5200 K, the
  engine's 6500 left the ground maroon and the dunes pink), and the mud walls' tint takes a little of the red out.
  The low sun stays warm on the walls.
- **The confirm camera** left the view pitched at the floor for the walk out: it now eases back up to near level as
  it lets go. Facing a wall it showed a full frame of plaster with the body behind One: it now also turns toward the
  body, then the ledger.
- **The main house read as a cave**, with the Broker's ceiling blown out white. Walls, ceilings and floors were all
  one rock-like plaster. The rooms now have a faded blue-green band of paint round the lower walls, a paler plaster
  ceiling, and dark timber beams across it a pace apart, their ends showing through the front walls. The two
  downstairs lamps are shaded and throw their light down; the Broker's is a bare bulb at the far end of his room.
  (A plain-paint ceiling leaked the sky light and glowed flat white; it is the walls' own plaster now.)
- **One's outfit burnt white** over the Broker's body: his lamp hung two metres from where he falls, and lit One's
  grey cloth far brighter than the mud walls round it. The lamp is at the far end of the room now, and the camera no
  longer opens right up in a dark room (`zs.Raid.IndoorFloor`), so a room stays a little dimmer than the yard.
  (`ZSRaid look` lists what One wears and every light within 8 m; nothing about the outfit changes in the mission.)
- **The confirm camera** no longer drags the view back to the body once the player walks off, or while he aims or
  fires: it steers only while the hold is filling.
- **The desert was one sand** from the feet to the hills. It now has broad greyer gravel flats, paler wind-scoured
  crests and darker hollows (`zs.Raid.GroundVariety`).
- **The squad list** is quieter: each partner's status is bright for four seconds after it changes, then dims; the
  order keys show for the first minute and for a few seconds after each order; a dark backing keeps it readable
  against the sky. Motion blur on a quick turn is capped lower.
- **The night's last review** (eval round G, a whole run's frames):
  - the partners walking in open ground were out of the shoulder camera's view: the flankers now walk ahead, the left
    one (the camera's blind side) further ahead and wider;
  - the open desert went near black in the dunes' shade: more sky light in the shadows (`zs.Raid.SkyLight` 1.7);
  - the muzzle flash burnt a wall edge white from half a metre: in the mission its light has no glint and a 2.5 m reach;
  - a cold white oval on the open desert with no source was a tower searchlight: dimmer, warmer, and it stops at the
    compound's edge;
  - the partners' green aiming lasers read as sci-fi beams: off (`zs.Raid.TeamLasers` 1 brings them back);
  - motion blur halved again; Mule's marker no longer reads "MULE 3 m" beside it;
  - the militia's pale sand wraps read as blank eggs in shadow: a dark bandana instead;
  - the hanging dust still read as sparks drifting through the rooms: fewer motes again (`zs.Raid.DustRate` 160).
  - no partner was ever clearly on screen: when none has been in view for six seconds while they follow, the nearest
    moves up into it - 6.5 m ahead, a little left of where One looks - and watches forward for six seconds
    (`zs.Raid.ShowMate`);
  - not done, for the owner to decide: swapping the camera's shoulder on its own when a wall crowds it (it would
    fight the shoulder the player picked).
- **A ninth review** (eval round H, a whole run's frames) and the cover check after it:
  - the kill and the ledger played out over a black screen: coming in off the bright roof, the eye opened to the dark
    room at the engine's one stop a second; now 2.5. The confirm shot's bars come in only when the camera really goes
    over to the body, and the objective, squad list, compass and camera stamp step aside for them (the bars cut them
    in half);
  - the open desert was still near black at One's feet (41 of 255): the ground is brighter and more khaki
    (`zs.Raid.GroundBright` 1.7) and the exposure a little up (`zs.Raid.Exposure` 0.2) - 77 of 255, the sky as it was;
  - Mule's headlights made a near-white hard oval a metre clear of the bumper: dimmer, tungsten yellow, soft from the
    middle out;
  - tracers read as beams: a streak passing within two metres of the lens is not drawn (it spanned half the screen),
    and the guards' streaks are shorter;
  - Brick's olive hood read as a cream bald head in the sun, and so did the militia's: black hoods;
  - rainbow fringes on every edge: the lens fringe is halved;
  - partners' name tags over men three metres away: they come in from six metres;
  - the health bar stayed white at 40%: amber under half, red under 30%;
  - in cover, a shoulder swap turned One to face the lens: with the camera on the side he looks to, he looks straight
    along the wall, shoulder to it, instead of turning his back to it;
  - leaving cover with his back to the wall he stopped turning 110 degrees short of where he looked, his head wrung
    round over his shoulder: he turns all the way now.
  - "All four of us, coming home" played over an empty vehicle - the team was put inside the hull out of sight the
    moment One got there: now the three file up to the back of Mule in front of the camera, each in his own lane, and
    it rolls a beat after the last man is in (the camera starts on the back of the hull and turns with it as it goes);
  - a white pickup with red and blue livery in the militia's yard read as a police truck: the rusted one instead;
  - "HOLD SPRINT TO STEADY" read as a riddle: "HOLD BREATH (SPRINT KEY)".
  - the dunes showed fish scales - the sand's 3.8 m detail and the rock's 5.2 m tiled across faces a hundred metres
    off under the low sun: past 25 m the ground material blends to the same textures twelve and ten times larger and
    its bumps flatten out by 85 m (`Tools/Import/create_raid_hd_materials.py`, rebuilt);
  - the sand's pebbles stood up like coins at One's feet: their bumps at 60% and their contact shadow eased (the
    stones are in the texture's colour too, so they still show).
  - The one stall every bot run logged (380-400 ms, 18-20 s in) is the test's own first screenshot: it lands on the
    same frame in every run and moves with it. Play without screenshots has no stall there.
- The tenth review (round I, `eval-round-i.md`, a full bot run) and a code review of the night's changes. Fixed:
  - a partner was sent across the front of One's rifle every few seconds in open ground - the "is anyone in view" test
    measured from One's feet, where the flankers stand 38 and 44 degrees out, though plainly in the frame from the
    camera: it measures from the camera now (38 degrees), and never on the mission's first moment;
  - shot dead in cover, One's body swung round as it fell (leaving cover asked it to turn to the camera): not once dead;
  - the confirm's letterbox bars vanished the instant the confirm completed while the camera was still easing back:
    they come and go with the camera;
  - the near-lens tracer cull (a mission fix) had reached the other modes, where a tracer to a target a few metres off
    was never drawn: the mission only;
  - the muzzle flash still burnt a white blot into One's glove with every shot: his own gun's light sits further out,
    past the hand;
  - Mule's headlights, flagged in two reviews running as a hard white pool on the sand: blackout drive, as a vehicle on
    a raid runs (`zs.Raid.Headlights` 0.3; 1 = full road lights) - and then, still a pale streak at a distance in
    the next review, off: it runs dark (`zs.Raid.Headlights` 0);
  - the red X (the gun's own line blocked) sat on wall corners and on Mule's hull, far off the crosshair, with the gun
    lowered: in the mission only with the gun up, aimed or firing;
  - RELOADING sat on top of CONFIRMING TARGET over the crosshair: no reload bar under a hold bar;
  - the team's "move" nudge read the objective's own sentence over the radio ("Move up on the compound with the team:
    dead ahead, 22 metres"): it names the place - "One, we need to move. Gate, behind you, 81 metres.";
  - "He's not on this floor" was heard in the yard when the hunt for the Broker starts on the clock: outside, the
    line says where he has gone ("Broker's gone up top in the main house. Outside stair - we take it together.");
  - the squad panel, one of nine things on screen walking through empty desert: it fades back after eight seconds with
    no order, no man's status changing and nobody hurt, and comes straight back up when any of that changes;
  - the open desert still read red-umber, "Mars" (81,55,45): `zs.Raid.GroundKhaki` 1 pulls it toward khaki (92,67,54
    -> 90,74,57 at the same spot);
  - the boarding beat 3 -> 3.6 s and a brisker walk: the last two men were going in from a metre short of the hull;
  - the lamp over the front door burnt a white blot into the plaster: further off the wall and dimmer.
  - "He's not on this floor" still came in the yard in front of the house (the hunt starts 14 m from the door): the line
    is picked by being inside the house's walls.
  - (Dev) `zs.CamInspect 0` left the camera where the close-up had put it (looking at One's belt): it goes back on the
    arm's end.
- New: the Broker's fall in slow motion. As he drops with One within 30 m, the world runs at 0.4 for about 0.7 s of
  real time and eases back (`zs.Raid.BrokerSlowMo`, 1 = none) - the breach's own slow motion is not doubled up. The
  confirm camera then frames the body (checked: the letterbox, the body under the lamp, the bar).
- The eleventh review (round J, `eval-round-j.md`). Fixed:
  - the confirm had no subject - in a small room the shoulder camera's arm folded against the wall and the frame was
    plaster and the top of One's hood: the confirm (and the ledger after it) is now a set shot. As the hold starts,
    a camera is placed once, 2.9 m off at a little over head height, looking down across the body and One - from a
    three-quarter angle on his side, or whichever of nine angles the room has space for - and the view eases into it
    and out again; no crosshair or ammo panel over it;
  - Mako called "Broker is down" while the Broker was still on one knee: the call comes as he hits the floor;
  - firing beside cover lit the wall white-hot (the muzzle light, moved out past the glove, had landed on the plaster):
    it stops 70 cm short of whatever the muzzle points at, and One's own is at 0.3 of a partner's;
  - the tower searchlights still laid a cold white oval on the sunlit sand on the way out: 300 cd and a softer edge;
  - the squad panel never faded in a fight (a man's status changes every second or two): only an order, a man going
    down, or one badly hurt brings it back up;
  - the red X showed during a reload.
  - a partner hit beside One threw the spray's streaks across a fifth of the screen like red ribbons: within 4 m of
    the camera the blood is the small spray, smaller still;
  - rainbow edges on the towers, rifles and windows (two reviews running): the body cam's lens fringe at about two
    thirds of what it was.
- The twelfth review (round K, `eval-round-k.md`) and a code review of rounds I and J. Fixed:
  - the confirm's set shot stood behind One, who hid all but the Broker's legs: it is taken from the side first, the
    two of them side by side, and the bars are EMBER's weight (2.2:1);
  - after a checkpoint restart "Kestrel One is down" was still on screen under him for a second; the line before the
    Broker fell (the outside stair) hung on under CONFIRM THE KILL: both cleared;
  - the camera inside a partner who stepped into it - half the frame his blurred hood: while the lens is within his
    body he and his rifle are not drawn;
  - nobody on screen in a fight (a partner in 3 frames of 44): while One aims or fires, the left man - the side the
    camera looks past - holds his place ahead and out to the left instead of dropping back level with One, as long as
    he and his place are more than 30 degrees off One's aim (else he drops back as before, and steps out of the line
    as every place does) - with only the line test he took a friendly round or two a run;
  - the searchlights' oval on the sand on the way out: 150 cd, and they reach 32 m, not 45; the bulb in the Broker's
    room (the ledger's wall near-white) 12 to 7; One's own muzzle light 0.22 of a partner's, dimmer still when a wall
    in front pulls it back to the muzzle;
  - code review: on the pistol and the tactical rifle the light was placed in the gun mesh's own axes - out to the
    side of the barrel, through the wall beside One: placed along the barrel in the world; One could vanish from the
    set shot (the body hides when the shoulder camera folds into his head - not in the set shot); a set shot picked
    late cut the view in one frame (picked once per hold); a partner lost for good kept the squad panel up for the rest
    of the night; the breach's and the Broker's slow motions could interleave their timers (one clears the other); a
    blood spray from a steep round could still go straight up (the slope is clamped now, not the raw height).
  - a round into the wall beside One (firing round a corner) threw the strike's white star across a third of the
    screen: impacts are smaller the nearer they land to the lens, half within 1.5 m;
  - "MULE 6 m" jammed against the compass and LOCKDOWN: mission markers stay below them; and a marker's label that
    would sit on the reload bar goes above its diamond instead.
  - a guard knelt upright on top of the last one's body behind the same crate: a cover spot within 1.1 m of a body
    is taken.
- The thirteenth review (round L, `eval-round-l.md`). Fixed:
  - a partner was clearly in shot in 5 frames of 42 - among the buildings the whole file walked behind One: the first
    man now walks point, 2.6 m ahead and a little left, in the frame (`zs.Raid.PointMan`, 1), dropping back into the
    file whenever One's aim comes within 30 degrees of him or his place, or One backs away;
  - over the confirm the Broker was a black shape under One's legs: a weak warm fill low beside the body on the
    camera's side (0.45 cd - 5 by the lens lit One's grey cloth white), and One steps back off the body if he is
    standing on it (not while the stick is in use);
  - looking into the low sun the sky burnt half the frame white (the LEDGER card unreadable on it): the exposure comes
    down 0.6 stops while the view faces the sun (full within 20 degrees, none past 45; `zs.Raid.SunGlare`).
  - in the set shot in a dark room One glowed blue-white: his own fill light (by the shoulder camera, half a metre
    from him) fades out while the set shot is up;
  - the crosshair's bottom tick cut through RELOADING when it opened up on the move: the mission's reload bar sits
    lower (84 px under the centre at 1080p scale, was 60).
  - a code review of rounds K and L: the man kept ahead (the point man, the open-ground left flanker) could run 4-6 m
    back and forth several times a second with One's aim near the 30-degree line - out above 34 degrees, back under 28,
    each held a second, back at once under 15 or when One backs away; and the point place moved out to 2.5 m ahead,
    1.9 m left (at 1.1 m left he was 23 degrees off the line of travel and went behind every time One raised his
    rifle); the sun-glare exposure stepped four times a second (the terrain ticked at 0.25 s: now every frame, the rest
    still four times a second) and also darkened rooms facing the sun's side (only with open sky toward the sun now);
    the step back off the body stuttered (it mistook its own push for the stick); a downed partner could vanish while
    One helped him up (the lens hide is for men on their feet); and a marker near the top of the screen was thrown
    round to the edge circle instead of held under the compass where it stood.
- The fourteenth review (round M, `eval-round-m.md`). Fixed:
  - a partner under the crosshair at a corner, and hit: the forward man (point man or open-ground left flanker) no
    longer drops back across One's aim when it comes near him - he steps out square to it, 2.4 m off, on the side he
    is already on;
  - LEDGER into the low sun still 79% white behind the card: the glare cut is 1.2 stops (`zs.Raid.SunGlare`), and
    the code word cards sit on a dark band that fades out at its ends;
  - in shade by a wall One's hood was brighter than in the sun (his fill light, with the eye opened up): the fill is
    at 40% while the sun is hidden from his head;
  - over the set shot a stale guard's shout hung behind Mako's line: shouts are not shown during it; the bars are
    2.3:1, EMBER's weight;
  - a marker's label flipped above and below its diamond as it crossed the reload bar's band even with no reload on:
    only while reloading;
  - the test bot stops short of the body over the confirm and of Mule's hull at the mount-up, as a player does (it
    stood on the Broker and pressed the camera into the armour, in every review).
  - then, with the bot a step off the body, the set shot looked halfway up between them and the body lay under the
    bottom bar: it looks lower (a third of the way up from the body) when One stands a metre or more off; his fill is
    at 35% over the set shot, not out (out, he was a black shape); the code word band is a smooth gradient (drawn in
    strips it read as a striped grey box).
- The fifteenth review (round N, `eval-round-n.md`): 7 of 10, up from 6.5. No partner under the crosshair and no
  friendly hit logged; at the gate the partners fought from their own sides, the best squad stretch yet. Fixed after
  it:
  - the set shot over the Broker showed a partner (in black) in the foreground and the Broker from the waist down:
    it is now a low three-quarter shot from beyond the body, 3.2 m off and a little over a metre up, looking past
    the Broker laid across the foreground at One standing over him (and the ledger by his feet); a partner standing
    between the camera and the body, near the middle of the picture, is not drawn while the shot is up; the hold bar
    sits thin in the bottom bar instead of across the picture;
  - LEDGER, out of the dark house into the low sun, still blown out: the eye adapts down twice as fast (3 stops a
    second, was 1.5), another half of the glare cut within 10 degrees of the sun, and the code word band is darker;
  - One's hood glowed in the dim Broker's room: under a roof his fill is at 18%;
  - a round into a wall at arm's length threw a dust cloud over a fifth of the screen: strikes that close are drawn
    at 30%;
  - a marker's label still jumped over its diamond as the marker came off the edge circle into the picture: over it
    only at the bottom of the circle;
  - in the open the team was behind the camera: a flanker who has to step out of One's aim now goes 50 degrees off it
    and 3.6 m out, in the frame (at 80 degrees and 2.4 m he was out of it), and the right-hand flanker does the same
    instead of dropping back; the test log says how often a partner was in the camera's view, in the open and among
    the buildings.
- The sixteenth review (round O, `eval-round-o.md`): 7 of 10. The exposure out of the house, the code word band and
  One's light indoors are fixed; a partner was in shot in 9 frames of 47 (7 of 42 before), the best squad frame yet a
  flanker aiming across One's path on the way out. Fixed after it:
  - with the Broker fallen near a corner the set shot stood back into it, facing a wall, the body under the bottom
    bar: each angle must now see the body (and is marked down if it cannot see One), it looks a little lower, and
    the health card is not drawn during it; where no angle sees the body, the shoulder camera stays;
  - crowded against a wall in cover the lens sat inside the hood's cloth and the hood showed see-through: One's body
    is hidden from 46 cm (was 38);
  - run dry on the way out, One walked half a minute to Mule on 0 | 0: with his spare magazines gone and the gun
    low, the nearest partner within 8 m passes him two ("Mag! Here, take two."), at most once a minute;
  - dust from a round into a wall at arm's length still covered the reticle: strikes within 1.5 m of the camera are
    drawn at an eighth of their size.
  Still open from it: bodies piling at the gate corner; two boot-print blood decals on a wall (one of the blood
  pack's splatter decals); a partner's torso passing into another's back as they board Mule; the white flare on the
  rifle while firing.
- The last code review (`code-review-o.md`, seven bugs, all fixed):
  - partners standing between the set shot's camera and the body are hidden by the shot's own fixed place, from
    halfway through the move into it, with a margin (hidden inside 34 degrees, shown again past 38): tested against
    the moving camera from the first frame, a man beside One vanished from the shoulder view as the hold began, and
    one at the edge could blink;
  - a hidden partner's aiming laser no longer hangs in the picture without him;
  - the floor under the body is found by the floor itself, not the first thing the ray met (the Broker's own ragdoll,
    or a partner standing over him, which framed the shot on the air above);
  - standing right on the body, One steps away from the set shot's camera, never toward it;
  - the hold bar moves into the bottom bar only once the bars are in;
  - the test bot stops short of the body only on its floor (with the Broker dead upstairs it stopped below him and the
    run stalled);
  - the fill light's indoor state is cleared with its shade state.
- The seventeenth review (round P, `eval-round-p.md`): 7 of 10. The set shot over the Broker is fixed - "a real
  climax shot", the body whole in the foreground, One over it. In that run Mako was down for 50 s and the team was in
  shot in only 2 frames of 40. Fixed after it:
  - firing into the cover One hugs, the strikes' white star and dust hung between the camera and his hood and made
    the hood look see-through: within 4 m of the camera every strike is the small one, and its size falls to 8% at
    1.5 m (full size from 7 m);
  - a flanker stepping out of One's aim goes 40 degrees off it and 5 m out (from 50 and 3.6, which put him at the
    edge of the frame or past it);
  - the men boarding Mule step in half a second apart (all at once, one walked into the back of the man ahead).
  - among the buildings the forward man's place was past a wall most of the time and he fell back into the file
    behind One (a partner in the camera's view 3-4% of the time there): when his place is ahead and blocked, he tries
    the same place half as far out before falling back. In the last run a partner was in view 27% of the time among
    the buildings and 25% in the open (from 4% and 19-31%).
- The last runs on the last build: t154 and t155, both MISSION COMPLETE (157 s and 152 s), 35 of 35 guards down, all
  three partners up at the end; in t154 Mako passed One two magazines when he ran dry. Partners called a hit from
  One's own fire once and twice; their line of fire was crossed 0.13% and 0.41% of the time. Keeping the team in the
  frame costs the odd round from the test bot, which fires constantly; a person firing in bursts at what is in front
  of him should cross them less. `zs.Raid.PointMan 0` and `zs.Raid.SquadAbreast 0` put the team back behind One.
- A man down in a long fight: partners went to him only when no guard was in their sights, and in one run Mako lay
  50 s with nobody going to him. Doc, the team's medic, is now first choice to go (unless he is much further off),
  and after 15 s down the helper goes even with the fight still on ("Doc moving to Mako. Cover me!"). Tested by
  shooting Mako down in the middle of the gate fight: Doc had him up 10 s later; the mission went on to MISSION
  COMPLETE in 141 s with all three up and no hit from One's own fire.
- One's hood in cover can still look see-through (the window bars behind it showing through it) in some frames.
  Ruled out: the body materials (all opaque or masked, no camera fade or dither - checked in the editor), depth of
  field (off), and the body flicking between drawn and hidden (it now has a margin - hidden inside 46 cm, shown again
  past 58 - and a test run logged no flicker). Left to try with the editor open: the temporal upscaler's blending
  while the camera sways in cover, and the strike dust from rounds into the wall One hugs.
- The last run on the last build (t157): MISSION COMPLETE in 155 s, 35 of 35, all three partners up, save file
  untouched. Across the last six runs the partners called a hit from One's own fire 0 to 3 times a run (none went
  down from it); keeping them in the frame trades against that, and the test bot fires far more than a person.
  - Left: the camera's framing (the review would have it lower and level, the hero at a third of the width - the close
    shoulder camera is the owner's call); a reload behind cover holds the rifle muzzle-up by the face (a real
    technique, kept); the codeword cards repeat the radio line under them.
  - Left as they are: Mule's turret is the model's own cream missile-launcher paint (it would need its material
    changed); a dead man can still come to rest propped against a door or another body.
- **The health card** (440 px, a big number in it) is a slim bar with no number in the mission: it shows when One is
  hurt and fades four seconds after the last hit; "CRITICAL - GET TO COVER" still shows when he is nearly gone.
- **Glitter.** The hanging dust in the rooms read as gold glitter in the lamplight: under a third of the motes
  (`zs.Raid.DustRate`). Mule's headlights are dimmer again, warmer, with a softer edge.
- **Stutters.** A run logged three: a quarter of a second at first contact (the editor compiling each effect on
  its first use), the first grenade, and a third of a second at DELTA (Mule's model and the patrol's bodies loading).
  All of it now happens behind the loading card. (A packaged game compiles effects ahead anyway.) Test runs now log
  each slow frame with when it came (`Raid hitch:`).
- The health card's damage trail kept a stale value while hidden; it keeps up now.

Still open: the compound's plain boxes and the team's survivor clothes (no art for them in the project), and the pace of the fight. A review measured 2 min 35 s and
about forty men down, against eight to twelve minutes in a campaign mission; that is the test bot's speed, and
making the garrison smaller and the walk longer is a design choice for the owner.

**Checked by test runs** (the save untouched on every one):
- The whole mission played by the test bot, from the briefing to MISSION COMPLETE with the M1134 extraction. The
  last runs of the night: 139, 155, 155 and 154 s, every partner up, no log errors, 58 frames a second on average
  (tests cap at 60).
- The confirm and ledger framing, Mule's spoken time against its timer (20 s said, 20 s taken), the marker over its
  roof, the surface-by-surface bullet strikes (`ZSRaid puff`) and the searchlight pool, each photographed.
- Taking a rifle, and taking magazines with the same gun in hand (logged).
- The enemy shouts (logged and on screen).
- The MP5, A15, T21 and UMP45 held in both hands, aimed and relaxed.
- Every furnished room, photographed from inside.

**Not proven:**
- The hold-to-take input with real hands: no test presses the button, so it was checked by reading the code.
- The muzzle warning: the test guard stood below the sights, so it never fired in a test.
- How the WeaponVerse shots and the siren sound on the owner's speakers.
- The M1134 model's licence: its store page could not be read.
- The team and the guards still have no helmets, plate carriers or proper soldier bodies: the project has none.

## 10. Bug-fix round: deaths, feet, posture, HUD (19 December, afternoon)

The owner asked for two hours of bug fixing and quality, with Blender used for the bodies, and deaths that fall
naturally instead of flying, never the same one twice running. Two reviews ran on the build before the round: one
on 70 frames from a full run and a death test (`eval-round-q.md` in the shared notes), one on the code
(`code-review-q.md`).

**Deaths**
- **Four new collapses made in Blender** (`Tools/Blender/make_deaths.py`, imported by `Tools/Import/import_deaths.py`
  into the git-ignored imports folder): a forward crumple, a backward crumple, and a twist to each side. Each one only
  buckles him - knees fold, the hips drop, the head goes over - and the ragdoll takes over two thirds of the way down
  with the speed the clip had him falling at (capped at 1.2 m/s across, 2.2 m/s down), so he lands under his own
  weight. A first cut ended kneeling with the hips over the heels and froze in a "prayer" pose; the hips now end
  ahead of the knees (or behind them, falling back) and he tips flat.
- **25 deaths in the table** (14 stock clips, the Blender ones, and two more stock clips for head shots). A death is
  never one of the last four played across the whole fight, and the moment he goes limp varies a little each time.
- **From a crouch** a man takes a collapse started a third of the way in, blended over a quarter second: a standing
  clip stood a kneeling guard up half a metre before he fell.
- **The rifle falls out of his hands** to the ground under them (or the sand, off a roof's edge) in the time a drop
  from that height takes, and the pickup goes on it there. It was put straight on the ground in the frame he was hit.
- **No more shoves.** A clip that lays him down itself hands over at rest (its last frame's speed slid bodies along
  the ground); the old no-clip fallback impulse is a light, level push at the chest, never up and never on the head.
  Ragdolls are damped like dead weight, so none rolls over its shoulders.
- **Bodies rest when they are still**, after a second without moving (at most 15 s), not at a fixed six seconds that
  froze one sliding down a dune.
- **Civilians** go limp at the end of their fall too, and fall the right way: two stock clips were swapped (measured
  from the pelvis at each clip's end), so a civilian shot from the front fell toward the shooter.
- **Downed partners** keep the same rules: the rifle drops from the hands, the fall speed is tracked while down.
- Every death clip loads with the map: the first use of each hitched mid-fight and sent the body limp early.

**Bodies and feet**
- **Feet on the ground.** Each foot is traced to the ground under it; the hips lower for the lower foot and each leg
  bends to reach it (`zs.Anim.FootIK`). On a 29-degree dune a boot hung in the air before; now both are planted.
- **Sprint posture.** The rifle set's sprint bent the body nearly flat over the gun; from behind it read as
  crawling. The spine comes back up 14 degrees while sprinting (`zs.Anim.SprintUpright`).

**Fixes**
- Riders' rifles in the M1134 are hidden with the riders (they hung inside the hull, through its sides).
- A checkpoint retry helps up any partner lying wounded (his bleed-out kept running through the fade).
- After your death, partners walk through where you stood (the capsule stayed as an invisible post until the retry).
- The objective marker fades back when you look straight at it, as in CoD (the crosshair cut through "GATE 25 m").
- The RELOADING bar keeps under the crosshair however far it opens. "CHECKPOINT" reads "CHECKPOINT REACHED".
- Less colour fringing at the screen's edges (about half), and your own muzzle flash is smaller at arm's length.

**After the round's code review** (`code-review-r.md`): your own death in a collapse kept no speed when the ragdoll
took over and stopped dead mid-fall under the death camera; it now carries on at the clip's speed, damped like the
others. With `zs.Raid.DeathSettle 0` no collapse is chosen (it would freeze him half folded). Civilians go limp from
the fall's real last pose even off screen, damped, and rest once still (or at once when no fall clip loads). The
reload bar no longer keeps a stale crosshair height when the crosshair is not drawn, and the marker label's flip off
the bar follows the bar's new place. The marker's pulse ring fades too, measured from where the crosshair actually is.

- A partner's name tag is faint when a dune or a wall is between you and him (a review saw "BRICK" hanging over an
  empty hill). Mule's marker sits just over its roof, not well clear of it.
- Bullet strikes within 9 m of the lens are the small kind (a round into the wall at 2-3 m threw a white star the
  size of a head over the reticle).
- Interiors, photographed from inside both floors of the main house at two lamp levels: the rooms read clearly at
  the current level, and brighter lamps barely changed the picture (the exposure follows). The doorway that looks
  black is seen from the daylight outside; the lamps are left as they were.

**Not done** (from the reviews): the camera sits close behind the hood by design; the bullet strikes' white star is
the pack's own; distant fires show colour edges; a lamp close over the player's hood lights it brighter than the
room; the team still wears survivor clothes.

**Checked by test runs** (the save untouched on every one):
- Five whole missions played by the test bot on this round's builds: 167, 178, 149, 177 and 158 s, MISSION COMPLETE
  each time with all three partners up and no log errors; 13 or 14 different death clips in each (the Blender
  collapses about half of the deaths), at most one friendly-fire call a run. One run had the player die once; the death
  camera, the retry and the partners walking through where he fell all worked.
- Deaths photographed at 8 frames a second from 5 m: a twist to the right sinking onto his side, and a fall back
  onto his seat and then flat, each with the rifle falling out of his hands and lying beside him. Guards ducking
  under fire (`ZSRaid duck`) folded where they knelt. No body left the ground.
- Feet on the steepest dune (29 degrees): a boot hung in the air with `zs.Anim.FootIK 0`, both planted with it on.
- The sprint from behind: bent over the rifle, no longer folded flat.
- The pelvis of each stock death clip measured at its end in the editor (which way each one falls).
- The hood "see-through in cover" seen by the reviews: at full size, and with anti-aliasing off, it is solid; it is
  the pale cloth under the dust haze. Nothing changed for it.

- A civilian killed beside you (`ZSRaid civ 1 1`): he crumples and lies flat on the sand, then CEASE FIRE and the
  failed debrief.

**Not proven:** the riders' rifles hidden inside the M1134 (not photographed from outside); the objective marker's
fade with real aiming.
