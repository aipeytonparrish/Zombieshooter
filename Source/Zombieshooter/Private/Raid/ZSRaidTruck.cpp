#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Weapons/ZSWeaponBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarRaidVehicle(TEXT("zs.Raid.Vehicle"), 1,
	TEXT("Raid: Mule is the M1134 armoured vehicle with turning wheels (1, when its parts are imported) or the pickup (0)."));
static TAutoConsoleVariable<float> CVarRaidVehicleLength(TEXT("zs.Raid.VehicleLength"), 695.f,
	TEXT("Raid: the M1134's length in cm (it is drawn to this size whatever the model's units)."));
static TAutoConsoleVariable<float> CVarRaidWheelSpin(TEXT("zs.Raid.WheelSpin"), 1.f,
	TEXT("Raid: the vehicle's wheel turning (1 = rolling with the ground, -1 = the other way if a model's axes are flipped, 0 = still)."));
static TAutoConsoleVariable<float> CVarRaidWheelDust(TEXT("zs.Raid.WheelDust"), 1.f,
	TEXT("Raid: the dust the armoured vehicle's back wheels throw up as it drives (size; 0 = none)."));
static TAutoConsoleVariable<float> CVarRaidWheelTravel(TEXT("zs.Raid.WheelTravel"), 11.f,
	TEXT("Raid: how far (cm) each of the vehicle's wheels rides up and down over the ground under it."));

namespace
{
	/** Men (and what they carry) hidden while they ride inside the armoured vehicle: only what was showing, so a
	 *  holstered gun that was hidden stays hidden when they step out. */
	TSet<TWeakObjectPtr<AActor>> HiddenRiders;

	void HideRider(AActor* Who, bool bHide)
	{
		if (!Who)
		{
			return;
		}
		TArray<AActor*> All;
		All.Add(Who);
		Who->GetAttachedActors(All, false, true);
		// (A partner's rifle is placed by hand each frame, not attached: it hung inside the hull, through its sides.)
		if (const AZSRaidSoldier* Mate = Cast<AZSRaidSoldier>(Who); Mate && Mate->GetGun())
		{
			All.AddUnique(Mate->GetGun());
		}
		for (AActor* A : All)
		{
			if (!A)
			{
				continue;
			}
			if (bHide && !A->IsHidden())
			{
				A->SetActorHiddenInGame(true);
				HiddenRiders.Add(A);
			}
			else if (!bHide && HiddenRiders.Remove(A) > 0)
			{
				A->SetActorHiddenInGame(false);
			}
		}
	}

	const float TruckScale = 0.78f;
	// (The pack's cars are modelled lengthways along their local Y.)
	const float MeshYaw = -90.f;
}

static TAutoConsoleVariable<float> CVarRaidHeadlights(TEXT("zs.Raid.Headlights"), 0.f,
	TEXT("Raid: Mule's headlights (0 = off, as a vehicle on a raid runs dark; 0.3 = dim; 1 = full road lights). Three reviews running saw them as a white pool or streak on the sand, even at 0.3; the MULE marker finds the truck. Read when the truck is made."));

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

