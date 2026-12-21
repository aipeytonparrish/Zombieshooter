// The per-gun hold table (round 5): made by Tools/Blender/hand_poses.py from the game's soldier and gun meshes. Do not
// edit by hand: run the script again. Per gun: the carry (the grip from the right collarbone's root - forward, right, up
// cm at a 58.3 cm arm - and the gun's pitch, yaw, roll); degrees each hand turns about its palm at the carry and aimed
// (the least wrist bend); cm each palm sits further out (+) from the bar it holds than the game's box put it (the mesh's real
// surface); cm the left hand comes back along the handguard at the carry; cm the right hand sits further up (+) or down
// (-) its grip so the index finger reaches the trigger; and, where the game's grip box was not the part really held (the
// Gewehr 41s: it sat on the trigger guard), the stock wrist's own line - rear low point X Z, front high point X Z.
//          gun, carry fwd right up pitch yaw roll, right turn carry aim, left turn carry aim, right reach, left reach, left back, right up, wrist bar X0 Z0 X1 Z1, left hold X Z half-width half-depth palm-angle (0 = the game's)
ZS_GUN_HOLD(Garand, 14.7f, 1.7f, -41.2f, 5.f, -30.f, -8.f, 40.f, 60.f, 35.f, 45.f, 0.36f, -0.04f, 6.0f, -4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(Thompson, 18.9f, 6.6f, -43.4f, 2.f, -12.f, -4.f, -15.f, 20.f, 35.f, 45.f, 0.41f, 0.37f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(BAR, 17.2f, 5.4f, -48.9f, -3.f, -20.f, -6.f, -15.f, 20.f, 35.f, 45.f, -0.24f, -0.44f, 18.1f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(MP40, 16.2f, 6.0f, -46.4f, -12.f, -18.f, -4.f, 0.f, 20.f, -15.f, 15.f, 0.62f, -0.03f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 9.5f, 5.0f, 3.3f, 2.0f, 0.f)
ZS_GUN_HOLD(MG42, 13.3f, -11.0f, -33.4f, 2.f, -46.f, -4.f, 0.f, -5.f, 45.f, 45.f, 0.18f, -1.50f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 21.0f, 3.4f, 3.4f, 1.4f, 70.f)
ZS_GUN_HOLD(G41, 12.7f, 3.1f, -42.5f, -6.f, -26.f, -8.f, 60.f, 60.f, 40.f, 45.f, -0.54f, 0.79f, 10.1f, 0.0f, -36.0f, -3.5f, -24.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
ZS_GUN_HOLD(G41B, 12.7f, 3.2f, -42.6f, -6.f, -26.f, -8.f, 60.f, 60.f, 40.f, 45.f, -0.66f, 2.23f, 10.1f, 0.0f, -36.0f, -3.5f, -24.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.f)
