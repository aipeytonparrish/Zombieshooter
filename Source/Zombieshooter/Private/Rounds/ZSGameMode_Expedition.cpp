#include "Rounds/ZSGameMode_Expedition.h"
#include "World/ZSKitInstances.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Rounds/ZSRoundManagerComponent.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Player/ZSPlayerCharacter.h"
#include "World/ZSExfilPoint.h"
#include "World/ZSLootItem.h"
#include "World/ZSAmmoCrate.h"
#include "World/ZSFireSpot.h"
#include "World/ZSExfilTower.h"
#include "Engine/SceneCapture2D.h"
#include "World/ZSLootCrate.h"
#include "World/ZSLootHouse.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Combat/ZSBloodSubsystem.h"
#include "World/ZSSmokeColumn.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ZSValuableCatalog.h"
#include "UI/ZSHUD.h"
#include "Zombies/ZSZombieBase.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Engine/CollisionProfile.h"
#include "Core/ZSLevelCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Movement/ZSMovementComponent.h"
#include "TimerManager.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/DecalActor.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Zombieshooter.h"

AZSGameMode_Expedition::AZSGameMode_Expedition()
{
	RoundManager->bOpenWorld = true;
	// No dropped power-ups or weapon loot from kills here beyond the usual rare drops; the city is the loot.
}

float AZSGameMode_Expedition::AreaInset(float Want) const
{
	// A margin in from the area's edge, never more than a fifth of its narrow side (small maps).
	return FMath::Min(Want, 0.2f * FMath::Min(OperationMax.X - OperationMin.X, OperationMax.Y - OperationMin.Y));
}

bool AZSGameMode_Expedition::IsInOperationArea(const FVector& Location) const
{
	return Location.X >= OperationMin.X && Location.X <= OperationMax.X && Location.Y >= OperationMin.Y && Location.Y <= OperationMax.Y;
}

void AZSGameMode_Expedition::BeginPlay()
{
	Super::BeginPlay();
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	FRotator StartRotation = FRotator::ZeroRotator;
	// Each operation's map says who it is on its PlayerStart: tags "ZSOpName=...", "ZSOpRegion=..." and "ZSAreaFromNav"
	// (the play area is then the map's NavMeshBoundsVolume, not Dead City's defaults).
	FText OpName = NSLOCTEXT("ZS", "OpDeadCity", "OPERATION DEAD CITY");
	FText OpRegion = NSLOCTEXT("ZS", "OpAshford", "ASHFORD");
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			const FString T = Tag.ToString();
			// Upper-cased: FName text does not reliably keep its letter case.
			if (T.StartsWith(TEXT("ZSOpName="))) { OpName = FText::FromString(T.Mid(9).ToUpper()); }
			else if (T.StartsWith(TEXT("ZSOpRegion="))) { OpRegion = FText::FromString(T.Mid(11).ToUpper()); }
			else if (T == TEXT("ZSAreaFromNav"))
			{
				// Every bounds volume together; with none, a 400 m square round the start (and say so).
				FBox All(ForceInit);
				for (TActorIterator<ANavMeshBoundsVolume> V(GetWorld()); V; ++V)
				{
					All += V->GetComponentsBoundingBox(true);
				}
				if (All.IsValid)
				{
					OperationMin = FVector2D(All.Min.X + 500.f, All.Min.Y + 500.f);
					OperationMax = FVector2D(All.Max.X - 500.f, All.Max.Y - 500.f);
					UE_LOG(LogZS, Log, TEXT("Expedition: play area from the NavMesh bounds %s - %s"), *OperationMin.ToString(), *OperationMax.ToString());
				}
				else
				{
					const FVector S = It->GetActorLocation();
					OperationMin = FVector2D(S.X - 20000.f, S.Y - 20000.f);
					OperationMax = FVector2D(S.X + 20000.f, S.Y + 20000.f);
					UE_LOG(LogZS, Warning, TEXT("Expedition: ZSAreaFromNav but no NavMeshBoundsVolume - a 400 m square round the start"));
				}
			}
		}
		break;
	}
	// The LZ is the level's PlayerStart (where the helicopter put us down).
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		LZ = It->GetActorLocation() - FVector(0.f, 0.f, 90.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLZGround), false);
		if (GetWorld()->LineTraceSingleByChannel(Hit, LZ + FVector(0.f, 0.f, 300.f), LZ - FVector(0.f, 0.f, 2000.f), ECC_Visibility, Params))
		{
			LZ = Hit.ImpactPoint;
		}
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		StartRotation = FRotator(0.f, It->GetActorRotation().Yaw, 0.f);
		// The exfil building behind the drop point: the helicopter puts us on its roof, the radio is up there, and the
		// exfil is held there (two ramps up, two choke points). Without the kit: the radio in the field, as before.
		BuildTower(LZ, StartRotation);
		if (Tower)
		{
			LZ = Tower->RoofPoint(0.f, 0.f);
			ExfilPoint = GetWorld()->SpawnActor<AZSExfilPoint>(AZSExfilPoint::StaticClass(), Tower->RoofPoint(-420.f, 0.f), StartRotation, SP);
		}
		else
		{
			// Behind the start, so the player looks out over the city and the radio is at their back.
			const FVector Back = -It->GetActorRotation().Vector().GetSafeNormal2D();
			ExfilPoint = GetWorld()->SpawnActor<AZSExfilPoint>(AZSExfilPoint::StaticClass(), LZ + Back * 200.f, StartRotation, SP);
		}
		break;
	}
	if (GS)
	{
		GS->bExpedition = true;
		GS->WinRound = 0;   // no boss round in the open world
		GS->KillTarget = KillTarget;
		GS->ValueTarget = ValueTarget;
		GS->ExfilHold = ExfilHold;
		GS->LZ = LZ;
		GS->bLZOnRoof = Tower != nullptr;
		GS->ExfilRadio = ExfilPoint ? ExfilPoint->GetActorLocation() : LZ;
		GS->OperationName = OpName;
		GS->OperationRegion = OpRegion;
		const FString MapPackage = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
		if (const ZSLevelCatalog::FEntry* Op = ZSLevelCatalog::FindByMap(MapPackage))
		{
			GS->LootScale = Op->LootScale;
			GS->StartThreat = Op->StartThreat;
			GS->LootRegion = Op->LootRegion;
			// Richer loot raises the value goal with it, so the loot route stays as hard as the kill route.
			ValueTarget = ZSLevelCatalog::ScaledValueTarget(ValueTarget, Op->LootScale);
			GS->ValueTarget = ValueTarget;
		}
		else
		{
			UE_LOG(LogZS, Warning, TEXT("Expedition: %s is not in the level catalog - default loot and threat"), *MapPackage);
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: LZ at %s, kill %d or recover $%d, hold %.0f s, loot x%.2f, threat from %d"), *LZ.ToCompactString(), KillTarget, ValueTarget, ExfilHold,
		GS ? GS->LootScale : 1.f, GS ? GS->StartThreat : 1);
	// The map's own added streets (AZSKitInstances, e.g. Dead City's city fill) must stand before anything is placed by
	// traces, whichever actor begins play first.
	for (TActorIterator<AZSKitInstances> It(GetWorld()); It; ++It)
	{
		It->EnsureBuilt();
	}
	SpawnEdgeFence();
	SpawnHouses();   // first: the street loot then can't land inside their walls
	SpawnWrecks();   // then the wrecks: loot is left against them, fires burn in them
	SpawnStreetClutter();
	SpawnCheckpoints();
	SpawnTraffic();
	SpawnStreetLitter();
	SpawnValuables();
	SpawnSupplyCaches(StartRotation);
	SpawnLootCrates();
	SpawnFires();
	// The map: once the city has streamed in, then again when its textures are sharp (under the insertion card).
	GetWorldTimerManager().SetTimer(MapTimer, this, &AZSGameMode_Expedition::CaptureMap, 1.5f, false);
	// Once the NavMesh round the roof has built: can the infected walk up both ramps? (Logged: the hold is only a
	// fight if they can.)
	if (Tower)
	{
		FTimerHandle RampCheck;
		GetWorldTimerManager().SetTimer(RampCheck, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
			FNavLocation Roof;
			if (!Tower || !Data || !Nav->ProjectPointToNavigation(Tower->RoofPoint(0.f, 0.f), Roof, FVector(200.f, 200.f, 150.f)))
			{
				UE_LOG(LogZS, Warning, TEXT("Exfil tower: no NavMesh on the roof"));
				return;
			}
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				FNavLocation Foot;
				const FVector Out = Tower->RampFoot(Side) + Tower->GetActorForwardVector() * 300.f;
				const bool bFoot = Nav->ProjectPointToNavigation(Out, Foot, FVector(200.f, 200.f, 300.f));
				FPathFindingQuery Query(this, *Data, bFoot ? Foot.Location : Out, Roof.Location);
				Query.SetAllowPartialPaths(false);
				if (bFoot && Nav->TestPathSync(Query))
				{
					UE_LOG(LogZS, Log, TEXT("Exfil tower: ramp %s walkable to the roof"), Side < 0 ? TEXT("left") : TEXT("right"));
				}
				else
				{
					UE_LOG(LogZS, Warning, TEXT("Exfil tower: ramp %s NOT walkable to the roof"), Side < 0 ? TEXT("left") : TEXT("right"));
				}
			}
		}), 9.f, false);
	}
	// After the player has spawned and possessed.
	FTimerHandle Intro;
	GetWorldTimerManager().SetTimer(Intro, FTimerDelegate::CreateWeakLambda(this, [this]() { BeginInsertion(); }), 0.1f, false);
}

bool AZSGameMode_Expedition::FindStreetSpot(FRandomStream& Rand, float OpenChance, FVector& OutSpot, FVector& OutWallDir) const
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSValuableSpot), false);
	OutWallDir = FVector::ZeroVector;
	{
		const float In = AreaInset(1500.f);
		const FVector2D XY(Rand.FRandRange(OperationMin.X + In, OperationMax.X - In), Rand.FRandRange(OperationMin.Y + In, OperationMax.Y - In));
		FHitResult Down;
		if (!World->LineTraceSingleByChannel(Down, FVector(XY, 30000.f), FVector(XY, -30000.f), ECC_Visibility, Params))
		{
			return false;
		}
		// Flat ground at street level: open ground (any low height), or a road / rubble slab on the valley floor.
		// Not a roof or a hilltop.
		// Mostly on hard ground (roads, pavements, rubble, floors): the open ground is grassy and hides small things.
		const bool bGround = Down.GetActor() && Down.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape"));
		if (Down.ImpactNormal.Z < 0.85f || Down.ImpactPoint.Z > 900.f || (!bGround && Down.ImpactPoint.Z > 260.f)
			|| FVector::Dist2D(Down.ImpactPoint, LZ) < 1500.f || (bGround && Rand.FRand() > 0.15f)
			|| (Down.GetActor() && (Down.GetActor()->ActorHasTag(TEXT("ZSTraffic")) || Down.GetActor()->ActorHasTag(TEXT("ZSStreetHeaps")))))   // not on a car or a heap
		{
			return false;
		}
		// Not on a stash house's roof, inside it, or on its porch (the houses are placed first).
		for (const TWeakObjectPtr<AZSLootHouse>& H : Houses)
		{
			if (!H.IsValid()) { continue; }
			const FVector L = H->GetActorTransform().InverseTransformPosition(Down.ImpactPoint);
			if (FMath::Abs(L.Y) < AZSLootHouse::HalfY + 150.f && L.X > -AZSLootHouse::HalfX - 150.f && L.X < AZSLootHouse::HalfX + 450.f)
			{
				return false;
			}
		}
		FVector Spot = Down.ImpactPoint;
		// Left against a wall, a kerb or a wreck (the nearest one within 6 m), like something dropped or stashed there.
		float Best = 600.f;
		FVector BestDir = FVector::ZeroVector;
		for (int32 D = 0; D < 8; ++D)
		{
			const FVector Dir = FRotator(0.f, D * 45.f + Rand.FRandRange(0.f, 20.f), 0.f).Vector();
			FHitResult Side;
			if (World->LineTraceSingleByChannel(Side, Spot + FVector(0.f, 0.f, 40.f), Spot + FVector(0.f, 0.f, 40.f) + Dir * 600.f, ECC_Visibility, Params)
				&& Side.Distance < Best && FMath::Abs(Side.ImpactNormal.Z) < 0.5f)
			{
				Best = Side.Distance;
				BestDir = Dir;
			}
		}
		if (BestDir.IsZero())
		{
			if (Rand.FRand() > OpenChance) { return false; }   // a few out in the open
		}
		else
		{
			const FVector Near = Spot + BestDir * FMath::Max(0.f, Best - 55.f);
			FHitResult Re;
			if (!World->LineTraceSingleByChannel(Re, Near + FVector(0.f, 0.f, 120.f), Near - FVector(0.f, 0.f, 200.f), ECC_Visibility, Params)
				|| FMath::Abs(Re.ImpactPoint.Z - Spot.Z) > 60.f || Re.ImpactNormal.Z < 0.85f)
			{
				return false;
			}
			Spot = Re.ImpactPoint;
		}
		// Room to reach it (not wedged under a slab).
		if (World->LineTraceTestByChannel(Spot + FVector(0.f, 0.f, 10.f), Spot + FVector(0.f, 0.f, 220.f), ECC_Visibility, Params))
		{
			return false;
		}
		OutSpot = Spot;
		OutWallDir = BestDir;
		return true;
	}
}

