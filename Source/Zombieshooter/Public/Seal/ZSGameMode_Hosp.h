#pragma once

#include "CoreMinimal.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Seal/ZSGameMode_Ops.h"
#include "Seal/ZSHospDevice.h"
#include "ZSGameMode_Hosp.generated.h"

/**
 * Operation AMBER WARD ("?game=Hosp"): a desert city under the smoke of burning wells, in the year its war ended. Up a long avenue and into a
 * hospital full of people, where the men who are leaving it have left a case with a clock in it: another room every time, another order of wires.
 * Make it safe, then out at the back, to the helicopter. The sick and those who look after them are in there all the while.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGameMode_Hosp : public AZSGameMode_Ops
{
	GENERATED_BODY()

public:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual bool DevExtra(const FString& What, float A) override;

protected:
	virtual int32 GetPlace() const override { return 4; }
	virtual const TCHAR* EnemyTongue() const override { return TEXT("arabic"); }
	virtual int32 PickFighterBody(const struct FZSSealPost& Post, bool bPatrol) override;
	virtual bool HandlePlayerDeath(AZSPlayerCharacter* Player) override;
	virtual FText WonWords() const override;
	virtual void Populate() override;
	virtual void StartMission() override;
	virtual void TickOps(float DeltaSeconds, AZSPlayerCharacter* Me) override;
	virtual FText DeathReason() const override;
	virtual void WorkOutPay(bool bWon) override;
	virtual FString MakeVerdict() const override;
	virtual FVector BotGoal() const override;
	virtual bool BotHolds() const override;
	virtual FVector BotExfilGoal() const override;

private:
	enum class EStep : uint8 { Avenue, Search, Case, Out };
	void SetStep(EStep New);
	void PointOn(const FVector& From);
	void MarkPages();
	void TickSearch(float DeltaSeconds, AZSPlayerCharacter* Me);
	void TickPages(AZSPlayerCharacter* Me);
	/** Kneeling at it: his hands on the wires, his team at the door. */
	void TickCase(float DeltaSeconds, AZSPlayerCharacter* Me);
	void Kneel(AZSPlayerCharacter* Me, bool bDown);
	void CutWire(int32 Wire);
	void Detonate();
	void TickOut(float DeltaSeconds, AZSPlayerCharacter* Me);
	void TellScreen();
	FVector CaseAt() const;
	FZSWirePuzzle Puzzle;
	UPROPERTY(Transient) TObjectPtr<class AZSStreetLife> Life;
	UPROPERTY(Transient) TObjectPtr<AZSHospDevice> Device;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> Close;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Paper;
	EStep Step = EStep::Avenue;
	double StepAt = 0.0, ClockEnd = -1.0, FlashAt = -1.0, LastCut = -1.0, KneltAt = -1.0, NextHunt = -1.0, LeftAt = -10.0;
	int32 Room = 0, Looked = 0, Goal = -1, Mistakes = 0, NextWire = 0, Chosen = 0, HuntersSent = 0;
	uint32 Found = 0;
	float InRoom = 0.f, Slide = 0.f, Gone = 0.f;
	bool bKneeling = false, bSafe = false, bOfficerWord = false, bKeyFresh = false, bHeloWord = false;
	double SafeWith = 0.0, NextThump = -1.0;
	bool bAsleep = false;
	// ---- The way in (ZSHospRide.cpp) ----
	void ParkCars();
	void RideCamera(float T);
	TArray<AZSRaidSoldier*> Riders() const;
	UPROPERTY(Transient) TArray<TObjectPtr<class AStaticMeshActor>> Cars;
	UPROPERTY(Transient) TObjectPtr<class UZSSealDust> RoadDust;
	TArray<FVector> CarStops;
	int32 OutBeat = 0;
	bool bDriving = false;
protected:
	virtual bool TickIntro(float DeltaSeconds) override;
	virtual void BeginInsertion() override;
	virtual void SkipInsertion() override;
};