void AZSRaidTruck::BeginPlay()
{
	Super::BeginPlay();
	if (CVarRaidVehicle.GetValueOnGameThread() != 0 && BuildArmoured())
	{
		Body->SetStaticMesh(nullptr);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// Its dust is thrown up by the back wheels (UpdateWheels), not the pickup's puff of steam.
		WheelDust = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Sand/NS_Impact_Sand_Med.NS_Impact_Sand_Med"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Dust && WheelDust)
		{
			Dust->Deactivate();
			Dust->SetAsset(nullptr);
		}
		else if (Dust)
		{
			Dust->SetRelativeLocation(FVector(-Size.X * 0.5f, 0.f, 25.f));
			Dust->SetRelativeScale3D(FVector(3.2f));
		}
	}
	// Headlights: at dusk the team could not find Mule on the extraction point. Two warm beams, shadowless (local
	// lights cast no shadows in the mission), that show in the dust.
	if (CVarRaidHeadlights.GetValueOnGameThread() > 0.f && Cast<AZSGameMode_Raid>(GetWorld()->GetAuthGameMode()))
	{
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			USpotLightComponent* Lamp = NewObject<USpotLightComponent>(this);
			Lamp->SetupAttachment(Root);
			Lamp->SetRelativeLocation(FVector(Size.X * 0.5f - 15.f, Side * Size.Y * 0.32f, Size.Z * 0.42f));
			Lamp->SetRelativeRotation(FRotator(-6.f, Side * 3.f, 0.f));
			Lamp->SetIntensityUnits(ELightUnits::Candelas);
			// (9000, 1300, then 600 made hard white pools on the sand; at 350 a review still saw a near-white hard-edged
			// ellipse that began a metre clear of the bumper, sparkling: dimmer, an old tungsten yellow, and soft from
			// the middle out.)
			Lamp->SetIntensity(200.f * CVarRaidHeadlights.GetValueOnGameThread());
			Lamp->SetAttenuationRadius(2600.f);
			Lamp->SetInnerConeAngle(3.f);
			Lamp->SetOuterConeAngle(48.f);
			Lamp->SetSourceRadius(8.f);
			Lamp->SetLightColor(FLinearColor(1.f, 0.7f, 0.42f));
			Lamp->SetCastShadows(false);
			Lamp->SetVolumetricScatteringIntensity(1.f);   // (the beam itself, in the dust)
			Lamp->RegisterComponent();
		}
	}
}

