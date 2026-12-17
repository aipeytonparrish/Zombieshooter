#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSRaidTerrain.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Zombieshooter.h"

namespace
{
	const float TruckScale = 0.78f;
	// (The pack's cars are modelled lengthways along their local Y.)
	const float MeshYaw = -90.f;
}

AZSRaidTruck::AZSRaidTruck()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeRotation(FRotator(0.f, MeshYaw, 0.f));
	Body->SetRelativeScale3D(FVector(TruckScale));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCanEverAffectNavigation(false);
	Body->SetMobility(EComponentMobility::Movable);
	Dust = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Dust"));
	Dust->SetupAttachment(Root);
	Dust->bAutoActivate = false;
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup.SM_Car_Pickup"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Body->SetStaticMesh(Mesh);
		const FBoxSphereBounds B = Mesh->GetBounds();
		Size = FVector(B.BoxExtent.Y, B.BoxExtent.X, B.BoxExtent.Z) * 2.f * TruckScale;
		// (Its wheels on the ground, its middle over the actor's origin.)
		Body->SetRelativeLocation(FRotator(0.f, MeshYaw, 0.f).RotateVector(FVector(-B.Origin.X, -B.Origin.Y, -(B.Origin.Z - B.BoxExtent.Z)) * TruckScale));
	}
	if (UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/UndergroundBunker/Particles/NS1_Smoke/NS_NS1_Steam.NS_NS1_Steam"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Dust->SetAsset(Sys);
		Dust->SetRelativeLocation(FVector(-Size.X * 0.5f, 0.f, 20.f));
		Dust->SetRelativeScale3D(FVector(2.5f));
	}
}

void AZSRaidTruck::StartRun(const TArray<FVector2D>& Points, float CruiseSpeed, bool bStartMoving)
{
	Path.Points.Reset();
	PathLength = 0.f;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		PathLength += i > 0 ? FVector2D::Distance(Points[i - 1], Points[i]) : 0.f;
		Path.AddPoint(PathLength, FVector(Points[i].X, Points[i].Y, 0.f));
	}
	for (FInterpCurvePoint<FVector>& P : Path.Points)
	{
		P.InterpMode = CIM_CurveAuto;
	}
	Path.AutoSetTangents(0.f, false);   // (not stationary at its ends: it is driving when it starts and brakes by its own law)
	Distance = 0.f;
	Cruise = CruiseSpeed;
	Speed = bStartMoving ? CruiseSpeed : 0.f;
	bRunning = Points.Num() >= 2;
	bHideWhenStopped = false;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	Place(0.f, true);
	if (Dust && Dust->GetAsset())
	{
		Dust->Activate(true);
	}
	UE_LOG(LogZS, Log, TEXT("Raid truck: a run of %.0f m at %.0f m/s (the truck is %.0f x %.0f x %.0f cm)."), PathLength / 100.f, Cruise / 100.f, Size.X, Size.Y, Size.Z);
}

void AZSRaidTruck::FinishRun()
{
	Distance = PathLength;
	Speed = 0.f;
	bRunning = false;
	Place(0.f, true);
	if (Dust)
	{
		Dust->Deactivate();
	}
}

FVector AZSRaidTruck::GetPathPoint(float AtDistance) const
{
	FVector P = Path.Eval(FMath::Clamp(AtDistance, 0.f, PathLength), FVector::ZeroVector);
	P.Z = AZSRaidTerrain::HeightAt(P.X, P.Y);
	return P;
}

void AZSRaidTruck::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bRunning)
	{
		return;
	}
	// Gets up to speed, and brakes in time to stop at the end of the run.
	const float Brake = 420.f, Accel = 300.f;
	if (const ACharacter* Man = YieldTo.Get(); Man && Man->GetAttachParentActor() != this && PathLength - Distance < 4500.f)
	{
		// A man standing where it is about to pull up: it stops as short as it can, not on him.
		const float StopIn = Speed * Speed / (2.f * Brake) + 60.f;
		const FVector To = Man->GetActorLocation() - GetActorLocation();
		const float Ahead = FVector::DotProduct(To, GetActorForwardVector());
		const float Aside = FMath::Abs(FVector::DotProduct(To, GetActorRightVector()));
		const bool bInLane = Aside < Size.Y * 0.5f + 90.f && Ahead > 0.f && Ahead < Size.X * 0.5f + StopIn + 260.f;
		YieldHeld = bInLane ? YieldHeld + DeltaSeconds : 0.f;
		if (YieldHeld > 0.3f)
		{
			// (Standing there, not crossing; and it brakes as hard as it can, it does not stop dead.)
			const float Hard = Speed * Speed / (2.f * Brake * 1.3f);
			PathLength = FMath::Min(PathLength, Distance + FMath::Max(Ahead - Size.X * 0.5f - 200.f, Hard));
		}
	}
	const float Left = PathLength - Distance;
	const float Want = FMath::Min(Cruise, FMath::Sqrt(FMath::Max(2.f * Brake * Left, 0.f)));
	Speed = Want > Speed ? FMath::Min(Speed + Accel * DeltaSeconds, Want) : FMath::Max(Speed - Brake * 1.3f * DeltaSeconds, Want);
	Distance = FMath::Min(Distance + FMath::Max(Speed, 25.f) * DeltaSeconds, PathLength);
	if (Distance >= PathLength - 1.f)
	{
		Distance = PathLength;
		Speed = 0.f;
		bRunning = false;
		if (Dust)
		{
			Dust->Deactivate();
		}
		if (bHideWhenStopped)
		{
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
		}
	}
	Place(DeltaSeconds, false);
}

