#include "Seal/ZSSealDust.h"

#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Seal/ZSSealMap.h"

UZSSealDust::UZSSealDust()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	CastShadow = false;
	bReceivesDecals = false;
	bAffectDistanceFieldLighting = false;
	NumCustomDataFloats = 3;
	TranslucencySortPriority = 4;
}

void UZSSealDust::OnRegister()
{
	if (!GetStaticMesh())
	{
		SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/MI_ZS_SealDust.MI_ZS_SealDust"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			SetMaterial(0, M);
			// (On the lake, at night, it is spray: cold, and hardly any light on it. By the valley's sun it stood there like lit sheets.)
			if (AZSSealMap::GetPlaceNow() == 3)
			{
				if (UMaterialInstanceDynamic* Spray = CreateDynamicMaterialInstance(0, M)) { Spray->SetVectorParameterValue(TEXT("Colour"), FLinearColor(0.42f, 0.52f, 0.66f)); Spray->SetScalarParameterValue(TEXT("Light"), 0.05f); }
			}
		}
	}
	Super::OnRegister();
}

void UZSSealDust::Puff(const FVector& At, const FVector& Velocity, float SizeFrom, float SizeTo, float Life, float Thick, bool bWind)
{
	if (Puffs.Num() >= Most) { return; }
	Puffs.Add({ At, Velocity, SizeFrom, SizeTo, 0.f, FMath::Max(Life, 0.2f), Thick, FMath::FRandRange(0.f, 360.f), FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(0.82f, 1.12f), FMath::RandRange(0, 3), bWind });
}

void UZSSealDust::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Puffs.Num() == 0)
	{
		if (GetInstanceCount() > 0) { ClearInstances(); }
		return;
	}
	FVector Eye = FVector::ZeroVector;
	FRotator Look;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->GetPlayerViewPoint(Eye, Look); }
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FPuff& F = Puffs[i];
		F.Age += DeltaTime;
		if (F.Age >= F.Life) { Puffs.RemoveAtSwap(i); continue; }
		F.P += F.V * DeltaTime;
		if (!F.bWind) { F.V *= FMath::Exp(-0.75f * DeltaTime); F.V.Z += 14.f * DeltaTime; }
		F.Roll += F.Turn * DeltaTime;
		const float K = F.Age / F.Life, Size = FMath::Lerp(F.From, F.To, FMath::Sqrt(K));
		// (It rolls along the ground, not through it.)
		F.P.Z = FMath::Max(F.P.Z, AZSSealMap::SurfaceAt(F.P.X, F.P.Y) + Size * 0.26);
	}
	// Far to near, so that the near ones lie over the far ones.
	Puffs.Sort([&Eye](const FPuff& A, const FPuff& B) { return FVector::DistSquared(A.P, Eye) > FVector::DistSquared(B.P, Eye); });
	TArray<FTransform> Now;
	Now.Reserve(Puffs.Num());
	for (const FPuff& F : Puffs)
	{
		const float K = F.Age / F.Life, Size = FMath::Lerp(F.From, F.To, FMath::Sqrt(K));
		const FVector To = (Eye - F.P).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		const FQuat Q = FQuat(To, FMath::DegreesToRadians(F.Roll)) * FRotationMatrix::MakeFromZX(To, FVector::UpVector).ToQuat();
		Now.Emplace(Q, F.P, FVector(Size / 100.f));
	}
	if (GetInstanceCount() != Now.Num())
	{
		ClearInstances();
		AddInstances(Now, false, true, false);
	}
	else
	{
		BatchUpdateInstancesTransforms(0, Now, true, false, true);
	}
	for (int32 i = 0; i < Puffs.Num(); ++i)
	{
		const FPuff& F = Puffs[i];
		const float K = F.Age / F.Life;
		const float Data[3] = { F.Thick * FMath::SmoothStep(0.f, 0.14f, K) * (F.bWind ? FMath::SmoothStep(0.f, 0.4f, 1.f - K) : FMath::Pow(1.f - K, 1.5f)), float(F.Cell), F.Light };
		SetCustomData(i, MakeArrayView(Data, 3), false);
	}
	MarkRenderStateDirty();
}