void AZSGameMode_Expedition::SpawnSupplyCaches(const FRotator& StartRotation)
{
	UWorld* World = GetWorld();
	FRandomStream Rand(FMath::Rand());
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TArray<FVector> Placed;
	// One at the LZ, beside the radio (on the roof: front left, clear of the cover and the ramp tops).
	{
		const FVector Right = FRotationMatrix(StartRotation).GetUnitAxis(EAxis::Y);
		const FVector Back = -StartRotation.Vector();
		FHitResult Hit;
		FVector At = Tower ? Tower->RoofPoint(60.f, -330.f) : LZ + Right * 320.f + Back * 160.f;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSSupplySpot), false);
		if (World->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 300.f), At - FVector(0.f, 0.f, 600.f), ECC_Visibility, Params))
		{
			At = Hit.ImpactPoint;
		}
		if (AActor* Crate = World->SpawnActor<AZSAmmoCrate>(AZSAmmoCrate::StaticClass(), At, FRotator(0.f, StartRotation.Yaw + 90.f, 0.f), SP))
		{
			SupplyCaches.Add(Crate);
			Placed.Add(At);
		}
	}
	// Round the city, against walls, spread out (22 m apart at least, none within 25 m of the LZ).
	for (int32 Try = 0; Try < SupplyCount * 80 && Placed.Num() < SupplyCount + 1; ++Try)
	{
		FVector Spot, WallDir;
		if (!FindStreetSpot(Rand, 0.f, Spot, WallDir) || FVector::Dist2D(Spot, LZ) < 2500.f
			|| Placed.ContainsByPredicate([&Spot](const FVector& O) { return FVector::Dist2D(O, Spot) < 2200.f; }))
		{
			continue;
		}
		// Back to the wall: step out 35 cm more so the crate's body clears it.
		const FVector At = Spot - WallDir * 35.f;
		if (AActor* Crate = World->SpawnActor<AZSAmmoCrate>(AZSAmmoCrate::StaticClass(), At, FRotator(0.f, (-WallDir).Rotation().Yaw, 0.f), SP))
		{
			SupplyCaches.Add(Crate);
			Placed.Add(At);
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d ammo caches"), SupplyCaches.Num());
}

void AZSGameMode_Expedition::SpawnHouses()
{
	UWorld* World = GetWorld();
	FRandomStream Rand(FMath::Rand());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSHouseSpot), false);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TArray<FVector> Placed;
	int32 Tries = 0;
	for (; Tries < HouseCount * 400 && Placed.Num() < HouseCount; ++Tries)
	{
		// A flat open lot at street level, 40 m or more from the LZ and 45 m from the next house.
		const float In = AreaInset(2500.f);
		const FVector2D XY(Rand.FRandRange(OperationMin.X + In, OperationMax.X - In), Rand.FRandRange(OperationMin.Y + In, OperationMax.Y - In));
		FHitResult Down;
		if (!World->LineTraceSingleByChannel(Down, FVector(XY, 30000.f), FVector(XY, -30000.f), ECC_Visibility, Params)
			|| Down.ImpactNormal.Z < 0.95f || Down.ImpactPoint.Z > 600.f || FVector::Dist2D(Down.ImpactPoint, LZ) < 4000.f
			|| Placed.ContainsByPredicate([&Down](const FVector& O) { return FVector::Dist2D(O, Down.ImpactPoint) < 4500.f; }))
		{
			continue;
		}
		const float BaseYaw = Rand.RandRange(0, 3) * 90.f + Rand.FRandRange(-15.f, 15.f);
		for (int32 k = 0; k < 4; ++k)
		{
			const float Yaw = BaseYaw + k * 90.f;
			if (!AZSLootHouse::SiteIsClear(World, Down.ImpactPoint, Yaw))
			{
				continue;
			}
			AZSLootHouse* House = World->SpawnActor<AZSLootHouse>(AZSLootHouse::StaticClass(), Down.ImpactPoint, FRotator(0.f, Yaw, 0.f), SP);
			const float Deep = FMath::Clamp(FVector::Dist2D(Down.ImpactPoint, LZ) / 50000.f, 0.f, 1.f);
			if (House && House->Build(Rand, Deep))
			{
				Houses.Add(House);
				Placed.Add(Down.ImpactPoint);
			}
			else if (House)
			{
				House->Destroy();
			}
			break;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d stash houses (%d tries)"), Placed.Num(), Tries);
}

void AZSGameMode_Expedition::SpawnLootCrates()
{
	UWorld* World = GetWorld();
	FRandomStream Rand(FMath::Rand());
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TArray<FVector> Placed;
	int32 Kinds[3] = {};
	for (int32 Try = 0; Try < CrateCount * 80 && Placed.Num() < CrateCount; ++Try)
	{
		FVector Spot, WallDir;
		// Against walls mostly (a few in the open), spread out (12 m apart), not at the LZ, not on an ammo cache.
		if (!FindStreetSpot(Rand, 0.1f, Spot, WallDir) || FVector::Dist2D(Spot, LZ) < 2000.f
			|| Placed.ContainsByPredicate([&Spot](const FVector& O) { return FVector::Dist2D(O, Spot) < 1200.f; })
			|| SupplyCaches.ContainsByPredicate([&Spot](const TWeakObjectPtr<AActor>& C) { return C.IsValid() && FVector::Dist2D(C->GetActorLocation(), Spot) < 500.f; }))
		{
			continue;
		}
		// Deeper in, the better containers.
		const float Deep = FMath::Clamp(FVector::Dist2D(Spot, LZ) / 50000.f, 0.f, 1.f);
		const float Roll = Rand.FRand();
		const uint8 Kind = Roll < 0.05f + 0.15f * Deep ? 2 : (Roll < 0.38f + 0.15f * Deep ? 1 : 0);
		// The locker stands; it needs a wall behind it.
		const uint8 Use = (Kind == 2 && WallDir.IsNearlyZero()) ? 1 : Kind;
		if (AZSLootCrate* Crate = World->SpawnActor<AZSLootCrate>(AZSLootCrate::StaticClass(), Spot, FRotator::ZeroRotator, SP))
		{
			Crate->Setup(Use, Deep, WallDir);
			Placed.Add(Spot);
			++Kinds[Use];
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d containers (%d supply boxes, %d military crates, %d lockers)"), Placed.Num(), Kinds[0], Kinds[1], Kinds[2]);
}

void AZSGameMode_Expedition::CaptureMap()
{
	UWorld* World = GetWorld();
	if (!MapTexture)
	{
		MapTexture = NewObject<UTextureRenderTarget2D>(this, TEXT("ZS_OperationMap"));
		MapTexture->RenderTargetFormat = RTF_RGBA8_SRGB;
		MapTexture->ClearColor = FLinearColor(0.02f, 0.02f, 0.02f, 1.f);
		MapTexture->InitAutoFormat(2048, 2048);
		MapTexture->UpdateResourceImmediate(true);
		MapCenter = FVector2D((OperationMin.X + OperationMax.X) * 0.5f, (OperationMin.Y + OperationMax.Y) * 0.5f);
		// 120 m beyond the area each side, so the radar (60 m) never reaches the texture's clamped edge.
		MapWidth = FMath::Max(OperationMax.X - OperationMin.X, OperationMax.Y - OperationMin.Y) + 24000.f;
	}
	if (!MapCapture)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		MapCapture = World->SpawnActor<ASceneCapture2D>(ASceneCapture2D::StaticClass(), FVector(MapCenter.X, MapCenter.Y, 30000.f), FRotator(-90.f, 0.f, 0.f), SP);
		if (!MapCapture)
		{
			return;
		}
		USceneCaptureComponent2D* C = MapCapture->GetCaptureComponent2D();
		C->ProjectionType = ECameraProjectionMode::Orthographic;
		C->OrthoWidth = MapWidth;
		C->TextureTarget = MapTexture;
		// The surfaces' own colours, unlit: an even, readable survey map (a low sun would leave the streets black and
		// the towers' shadows across everything).
		C->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
		C->bCaptureEveryFrame = false;
		C->bCaptureOnMovement = false;
		// Base colour only: no lighting work at all (no GI, reflections, shadows, AO), no haze, no sky, no effects.
		C->ShowFlags.SetGlobalIllumination(false);
		C->ShowFlags.SetLumenGlobalIllumination(false);
		C->ShowFlags.SetLumenReflections(false);
		C->ShowFlags.SetDynamicShadows(false);
		C->ShowFlags.SetAmbientOcclusion(false);
		C->ShowFlags.SetSkyLighting(false);
		C->ShowFlags.SetReflectionEnvironment(false);
		C->ShowFlags.SetScreenSpaceReflections(false);
		C->ShowFlags.SetFog(false);
		C->ShowFlags.SetVolumetricFog(false);
		C->ShowFlags.SetAtmosphere(false);
		C->ShowFlags.SetCloud(false);
		C->ShowFlags.SetMotionBlur(false);
		C->ShowFlags.SetBloom(false);
		C->ShowFlags.SetLensFlares(false);
		C->ShowFlags.SetEyeAdaptation(false);
		C->ShowFlags.SetParticles(false);
		C->PostProcessSettings.bOverride_AutoExposureBias = true;
		C->PostProcessSettings.AutoExposureBias = 0.5f;
		C->PostProcessBlendWeight = 1.f;
	}
	MapCapture->GetCaptureComponent2D()->CaptureScene();
	++MapCaptures;
	UE_LOG(LogZS, Log, TEXT("Expedition: map captured (%d), %.0f m across"), MapCaptures, MapWidth / 100.f);
	if (MapCaptures < 2)
	{
		// Once more as the last streamed detail settles (still behind the insertion card).
		GetWorldTimerManager().SetTimer(MapTimer, this, &AZSGameMode_Expedition::CaptureMap, 2.5f, false);
	}
	else
	{
		MapCapture->Destroy();   // the render target keeps the picture
		MapCapture = nullptr;
	}
}

void AZSGameMode_Expedition::SpawnEdgeFence()
{
	UWorld* World = GetWorld();
	for (TActorIterator<AZSKitInstances> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ZSCityFill")))
		{
			return;   // the map's own fill fences it (expedition_city_fill.py)
		}
	}
	UStaticMesh* Fence = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PostApocalypticPack/Models/Fence/SM_chainlink-fence-with-wire.SM_chainlink-fence-with-wire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Block = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PostApocalypticPack/Models/GatesWallsBarriers/SM_concrete-barrier1.SM_concrete-barrier1"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Fence)
	{
		return;
	}
	const FBox FB = Fence->GetBoundingBox();
	const float Seg = FB.GetSize().X - 3.f;
	const float PivotX = FB.GetCenter().X;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSEdgeFence), false);
	auto Street = [&](const FVector2D& P, FHitResult& H)
	{
		// Street level, walkable: where a building stands on the line it is the wall there (and no fence on its roof).
		if (!World->LineTraceSingleByChannel(H, FVector(P, 30000.f), FVector(P, -30000.f), ECC_Visibility, Params) || H.ImpactNormal.Z < 0.8f)
		{
			return false;
		}
		const bool bLand = H.GetActor() && H.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape"));
		return H.ImpactPoint.Z <= (bLand ? 900.f : 260.f);
	};
	TArray<FTransform> Panels, Blocks;
	const float In = 350.f;
	const FVector2D Mn(OperationMin.X + In, OperationMin.Y + In), Mx(OperationMax.X - In, OperationMax.Y - In);
	const FVector2D Corners[4] = { FVector2D(Mn.X, Mn.Y), FVector2D(Mx.X, Mn.Y), FVector2D(Mx.X, Mx.Y), FVector2D(Mn.X, Mx.Y) };
	const FVector2D Center = (Mn + Mx) * 0.5f;
	for (int32 E = 0; E < 4; ++E)
	{
		const FVector2D A = Corners[E], B = Corners[(E + 1) % 4];
		const float Len = FVector2D::Distance(A, B);
		const FVector2D U = (B - A) / Len;
		const FVector2D Inward = ((Center - A) - U * FVector2D::DotProduct(Center - A, U)).GetSafeNormal();
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(U.Y, U.X));
		int32 Run = 0;
		for (float S = 0.f; S + Seg <= Len; S += Seg)
		{
			FHitResult H0, H1, HC;
			const FVector2D P0 = A + U * S, P1 = A + U * (S + Seg), PC = A + U * (S + Seg * 0.5f);
			if (!Street(P0, H0) || !Street(P1, H1) || !Street(PC, HC))
			{
				Run = 0;
				continue;
			}
			const float Z0 = H0.ImpactPoint.Z, Z1 = H1.ImpactPoint.Z, ZC = HC.ImpactPoint.Z;
			if (FMath::Max3(Z0, Z1, ZC) - FMath::Min3(Z0, Z1, ZC) > 140.f)
			{
				Run = 0;
				continue;
			}
			// Not through a wall, a car or a lamp post standing on the line.
			const FVector Mid(PC, FMath::Max3(Z0, Z1, ZC) + 190.f);
			if (World->OverlapAnyTestByChannel(Mid, FRotator(0.f, Yaw, 0.f).Quaternion(), ECC_WorldStatic, FCollisionShape::MakeBox(FVector(Seg * 0.45f, 12.f, 120.f)), Params))
			{
				Run = 0;
				continue;
			}
			// Clear of the LZ, its exfil building and their ramps, whatever the map's play area hugs.
			if (FVector::Dist2D(Mid, LZ) < 1500.f || (Tower && FVector::Dist2D(Mid, Tower->GetActorLocation()) < 2500.f))
			{
				Run = 0;
				continue;
			}
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Z1 - Z0, Seg));
			const FVector At(PC - U * PivotX, (Z0 + Z1) * 0.5f - FB.Min.Z - 12.f);
			Panels.Add(FTransform(FRotator(Pitch, Yaw, 0.f), At));
			// Concrete blocks along the inside where a street meets it (every third panel of a run).
			if (Block && (++Run % 3) == 2)
			{
				const FVector2D BP = PC + Inward * 110.f;
				FHitResult HB;
				if (Street(BP, HB) && FMath::Abs(HB.ImpactPoint.Z - ZC) < 40.f)
				{
					Blocks.Add(FTransform(FRotator(0.f, Yaw + FMath::FRandRange(-6.f, 6.f), 0.f), HB.ImpactPoint - FVector(0.f, 0.f, Block->GetBoundingBox().Min.Z + 3.f)));
				}
			}
		}
	}
	if (Panels.Num() == 0)
	{
		return;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AZSKitInstances* Kit = World->SpawnActor<AZSKitInstances>(AZSKitInstances::StaticClass(), FTransform::Identity, SP))
	{
		FZSKitBatch FenceBatch;
		FenceBatch.Mesh = Fence;
		FenceBatch.Instances = MoveTemp(Panels);
		Kit->Batches.Add(FenceBatch);
		if (Blocks.Num() > 0)
		{
			FZSKitBatch BlockBatch;
			BlockBatch.Mesh = Block;
			BlockBatch.Instances = MoveTemp(Blocks);
			Kit->Batches.Add(BlockBatch);
		}
		Kit->Tags.Add(TEXT("ZSEdgeFence"));
		Kit->EnsureBuilt();
		UE_LOG(LogZS, Log, TEXT("Expedition: edge fenced - %d panels, %d concrete blocks"), Kit->Batches[0].Instances.Num(), Kit->Batches.Num() > 1 ? Kit->Batches[1].Instances.Num() : 0);
	}
}

