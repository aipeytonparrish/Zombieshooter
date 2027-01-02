#include "Bunker/ZSFrontEndGameMode.h"
#include "Bunker/ZSStation.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Components/AudioComponent.h"
#include "Core/ZSGameUserSettings.h"
#include "Raid/ZSVoices.h"
#include "UI/ZSHUD.h"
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
#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "War/ZSWarProgress.h"
#include "Weapons/ZSWeaponBase.h"
#include "Core/ZSCharacterCatalog.h"
#include "Profile/ZSProfileTypes.h"
#include "War/ZSWarLayout.h"
#include "War/ZSWarTown.h"
#include "War/ZSWarPreload.h"
#include "Profile/ZSProfileTypes.h"
#include "Player/ZSPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealGuns.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Seal/ZSSealMenus.h"
#include "Seal/ZSSealKit.h"
#include "Engine/RectLight.h"
#include "Components/RectLightComponent.h"
#include "Components/LightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

static TAutoConsoleVariable<float> CVarFrontEndYaw(TEXT("zs.FrontEnd.Yaw"), 45.f,
	TEXT("Military front end: the way the menu camera looks across the staging area (degrees from north; 45 = north-east, the low sun behind the camera lighting the team and the dunes; -80 = into the dusk with the compound on the horizon). Read when the front end opens."));
static TAutoConsoleVariable<float> CVarFrontEndWarYaw(TEXT("zs.FrontEnd.WarYaw"), 0.f,
	TEXT("1947 front end: the way the menu camera looks from the drop zone south of the old town (degrees; 0 = north, up the road to the gate and the burning town)."));
static TAutoConsoleVariable<FString> CVarFrontEndWarSpot(TEXT("zs.FrontEnd.WarSpot"), TEXT("300:0"),
	TEXT("1947 front end: where the team stands, in cm from the drop zone (X:Y, north and east)."));

// 1947 (zs.War on, in the military front end): the menu stands in the war's burning town, not the SEAL desert.
static bool IsWarFront()
{
	return ZSBunkerMenus::IsMilitary() && ZSWar::IsOn();
}

static TAutoConsoleVariable<FString> CVarFrontEndSeal(TEXT("zs.FrontEnd.Seal"), TEXT("20:-5000:3800:-24"),
	TEXT("SEAL front end: the camera's facing (degrees from north), where the operator stands (X:Y, cm: the lane in the village, the poplars and the range behind him), and his turn from facing the camera."));
static float SealFront(int32 I)
{
	TArray<FString> N;
	CVarFrontEndSeal.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	return N.IsValidIndex(I) ? FCString::Atof(*N[I]) : 0.f;
}
// The SEAL game (zs.War 0): the menu stands on the raid's own landing zone, by the helicopter.
static bool IsSealFront()
{
	return ZSBunkerMenus::IsMilitary() && !ZSWar::IsOn();
}

static TAutoConsoleVariable<int32> CVarFrontEndSquad(TEXT("zs.FrontEnd.Squad"), 1,
	TEXT("Military front end: 1 = Mako, Brick and Doc stand behind the operator; 0 = the operator alone."));

FVector AZSFrontEndGameMode::StagingSpot()
{
	if (IsWarFront())
	{
		// The drop zone south of the old town: kept clear of rubble, the gate and the smoke ahead.
		TArray<FString> N;
		CVarFrontEndWarSpot.GetValueOnGameThread().Replace(TEXT(","), TEXT(":")).ParseIntoArray(N, TEXT(":"));
		const FVector2D Off = N.Num() == 2 ? FVector2D(FCString::Atof(*N[0]), FCString::Atof(*N[1])) : FVector2D(300.f, 0.f);
		return AZSRaidTerrain::OnGround(ZSWarLayout::DropZone + Off);
	}
	if (IsSealFront())
	{
		return AZSRaidTerrain::OnGround(SealFront(1), SealFront(2));
	}
	// The landing zone where Mule picks the team up: dead level, 200 m east of the compound, open to the west.
	return AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction + FVector2D(400.f, 600.f));
}

