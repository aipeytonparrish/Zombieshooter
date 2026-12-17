# The raid: a Navy SEAL squad mission (Operation Ember Tide)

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
- Squad mates who go down can be helped up; the mission only fails when you die.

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
  `LookVersion`, 2 = own look). **In the mission you still wear your saved look**: the issue needs the modular body,
  and on that body the mission's rifle hold is wrong (the arm reaches out, the rifle hangs away from the body; that
  body has another skeleton), and its pieces would add armor. Fixing that hold is the next step for the uniform.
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
