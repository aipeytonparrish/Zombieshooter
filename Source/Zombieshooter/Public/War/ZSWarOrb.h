#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSWarOrb.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * A codex orb: the cyan core a converted soldier carries on his spine, dropped where he falls. It floats a hand's
 * height off the ground, turning and glowing; walk over it (or one of your squad does) and it is yours. The mission
 * (AZSGameMode_War) counts them; they only count for the war if they are got out.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWarOrb : public AActor
{
	GENERATED_BODY()

public:
	AZSWarOrb();
	virtual void Tick(float DeltaSeconds) override;

	bool IsTaken() const { return bTaken; }
	/** Their commander's war plans instead (28 December): a leather case with a red seal under a gold pillar of light, that only
	 *  the hero can pick up. Set before BeginPlay (SpawnActorDeferred). */
	bool bIntel = false;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Halo;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;
	FVector Rest = FVector::ZeroVector;
	float Age = 0.f;
	float CheckIn = 0.f;
	bool bTaken = false;
	float TakenAt = 0.f;
};