float AZSFrontEndGameMode::CameraYaw()
{
	if (IsSealFront()) { return SealFront(0); }
	return IsWarFront() ? CVarFrontEndWarYaw.GetValueOnGameThread() : CVarFrontEndYaw.GetValueOnGameThread();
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
		if (IsSealFront())
		{
			// (The portrait has its own light: the locker's lamp stood on him like a torch.)
			TInlineComponentArray<ULightComponent*> Its(St);
			for (ULightComponent* L : Its) { L->SetVisibility(false); }
		}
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
	// The mission's ground, sky and buildings, built as the mission builds them: 1947's burning old town, or the SEAL
	// desert and compound.
	const bool bWar = IsWarFront();
	AZSRaidTerrain::SetWarTheatre(bWar);
	AZSRaidTerrain::SetSealTheatre(IsSealFront());
	AZSRaidTerrain::SetPortrait(IsSealFront());
	AZSRaidTerrain::SetWarWeather(0);   // (the hero stands in the dusk whatever the last mission was)
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Terrain = World->SpawnActor<AZSRaidTerrain>(AZSRaidTerrain::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Terrain)
	{
		Terrain->Build();
	}
	if (bWar)
	{
		if (AZSWarTown* Town = World->SpawnActor<AZSWarTown>(AZSWarTown::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			Town->Build();
		}
	}
	else if (IsSealFront())
	{
		AZSSealMap::SetPlace(0);
		if (AZSSealMap* Valley = World->SpawnActor<AZSSealMap>(AZSSealMap::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params)) { Valley->Build(); }
	}
	else
	{
		Compound = World->SpawnActor<AZSRaidCompound>(AZSRaidCompound::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Compound)
		{
			Compound->Build();
		}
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

void AZSFrontEndGameMode::ShowWarOperator(uint8 InSide, int32 Tier, FName Gun, bool bHero, FName Head, FName Chest)
{
	UWorld* World = GetWorld();
	AZSStation* Locker = nullptr;
	for (TActorIterator<AZSStation> It(World); It; ++It)
	{
		if (It->Type == EZSStationType::Character) { Locker = *It; break; }
	}
	USkeletalMeshComponent* Spot = Locker ? Locker->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	if (!World || !Spot)
	{
		return;
	}
	const EZSWarSide Side = static_cast<EZSWarSide>(InSide);
	Tier = FMath::Clamp(Tier, 1, ZSWar::MaxTier);
	const FZSWarState* WarNow = ZSWar::State(this);
	bHero = bHero && Side == EZSWarSide::US;
	const FString Key = FString::Printf(TEXT("%d/%d/%s/%d/%s/%s/%s"), InSide, Tier, *Gun.ToString(), bHero ? 1 : 0,
		*(Head.IsNone() && WarNow ? WarNow->FitHead : Head).ToString(), *(Chest.IsNone() && WarNow ? WarNow->FitChest : Chest).ToString(),
		*(bHero && WarNow ? ZSWarProgress::Finish(*WarNow, Gun.IsNone() ? ZSWar::GunFor(Side, 0) : Gun) : FName()).ToString());
	if (Operator && Key == OperatorKey)
	{
		return;
	}
	if (Operator)
	{
		Operator->Destroy();
		Operator = nullptr;
		OperatorGear.Reset();
	}
	OperatorKey = Key;
	Spot->SetHiddenInGame(true, true);
	// Where the locker's mannequin stands, facing the way it faces (a skeletal mesh looks down its +Y).
	const float Scale = bHero ? 1.f : ZSWar::ScaleFor(Side, Tier);
	const FTransform T(FRotator(0.f, Spot->GetComponentRotation().Yaw + 90.f, 0.f), Spot->GetComponentLocation() + FVector(0.f, 0.f, 96.f * Scale + 2.f));
	AZSRaidSoldier* S = World->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!S)
	{
		return;
	}
	S->Team = EZSRaidTeam::Seal;
	S->BodyIndex = bHero ? ZSCharacterCatalog::WarHeroBody : ZSWar::BodyFor(Side, Tier);
	S->GunId = Gun.IsNone() ? ZSWar::GunFor(Side, 0) : Gun;
	S->CallSign = FText::FromString(ZSWar::LeaderName(Side));
	S->BodyScale = Scale;
	S->BoltColor = ZSWar::BoltColor(Side);
	S->Toughness = ZSWar::ToughnessFor(Tier);
	S->FinishSpawning(T);
	S->SetRiding(true);   // (posed: the gun held, breathing)
	S->SetMenuPose(1, 0.f);   // (stood at ease)
	if (bHero && WarNow)
	{
		// The campaign's hero in what he has on (or what is being tried on at the market).
		ZSWarGear::Dress(S, S->GetMesh(), *WarNow, OperatorGear, Head, Chest);
		// And his gun in the finish picked for it at the gunsmith.
		const FName Fin = ZSWarProgress::Finish(*WarNow, S->GunId);
		if (AZSWeaponBase* G = S->GetGun(); G && !Fin.IsNone()) { G->ApplyCamo(Fin); }
	}
	Operator = S;
	UE_LOG(LogZS, Log, TEXT("Front end: the operator is %s tier %d with %s."), *ZSWar::SideName(Side), Tier, *S->GunId.ToString());
}

void AZSFrontEndGameMode::ShowSealOperator(const FString& Wears, FName Gun, const TArray<FName>& Parts)
{
	UWorld* World = GetWorld();
	const FString Key = TEXT("seal/") + (Wears.IsEmpty() ? ZSSealKit::Current(this).Key() : Wears) + TEXT("/") + Gun.ToString() + FString::JoinBy(Parts, TEXT(""), [](FName P) { return TEXT("+") + P.ToString(); });
	if (!World || (Operator && Key == OperatorKey)) { return; }
	for (TActorIterator<AZSStation> It(World); It; ++It)
	{
		// (The locker's own mannequin is not the man.)
		if (USkeletalMeshComponent* Spot = It->Type == EZSStationType::Character ? It->FindComponentByClass<USkeletalMeshComponent>() : nullptr) { Spot->SetHiddenInGame(true, true); }
	}
	OperatorKey = Key;
	if (Operator && Operator->Rewear(Wears))      // (the same man in other clothes or with another gun: he goes on breathing)
	{
		if (Operator->GunId != Gun || Operator->GunParts != Parts) { Operator->Rearm(Gun, Parts); }
		return;
	}
	float Phase = 0.f;
	if (Operator) { Operator->Destroy(); Operator = nullptr; }
	else { OperatorYaw = CameraYaw() + 180.f + SealFront(3); }
	const FTransform T(FRotator(0.f, OperatorYaw + OperatorTurn, 0.f), Staging(0.f, 0.f, 96.f));
	AZSRaidSoldier* S = World->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!S) { return; }
	S->Team = EZSRaidTeam::Seal;
	S->BodyIndex = ZSCharacterCatalog::KitBody;
	S->Wears = Wears;
	S->GunId = Gun;
	S->GunParts = Parts;
	S->CallSign = FText::FromString(TEXT("Kestrel One"));
	S->FinishSpawning(T);
	S->SetRiding(true);
	S->SetMenuPose(8, Phase);
	Operator = S;
}

static TAutoConsoleVariable<FString> CVarBench(TEXT("zs.FrontEnd.Bench"), TEXT("0.41:0.235:-0.02:12:-4"),
	TEXT("SEAL front end, the armoury: the gun's length as a share of the frame's width, its middle right of and above the frame's middle (shares of the width), its turn towards the lens and its tilt (degrees)."));

void AZSFrontEndGameMode::ShowBenchGun(FName Gun, const TArray<FName>& Parts)
{
	const FString Key = Gun.ToString() + FString::JoinBy(Parts, TEXT(""), [](FName P) { return TEXT("+") + P.ToString(); });
	if (Bench && Key == BenchKey) { return; }
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Gun);
	if (!E || !E->Class) { return; }
	if (Bench) { Bench->Destroy(); Bench = nullptr; }
	const FTransform T(FRotator::ZeroRotator, StagingSpot() + FVector(0.f, 0.f, 128.f));
	AZSWeaponBase* W = GetWorld()->SpawnActorDeferred<AZSWeaponBase>(E->Class, T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!W) { return; }
	W->ItemId = E->ItemId;
	W->Attachments = Parts;
	W->FinishSpawning(T);
	W->PrepareThirdPerson();
	W->SetActorEnableCollision(false);
	BenchKey = Key;
	Bench = W;
	FBox Box(ForceInit);
	TArray<UStaticMeshComponent*> All;
	W->GetComponents<UStaticMeshComponent>(All);
	for (const UStaticMeshComponent* C : All)
	{
		if (C->IsVisible() && C->GetStaticMesh()) { Box += C->GetStaticMesh()->GetBoundingBox().TransformBy(C->GetComponentTransform().GetRelativeTransform(W->GetActorTransform())); }
	}
	BenchMiddle = Box.IsValid ? Box.GetCenter() : FVector::ZeroVector;
	// (The same scale for every rifle would make the little one a toy: half way between true size and filling its place.)
	BenchLong = Box.IsValid ? FMath::Clamp(Box.GetSize().X, 18.f, 130.f) : 90.f;
	for (AActor* A : { static_cast<AActor*>(W) }) { A->SetActorHiddenInGame(!bBench); }
	PlaceBench(0.f);
}

