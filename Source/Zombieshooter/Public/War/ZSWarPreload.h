#pragma once

#include "CoreMinimal.h"

struct FStreamableHandle;

/**
 * 1947 (QA round 5, 20 Dec): what a mission would otherwise load in the middle of a fight, started in the background
 * when the mission's level opens. Each of these was a synchronous load (and, in the editor, a wait for the mesh to be
 * built) on the frame it was first wanted:
 *   - the loot on the ground (the Commander's rifle case: a 475-545 ms freeze the moment the first Tiger burnt, 100-135 s
 *     into Alsace and Berlin; the other pieces 40-70 ms each),
 *   - the mission's blood (decals, pools, sprays: 480-560 ms at the first blood, 3-6 s in),
 *   - the soldiers' bodies (the garrison and the allies: ~1.5 s at the start of the mission) and the Dread Commander's.
 * zs.War.Preload 0 = the old behaviour (each loaded when it is first wanted).
 */
namespace ZSWarPreload
{
	/** Starts the background load; keep the handle for the mission (it holds what was loaded). bLeader: the Dread Commander's body too. */
	ZOMBIESHOOTER_API TSharedPtr<FStreamableHandle> Start(bool bLeader);
}