bool AZSRaidTruck::BuildArmoured()
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Found;
	Registry.GetAssetsByPath(FName(TEXT("/Game/ZS_Imported/Props/M1134/Parts")), Found, false);
	struct FPart { UStaticMesh* Mesh; int32 Axle; bool bLeft; };
	TArray<FPart> Parts;
	int32 WheelCount = 0;
	for (const FAssetData& A : Found)
	{
		if (A.AssetClassPath != UStaticMesh::StaticClass()->GetClassPathName())
		{
			continue;
		}
		const FString Name = A.AssetName.ToString();
		if (Name.Contains(TEXT("Plane")))
		{
			continue;   // (a ground plane under the model: the sand is ours)
		}
		UStaticMesh* Mesh = Cast<UStaticMesh>(A.GetAsset());
		if (!Mesh)
		{
			continue;
		}
		// Wheels are FrontL / FrontR, Front2L ... Front4R: front to back, left and right.
		FPart P{ Mesh, -1, false };
		const int32 At = Name.Find(TEXT("Front"), ESearchCase::CaseSensitive);
		if (At != INDEX_NONE)
		{
			int32 i = At + 5;
			int32 AxleNo = 0;
			if (i < Name.Len() && FChar::IsDigit(Name[i]))
			{
				AxleNo = Name[i] - TEXT('1');
				++i;
			}
			if (i < Name.Len() && (Name[i] == TEXT('L') || Name[i] == TEXT('R')))
			{
				P.Axle = FMath::Clamp(AxleNo, 0, 3);
				P.bLeft = Name[i] == TEXT('L');
				++WheelCount;
			}
		}
		Parts.Add(P);
	}
	if (WheelCount < 4 || Parts.Num() <= WheelCount)
	{
		if (Found.Num() > 0)
		{
			UE_LOG(LogZS, Warning, TEXT("Raid truck: the M1134 parts are incomplete (%d meshes, %d wheels): the pickup it is."), Parts.Num(), WheelCount);
		}
		return false;
	}
	// ---- Which way it points and how big it is (from the wheels: front axle minus back axle) ----
	FBox All(ForceInit);
	FVector FrontC = FVector::ZeroVector, BackC = FVector::ZeroVector;
	int32 NF = 0, NB = 0, MinAxle = 3, MaxAxle = 0;
	float WheelBottom = TNumericLimits<float>::Max();
	for (const FPart& P : Parts)
	{
		const FBox B = P.Mesh->GetBoundingBox();
		All += B;
		if (P.Axle >= 0)
		{
			MinAxle = FMath::Min(MinAxle, P.Axle);
			MaxAxle = FMath::Max(MaxAxle, P.Axle);
			WheelBottom = FMath::Min(WheelBottom, float(B.Min.Z));
		}
	}
	for (const FPart& P : Parts)
	{
		if (P.Axle == MinAxle) { FrontC += P.Mesh->GetBoundingBox().GetCenter(); ++NF; }
		if (P.Axle == MaxAxle) { BackC += P.Mesh->GetBoundingBox().GetCenter(); ++NB; }
	}
	FrontC /= FMath::Max(NF, 1);
	BackC /= FMath::Max(NB, 1);
	FVector Fwd = FVector(FrontC.X - BackC.X, FrontC.Y - BackC.Y, 0.f);
	if (Fwd.SizeSquared() < 1.f)
	{
		return false;
	}
	Fwd.Normalize();
	Axle = FVector::CrossProduct(FVector::UpVector, Fwd);
	const float LengthK = FMath::Abs(FVector::DotProduct(All.GetExtent(), FVector(FMath::Abs(Fwd.X), FMath::Abs(Fwd.Y), 0.f))) * 2.f;
	KitScale = FMath::Clamp(CVarRaidVehicleLength.GetValueOnGameThread(), 300.f, 1500.f) / FMath::Max(LengthK, 1.f);
	const FRotator KitRot(0.f, -Fwd.Rotation().Yaw, 0.f);
	const FVector Mid(All.GetCenter().X, All.GetCenter().Y, 0.f);
	const FVector Offset = -KitRot.RotateVector(Mid * KitScale) - FVector(0.f, 0.f, WheelBottom * KitScale);
	Kit = NewObject<USceneComponent>(this, TEXT("Armoured"));
	Kit->SetupAttachment(Root);
	Kit->SetMobility(EComponentMobility::Movable);
	Kit->RegisterComponent();
	Kit->SetRelativeTransform(FTransform(KitRot, Offset, FVector(KitScale)));
	const FVector Ext = All.GetExtent() * 2.f * KitScale;
	Size = FVector(LengthK * KitScale, FMath::Abs(FVector::DotProduct(Ext, FVector(FMath::Abs(Axle.X), FMath::Abs(Axle.Y), 0.f))), All.Max.Z * KitScale - WheelBottom * KitScale);
	WheelBase = FVector::Dist2D(FrontC, BackC) * KitScale;

	// ---- The parts: the hull's at the kit's origin; each wheel on a pivot at its own middle ----
	for (const FPart& P : Parts)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(P.Mesh);
		C->SetCanEverAffectNavigation(false);
		if (P.Axle < 0)
		{
			C->SetupAttachment(Kit);
			C->SetCollisionProfileName(TEXT("BlockAll"));
			C->RegisterComponent();
			KitParts.Add(C);
			continue;
		}
		const FBox B = P.Mesh->GetBoundingBox();
		USceneComponent* Pivot = NewObject<USceneComponent>(this);
		Pivot->SetupAttachment(Kit);
		Pivot->SetMobility(EComponentMobility::Movable);
		Pivot->SetRelativeLocation(B.GetCenter());
		Pivot->RegisterComponent();
		C->SetupAttachment(Pivot);
		C->SetRelativeLocation(-B.GetCenter());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->RegisterComponent();
		KitParts.Add(Pivot);
		KitParts.Add(C);
		FWheel W;
		W.Pivot = Pivot;
		W.Rest = B.GetCenter();
		W.Radius = B.GetExtent().Z * KitScale;
		W.Axle = P.Axle - MinAxle;
		Wheels.Add(W);
	}
	bArmoured = true;
	LastYaw = GetActorRotation().Yaw;
	UE_LOG(LogZS, Log, TEXT("Raid truck: the M1134, %d parts, %d wheels (radius %.0f cm), %.0f x %.0f x %.0f cm, wheelbase %.0f cm (model scale %.3f)."),
		Parts.Num(), Wheels.Num(), Wheels.Num() ? Wheels[0].Radius : 0.f, Size.X, Size.Y, Size.Z, WheelBase, KitScale);
	return true;
}

