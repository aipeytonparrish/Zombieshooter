#include "Bunker/ZSFrontEndGameMode.h"
#include "Bunker/ZSStation.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Player/ZSPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"

static TAutoConsoleVariable<float> CVarFrontEndYaw(TEXT("zs.FrontEnd.Yaw"), 45.f,
	TEXT("Military front end: the way the menu camera looks across the staging area (degrees from north; 45 = north-east, the low sun behind the camera lighting the team and the dunes; -80 = into the dusk with the compound on the horizon). Read when the front end opens."));
static TAutoConsoleVariable<int32> CVarFrontEndSquad(TEXT("zs.FrontEnd.Squad"), 1,
	TEXT("Military front end: 1 = Mako, Brick and Doc stand behind the operator; 0 = the operator alone."));

FVector AZSFrontEndGameMode::StagingSpot()
{
	// The landing zone where Mule picks the team up: dead level, 200 m east of the compound, open to the west.
	return AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction + FVector2D(400.f, 600.f));
}

float AZSFrontEndGameMode::CameraYaw()
{
	return CVarFrontEndYaw.GetValueOnGameThread();
}

FVector AZSFrontEndGameMode::Staging(float Forward, float Right, float Up)
{
	const FVector Base = StagingSpot();
	const FVector Off = FRotator(0.f, CameraYaw(), 0.f).RotateVector(FVector(Forward, Right, 0.f));
	return AZSRaidTerrain::OnGround(Base.X + Off.X, Base.Y + Off.Y, Up);
}

AZSStation* AZSFrontEndGameMode::SpawnStation(int32 Type, const FVector& Where, float Yaw)
{
	const FTransform T(FRotator(0.f, Yaw, 0.f), Where);
	AZSStation* St = GetWorld()->SpawnActorDeferred<AZSStation>(AZSStation::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (St)
	{
		St->Type = static_cast<EZSStationType>(Type);
		St->bFieldDress = true;
		St->FinishSpawning(T);
		St->SetSignHidden(true);
	}
	return St;
}

void AZSFrontEndGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The mission's desert, sky and compound, built as the mission builds them.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Terrain = World->SpawnActor<AZSRaidTerrain>(AZSRaidTerrain::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Terrain)
	{
		Terrain->Build();
	}
	Compound = World->SpawnActor<AZSRaidCompound>(AZSRaidCompound::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Compound)
	{
		Compound->Build();
	}
	// The player stands out of the shot (hidden in the front end anyway), behind the camera.
	Start = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Staging(-1400.f, 0.f, 110.f), FRotator(0.f, CameraYaw(), 0.f), Params);

	// The locker: the operator stands at the staging area's middle; its camera is the menu's. (The station's own
	// furniture is hidden: the operator stands on the sand.) The gunsmith's bench: off to the side, looking into the
	// last of the light.
	const float Yaw = CameraYaw();
	SpawnStation(static_cast<int32>(EZSStationType::Character), Staging(0.f, 150.f, 50.f), Yaw);
	SpawnStation(static_cast<int32>(EZSStationType::Armory), Staging(-600.f, 2600.f, 50.f), Yaw - 25.f);
	UE_LOG(LogZS, Log, TEXT("Front end: the staging area at %s, looking %.0f deg."), *StagingSpot().ToCompactString(), Yaw);
}

AActor* AZSFrontEndGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	return Start ? Start.Get() : Super::ChoosePlayerStart_Implementation(Player);
}

static TAutoConsoleVariable<float> CVarFrontEndDrift(TEXT("zs.FrontEnd.Drift"), 1.f,
	TEXT("SEAL front end: the menu camera's slow handheld drift (1 = a few centimetres and under a degree, 0 = still)."));

