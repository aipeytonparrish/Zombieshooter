#pragma once

#include "CoreMinimal.h"
#include "Core/ZSGameMode_Sandbox.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSGameMode_Survival.generated.h"

class UZSRoundManagerComponent;
class UZSRunTaskComponent;
enum class EZSPowerUp : uint8;
class AZSWeaponBase;
class AZSZombieBase;
struct FZSRunStats;

/**
 * Survival match: rounds (UZSRoundManagerComponent), the run economy (XP / cash per kill, headshot, multi-kill and
 * round) and the win / lose rules through UZSProfileSubsystem, ending in the results screen.
 * Use it as a level's GameMode Override, or add "?game=Survival" to the map URL.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Survival : public AZSGameMode_Sandbox
{
	GENERATED_BODY()

public:
	AZSGameMode_Survival();

	UZSRoundManagerComponent* GetRoundManager() const { return RoundManager; }
	UZSRunTaskComponent* GetTasks() const { return Tasks; }

	// ---- Economy tuning ----
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 KillXP = 10;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 KillCash = 30;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 RunnerBonus = 10;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 HeadshotBonus = 10;
	/** Per extra kill within MultiKillWindow of the previous one. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 MultiKillXP = 10;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") float MultiKillWindow = 1.6f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 RoundXPBase = 100;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 RoundXPPerRound = 25;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 RoundCashPerRound = 50;

	/** Seconds the results screen waits before continuing on its own. */
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Survival") float ResultsAutoContinue = 60.f;

	/** Weapons to give the player: the deployed loadout with attachments (deploys the run the first time it's asked). */
	TArray<FZSInventoryWeapon> GetDeployedWeapons();

	// ---- Called by the round manager ----
	void RewardKill(AZSZombieBase* Zombie, bool bHeadshot);
	/** A player bullet or knife damaged a zombie: HitCash, up to MaxPaidHits per zombie. */
	void RewardHit(AZSZombieBase* Zombie);
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 HitCash = 5;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 MaxPaidHits = 8;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Economy") int32 MeleeKillBonus = 35;
	virtual void OnRoundStarted(int32 Round);
	void OnRoundCleared(int32 Round);
	/** The round-20 boss died: slow motion, victory banner, then the run is won. */
	void OnBossKilled();

	/** Power-up picked up: start its timer (or fire it, for Scorched Earth). */
	void ActivatePowerUp(EZSPowerUp PowerUp);

	/** The arcade announcer: voices SW_Announcer_<Line> (cutting off the previous line) and shows Text big on the HUD.
	 *  A lower tier never interrupts a higher one that is still being called out. */
	void Announce(const TCHAR* Line, const FText& Text, int32 Tier, const FText& SubText = FText::GetEmpty());

	/** Adds run XP / cash (at risk) with a popup. */
	void AddReward(int32 XP, int32 Cash, const FText& Label, bool bBig = false);

	// ---- Run end ----
	virtual bool HandlePlayerDeath(class AZSPlayerCharacter* Player) override;
	/** Pause menu: give up (counts as a fail). */
	virtual void AbandonRun();
	virtual bool IsExpeditionMode() const { return false; }
	void EndRun(EZSRunOutcome Outcome);
	/** Continue from the results screen: back to the bunker (or restarts the map if there is no bunker map). */
	void RestartRun();
	bool IsRunOver() const { return bRunEnded; }

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "ZS|Survival")
	TObjectPtr<UZSRoundManagerComponent> RoundManager;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Survival")
	TObjectPtr<UZSRunTaskComponent> Tasks;

	/** Lets a mode add to what the run hands the profile at the end (the expedition's haul). */
	virtual void FillRunStats(FZSRunStats& Stats) const {}

private:
	void EnsureDeployed();

	bool bDeployed = false;
	bool bRunEnded = false;
	float ResultsTimer = -1.f;
	float LastKillTime = -10.f;
	int32 KillStreak = 0;
	float StreakSince = -1.f;          // player's LastDamageTime when the clean streak began
	float LastHeadshotLine = -100.f;
	/** Set while a power-up / the boss's death wipes the map: no call-out per corpse, one line after. */
	bool bComboCountedThisWipe = false;
	bool bSuppressCallouts = false;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> AnnouncerVoice;
	/** The announcer's lines, loaded at the start of the match (no disk hitch mid-fight). */
	UPROPERTY(Transient) TMap<FName, TObjectPtr<class USoundBase>> AnnouncerLines;
	TArray<FZSInventoryWeapon> Deployed;
};
