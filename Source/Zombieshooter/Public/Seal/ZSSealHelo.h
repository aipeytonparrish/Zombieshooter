#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSSealHelo.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class UAudioComponent;
class AZSRaidSoldier;

/**
 * "Longbow": the helicopter that brings the team in and takes it out. It flies one of the flights in
 * Content/ZS/Seal/flights.json (Tools/Seal/flight.py checks them against the ground): places and times, with the bank and
 * the nose worked out from how it is really moving. The rotors turn, the dust comes up as it nears the ground, and men sit
 * in it as themselves (the squad's own soldiers).
 * Its own space: nose +X, right +Y, origin on the ground under the rotor's shaft.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSSealHelo : public AActor
{
	GENERATED_BODY()
public:
	/** The gun in the left door fires as well (the hospital: they come from both sides of it). */
	bool bBothDoors = false;
	AZSSealHelo();
	virtual void Tick(float DeltaSeconds) override;

	/** The scan and its rotors are on this PC. */
	bool HasBody() const { return bHasBody; }
	/** Off on a flight, from its first key. Seconds into it to begin at. */
	bool Fly(const TCHAR* Flight, float From = 0.f);
	/** The second helicopter: the same flight in formation - beside the first, then breaking away to wait ("in"), or coming up
	 *  alongside for the way out ("home"). Gone by itself at the end. */
	bool FlyWing(const TCHAR* Flight);
	/** On to that moment of the flight (skipping the ride in). */
	void JumpTo(float Seconds) { FlightTime = Seconds; bSnap = true; }
	/** Standing where it was put, its engines off. */
	void Park() { Keys.Reset(); SetActorTickEnabled(false); }
	float GetFlightTime() const { return FlightTime; }
	float GetFlightLength() const { return Keys.Num() ? Keys.Last().T : 0.f; }
	bool IsDone() const { return Keys.Num() == 0 || FlightTime >= GetFlightLength(); }
	bool IsDown() const { return IsDone() && bEndsDown; }
	FVector GetVelocityNow() const { return Velocity; }
	void SetHideWhenDone(bool bHide) { bHideWhenDone = bHide; }
	/** The sound from inside the cabin (closer, duller) or out. */
	void SetInside(bool bNowInside);
	/** The daylight thrown back in the cabin, as a share of zs.Seal.CabinFill (shots from outside: 0 = a black hole with boots). */
	void SetFill(float Share, bool bFromOutside = false);

	enum ESeat { DoorFront, DoorBack, FarDoor, Bench, SeatNum };
	/** Sit him down in it: his own body, in the sitting pose, his gun across him. */
	void Seat(AZSRaidSoldier* Who, int32 Where);
	static void Unseat(AZSRaidSoldier* Who, const FVector& Feet, float Yaw);
	/** One seated man off the door's edge (filmed), T seconds after his turn came; true once he stands on the ground on his own. */
	bool ClimbOut(AZSRaidSoldier* Who, int32 Where, float T);
	/** The other way: running in and swinging himself up onto the door's edge (filmed); true once he sits there. */
	bool ClimbIn(AZSRaidSoldier* Who, int32 Where, float T);
	/** Where the eyes of a man in that seat are, in the helicopter's space, and the way he faces. */
	FVector GetSeatEye(int32 Where) const;
	float GetSeatYaw(int32 Where) const;
	/** Where the right door's step is (world). */
	FVector GetDoor() const;

	/** The door gunner works over whoever is out there (the pickup). */
	void SetGunner(bool bFire, class AZSGameMode_Raid* InRaid);
	int32 GetGunnerKills() const { return GunnerKills; }
	/** Whom the gunner may shoot at (empty: anyone of theirs). */
	TArray<TWeakObjectPtr<AZSRaidSoldier>> OnlyThese;

	virtual void BeginPlay() override;

private:
	struct FKey { float T = 0.f; FVector P = FVector::ZeroVector; float Yaw = 0.f; bool bYaw = false; };
	static const TMap<FString, TArray<FKey>>& Flights();
	FVector At(float T) const;
	FVector OnPath(float T) const;
	FVector WingOffset(float T) const;
	/** 0 = on its own; 1 = the wingman on the way in, 2 = on the way out. The camera's cuts, at which it changes places. */
	int32 Wing = 0;
	int32 WingCut = 0;
	void Place(float Dt);
	void Dust(float Dt);
	void TickGunner(float Dt);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> TailRotor;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Disc;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Fittings;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Guns;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Sound;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> CabinFill;
	UPROPERTY(Transient) TObjectPtr<class UZSSealDust> DustCloud;
	TArray<FKey> Keys;
	float FlightTime = 0.f;
	bool bEndsDown = false;
	bool bSnap = true;
	bool bHasBody = false;
	bool bHideWhenDone = false;
	bool bInside = false;
	FVector Velocity = FVector::ZeroVector;
	FQuat Attitude = FQuat::Identity;
	float Heading = 0.f;
	float Spin = 0.f;
	float DustTimer = 0.f;
	FVector ClimbOff = FVector::ZeroVector;
	bool bGunner = false;
	TWeakObjectPtr<class AZSGameMode_Raid> Raid;
	TWeakObjectPtr<AZSRaidSoldier> GunnerAt;
	float GunnerTimer = 0.f;
	int32 GunnerBurst = 0;
	float GunnerSide = 1.f;
	int32 GunnerKills = 0;
	/** Rounds that would have found a man, and that a wall stopped (the log's, for the tests). */
	int32 GunnerStopped = 0;
};
