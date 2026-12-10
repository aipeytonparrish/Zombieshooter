#include "Interaction/ZSInteractionComponent.h"
#include "Interaction/ZSInteractable.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Engine/World.h"

UZSInteractionComponent::UZSInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f;
}

void UZSInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Focused = nullptr;
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwner());
	if (!Char || !Char->GetFirstPersonCamera())
	{
		return;
	}

	// Third person: the crosshair ray, started where it passes the player (the camera is a couple of metres back).
	const FVector Dir = Char->GetControlRotation().Vector();
	const FVector Start = Char->GetAimRayStart(Dir);
	const FVector End = Start + Dir * (Reach + 60.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSInteract), false, Char);
	FHitResult Hit;
	// A small sphere is forgiving on a controller.
	if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ZS_TRACE_INTERACT, FCollisionShape::MakeSphere(12.f), Params))
	{
		AActor* Actor = Hit.GetActor();
		if (const IZSInteractable* I = Cast<IZSInteractable>(Actor); I && I->CanInteract(Char))
		{
			Focused = Actor;
		}
	}
	if (!Focused.IsValid())
	{
		// Nothing under the crosshair: whatever the body is standing at and facing (doors, machines, wall buys).
		const FVector Chest = Char->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		const FVector Fwd = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
		if (GetWorld()->SweepSingleByChannel(Hit, Chest, Chest + Fwd * Reach, FQuat::Identity, ZS_TRACE_INTERACT, FCollisionShape::MakeSphere(30.f), Params))
		{
			if (const IZSInteractable* I = Cast<IZSInteractable>(Hit.GetActor()); I && I->CanInteract(Char))
			{
				Focused = Hit.GetActor();
			}
		}
	}
}

FText UZSInteractionComponent::GetPrompt() const
{
	if (const IZSInteractable* I = Cast<IZSInteractable>(Focused.Get()))
	{
		return I->GetInteractPrompt();
	}
	return FText::GetEmpty();
}

bool UZSInteractionComponent::TryInteract()
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwner());
	if (IZSInteractable* I = Cast<IZSInteractable>(Focused.Get()); I && Char && I->CanInteract(Char))
	{
		I->Interact(Char);
		return true;
	}
	return false;
}
