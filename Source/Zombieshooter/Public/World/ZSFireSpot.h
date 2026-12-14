#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZSFireSpot.generated.h"

class UNiagaraComponent;
class UPointLightComponent;
class AZSSmokeColumn;

/**
 * A fire burning in the street (a wreck, a pile of debris): the RealisticFireFX flames, a flickering warm light (no
 * shadows) and a column of dark smoke with embers rising from it. Spawned at run start by the expedition mode.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSFireSpot : public AActor
{
	GENERATED_BODY()

public:
	AZSFireSpot();

	/** 0.5 = a small debris fire, 1 = a burning car, 1.6 = a big blaze. Set before BeginPlay. */
	UPROPERTY(EditAnywhere, Category = "ZS|Fire")
	float Strength = 1.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Fire") TObjectPtr<UNiagaraComponent> Flames;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Fire") TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY(Transient) TObjectPtr<AZSSmokeColumn> Smoke;

private:
	float BaseIntensity = 0.f;
	float FlickerPhase = 0.f;
};
