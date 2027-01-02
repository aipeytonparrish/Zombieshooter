# STILL WATER and AMBER WARD: the two missions of round 9

Both are played from the same menu as the others, in first person, with Mako, Brick and Doc. Like the city and the rooftop they are
children of `AZSGameMode_Ops`; what lies where comes from two small Blender/Python builders, and every number that is easy to change is a
console variable.

## STILL WATER: the compound on the lake (Russia, night)

A helicopter a man's height over the water, four divers out of its doors, a swim, and up through the reeds
(`ZSLakeSwim.cpp`). Behind the wall: about fifty men, 47 lamps, a guard house, a barrack, a radio hut, a garage and a wooden villa.

- **The man.** The colonel is in one of five places, drawn each time. Papers in the offices narrow it down; the houses can be looked into.
- **Being seen.** What counts is the light he stands in, whether he moves, how low he is and how near they are. Lamps can be shot out, or all of
  them put out at the substation: then the guards come with torches and look.
- **Being heard.** Running, doors and unsuppressed guns. A suppressed shot is heard close by only.
- **Together.** Mark up to three men; each of the team takes one, and they fall on the player's shot.
- **Bodies** that are found raise doubt first and the alarm after: the finder stands over him two and a half seconds before he calls it in, which is the time to stop him. A man killed outright gives no shout. Then reinforcements come by the road gate, in waves.
- **Out** by one of three ways along the shore. Loud can be won, but not comfortably.

Files: `ZSGameMode_Lake.cpp`, `ZSLakeLamps.cpp`, `Tools/World/lake.py`, `Content/ZS/Seal/lake.json`.

## AMBER WARD: the hospital (Kuwait, 1991, noon under the smoke)

Two hummers bring the team up the avenue as far as the roadblock (`ZSHospRide.cpp`). They fight their way to the hospital, where the men who are
leaving have left a case with a clock in it, in one of five rooms, drawn each time.

- **The case is a made-up puzzle**, not a real device, and nothing in the game, the code or these pages describes one. It has coloured wires, one of
  which must be left alone. The order is drawn anew each time. Clues stand on the lid and on pages found on the way; together they always leave exactly
  one order.
- **Mistakes** cost time; the third one ends it.
- **The sick and the staff** are civilians. Killing one ends the mission.
- **Out** at the back, where the helicopter comes down.

- **The city** (the owner, 1 January 2027: huge and full of people). `Tools/World/hosp_city.py` lays 900 houses with pavements, roads, three markets, traffic
  and parked cars round the avenue, and some 13,000 more with three groups of towers out to 1.5 km; the burning wells stand beyond them. 2,300 people
  (`zs.Hosp.People`), five bodies of that place, walk, talk and buy. **They are civilians too**: hitting one ends the mission. Shots clear the avenue and the next street
  (people do not walk along a way marked -2 in the plan once there has been shooting), and the rest of the quarter goes on.
- **After any change to the houses**, check that the helicopter still comes in clear of them (`hosp_pickup`, `hosp_home` in `flights.json`).

Files: `ZSGameMode_Hosp.cpp`, `ZSHospDevice.cpp`, `ZSStreetLife.cpp`, `Tools/World/hosp.py`, `Tools/World/hosp_city.py`, `Content/ZS/Seal/hosp.json`.

## Numbers that are easy to change

| Name | Now | What it is |
|---|---|---|
| `zs.Lake.Chief` | -1 | Which of the five places the colonel is in; -1 = drawn |
| `zs.Lake.Sight` | 0.3:2.6 | How far a guard sees him before the alarm, in the dark and under a lamp |
| `zs.Lake.Lamps` | four numbers | How bright the lamps are and how far they reach |
| `zs.Lake.Swim` | 1 | The film of the way in |
| `zs.Hosp.Clock` | 330 | Seconds on the clock (STANDARD has a quarter more) |
| `zs.Hosp.Room` | -1 | Which room the case is in; -1 = drawn |
| `zs.Seal.NavCell` | 12 | How fine the walking map is at the lake and the hospital, cm (0 = the usual 19: men then cannot get through an inside door) |
| `zs.Hosp.People`, `zs.Hosp.Cars` | 2300, 70 | How many people and moving cars are in the city |
| `zs.Hosp.Smoke` | 1 | The smoke of the wells |
| `zs.Hosp.Ride` | 1 | The film of the way in |

## Building them again, and proving that a man can walk everywhere

`Tools/World/rooms.py` (in Blender) makes the two houses with rooms, `lake.py` and `hosp.py` place everything, `hosp_street.py` paints the avenue,
the walls and the oil, and `sh Tools/World/import_lake.sh` brings it in (`hosp`, `houses`, `looks`, `ground`, `trees`, `materials` for a part).

- **A stair needs a landing** at its foot and its head. Both houses first had stairs that began at a wall: nobody could climb them.
- After any change to a house or its furniture run the game with the step `ZSRaid reach 0`. It tries to walk from the start to every named place
  and writes `REACH ... NO WAY` for each that cannot be reached. (`out1`, `start`, `drop`, `car0` and the smoke are not places to stand: ignore them.)
