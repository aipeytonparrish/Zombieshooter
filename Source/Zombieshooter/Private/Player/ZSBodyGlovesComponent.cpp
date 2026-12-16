// Copyright Zombieshooter. All Rights Reserved.

#include "Player/ZSBodyGlovesComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "ReferenceSkeleton.h"

UZSBodyGlovesComponent::UZSBodyGlovesComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	bReceivesDecals = false;
	bUseAttachParentBound = true;   // the hands are wherever the body is (never culled on their own rest-pose box)
}

void UZSBodyGlovesComponent::SetBody(USkeletalMeshComponent* InBody)
{
	if (Body == InBody)
	{
		return;
	}
	if (Body)
	{
		RemoveTickPrerequisiteComponent(Body);
	}
	Body = InBody;
	if (Body)
	{
		AddTickPrerequisiteComponent(Body);
	}
	MapMine.Reset();
}

void UZSBodyGlovesComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	CopyPose();
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UZSBodyGlovesComponent::CopyPose()
{
	const USkinnedAsset* Mine = GetSkinnedAsset();
	const USkinnedAsset* Theirs = Body ? Body->GetSkinnedAsset() : nullptr;
	if (!Mine || !Theirs || !IsVisible())
	{
		return;
	}
	const FReferenceSkeleton& Ref = Mine->GetRefSkeleton();
	const int32 Num = Ref.GetNum();
	const TArray<FTransform>& Src = Body->GetComponentSpaceTransforms();
	if (BoneSpaceTransforms.Num() != Num || Src.Num() != Theirs->GetRefSkeleton().GetNum())
	{
		return;   // one of the two is between meshes
	}
	if (MapMine != Mine || MapTheirs != Theirs || BoneMap.Num() != Num)
	{
		MapMine = Mine;
		MapTheirs = Theirs;
		BoneMap.SetNumUninitialized(Num);
		for (int32 i = 0; i < Num; ++i)
		{
			BoneMap[i] = Theirs->GetRefSkeleton().FindBoneIndex(Ref.GetBoneName(i));
		}
	}
	// The body's bones where it has them (in its space, so the gloves land on its hands whatever its proportions);
	// the bones it lacks (the mannequin's knuckle bones, on the older skeletons) keep their rest pose on their parent.
	const TArray<FTransform>& RefLocal = Ref.GetRefBonePose();
	Scratch.SetNumUninitialized(Num, EAllowShrinking::No);
	for (int32 i = 0; i < Num; ++i)
	{
		const int32 Parent = Ref.GetParentIndex(i);
		const int32 From = BoneMap[i];
		if (Src.IsValidIndex(From))
		{
			Scratch[i] = Src[From];
		}
		else
		{
			Scratch[i] = Parent >= 0 ? RefLocal[i] * Scratch[Parent] : RefLocal[i];
		}
		BoneSpaceTransforms[i] = Parent >= 0 ? Scratch[i].GetRelativeTransform(Scratch[Parent]) : Scratch[i];
	}
	MarkRefreshTransformDirty();
}