void AZSFrontEndGameMode::PlaceBench(float DeltaSeconds)
{
	if (!Bench || !bBench) { return; }
	TArray<FString> N;
	CVarBench.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	auto V = [&N](int32 I, float D) { return N.IsValidIndex(I) ? FCString::Atof(*N[I]) : D; };
	const float Wide = 2.f * FMath::Tan(FMath::DegreesToRadians(ShotTo.Fov * 0.5f)), Yaw = CameraYaw();
	const float Away = FMath::Clamp(FMath::Lerp(BenchLong, 95.f, 0.3f) / (FMath::Max(V(0, 0.44f), 0.1f) * Wide), 60.f, 420.f);
	const FRotator Look(ShotTo.Look);
	const FVector Middle = ShotTo.At + Look.RotateVector(FVector(Away, V(1, 0.22f) * Wide * Away, V(2, 0.f) * Wide * Away));
	const float T = static_cast<float>(FMath::Fmod(GetWorld()->GetTimeSeconds(), 3600.0));
	// (Its right side to the lens, the muzzle to the right; it turns with the drag, and breathes a little so the light runs along it.)
	const FQuat Q = FRotator(V(4, -4.f) * 0.f, Yaw + 90.f + V(3, 14.f) + OperatorTurn + FMath::Sin(T * 0.45f) * 2.5f, 0.f).Quaternion() * FRotator(V(4, -4.f), 0.f, 0.f).Quaternion();
	Bench->SetActorLocationAndRotation(Middle - Q.RotateVector(BenchMiddle), Q);
	ShotTo.Focus = Away;
	if (Lamps.Num() > 1)
	{
		const FVector At[] = { Middle + Look.RotateVector(FVector(-110.f, -90.f, 150.f)), Middle + Look.RotateVector(FVector(120.f, 60.f, 110.f)) };
		for (int32 i = 0; i < 2; ++i)
		{
			if (URectLightComponent* C = Lamps[i] ? Cast<URectLightComponent>(Lamps[i]->GetLightComponent()) : nullptr)
			{
				Lamps[i]->SetActorLocationAndRotation(At[i], (Middle - At[i]).Rotation());
				C->SetIntensity(i == 0 ? 5.f : 5.f);
				C->SetSourceWidth(i == 0 ? 130.f : 90.f);
				C->SetSourceHeight(i == 0 ? 60.f : 30.f);
				C->SetLightColor(i == 0 ? FLinearColor(1.f, 0.97f, 0.93f) : FLinearColor(1.f, 0.88f, 0.72f));
			}
		}
		LampsWere.Reset();
	}
}

