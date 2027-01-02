#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSSealTruck.generated.h"

class UStaticMeshComponent;
class UAudioComponent;
class AZSRaidSoldier;

/**
 * The fighters' armed pickup: it comes up the valley (Content/ZS/Seal/truck.json, made by Tools/Seal/truck_route.py) over the
 * ground as it lies, wheels turning and steering, and pulls up. Two men sit along the back of the bed and jump down, two get
 * out of the cab, one stays on the heavy gun until he is shot. Rounds and blasts stop it; enough of them burn it.
 * The parts are Tools/Seal/truck_parts.py's. Its own space: nose +X, right +Y, origin on the ground.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSSealTruck : public AActor
{
	GENERATED_BODY()
public:
	AZSSealTruck();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* By, AActor* Causer) override;

	enum ESeat { Gunner, TailLeft, TailRight, CabLeft, CabRight, SeatNum };
	bool HasBody() const { return bHasBody; }
	/** Off along that way of truck.json; false when there is none. */
	bool Drive(const TCHAR* Route, float CruiseSpeed);
	/** Off along these points (a street), from a standing start or already rolling; bPaved: no dust behind it. */
	bool DriveAlong(const TArray<FVector2D>& Way, float CruiseSpeed, bool bPaved);
	/** Aboard: his own body, in his place. */
	void Seat(AZSRaidSoldier* Who, int32 Where);
	/** What each man does once he is down (the game mode's orders). */
	TFunction<void(AZSRaidSoldier*, int32)> OnDown;
	/** Whom the gun looks for. */
	void SetEnemy(APawn* Who) { Enemy = Who; }
	bool IsStopped() const { return !bRunning; }
	/** The man on the gun leaves it and climbs down like the others (nobody is where it can reach). */
	bool GunnerDown();
	/** He does that by himself after this long with nobody in his sights and the truck standing (0: he stays on it). */
	float GunnerWaits = 0.f;
	bool IsWrecked() const { return bWrecked; }
	float GetDistanceLeft() const { return FMath::Max(PathLength - Distance, 0.f); }
	/** On to so many metres short of the end (tests). */
	void JumpTo(float MetresLeft) { Distance = FMath::Clamp(PathLength - MetresLeft * 100.f, 0.f, PathLength); Place(0.f, true); }

private:
	void Place(float Dt, bool bSnap);
	void TurnWheels(float Dt);
	void Dust(float Dt);
	void TickGun(float Dt);
	void TickMen(float Dt);
	/** One man off the truck, T seconds after his turn came; true once he stands on his own. */
	bool ClimbDown(AZSRaidSoldier* Who, int32 Where, float T);
	void Wreck(AController* By);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Gun;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Sound;
	UPROPERTY(Transient) TObjectPtr<class UZSSealDust> DustCloud;
	UPROPERTY(Transient) TArray<TObjectPtr<AZSRaidSoldier>> Men;
	TWeakObjectPtr<APawn> Enemy;
	FInterpCurveVector Path;
	float PathLength = 0.f, Distance = 0.f, Speed = 0.f, Cruise = 1300.f;
	bool bOnStreet = false;
	bool bRunning = false, bHasBody = false, bWrecked = false;
	FRotator Lean = FRotator::ZeroRotator;
	float WheelAngle = 0.f, Steer = 0.f, LastYaw = 0.f, Bounce[4] = {};
	float DustTimer = 0.f, Smoke = 0.f;
	float Health = 0.f;
	float GunYaw = 0.f, GunPitch = 0.f, GunTimer = 1.5f, SeenFor = 0.f, Kick = 0.f;
	int32 Burst = 0;
	float StoppedFor = 0.f, LeaveFor = 0.f, IdleFor = 0.f;
	double RanOverAt = -10.0;
	bool bLeaving = false;
	float Turn[SeatNum] = {};
	bool bOff[SeatNum] = {};
};
