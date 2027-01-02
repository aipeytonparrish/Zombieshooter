#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSGrenade.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UPointLightComponent;

/**
 * Pipe charge: the player's lethal (G / RB). Thrown in an arc, bounces, blinks, and goes off after its fuse - heavy
 * damage with falloff, limbs off up close, credited to the thrower. Two at the start of a run, two more each round
 * (carry four).
 */
UCLASS()
class ZOMBIESHOOTER_API AZSGrenade : public AActor
{
	GENERATED_BODY()

public:
	AZSGrenade();

	/** Throw from Start along Velocity, for By (gets the kills). */
	void Launch(const FVector& Velocity, AController* By);

	UPROPERTY(EditDefaultsOnly, Category = "ZS|Grenade") float Fuse = 2.2f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Grenade") float Damage = 750.f;
	UPROPERTY(EditDefaultsOnly, Category = "ZS|Grenade") float Radius = 480.f;

	virtual void Tick(float DeltaSeconds) override;
	static void Preload();

private:
	void Explode();
	/** The raid's: a real hand grenade of steel, and no lamp on it. */
	void DressAsFrag();
	UFUNCTION() void OnBounce(const FHitResult& Hit, const FVector& Velocity);

	UPROPERTY(Transient) TObjectPtr<class USkeletalMeshComponent> Frag;
	int32 Bounces = 0;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProjectileMovementComponent> Motion;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Blink;
	TWeakObjectPtr<AController> Thrower;
	float Age = 0.f;
	bool bLaunched = false;
};