static TAutoConsoleVariable<FString> CVarFrontEndCam(TEXT("zs.FrontEnd.Cam"), TEXT("345:-62:135:37:0.6:2.4"),
	TEXT("SEAL front end: the portrait's camera: cm in front of him, cm to the right of him (negative: he stands right of the middle), cm up, field of view, pitch, f-stop."));
static TAutoConsoleVariable<FString> CVarFrontEndKey(TEXT("zs.FrontEnd.Key"), TEXT("-230:-200:220:2.3:38:0.97:0.93:1.7"),
	TEXT("SEAL front end: the key light on his face: F:R:U from his feet (F negative = towards the camera), candelas, source radius, then its colour's green and blue against red... and the rim's strength against the key."));

AZSFrontEndGameMode::FShot AZSFrontEndGameMode::MakeShot(FName Name) const
{
	TArray<FString> N;
	CVarFrontEndCam.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
	auto V = [&N](int32 I, float D) { return N.IsValidIndex(I) ? FCString::Atof(*N[I]) : D; };
	float Dist = V(0, 330.f), Right = V(1, -60.f), Up = V(2, 128.f), Fov = V(3, 37.f), Pitch = V(4, 1.f), Stop = V(5, 2.4f);
	// (The wardrobe's close-ups: the piece in the clear right half of the frame. cm away, right, up, field of view, pitch, f-stop.)
	struct FClose { const TCHAR* Name; float D, R, U, F, P, S; };
	static const FClose Close[] = { { TEXT("KIT"), 485.f, -90.f, 108.f, 44.f, -0.3f, 3.2f }, { TEXT("FACE"), 165.f, -24.f, 168.f, 34.f, 0.f, 4.f }, { TEXT("HEAD"), 175.f, -26.f, 172.f, 36.f, -1.f, 4.f }, { TEXT("NVG"), 165.f, -24.f, 174.f, 34.f, -1.f, 4.f },
		{ TEXT("EARS"), 165.f, -24.f, 170.f, 34.f, -1.f, 4.f }, { TEXT("EYES"), 160.f, -23.f, 168.f, 33.f, 0.f, 4.f }, { TEXT("NECK"), 175.f, -26.f, 160.f, 36.f, 0.f, 4.f }, { TEXT("TOP"), 260.f, -44.f, 134.f, 40.f, -1.f, 3.5f }, { TEXT("VEST"), 230.f, -38.f, 134.f, 40.f, -2.f, 3.5f },
		{ TEXT("PACK"), 270.f, -46.f, 134.f, 40.f, -2.f, 3.5f }, { TEXT("BELT"), 220.f, -38.f, 106.f, 38.f, -2.f, 3.5f }, { TEXT("HOLSTER"), 220.f, -38.f, 92.f, 38.f, -2.f, 3.5f }, { TEXT("LEGS"), 300.f, -52.f, 70.f, 40.f, -2.f, 3.5f }, { TEXT("HANDS"), 200.f, -34.f, 116.f, 36.f, -3.f, 3.5f },
		{ TEXT("FEET"), 210.f, -38.f, 44.f, 38.f, -9.f, 3.5f }, { TEXT("GUN"), 345.f, -62.f, 135.f, 37.f, 0.6f, 5.6f } };
	for (const FClose& C : Close) { if (Name == C.Name) { Dist = C.D; Right = C.R; Up = C.U; Fov = C.F; Pitch = C.P; Stop = C.S; } }
	const float Yaw = CameraYaw();
	FShot S;
	S.At = StagingSpot() + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(-Dist, Right, 0.f)) + FVector(0.f, 0.f, Up);
	S.Look = FRotator(Pitch, Yaw, 0.f);
	S.Fov = Fov;
	S.Focus = Dist - 12.f;
	S.Stop = Stop;
	return S;
}

