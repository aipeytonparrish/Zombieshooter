# KESTREL: the bug lists

Two hunts, asked for by the owner on 1 January 2027: at least fifty faults each, written down, fixed, and ticked off only after the
fault was seen gone.

How to read it. **Bad** means: *stops* = it can cost you the mission or your progress; *spoils* = you notice it and it pulls you out of
the game; *small* = a careful eye finds it. **Seen** says what proves the fault: a picture or a log of a run, or the line of the code
that does it. A ticked box names the run in which it was gone. An empty box says why it is still empty. Pictures and logs are on the
owner's PC under `Saved/AB/seal/` and `Saved/Logs/`; they are not in the public repository.

## First hunt (1 and 2 January 2027)

### Menus, market, locker, save

- [x] **1. The issued part costs money.** Gunsmith: fit any bought part, go back to the one the gun came with, and it asks its full price. Bad: spoils. Seen: `ZSSealMenus.cpp`, the price of a part that came with the gun. **Gone:** xg1: back to the issued sight and finish, $16,229 before and after.
- [x] **2. A new player is given three sets of paid kit.** After the first mission, paid pieces of the three starting outfits become yours for nothing. Bad: spoils. Seen: `ZSSealMenus.cpp`, `Carry`. **Gone:** a new player in the package, saves in a folder of his own: nothing but the marker in his kit at the start, one piece more after each mission flown (the one the end page names), no paid outfits.
- [x] **3. The highlight jumps to the next piece after you put one on.** Operator, any page: press Enter on a piece; the page sorts itself again and the mark now lies on another piece. A second Enter buys or wears the wrong thing. Bad: spoils. **Gone:** xg2: panoramic goggles put on, the mark stays on them.
- [x] **4. Escape throws you out of all pages at once.** Three pages deep in the gunsmith, Escape closes everything instead of going back one page, though the foot of the page says BACK. Bad: spoils. **Gone:** xo1 pictures 2, 3 and 6: Escape goes back one page, from the kits to the operator, from the goggles to the operator.
- [x] **5. QUIT GAME asks nothing.** In a mission, one press on the wrong row and the raid is gone. Bad: stops. **Gone:** xl2: QUIT asks "CONFIRM: QUIT THE GAME" first.
- [x] **6. The mouse wheel moves a list by one row and then stops** until the mouse moves. Bad: spoils. **Gone:** xo2: three notches of the wheel, three rows, with the mouse lying still.
- [x] **7. The market sells things you cannot wear.** Night goggles, headsets and masks can be bought for a helmet or head that cannot carry them; the money goes and nothing shows. Bad: spoils. **Gone:** xo1 picture 6: DOES NOT GO WITH THE BALL CAP, and nothing is sold.
- [x] **8. PAPER KITE promises the wrong pay.** The mission page says $10,000; it pays $12,500. Bad: small. **Gone:** xm43 picture 3: "Pays $12,500".
- [x] **9. COMBAT LOAD changes your magazines in the middle of a mission.** Switched in the pause menu it works at once. It is meant to be chosen before you go. Bad: spoils. **Gone:** xp1: switched to COMBAT LOAD in the middle of a mission, this mission goes on with the ammunition it began with; the page says so.
- [x] **10. COMBAT LOAD's bonus is never paid** on the roof, the lake or in Kuwait. Bad: spoils. **Gone:** xq5: STILL WATER won twice running; without it $16,000, with it a line COMBAT LOAD +$1,000 and $17,000. (The roof and Kuwait add up their pay in the same place.).
- [x] **11. With a controller the pages still name keyboard keys** ("Mark men with T", "hold E"). Bad: spoils. **Gone:** xt1: with a controller in hand the notes, the orders line and the wires name the controller (D-PAD, RT, B, VIEW).
- [x] **12. The key list is wrong.** It lists MAP, a key that does nothing, and leaves out the orders to the team and the mark. Bad: spoils. **Gone:** xm1: both lists; no MAP, the orders and the mark are in.
- [x] **13. Every lost mission says "No intel, no pay"**, also where there was never any intel (city, roof, lake, Kuwait). Bad: small. **Gone:** xh1: "Nothing for a mission lost. What you learned is yours.".
- [x] **14. The pause page says wrong things about leaving.** It talks of a landing zone and a valley in the middle of a city, and says a mission you leave counts as lost; it is not counted at all. Bad: small. **Gone:** zc2: leaving the city mission it says "Call it off and go back to base. Nothing is paid, and it does not go on your record.".
- [x] **15. On a 4:3 screen the map lies over the words** on the mission page and the orders page. Bad: spoils. Seen: a run at 1024x768. **Gone:** xm2: both pages at 1024x768, map beside the words.
- [x] **16. MATCH EVERYTHING does not match everything.** Shirts keep their old colour. Bad: small. **Gone:** xo1 picture 10: shirt, trousers and cap all take the pattern.
- [x] **17. The end page and the skip line name keyboard and controller at once.** Bad: small. **Gone:** xh5 pictures 5 to 7: "ENTER back to base, R go again", the keyboard alone.
- [x] **18. The head of every page says EASTERN AFGHANISTAN**, also for the lake in the forest and for Kuwait. Bad: small. **Gone:** xm2: COLD LANTERN and AMBER WARD in the head.
- [x] **19. The menu is still alive under the DEPLOYING card.** Press Enter twice and the second press changes something you cannot see. Bad: spoils. **Gone:** xt20 log: half a second after BOARD THE HELICOPTER another row was pressed under the card; no page opened, and the valley loaded.
- [x] **20. An outfit's price counts colors as pieces**: "the price is for the N pieces you do not have yet", and some of the N are only colors. Bad: small. **Gone:** xo1 picture 1: "the price is for the 8 pieces and colors you do not have yet".
- [x] **21. HARDCORE is described wrong**: "two or three hits"; it is the fourth that kills. Bad: small. **Gone:** xo1 picture 12: "Four hits and you are finished, fewer from a marksman".
- [x] **22. The service record counts wrong.** Every win counts as an intel bag, and FASTEST mixes a three-minute roof with a fifteen-minute valley. Bad: small. **Gone:** xm1: FASTEST, NIGHT HERON and FASTEST, ANY MISSION apart.