AZSFrontEndGameMode::AZSFrontEndGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AZSFrontEndGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AZSPlayerController* PC = Cast<AZSPlayerController>(GetWorld()->GetFirstPlayerController());
	AActor* Cam = PC ? PC->FrontEndCamera.Get() : nullptr;
	if (!Cam)
	{
		return;
	}
	if (DriftCamera.Get() != Cam)
	{
		DriftCamera = Cam;   // (a new menu camera: drift about where it was put)
		DriftBase = Cam->GetActorTransform();
		// Where it stands in the staging area's frame (for placing things in the shot).
		const FVector Rel = FRotator(0.f, -CameraYaw(), 0.f).RotateVector(Cam->GetActorLocation() - StagingSpot());
		UE_LOG(LogZS, Log, TEXT("Front end: the menu camera is at F %.0f R %.0f up %.0f, turned %.0f deg, pitch %.1f."),
			Rel.X, Rel.Y, Rel.Z, FRotator::NormalizeAxis(Cam->GetActorRotation().Yaw - CameraYaw()), Cam->GetActorRotation().Pitch);
	}
	const float Amt = FMath::Clamp(CVarFrontEndDrift.GetValueOnGameThread(), 0.f, 3.f);
	const float T = static_cast<float>(FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 3600.0));
	// Slow, uneven sines (no common period to notice): sideways and up-down a few centimetres, a little in and out,
	// and the aim wandering under a degree.
	const FVector Off(FMath::Sin(T * 0.21f + 0.7f) * 3.f, FMath::Sin(T * 0.37f) * 4.f + FMath::Sin(T * 0.83f + 1.3f) * 0.8f,
		FMath::Sin(T * 0.29f + 2.1f) * 2.5f + FMath::Sin(T * 0.71f) * 0.6f);
	const FRotator Turn(FMath::Sin(T * 0.26f + 0.4f) * 0.35f, FMath::Sin(T * 0.19f + 1.1f) * 0.5f, FMath::Sin(T * 0.33f + 2.6f) * 0.25f);
	Cam->SetActorLocationAndRotation(DriftBase.TransformPosition(Off * Amt), (DriftBase.GetRotation() * (Turn * Amt).Quaternion()));
}

void AZSFrontEndGameMode::BeginPlay()
{
	if (!ZSBunkerMenus::IsMilitary())
	{
		// The zombie game's front end is wanted (zs.MilitaryFrontEnd 0): its rooftop.
		AGameModeBase::BeginPlay();
		UE_LOG(LogZS, Log, TEXT("Front end: zs.MilitaryFrontEnd is 0 - going to the rooftop."));
		FTimerHandle Go;
		GetWorldTimerManager().SetTimer(Go, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/ZS/Maps/L_Rooftop")), true, TEXT("game=Bunker"));
		}), 0.05f, false);
		return;
	}
	DressStaging();
	Wind = ZSRaidAudio::StartWindBed(this, 0.55f);   // (the menus' sounds play over it)
	Super::BeginPlay();   // (opens the main menu a moment later)
}

static TAutoConsoleVariable<int32> CVarFrontEndVehicle(TEXT("zs.FrontEnd.Vehicle"), 1,
	TEXT("SEAL front end: 1 = the armored vehicle behind the team (if imported), 0 = the pickup."));
static TAutoConsoleVariable<float> CVarFrontEndVehicleYaw(TEXT("zs.FrontEnd.VehicleYaw"), -12.f,
	TEXT("SEAL front end: the armored vehicle's turn from the camera's facing, degrees."));
static TAutoConsoleVariable<float> CVarFrontEndVehicleF(TEXT("zs.FrontEnd.VehicleF"), 2100.f,
	TEXT("SEAL front end: how far behind the operator the armored vehicle stands, cm."));
static TAutoConsoleVariable<float> CVarFrontEndVehicleR(TEXT("zs.FrontEnd.VehicleR"), -380.f,
	TEXT("SEAL front end: the armored vehicle's offset to the right of the camera line, cm."));

static TAutoConsoleVariable<float> CVarFrontEndTeamFill(TEXT("zs.FrontEnd.TeamFill"), 14.f,
	TEXT("SEAL front end: candelas of the fill light on the team behind the operator."));

