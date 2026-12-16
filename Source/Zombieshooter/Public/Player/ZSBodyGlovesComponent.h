// Copyright Zombieshooter. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "ZSBodyGlovesComponent.generated.h"

class USkeletalMeshComponent;
class USkinnedAsset;

/**
 * The gloves you picked, worn on a survivor body's own hands (third person, the locker, the menu).
 *
 * A glove mesh (the glove packs' hands on the UE5 mannequin skeleton) that takes its pose from the body every frame,
 * bone by bone by name, in the body's own space - so it sits on the hands of any of the survivors, whatever their
 * skeleton. It is not a leader-pose follower on purpose: a follower shares the leader's hidden bones, and the body's
 * own hands are hidden under the gloves (ZSCharacterCatalog::ApplyBodyGloves).
 */
UCLASS()
class ZOMBIESHOOTER_API UZSBodyGlovesComponent : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UZSBodyGlovesComponent();

	/** The body whose hands these are (ticks after it, so the gloves never trail the arms by a frame). */
	void SetBody(USkeletalMeshComponent* InBody);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Body;

	/** Glove bone -> body bone (INDEX_NONE: no such bone on this body, it keeps its rest pose on its parent). */
	TArray<int32> BoneMap;
	TWeakObjectPtr<const USkinnedAsset> MapMine;
	TWeakObjectPtr<const USkinnedAsset> MapTheirs;
	TArray<FTransform> Scratch;

	void CopyPose();
};