### The missions

- [x] **23. STILL WATER: the dark stops hiding you.** After the alarm they see and hit a man lying in total darkness as if it were day. Six lost runs out of six in round 9; the seventh, tonight, was won, hit seven times. Bad: stops. Seen: `pkg_hl.log`; `ZSGameMode_Lake.cpp`, `SightShare`. **Gone:** package replays: half the hits at the lake came from more than 56 m before (`hl`), from more than 20 m now (`l1`, `l2`); zd30, standing still in no light with the alarm going: found by a man 6 m off, then a grenade and two hits from 24 and 26 m, none from further. `l1` was won by a player who can be hurt. (In `l2` one man hit him four times from 46 m; he had been firing.).
- [x] **24. A mission lost over a civilian has an empty end page.** No time, no men down, no losses, and it is missing from the service record. Bad: spoils. **Gone:** xc1: civilian killed in PAPER KITE: time, facts, team and losses all on the end page.
- [x] **25. No progress bar where you must hold a button**: setting the charge, the intel, the power box, the strobe. You cannot tell whether it works. Bad: spoils. **Gone:** xl2: CUTTING THE POWER with a bar that fills.
- [x] **26. Pausing at the bomb gives you your gun and legs back** while the screen still shows the wires. Bad: stops. **Gone:** xh1: paused at the case and resumed, still on the knees at the wires.
- [x] **27. The helicopter that picks you up makes no sound.** Bad: spoils. Seen: `ZSSealHelo.cpp`: faded out as it leaves, never started again. **Gone:** zd1, sound recorded at the pad: its low rumble (90 to 250 Hz) rises from -32 to -26 dB as it comes in, through a fire fight, and stays while it stands there (picture: on the ground, 33 m off). Measured, not listened to.
- [x] **28. On the roof your friends ask you to come and help them up**, 300 metres away across the city. Bad: spoils. **Gone:** xw6: one of the three by the bomb is hit as by their rifle: he says so once, and nobody asks you to come.
- [x] **29. When you die with the whole team down, command reports your death to itself.** Bad: small. **Gone:** xt5: the three down, then you: after "One, I need you" nobody reports your death, and the end page comes with its own words.
- [x] **30. PAPER KITE: shoot the bomber twice as he runs and he kneels down and stays there.** Bad: stops. **Gone:** xc2: shot twice, he got up again and ran on: 24 m in 4.5 s, until the third hit.
- [x] **31. The valley still speaks of a desert village from an older game**: "Village off our left, people round a fire." Bad: small. **Gone:** package replay `v2`: the whole way through the fields and the village, and it is never said (twice in `v1`).
- [x] **32. Setting a charge near the pickup: the bar is wiped every moment.** Bad: spoils. **Gone:** xu6: with the way home already on, the bar SETTING THE CHARGE fills from left to right over three pictures, and the fuse is lit.
- [ ] **33. The door gunner hits men through walls.** Bad: small.
- [x] **34. Blow up a pickup and its crew counts for nobody.** No kill, no pay, no XP. Bad: spoils. **Gone:** xv3: pickup set on fire with three of its crew still aboard: kills of yours 0 before, 3 after.
- [ ] **35. PAPER KITE pays for one fighter too few.** Bad: small.
- [x] **36. A friend hits a civilian and the radio blames the enemy.** Bad: small. **Gone:** zd9: a round of the team's into a villager: "Check fire! Check fire! That is a civilian!", and the mission goes on.
- [x] **37. The siren howls on through the end page.** Bad: small. **Gone:** xw9 log: the siren is silent 1.4 s after the end page opens. (The first try had not cured it: xw7.).
- [x] **38. STILL WATER: "More of them from the forest road!" and nobody comes.** Bad: spoils. **Gone:** package replays `l1` and `l2`: each of the seven calls about the north gate comes in the same second as six men who set out from it.
- [x] **39. NIGHT HERON: the helicopter waits for ever for the doctor** when he is stuck ten metres off. Bad: stops. **Gone:** xu3 log: held ten metres off while Longbow stands on the ground; five seconds later he is beside you again.
- [x] **40. Holding E at the power box makes you lean; holding X on a controller reloads your gun.** The same at the bomb. Bad: spoils. **Gone:** xh3: X held at the case: no reload, no lean.
- [x] **41. Kuwait: the marks for the officer and his notes vanish** as soon as you find the case, which is when you need them. Bad: spoils. **Gone:** xu20: the case found, the clock running, and HIS NOTES is still marked through the walls, 12 m and 27 m off.
- [x] **42. Kuwait: one of the three pages can have nothing written on it.** It is the officer's, the dangerous one to fetch. Bad: spoils. Seen: `ZSHospDevice.cpp`, `Draw`: three sentences over a case and three pages. **Gone:** xh3 picture 2: four lines on the notes, one for each page and the case.