void AZSGameMode_Expedition::SpawnStreetClutter()
{
	UWorld* World = GetWorld();
	bool bFilled = false;   // the map's own fill dresses its kerbs (the litter and the heaps still come)
	for (TActorIterator<AZSKitInstances> It(World); It; ++It)
	{
		bFilled |= It->ActorHasTag(TEXT("ZSCityFill"));
	}
	struct FKind { const TCHAR* Path; bool bCollide; float Weight; };
	static const FKind Kinds[] = {
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_TrashCan01.SM_TrashCan01"), true, 1.f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_TrashCan02.SM_TrashCan02"), true, 1.f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_TrashCan04.SM_TrashCan04"), true, 0.6f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_TrashCan05.SM_TrashCan05"), true, 0.8f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash01.SM_Trash01"), true, 1.6f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash02.SM_Trash02"), true, 1.6f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash03.SM_Trash03"), true, 1.4f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash04.SM_Trash04"), false, 1.2f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash05.SM_Trash05"), false, 1.2f },
		{ TEXT("/Game/PostApocalypticPack/Models/Props/SM_tire_pile.SM_tire_pile"), true, 0.5f },
		{ TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrels.SM_barrels"), true, 0.4f },
		{ TEXT("/Game/PostApocalypticPack/Models/Props/SM_tire.SM_tire"), false, 0.5f },
		{ TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrel1.SM_barrel1"), true, 0.5f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_TrashCan03.SM_TrashCan03"), true, 0.7f },
		{ TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_TrashCan06.SM_TrashCan06"), true, 0.7f },
	};
	TArray<UStaticMesh*> Meshes;
	float Total = 0.f;
	for (const FKind& K : Kinds)
	{
		Meshes.Add(LoadObject<UStaticMesh>(nullptr, K.Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
		Total += Meshes.Last() ? K.Weight : 0.f;
	}
	if (Total <= 0.f)
	{
		return;
	}
	TArray<TArray<FTransform>> Out;
	Out.SetNum(UE_ARRAY_COUNT(Kinds));
	FRandomStream Rand(FMath::Rand());
	TArray<FVector> Placed;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSClutter), false);
	int32 Count = 0;
	// More on a big city: about one piece per 25 m of kerb.
	const float Area = (OperationMax.X - OperationMin.X) * (OperationMax.Y - OperationMin.Y);
	const int32 Want = bFilled ? 0 : FMath::Max(ClutterCount, FMath::RoundToInt(Area / 6.e6f));
	for (int32 Try = 0; Try < Want * 20 && Count < Want; ++Try)
	{
		FVector Spot, WallDir;
		if (!FindStreetSpot(Rand, 0.05f, Spot, WallDir) || WallDir.IsNearlyZero() || FVector::Dist2D(Spot, LZ) < 2000.f
			|| (Tower && FVector::Dist2D(Spot, Tower->GetActorLocation()) < 3000.f)
			|| Placed.ContainsByPredicate([&Spot](const FVector& O) { return FVector::Dist2D(O, Spot) < 350.f; }))
		{
			continue;
		}
		float Pick = Rand.FRandRange(0.f, Total);
		int32 K = 0;
		for (; K < UE_ARRAY_COUNT(Kinds) - 1; ++K)
		{
			if (!Meshes[K]) { continue; }
			Pick -= Kinds[K].Weight;
			if (Pick <= 0.f) { break; }
		}
		// Room to walk past: 2 m clear out from the wall at chest height. A doorway (its jamb taken for the wall) or a
		// narrow alley fails that, and gets a flat bag you walk over, or nothing.
		{
			FHitResult Room;
			const FVector Chest = Spot + FVector(0.f, 0.f, 110.f);
			if (World->LineTraceSingleByChannel(Room, Chest, Chest - WallDir * 200.f, ECC_Visibility, Params) && Kinds[K].bCollide)
			{
				K = Rand.FRand() < 0.5f ? 7 : 8;   // SM_Trash04 / 05: no collision
				if (Rand.FRand() < 0.5f) { continue; }
			}
		}
		UStaticMesh* Mesh = Meshes[K];
		if (!Mesh) { continue; }
		const FBox MB = Mesh->GetBoundingBox();
		// Back to the wall, a little askew; clear of anything standing there.
		// Long side along the wall, so its shallow side is what sticks out.
		const float Yaw = WallDir.Rotation().Yaw + 180.f + (MB.GetExtent().X > MB.GetExtent().Y ? 90.f : 0.f) + Rand.FRandRange(-20.f, 20.f);
		// FindStreetSpot leaves the spot 55 cm off the wall: back the piece up against it.
		const FVector At = Spot + WallDir * FMath::Max(0.f, 55.f - FMath::Min(MB.GetExtent().X, MB.GetExtent().Y) - 8.f);
		const FQuat Rot = FRotator(0.f, Yaw, 0.f).Quaternion();
		const FVector Center = At + Rot.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, 0.f)) + FVector(0.f, 0.f, MB.GetExtent().Z + 6.f);
		if (World->OverlapAnyTestByChannel(Center, Rot, ECC_WorldStatic, FCollisionShape::MakeBox(MB.GetExtent() * 0.85f), Params))
		{
			continue;
		}
		Out[K].Add(FTransform(Rot, At - FVector(0.f, 0.f, MB.Min.Z + 2.f)));
		Placed.Add(Spot);
		++Count;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AZSKitInstances* Kit = World->SpawnActor<AZSKitInstances>(AZSKitInstances::StaticClass(), FTransform::Identity, SP))
	{
		for (int32 K = 0; K < Out.Num(); ++K)
		{
			if (Out[K].Num() == 0) { continue; }
			FZSKitBatch B;
			B.Mesh = Meshes[K];
			B.Instances = MoveTemp(Out[K]);
			B.bCollide = Kinds[K].bCollide;
			B.bCastShadow = Kinds[K].bCollide;
			Kit->Batches.Add(B);
		}
		Kit->Tags.Add(TEXT("ZSStreetClutter"));
		Kit->EnsureBuilt();
	}

	// A few heaps of fallen masonry against the buildings, where a street is wide enough to keep a lane past them.
	static const TCHAR* HeapPaths[] = {
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_rubble4.SM_rubble4"),
		TEXT("/Game/PostApocalypticPack/Models/Rubble/SM_rubble5.SM_rubble5"),
	};
	TArray<UStaticMesh*> Heaps;
	for (const TCHAR* P : HeapPaths) { Heaps.Add(LoadObject<UStaticMesh>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet)); }
	TArray<TArray<FTransform>> HeapXf;
	HeapXf.SetNum(Heaps.Num());
	int32 HeapCount = 0;
	const int32 WantHeaps = FMath::Clamp(FMath::RoundToInt(Area / 1.e8f), 4, 14);
	for (int32 Try = 0; Try < WantHeaps * 30 && HeapCount < WantHeaps; ++Try)
	{
		FVector Spot, WallDir;
		if (!FindStreetSpot(Rand, 0.f, Spot, WallDir) || WallDir.IsNearlyZero() || FVector::Dist2D(Spot, LZ) < 3000.f
			|| (Tower && FVector::Dist2D(Spot, Tower->GetActorLocation()) < 3000.f)
			|| (ExfilPoint && FVector::Dist2D(Spot, ExfilPoint->GetActorLocation()) < 3000.f)
			|| Placed.ContainsByPredicate([&Spot](const FVector& O) { return FVector::Dist2D(O, Spot) < 500.f; }))
		{
			continue;
		}
		// The street must stay open: 9 m clear out from the wall at waist height (the heap takes about 3).
		FHitResult Across;
		const FVector Waist = Spot + FVector(0.f, 0.f, 90.f);
		if (World->LineTraceSingleByChannel(Across, Waist, Waist - WallDir.GetSafeNormal2D() * 900.f, ECC_Visibility, Params))
		{
			continue;
		}
		const int32 K = Rand.RandRange(0, Heaps.Num() - 1);
		UStaticMesh* Mesh = Heaps[K];
		if (!Mesh) { continue; }
		const FBox MB = Mesh->GetBoundingBox();
		const float Yaw = WallDir.Rotation().Yaw + 180.f + (MB.GetExtent().X > MB.GetExtent().Y ? 90.f : 0.f) + Rand.FRandRange(-15.f, 15.f);
		const FQuat Rot = FRotator(0.f, Yaw, 0.f).Quaternion();
		// Back into the wall a little (rubble spills from it), sunk a few cm so its base meets the pavement.
		const FVector At = Spot + WallDir.GetSafeNormal2D() * 40.f;
		const FVector Center = At + Rot.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, 0.f)) + FVector(0.f, 0.f, MB.GetExtent().Z + 20.f);
		if (World->OverlapAnyTestByChannel(Center, Rot, ECC_Pawn, FCollisionShape::MakeBox(MB.GetExtent() * FVector(0.7f, 0.7f, 0.6f)), Params))
		{
			continue;
		}
		HeapXf[K].Add(FTransform(Rot, At - FVector(0.f, 0.f, MB.Min.Z + 8.f)));
		Placed.Add(Spot);
		HeapSpots.Add(Spot);
		HeapOut.Add(-WallDir.GetSafeNormal2D());
		++HeapCount;
	}
	if (AZSKitInstances* Kit = World->SpawnActor<AZSKitInstances>(AZSKitInstances::StaticClass(), FTransform::Identity, SP))
	{
		for (int32 K = 0; K < Heaps.Num(); ++K)
		{
			if (!Heaps[K] || HeapXf[K].Num() == 0) { continue; }
			FZSKitBatch B;
			B.Mesh = Heaps[K];
			B.Instances = MoveTemp(HeapXf[K]);
			B.bCollide = true;
			B.bCastShadow = true;
			Kit->Batches.Add(B);
		}
		Kit->Tags.Add(TEXT("ZSStreetHeaps"));
		Kit->EnsureBuilt();
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d pieces of street clutter against the walls, %d rubble heaps"), Count, HeapCount);
}

void AZSGameMode_Expedition::SpawnStreetLitter()
{
	// After the checkpoints and the traffic, so nothing sits on top of it.
	UWorld* World = GetWorld();
	FRandomStream Rand(FMath::Rand());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLitter), false);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const float Area = (OperationMax.X - OperationMin.X) * (OperationMax.Y - OperationMin.Y);
	// Litter blown across the streets: flattened boxes, newspaper, cups and cans, anywhere on hard ground. No
	// collision, no shadows: thousands cost almost nothing as instances.
	static const TCHAR* LitterPaths[] = {
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash06.SM_Trash06"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash15.SM_Trash15"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash07.SM_Trash07"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash08.SM_Trash08"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash09.SM_Trash09"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash16.SM_Trash16"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash17.SM_Trash17"),
		TEXT("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/SM_Trash19.SM_Trash19"),
	};
	TArray<UStaticMesh*> Litter;
	for (const TCHAR* P : LitterPaths) { Litter.Add(LoadObject<UStaticMesh>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet)); }
	TArray<TArray<FTransform>> LitterOut;
	LitterOut.SetNum(Litter.Num());
	int32 Bits = 0;
	const int32 WantLitter = FMath::RoundToInt(Area / 1.2e6f);
	for (int32 Try = 0; Try < WantLitter * 3 && Bits < WantLitter; ++Try)
	{
		const float In = AreaInset(1500.f);
		const FVector2D XY(Rand.FRandRange(OperationMin.X + In, OperationMax.X - In), Rand.FRandRange(OperationMin.Y + In, OperationMax.Y - In));
		FHitResult Down;
		const AActor* On = Down.GetActor();
		if (!World->LineTraceSingleByChannel(Down, FVector(XY, 30000.f), FVector(XY, -30000.f), ECC_Visibility, Params)
			|| Down.ImpactNormal.Z < 0.9f || Down.ImpactPoint.Z > 260.f || FVector::Dist2D(Down.ImpactPoint, LZ) < 1500.f
			|| ((On = Down.GetActor()) != nullptr && (On->GetClass()->GetName().Contains(TEXT("Landscape")) || On->ActorHasTag(TEXT("ZSTraffic"))
				|| On->ActorHasTag(TEXT("ZSCheckpoint")) || On->ActorHasTag(TEXT("ZSStreetHeaps")) || On->ActorHasTag(TEXT("ZSStreetClutter")))))
		{
			continue;
		}
		// Mostly paper and boxes (the first two), the small bits in a little cluster around them.
		const int32 K = Rand.FRand() < 0.55f ? Rand.RandRange(0, 1) : Rand.RandRange(2, Litter.Num() - 1);
		if (!Litter[K]) { continue; }
		const float S = K < 2 ? Rand.FRandRange(0.9f, 1.5f) : Rand.FRandRange(1.f, 1.6f);
		LitterOut[K].Add(FTransform(FRotator(0.f, Rand.FRandRange(0.f, 360.f), 0.f), Down.ImpactPoint + FVector(0.f, 0.f, 0.5f), FVector(S)));
		++Bits;
	}
	if (AZSKitInstances* Kit = World->SpawnActor<AZSKitInstances>(AZSKitInstances::StaticClass(), FTransform::Identity, SP))
	{
		for (int32 K = 0; K < Litter.Num(); ++K)
		{
			if (!Litter[K] || LitterOut[K].Num() == 0) { continue; }
			FZSKitBatch B;
			B.Mesh = Litter[K];
			B.Instances = MoveTemp(LitterOut[K]);
			B.bCollide = false;
			B.bCastShadow = false;
			B.CullDistance = 7000.f;   // paper scraps aren't seen from further off
			Kit->Batches.Add(B);
		}
		Kit->Tags.Add(TEXT("ZSStreetLitter"));
		Kit->EnsureBuilt();
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d bits of litter"), Bits);

}

