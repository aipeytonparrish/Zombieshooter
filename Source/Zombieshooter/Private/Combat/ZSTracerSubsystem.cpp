#include "Combat/ZSTracerSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Raid/ZSGameMode_Raid.h"

static TAutoConsoleVariable<int32> CVarZSTracers(TEXT("zs.Tracers"), 1, TEXT("Visible bullet tracers (0 = off)."));
static TAutoConsoleVariable<float> CVarZSTracerSpeedScale(TEXT("zs.TracerSpeedScale"), 1.f, TEXT("Dev: tracer speed multiplier (0.02 = slow enough to screenshot)."));

bool UZSTracerSubsystem::Setup()
{
	if (Holder.IsValid())
	{
		return true;
	}
	if (bTriedSetup)
	{
		return false;
	}
	bTriedSetup = true;
	UWorld* World = GetWorld();
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!World || !Cylinder || !Paint)
	{
		return false;
	}
	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	if (!A)
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Root"));
	A->SetRootComponent(Root);
	Root->RegisterComponent();
	Holder = A;

	Warm = UMaterialInstanceDynamic::Create(Paint, this);
	Warm->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.62f, 0.22f));
	Warm->SetScalarParameterValue(TEXT("Emissive"), 60.f);
	Hot = UMaterialInstanceDynamic::Create(Paint, this);
	Hot->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.35f, 1.f));
	Hot->SetScalarParameterValue(TEXT("Emissive"), 80.f);

	Pool.SetNum(128);
	for (FTracer& T : Pool)
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(A, NAME_None, RF_Transient);
		M->SetStaticMesh(Cylinder);
		M->SetMaterial(0, Warm);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCanEverAffectNavigation(false);
		M->SetCastShadow(false);
		M->SetGenerateOverlapEvents(false);
		M->bAffectDynamicIndirectLighting = false;
		M->bAffectDistanceFieldLighting = false;
		M->SetMobility(EComponentMobility::Movable);
		M->SetupAttachment(Root);
		M->SetVisibility(false);
		M->RegisterComponent();
		T.Mesh = M;
	}
	return true;
}

UMaterialInterface* UZSTracerSubsystem::TintedMaterial(const FLinearColor& Tint)
{
	const int32 Found = TintedColours.IndexOfByKey(Tint);
	if (Found != INDEX_NONE)
	{
		return Tinted[Found];
	}
	UMaterialInterface* Paint = Warm ? Warm->Parent.Get() : nullptr;
	if (!Paint || Tinted.Num() >= 24)
	{
		return Warm;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Paint, this);
	M->SetVectorParameterValue(TEXT("Color"), FLinearColor(Tint.R, Tint.G, Tint.B, 1.f));
	M->SetScalarParameterValue(TEXT("Emissive"), 70.f);
	Tinted.Add(M);
	TintedColours.Add(Tint);
	return M;
}

void UZSTracerSubsystem::Fire(const FVector& Start, const FVector& End, bool bHot, float Speed, float Length, FLinearColor Tint, float MinThick)
{
	if (CVarZSTracers.GetValueOnGameThread() <= 0 || !Setup())
	{
		return;
	}
	const FVector Delta = End - Start;
	const float Total = Delta.Size();
	if (Total < 150.f)
	{
		return;   // point blank: nothing to see
	}
	FTracer* Use = nullptr;
	for (FTracer& T : Pool)
	{
		if (!T.bActive) { Use = &T; break; }
	}
	if (!Use)
	{
		// Recycle the one closest to done.
		float Best = -1.f;
		for (FTracer& T : Pool)
		{
			const float Done = T.Travelled / FMath::Max(T.Total, 1.f);
			if (Done > Best) { Best = Done; Use = &T; }
		}
	}
	if (!Use || !Use->Mesh.IsValid())
	{
		return;
	}
	Use->Start = Start;
	Use->Dir = Delta / Total;
	Use->Total = Total;
	Use->Travelled = 0.f;
	Use->Speed = Speed * FMath::Max(CVarZSTracerSpeedScale.GetValueOnGameThread(), 0.001f);
	Use->Length = Length;
	Use->MinThick = MinThick;
	Use->bActive = true;
	UE_LOG(LogTemp, Verbose, TEXT("Tracer %s -> %s (%.0f cm at %.0f cm/s)"), *Start.ToCompactString(), *End.ToCompactString(), Total, Use->Speed);
	if (CVarZSTracerSpeedScale.GetValueOnGameThread() < 0.5f)
	{
		UE_LOG(LogTemp, Warning, TEXT("Tracer %s -> %s (%.0f cm at %.0f cm/s)"), *Start.ToCompactString(), *End.ToCompactString(), Total, Use->Speed);
	}
	Use->Mesh->SetMaterial(0, bHot ? Hot.Get() : (Tint.A > 0.f ? TintedMaterial(Tint) : Warm.Get()));
}

void UZSTracerSubsystem::Tick(float DeltaTime)
{
	FVector ViewPoint = FVector::ZeroVector;
	if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr; PC && PC->PlayerCameraManager)
	{
		ViewPoint = PC->PlayerCameraManager->GetCameraLocation();
	}
	// (The mission's shoulder camera only: in first person, tracers to a target a few metres off, and the forged rounds'
	// chain bolts from a zombie at arm's length, were never drawn.)
	const bool bCullNearLens = GetWorld() && Cast<AZSGameMode_Raid>(GetWorld()->GetAuthGameMode()) != nullptr;
	for (FTracer& T : Pool)
	{
		UStaticMeshComponent* TM = T.Mesh.Get();
		if (!T.bActive || !TM)
		{
			T.bActive = false;
			continue;
		}
		// Start a little way out from the muzzle so the streak never sits in the middle of the sights.
		T.Travelled += T.Speed * DeltaTime;
		const float Head = FMath::Min(T.Travelled + 60.f, T.Total);
		const float Tail = FMath::Clamp(Head - T.Length, 40.f, T.Total);
		if (T.Travelled - T.Length > T.Total || Head - Tail < 2.f)
		{
			T.bActive = false;
			TM->SetVisibility(false);
			continue;
		}
		const FVector A = T.Start + T.Dir * Tail;
		const FVector B = T.Start + T.Dir * Head;
		const float Len = Head - Tail;
		// (Passing within two metres of the lens, a streak spans half the screen - a white beam through your own head -
		// not a tracer: the round is still there, the streak is not drawn.)
		if (bCullNearLens && FMath::PointDistToSegment(ViewPoint, A, B) < 200.f)
		{
			TM->SetVisibility(false);
			continue;
		}
		// The engine cylinder is 100 cm tall along Z and 100 cm across. Thicker with distance so it stays a line on screen.
		const float CamDist = FVector::Dist((A + B) * 0.5f, ViewPoint);
		const float Thick = FMath::Max(0.011f * FMath::Clamp(CamDist / 1500.f, 1.f, 5.f), T.MinThick / 100.f);
		TM->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(T.Dir).ToQuat(), (A + B) * 0.5f, FVector(Thick, Thick, Len / 100.f)));
		TM->SetVisibility(true);
	}
}
