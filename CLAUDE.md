# KESTREL: read this first

A first-person Navy SEAL extraction shooter, Unreal 5.8, C++. The code's name is still Zombieshooter. The owner is not a programmer:
report in plain words, with pictures, and never claim what you have not seen.

## People: the body standard is not optional

`Docs/BodyStandard.md` says how every person in the game is built, moved and checked. In short:

- Every body, and everything worn on one, has a first bone called `root`, on the ground, with `pelvis` under it. Floating men came
  from bodies without it.
- Bodies come in only through `Tools/Seal/import.sh` and `Tools/Seal/import_kit.sh`, or an importer that calls
  `Tools/Body/body_standard.py` the same way.
- After any change to a body, clothing, a clip, a hold or the animation code: `sh Tools/Body/check_bodies.sh` must pass, and a game
  run's log must end in `BODY CHECK PASS (end)`. A run with `BODY CHECK FAIL` or a line `BODY WRONG` is a fault to fix, not to note.
- Clips move the hips; the capsule moves the man; the gun places the hands (`Docs/SealHolds.md`). Only the owner approves a hold.

## Do not

- Write `Saved/SaveGames/Profile0.sav`: automated runs always use `-ZSNoSave`. The owner's progress is in `Builds/Kestrel/Windows/Zombieshooter/Saved`.
- Build, import or package while the game or the editor runs. One game run at a time.
- Turn on virtual shadow maps, `r.Lumen.AsyncCompute` or Nanite tessellation: they hung the graphics card.
- Commit packs, `/Game/ZS_Imported`, `Saved/` or `Builds/`: the repository is public.

## Where things are

`Docs/SealScorecard.md` the scores and what is missing, `Docs/SealAfghanistan.md` the plan and the credits spent, `Docs/SealCities.md` the city and the rooftop missions, `Docs/SealNewMissions.md` the lake compound and the Kuwait hospital, `Docs/SealMission.md`
the mission, `Tools/Test/` test runs, `Tools/Package/package.ps1` the build the owner plays. After packaging, run
`Tools/Package/check_missing.py` on a packaged run's log: content the package left out fails silently in the game.