static TAutoConsoleVariable<int32> CVarFrontEndSandbags(TEXT("zs.FrontEnd.Sandbags"), 1,
	TEXT("SEAL front end: the low sandbag walls either side of the team (0 = none)."));
static TAutoConsoleVariable<FString> CVarFrontEndBagTint(TEXT("zs.FrontEnd.BagTint"), TEXT("0.95,0.8,0.6"),
	TEXT("SEAL front end: the sandbags' colour over the pack's grey bags (R,G,B; 1,1,1 = the grey)."));
static TAutoConsoleVariable<FString> CVarFrontEndBagLines(TEXT("zs.FrontEnd.BagLines"), TEXT("230,210,340,460;650,-600,600,-60"),
	TEXT("SEAL front end: the sandbag walls, \"F0,R0,F1,R1;...\" in the staging area's frame (cm forward of and right of the operator; ':' and '|' work too)."));

void AZSFrontEndGameMode::DressStaging()
{
	UWorld* World = GetWorld();
	const float Yaw = CameraYaw();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// The armored vehicle (the owner's M1134, /Game/ZS_Imported/Props/M1134, Tools/Import/import_m1134.py) parked
	// side-on behind the team; without it, Mule the pickup.
	UStaticMesh* Armor = CVarFrontEndVehicle.GetValueOnGameThread() != 0
		? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Props/M1134/SM_M1134.SM_M1134")) : nullptr;
	if (Armor)
	{
		const float Turn = CVarFrontEndVehicleYaw.GetValueOnGameThread();
		if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
			FTransform(FRotator(0.f, Yaw + Turn, 0.f), Staging(CVarFrontEndVehicleF.GetValueOnGameThread(), CVarFrontEndVehicleR.GetValueOnGameThread(), 4.f)), Params))
		{
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(Armor);
			A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			UE_LOG(LogZS, Log, TEXT("Front end: the armored vehicle is parked at %s."), *A->GetActorLocation().ToCompactString());
		}
	}
	else if (AZSRaidTruck* Truck = World->SpawnActor<AZSRaidTruck>(AZSRaidTruck::StaticClass(), FTransform(FRotator(0.f, Yaw + 78.f, 0.f), Staging(1700.f, -100.f, 0.f)), Params))
	{
		if (!Truck->HasBody())
		{
			Truck->Destroy();
		}
	}

	// The team: standing easy with their rifles down, one on a knee. They are the mission's own soldiers, posed (no
	// thinking, no moving: only the hands on the gun and the breathing).
	if (CVarFrontEndSquad.GetValueOnGameThread() != 0)
	{
		struct FPose { const TCHAR* Name; int32 Body; const TCHAR* Gun; float F, R, Face; bool bKneel; };
		const FPose Poses[] = {
			{ TEXT("Mako"),  4, TEXT("AR_M4"),   420.f, -150.f, 160.f, false },
			{ TEXT("Brick"), 0, TEXT("AR_M4A1"), 300.f,  110.f, 200.f, true },
			{ TEXT("Doc"),   4, TEXT("AR_M4"),  1100.f,  260.f, 120.f, false },
		};
		for (const FPose& P : Poses)
		{
			const FVector At = Staging(P.F, P.R, 96.f);
			const FTransform T(FRotator(0.f, Yaw + P.Face, 0.f), At);
			AZSRaidSoldier* S = World->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!S)
			{
				continue;
			}
			S->Team = EZSRaidTeam::Seal;
			S->BodyIndex = P.Body;
			S->GunId = P.Gun;
			S->CallSign = FText::FromString(P.Name);
			S->FinishSpawning(T);
			S->SetRiding(true);   // (riding = posed: only the gun and the body animate)
			if (P.bKneel)
			{
				S->Crouch();
			}
		}
	}

	// Kit on the sand: ammunition cans and crates, a generator and a work light on a pole.
	auto Prop = [World, &Params, Yaw](const TCHAR* Path, float F, float R, float Turn, float Scale = 1.f, float Up = 0.f)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!Mesh)
		{
			return;
		}
		if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(0.f, Yaw + Turn, 0.f), Staging(F, R, Up), FVector(Scale)), Params))
		{
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	};
	Prop(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_556_NATO_Closed.SM_Ammobox_556_NATO_Closed"), 250.f, -170.f, 12.f);
	Prop(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_556_NATO_Closed.SM_Ammobox_556_NATO_Closed"), 270.f, -200.f, -8.f, 1.f, 24.f);
	Prop(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_762_NATO_Closed.SM_Ammobox_762_NATO_Closed"), 380.f, 220.f, 70.f);
	Prop(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_40mm_Grenade_Closed.SM_Ammobox_40mm_Grenade_Closed"), 420.f, 250.f, 30.f);
	Prop(TEXT("/Game/UndergroundBunker/Meshes/SM_Crate.SM_Crate"), 760.f, -380.f, 20.f);
	Prop(TEXT("/Game/UndergroundBunker/Meshes/SM_Crate.SM_Crate"), 820.f, -250.f, -15.f, 0.85f);
	Prop(TEXT("/Game/UndergroundBunker/Meshes/SM_Generator.SM_Generator"), 1550.f, 380.f, 60.f);
	Prop(TEXT("/Game/UndergroundBunker/Meshes/SM_Barrel.SM_Barrel"), 1450.f, 560.f, 0.f);
	Prop(TEXT("/Game/UndergroundBunker/Meshes/SM_GasTank.SM_GasTank"), 1500.f, 640.f, 40.f);

	// Low sandbag walls (the checkpoints' single bags, three courses laid in a bond, the top course ragged): they make
	// the sand a position.
	if (CVarFrontEndSandbags.GetValueOnGameThread() != 0)
	{
		TArray<UStaticMesh*> Bags;
		for (int32 i = 1; i <= 12; ++i)
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Props/Sandbags/SM_Sandbag_%02d.SM_Sandbag_%02d"), i, i), nullptr, LOAD_NoWarn | LOAD_Quiet);
			const FVector S = M ? M->GetBoundingBox().GetSize() : FVector::ZeroVector;
			if (S.Z > 20.f && S.Z < 45.f && FMath::Max(S.X, S.Y) > 70.f && FMath::Max(S.X, S.Y) < 130.f)
			{
				Bags.Add(M);
			}
		}
		// Matte desert bags: the pack's grey bags with a tan tint and no shine (its "roughness" map is a glossiness map,
		// so the bags came in looking wet; a white map is fully rough).
		UMaterialInstanceDynamic* BagPaint = nullptr;
		if (UMaterialInterface* Grey = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS_Imported/Props/Sandbags/MI_Sandbags_Grey.MI_Sandbags_Grey"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			BagPaint = UMaterialInstanceDynamic::Create(Grey, this);
			if (UTexture* Matte = LoadObject<UTexture>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				BagPaint->SetTextureParameterValue(TEXT("Roughness"), Matte);
			}
			TArray<FString> C;
			CVarFrontEndBagTint.GetValueOnGameThread().Replace(TEXT(":"), TEXT(",")).ParseIntoArray(C, TEXT(","));
			if (C.Num() == 3)
			{
				BagPaint->SetVectorParameterValue(TEXT("Tint"), FLinearColor(FCString::Atof(*C[0]), FCString::Atof(*C[1]), FCString::Atof(*C[2])));
			}
		}
		FRandomStream Rand(1840);
		int32 Laid = 0;
		// (':' and '|' as well as ',' and ';': a test's -dpcvars splits on commas.)
		TArray<FString> Lines;
		CVarFrontEndBagLines.GetValueOnGameThread().Replace(TEXT("|"), TEXT(";")).ParseIntoArray(Lines, TEXT(";"));
		for (const FString& L : Lines)
		{
			TArray<FString> N;
			L.Replace(TEXT(":"), TEXT(",")).ParseIntoArray(N, TEXT(","));
			if (N.Num() != 4 || Bags.Num() == 0)
			{
				continue;
			}
			const FVector2D A(FCString::Atof(*N[0]), FCString::Atof(*N[1])), B(FCString::Atof(*N[2]), FCString::Atof(*N[3]));
			const float Length = FVector2D::Distance(A, B);
			const FVector2D D = (B - A) / FMath::Max(1.f, Length);
			const float LineYaw = Yaw + FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
			float Z = -4.f;   // the course's height above the sand
			for (int32 Course = 0; Course < 3; ++Course)
			{
				float Cursor = Course % 2 ? 45.f : 0.f;
				float CourseH = 0.f;
				while (Cursor < Length - 40.f)
				{
					UStaticMesh* M = Bags[Rand.RandRange(0, Bags.Num() - 1)];
					const FBox MB = M->GetBoundingBox();
					const FVector Ext = MB.GetExtent();
					const float Len = 2.f * FMath::Max(Ext.X, Ext.Y);
					if (Course == 2 && Rand.FRand() < 0.15f)
					{
						Cursor += Len * 0.9f;   // a gap in the top course
						continue;
					}
					const FQuat BR = FRotator(Rand.FRandRange(-2.f, 2.f), LineYaw + (Ext.X >= Ext.Y ? 0.f : 90.f) + Rand.FRandRange(-6.f, 6.f), Rand.FRandRange(-3.f, 3.f)).Quaternion();
					const FVector2D P = A + D * FMath::Min(Cursor + Len * 0.5f, Length - Len * 0.4f);
					const FVector At = Staging(P.X, P.Y, Z);
					const FVector Pivot = At - BR.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, MB.Min.Z));
					if (AStaticMeshActor* Bag = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(BR, Pivot, FVector(Rand.FRandRange(0.95f, 1.06f))), Params))
					{
						Bag->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
						Bag->GetStaticMeshComponent()->SetStaticMesh(M);
						if (BagPaint)
						{
							for (int32 Slot = 0; Slot < M->GetStaticMaterials().Num(); ++Slot)
							{
								Bag->GetStaticMeshComponent()->SetMaterial(Slot, BagPaint);
							}
						}
						Bag->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
						++Laid;
					}
					CourseH = FMath::Max(CourseH, 2.f * Ext.Z);
					Cursor += Len * 0.92f;   // bags squash against each other
				}
				Z += CourseH * 0.8f;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Front end: %d sandbags laid in %d walls."), Laid, Lines.Num());
	}

	// Light: a warm work lamp by the truck, and a soft key on the operator from in front and to the left (local lights
	// cast no shadows in this project).
	auto Light = [World, &Params](const FVector& At, float Candelas, float Radius, const FLinearColor& Colour)
	{
		if (APointLight* L = World->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(At), Params))
		{
			UPointLightComponent* C = Cast<UPointLightComponent>(L->GetLightComponent());
			C->SetMobility(EComponentMobility::Movable);
			C->SetIntensityUnits(ELightUnits::Candelas);
			C->SetIntensity(Candelas);
			C->SetAttenuationRadius(Radius);
			C->SetLightColor(Colour);
			C->SetSourceRadius(20.f);
			C->SetCastShadows(false);
		}
	};
	Light(Staging(1450.f, 300.f, 380.f), 40.f, 1400.f, FLinearColor(1.f, 0.72f, 0.42f));
	Light(Staging(-180.f, -260.f, 230.f), 18.f, 700.f, FLinearColor(1.f, 0.86f, 0.7f));
	Light(Staging(260.f, 520.f, 200.f), 8.f, 600.f, FLinearColor(0.7f, 0.8f, 1.f));
	// A fill on the team's faces (they stand behind the operator and were in silhouette).
	Light(Staging(170.f, -40.f, 230.f), CVarFrontEndTeamFill.GetValueOnGameThread(), 650.f, FLinearColor(1.f, 0.84f, 0.66f));
	UE_LOG(LogZS, Log, TEXT("Front end: the staging area is dressed."));
}