void AZSGameMode_Expedition::SpawnCheckpoints()
{
	UWorld* World = GetWorld();
	auto Load = [](const FString& P) { return LoadObject<UStaticMesh>(nullptr, *P, nullptr, LOAD_NoWarn | LOAD_Quiet); };
	// Single bags that lie flat (about a metre long, a hand high): the lines are laid from these, three courses high.
	TArray<UStaticMesh*> Bags;
	for (int32 i = 1; i <= 12; ++i)
	{
		UStaticMesh* M = Load(FString::Printf(TEXT("/Game/ZS_Imported/Props/Sandbags/SM_Sandbag_%02d.SM_Sandbag_%02d"), i, i));
		if (!M) { continue; }
		const FVector S = M->GetBoundingBox().GetSize();
		if (S.Z > 20.f && S.Z < 45.f && FMath::Max(S.X, S.Y) > 70.f && FMath::Max(S.X, S.Y) < 130.f)
		{
			Bags.Add(M);
		}
	}
	// A built-up sandbag nest (one of the pack's emplacements, 3 m across, man-high).
	UStaticMesh* Nest = Load(TEXT("/Game/ZS_Imported/Props/Sandbags/SM_Sandbags_09.SM_Sandbags_09"));
	UStaticMesh* Barrier = Load(TEXT("/Game/PostApocalypticPack/Models/GatesWallsBarriers/SM_concrete-barrier1.SM_concrete-barrier1"));
	UStaticMesh* Spikes[2] = { Load(TEXT("/Game/PostApocalypticPack/Models/Props/SM_metal-spikes1.SM_metal-spikes1")),
		Load(TEXT("/Game/PostApocalypticPack/Models/Props/SM_metal-spikes2.SM_metal-spikes2")) };
	UStaticMesh* Ammo[3] = { Load(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_556_NATO_Closed.SM_Ammobox_556_NATO_Closed")),
		Load(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_762_NATO_Closed.SM_Ammobox_762_NATO_Closed")),
		Load(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_50_Closed.SM_Ammobox_50_Closed")) };
	UStaticMesh* Barrels = Load(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrels.SM_barrels"));
	UStaticMesh* Lamp = Load(TEXT("/Game/PostApocalypticPack/Models/Props/SM_light2.SM_light2"));
	if (Bags.Num() == 0)
	{
		UE_LOG(LogZS, Warning, TEXT("Expedition: no flat sandbags - no checkpoints"));
		return;
	}
	const bool bNight = World->GetMapName().Contains(TEXT("L_Harbor"));
	const float Area = (OperationMax.X - OperationMin.X) * (OperationMax.Y - OperationMin.Y);
	const int32 Want = FMath::Clamp(FMath::RoundToInt(Area / 3.0e8f), 3, 7);
	FRandomStream Rand(FMath::Rand());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCheckpoint), false);
	TMap<UStaticMesh*, TArray<FTransform>> Out;
	TArray<FVector> Lamps;
	int32 Pieces = 0, Tries = 0;
	auto Ground = [&](const FVector& P, float Near, FVector& Hit) -> bool
	{
		FHitResult H;
		if (!World->LineTraceSingleByChannel(H, P + FVector(0.f, 0.f, 250.f), P - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params)
			|| H.ImpactNormal.Z < 0.9f || FMath::Abs(H.ImpactPoint.Z - Near) > 45.f)
		{
			return false;
		}
		Hit = H.ImpactPoint;
		return true;
	};
	// One piece: its footprint centred on At (pivots vary), standing on the street, clear of whatever is already there.
	TArray<FVector> Gaps;   // this checkpoint's ways through: nothing else is set down in them
	auto Put = [&](UStaticMesh* M, const FVector& At, float Yaw, float GroundZ, float Scale = 1.f) -> bool
	{
		if (!M) { return false; }
		for (const FVector& Gap : Gaps)
		{
			if (FVector::Dist2D(Gap, At) < 220.f) { return false; }
		}
		const FBox MB = M->GetBoundingBox();
		const FQuat Rot = FRotator(0.f, Yaw, 0.f).Quaternion();
		const FVector Ext = MB.GetExtent() * Scale;
		FVector G;
		if (!Ground(At, GroundZ, G)) { return false; }
		// Both ends on the street too (no stack hanging over a kerb drop or into rubble).
		for (const float Sx : { -1.f, 1.f })
		{
			FVector E;
			if (!Ground(At + Rot.RotateVector(FVector(Ext.X * Sx * 0.9f, Ext.Y * Sx * 0.9f, 0.f)), G.Z, E)) { return false; }
		}
		const FVector Centre(At.X, At.Y, G.Z + Ext.Z + 8.f);
		if (World->OverlapAnyTestByChannel(Centre, Rot, ECC_WorldStatic, FCollisionShape::MakeBox(Ext * 0.8f), Params)
			|| World->OverlapAnyTestByChannel(Centre, Rot, ECC_Pawn, FCollisionShape::MakeBox(Ext * 0.9f), Params))
		{
			return false;
		}
		const FVector Pivot = At - Rot.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, 0.f) * Scale);
		Out.FindOrAdd(M).Add(FTransform(Rot, FVector(Pivot.X, Pivot.Y, G.Z - MB.Min.Z * Scale - 3.f), FVector(Scale)));
		++Pieces;
		return true;
	};
	// A sandbag line: bags end to end along Dir from Start for Length, three courses, each course set half a bag over
	// (a bond, like they're laid), the top course a little ragged. The line is tested for room once, as a whole.
	auto Wall = [&](const FVector& Start, const FVector& Dir, float Length, float GroundZ) -> int32
	{
		const FQuat Rot = Dir.Rotation().Quaternion();
		const FVector Mid = Start + Dir * Length * 0.5f;
		// Street under the middle and both ends; each bag of the bottom course then sits on the ground under it (a line
		// across a camber or an uneven lot follows it instead of floating off one end).
		FVector G, G0, G1;
		if (!Ground(Mid, GroundZ, G) || !Ground(Start, G.Z, G0) || !Ground(Start + Dir * Length, G.Z, G1))
		{
			return 0;
		}
		const float High = FMath::Max3(G.Z, G0.Z, G1.Z);
		if (World->OverlapAnyTestByChannel(FVector(Mid.X, Mid.Y, High + 60.f), Rot, ECC_WorldStatic, FCollisionShape::MakeBox(FVector(Length * 0.5f, 35.f, 45.f)), Params))
		{
			return 0;
		}
		auto GroundUnder = [&](const FVector& P, float Frac)
		{
			FVector Gb;
			return Ground(P, G.Z, Gb) ? Gb.Z : FMath::Lerp(G0.Z, G1.Z, Frac);
		};
		int32 Laid = 0;
		float Z = -4.f;   // the course's height above the ground under each bag
		for (int32 Course = 0; Course < 3; ++Course)
		{
			float Cursor = Course % 2 ? 45.f : 0.f;
			float CourseH = 0.f;
			while (Cursor < Length - 40.f)
			{
				UStaticMesh* M = Bags[Rand.RandRange(0, Bags.Num() - 1)];
				const FBox MB = M->GetBoundingBox();
				const FVector Ext = MB.GetExtent();
				const bool bLongX = Ext.X >= Ext.Y;
				const float Len = 2.f * FMath::Max(Ext.X, Ext.Y);
				if (Course == 2 && Rand.FRand() < 0.18f) { Cursor += Len * 0.9f; continue; }   // a gap in the top course
				const float Yaw = Dir.Rotation().Yaw + (bLongX ? 0.f : 90.f) + Rand.FRandRange(-6.f, 6.f);
				const FQuat BR = FRotator(Rand.FRandRange(-2.f, 2.f), Yaw, Rand.FRandRange(-3.f, 3.f)).Quaternion();
				const float Dist = FMath::Min(Cursor + Len * 0.5f, Length - Len * 0.4f);
				FVector At = FVector(Start.X, Start.Y, 0.f) + Dir.GetSafeNormal2D() * Dist;
				At.Z = GroundUnder(FVector(At.X, At.Y, G.Z), Dist / FMath::Max(1.f, Length)) + Z;
				const FVector Pivot = At - BR.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, MB.Min.Z));
				Out.FindOrAdd(M).Add(FTransform(BR, Pivot, FVector(Rand.FRandRange(0.95f, 1.06f))));
				++Laid;
				CourseH = FMath::Max(CourseH, 2.f * Ext.Z);
				Cursor += Len * 0.92f;   // bags squash against each other
			}
			Z += CourseH * 0.8f;
		}
		Pieces += Laid;
		return Laid;
	};
	while (Checkpoints.Num() < Want && Tries++ < 600)
	{
		const float In = AreaInset(2500.f);
		const FVector2D XY(Rand.FRandRange(OperationMin.X + In, OperationMax.X - In), Rand.FRandRange(OperationMin.Y + In, OperationMax.Y - In));
		FHitResult Down;
		if (!World->LineTraceSingleByChannel(Down, FVector(XY, 30000.f), FVector(XY, -30000.f), ECC_Visibility, Params))
		{
			continue;
		}
		const bool bLand = Down.GetActor() && Down.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape"));
		const FVector C = Down.ImpactPoint;
		if (Down.ImpactNormal.Z < 0.93f || C.Z > 900.f || (!bLand && C.Z > 260.f) || FVector::Dist2D(C, LZ) < 5000.f
			|| (Tower && FVector::Dist2D(C, Tower->GetActorLocation()) < 5000.f)
			|| Checkpoints.ContainsByPredicate([&C](const FVector& O) { return FVector::Dist2D(O, C) < 9000.f; }))
		{
			continue;
		}
		bool bHouse = false;
		for (const TWeakObjectPtr<AZSLootHouse>& H : Houses)
		{
			if (H.IsValid() && FVector::Dist2D(H->GetActorLocation(), C) < 2000.f) { bHouse = true; break; }
		}
		if (bHouse) { continue; }
		// A street: a long clear run one way and back (its axis), walls a few metres off either side.
		const FVector Eye = C + FVector(0.f, 0.f, 100.f);
		auto Clear = [&](const FVector& Dir, float Max)
		{
			FHitResult H;
			return World->LineTraceSingleByChannel(H, Eye, Eye + Dir * Max, ECC_Visibility, Params) ? H.Distance : Max;
		};
		float BestRun = 0.f, Axis = 0.f;
		for (int32 D = 0; D < 8; ++D)
		{
			const float Yaw = D * 22.5f;
			const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
			const float Run = FMath::Min(Clear(Dir, 3000.f), Clear(-Dir, 3000.f));
			if (Run > BestRun) { BestRun = Run; Axis = Yaw; }
		}
		const FVector Along = FRotator(0.f, Axis, 0.f).Vector(), Across = FRotator(0.f, Axis + 90.f, 0.f).Vector();
		const float WL = Clear(-Across, 1600.f), WR = Clear(Across, 1600.f);
		if (BestRun < 1400.f || WL < 350.f || WR < 350.f || WL + WR < 800.f || WL + WR > 2600.f)
		{
			continue;   // not a street (an alley, a plaza, a dead end)
		}
		// Centred across the street.
		const FVector Mid = C + Across * (WR - WL) * 0.5f;
		const float Half = (WL + WR) * 0.5f;
		const int32 Before = Pieces;
		TMap<UStaticMesh*, TArray<FTransform>> Saved = Out;
		// Two sandbag lines across the street, each from the opposite wall with a 2.6 m gap at its far end: a chicane
		// you walk through. Long lines are laid in two runs (a slight bend where they meet).
		int32 Lines = 0;
		// Each line leaves a 2.6 m way through: at its far wall if that's clear (the two lines then make a chicane), else
		// at its near wall, else in the middle. A wreck, a bin or a post standing in the way would make it a dead end.
		auto GapOpen = [&](const FVector& P)
		{
			FHitResult GapDown;
			return World->LineTraceSingleByChannel(GapDown, FVector(P.X, P.Y, C.Z + 250.f), FVector(P.X, P.Y, C.Z - 400.f), ECC_Visibility, Params)
				&& GapDown.ImpactPoint.Z <= C.Z + 60.f   // not the top of something standing there
				&& !World->OverlapAnyTestByChannel(FVector(P.X, P.Y, GapDown.ImpactPoint.Z + 110.f), FRotator(0.f, Axis, 0.f).Quaternion(), ECC_WorldStatic,
					FCollisionShape::MakeBox(FVector(100.f, 110.f, 80.f)), Params);
		};
		Gaps.Reset();
		for (const float Side : { -1.f, 1.f })
		{
			const FVector LineC = Mid + Along * Side * 380.f;
			bool bFound = false;
			float GapAt = 0.f;
			for (const float Try : { Side * (Half - 130.f), -Side * (Half - 130.f), 0.f })
			{
				if (GapOpen(LineC + Across * Try)) { GapAt = Try; bFound = true; break; }
			}
			if (!bFound) { continue; }
			Gaps.Add(LineC + Across * GapAt);
			int32 Laid = 0;
			// A run of bags across the street between two points (Across coordinates); long runs bend a little midway.
			auto Run = [&](float A, float B)
			{
				const float L = B - A;
				if (L < 150.f) { return; }
				const FVector S = LineC + Across * A;
				if (L > 700.f)
				{
					Laid += Wall(S, Across, L * 0.5f, C.Z);
					Laid += Wall(S + Across * L * 0.5f, (Across + Along * -Side * 0.12f).GetSafeNormal(), L * 0.5f, C.Z);
				}
				else
				{
					Laid += Wall(S, Across, L, C.Z);
				}
			};
			Run(-Half + 40.f, GapAt - 130.f);
			Run(GapAt + 130.f, Half - 40.f);
			Lines += Laid > 6;
		}
		if (Lines < 2)
		{
			Out = MoveTemp(Saved);
			Pieces = Before;
			continue;   // a line wouldn't fit (a wreck, a lamp post, rubble in the way)
		}
		// Concrete barriers set along the kerbs between the lines; hedgehogs out in front either way.
		Put(Barrier, Mid - Across * (Half - 120.f), Axis + Rand.FRandRange(-6.f, 6.f), C.Z);
		Put(Barrier, Mid + Across * (Half - 120.f), Axis + 180.f + Rand.FRandRange(-6.f, 6.f), C.Z);
		for (const float Side : { -1.f, 1.f })
		{
			Put(Spikes[Rand.RandRange(0, 1)], Mid + Along * Side * Rand.FRandRange(900.f, 1300.f) + Across * Rand.FRandRange(-Half * 0.5f, Half * 0.5f), Rand.FRandRange(0.f, 360.f), C.Z);
		}
		// The supplies they left: ammo boxes in the lee of one line, barrels by the other, both on the covered side (the
		// way through runs corner to corner, from the near line's gap to the far one's).
		const FVector Stash = Mid + Along * 230.f - Across * (Half - 200.f);
		for (int32 k = 0; k < 4; ++k)
		{
			// The pack's cans are small: shown at twice size, about ammo-crate size.
			Put(Ammo[Rand.RandRange(0, 2)], Stash + Along * ((k % 2) - 0.5f) * 40.f + Across * ((k / 2) - 0.5f) * 34.f, Axis + Rand.FRandRange(-12.f, 12.f), C.Z, 2.2f);
		}
		// The nest they built at the far kerb (outside the chicane, on the side its exit isn't).
		Put(Nest, Mid - Along * 800.f + Across * (Half - 200.f), Axis + 90.f + Rand.FRandRange(-10.f, 10.f), C.Z);
		Put(Barrels, Mid - Along * 260.f + Across * (Half - 190.f), Rand.FRandRange(0.f, 360.f), C.Z);   // in the lee of the far line (its gap is at the other wall)
		// The work lamp stands outside, by the wall the near line covers (clear of the way in).
		const FVector LampAt = Mid + Along * 620.f - Across * (Half - 130.f);
		if (bNight && Put(Lamp, LampAt, Axis + 160.f, C.Z))
		{
			Lamps.Add(LampAt + FVector(0.f, 0.f, 200.f));
		}
		Checkpoints.Add(Mid);
		CheckpointAxes.Add(Axis);
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (Pieces > 0)
	{
		if (AZSKitInstances* Kit = World->SpawnActor<AZSKitInstances>(AZSKitInstances::StaticClass(), FTransform::Identity, SP))
		{
			for (TPair<UStaticMesh*, TArray<FTransform>>& P : Out)
			{
				FZSKitBatch B;
				B.Mesh = P.Key;
				B.Instances = MoveTemp(P.Value);
				B.bCollide = true;
				B.bCastShadow = true;
				Kit->Batches.Add(B);
			}
			Kit->Tags.Add(TEXT("ZSCheckpoint"));
			Kit->EnsureBuilt();
		}
	}
	// Night: each one's work lamp still burns (warm, shadowless, like the fires).
	for (const FVector& L : Lamps)
	{
		if (APointLight* PL = World->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(L), SP))
		{
			UPointLightComponent* LC = Cast<UPointLightComponent>(PL->GetLightComponent());
			PL->Tags.Add(TEXT("ZSCityLamp"));   // the blackout puts it out with the street lamps
			PL->GetLightComponent()->SetMobility(EComponentMobility::Movable);
			if (LC)
			{
				LC->SetIntensityUnits(ELightUnits::Candelas);
				LC->SetIntensity(90.f);
				LC->SetAttenuationRadius(1400.f);
				LC->SetLightColor(FLinearColor(1.f, 0.72f, 0.42f));
				LC->SetCastShadows(false);
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d checkpoints (%d pieces, %d kinds of sandbag, %d tries)%s"), Checkpoints.Num(), Pieces, Bags.Num(), Tries,
		bNight ? *FString::Printf(TEXT(", %d work lamps"), Lamps.Num()) : TEXT(""));
}

void AZSGameMode_Expedition::SpawnWrecks()
{
	UWorld* World = GetWorld();
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMeshComponent* C = It->GetStaticMeshComponent();
		if (C && C->GetStaticMesh() && C->GetStaticMesh()->GetName().Contains(TEXT("destroyed-car")))
		{
			return;   // the map has its own wrecks
		}
	}
	static const TCHAR* Cars[] = {
		TEXT("/Game/PostApocalypticPack/Models/Cars/SM_destroyed-car1.SM_destroyed-car1"), TEXT("/Game/PostApocalypticPack/Models/Cars/SM_destroyed-car2.SM_destroyed-car2"),
		TEXT("/Game/PostApocalypticPack/Models/Cars/SM_destroyed-car3.SM_destroyed-car3"), TEXT("/Game/PostApocalypticPack/Models/Cars/SM_destroyed-car4.SM_destroyed-car4"),
		TEXT("/Game/PostApocalypticPack/Models/Cars/SM_destroyed-car5.SM_destroyed-car5") };
	static const TCHAR* Barriers[] = {
		TEXT("/Game/PostApocalypticPack/Models/GatesWallsBarriers/SM_concrete-barrier1.SM_concrete-barrier1"),
		TEXT("/Game/PostApocalypticPack/Models/GatesWallsBarriers/SM_concrete-barrier2.SM_concrete-barrier2"),
		TEXT("/Game/PostApocalypticPack/Models/GatesWallsBarriers/SM_concrete-barrier3.SM_concrete-barrier3"),
		TEXT("/Game/PostApocalypticPack/Models/GatesWallsBarriers/SM_metal0barrier.SM_metal0barrier") };
	FRandomStream Rand(FMath::Rand());
	TArray<FVector> Placed;
	int32 NumCars = 0, NumBarriers = 0;
	auto Place = [&](const TCHAR* Path, bool bCar) -> bool
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		FVector Spot, WallDir;
		if (!Mesh || !FindStreetSpot(Rand, bCar ? 0.25f : 0.6f, Spot, WallDir) || FVector::Dist2D(Spot, LZ) < 3000.f
			|| Placed.ContainsByPredicate([&Spot](const FVector& O) { return FVector::Dist2D(O, Spot) < 900.f; }))
		{
			return false;
		}
		// Clear of the exfil building, its ramps and the approach to them (the way back up to the hold).
		if ((Tower && FVector::Dist2D(Spot, Tower->GetActorLocation()) < 3500.f)
			|| (ExfilPoint && FVector::Dist2D(Spot, ExfilPoint->GetActorLocation()) < 2500.f))
		{
			return false;
		}
		// Cars pulled over by the kerb (parallel to the wall, a little askew); barriers across the street.
		const float WallYaw = WallDir.IsZero() ? Rand.FRandRange(0.f, 360.f) : WallDir.Rotation().Yaw;
		const FBox MB = Mesh->GetBoundingBox();
		const float HalfW = FMath::Min(MB.GetExtent().X, MB.GetExtent().Y);
		const FVector At = Spot - (WallDir.IsZero() ? FVector::ZeroVector : WallDir * (bCar ? HalfW + 15.f : 200.f));
		const FRotator Rot(0.f, WallYaw + (bCar ? 90.f : 0.f) + Rand.FRandRange(-18.f, 18.f) + (Rand.FRand() < 0.5f ? 180.f : 0.f), 0.f);
		// Clear of the buildings: the mesh's box, a little shrunk, must not overlap anything static.
		const FVector Center = At + Rot.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, 0.f)) + FVector(0.f, 0.f, MB.GetExtent().Z + 20.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSWreck), false);
		if (World->OverlapAnyTestByChannel(Center, Rot.Quaternion(), ECC_WorldStatic, FCollisionShape::MakeBox(MB.GetExtent() * FVector(0.9f, 0.9f, 0.7f)), Params))
		{
			return false;
		}
		// Flat where it actually stands (it was moved off the measured spot): the ground under its middle and both
		// ends within 15 cm of the spot, or it would float or sink on a kerb or a step.
		const bool bLongX = MB.GetExtent().X >= MB.GetExtent().Y;
		const FVector LongDir = Rot.RotateVector(bLongX ? FVector::ForwardVector : FVector::RightVector);
		const float LongExt = bLongX ? MB.GetExtent().X : MB.GetExtent().Y;
		const FVector Mid(Center.X, Center.Y, Spot.Z);
		for (const float F : { 0.f, 0.8f, -0.8f })
		{
			const FVector P = Mid + LongDir * LongExt * F;
			FHitResult G;
			if (!World->LineTraceSingleByChannel(G, P + FVector(0.f, 0.f, 150.f), P - FVector(0.f, 0.f, 150.f), ECC_Visibility, Params)
				|| FMath::Abs(G.ImpactPoint.Z - Spot.Z) > 15.f)
			{
				return false;
			}
		}
		// A way past: across a street it must leave at least 1.5 m clear at one end, or it could close an alley.
		bool bWayPast = false;
		for (const float Sign : { 1.f, -1.f })
		{
			const FVector End = Mid + FVector(0.f, 0.f, 90.f) + LongDir * Sign * (LongExt + 10.f);
			if (!World->LineTraceTestByChannel(End, End + LongDir * Sign * 150.f, ECC_Pawn, Params))
			{
				bWayPast = true;
				break;
			}
		}
		if (!bWayPast)
		{
			return false;
		}
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Rot, At - FVector(0.f, 0.f, MB.Min.Z + 3.f)), SP);
		if (!A) { return false; }
		A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		A->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		A->GetStaticMeshComponent()->SetCanEverAffectNavigation(true);
		Placed.Add(Spot);
		return true;
	};
	for (int32 Try = 0; Try < WreckCount * 12 && NumCars < WreckCount; ++Try)
	{
		NumCars += Place(Cars[Rand.RandRange(0, UE_ARRAY_COUNT(Cars) - 1)], true);
	}
	for (int32 Try = 0; Try < BarrierCount * 12 && NumBarriers < BarrierCount; ++Try)
	{
		NumBarriers += Place(Barriers[Rand.RandRange(0, UE_ARRAY_COUNT(Barriers) - 1)], false);
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d wrecked cars and %d barriers put in the streets"), NumCars, NumBarriers);
}