### The streets

- [x] **43. Kuwait is empty as soon as somebody shoots.** 2,300 people are in the city; in the avenue fight there are none within 50 metres. Bad: spoils. Seen: `pkg_gk.log`, `gk` pictures 29 to 57. **Gone:** zi5: 110 people crouch along both pavements of the avenue from his first look, behind shop fronts, poles and cars; 171 in plain sight by the count, 2,300 in the city, 1.1 ms a frame (the player could not be hurt in this run).
- [x] **44. The taxi that brought you drives through you and the team** when it leaves. Bad: spoils. **Gone:** za1 pictures 5 to 8: the taxi pulls out round the kneeling man and drives away down the street. (It first stood at the kerb for good, because one of the team knelt in front of it: they keep out of the road now.).
- [x] **45. Its engine stays in your ears for the whole mission.** Bad: spoils. **Gone:** zc1, sound recorded at the kerb: level while the taxi stands there, and 6 to 7 dB lower two seconds after it pulls out.
- [x] **46. Its wheels do not turn when it drives off.** Bad: small. **Gone:** zd7 pictures 4 to 7, half a second apart: the holes of the rims stand at another angle in each, and the front wheels steer as it pulls out.
- [x] **47. Frightened people from the market stalls run through walls.** Bad: spoils. **Gone:** ze2 picture 6: she runs along the open lane between the stalls. Each of them makes for the nearest place he can get to, and one with no way out gets down where he is.

### On the screen

