#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ZSWarPreload.generated.h"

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

/**
 * Round 7: the mission's files read while the player sits in the menu. A mission took about 12 s from DEPLOY to the first
 * step, most of it reading the town's models from disk. Each mission leaves a list of what it had loaded
 * (Saved/WarFiles_<kind>.txt: names only); the menu reads those in the background, a few at a time so it never stutters,
 * and holds them over the change of level. No list yet (the first mission ever): as before. zs.War.MenuPreload 0 = off.
 */
UCLASS()
class UZSWarFilesSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	/** The menu is up: start reading what a mission of this kind (0 a contract, 1 the defence, 2 the last mission) wants. */
	void ReadInMenu(int32 Kind);
	/** The level is changing: no new batches. */
	void StopReading();
	/** The mission stands: its list written for next time, and whatever of it is not read yet read in the background. All of
	    it is held till the menu wants another kind's. */
	void MissionStands(int32 Kind);
	/** The mission is over: what the fight itself wanted (a shout, an icon, a death) goes on the list too. */
	void MissionOver(int32 Kind);

private:
	bool Tick(float Dt);
	static FString ListPath(int32 Kind);
	/** The kind's list gathered into Waiting, from the start. False when there is none yet. */
	bool TakeList(int32 Kind);
	void StartReading(float InSettle);
	int32 WriteList(int32 Kind) const;
	bool bInMission = false;
	TArray<FSoftObjectPath> Waiting;
	TArray<TSharedPtr<FStreamableHandle>> Held;
	/** The last reading's, let go when this one is done. */
	TArray<TSharedPtr<FStreamableHandle>> Before;
	/** The effects among them, their compiles (the editor's game only) started and followed one a frame once all is read. */
	TArray<TWeakObjectPtr<class UNiagaraSystem>> Effects;
	bool bEffectsGathered = false;
	double ReadDone = 0.0;
	FTSTicker::FDelegateHandle Ticker;
	int32 NextFile = 0;
	int32 ReadKind = -1;
	double Began = 0.0;
	float LongestFrame = 0.f;
	float NextEffect = 0.f;
	int32 LastBatch = 0;
	float Settle = 0.f;
};