void AZSGameMode_Expedition::SpawnTraffic()
{
	UWorld* World = GetWorld();
	// The Abandoned Cars pack (import_abandoned_cars.py: complex collision, about 1.3x real size, the length along Y).
	static const TCHAR* const Names[] = {
		TEXT("SM_CAR_CompactSedan"), TEXT("SM_CAR_CompactSedan_Rust"), TEXT("SM_CAR_Crossover"), TEXT("SM_CAR_Crossover_Rust"),
		TEXT("SM_Car_Hatchback"), TEXT("SM_Car_Hatchback_Rust"), TEXT("SM_Car_Minivan"), TEXT("SM_Car_Minivan_Rust"), TEXT("SM_Car_Minivan_Taxi"),
		TEXT("SM_Car_Pickup"), TEXT("SM_Car_Pickup_Rust"), TEXT("SM_Car_Pickup_Util"), TEXT("SM_Car_Sedan"), TEXT("SM_Car_Sedan_Rust"),
		TEXT("SM_Car_Sedan_Taxi"), TEXT("SM_CAR_Van"), TEXT("SM_CAR_Van_Cargo"), TEXT("SM_CAR_Van_Rust") };
	static const TCHAR* const PoliceNames[] = { TEXT("SM_Car_Sedan_Police"), TEXT("SM_CAR_CompactSedan_Police"), TEXT("SM_CAR_Crossover_Police"), TEXT("SM_CAR_Van_Cargo_Police") };
	auto Load = [](const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Props/Cars/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	TArray<UStaticMesh*> Civil, Police, Blood;
	for (const TCHAR* N : Names) { if (UStaticMesh* M = Load(N)) { Civil.Add(M); } }
	for (const TCHAR* N : PoliceNames) { if (UStaticMesh* M = Load(N)) { Police.Add(M); } }
	// The game's own blood (the hit splats' atlas and the bleed-out pool): soft-edged, and dark on wet asphalt.
	UMaterialInterface* SplatMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/MI_ZS_BloodSplat.MI_ZS_BloodSplat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* PoolMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/MI_ZS_BloodPool.MI_ZS_BloodPool"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Civil.Num() == 0)
	{
		UE_LOG(LogZS, Log, TEXT("Expedition: no abandoned cars (the pack isn't imported)"));
		return;
	}
	constexpr float Scale = 0.78f;   // the pack's cars at real size
	const float Area = (OperationMax.X - OperationMin.X) * (OperationMax.Y - OperationMin.Y);
	const int32 Want = FMath::Clamp(FMath::RoundToInt(Area / 1.6e8f), 5, 12);
	FRandomStream Rand(FMath::Rand());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSTraffic), false);
	int32 Cars = 0, Stained = 0, Tries = 0;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Stain = [&](const FVector& At, float Size, float Yaw, float Stretch, bool bPool)
	{
		UMaterialInterface* Mat = bPool && PoolMat ? PoolMat : SplatMat;
		if (!Mat) { return; }
		FHitResult G;
		if (!World->LineTraceSingleByChannel(G, At + FVector(0.f, 0.f, 120.f), At - FVector(0.f, 0.f, 200.f), ECC_Visibility, Params) || G.ImpactNormal.Z < 0.85f)
		{
			return;
		}
		// Decals project along X (down here); Roll turns the stain about it, Y/Z are its size on the ground.
		if (ADecalActor* D = World->SpawnActor<ADecalActor>(ADecalActor::StaticClass(), FTransform(G.ImpactPoint), SP))
		{
			// Set after spawning: the decal component's own -90 pitch is folded into a spawn rotation, which would
			// project the stain sideways (a striped red bar).
			D->SetActorRotation(FRotator(-90.f, 0.f, Yaw));
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, D);
			MID->SetScalarParameterValue(TEXT("Frame"), bPool ? 0.f : float(Rand.RandRange(0, 3)));
			D->SetDecalMaterial(MID);
			D->GetDecal()->DecalSize = FVector(14.f, Size * Stretch, Size);   // shallow: the street, not legs or loot standing in it
			D->GetDecal()->SetFadeScreenSize(0.002f);
			D->GetDecal()->MarkRenderStateDirty();
			++Stained;
		}
	};
	while (Jams.Num() < Want && Tries++ < 500)
	{
		const float In = AreaInset(2500.f);
		const FVector2D XY(Rand.FRandRange(OperationMin.X + In, OperationMax.X - In), Rand.FRandRange(OperationMin.Y + In, OperationMax.Y - In));
		FHitResult Down;
		if (!World->LineTraceSingleByChannel(Down, FVector(XY, 30000.f), FVector(XY, -30000.f), ECC_Visibility, Params))
		{
			continue;
		}
		const bool bLand = Down.GetActor() && Down.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape"));
		const FVector C = Down.ImpactPoint;
		if (Down.ImpactNormal.Z < 0.95f || C.Z > 900.f || (!bLand && C.Z > 260.f) || FVector::Dist2D(C, LZ) < 4000.f
			|| (Tower && FVector::Dist2D(C, Tower->GetActorLocation()) < 4000.f)
			|| (ExfilPoint && FVector::Dist2D(C, ExfilPoint->GetActorLocation()) < 3000.f)
			|| Jams.ContainsByPredicate([&C](const FVector& O) { return FVector::Dist2D(O, C) < 6000.f; })
			|| Checkpoints.ContainsByPredicate([&C](const FVector& O) { return FVector::Dist2D(O, C) < 3000.f; }))
		{
			continue;
		}
		bool bHouse = false;
		for (const TWeakObjectPtr<AZSLootHouse>& H : Houses)
		{
			if (H.IsValid() && FVector::Dist2D(H->GetActorLocation(), C) < 1800.f) { bHouse = true; break; }
		}
		if (bHouse) { continue; }
		// A street with room for a queue: a long clear run both ways, two lanes wide.
		const FVector Eye = C + FVector(0.f, 0.f, 100.f);
		auto Clear = [&](const FVector& Dir, float Max)
		{
			FHitResult H;
			return World->LineTraceSingleByChannel(H, Eye, Eye + Dir * Max, ECC_Visibility, Params) ? H.Distance : Max;
		};
		float BestRun = 0.f, Axis = 0.f;
		for (int32 D = 0; D < 8; ++D)
		{
			const FVector Dir = FRotator(0.f, D * 22.5f, 0.f).Vector();
			const float Run = FMath::Min(Clear(Dir, 3000.f), Clear(-Dir, 3000.f));
			if (Run > BestRun) { BestRun = Run; Axis = D * 22.5f; }
		}
		const FVector Along = FRotator(0.f, Axis, 0.f).Vector(), Across = FRotator(0.f, Axis + 90.f, 0.f).Vector();
		const float WL = Clear(-Across, 1600.f), WR = Clear(Across, 1600.f);
		if (BestRun < 1800.f || WL < 400.f || WR < 400.f || WL + WR < 1000.f || WL + WR > 3000.f)
		{
			continue;
		}
		const FVector Mid = C + Across * (WR - WL) * 0.5f;
		const float Half = (WL + WR) * 0.5f;
		// One lane: a queue facing one way, the odd one slewed (it tried to get round), the other lane left open.
		const float Lane = Rand.FRand() < 0.5f ? -1.f : 1.f;
		const float LaneOff = Half * 0.48f;
		const float Heading = Axis + (Lane > 0.f ? 0.f : 180.f);
		const int32 Count = Rand.RandRange(3, 6);
		const bool bPoliceFront = Police.Num() > 0 && Rand.FRand() < 0.35f;
		int32 Here = 0;
		float Cursor = -0.5f * (Count - 1) * 720.f;
		for (int32 k = 0; k < Count; ++k, Cursor += Rand.FRandRange(640.f, 820.f))
		{
			const bool bCop = bPoliceFront && k == Count - 1;
			UStaticMesh* M = bCop ? Police[Rand.RandRange(0, Police.Num() - 1)] : Civil[Rand.RandRange(0, Civil.Num() - 1)];
			const FBox MB = M->GetBoundingBox();
			const FVector Ext = MB.GetExtent() * Scale;   // X width, Y length
			const bool bSlew = bCop || Rand.FRand() < 0.22f;
			const float Slew = bSlew ? Rand.FRandRange(18.f, bCop ? 70.f : 40.f) * (Rand.FRand() < 0.5f ? -1.f : 1.f) : Rand.FRandRange(-5.f, 5.f);
			const float Yaw = Heading - 90.f + Slew;   // the mesh's length (Y) along the street
			// Its footprint across the street must stay in its lane's half (the other lane stays open).
			const float S = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Slew))), Co = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Slew)));
			const float AcrossExt = S * Ext.Y + Co * Ext.X;
			const float Off = FMath::Min(LaneOff, Half - 60.f - AcrossExt);
			if (Off - AcrossExt < -Half * 0.08f) { continue; }
			const FVector At2 = Mid + Along * Cursor + Across * Lane * Off;
			const FQuat Rot = FRotator(0.f, Yaw, 0.f).Quaternion();
			// Flat street under it (middle and both ends), nothing in the way.
			bool bFlat = true;
			float GZ = C.Z;
			for (const float F : { 0.f, 0.85f, -0.85f })
			{
				const FVector P = At2 + Rot.RotateVector(FVector(0.f, Ext.Y * F, 0.f));
				FHitResult G;
				if (!World->LineTraceSingleByChannel(G, FVector(P.X, P.Y, C.Z + 200.f), FVector(P.X, P.Y, C.Z - 300.f), ECC_Visibility, Params)
					|| FMath::Abs(G.ImpactPoint.Z - C.Z) > 12.f || G.ImpactNormal.Z < 0.9f)
				{
					bFlat = false;
					break;
				}
				if (F == 0.f) { GZ = G.ImpactPoint.Z; }
			}
			const FVector Centre = FVector(At2.X, At2.Y, GZ + Ext.Z + 15.f) + Rot.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, 0.f) * Scale);
			// The open lane beside it must be open here too (the street was measured only at the jam's centre): 2 m clear
			// across from its open side, the car's length along.
			const FVector OpenC = At2 - Across * Lane * (AcrossExt + 110.f);
			if (!bFlat || World->OverlapAnyTestByChannel(FVector(OpenC.X, OpenC.Y, GZ + 110.f), FRotator(0.f, Axis, 0.f).Quaternion(), ECC_WorldStatic,
					FCollisionShape::MakeBox(FVector(Ext.Y * 0.8f, 100.f, 80.f)), Params)
				|| World->OverlapAnyTestByChannel(Centre, Rot, ECC_WorldStatic, FCollisionShape::MakeBox(Ext * FVector(0.95f, 0.95f, 0.8f)), Params)
				|| World->OverlapAnyTestByChannel(Centre, Rot, ECC_Pawn, FCollisionShape::MakeBox(Ext), Params))
			{
				continue;
			}
			const FVector Pivot = FVector(At2.X, At2.Y, GZ - MB.Min.Z * Scale - 2.f) - Rot.RotateVector(FVector(MB.GetCenter().X, MB.GetCenter().Y, 0.f) * Scale);
			AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(Rot, Pivot, FVector(Scale)), SP);
			if (!A) { continue; }
			A->Tags.Add(TEXT("ZSTraffic"));
			UStaticMeshComponent* SMC = A->GetStaticMeshComponent();
			SMC->SetMobility(EComponentMobility::Movable);
			SMC->SetStaticMesh(M);
			SMC->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			SMC->SetCanEverAffectNavigation(true);
			++Here;
			// Some didn't get out clean: blood at the door on the open side, dragged off up the street.
			if (bCop || Rand.FRand() < 0.4f)
			{
				const FVector Door = At2 - Across * Lane * (AcrossExt + 70.f);
				Stain(Door, Rand.FRandRange(55.f, 85.f), Rand.FRandRange(0.f, 360.f), 1.f, true);
				const FVector Drag = (Along * (Rand.FRand() < 0.5f ? 1.f : -1.f) - Across * Lane * 0.4f).GetSafeNormal();
				for (int32 t = 1; t <= 4; ++t)
				{
					Stain(Door + Drag * 95.f * t, Rand.FRandRange(35.f, 50.f) * (1.f - 0.12f * t), Rand.FRandRange(0.f, 360.f), 1.f, false);
				}
			}
		}
		if (Here == 0)
		{
			continue;
		}
		Jams.Add(Mid);
		JamAxes.Add(Axis);
		Cars += Here;
		// Where they wait: out in the open lane beside the queue, and at its tail.
		for (const FVector& AmbushWant : { Mid - Across * Lane * Half * 0.45f + Along * Rand.FRandRange(-500.f, 500.f),
			Mid + Along * (Cursor + 600.f) * (Rand.FRand() < 0.5f ? 1.f : -1.f) + Across * Lane * LaneOff })
		{
			// On the street (flat, near the jam's height), not on a car or in the air past a kerb drop.
			FHitResult G;
			if (World->LineTraceSingleByChannel(G, FVector(AmbushWant.X, AmbushWant.Y, C.Z + 200.f), FVector(AmbushWant.X, AmbushWant.Y, C.Z - 300.f), ECC_Visibility, Params)
				&& FMath::Abs(G.ImpactPoint.Z - C.Z) < 60.f && G.ImpactNormal.Z > 0.85f && !(G.GetActor() && G.GetActor()->ActorHasTag(TEXT("ZSTraffic"))))
			{
				AmbushSpots.Add(G.ImpactPoint);
			}
		}
	}
	for (int32 i = AmbushSpots.Num() - 1; i > 0; --i)
	{
		AmbushSpots.Swap(i, Rand.RandRange(0, i));
	}
	// What happened here: blood on the streets away from the cars too - a pool against a wall with a hand smeared down
	// it, or a drag trail into a doorway. About one every 60 m of street, on hard ground.
	int32 Scenes = 0;
	const int32 WantScenes = FMath::Clamp(FMath::RoundToInt(Area / 3.6e7), 12, 40);
	for (int32 Try = 0; Try < WantScenes * 10 && Scenes < WantScenes; ++Try)
	{
		FVector Spot, WallDir;
		if (!FindStreetSpot(Rand, 0.f, Spot, WallDir) || WallDir.IsNearlyZero()
			|| FVector::Dist2D(Spot, LZ) < 3000.f || (ExfilPoint && FVector::Dist2D(Spot, ExfilPoint->GetActorLocation()) < 2500.f))
		{
			continue;
		}
		++Scenes;
		const FVector Out = -WallDir.GetSafeNormal2D();
		BloodScenes.Add(Spot);
		BloodSceneOut.Add(Out);
		Stain(Spot - Out * 20.f, Rand.FRandRange(50.f, 80.f), Rand.FRandRange(0.f, 360.f), 1.f, true);
		if (Rand.FRand() < 0.6f)
		{
			// A trail away from the wall, thinning out.
			const FVector Drag = (Out + FVector::CrossProduct(Out, FVector::UpVector) * Rand.FRandRange(-0.6f, 0.6f)).GetSafeNormal2D();
			const int32 N = Rand.RandRange(2, 5);
			for (int32 t = 1; t <= N; ++t)
			{
				Stain(Spot + Drag * 90.f * t, Rand.FRandRange(30.f, 45.f) * (1.f - 0.1f * t), Rand.FRandRange(0.f, 360.f), 1.f, false);
			}
		}
		if (SplatMat && Rand.FRand() < 0.55f)
		{
			// A smear on the wall, about hand height: the decal projects into the wall.
			FHitResult W;
			const FVector From = Spot + FVector(0.f, 0.f, Rand.FRandRange(70.f, 140.f));
			if (World->LineTraceSingleByChannel(W, From, From + WallDir.GetSafeNormal2D() * 700.f, ECC_Visibility, Params) && FMath::Abs(W.ImpactNormal.Z) < 0.3f)
			{
				FRotator R = (-W.ImpactNormal).Rotation();
				R.Roll = Rand.FRandRange(0.f, 360.f);
				if (ADecalActor* D = World->SpawnActor<ADecalActor>(ADecalActor::StaticClass(), FTransform(W.ImpactPoint), SP))
				{
					D->SetActorRotation(R);
					UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(SplatMat, D);
					MID->SetScalarParameterValue(TEXT("Frame"), float(Rand.RandRange(0, 3)));
					D->SetDecalMaterial(MID);
					const float S = Rand.FRandRange(35.f, 60.f);
					D->GetDecal()->DecalSize = FVector(12.f, S, S * Rand.FRandRange(1.f, 1.6f));
					D->GetDecal()->SetFadeScreenSize(0.002f);
					D->GetDecal()->MarkRenderStateDirty();
					++Stained;
				}
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: abandoned traffic - %d cars in %d jams, %d blood stains (%d street scenes), %d ambush spots (%d tries)"), Cars, Jams.Num(), Stained, Scenes, AmbushSpots.Num(), Tries);
}

void AZSGameMode_Expedition::SpawnFires()
{
	UWorld* World = GetWorld();
	FRandomStream Rand(FMath::Rand());
	// The city's wrecked cars (the pack's SM_destroyed-car1-5) at street level, away from the LZ.
	TArray<TPair<FVector, float>> Spots;   // where, strength
	TArray<FVector> Wrecks;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		const UStaticMeshComponent* C = It->GetStaticMeshComponent();
		const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
		if (!M || !M->GetName().Contains(TEXT("destroyed-car")))
		{
			continue;
		}
		const FBox B = C->Bounds.GetBox();
		const FVector BC = B.GetCenter();
		const bool bInside = IsInOperationArea(BC + FVector(600.f, 600.f, 0.f)) && IsInOperationArea(BC - FVector(600.f, 600.f, 0.f));   // not out past the edge fence
		if (bInside && FVector::Dist2D(BC, LZ) > 3500.f && B.Max.Z < 900.f)
		{
			Wrecks.Add(FVector(B.GetCenter().X, B.GetCenter().Y, B.Min.Z + B.GetSize().Z * 0.55f));
		}
	}
	for (int32 i = Wrecks.Num() - 1; i > 0; --i)
	{
		Wrecks.Swap(i, Rand.RandRange(0, i));
	}
	auto FarEnough = [&Spots](const FVector& P) { return !Spots.ContainsByPredicate([&P](const TPair<FVector, float>& O) { return FVector::Dist2D(O.Key, P) < 4500.f; }); };
	for (const FVector& W : Wrecks)
	{
		if (Spots.Num() >= FireCount * 2 / 3) { break; }
		if (FarEnough(W)) { Spots.Emplace(W, Rand.FRandRange(0.9f, 1.35f)); }
	}
	const int32 FromWrecks = Spots.Num();
	// The rest: debris fires in the street (against a wall where there is one).
	for (int32 Try = 0; Try < 400 && Spots.Num() < FireCount; ++Try)
	{
		FVector Spot, WallDir;
		if (FindStreetSpot(Rand, 1.f, Spot, WallDir) && FVector::Dist2D(Spot, LZ) > 3500.f && FarEnough(Spot))
		{
			Spots.Emplace(Spot + FVector(0.f, 0.f, 10.f), Rand.FRandRange(0.55f, 0.95f));
		}
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const TPair<FVector, float>& S : Spots)
	{
		const FTransform T(FRotator::ZeroRotator, S.Key);
		if (AZSFireSpot* Fire = World->SpawnActorDeferred<AZSFireSpot>(AZSFireSpot::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Fire->Strength = S.Value;
			Fire->FinishSpawning(T);
		}
	}
	// The skyline: a few towering columns from fires deeper in (or beyond) the city, the way a dead city looks from
	// anywhere in it.
	int32 Columns = 0;
	for (int32 Try = 0; Try < 60 && Columns < 5; ++Try)
	{
		const FVector2D XY(Rand.FRandRange(OperationMin.X, OperationMax.X), Rand.FRandRange(OperationMin.Y, OperationMax.Y));
		if (FVector::Dist2D(FVector(XY, 0.f), LZ) < 15000.f)
		{
			continue;
		}
		FHitResult Down;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSSkySmoke), false);
		if (!World->LineTraceSingleByChannel(Down, FVector(XY, 30000.f), FVector(XY, -30000.f), ECC_Visibility, Params))
		{
			continue;
		}
		if (AZSSmokeColumn* Col = World->SpawnActor<AZSSmokeColumn>(AZSSmokeColumn::StaticClass(), Down.ImpactPoint, FRotator::ZeroRotator, SP))
		{
			Col->Size = FVector2D(450.f, 5200.f);
			Col->RiseSpeed = 330.f;
			Col->Life = 32.f;
			Col->Rate = 1.1f;
			Col->Opacity = 0.5f;
			Col->EmberRate = 0.f;
			Col->Wind = FVector(160.f, 70.f, 0.f);
			++Columns;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d fires (%d of %d wrecks), %d skyline smoke columns"), Spots.Num(), FromWrecks, Wrecks.Num(), Columns);
}

void AZSGameMode_Expedition::SpawnValuables()
{
	UWorld* World = GetWorld();
	FRandomStream Rand(FMath::Rand());
	const double StartSeconds = FPlatformTime::Seconds();
	TArray<FVector> Placed;
	int32 Tiers[3] = {};
	int32 Regional = 0;
	int64 Total = 0;
	for (int32 Try = 0; Try < ValuableCount * 60 && Placed.Num() < ValuableCount; ++Try)
	{
		FVector Spot, WallDir;
		if (!FindStreetSpot(Rand, 0.25f, Spot, WallDir)
			|| Placed.ContainsByPredicate([&Spot](const FVector& O) { return FVector::DistSquared(O, Spot) < FMath::Square(450.f); }))
		{
			continue;
		}
		// Deeper into the city (further from the LZ), better finds.
		const float Deep = FMath::Clamp(FVector::Dist2D(Spot, LZ) / 50000.f, 0.f, 1.f);
		const float Roll = Rand.FRand();
		const uint8 Tier = Roll < 0.02f + 0.10f * Deep ? 2 : (Roll < 0.30f + 0.10f * Deep ? 1 : 0);
		const AZSGameState_Survival* LootGS = GetGameState<AZSGameState_Survival>();
		const FZSValuable V = ZSValuableCatalog::Roll(ZSValuableCatalog::Pick(Tier, Rand, LootGS ? LootGS->LootRegion : NAME_None), Rand, LootGS ? LootGS->LootScale : 1.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AZSLootItem* A = World->SpawnActor<AZSLootItem>(AZSLootItem::StaticClass(), Spot + FVector(0.f, 0.f, 21.f), FRotator::ZeroRotator, SP))
		{
			A->Setup(V);
			Placed.Add(Spot);
			++Tiers[Tier];
			Total += V.Value;
			if (const ZSValuableCatalog::FEntry* VE = ZSValuableCatalog::Find(V.Id); VE && VE->Region) { ++Regional; }
		}
	}
	UE_LOG(LogZS, Log, TEXT("Expedition: %d valuables in the city (%d scrap, %d valuable, %d rare; %d of the district's own), $%lld in all, placed in %.0f ms"), Placed.Num(), Tiers[0], Tiers[1], Tiers[2], Regional, Total, (FPlatformTime::Seconds() - StartSeconds) * 1000.0);
}

void AZSGameMode_Expedition::BuildTower(const FVector& Start, const FRotator& StartRotation)
{
	// Behind the drop point (the city is in front), as close as there's a clear, flat site.
	const FVector Back = -StartRotation.Vector().GetSafeNormal2D();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (float D : { 1500.f, 2100.f, 2800.f, 3600.f })
	{
		for (float Off : { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f })
		{
			const FVector C = Start + FRotator(0.f, Off, 0.f).RotateVector(Back) * D;
			if (!IsInOperationArea(C + FVector(1500.f, 1500.f, 0.f)) || !IsInOperationArea(C - FVector(1500.f, 1500.f, 0.f)))
			{
				continue;
			}
			float Ground = 0.f;
			if (!AZSExfilTower::SiteIsClear(GetWorld(), C, StartRotation.Yaw, Ground))
			{
				continue;
			}
			Tower = GetWorld()->SpawnActor<AZSExfilTower>(AZSExfilTower::StaticClass(), FVector(C.X, C.Y, Ground), FRotator(0.f, StartRotation.Yaw, 0.f), SP);
			if (Tower && !Tower->Build())
			{
				Tower->Destroy();
				Tower = nullptr;
			}
			UE_LOG(LogZS, Log, TEXT("Expedition: exfil building %s (%.0f m back, %.0f deg off)"), Tower ? TEXT("built") : TEXT("not built"), D / 100.f, Off);
			return;
		}
	}
	UE_LOG(LogZS, Warning, TEXT("Expedition: no clear site for the exfil building; the radio stands in the field"));
}

void AZSGameMode_Expedition::BeginInsertion()
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (GS)
	{
		GS->InsertionTime = GetWorld()->GetTimeSeconds();
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0); PC && PC->PlayerCameraManager)
	{
		// Out of the dark of the cabin.
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 3.f, FLinearColor::Black, false, false);
	}
	// Dropped on the exfil building's roof, looking out over the city.
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0); PC && PC->GetPawn() && Tower)
	{
		const FRotator Look(0.f, Tower->GetActorRotation().Yaw, 0.f);
		PC->GetPawn()->TeleportTo(Tower->RoofPoint(240.f, 0.f) + FVector(0.f, 0.f, 95.f), Look);   // resets the play bounds
		PC->SetControlRotation(Look);
		// Reachability is measured from the roof from here on (not the PlayerStart in the field below).
		if (AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(PC->GetPawn()); Char && Char->GetZSMovement())
		{
			Char->GetZSMovement()->SetPlayAnchor(Tower->RoofPoint(240.f, 0.f));
		}
	}
	// The helicopter that dropped us lifts away: loud, then fading into the distance.
	if (USoundBase* Rotor = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Expedition/ZS_Helicopter.ZS_Helicopter"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		RotorSound = UGameplayStatics::CreateSound2D(this, Rotor, 1.f, 1.f, 0.f, nullptr, false, false);
		if (RotorSound)
		{
			RotorSound->Play();
			RotorSound->FadeOut(11.f, 0.f);
		}
	}
	// The HUD's insertion card shows the operation and the objective (AZSHUD::DrawExpedition).
}

