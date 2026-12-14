#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
#include "ZSExfilPoint.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UBoxComponent;

/**
 * The LZ: an open field where the player was dropped, a tall green flare beam that can be seen across the city, and
 * the field radio (on a weapons crate) used to call the exfil (AZSGameMode_Expedition::CallExfil). Spawned by the
 * expedition mode just behind the level's PlayerStart.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSExfilPoint : public AActor, public IZSInteractable
{
	GENERATED_BODY()

public:
	AZSExfilPoint();

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract(const AZSPlayerCharacter* Player) const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;

	/** Brighter, pulsing beam and red smoke-light while the hold is on. */
	void SetHolding(bool bHolding);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Exfil") TObjectPtr<UStaticMeshComponent> Crate;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Exfil") TObjectPtr<UStaticMeshComponent> Radio;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Exfil") TObjectPtr<UBoxComponent> UseBox;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Exfil") TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Exfil") TObjectPtr<UPointLightComponent> Flare;

	bool bHolding = false;
};
