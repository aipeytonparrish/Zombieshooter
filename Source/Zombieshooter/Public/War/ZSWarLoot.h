#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Profile/ZSProfileTypes.h"
#include "ZSWarLoot.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * A piece of loot where a man fell (1947, the market - ZSWarMarket): the thing itself on the ground, and a thin pillar of
 * light over it in its rarity's colour (grey scrap, green salvage, blue rare, violet prized, gold legendary) so it can be
 * seen down the street. Walk over it and the hero carries it; the mission (AZSGameMode_War) keeps what he carries, and it
 * is his only if he gets out.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWarLoot : public AActor
{
	GENERATED_BODY()

public:
	AZSWarLoot();
	virtual void Tick(float DeltaSeconds) override;

	/** What it is (set before BeginPlay: SpawnActorDeferred, then FinishSpawning). */
	FZSValuable Item;
	bool IsTaken() const { return bTaken; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Thing;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;

	FVector Ground = FVector::ZeroVector;
	float Age = 0.f;
	float CheckIn = 0.f;
	float BeamHeight = 160.f;
	bool bTaken = false;
	float TakenAt = 0.f;
};
