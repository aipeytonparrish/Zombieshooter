# The two city missions: PAPER KITE and LONG DUSK

Built 31 December 2026 and 1 January 2027 (round 8). The valley (COLD LANTERN, and its second operation NIGHT HERON) is in
[SealAfghanistan.md](SealAfghanistan.md). Code: `Source/Zombieshooter/Private/Seal/ZSGameMode_Ops.cpp`, `ZSStreetLife.cpp`, `ZSCityMan.cpp`;
start straight into one with `L_Raid?game=City` or `L_Raid?game=Roof`. The cities are invented places.

## PAPER KITE: the man with the telephone

A cold, overcast day in a crowded city. 640 people walk the streets, 60 cars drive and several hundred more stand at the kerbs.

1. **Find him.** He starts somewhere else every time, with another face, another pack and another planner's house. You are told what he looks like.
   Eleven other men with telephones look something like him. Each time he calls, the search circle on the map gets smaller. Hold the
   sight on a man for a second and the team says whether he fits.
2. **He can notice you**: a shot near him, or a rifle pointed at him from close by for more than a glance. Then he runs, and sets it off in 14 seconds.
3. **Take his telephone.** It leads to the planner, in one of four walled yards with about a dozen armed men.
4. **Get out** to a waiting car, with two parties of fighters behind and ahead of you in the crowd.

Killing any civilian ends the mission. So does the clock: seven minutes to find him.

## LONG DUSK: the rooftop

Another city as the light goes. You stay on one roof. Three of your men are taking a bomb apart in the road below.
Two enemy snipers appear at places and times drawn anew (each start tries about 2,100 places and keeps the thirty or more furthest that see both the road and your roof, 200 to 400 m away where it can).

- **The clock: three minutes for both snipers together.** That was the choice made between "3 in total" and "3 each". To get three minutes for each:
  `zs.Roof.PerSniper 1`.
- **Finding them:** the sun catches a scope a second and a half before each shot, then the flash, then a call from the road. Their first shot always misses.
- **Bullets fall and the wind moves them, in this mission only.** In the glass: the range, the wind's strength and side. On STANDARD it also says
  how far to hold; on HARDCORE you work it out from the marks in the scope.
- **Three misses and they have found you.** From then on they shoot at you as well. Crouching behind the roof's edge stops their rounds.
- Two dead team mates, or the clock, lose the mission.

## Numbers that are easy to change

Each is a console variable; a line `name=value` under `[ConsoleVariables]` in `Config/DefaultEngine.ini` sets it for good.

| Name | Now | What it is |
|---|---|---|
| `zs.City.People` | 640 | People in the streets |
| `zs.City.Cars` | 60 | Cars driving |
| `zs.City.Clock` | 420 | Seconds to find him |
| `zs.City.Trigger` | 14 | Seconds he needs once he knows |
| `zs.City.LookAlikes` | 11 | Men who look something like him |
| `zs.City.Sound` | 1 | How loud the street is |
| `zs.Roof.Clock` | 180 | Seconds for the rooftop |
| `zs.Roof.PerSniper` | 0 | 0 = for both together, 1 = for each |
| `zs.Roof.Misses` | 3 | Misses before they find you |
| `zs.Roof.Wind` | -1 | Wind in metres a second; -1 = drawn each time, 2 to 7 |
| `zs.Roof.Drop` | 1 | How much bullets fall; 1 = as in life, 0 = not at all |
| `zs.Roof.Near` | 200 | The nearest a sniper is put when there are enough places further out, in metres |
| `zs.Roof.Far` | 400 | The furthest a sniper is put, in metres |
| `zs.City.Light` | ten numbers | The city's cold light: how high and from where the sun stands, how bright it is, the haze, the sky's share of the light |
| `zs.City.Contrast` | 1.1 | How hard light and shade are set against each other in the city |

## Building them again

`python Tools/City/plan.py city` and `plan.py roof` draw the street plans (`Content/ZS/Seal/city.json`, `roof.json`);
`sh Tools/City/import_city.sh` brings in the houses, shops, cars and surfaces. The crowd is five shared bodies drawn many times over with one set of walks,
so six hundred people cost about as much as a few; only men near the player who matter are full characters.

For pictures while building: `ZSRaid walker 5` puts the camera beside the fifth nearest person in the street, `ZSRaid him 0` beside the man with the
telephone, `ZSRaid rifle 0` at the sniper.