void AZSFrontEndGameMode::SetShot(FName Name, bool bCut)
{
	if (bShotSet && Name == ShotName && !bCut) { return; }
	ShotName = Name;
	ShotTo = MakeShot(Name);
	ShotFrom = bShotSet && !bCut ? ShotNow : ShotTo;
	ShotAlpha = bShotSet && !bCut ? 0.f : 1.f;
	bShotSet = true;
	// (The piece on his back or his right thigh: he turns to show it.)
	OperatorTurnTo = Name == TEXT("PACK") ? 165.f : Name == TEXT("HOLSTER") ? -38.f : Name == TEXT("EARS") ? -40.f : 0.f;
	const bool bNow = Name == TEXT("GUN");
	if (bNow != bBench) { ShotAlpha = 1.f; OperatorTurn = OperatorTurnTo; LampsWere.Reset(); }      // (a cut: he is gone and the gun is there)
	bBench = bNow;
	if (Bench) { Bench->SetActorHiddenInGame(!bBench); }
	if (Operator)
	{
		TArray<AActor*> Held;
		Operator->GetAttachedActors(Held, true, true);
		Held.Add(Operator);
		if (Operator->GetGun()) { Held.AddUnique(Operator->GetGun()); }
		for (AActor* A : Held) { A->SetActorHiddenInGame(bBench); }
	}
	PlaceBench(0.f);
}

void AZSFrontEndGameMode::PlaceLamps()
{
	const FString Now = CVarFrontEndKey.GetValueOnGameThread();
	if (Now == LampsWere) { return; }
	LampsWere = Now;
	TArray<FString> N;
	Now.ParseIntoArray(N, TEXT(":"));
	auto V = [&N](int32 I, float D) { return N.IsValidIndex(I) ? FCString::Atof(*N[I]) : D; };
	const FVector Chest = Staging(0.f, 0.f, 140.f);
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		ARectLight* L = Lamps[i];
		URectLightComponent* C = L ? Cast<URectLightComponent>(L->GetLightComponent()) : nullptr;
		if (!C) { continue; }
		const FVector At = i == 0 ? Staging(V(0, -230.f), V(1, -230.f), V(2, 235.f)) : Staging(170.f, 190.f, 240.f);      // (the second: the sun's edge, carried round to the lens's side)
		const float Width = i == 0 ? V(4, 34.f) * 2.f : 40.f;
		L->SetActorLocationAndRotation(At, (Chest - At).Rotation());
		C->SetIntensity(V(3, 4.f) * (i == 0 ? 1.f : V(7, 1.6f)));
		C->SetSourceWidth(Width);
		C->SetSourceHeight(Width * 1.3f);
		C->SetLightColor(i == 0 ? FLinearColor(1.f, V(5, 0.92f), V(6, 0.8f)) : FLinearColor(1.f, 0.80f, 0.58f));
	}
}

