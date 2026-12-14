#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSLootItem.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UPointLightComponent;

/**
 * A valuable lying in the expedition city (ZSValuableCatalog): pick it up (Interact) to add it to the carried haul.
 * Rare ones glow faintly gold so they catch the eye from a distance. Spawned by AZSGameMode_Expedition at run start.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSLootItem : public AActor, public IZSInteractable
{
	GENERATED_BODY()

public:
	AZSLootItem();

	/** Sets what this is (mesh, size, glow) before or after BeginPlay. */
	void Setup(const FZSValuable& InValuable);
	const FZSValuable& GetValuable() const { return Valuable; }

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract(const AZSPlayerCharacter* Player) const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;

	/** Every valuable still lying in the world (the HUD labels the near ones without iterating actors). */
	static const TArray<TWeakObjectPtr<AZSLootItem>>& GetAll() { return Registry; }

	/** Where the label is drawn (just above the item). */
	FVector GetLabelPoint() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category = "ZS|Valuable") TObjectPtr<USphereComponent> UseSphere;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Valuable") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Valuable") TObjectPtr<UPointLightComponent> Glint;

	FZSValuable Valuable;
	bool bTaken = false;
public:
	/** Reachability (checked lazily once the player's NavMesh covers it; see AZSGameMode_Expedition::VerifyNearbyLoot). */
	bool bReachChecked = false;
	uint8 ReachFails = 0;
protected:

	static TArray<TWeakObjectPtr<AZSLootItem>> Registry;
};
