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
	/** A sound that goes on in the background of a place (recorded, /Game/ZS_Voice/FX), eased to this loudness; from a point (cm) if one is given. */
	void Backdrop(const TCHAR* Name, float Loud, const FVector* At = nullptr, float Near = 500.f, float Far = 6000.f);
	/** Once, from a point, or in his ears. */
	void Cue(const TCHAR* Name, float Loud, const FVector* At = nullptr, float Pitch = 1.f);
	UPROPERTY(Transient) TMap<FName, TObjectPtr<class UAudioComponent>> Backdrops;
	TMap<FName, float> BackdropLoud;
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
	virtual bool IsQuarry(const AActor* Who) const override;
	virtual bool DevExtra(const FString& What, float A) override;

protected:
	virtual int32 GetPlace() const override { return 1; }
	virtual const TCHAR* EnemyTongue() const override { return TEXT("arabic"); }
	virtual bool TickIntro(float DeltaSeconds) override;
	virtual void BeginInsertion() override;
	virtual void SkipInsertion() override;
	virtual void Populate() override;
	virtual void StartMission() override;
	virtual void TickOps(float DeltaSeconds, AZSPlayerCharacter* Me) override;
	virtual FText DeathReason() const override;
	virtual void WorkOutPay(bool bWon) override;
	virtual FString MakeVerdict() const override;
	virtual FVector BotExfilGoal() const override;
	virtual bool BotHolds() const override { return Step == EStep::Convoy; }
	virtual FVector BotGoal() const override;
	virtual bool BotMark(FVector& Out) const override;

private:
	// ---- The ride in (ZSCityRide.cpp) ----
	void TaxiCamera(float DeltaSeconds);
	void LeaveTaxi(AZSPlayerCharacter* Me, const FVector& Feet, float Yaw);
	UPROPERTY(Transient) TObjectPtr<class AZSCityTaxi> Taxi;
	UPROPERTY(Transient) TObjectPtr<class AZSRaidCivilian> Cabbie;
	FVector TaxiStop = FVector::ZeroVector;
	float TaxiYaw = 0.f, SeatTime = 0.f;
	int32 RideBeat = 0;
	double BeatAt = 0.0;
	enum class EStep : uint8 { Find, Phone, Planner, Out, Convoy, Car };
	void SetStep(EStep New);
	void TickFind(float DeltaSeconds, AZSPlayerCharacter* Me);
	void Ping();
	void HeDown();
	void Detonate();
	/** Three pickups full of fighters across the corner where the car waits: nobody leaves until they are beaten. */
	void SendConvoy();
	void TickConvoy(float DeltaSeconds, AZSPlayerCharacter* Me);
	FVector Corner() const;
	UPROPERTY(Transient) TArray<TObjectPtr<class AZSSealTruck>> Convoy;
	TArray<TWeakObjectPtr<AZSRaidSoldier>> ConvoyMen;
	/** Along the street he comes up, and along the other one; the middle of the crossing (cm). */
	FVector2D HisWay = FVector2D::ZeroVector, TheirWay = FVector2D::ZeroVector, Crossing = FVector2D::ZeroVector;
	int32 ConvoySent = 0, ConvoyTotal = 0, ConvoyLeft = -1;
	bool bCountShown = false;
	double NextTruck = -1.0, NextHuntTold = -1.0, FewSince = -1.0, CarAt = -1.0;
	bool bEmptyWord = false, bYardWord = false;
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
	/** (They are across the city, at the bomb: nobody gets to a man who lies there.) */
	virtual bool CanHelpMen() const override { return false; }
	virtual bool DevExtra(const FString& What, float A) override;

protected:
	virtual int32 GetPlace() const override { return 2; }
	virtual const TCHAR* EnemyTongue() const override { return TEXT("arabic"); }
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
	/** The sun in the glass itself, seen from three hundred metres off. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Star;
	TArray<FNest> Nests;
	FRifle Rifles[2];
	double SecondAt = 0.0, WonAt = -1.0, NextRange = 0.0, FoundAt = -1.0;
	TSet<int32> LostMen;
	int32 RoundsBefore = 0, KillsThen = 0, Misses = 0, TeamLost = 0;
	bool bShotOwn = false;      // (one of the men at the bomb died by his own round)
	FVector WindMean = FVector::ZeroVector;
	FVector Edge = FVector::ZeroVector;
};