void AZSRaidTruck::UpdateWheels(float DeltaSeconds)
{
	if (!bArmoured || DeltaSeconds <= 0.f)
	{
		return;
	}
	// Rolling: the ground covered over the wheel's radius (the first wheel's: they are all one size).
	const float R = Wheels.Num() ? FMath::Max(Wheels[0].Radius, 10.f) : 45.f;
	WheelAngle = FMath::Fmod(WheelAngle + FMath::RadiansToDegrees(Speed * DeltaSeconds / R) * CVarRaidWheelSpin.GetValueOnGameThread(), 360.f);
	// Steering: what the turn rate asks of the front axle (a bicycle's geometry), eased; the second axle half as much.
	const float Yaw = GetActorRotation().Yaw;
	const float YawRate = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(LastYaw, Yaw)) / DeltaSeconds;
	LastYaw = Yaw;
	const float Want = Speed > 50.f ? FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(YawRate * WheelBase / Speed)), -26.f, 26.f) : Steer;
	Steer = FMath::FInterpTo(Steer, Want, DeltaSeconds, 4.f);
	const float Travel = FMath::Max(CVarRaidWheelTravel.GetValueOnGameThread(), 0.f);
	const FTransform KitXf = Kit->GetComponentTransform();
	for (FWheel& W : Wheels)
	{
		const float SteerHere = W.Axle == 0 ? Steer : (W.Axle == 1 ? Steer * 0.55f : 0.f);
		// The ground under this wheel: it rides up over a hump and drops into a dip, within its travel.
		const FVector RestW = KitXf.TransformPosition(W.Rest);
		const float Gap = (AZSRaidTerrain::HeightAt(RestW.X, RestW.Y) + W.Radius) - RestW.Z;
		W.Bounce = FMath::FInterpTo(W.Bounce, FMath::Clamp(Gap, -Travel, Travel), DeltaSeconds, 14.f);
		W.Pivot->SetRelativeLocation(W.Rest + FVector(0.f, 0.f, W.Bounce / FMath::Max(KitScale, 0.001f)));
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(SteerHere));
		// (A positive turn about Up x Forward carries the top of the wheel forward: a forward roll.)
		const FQuat Roll(Axle, FMath::DegreesToRadians(WheelAngle));
		W.Pivot->SetRelativeRotation(Turn * Roll);
	}
	// Dust: a burst of sand behind one of the back wheels every so often, more often the faster it goes; it hangs in
	// the air behind as a trail.
	if (WheelDust && Speed > 250.f && Wheels.Num() && CVarRaidWheelDust.GetValueOnGameThread() > 0.f)
	{
		DustTimer -= DeltaSeconds;
		if (DustTimer <= 0.f)
		{
			const float Fast = FMath::Clamp(Speed / 1600.f, 0.f, 1.f);
			DustTimer = FMath::Lerp(0.16f, 0.055f, Fast);
			int32 LastAxle = 0;
			for (const FWheel& W : Wheels) { LastAxle = FMath::Max(LastAxle, W.Axle); }
			TArray<int32, TInlineAllocator<4>> Back;
			for (int32 i = 0; i < Wheels.Num(); ++i) { if (Wheels[i].Axle >= LastAxle - 1) { Back.Add(i); } }
			const FWheel& W = Wheels[Back[DustWheel++ % Back.Num()]];
			const FVector Hub = W.Pivot->GetComponentLocation();
			const FVector At(Hub.X, Hub.Y, AZSRaidTerrain::HeightAt(Hub.X, Hub.Y) + 8.f);
			// Thrown up and back (the pack's strikes point out of the surface along their X).
			const FVector Out = (FVector::UpVector * 0.8f - GetActorForwardVector() * 0.6f).GetSafeNormal();
			const float S = CVarRaidWheelDust.GetValueOnGameThread() * FMath::Lerp(2.2f, 3.6f, Fast) * FMath::FRandRange(0.85f, 1.15f);
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), WheelDust, At, Out.Rotation(), FVector(S), true, true, ENCPoolMethod::AutoRelease);
		}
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
	LastYaw = GetActorRotation().Yaw;   // (else the first frame reads the jump to the start as a hard turn)
	Steer = 0.f;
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
	UpdateWheels(DeltaSeconds);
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
	return bArmoured || (Body && Body->GetStaticMesh() != nullptr);
}

FVector AZSRaidTruck::GetSeat(int32 Index) const
{
	if (bArmoured)
	{
		// Inside the hull, on the benches either side of the troop compartment (out of sight).
		return FVector(-Size.X * 0.08f - (Index / 2) * 70.f, (Index % 2 == 0 ? -1.f : 1.f) * Size.Y * 0.18f, Size.Z * 0.3f);
	}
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
	if (bArmoured)
	{
		HideRider(Who, true);
	}
}

void AZSRaidTruck::Unseat(ACharacter* Who, const FVector& Feet, float Yaw)
{
	if (!Who)
	{
		return;
	}
	UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	HideRider(Who, false);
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