void AZSFrontEndGameMode::DressSealStaging()
{
	// He stands alone: a portrait. The low sun behind his shoulder draws his edge; one big soft light is on his face, as
	// a photographer would hold it; the village lane and the range lie out of focus behind him.
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < 2; ++i)
	{
		ARectLight* L = World->SpawnActor<ARectLight>(ARectLight::StaticClass(), FTransform(Staging(0.f, 0.f, 300.f)), Params);
		URectLightComponent* C = L ? Cast<URectLightComponent>(L->GetLightComponent()) : nullptr;
		if (!C) { continue; }
		C->SetMobility(EComponentMobility::Movable);
		C->SetIntensityUnits(ELightUnits::Candelas);
		C->SetAttenuationRadius(700.f);
		C->SetCastShadows(true);
		C->SetSpecularScale(0.6f);
		C->SetVolumetricScatteringIntensity(0.f);
		Lamps.Add(L);
	}
	PlaceLamps();
	ShowSealOperator(FString(), ZSSealGuns::Primary(this), ZSSealGuns::Fitted(this, ZSSealGuns::Primary(this)));
	SetShot(TEXT("MAIN"), true);
	UE_LOG(LogZS, Log, TEXT("Front end: Kestrel One stands in the village."));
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
	if (Score && !bScoreOut)
	{
		const AZSHUD* Screen = PC ? PC->GetHUD<AZSHUD>() : nullptr;
		if (Screen && Screen->IsDeploying()) { bScoreOut = true; Score->FadeOut(2.5f, 0.f); }
		else { Score->SetVolumeMultiplier(FMath::Clamp(UZSGameUserSettings::Get()->MusicVolume, 0.001f, 1.f)); }
	}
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
	if (bShotSet)
	{
		if (!bBench) { PlaceLamps(); }
		// The shot: eased from one to the next over a second, the lens and the focus with it. (Tests move the camera by its CVar: read again.)
		ShotTo = MakeShot(ShotName);
		PlaceBench(DeltaSeconds);
		ShotAlpha = FMath::Min(1.f, ShotAlpha + DeltaSeconds / 0.9f);
		const float A = ShotAlpha * ShotAlpha * ShotAlpha * (ShotAlpha * (6.f * ShotAlpha - 15.f) + 10.f);
		ShotNow.At = FMath::Lerp(ShotFrom.At, ShotTo.At, A);
		ShotNow.Look = FRotator(FMath::Lerp(ShotFrom.Look.Pitch, ShotTo.Look.Pitch, A), ShotTo.Look.Yaw, 0.f);
		ShotNow.Fov = FMath::Lerp(ShotFrom.Fov, ShotTo.Fov, A);
		ShotNow.Focus = FMath::Lerp(ShotFrom.Focus, ShotTo.Focus, A);
		ShotNow.Stop = FMath::Lerp(ShotFrom.Stop, ShotTo.Stop, A);
		DriftBase = FTransform(ShotNow.Look, ShotNow.At);
		if (const ACameraActor* CA = Cast<ACameraActor>(Cam))
		{
			UCameraComponent* C = CA->GetCameraComponent();
			C->SetFieldOfView(ShotNow.Fov);
			C->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
			C->PostProcessSettings.DepthOfFieldFocalDistance = ShotNow.Focus;
			C->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
			C->PostProcessSettings.DepthOfFieldFstop = ShotNow.Stop;
			C->PostProcessSettings.bOverride_DepthOfFieldSensorWidth = true;
			C->PostProcessSettings.DepthOfFieldSensorWidth = 36.f;
		}
		OperatorTurn = FMath::FInterpTo(OperatorTurn, OperatorTurnTo, DeltaSeconds, 4.f);
		if (Operator) { Operator->SetActorRotation(FRotator(0.f, OperatorYaw + OperatorTurn, 0.f)); }
	}
	const float Amt = (bShotSet ? 0.5f : 1.f) * FMath::Clamp(CVarFrontEndDrift.GetValueOnGameThread(), 0.f, 3.f);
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
	if (IsSealFront()) { DressSealStaging(); } else { DressStaging(); }
	// (Round 10: a quiet piece over the wind. The drone made in code steps back for it: two low notes side by side growl.)
	const float Tune = FMath::Clamp(UZSGameUserSettings::Get()->MusicVolume, 0.f, 1.f);
	if (USoundBase* Piece = IsSealFront() ? UZSVoices::Sound(TEXT("ZS_MenuMusicLoop"), TEXT("/Game/ZS/Audio/UI")) : nullptr)
	{
		Score = UGameplayStatics::CreateSound2D(this, Piece, FMath::Max(Tune, 0.001f), 1.f, 0.f, nullptr, false, false);
		if (Score) { Score->FadeIn(5.f); }
	}
	UE_LOG(LogZS, Log, TEXT("Front end: the music is %s, at %.2f."), Score ? TEXT("playing") : TEXT("not there"), Tune);
	Wind = ZSRaidAudio::StartWindBed(this, 0.55f, Score && Tune > 0.02f ? 0.f : 1.f);   // (the menus' sounds play over it)
	Super::BeginPlay();   // (opens the main menu a moment later)
	// (The next mission's files, read while the menu is up.)
	if (UZSWarFilesSubsystem* Files = AZSRaidTerrain::IsWarTheatre() && GetGameInstance() ? GetGameInstance()->GetSubsystem<UZSWarFilesSubsystem>() : nullptr)
	{
		Files->ReadInMenu(int32(ZSWarCampaign::MissionKind(this)));
	}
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

