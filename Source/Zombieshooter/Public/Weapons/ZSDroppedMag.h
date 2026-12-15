// Copyright Zombieshooter project.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSDroppedMag.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class USoundBase;

/** A spent magazine dropped out of the gun on a reload: it falls where the view model showed it, clatters on the floor
 *  and lies there for a while (the newest few stay; older ones are cleared). */
UCLASS(NotPlaceable)
class ZOMBIESHOOTER_API AZSDroppedMag : public AActor
{
	GENERATED_BODY()

public:
	AZSDroppedMag();

	/** Drops one. At carries the magazine part's world rotation and scale, with its location at the mag's centre as
	 *  the player saw it; LocalBounds are the mesh's own bounds. It starts at StartScale (the view model's apparent size)
	 *  and grows to full size as it falls out of view. */
	static AZSDroppedMag* Drop(UWorld* World, UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials, const FTransform& At,
		const FBox& LocalBounds, float StartScale, const FVector& Velocity, UMaterialInterface* Overlay = nullptr);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> DropSound;

	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComp, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	float StartScale = 1.f;
	float Age = 0.f;
	float LastBounce = -1.f;
	int32 Bounces = 0;
};
