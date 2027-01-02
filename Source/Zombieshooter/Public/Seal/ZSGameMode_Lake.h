#pragma once

#include "CoreMinimal.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Seal/ZSGameMode_Ops.h"
#include "ZSGameMode_Lake.generated.h"

class AZSLakeLamps;

/**
 * Operation STILL WATER ("?game=Lake"): out of a black lake in the small hours, into a garrison of fifty men in a northern forest, for the one
 * who commands it. He sleeps in another building every night. The dark is the team's: lamps can be shot out, the power can be cut, a man taken
 * from behind makes no sound, and men who have been marked are all shot at once. Whoever sees them needs a few seconds to call it in; if he
 * gets them, everybody comes.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Lake : public AZSGameMode_Ops
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual TArray<FZSInventoryWeapon> GetLoadoutWeapons() const override;
	virtual void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer) override;
	virtual void ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where) override;
	virtual float SightShare(const AZSRaidSoldier* Eyes, const AActor* Of) const override;
	virtual float DeathHeardAt() const override { return bAlarm ? 1600.f : 420.f; }
	virtual float QuietShotHeardAt() const override;
	virtual bool TakeMark() override;
	virtual bool DevExtra(const FString& What, float A) override;

protected:
	virtual int32 GetPlace() const override { return 3; }
	virtual const TCHAR* EnemyTongue() const override { return TEXT("russian"); }
	virtual int32 PickFighterBody(const struct FZSSealPost& Post, bool bPatrol) override;
	virtual void Populate() override;
	virtual void SpawnSquad() override;
	virtual FString MateWears(int32 i) const override;
	virtual void StartMission() override;
	virtual void TickOps(float DeltaSeconds, AZSPlayerCharacter* Me) override;
	virtual FText DeathReason() const override;
	virtual void WorkOutPay(bool bWon) override;
	virtual FString MakeVerdict() const override;
	virtual FVector BotGoal() const override;
	virtual bool BotSneaks() const override { return !bAlarm; }
	virtual bool BotWaits() const override { return !bAlarm && BotPrey.IsValid() && !bBotGo; }
	virtual bool BotMark(FVector& Out) const override;
	virtual bool BotLeaves(const AZSRaidSoldier* S, float D) const override;
	virtual FVector BotExfilGoal() const override;

private:
	enum class EStep : uint8 { Find, Confirm, Out };
	void SetStep(EStep New);
	/** Five buildings he may be in: looked into one after another, or all at once by whoever sees him through a window. */
	void TickSearch(float DeltaSeconds, AZSPlayerCharacter* Me);
	void PointOn(const FVector& From);
	/** Who has seen them and has not yet said so; who has found a dead man. */
	void TickStealth(float DeltaSeconds, AZSPlayerCharacter* Me);
	void TickAlarm(AZSPlayerCharacter* Me);
	void TickMarks(float DeltaSeconds, AZSPlayerCharacter* Me);
	void TakeThem();
	/** Tests: the test player uses the marks as a careful person would (the nearest few he can see, one each, then the shot). */
	void TickBotPlan(AZSPlayerCharacter* Me);
	TWeakObjectPtr<AZSRaidSoldier> BotPrey;
	TMap<TWeakObjectPtr<AZSRaidSoldier>, double> BotPassed;
	double BotPreyAt = 0.0, BotPreySeen = 0.0, BotPlanNext = 0.0;
	bool bBotGo = false;
	FVector OutAt() const;
	UPROPERTY(Transient) TObjectPtr<AZSLakeLamps> Lamps;
	EStep Step = EStep::Find;
	double StepAt = 0.0;
	int32 Chief = 0, Looked = 0, Goal = -1, OutPoint = 1;
	bool bSeenHim = false, bQuietKill = false;
	float InHouse = 0.f, PowerHeld = 0.f;
	FVector HisBody = FVector::ZeroVector;

	float Light = 0.f, Noise = 0.f, StepNoiseIn = 0.f;
	TMap<TWeakObjectPtr<AZSRaidSoldier>, float> Knows;
	TMap<TWeakObjectPtr<AZSRaidSoldier>, double> Doubt;
	double ShotHeardAt = -1.0, NextSnap = 0.0, NextBodyCheck = 0.0, NextWaveAt = -1.0, LastSpotWord = -100.0, LastLookWord = -100.0, LastLightWord = -100.0;
	float InLight = 0.f;
	bool bPowerWord = false;
	bool bWasKnown = false, bAlarmTold = false;
	struct FFallen { FVector At; bool bFound = false; };
	TArray<FFallen> Fallen;
	int32 Waves = 0, Found = 0, Stopped = 0, Takedowns = 0, Together = 0, RoundsBefore = 0;

	struct FMark { TWeakObjectPtr<AZSRaidSoldier> Man; TWeakObjectPtr<AZSRaidSoldier> By; bool bReady = false; };
	TArray<FMark> Marks;
	TArray<TPair<double, FMark>> Going;
	double NextAssign = 0.0, MarkDown = -1.0, LastNoShotWord = -100.0;
	double NextMutter = 0.0, DarkWordAt = -1.0;
	TSet<TWeakObjectPtr<AZSRaidSoldier>> Looking;
	bool bAsleep = false;
	// ---- The way in (ZSLakeSwim.cpp) ----
	void MoveDivers(float T, float DeltaSeconds);
	void SwimCamera(float T);
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Divers;
	UPROPERTY(Transient) TObjectPtr<class UZSSealDust> Spray;
	UPROPERTY(Transient) TObjectPtr<class USpotLightComponent> FilmLight;
	UPROPERTY(Transient) TObjectPtr<class USpotLightComponent> RimLight;
	FVector FallFrom[4];
	bool bWet[4] = {}, bWading[4] = {}, bSwimming = false;
protected:
	virtual bool TickIntro(float DeltaSeconds) override;
	virtual void BeginInsertion() override;
	virtual void SkipInsertion() override;
};