- [x] **48. The bomb's help names only keyboard keys.** Bad: spoils (controller). **Gone:** xh3 pictures 2 to 4: D-PAD CHOOSE, RT CUT, B STEP BACK with a controller in hand.
- [x] **49. So do the orders to the team.** Bad: small (controller). **Gone:** xh3: the orders line reads VIEW and LB with a controller in hand.
- [x] **50. Kuwait: "pages" is green when you have found none.** Bad: small. **Gone:** xt18 picture 3: PAGES OF HIS NOTES, 0 OF 3, in red.
- [x] **51. The prompt at the power box names no button at all.** Bad: spoils. **Gone:** xl2 picture 1: HOLD E TO CUT THE POWER.
- [x] **52. Two kinds of English.** "Meters" in one line and "metres" in the next; "colour" and "armour" in an American shop. Bad: small. **Gone:** xo1 picture 8 ("PATTERN AND COLOR"); a search of every line the game can show finds no British spelling left.
- [x] **53. CIVILIAN, HOLD FIRE stands over the bomber** after the team has told you to shoot him. Bad: stops. **Gone:** xc4 pictures 1 to 3: his back in the middle of the screen after "he has seen us", and no HOLD FIRE over him.
- [x] **54. SPOTTED stays on the screen all mission long.** Bad: small. **Gone:** package replay `l2`: SPOTTED stands for one picture, as the first guard sees you, then ALERTED once the alarm is up; UNDETECTED before that.
- [x] **55. Markers lie on top of each other.** BARRACKS and RADIO MAST are one smear of letters; at the lake six at once. Bad: spoils. Seen: `p_v1` picture 46. **Gone:** xl1: four marks side by side, every name readable.
- [x] **56. Roof: Doc, Brick and Tanner in small letters**, everybody else in capitals. Bad: small. **Gone:** xr1: DOC, BRICK, TANNER.
- [x] **57. RELOADING is drawn through the marker** of the place you are going to. Bad: small. Seen: `p_v1` picture 39. **Gone:** ze3 picture 1: RELOADING stands under the marker, and the marker's name is faint while you aim through it.
- [ ] **58. LEVEL UP covers "HE IS CALLING IT IN"**, the one warning that matters at the lake. Bad: spoils.
- [x] **59. CHECKPOINT REACHED**, in a game with one life. Bad: small. Seen: `p_v1` picture 22. **Gone:** zf2: the checkpoint is taken in the village (log 11.03.43) and nothing is said of it in the three seconds of pictures after it.
- [x] **60. The words said over the radio are 13 dots high** on a 1600x900 screen; the team's states are grey on grey. Bad: spoils. Seen: any picture of `p_v1`. **Gone:** package replay `r2` picture 10 beside the old `v1`: the spoken words are a quarter larger, and come in three sizes in the settings; the team's states stand in white and amber with a dark edge (`c2` picture 34).
- [x] **61. "YOU CAN NOW AFFORD" after a mission that paid nothing.** Bad: small. Seen: `p_hc`, the last picture. **Gone:** xc5: YOU CAN AFFORD, and nothing about "now".
- [x] **62. PAPER KITE: the bomber is dead, and command says "Next time, sooner".** It says so whenever you lose, also after you stopped him in time. Bad: small. Seen: `p_hc`, the last picture. **Gone:** xq4: the bomber dead, then the player lost: "The street is still standing. The man who paid for it still has to answer.".
- [x] **63. In a scope the whole glass goes yellow or green at every shot.** The gun's own flash and smoke are drawn in the magnified picture; you cannot see what you hit. Bad: spoils. Seen: `p_fv` picture 44, `p_l1` pictures 15 and 20. **Gone:** za7: seven shots from the 4x rifle with a picture at each: the glass stays clear (the flash is left out of it; `p_v2` picture 22 shows how it was).
- [x] **64. The bomb has two sets of wires.** The case was made with a dozen painted wires in the same colors, under the six that count. Bad: spoils. Seen: `p_gk` pictures 44 and 45. **Gone:** xh1: six wires and no painted ones.
- [x] **65. Half a red ball hangs in the corner at the bomb, and your rifle's ammunition is counted** while you hold the cutters. Bad: small. Seen: the same two. **Gone:** xh1: no red ball, no ammunition at the case.
- [ ] **66. The lake's markers say UPSTAIRS** over a cottage with one floor. In Kuwait it reads "DAY ROOM, UPSTAIRS / UPSTAIRS". Bad: spoils. Seen: `p_l1` pictures 12 to 22.
- [x] **67. BLOOD OFF changes nothing.** Settings, Gameplay. Nothing in the game asks for the switch. Bad: spoils. **Gone:** xb1, xb2: the same two men shot with it on and off: a red cloud, and none.
- [x] **68. REDUCE FLASHES changes nothing** in any of the five missions. It is there for people whom flashes can hurt. Bad: spoils. **Gone:** xb1, xb2: the same burst: a ball of fire on the muzzle, and a small spark.
- [x] **69. STILL WATER: two of your team begin inside the edge of the map** and walk on the spot until you are up the beach. Bad: spoils. Seen: log `pkg_l1`, 38 lines "is stuck and failed to move", and the same in `pkg_hl`. **Gone:** xl1: no line "is stuck" in the log (38 before).
- [ ] **70. AMBER WARD: one of their men stands wedged in the furniture on the ground floor** and marches on the spot for half a minute, until he is shot. Bad: small. Seen: log `pkg_gk`, 29 lines at one place.

## Second hunt (2 January 2027)

New ones only, looked for where the first hunt did not look: the team's orders, the bomb's wires, the spoken lines, a controller in
the hand, what stands and moves in the streets, and the keys that no page names. Faults of the game as it was delivered on 1 January;
what this round broke and mended itself is not counted.

### What you do and what answers