// The team on the staging ground: who stands where (Staging's forward and right, cm), facing which way.
struct FZSSquadPose { const TCHAR* Name; int32 Body; const TCHAR* Gun; float F, R, Face; bool bKneel; };
static const FZSSquadPose GSquadPoses[] = {
	{ TEXT("Mako"),  4, TEXT("AR_M4"),   420.f, -150.f, 160.f, false },
	{ TEXT("Brick"), 0, TEXT("AR_M4A1"), 300.f,  110.f, 200.f, true },
	{ TEXT("Doc"),   4, TEXT("AR_M4"),  1100.f,  260.f, 120.f, false },
};
static constexpr int32 GSquadCount = UE_ARRAY_COUNT(GSquadPoses);

AZSRaidSoldier* AZSFrontEndGameMode::SpawnSquadMan(int32 Slot)
{
	UWorld* World = GetWorld();
	if (!World || Slot < 0 || Slot >= GSquadCount)
	{
		return nullptr;
	}
	const FZSSquadPose& P = GSquadPoses[Slot];
	const FVector At = Staging(P.F, P.R, 96.f);
	const FTransform T(FRotator(0.f, CameraYaw() + P.Face, 0.f), At);
	AZSRaidSoldier* S = World->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!S)
	{
		return nullptr;
	}
	S->Team = EZSRaidTeam::Seal;
	S->BodyIndex = P.Body;
	S->GunId = P.Gun;
	S->CallSign = FText::FromString(P.Name);
	int32 Tier = 0;
	if (IsWarFront())
	{
		// 1947: your three men at their tiers with their side's guns (before a side is chosen, a soldier of each).
		const FZSWarState* War = ZSWar::State(this);
		EZSWarSide Of = War && War->Side != 0 ? static_cast<EZSWarSide>(War->Side) : EZSWarSide::US;
		Tier = War ? ZSWar::RosterTier(*War, Slot) : 1;
		if (!War || War->Side == 0)
		{
			static const int32 Tiers[] = { 4, 2, 4 };
			Of = Slot == 2 ? EZSWarSide::Reich : EZSWarSide::US;
			Tier = Tiers[Slot];
		}
		S->BodyIndex = ZSWar::BodyFor(Of, Tier);
		S->GunId = ZSWar::GunFor(Of, Slot);
		S->CallSign = FText::FromString(ZSWar::MateName(Of, Slot));
		S->BodyScale = ZSWar::ScaleFor(Of, Tier);
		S->BoltColor = ZSWar::BoltColor(Of);
		S->Toughness = ZSWar::ToughnessFor(Tier);
		S->SetActorLocation(At + FVector(0.f, 0.f, 96.f * (S->BodyScale - 1.f)));
	}
	S->FinishSpawning(T);
	S->SetRiding(true);   // (riding = posed: only the gun and the body animate)
	// Waiting easy: one sat on a crate, one down on a knee, one stood on his other leg (each at his own point in the
	// breathing loop).
	static const int32 MenuPoses[] = { 3, 4, 2 };
	static const float Phases[] = { 2.1f, 4.3f, 5.7f };
	S->SetMenuPose(MenuPoses[Slot], Phases[Slot]);
	if (Posed.Num() < GSquadCount) { Posed.SetNum(GSquadCount); PosedTier.SetNum(GSquadCount); }
	Posed[Slot] = S;
	PosedTier[Slot] = Tier;
	return S;
}

void AZSFrontEndGameMode::RefreshWarSquad()
{
	// After a tier-up at the market: the man stood on the sand is put back in his new body (in the same place and
	// pose; his seat stays where it is). The others are left as they are.
	const FZSWarState* War = IsWarFront() ? ZSWar::State(this) : nullptr;
	if (!War || War->Side == 0)
	{
		return;
	}
	for (int32 Slot = 0; Slot < Posed.Num(); ++Slot)
	{
		if (!Posed[Slot] || PosedTier[Slot] == ZSWar::RosterTier(*War, Slot))
		{
			continue;
		}
		Posed[Slot]->Destroy();
		Posed[Slot] = nullptr;
		SpawnSquadMan(Slot);
		UE_LOG(LogZS, Log, TEXT("Front end: squad man %d re-dressed at tier %d."), Slot, PosedTier[Slot]);
	}
}

