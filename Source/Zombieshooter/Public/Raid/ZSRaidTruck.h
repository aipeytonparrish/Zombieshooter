#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSRaidTruck.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;

/**
 * "Mule": the vehicle that brings the team in and comes back for it, driven along a path over the dunes (it follows
 * the ground, pitches and rolls with it, brakes to a stop at the end).
 *  - The M1134 (the owner's model, imported in parts by Tools/Import/import_m1134_parts.py): eight wheels that turn
 *    with the ground covered, the front two axles steering into the bends, each wheel riding the sand under it; the
 *    team rides inside (out of sight) and steps out of the back.
 *  - Without those parts, the pickup, men kneeling in its bed (zs.Raid.Vehicle 0 asks for it).
 */
UCLASS()
class ZOMBIESHOOTER_API AZSRaidTruck : public AActor
{
	GENERATED_BODY()
public:
	AZSRaidTruck();
	virtual void Tick(float DeltaSeconds) override;

	/** Drive this way (world X/Y points, at least two): from the first point, at CruiseSpeed, braking to a stop at the last. */
	void StartRun(const TArray<FVector2D>& Points, float CruiseSpeed, bool bStartMoving);
	/** There, now. */
	void FinishRun();
	bool IsStopped() const { return !bRunning; }
	/** Gone when it gets where it is going (driving off over the dunes). */
	void SetHideWhenStopped(bool bHide) { bHideWhenStopped = bHide; }
	/** Somebody it must not drive over at the end of its run: it stops short of him. */
	void SetYieldTo(const class ACharacter* Who) { YieldTo = Who; }
	float GetSpeed() const { return Speed; }
	float GetDistanceLeft() const { return FMath::Max(PathLength - Distance, 0.f); }
	/** Where the truck is at a distance along its run (on the ground). */
	FVector GetPathPoint(float AtDistance) const;
	float GetPathLength() const { return PathLength; }
	float GetDistance() const { return Distance; }

	/** A place in the bed (0..3), relative to the truck: where a crouched man's capsule centre goes. */
	FVector GetSeat(int32 Index) const;
	/** Put him in the bed / take him out (he is attached and does not move himself while he rides). */
	void Seat(class ACharacter* Who, int32 Index);
	static void Unseat(class ACharacter* Who, const FVector& Feet, float Yaw);
	/** The model loaded (without it there is nothing to ride in). */
	bool HasBody() const;
	/** The armoured vehicle (men ride inside it, out of sight), not the pickup. */
	bool IsArmoured() const { return bArmoured; }
	/** Length, width and height as placed. */
	FVector GetSize() const { return Size; }

	virtual void BeginPlay() override;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UNiagaraComponent> Dust;

	void Place(float DeltaSeconds, bool bSnap);
	/** The M1134 from its parts, if they were imported; false leaves the pickup. */
	bool BuildArmoured();
	/** Turn, steer and settle the wheels for this frame. */
	void UpdateWheels(float DeltaSeconds);

	struct FWheel
	{
		USceneComponent* Pivot = nullptr;
		FVector Rest = FVector::ZeroVector;   // pivot, kit space
		float Radius = 40.f;                  // world cm
		int32 Axle = 0;                       // 0 = front .. 3 = back
		float Bounce = 0.f;
	};
	TArray<FWheel> Wheels;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Kit;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> KitParts;
	bool bArmoured = false;
	float KitScale = 1.f;
	/** Kit-space side-to-side axis (the wheels' axles). */
	FVector Axle = FVector::RightVector;
	float WheelAngle = 0.f;
	float Steer = 0.f;
	float LastYaw = 0.f;
	float WheelBase = 400.f;
	/** The armoured version's dust: the gun pack's sand strike thrown up behind the back wheels as it drives. */
	UPROPERTY(Transient) TObjectPtr<UNiagaraSystem> WheelDust;
	float DustTimer = 0.f;
	int32 DustWheel = 0;

	FInterpCurveVector Path;
	float PathLength = 0.f;
	float Distance = 0.f;
	float Speed = 0.f;
	float Cruise = 1500.f;
	bool bRunning = false;
	bool bHideWhenStopped = false;
	TWeakObjectPtr<const class ACharacter> YieldTo;
	float YieldHeld = 0.f;
	FRotator Lean = FRotator::ZeroRotator;
	/** The mesh's size as placed: length (along the truck's forward), width, height. */
	FVector Size = FVector(420.f, 170.f, 150.f);
};