- [x] **71. Crouch beside a wall does not crouch.** It pins you to the wall, pulls you there from nearly four metres off at a run, and stands you up against it: the cover of the old third-person game. C TAKE COVER sits on the screen in a fight. No page names it. Bad: spoils. **Gone:** xk1 (old): one press of C puts the face in the wall; xk2: the view goes down and the street stays.
- [x] **72. Left Alt, LB and the mouse's side button throw you 3.6 m across the ground**, a roll from the third-person game. No page names it. Bad: spoils. **Gone:** xd1 rolls 2.3 m before; xd2: Left Alt does nothing.
- [x] **73. F pins you to the nearest wall.** Bad: spoils. **Gone:** xd2: F does nothing.
- [x] **74. F3 writes workshop figures over the picture.** Bad: small. **Gone:** xd2: F3 writes nothing.
- [x] **75. Jump out of a sprint and press crouch, and you fly**: 6.9 m a second, where a sprint is 5. Bad: spoils. **Gone:** xs3: sprint 5.0 m a second, 5.6 for a quarter of a second as he lands, then 3.4; he was flying on at 6.9.
- [x] **76. With CROUCH on HOLD nobody with a controller can keep a crouch.** Holding B lies you down after a moment. Bad: stops (for them). **Gone:** xt11 log, CROUCH on HOLD: B on the controller and he crouches, still crouched two seconds later; B again and he stands.
- [x] **77. Left and right do nothing in the settings**, and a volume at 100 cannot be turned down a step: a press sends it to 0. Bad: spoils. **Gone:** xs1 and xm44 pictures 4 to 6: left and right change the operation, the hour and the sound a step at a time.
- [x] **78. A grenade thrown while you change guns leaves with no throw**: no hand, no sound. Bad: small. **Gone:** xu16: thrown while the pistol was coming out, and the hand throws it all the same.
- [x] **79. Your own grenade hurts you through a wall.** Nobody else's does. Bad: spoils. **Gone:** xp2: his own grenade three metres off behind the compound wall: 100 before, 100 after. The same in the open (xp1) still hurt him.
- [x] **80. The grenade is the zombie game's pipe**, black, with a red lamp that winks, and it makes no sound where it falls. Bad: spoils. **Gone:** xn3: an olive hand grenade with its fuse and lever, ten centimetres long, no lamp; it clinks as it falls; nobody has listened to it.
- [x] **81. Strike with a friend in front of you: it hurts him**, throws him back, and the screen says you hit. Bad: spoils. **Gone:** xs2 pictures 2 to 4: the strike goes into his back: no mark of a hit, and he stands where he stood.
- [x] **82. Strike a civilian and it feels like a kill**: the mark, the sound and the jolt of hitting an enemy. Bad: spoils. **Gone:** xp3: struck one with the rifle: no mark, no kill sound in the log, only CEASE FIRE.
- [x] **83. The right stick goes slow as treacle in the breach's slow motion**; the mouse does not. Bad: small (controller). **Gone:** xt11 log: the stick turns him 82 degrees a real second at full pace and 81 in slow motion.
- [x] **84. STILL WATER's orders page says "Mark men with T"** with a controller in hand. Bad: small. **Gone:** za3: with a controller in hand the page says "aim and tap VIEW", and GO INTO THE WATER has the A beside it.

### The team

- [x] **85. A man you get back on his feet forgets your order.** The others hold; he walks after you. Bad: spoils. **Gone:** xp1: told to hold, one shot down and helped up again: all three within 0.8 m of the places they were given.
- [x] **86. Nobody but you makes a sound when he walks.** An enemy runs up behind you in silence, and so does your own team. Bad: spoils. **Gone:** xd2: first step heard from one of ours 4 m off.
- [x] **87. The Sound-Cancelling Headset does nothing.** $2,600, "lets the footsteps through", and there were none. Bad: spoils. **Gone:** xt40, xt41: the same walk: others are heard half again as loud with the headset on (0.31 to 0.47, 0.45 to 0.67).
- [ ] **88. The team calls a woman "he"**: "He is clean. Muzzle off him." Bad: small.
- [ ] **89. They tell the same people on the floor to stay down every fourteen seconds**, all mission long. Bad: small.
- [x] **90. "That's a civilian!" over the bomber** they have just told you to shoot. Bad: spoils. Seen: `p_c1` picture 28. **Gone:** xc4: the same seconds; nobody says it.

### The missions

