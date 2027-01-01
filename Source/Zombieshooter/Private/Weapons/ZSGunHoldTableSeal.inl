// The per-gun hold table (round 5): made by Tools/Blender/hand_poses.py from the game's soldier and gun meshes. Do not
// edit by hand: run the script again. Per gun: the carry (the grip from the right collarbone's root - forward, right, up
// cm at a 58.3 cm arm - and the gun's pitch, yaw, roll); degrees each hand turns about its palm at the carry and aimed
// (the least wrist bend); cm each palm sits further out (+) from the bar it holds than the game's box put it (the mesh's real
// surface); cm the left hand comes back along the handguard at the carry; cm the right hand sits further up (+) or down
// (-) its grip so the index finger reaches the trigger; and, where the game's grip box was not the part really held (the
// Gewehr 41s: it sat on the trigger guard), the stock wrist's own line - rear low point X Z, front high point X Z.
//          gun, carry fwd right up pitch yaw roll, right turn carry aim, left turn carry aim, right reach, left reach, left back, right up, wrist bar X0 Z0 X1 Z1, left hold X Z half-width half-depth palm-angle (0 = the game's)
ZS_GUN_HOLD(SFCQB, 18.1f, -3.0f, -48.8f, -14.f, -34.f, -6.f, 0.f, 20.f, -15.f, 5.f, 0.26f, -0.52f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.7f, 0.6f, 1.5f, 1.7f, 0.f)
ZS_GUN_HOLD(SFSCAR, 18.9f, -2.4f, -50.3f, -14.f, -32.f, -6.f, 5.f, 20.f, 35.f, 45.f, 0.33f, -1.41f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 9.0f, 1.5f, 1.7f, 2.0f, 40.f)
ZS_GUN_HOLD(SFDMR, 26.5f, 1.4f, -48.6f, -8.f, -28.f, -8.f, 5.f, 20.f, 20.f, 45.f, 0.31f, -0.41f, 6.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFLMG, 26.5f, 4.9f, -52.0f, -6.f, -22.f, -6.f, -10.f, 20.f, 30.f, 45.f, -0.48f, -0.60f, 13.9f, -1.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFShot, 26.8f, 2.5f, -47.6f, -10.f, -24.f, -6.f, -5.f, 20.f, 40.f, 45.f, 0.53f, -1.07f, 14.9f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFAK, 26.4f, 6.1f, -49.4f, -10.f, -20.f, -4.f, -5.f, 20.f, 35.f, 45.f, -1.36f, 1.60f, 7.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFPKM, 25.7f, 5.0f, -53.0f, -3.f, -20.f, -6.f, -15.f, 20.f, 35.f, 45.f, -0.39f, -0.53f, 11.6f, -2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFSVD, 27.8f, 0.3f, -46.0f, -4.f, -28.f, -8.f, 5.f, 20.f, 35.f, 45.f, 0.70f, -1.31f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFM4, 19.5f, -1.5f, -50.3f, -14.f, -32.f, -6.f, 5.f, 20.f, 15.f, 45.f, -0.65f, -0.21f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SF416, 19.5f, -1.6f, -50.2f, -14.f, -32.f, -6.f, 5.f, 20.f, 15.f, 45.f, -0.51f, -0.69f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFMK48, 26.3f, 4.6f, -52.4f, -6.f, -22.f, -6.f, -10.f, 20.f, 25.f, 40.f, -0.23f, -0.65f, 8.9f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFBolt, 27.6f, 2.3f, -47.2f, -8.f, -28.f, -8.f, 0.f, 20.f, 30.f, 45.f, -0.99f, 0.67f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(SFPDW, 18.4f, -2.9f, -48.2f, -14.f, -34.f, -6.f, 0.f, 20.f, -15.f, 5.f, 0.04f, -0.04f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.1f, 2.4f, 1.5f, 1.7f, 0.f)
ZS_GUN_HOLD(SFRPG, 22.0f, 4.0f, -49.0f, -8.f, -20.f, -5.f, 0.f, 20.f, 30.f, 45.f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 14.0f, 1.0f, 2.0f, 2.0f, 72.f)
// (31 Dec: the twelve new ones. Their palms are put on the gun's own surface by the game, ZSBodyHandIK.)
ZS_GUN_HOLD(SFSMG, 18.4f, -2.9f, -48.2f, -14.f, -34.f, -6.f, 0.f, 20.f, 15.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFBLK, 19.5f, -1.5f, -50.3f, -14.f, -32.f, -6.f, 5.f, 20.f, 15.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFLong, 19.5f, -1.5f, -50.3f, -14.f, -32.f, -6.f, 5.f, 20.f, 20.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFSPR, 27.f, 2.f, -47.5f, -8.f, -28.f, -8.f, 5.f, 20.f, 20.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFEBR, 27.f, 2.f, -47.5f, -8.f, -28.f, -8.f, 5.f, 20.f, 25.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFAR10, 19.5f, -1.5f, -50.3f, -14.f, -32.f, -6.f, 5.f, 20.f, 15.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFAuto, 26.8f, 2.5f, -47.6f, -10.f, -24.f, -6.f, -5.f, 20.f, 40.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFFifty, 26.3f, 4.6f, -52.4f, -6.f, -22.f, -6.f, -5.f, 20.f, 30.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
ZS_GUN_HOLD(SFMG60, 26.3f, 4.6f, -52.4f, -6.f, -22.f, -6.f, -10.f, 20.f, -15.f, 5.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 23.1f, -5.2f, 2.f, 2.1f, 0.f)
ZS_GUN_HOLD(SFAKS, 26.4f, 6.1f, -49.4f, -10.f, -20.f, -4.f, -5.f, 20.f, 35.f, 45.f, 0.f, 0.f, 6.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f)