void AZSFrontEndGameMode::DressStaging()
{
	UWorld* World = GetWorld();
	const float Yaw = CameraYaw();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// The armored vehicle (the owner's M1134, /Game/ZS_Imported/Props/M1134, Tools/Import/import_m1134.py) parked
	// side-on behind the team; without it, Mule the pickup.
	const bool bWar = IsWarFront();
	UStaticMesh* Armor = bWar ? nullptr : CVarFrontEndVehicle.GetValueOnGameThread() != 0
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
	else if (AZSRaidTruck* Truck = bWar ? nullptr : World->SpawnActor<AZSRaidTruck>(AZSRaidTruck::StaticClass(), FTransform(FRotator(0.f, Yaw + 78.f, 0.f), Staging(1700.f, -100.f, 0.f)), Params))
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
		for (int32 Slot = 0; Slot < GSquadCount; ++Slot)
		{
			const FZSSquadPose& P = GSquadPoses[Slot];
			const FVector At = Staging(P.F, P.R, 96.f);
			AZSRaidSoldier* S = SpawnSquadMan(Slot);
			if (!S)
			{
				continue;
			}
			static const int32 MenuPoses[] = { 3, 4, 2 };
			// (A seat only under a man who will sit on it: the sitting clip imported, and a gun for him to hold - without
			// one the pose is never put on and he stands.)
			if (MenuPoses[Slot] == 3 && S->GetGun()
				&& LoadObject<UObject>(nullptr, TEXT("/Game/ZS_Imported/Animations/Menu/A_ZS_Menu_Sit.A_ZS_Menu_Sit"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				// What he sits on: the period's wooden crate (or ammunition box) that comes nearest a 44 cm seat, squared
				// to 44 cm high and no more than 56 cm across, under his hips.
				UStaticMesh* Crate = nullptr;
				float Best = 1.e9f;
				for (const TCHAR* Name : { TEXT("CratesA"), TEXT("CratesB"), TEXT("CratesC"), TEXT("CratesD"), TEXT("CratesE"), TEXT("CratesF"),
					TEXT("AmmoBoxA"), TEXT("AmmoBoxB"), TEXT("AmmoBoxC"), TEXT("AmmoBoxD"), TEXT("AmmoBoxE") })
				{
					const FString Path = FString::Printf(TEXT("/Game/worldwartwo/Geometries/KB3D_WWT_BldgLgBrokenChurch_A_%s.KB3D_WWT_BldgLgBrokenChurch_A_%s"), Name, Name);
					UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
					const FVector Sz = M ? M->GetBoundingBox().GetSize() : FVector::ZeroVector;
					if (Sz.Z < 15.f || FMath::Max(Sz.X, Sz.Y) > 160.f)
					{
						continue;
					}
					const float Miss = FMath::Abs(Sz.Z - 44.f) + FMath::Abs(FMath::Max(Sz.X, Sz.Y) - 55.f) * 0.5f;
					if (Miss < Best) { Best = Miss; Crate = M; }
				}
				if (!Crate) { Crate = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/UndergroundBunker/Meshes/SM_Crate.SM_Crate"), nullptr, LOAD_NoWarn | LOAD_Quiet); }
				if (Crate)
				{
					const FBox B = Crate->GetBoundingBox();
					const float ScZ = 44.f / FMath::Max(1.f, B.GetSize().Z);
					const float ScXY = FMath::Min(ScZ, 56.f / FMath::Max(1.f, FMath::Max(B.GetSize().X, B.GetSize().Y)));
					const FVector Sc(ScXY, ScXY, ScZ);
					const FRotator SeatRot(0.f, Yaw + P.Face + 8.f, 0.f);
					const FVector Seat = AZSRaidTerrain::OnGround(At.X, At.Y) - FRotator(0.f, Yaw + P.Face, 0.f).Vector() * 4.f;
					UE_LOG(LogZS, Log, TEXT("Front end: the seat is %s (%s cm, scaled %.2f / %.2f)."), *Crate->GetName(), *B.GetSize().ToCompactString(), ScXY, ScZ);
					if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
						FTransform(SeatRot, Seat - SeatRot.RotateVector(FVector(B.GetCenter().X, B.GetCenter().Y, B.Min.Z) * Sc), Sc), Params))
					{
						A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
						A->GetStaticMeshComponent()->SetStaticMesh(Crate);
						A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					}
				}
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
			(bWar ? FString(TEXT("0.62,0.6,0.55")) : CVarFrontEndBagTint.GetValueOnGameThread()).Replace(TEXT(":"), TEXT(",")).ParseIntoArray(C, TEXT(","));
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