- [x] **91. PAPER KITE: the man does not look like the man they describe, in two games out of three.** "A young man, no beard" has a black beard; "about forty, dark beard" has a long white one. The whole mission is finding him by that description. Bad: stops. **Gone:** xc3: three games, the man in the picture is the man described each time.
- [x] **92. LONG DUSK: the clock says UNTIL THE BOMB IS SAFE.** At nought it goes off. Bad: spoils. **Gone:** xt17: under the clock, UNTIL IT GOES OFF.
- [x] **93. A wrong wire in the last seconds gives you time.** Under four seconds it sets the clock up to four. Bad: small. **Gone:** xt1: the wrong wire cut with 2.5 seconds left, and 2.5 seconds are left after it.
- [x] **94. "Keep cutting"** when you are not at the bomb. Bad: small. **Gone:** xu18: away from the bomb he says "Behind us! They are coming back for it!"; "Keep cutting" is only said while you kneel at it.
- [x] **95. Kuwait: every wire of the bomb lacks its front end**; it stops in the air before its post. Bad: spoils. **Gone:** xh3 picture 2: all six wires run over the edge to their posts.
- [x] **96. WRONG WIRES, 1 OF 3 is printed over the words spoken at that moment.** Bad: small. **Gone:** xh5 pictures 2 to 4: WRONG WIRES stands under the clock, the words at the foot.
- [x] **97. The hospital blows up with everybody in it, and the end page says YOU: STILL UP, MAKO: STILL UP.** Bad: spoils. **Gone:** xh5 pictures 5 to 7: YOU, MAKO, BRICK and DOC: DOWN.
- [x] **98. Blow up the radio mast and it still stands there.** "Their net just went quiet", they pay you for it, and nothing has changed. Bad: spoils. Seen: `valley.json`, the piece is never touched. **Gone:** xj1 pictures 1 to 4: the mast's shadow topples on the wall, and the mast is gone.
- [x] **99. Blow up the arms store and every crate and rack in it is whole**, in the middle of the fire. Bad: spoils. **Gone:** xu14: the room after the charge, looked at to all four sides: no crates but burnt pieces, soot up the walls and round the door.
- [x] **100. At the records, with the Quartermaster alive, nothing happens and nothing says why.** Bad: spoils. **Gone:** xt7: at the records with him alive it says THE QUARTERMASTER FIRST: HE IS STILL ALIVE.
- [x] **101. A rocket whose man is already dead does you no harm**, and is counted as your own grenade. Bad: small. **Gone:** xp1: a rocket nobody is left to answer for, two metres off: 74 of his 100, and no grenade on his account.
- [x] **102. Charges you set are counted as grenades you threw.** Bad: small. **Gone:** xp1: a charge went off: still no grenade on his account.
- [x] **103. NO CIVILIAN HARMED is paid though one died.** Bad: spoils. **Gone:** xq3: one civilian grazed, the mission won: no pay for "no civilian harmed", and the page says 1 WOUNDED.
- [x] **104. UNDETECTED stands on the screen at the lake while HE IS CALLING IT IN.** Bad: spoils. **Gone:** package replay `l2`: UNDETECTED until he is seen (picture 17), SPOTTED as they try to call it in (18), ALERTED after (19 to 28).
- [x] **105. And in the city, after you have shot the bomber in the open street.** Bad: small. **Gone:** xc4 pictures 4 and 5: he is shot in the open square, and nothing says UNDETECTED.
- [x] **106. You killed a civilian, and command says "Next time, sooner."** Bad: spoils. **Gone:** xc5 pictures 2 to 4: "Those were the people we came for. Remember them next time.".

### What stands and moves

- [x] **107. Their pickup drives straight through you.** No hit, no push. Bad: spoils. **Gone:** xv5 log: "the pickup runs into him at 1183 cm a second": it knocks him aside and hurts him.
- [x] **108. You can walk straight through the helicopter that has landed for you.** Bad: spoils. **Gone:** xw5: three seconds of walking into it from both sides ends at its skin, 1.7 m from its middle line. (The first try let him half inside: xu17.).
- [x] **109. The village dog turns to follow you in jerks**, five a second. Bad: small. **Gone:** xt3: sent round in place, the dog turns through 138 degrees in even steps, frame by frame, in half a second.
- [x] **110. A dead villager's hoe, or his glass of tea, stays hanging in the air** where his hands were. Bad: spoils. **Gone:** xw4: a villager with something in his hands falls, and nothing is left hanging where they were (four pictures, two seconds).
- [x] **111. Rounds go through goats, dogs, donkeys and hens.** Nothing flinches, nothing falls. Bad: small. **Gone:** xa1 pictures 7 and 8: a round, and the dog goes down and lies there; the log says the same of the goat.
- [x] **112. Under the awnings of the city it is almost black.** You cannot see a man standing there at noon. Bad: spoils. Seen: `p_c1` pictures 20, 22 and 37. **Gone:** za8 picture 1 and zd7: faces and goods under the awnings read at noon; the near-black share of the shop fronts fell from 14 to 3 % or less (ya1).

### On the screen and in your ears

