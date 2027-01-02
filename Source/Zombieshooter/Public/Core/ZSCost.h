#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"

/** What this frame's time went on, for the log line of a slow frame ("Raid hitch"). A handful of names, game thread only; a few nanoseconds each. */
struct ZOMBIESHOOTER_API FZSCost
{
	explicit FZSCost(const TCHAR* InName) : Name(InName), From(FPlatformTime::Cycles64()) {}
	~FZSCost();
	/** The dearest of the frame just gone ("walk 120 ms x4, ..."), and begins the next. */
	static FString Take();
	/** Milliseconds a frame by name, over all the frames since this was last asked ("soldiers 4.10, bodies 2.02, ..."). */
	static FString TakeAverages();
private:
	const TCHAR* Name;
	uint64 From;
};
