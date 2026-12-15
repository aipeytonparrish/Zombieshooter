#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/ZSInteractable.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSLootCrate.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class AZSPlayerCharacter;

/**
 * A container in the expedition city worth searching: a supply box (2-3 finds), a military crate (3-4, better odds)
 * or a supply locker (3-5, the best odds; deeper in the city). Interact starts a short search (stay close); the finds
 * go straight into the carried haul and the HUD shows what came out. Searched containers stay, emptied, and show as
 * searched on the map. Spawned by AZSGameMode_Expedition at run start; they're the easy way to find valuables, and
 * the full map shows every unsearched one.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSLootCrate : public AActor, public IZSInteractable
{
	GENERATED_BODY()

public:
	AZSLootCrate();

	/** Kind: 0 supply box, 1 military crate, 2 supply locker. Depth 0..1 (how far into the city: better odds).
	 *  WallDir: towards the wall it stands against (zero = out in the open). Picks the mesh and seats it. */
	void Setup(uint8 InKind, float InDepth, const FVector& WallDir);

	uint8 GetKind() const { return Kind; }
	bool IsOpened() const { return bOpened; }
	bool IsSearchingBy(const APawn* Pawn) const;
	float GetSearchProgress() const;
	FText GetKindName() const;
	static FText KindName(uint8 InKind);
	/** Where the HUD marker sits (above the container). */
	FVector GetLabelPoint() const;

	virtual FText GetInteractPrompt() const override;
	virtual bool CanInteract(const AZSPlayerCharacter* Player) const override;
	virtual void Interact(AZSPlayerCharacter* Player) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Every container in the world (the HUD and the map read this instead of iterating actors). */
	static const TArray<TWeakObjectPtr<AZSLootCrate>>& GetAll() { return Registry; }

	/** Reachability (see AZSGameMode_Expedition::VerifyNearbyLoot). */
	bool bReachChecked = false;
	uint8 ReachFails = 0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void Open(AZSPlayerCharacter* Player);
	void CancelSearch();

	UPROPERTY(VisibleAnywhere, Category = "ZS|Crate") TObjectPtr<UBoxComponent> UseBox;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Crate") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, Category = "ZS|Crate") TObjectPtr<UPointLightComponent> Glow;

	uint8 Kind = 0;
	float Depth = 0.f;
	bool bOpened = false;
	TWeakObjectPtr<AZSPlayerCharacter> SearchingPlayer;
	float SearchStart = 0.f;
	float NextRummage = 0.f;
	float LabelHeight = 100.f;

	static TArray<TWeakObjectPtr<AZSLootCrate>> Registry;
};