void AZSGameMode_Expedition::OnRoundStarted(int32 Round)
{
	// Round = threat level. No run tasks here (the operation is the task); a grenade top-up each time it rises.
	// Reaching a threat level counts as reaching that round for the story's "reach round N" chapters.
	if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this)) { Missions->Record(EZSMissionStat::ReachRound, Round); }
	// A harder operation opens at its own threat: that first level is the starting line, not a rise.
	const AZSGameState_Survival* RoundGS = GetGameState<AZSGameState_Survival>();
	if (Round > FMath::Max(1, RoundGS ? RoundGS->StartThreat : 1))
	{
		if (AZSPlayerCharacter* PC = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0))) { PC->AddGrenades(1); }
		Announce(TEXT("ThreatRising"), FText::Format(NSLOCTEXT("ZS", "ThreatUp", "THREAT LEVEL {0}"), FText::AsNumber(Round)), 2,
			NSLOCTEXT("ZS", "ThreatSub", "THEY'RE GETTING STRONGER"));
	}
}

bool AZSGameMode_Expedition::CanCallExfil() const
{
	// 2026-12-15 (owner): no leaving early - the exfil opens once the operation is done (the kills or the haul).
	const AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	return GS && GS->ExfilState == 0 && GS->Phase == EZSRoundPhase::Active && !IsRunOver() && GetWorld()->GetTimeSeconds() >= ExfilReadyTime
		&& (bObjectiveDone || bDevForceExfil);
}

