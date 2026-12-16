// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ZSPackSubsystem.generated.h"

class AZSZombieBase;
class APawn;
class USoundBase;
class USoundAttenuation;
class UAudioComponent;

/**
 * The pack: how the zombies that are after you share the ground around you.
 *
 * Without it every chaser paths to the same point (your feet) and arrives in a conga line you can hose down from one
 * spot. With it the nearest few come straight, the rest take an approach slot (left/right, wide left/right) so a group
 * closes in a crescent; a couple of walkers hang back and circle at the edge of your reach until you reload, turn your
 * back on them, shoot them, or just take too long, then commit. Runners weave as they close. Slots are only handed out
 * across open ground the NavMesh joins to you: with a wall between, a chaser takes the plain path to you.
 *
 * It also knows which runners are on their way in from outside your view (the HUD's runner warning), how crowded the
 * air right behind you is (the camera's dread), and it plays what that sounds like: a drone under a pack, a breath at
 * your ear, a sting for a runner.
 *
 * All of it is a 5 Hz scan of the awake zombies within ~60 m: a few hundred distance checks, nothing per frame.
 */
UCLASS()
class ZOMBIESHOOTER_API UZSPackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UZSPackSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickableInEditor() const override { return false; }

	/** Where this chaser should path to right now: your feet for the point men, a slot beside you for the rest, a
	 *  circling spot for a stalker. False = no opinion (far away, special, a wall between, packs off): path to the player. */
	bool GetChaseGoal(const AZSZombieBase* Zombie, const APawn* Target, FVector& OutGoal, float& OutAcceptance);

	/** True while this zombie is hanging back (the caller exempts it from the straggler rescue and turns it to face
	 *  you when it stands). */
	bool IsStalking(const AZSZombieBase* Zombie) const;

	/** A runner on its way in: what the HUD warns about. Out-of-view ones first, nearest first. */
	struct FIncoming
	{
		TWeakObjectPtr<AZSZombieBase> Zombie;
		float Distance = 0.f;      // cm
		bool bInView = false;      // inside the camera's forward cone
	};
	const TArray<FIncoming>& GetIncoming() const { return Incoming; }

	/** 0..1: how much is on top of you that you cannot see (behind and beside, within a few metres, on your floor). */
	float GetDread() const { return Dread; }

	/** The gather and the rush: now and then, with half a dozen walkers on you, the ones still out past 8 m stop
	 *  coming and hold in a ring at the edge of your reach - a few seconds to breathe, and to dread. Then one screams
	 *  and they all come at once, faster. Reload during the gather and they come early (never inside its first four
	 *  seconds: the quiet has to be heard); thin the ring to under three
	 *  and there is no rush at all. (zs.Pack.Rush 0: off.) */
	bool IsGathering() const { return Phase == EPhase::Gather; }
	bool IsRushing() const { return Phase == EPhase::Rush; }
	/** 1 as a rush breaks, fading to 0 over two seconds (dread jumps with it). */
	float GetRushAlpha() const;

	/** This one stops hanging back now (it was shot, it was shoved). */
	void Commit(const AZSZombieBase* Zombie);

	/** Something made you an easier mark (a reload started): the ones hanging back commit now. */
	void NotifyOpening();

private:
	void Scan(UWorld& World);

	/** One chaser's share of the ground: an approach slot around you (0 = straight at you, +/- to your sides). */
	struct FSlot
	{
		int32 Index = 0;           // into the slot table
		float Angle = 0.f;         // degrees, already scaled by zs.Pack.Spread
		float StalkUntil = -1.f;   // world time it stops stalking and commits (<0: not a stalker)
		float StalkSign = 1.f;     // which way round you it circles
		float Assigned = 0.f;
		float LookAway = 0.f;      // seconds you have had your back to this stalker
		bool bStraightIn = false;  // inside the straight-in ring (kept until it is well outside again)
		bool bStalkRolled = false; // the dice for hanging back were thrown (once, as it came inside 16 m)
		bool bHolding = false;     // held in the ring by a gather (set where its goal is made)
		float CommittedAt = -100.f; // when it was last told to stop hanging back (shot, shoved): it sits a gather out
	};
	TMap<TWeakObjectPtr<const AZSZombieBase>, FSlot> Slots;
	TArray<FIncoming> Incoming;
	float Dread = 0.f;
	int32 ChasersNear = 0;
	float ScanTimer = 0.f;
	float LastOpening = -100.f;
	int32 Stalkers = 0;
	enum class EPhase : uint8 { Hunt, Gather, Rush };
	EPhase Phase = EPhase::Hunt;
	float PhaseUntil = 0.f;
	float GatherStart = 0.f;
	float NextGatherAt = 80.f;   // never in a run's first minute
	float RushStart = -100.f;
	bool bRunOver = false;   // the player is dead or the run has ended: no dread, no sounds
	// zs.Pack.Debug / -ZSPackDebug: what became of the slot goals asked for since the last log line.
	int32 DebugOpen = 0, DebugClipped = 0, DebugRefused = 0;
	float LastDebugLog = -100.f;
	bool bDebugFlag = false;

	// ---- What dread sounds like.
	void LoadSounds();
	void TickSound(UWorld& World, float DeltaTime);
	bool bSoundsTried = false;
	UPROPERTY(Transient) TObjectPtr<USoundBase> DroneSound;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> BreathSounds;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> RunnerSounds;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> BreathAttenuation;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> DroneComp;
	float DroneLevel = 0.f;
	float LastBreath = -100.f;
	float LastRunnerSting = -100.f;
	TSet<TWeakObjectPtr<AZSZombieBase>> WarnedRunners;
};