void AZSRaidTruck::Place(float DeltaSeconds, bool bSnap)
{
	const FVector At = Path.Eval(Distance, FVector::ZeroVector);
	FVector Fwd = Path.EvalDerivative(FMath::Clamp(Distance, 1.f, FMath::Max(PathLength - 1.f, 1.f)), FVector::ForwardVector).GetSafeNormal2D();
	if (Fwd.IsNearlyZero())
	{
		Fwd = GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	// The ground under each axle and each side: it sits on it and tips with it.
	const float HalfL = Size.X * 0.36f, HalfW = Size.Y * 0.42f;
	auto H = [](const FVector& P) { return AZSRaidTerrain::HeightAt(P.X, P.Y); };
	const float Front = H(At + Fwd * HalfL), Back = H(At - Fwd * HalfL), L = H(At - Right * HalfW), R = H(At + Right * HalfW);
	// (And the bumps of a track that is not a road: a little bounce that grows with speed.)
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	const float Rough = FMath::Clamp(Speed / 1500.f, 0.f, 1.f);
	const FRotator Want(FMath::RadiansToDegrees(FMath::Atan2(Front - Back, HalfL * 2.f)) + Rough * 0.9f * FMath::Sin(T * 7.3f),
		Fwd.Rotation().Yaw,
		FMath::RadiansToDegrees(FMath::Atan2(L - R, HalfW * 2.f)) + Rough * 1.3f * FMath::Sin(T * 5.1f + 1.f));
	Lean = bSnap ? Want : FRotator(FMath::FInterpTo(Lean.Pitch, Want.Pitch, DeltaSeconds, 6.f), Want.Yaw, FMath::FInterpTo(Lean.Roll, Want.Roll, DeltaSeconds, 6.f));
	SetActorLocationAndRotation(FVector(At.X, At.Y, (Front + Back + L + R) * 0.25f + Rough * 2.5f * FMath::Sin(T * 9.7f)), Lean, false, nullptr, ETeleportType::TeleportPhysics);
}

bool AZSRaidTruck::HasBody() const
{
	return Body && Body->GetStaticMesh() != nullptr;
}

FVector AZSRaidTruck::GetSeat(int32 Index) const
{
	// Four in the bed: two against the cab, two at the tailgate, facing outboard.
	const float Along = Index < 2 ? -Size.X * 0.16f : -Size.X * 0.36f;
	const float Side = (Index % 2 == 0 ? -1.f : 1.f) * Size.Y * 0.21f;
	return FVector(Along, Side, Size.Z * 0.42f);
}

void AZSRaidTruck::Seat(ACharacter* Who, int32 Index)
{
	if (!Who)
	{
		return;
	}
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	Who->GetCharacterMovement()->StopMovementImmediately();
	// (Kneeling in the bed: asked for while he can still move, since a man who cannot move cannot crouch either.)
	Who->GetCharacterMovement()->bWantsToCrouch = true;
	Who->GetCharacterMovement()->Crouch(false);
	Who->GetCharacterMovement()->DisableMovement();
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector Seat = GetSeat(Index);
	Who->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
	Who->AddTickPrerequisiteActor(this);   // (the truck moves first: his rifle is placed where his hands are this frame)
	// (A man kneeling on the bed's floor: his capsule's middle is that far above it.)
	Who->SetActorRelativeLocation(Seat + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight()));
	Who->SetActorRelativeRotation(FRotator(0.f, Index % 2 == 0 ? -35.f : 35.f, 0.f));
}

void AZSRaidTruck::Unseat(ACharacter* Who, const FVector& Feet, float Yaw)
{
	if (!Who)
	{
		return;
	}
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	if (AActor* Was = Who->GetAttachParentActor())
	{
		Who->RemoveTickPrerequisiteActor(Was);
	}
	Who->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Who->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() + 4.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Who->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Who->GetCharacterMovement()->bWantsToCrouch = false;
	Who->UnCrouch();
}
