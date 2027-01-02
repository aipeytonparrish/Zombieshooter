#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSCityTaxi.generated.h"

class AZSRaidSoldier;
class AZSStreetLife;
class UStaticMeshComponent;

/**
 * The yellow taxi that brings the team to PAPER KITE: a car of the street's traffic (AZSStreetLife::Hire drives it), with glass one sees through,
 * seats, wheels that turn and two doors on the kerb's side. Built by Tools/City/taxi_open.py from the same model as the taxis that drive past.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSCityTaxi : public AActor
{
	GENERATED_BODY()

public:
	AZSCityTaxi();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	bool HasBody() const { return bHasBody; }

	/** The driver, the seat beside him, and the bench from the kerb's side inward. */
	enum ESeat { Driver, Front, BackRight, BackMiddle, BackLeft, SeatNum };
	void Seat(AZSRaidSoldier* Who, int32 Where);
	/** Where he sits, for somebody who is no soldier: his feet, in the car's own space (cm). */
	static FVector SeatAt(int32 Where);
	FVector GetSeatEye(int32 Where) const;
	/** Out of the door on the kerb's side: T seconds since his turn came. True once he stands on the pavement. */
	bool GetOut(AZSRaidSoldier* Who, int32 Where, float T);
	void OpenDoors(bool bOpen) { bDoorsOpen = bOpen; }
	bool AreDoorsOpen() const { return Door[0] > 0.95f; }
	/** What its speedometer says (cm a second): the wheels, the engine and the sway go by it. */
	void SetSpeed(float V) { Speed = V; }
	/** They are out of it: its engine is heard from where it is, and its wheels go by the road under them. */
	void LetGo();

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Hull;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Doors;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Engine;
	float Door[2] = { 0.f, 0.f };
	float Speed = 0.f, WasSpeed = 0.f, Roll = 0.f, Dive = 0.f, Bank = 0.f, WasYaw = 0.f;
	FVector WasAt = FVector::ZeroVector;
	bool bLetGo = false;
	bool bDoorsOpen = false;
	bool bHasBody = false;
};