void AZSGameMode_Expedition::CallExfil(bool bForce)
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	bDevForceExfil = bForce;
	const bool bCan = GS && CanCallExfil();
	bDevForceExfil = false;
	if (!bCan)
	{
		return;
	}
	GS->ExfilState = 1;
	GS->ExfilTimeLeft = ExfilHold;
	OutsideTime = 0.f;
	RoundManager->SetSiege(true, LZ);
	if (ExfilPoint)
	{
		ExfilPoint->SetHolding(true);
	}
	// The helicopter comes back: faint at first, louder as the hold runs down.
	if (USoundBase* Rotor = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Expedition/ZS_Helicopter.ZS_Helicopter"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		if (RotorSound) { RotorSound->Stop(); }
		RotorSound = UGameplayStatics::CreateSound2D(this, Rotor, 1.f, 1.f, 0.f, nullptr, false, false);
		if (RotorSound)
		{
			RotorSound->FadeIn(ExfilHold, 1.f);
		}
	}
	Announce(TEXT("ExfilCalled"), NSLOCTEXT("ZS", "ExfilInbound", "EXFIL INBOUND"), 4,
		FText::Format(NSLOCTEXT("ZS", "HoldLZ", "HOLD THE LZ FOR {0} SECONDS"), FText::AsNumber(FMath::RoundToInt(ExfilHold))));
	UE_LOG(LogZS, Log, TEXT("Expedition: exfil called (objective %s, haul $%d, kills %d)"), bObjectiveDone ? TEXT("done") : TEXT("not done"), GS->HaulValue, GS->Kills);
}

void AZSGameMode_Expedition::AddValuable(const FZSValuable& Valuable, const FVector& At)
{
	if (const AZSGameState_Survival* EndGS = GetGameState<AZSGameState_Survival>(); IsRunOver() || !EndGS || EndGS->Phase == EZSRoundPhase::GameOver)
	{
		return;   // the run is over: nothing more goes in the bag
	}
	FZSValuable V = Valuable;
	if (AZSGameState_Survival* DarkGS = GetGameState<AZSGameState_Survival>(); DarkGS && DarkGS->BlackoutState == 2)
	{
		V.Value *= 2;   // found in the blackout
		DarkGS->AddWorldPopup(At + FVector(0.f, 0.f, 60.f), NSLOCTEXT("ZS", "DarkDouble", "x2 BLACKOUT"), FLinearColor(0.55f, 0.75f, 1.f), 1.2f);
	}
	Haul.Add(V);
	if (Haul.Num() == 1)
	{
		// The core rule, once, the moment it starts to matter.
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get()) { AZSHUD::Toast(PC->GetPawn(), NSLOCTEXT("ZS", "FirstLoot", "Exfil to keep your loot - die and it's lost.")); }
		}
	}
	if (AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>())
	{
		GS->HaulValue += V.Value;
		GS->HaulItems = Haul.Num();
		UE_LOG(LogZS, Log, TEXT("Expedition: took %s ($%d), haul %d items $%d"), *V.Name, V.Value, GS->HaulItems, GS->HaulValue);
	}
	CheckObjective();
}