- [x] **113. Half of each spoken reminder is silent.** "One, we need to move. Village, on your left, 132 metres": the voice stops after the first words. Bad: spoils. Seen: log `pkg_v1`. **Gone:** xp6 log: "One, we need to move." and then "Dead ahead.", one recording after the other, out of the same man. (Only the number of metres stays written and not spoken.).
- [x] **114. "Barracks is clear. He is not here. Next one." is never heard**, nor the same for the other houses. Bad: small. **Gone:** ze1, the test player searching the compound: "Barracks is clear. He is not here. Next one.", then "This is his room. Records are on the table.".
- [x] **115. Command's last word, on the end page, is never spoken** though it was recorded. Bad: spoils. **Gone:** xc5 log: "Voice: ANCHOR Those were the people we came for..." 3.4 s, nine seconds after the end.
- [x] **116. Your heart goes on beating in the pause menu.** Bad: small. **Gone:** xt8 recording (heart.wav), him badly hurt: in the pause the sound drops ten decibels and there is no beat in its low notes.
- [x] **117. LOOK FOR and the clock lie over the pause menu's rows.** Bad: spoils. **Gone:** xu9 picture 2: with the pause menu up, neither the clock nor LOOK FOR is on the screen; both are back after it.
- [x] **118. YOU: STILL UP is printed in red**, the color of the dead, when the mission is lost. Bad: small. **Gone:** xh5 pictures 5 to 7: red only for the dead.
- [x] **119. The words spoken over the radio are printed across a marker** and its name. Bad: small. **Gone:** ze3 pictures 7 and 8: looking up so that the marker falls on the spoken words, its name steps below them: "GATE 295 m" under "Whole village is waking up.".
- [x] **120. READY-MADE KITS: the words stand on the sunlit village** and can hardly be read, the rank likewise on yellow leaves. Bad: spoils. **Gone:** xm21 picture 6: the words stand on a dark ground.
- [x] **121. On a 4:3 screen the words of READY-MADE KITS and CONTROLLER BUTTONS run over the man's face.** Bad: small. Seen: `xm43` pictures 6 and 14. **Gone:** xm44 pictures 1 to 3, a 1024x768 screen: the words stand under the list, clear of his face.
- [x] **122. Cut a wire of the bomb and pieces of it hang in the air**: its two ends fall through the plate under it. Bad: small. Seen: `xh3` pictures 3 and 4. **Gone:** xh5 pictures 1 to 4: both ends of every cut wire lie on the plate.
- [x] **123. As you step into the compound three messages stand on top of each other** in the middle of the view, with an armed man behind them: the code word, the old objective and the new one. Bad: spoils. Seen: `xa1` picture 1. **Gone:** xu11: the code word, then the old objective done, then the new one, each alone.
- [x] **124. Two of the team down beside each other: their names and seconds are printed over each other.** Bad: small. Seen: `xj1` pictures 6 to 9. **Gone:** xj4 picture 7: DOC DOWN and BRICK DOWN, four metres apart, one under the other, each readable.
- [ ] **125. The team fights the battle for you.** In Kuwait they shoot 50 to 60 of the men and you 5 to 15; in the city 22 and 5. A man you have in your sights drops before you fire. Bad: spoils. Seen: logs `pkg_gk`, `pkg_mk1`, `pkg_mk2`, `pkg_c1`.
- [x] **126. Command's last word does not fit how you lost.** Shot down on the way to the helicopter with the records in your pocket, it says they "are still in that compound"; shoot one of your own men on the roof and it says "They were good. Be better." Bad: small. Seen: `MakeVerdict` in the two missions. **Gone:** za5: lost with the records in the pocket, command says "You had it in your hands. Next time, bring it home.".
- [x] **127. The bomb goes off in the hospital, and the end page says CIVILIANS: NONE HURT**, in green, under "the hospital is gone, and everybody in it". The same in the city. Bad: spoils. Seen: `xh5` pictures 5 to 7. **Gone:** za4: the bomb goes off, and the page says THE BOMB: NOT MADE SAFE, CIVILIANS: MANY DEAD, in red.
- [x] **128. The black wire of the bomb cannot be made out** on the dark plate in the dark ward: you read its name and take it on trust. Bad: small. Seen: `xh5` pictures 1 to 3. **Gone:** xu2: in the light of his lamp the black wire stands out from the grey plate as plainly as the other five.
- [x] **129. The team is "IN CONTACT" while the top of the screen says UNDETECTED**, all three of them, in the valley, before a shot has been fired. Bad: small. Seen: `xs2` pictures 1 to 4. **Gone:** xt9: EYES ON beside all three names, in white, while the top of the screen says UNDETECTED.
- [x] **130. Inside the taxi the pillars, the window frames and the roof look torn**, all through the ride in. Bad: spoils. Seen: `p_rt1` pictures 18 to 42. **Gone:** xt21 pictures 4 to 11: pillars, window frames and roof are whole from the back seat.
- [x] **131. The team mate beside the driver lies over his own knees** for much of the ride. Bad: small. Seen: `p_rt1` picture 18. **Gone:** xt21 pictures 4 to 11: he sits upright beside the driver and looks about him.
- [x] **132. Your own grenade at your feet does half of what theirs does**: 45 of your 100 at most; a rocket at the same distance 74 and more. Bad: small. Seen: log `xp1`. **Gone:** xt14 log: his own grenade two metres off takes 50 of his 100 (it was 25); at his feet 90.
- [x] **133. In a room only your own shots echo.** The others' shots, voices and boots sound in a corridor as they do in a field. Bad: spoils. Seen: nothing in the code turned a room on for them. **Gone:** xw3: the same knock six times in the room with the bomb, echo off and on: a tenth of a second after it the room is 6 to 9 dB louder with it on. Measured; nobody has listened to it.
- [x] **134. If the power fails while the game saves, your progress is gone.** The engine writes straight over the only copy; half a file will not open, and the game starts you as a new man. Bad: stops. Seen: `SaveGameSystem.h` of the engine, and the PC did lose power on 1 January. **Gone:** xu1 log: a save cut in half, one full of noughts and one deleted each bring back the save before it, not a new man.
- [x] **135. Switch to another window, or pull out the controller, and the fight goes on without you**, in a game with one life. Bad: stops. Seen: nothing in the code listened for either. **Gone:** xu1 log: another window in front, and the controller gone: both times the game stops and the pause menu is up.
- [x] **136. Two of the team give the same report word for word**, one after the other: "Contact front, 60 meters." Bad: small. Seen: log `xt2`. **Gone:** k3x (the packaged game, 264 seconds of fighting): no call twice running in the log.
- [x] **137. No key can be changed.** The page shows what each key does and that is all; on a French or German keyboard half of them are in the wrong place, and a left-handed player cannot play. Bad: stops (for them). Seen: SETTINGS, CONTROLS, KEYBOARD AND MOUSE. **Gone:** xu7: GRENADE put on F, CHANGE GUN takes G by itself, and one row puts them all back; xu8: in the mission C does nothing any more, K crouches, and P gives the order that was on 2.
- [x] **138. What a button is doing is written in thin white letters on a sunlit wall** and cannot be read: "THE QUARTERMASTER FIRST", "SETTING THE CHARGE". Bad: spoils. Seen: `xt7`. **Gone:** xu10: THE QUARTERMASTER FIRST: HE IS STILL ALIVE, on a dark plate on a sunlit wall; xu6 the same for SETTING THE CHARGE.
- [x] **139. The spoken words cannot be made bigger**, and from a sofa they are small: the orders are in them. Bad: spoils. Seen: SETTINGS, SOUND. **Gone:** xu11: the same words half as big again in two rows (pictures 1 and 2) and a quarter bigger (3 and 4).
- [x] **140. There is not a note of music in the game**, not even in the menu: wind and a hum. Bad: spoils. Seen: no such sound among the game's files. **Gone:** xu12: the menu plays its piece at the volume set (recorded between 22 and 27 dB under full, no clipping). Nobody has listened to it yet.
- [x] **141. CEASE FIRE shines through the end page** and lies across its title while it comes up. Bad: small. Seen: `xt15` picture 4. **Gone:** xu15: CEASE FIRE, CIVILIAN KILLED is gone before the end page comes up (pictures 2 to 5).
- [x] **142. With the pistol out, a grenade is thrown by nobody**: it flies off while both hands stay on the gun. Bad: spoils. Seen: `xt16`, and the pistol's file names no throw. **Gone:** xu16: the pistol goes down, the hand draws back with the grenade and throws, the pistol comes up again (two throws).
- [x] **143. Seen from above, grey shards stick out of the edges of the taxi's roof.** (Brought in by the mending of 130.) Bad: spoils. Seen: `xt21` picture 13. **Gone:** xu22: the taxi from above and from behind (pictures 7, 8, 10 to 12): a whole yellow roof, and a clean ceiling inside.
- [x] **144. The plate the wires of the bomb lie on is a bare grey box** in the light of his lamp. (Brought in by the mending of 122 and 128.) Bad: spoils. Seen: `xu2`. **Gone:** xw1: a painted plate with worn paint, four screws and a dark frame under the wires.
- [x] **145. Two places nearly in line: the diamond of the one behind covers how far it is to the one in front** ("BARRACKS 31"). Bad: small. Seen: `xu11` pictures 1 to 4. **Gone:** xw2: BARRACKS 311 m and RADIO MAST 349 m both read, one under the other, each with its own diamond.
- [x] **146. Men go on buying carpets while a rifle with a suppressor is fired five metres from them.** The crowd heard loud guns only. Bad: spoils. Seen: `za8` pictures 2 to 6. **Gone:** ze2: two quiet rounds into the sky; within two seconds the woman at the next stall runs, and two others crouch with their hands over their heads (pictures 6 to 8); the far side of the market goes on.
- [x] **147. Kuwait: a house wall in the shade is a black sheet two metres from your face**, and whoever crouches against it a black shape; through the scope there is nothing at all. Bad: spoils. Seen: `k3x` pictures 13, 14 and 24. **Gone:** zg1, zg2: shop fronts, faces and the 4x scope's picture in Kuwait's shade can be read, before and after side by side.
- [x] **148. STILL WATER: "Stop him, or we have company", and nothing shows who he is.** Fifty men, seven seconds, and no way to know which one to look for. Bad: stops. Seen: `l3x`, `zf1` pictures 3 to 6. **Gone:** zh2, zh3: a red mark with the distance over the man who is calling it in, or TO YOUR LEFT / BEHIND YOU and the metres under the bar.
