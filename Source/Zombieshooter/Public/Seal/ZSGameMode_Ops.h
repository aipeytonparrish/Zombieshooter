#pragma once

#include "CoreMinimal.h"
#include "Seal/ZSGameMode_Seal.h"
#include "ZSGameMode_Ops.generated.h"

class AZSStreetLife;
class AZSCityMan;
class AZSPlayerCharacter;

/** What the city and the rooftop share: no helicopter (the orders, a cut to black, and he is there), one life, and an end screen. */
UCLASS(Abstract)
class ZOMBIESHOOTER_API AZSGameMode_Ops : public AZSGameMode_Seal
{
	GENERATED_BODY()

protected:
	virtual bool TickIntro(float DeltaSeconds) override;
	virtual void BeginInsertion() override;
	virtual void SkipInsertion() override {}
	virtual void TickMission(float DeltaSeconds) override;
	virtual void TickGarrison(float DeltaSeconds) override {}
	virtual void SpawnCivilians() override {}
	virtual void SpawnGarrison() override {}
	virtual bool BotHolds() const override { return false; }
	virtual bool HandlePlayerDeath(AZSPlayerCharacter* Player) override;
	virtual FText DeathReason() const { return FText::GetEmpty(); }
	/** Everybody the place needs, brought in behind the orders. */
	virtual void Populate() {}
	/** The mission's own beat, while it is on and he is alive. */
	virtual void TickOps(float DeltaSeconds, AZSPlayerCharacter* Me) {}
	/** Seen from his eyes, nothing but men in between. */
	bool Clear(const FVector& From, const FVector& To, const AActor* A = nullptr, const AActor* B = nullptr) const;
	void Blast(const FVector& At, float Reach);
	bool bPopulated = false;
};

/**
 * Operation PAPER KITE ("?game=City"): a crowded city on a cold, grey day. Somewhere in it a man with a telephone is walking toward the place
 * where he will set off a bomb: another street every time. Find him and stop him; take the telephone; it leads to the house of the man who
 * planned it. A civilian's death ends it.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_City : public AZSGameMode_Ops
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void CivilianHurt(AZSRaidCivilian* Civilian, AController* By, bool bKilled) override;
	virtual bool DevExtra(const FString& What, float A) override;

protected:
	virtual int32 GetPlace() const override { return 1; }
	virtual void Populate() override;
	virtual void StartMission() override;
	virtual void TickOps(float DeltaSeconds, AZSPlayerCharacter* Me) override;
	virtual FText DeathReason() const override;
	virtual void WorkOutPay(bool bWon) override;
	virtual FString MakeVerdict() const override;
	virtual FVector BotExfilGoal() const override;
	virtual FVector BotGoal() const override;
	virtual bool BotMark(FVector& Out) const override;

private:
	enum class EStep : uint8 { Find, Phone, Planner, Out };
	void SetStep(EStep New);
	void TickFind(float DeltaSeconds, AZSPlayerCharacter* Me);
	void Ping();
	void HeDown();
	void Detonate();
	UPROPERTY(Transient) TObjectPtr<AZSStreetLife> Life;
	UPROPERTY(Transient) TObjectPtr<AZSCityMan> Him;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSCityMan>> Men;
	TWeakObjectPtr<AZSCityMan> InSights;
	TSet<TWeakObjectPtr<AZSCityMan>> Judged;
	EStep Step = EStep::Find;
	float SightTime = 0.f, Stared = 0.f;
	double PingedCall = -1.0, KnownUntil = -1.0, StepAt = 0.0, NextMan = 0.0, NextHunters = -1.0;
	int32 Pings = 0, Den = 0, MenOut = 0, Hunters = 0, OutPoint = 0;
	FVector HimStart = FVector::ZeroVector, Body = FVector::ZeroVector;
	bool bWarned = false;
};

/**
 * Operation LONG DUSK ("?game=Roof"): the edge of a roof in another city as the light goes. Below, three men are taking a bomb apart in the
 * road, and two rifles somewhere among three hundred houses mean to stop them. He stays where he is, finds them and stops them first.
 * Rounds fall, the wind moves them, and whoever shoots and misses too often is found himself.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Roof : public AZSGameMode_Ops
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual TArray<FZSInventoryWeapon> GetLoadoutWeapons() const override;
	virtual void NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer) override;
	virtual bool DevExtra(const FString& What, float A) override;

protected:
	virtual int32 GetPlace() const override { return 2; }
	virtual void Populate() override;
	virtual void SpawnSquad() override;
	virtual void StartMission() override;
	virtual void TickOps(float DeltaSeconds, AZSPlayerCharacter* Me) override;
	virtual FText DeathReason() const override;
	virtual void WorkOutPay(bool bWon) override;
	virtual FString MakeVerdict() const override;
	virtual FVector BotGoal() const override;
	virtual bool BotMark(FVector& Out) const override;

private:
	struct FNest { FVector At = FVector::ZeroVector; float Yaw = 0.f; };
	struct FRifle
	{
		TWeakObjectPtr<AZSRaidSoldier> Man;
		FVector At = FVector::ZeroVector;
		double Since = -1.0, NextShot = 0.0, GlintUntil = -1.0;
		int32 Shots = 0;
		bool bDown = false, bOut = false;
	};
	void FindNests();
	void BringIn(int32 Which);
	void EnemyShot(FRifle& R, AZSPlayerCharacter* Me);
	FString Whereabouts(const FVector& At, int32 HowWell) const;
	void TickAir(float DeltaSeconds, AZSPlayerCharacter* Me);
	UPROPERTY(Transient) TObjectPtr<AZSStreetLife> Life;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Team;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Glint;
	TArray<FNest> Nests;
	FRifle Rifles[2];
	double SecondAt = 0.0, WonAt = -1.0, NextRange = 0.0, FoundAt = -1.0;
	TSet<int32> LostMen;
	int32 RoundsBefore = 0, KillsThen = 0, Misses = 0, TeamLost = 0;
	FVector WindMean = FVector::ZeroVector;
	FVector Edge = FVector::ZeroVector;
};