void AZSGameMode_Expedition::CheckObjective()
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (bObjectiveDone || !GS)
	{
		return;
	}
	const bool bKills = GS->Kills >= KillTarget;
	const bool bValue = GS->HaulValue >= ValueTarget;
	if (!bKills && !bValue)
	{
		return;
	}
	bObjectiveDone = true;
	GS->bObjectiveDone = true;
	Announce(TEXT("ObjectiveComplete"), NSLOCTEXT("ZS", "ObjDone", "OBJECTIVE COMPLETE"), 5,
		bKills ? NSLOCTEXT("ZS", "ObjDoneKills", "THE DISTRICT IS CLEAR ENOUGH - GET TO THE LZ")
			: NSLOCTEXT("ZS", "ObjDoneValue", "THAT'S A HAUL - GET TO THE LZ"));
	UE_LOG(LogZS, Log, TEXT("Expedition: objective complete (%s) at %.0f s"), bKills ? TEXT("kills") : TEXT("value"), GS->RunTime);
}

void AZSGameMode_Expedition::StopRotor(float FadeTime)
{
	if (RotorSound && RotorSound->IsPlaying())
	{
		if (FadeTime > 0.f) { RotorSound->FadeOut(FadeTime, 0.f); }
		else { RotorSound->Stop(); }
	}
}

void AZSGameMode_Expedition::EndPlay(const EEndPlayReason::Type Reason)
{
	StopRotor(0.f);
	Super::EndPlay(Reason);
}

void AZSGameMode_Expedition::AbandonRun()
{
	const AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (GS && GS->ExfilState == 2 && !IsRunOver())
	{
		EndRun(EZSRunOutcome::Won);   // already aboard
		return;
	}
	Super::AbandonRun();
}

void AZSGameMode_Expedition::AbortExfil()
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS || GS->ExfilState != 1)
	{
		return;
	}
	GS->ExfilState = 0;
	GS->bOutsideLZ = false;
	ExfilReadyTime = GetWorld()->GetTimeSeconds() + ExfilCooldown;
	RoundManager->SetSiege(false);
	if (ExfilPoint)
	{
		ExfilPoint->SetHolding(false);
	}
	StopRotor(4.f);
	Announce(TEXT("ExfilAborted"), NSLOCTEXT("ZS", "ExfilAborted", "EXFIL ABORTED"), 4, NSLOCTEXT("ZS", "ExfilAbortedSub", "THE BIRD WON'T WAIT FOR AN EMPTY LZ - CALL IT AGAIN FROM THE RADIO"));
	UE_LOG(LogZS, Log, TEXT("Expedition: exfil aborted (left the LZ)"));
}

void AZSGameMode_Expedition::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsRunOver())
	{
		// Died during the hold (or any other end but extraction): the bird leaves without you.
		if (ExtractTimer < 0.f && !bRotorReleased)
		{
			bRotorReleased = true;
			StopRotor(2.f);
		}
		return;
	}
	CheckObjective();
	TickExfil(DeltaSeconds);
	// Ash drifting down round the player (from the fires), slow and sideways in the wind.
	AshAcc += DeltaSeconds * 14.f;
	if (AshAcc >= 1.f)
	{
		const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>();
		const FVector CamAt = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		// Under a roof or an overhang: no ash (checked once a second, straight up 30 m).
		if (PC && PC->PlayerCameraManager && GetWorld()->GetTimeSeconds() - AshRoofCheckAt > 1.f)
		{
			AshRoofCheckAt = GetWorld()->GetTimeSeconds();
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSAshRoof), false, PC->GetPawn());
			bAshCovered = GetWorld()->LineTraceTestByChannel(CamAt, CamAt + FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params);
		}
		if (bAshCovered)
		{
			AshAcc = 0.f;
		}
		else if (PC && PC->PlayerCameraManager && FX)
		{
			const FVector Cam = CamAt;
			const FVector Fwd = PC->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D();
			while (AshAcc >= 1.f)
			{
				AshAcc -= 1.f;
				// Mostly in front of the camera (where it's seen), 1-14 m out, above eye level so it falls through view.
				const FVector At = Cam + Fwd * FMath::FRandRange(100.f, 1400.f) + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(0.f, 700.f)
					+ FVector(0.f, 0.f, FMath::FRandRange(50.f, 450.f));
				const float Grey = FMath::FRandRange(0.05f, 0.16f);
				FX->SpawnSmoke(At, FVector(FMath::FRandRange(30.f, 70.f), FMath::FRandRange(10.f, 40.f), FMath::FRandRange(-45.f, -25.f)),
					FMath::FRandRange(1.4f, 2.6f), FMath::FRandRange(1.2f, 2.2f), FMath::FRandRange(5.f, 8.f), FLinearColor(Grey, Grey * 0.97f, Grey * 0.94f), 0.75f);
			}
		}
	}
	LootCheckTimer -= DeltaSeconds;
	if (LootCheckTimer <= 0.f)
	{
		LootCheckTimer = 1.f;
		VerifyNearbyLoot();
	}
}

void AZSGameMode_Expedition::VerifyNearbyLoot()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	FNavLocation PlayerNav;
	if (!Player || !Data || !Nav->ProjectPointToNavigation(Player->GetActorLocation(), PlayerNav, FVector(200.f, 200.f, 300.f), Data))
	{
		return;
	}
	// Only judge from solid ground once the NavMesh round the player has finished building (tiles still coming in,
	// or the player on a cut-off patch, would make reachable loot look unreachable).
	const AZSPlayerCharacter* PlayerChar = Cast<AZSPlayerCharacter>(Player);
	const UZSMovementComponent* Move = PlayerChar ? PlayerChar->GetZSMovement() : nullptr;
	++LootChecks;
	if (LootChecks % 120 == 0)
	{
		UE_LOG(LogZS, Log, TEXT("Expedition: loot reach check ran %d of the last 120 s"), LootChecksRun);
		LootChecksRun = 0;
	}
	if (Nav->IsNavigationBuildInProgress() || !Move || !Move->IsMovingOnGround()
		|| !Move->IsReachableGround(Player->GetActorLocation() - FVector(0.f, 0.f, Move->GetCharacterOwner()->GetSimpleCollisionHalfHeight())))
	{
		return;
	}
	++LootChecksRun;
	TArray<AZSLootItem*> Unreachable;
	int32 Checks = 0;
	for (const TWeakObjectPtr<AZSLootItem>& Weak : AZSLootItem::GetAll())
	{
		AZSLootItem* Item = Weak.Get();
		// Well inside the player's 75 m NavMesh circle, so the tiles round it have had time to build.
		if (!Item || Item->bReachChecked || FVector::Dist2D(Item->GetActorLocation(), Player->GetActorLocation()) > 4500.f)
		{
			continue;
		}
		if (++Checks > 6)
		{
			break;
		}
		bool bOk = false;
		FNavLocation ItemNav;
		if (Nav->ProjectPointToNavigation(Item->GetActorLocation(), ItemNav, FVector(120.f, 120.f, 200.f), Data))
		{
			FPathFindingQuery Query(this, *Data, PlayerNav.Location, ItemNav.Location);
			Query.SetAllowPartialPaths(false);
			bOk = Nav->TestPathSync(Query);
		}
		if (bOk)
		{
			Item->bReachChecked = true;
		}
		else if (++Item->ReachFails >= 8)
		{
			Unreachable.Add(Item);
		}
	}
	for (AZSLootItem* Item : Unreachable)
	{
		UE_LOG(LogZS, Log, TEXT("Expedition: removed unreachable %s at %s"), *Item->GetValuable().Name, *Item->GetActorLocation().ToCompactString());
		Item->Destroy();
	}
	// The containers the same way (a few per check).
	TArray<AZSLootCrate*> DeadCrates;
	Checks = 0;
	for (const TWeakObjectPtr<AZSLootCrate>& Weak : AZSLootCrate::GetAll())
	{
		AZSLootCrate* Crate = Weak.Get();
		if (!Crate || Crate->bReachChecked || Crate->IsOpened() || FVector::Dist2D(Crate->GetActorLocation(), Player->GetActorLocation()) > 4500.f)
		{
			continue;
		}
		if (++Checks > 4)
		{
			break;
		}
		bool bOk = false;
		FNavLocation CrateNav;
		// From the side facing the player (80 cm out), so a crate against a wall never projects through it.
		const FVector Front = Crate->GetActorLocation() + (Player->GetActorLocation() - Crate->GetActorLocation()).GetSafeNormal2D() * 80.f;
		if (Nav->ProjectPointToNavigation(Front, CrateNav, FVector(140.f, 140.f, 260.f), Data))
		{
			FPathFindingQuery Query(this, *Data, PlayerNav.Location, CrateNav.Location);
			Query.SetAllowPartialPaths(false);
			bOk = Nav->TestPathSync(Query);
		}
		if (bOk)
		{
			Crate->bReachChecked = true;
		}
		else if (++Crate->ReachFails >= 8)
		{
			DeadCrates.Add(Crate);
		}
	}
	for (AZSLootCrate* Crate : DeadCrates)
	{
		UE_LOG(LogZS, Log, TEXT("Expedition: removed unreachable %s at %s"), *Crate->GetKindName().ToString(), *Crate->GetActorLocation().ToCompactString());
		Crate->Destroy();
	}
	// The ammo caches too (the LZ's is the first and always reachable).
	for (int32 i = SupplyCaches.Num() - 1; i >= 1; --i)
	{
		AActor* Crate = SupplyCaches[i].Get();
		int32& State = CacheReach.FindOrAdd(SupplyCaches[i], 0);
		if (!Crate || State < 0 || FVector::Dist2D(Crate->GetActorLocation(), Player->GetActorLocation()) > 4500.f)
		{
			continue;
		}
		bool bOk = false;
		FNavLocation CrateNav;
		if (Nav->ProjectPointToNavigation(Crate->GetActorLocation(), CrateNav, FVector(160.f, 160.f, 200.f), Data))
		{
			FPathFindingQuery Query(this, *Data, PlayerNav.Location, CrateNav.Location);
			Query.SetAllowPartialPaths(false);
			bOk = Nav->TestPathSync(Query);
		}
		if (bOk)
		{
			State = -1;
		}
		else if (++State >= 8)
		{
			UE_LOG(LogZS, Log, TEXT("Expedition: removed unreachable ammo cache at %s"), *Crate->GetActorLocation().ToCompactString());
			CacheReach.Remove(SupplyCaches[i]);
			SupplyCaches.RemoveAt(i);
			Crate->Destroy();
		}
	}
}

void AZSGameMode_Expedition::TickExfil(float DeltaSeconds)
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS)
	{
		return;
	}
	if (ExtractTimer >= 0.f)
	{
		ExtractTimer -= DeltaSeconds;
		if (ExtractTimer < 0.f)
		{
			EndRun(EZSRunOutcome::Won);
		}
		return;
	}
	if (GS->ExfilState != 1)
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bClose = Player && (Tower ? Tower->IsInHoldZone(Player->GetActorLocation()) : FVector::Dist2D(Player->GetActorLocation(), LZ) <= ExfilRadius);
	GS->bOutsideLZ = !bClose;
	if (!bClose)
	{
		// The clock holds while you're away from the LZ; stay away too long and the exfil is called off (the siege
		// only spawns round the LZ, so walking off mid-hold must not leave the rest of the city empty).
		OutsideTime += DeltaSeconds;
		if (OutsideTime >= ExfilAbortTime)
		{
			AbortExfil();
			return;
		}
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now - LastOutsideWarn > 6.f)
		{
			LastOutsideWarn = Now;
			AZSHUD::Toast(Player, FText::Format(Tower ? NSLOCTEXT("ZS", "BackToRoof", "Get back on the roof - the exfil leaves in {0} s")
				: NSLOCTEXT("ZS", "BackToLZ", "Get back to the LZ - the exfil leaves in {0} s"), FText::AsNumber(FMath::CeilToInt(ExfilAbortTime - OutsideTime))));
		}
		return;
	}
	OutsideTime = 0.f;
	GS->ExfilTimeLeft = FMath::Max(0.f, GS->ExfilTimeLeft - DeltaSeconds);
	if (GS->ExfilTimeLeft <= 0.f)
	{
		Extract();
	}
}

void AZSGameMode_Expedition::Extract()
{
	AZSGameState_Survival* GS = GetGameState<AZSGameState_Survival>();
	if (!GS)
	{
		return;
	}
	GS->ExfilState = 2;
	RoundManager->SetSiege(false);
	StopRotor(1.8f);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* P = PC->GetPawn())
		{
			P->SetCanBeDamaged(false);   // aboard
		}
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 1.6f, FLinearColor::Black, false, true);
		}
	}
	if (bObjectiveDone)
	{
		AddReward(CompletionXP, CompletionCash, NSLOCTEXT("ZS", "OpComplete", "OPERATION COMPLETE"), true);
	}
	Announce(TEXT("Extracted"), NSLOCTEXT("ZS", "Extracted", "EXTRACTED"), 5, FText::Format(NSLOCTEXT("ZS", "ExtractedSub", "{0} VALUABLES WORTH ${1} BROUGHT HOME"),
		FText::AsNumber(GS->HaulItems), FText::AsNumber(GS->HaulValue)));
	ExtractTimer = 1.8f;
	UE_LOG(LogZS, Log, TEXT("Expedition: extracted with %d valuables ($%d), %d kills, objective %s"), GS->HaulItems, GS->HaulValue, GS->Kills, bObjectiveDone ? TEXT("done") : TEXT("not done"));
}

void AZSGameMode_Expedition::FillRunStats(FZSRunStats& Stats) const
{
	Stats.bExpedition = true;
	Stats.bObjectiveDone = bObjectiveDone;
	Stats.Haul = Haul;
}
