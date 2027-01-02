#include "Raid/ZSGameMode_Raid.h"
#include "Framework/Application/SlateApplication.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGameUserSettings.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "RenderTimer.h"
#include "Core/ZSCost.h"
#include "DynamicRHI.h"
#include "Raid/ZSRaidGunFX.h"
#include "Seal/ZSGameMode_Seal.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "UObject/UObjectIterator.h"
#include "Components/MeshComponent.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Seal/ZSStreetLife.h"
#include "Raid/ZSRaidCompound.h"
#include "NavigationPath.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponTypes.h"
#include "HAL/PlatformMemory.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/StrongObjectPtr.h"
#include "Kismet/GameplayStatics.h"
#include "Profile/ZSProfileSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Raid/ZSRaidCivilian.h"
#include "Seal/ZSSealRocket.h"
#include "World/ZSGrenade.h"
#include "Player/ZSPlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Interaction/ZSInteractionComponent.h"
#include "Raid/ZSRaidGunPickup.h"
#include "Player/ZSCameraComponent.h"
#include "Player/ZSCoverComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Movement/ZSMovementComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "RHIShaderPlatform.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Profile/ZSSaveGame.h"
#include "Misc/Paths.h"
#include "Zombieshooter.h"

void ZSRaidFarTest(class AZSPlayerCharacter* Me, class APlayerController* PC, float Metres, float Side);
void ZSRaidWallTest(class AZSPlayerCharacter* Me, class APlayerController* PC, int32 Count, int32 Every);

AZSGameMode_Raid::AZSGameMode_Raid()
{
	GameStateClass = AZSGameState_Raid::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

void AZSGameMode_Raid::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The ground first: it has to be there (with collision) before the player is placed on it.
	AZSRaidTerrain::SetWarTheatre(false);   // (the desert: 1947's own game mode does not come here)
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Terrain = World->SpawnActor<AZSRaidTerrain>(AZSRaidTerrain::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Terrain)
	{
		Terrain->Build();
	}
	Compound = World->SpawnActor<AZSRaidCompound>(AZSRaidCompound::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	// (Loaded now, not when the Broker's papers are laid out mid-fight: a load then stalls a frame.)
	for (const TCHAR* Path : { TEXT("/Game/UndergroundBunker/Meshes/SM_Book_1.SM_Book_1"), TEXT("/Game/UndergroundBunker/Meshes/SM_Paper01.SM_Paper01"),
		TEXT("/Game/UndergroundBunker/Meshes/SM_Paper03.SM_Paper03") })
	{
		if (UObject* A = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { KeptAssets.Add(A); }
	}
	{
		// The M1134 too, ride in or not: it comes for the extraction, and loading its parts then stalled half a second.
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Found;
		Registry.GetAssetsByPath(FName(TEXT("/Game/ZS_Imported/Props/M1134/Parts")), Found, false);
		for (const FAssetData& A : Found)
		{
			if (A.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
			{
				if (UObject* M = A.GetAsset()) { KeptAssets.Add(M); }
			}
		}
	}
	if (Compound)
	{
		Compound->Build();
	}
	// The firefight's sounds, strikes and blood off the disk now, behind the loading card, not at first contact.
	ZSRaidGunFX::Warm(this);
	if (UZSBloodSubsystem* Blood = World->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->WarmPackBlood();
	}
	// The drop-off: behind the ridge, facing north toward the compound.
	const FVector Start = AZSRaidTerrain::OnGround(ZSRaidLayout::DropOff, 110.f);
	RaidStart = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Start, FRotator::ZeroRotator, Params);
	UE_LOG(LogZS, Log, TEXT("Raid: Operation Ember Tide. Start at %s."), *Start.ToCompactString());
}

AActor* AZSGameMode_Raid::ChoosePlayerStart_Implementation(AController* Player)
{
	if (RaidStart)
	{
		return RaidStart;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

static TAutoConsoleVariable<float> CVarTestSoak(TEXT("zs.Test.Soak"), 0.f, TEXT("Tests: one mission after another in the same game; a mission longer than so many seconds is called off (0 = off)."));
static TAutoConsoleVariable<float> CVarRaidHitchMs(TEXT("zs.Raid.HitchMs"), 150.f,
	TEXT("Tests (QA round 5): a frame longer than this many ms is logged as \"Raid hitch\" with the mission time (150; 50 finds the smaller stutters)."));

void AZSGameMode_Raid::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		if (!IsMissionOver() && !IsOutro())
		{
			GS->MissionTime += DeltaSeconds;
		}
	}
	TickMission(DeltaSeconds);
	TickGarrison(DeltaSeconds);
	TickCivilians(DeltaSeconds);
	TickMuzzleDiscipline(DeltaSeconds);
	TickFireLanes(DeltaSeconds);
	TickCasualties(DeltaSeconds);
	TickAudio(DeltaSeconds);
	TickSquad(DeltaSeconds);
	// Tests: the frame rate, in real time.
	const FString Costs = FZSCost::Take();
	++DevFrames;
	DevFrameTime += FApp::GetDeltaTime();
	DevWorstFrame = FMath::Max(DevWorstFrame, float(FApp::GetDeltaTime()));
	// (Each hitch, with when it came, so a slow frame can be traced to what was happening: a spawn, a first effect.)
	if (FApp::GetDeltaTime() * 1000.0 > CVarRaidHitchMs.GetValueOnGameThread() && DevFrames > 30)
	{
		const AZSGameState_Raid* HitchGS = GetGameState<AZSGameState_Raid>();
		UE_LOG(LogZS, Log, TEXT("Raid hitch: %.0f ms, %.1f s into the mission (phase %d). Game %.0f, render %.0f, GPU %.0f ms; %s."), FApp::GetDeltaTime() * 1000.0, HitchGS ? double(HitchGS->MissionTime) : DevFrameTime,   // (the mission clock: DevFrameTime restarts at each "ZSRaid fps")
			HitchGS ? int32(HitchGS->Phase) : -1, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), *Costs);
	}
	// The debrief's count of the hits the leader took.
	if (const AZSPlayerCharacter* Mine = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)); Mine && Mine->GetHealthComponent())
	{
		const float Hp = Mine->GetHealthComponent()->IsDead() ? 0.f : Mine->GetHealthComponent()->GetHealth();
		AZSGameState_Raid* TallyGS = GetGameState<AZSGameState_Raid>();
		if (TallyGS && bMissionStarted && !bMissionOff && !IsMissionOver() && TallyLastHealth >= 0.f && Hp < TallyLastHealth - 0.5f)
		{
			++TallyGS->Tally.HitsTaken;
		}
		TallyLastHealth = Hp;
	}
#if !UE_BUILD_SHIPPING
	// Tests: every hit the player takes, and how many it took to kill.
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)); Me && Me->GetHealthComponent())
	{
		const float Hp = Me->GetHealthComponent()->IsDead() ? 0.f : Me->GetHealthComponent()->GetHealth();
		if (Hp < DevLastHealth - 0.5f)
		{
			++DevHitsTaken;
			UE_LOG(LogZS, Log, TEXT("Raid: you are hit (%d since last healthy): %.0f -> %.0f%s"), DevHitsTaken, DevLastHealth, Hp, Hp <= 0.f ? TEXT(" - dead") : TEXT(""));
		}
		else if (Hp >= Me->GetHealthComponent()->MaxHealth - 0.5f)
		{
			DevHitsTaken = 0;
		}
		DevLastHealth = Hp;
	}
	if (BotMode != 0)
	{
		TickBot(DeltaSeconds);
	}
	if (DevWalk != 0.f)
	{
		if (APawn* Walker = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			Walker->AddMovementInput(FRotator(0.f, Walker->GetControlRotation().Yaw, 0.f).Vector(), DevWalk);
		}
	}
	if (const float Soak = CVarTestSoak.GetValueOnGameThread(); Soak > 0.f && DevSoakStage < 2)
	{
		// (One mission after another in the same game, for hours: what it leaves behind each time goes to the log.)
		AZSPlayerController* Mine = Cast<AZSPlayerController>(GetWorld()->GetFirstPlayerController());
		const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
		if (Mine && GS && !IsMissionOver() && GS->MissionTime > Soak && DevSoakStage == 0) { DevSoakStage = 1; UE_LOG(LogZS, Log, TEXT("SOAK: called off after %.0f s."), GS->MissionTime); DevCommand(Mine, TEXT("end"), 0.f, 0.f, 0.f); }
		else if (Mine && GS && IsMissionOver() && GetWorld()->GetTimeSeconds() - GS->EndTime > 9.f)
		{
			DevSoakStage = 2;
			static int32 Played = 0;
			const FPlatformMemoryStats Mem = FPlatformMemory::GetStats();
			UE_LOG(LogZS, Log, TEXT("SOAK: mission %d over (%s, %.0f s, %d by you, %d by the team); %.0f MB in use, %d objects."), ++Played, GS->Phase == EZSRaidPhase::Success ? TEXT("won") : TEXT("lost"), GS->MissionTime,
				GS->KillsByYou, GS->KillsBySquad, Mem.UsedPhysical / 1048576.0, GUObjectArray.GetObjectArrayNumMinusAvailable());
			LogFrameRate(TEXT("the whole mission"));
			Mine->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter, IE_Pressed, 1.f));
			Mine->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter, IE_Released, 0.f));
		}
	}
	if (bDevQuitWhenOver && IsMissionOver())
	{
		const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const float Since = GS ? GetWorld()->GetTimeSeconds() - GS->EndTime : 0.f;
		if (PC && DevQuitStage == 0 && Since > 4.f)
		{
			DevQuitStage = 1;
			UE_LOG(LogZS, Log, TEXT("Raid result: %s after %.0f s; guards down %d of %d (you %d, the squad %d); Broker %s; squad %d of %d up"),
				GS->Phase == EZSRaidPhase::Success ? TEXT("SUCCESS") : TEXT("FAILED"), GS->MissionTime, GS->GuardsDown, GS->GuardsTotal, GS->KillsByYou, GS->KillsBySquad,
				GS->bConfirmed ? TEXT("confirmed") : (GS->bBrokerDown ? TEXT("down") : TEXT("alive")), GS->SquadUp, GS->SquadTotal);
			LogSquadStats();
			LogFrameRate(TEXT("the whole mission"));
			UE_LOG(LogZS, Log, TEXT("Raid balance: %d of your rounds into the %d men you put down (%.1f each); you fired %d, %d on target; you were hit %d times; alarm at %.0f s, gate at %.0f s."),
				DevKillRounds, DevKillsCounted, DevKillsCounted > 0 ? float(DevKillRounds) / DevKillsCounted : 0.f, GS->Tally.Rounds, GS->Tally.RoundsOnTarget, GS->Tally.HitsTaken,
				GS->Tally.AlarmAt, GS->Tally.GateTime);
			PC->ConsoleCommand(TEXT("shot"));
		}
		else if (PC && DevQuitStage == 1 && Since > 6.f)
		{
			DevQuitStage = 2;
			PC->ConsoleCommand(TEXT("quit"));
		}
	}
	if (DevTurnLeft != 0.f)
	{
		// "ZSRaid turn": swing the first player's view.
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const float Step = FMath::Sign(DevTurnLeft) * FMath::Min(FMath::Abs(DevTurnLeft), FMath::Abs(DevTurnRate) * DeltaSeconds);
		DevTurnLeft = PC ? DevTurnLeft - Step : 0.f;
		if (PC)
		{
			PC->SetControlRotation(PC->GetControlRotation() + FRotator(0.f, Step, 0.f));
		}
	}
#endif
#if !UE_BUILD_SHIPPING
	// Once, when the NavMesh has finished building (or after 45 s): say whether it reached the ground (the tests read
	// this line).
	UNavigationSystemV1* Nav = bNavChecked ? nullptr : FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const float Time = GetWorld()->GetTimeSeconds();
	if (!bNavChecked && Time > 3.f && (Time > 45.f || !Nav || !Nav->IsNavigationBuildInProgress()))
	{
		bNavChecked = true;
		int32 Found = 0;
		const FVector2D Probes[] = { ZSRaidLayout::DropOff, ZSRaidLayout::Extraction, FVector2D(-5200.f, 0.f), FVector2D(-13500.f, 600.f) };
		if (Nav)
		{
			for (const FVector2D& P : Probes)
			{
				FNavLocation Loc;
				Found += Nav->ProjectPointToNavigation(AZSRaidTerrain::OnGround(P), Loc, FVector(300.f, 300.f, 400.f)) ? 1 : 0;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Raid: NavMesh under %d of %d probe points (%.1f s in)."), Found, int32(UE_ARRAY_COUNT(Probes)), Time);
	}
#endif
}

// ---- Everyone with a gun ----------------------------------------------------------------------------------------

void AZSGameMode_Raid::RegisterSoldier(AZSRaidSoldier* Soldier)
{
	if (Soldier)
	{
		Soldiers.AddUnique(Soldier);
	}
}

void AZSGameMode_Raid::UnregisterSoldier(AZSRaidSoldier* Soldier)
{
	Soldiers.Remove(Soldier);
}

FVector AZSGameMode_Raid::BesideLoose(const FHitResult& Hit, const FVector& Ground, const FString& Who) const
{
	// Never on top of or inside something loose - pots, a table, a crate: beside it, on the same floor, where he has room.
	auto Thing = [](const FHitResult& H) -> const UStaticMesh*
	{
		const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(H.GetComponent());
		const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
		return M && M->GetBounds().BoxExtent.GetMax() < 170.f && M->GetBounds().BoxExtent.Z > 12.f ? M : nullptr;      // (a paving slab is a floor)
	};
	auto Clear = [this](const FVector& Feet) { return !GetWorld()->OverlapBlockingTestByChannel(Feet + FVector(0.f, 0.f, 104.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.f, 88.f)); };
	const UStaticMesh* On = Hit.bBlockingHit ? Thing(Hit) : nullptr;
	if (!On)
	{
		// (On the floor, but standing in the middle of a thing the ray fell past: between the pots.)
		TArray<FOverlapResult> Round;
		GetWorld()->OverlapMultiByObjectType(Round, Ground + FVector(0.f, 0.f, 60.f), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeCapsule(44.f, 48.f));
		for (const FOverlapResult& O : Round)
		{
			const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(O.GetComponent());
			if (C && C->GetStaticMesh() && C->GetStaticMesh()->GetBounds().BoxExtent.GetMax() < 170.f && C->GetStaticMesh()->GetBounds().BoxExtent.Z > 12.f) { On = C->GetStaticMesh(); break; }
		}
	}
	if (!On) { return Ground; }
	for (int32 i = 0; i < 48; ++i)
	{
		const FVector P = Ground + FRotator(0.f, i * 45.f + (i / 8) * 22.f, 0.f).Vector() * (45.f + 32.f * (i / 8));
		FHitResult Down, Wall;
		if (!GetWorld()->LineTraceSingleByChannel(Down, P + FVector(0.f, 0.f, 120.f), P - FVector(0.f, 0.f, 150.f), ECC_Visibility) || Thing(Down) || Down.ImpactNormal.Z < 0.8f || FMath::Abs(Down.ImpactPoint.Z - Ground.Z) > 90.f || !Clear(Down.ImpactPoint)) { continue; }
		// (The same room: nothing between the two.)
		if (GetWorld()->LineTraceSingleByChannel(Wall, Ground + FVector(0.f, 0.f, 130.f), Down.ImpactPoint + FVector(0.f, 0.f, 130.f), ECC_Visibility)) { continue; }
		UE_LOG(LogZS, Log, TEXT("Raid: %s was to stand on %s at %s: put %.0f cm to the side."), *Who, *On->GetName(), *Ground.ToCompactString(), FVector::Dist2D(Ground, Down.ImpactPoint));
		return Down.ImpactPoint;
	}
	UE_LOG(LogZS, Warning, TEXT("Raid: %s stands on %s at %s and there is no room beside it."), *Who, *On->GetName(), *Ground.ToCompactString());
	return Ground;
}

AZSRaidSoldier* AZSGameMode_Raid::SpawnSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Body, FName GunId, const FText& CallSign, bool bLeader, float Toughness, const FString& Wears)
{
	// On the floor at that height (a roof, a tower's deck, a room), else on the sand.
	FVector Ground(Where.X, Where.Y, AZSRaidTerrain::HeightAt(Where.X, Where.Y));
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Where.X, Where.Y, Where.Z + 150.f), FVector(Where.X, Where.Y, Where.Z - 300.f), ECC_Visibility))
	{
		Ground = Hit.ImpactPoint;
	}
	else if (Where.Z > Ground.Z + 150.f)
	{
		UE_LOG(LogZS, Warning, TEXT("Raid: no floor under %s for %s: he is put on the sand below."), *Where.ToCompactString(), *CallSign.ToString());
	}
	Ground = BesideLoose(Hit, Ground, CallSign.ToString());
	if (AZSRaidTerrain::IsSealTheatre() && Team == EZSRaidTeam::Hostile)
	{
		// Nobody starts inside a wall (a patrol's corner lay on one, and he crouched through it): the nearest clear ground at his own height.
		auto Clear = [this](const FVector& Feet)
		{
			return !GetWorld()->OverlapAnyTestByObjectType(Feet + FVector(0.f, 0.f, 105.f), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeCapsule(20.f, 68.f));
		};
		if (!Clear(Ground))
		{
			bool bFound = false;
			for (const float Out : { 60.f, 110.f, 170.f, 240.f })
			{
				for (int32 k = 0; k < 8 && !bFound; ++k)
				{
					const FVector P = Ground + FRotator(0.f, Yaw + 45.f * k, 0.f).RotateVector(FVector(Out, 0.f, 0.f));
					FHitResult Floor;
					if (!GetWorld()->LineTraceSingleByChannel(Floor, P + FVector(0.f, 0.f, 150.f), P - FVector(0.f, 0.f, 150.f), ECC_Visibility)
						|| Floor.ImpactNormal.Z < 0.75f || FMath::Abs(Floor.ImpactPoint.Z - Ground.Z) > 20.f + 0.35f * Out || !Clear(Floor.ImpactPoint)) { continue; }
					UE_LOG(LogZS, Log, TEXT("Raid: %s would start inside something at %s: %.0f cm to the side."), *CallSign.ToString(), *Ground.ToCompactString(), Out);
					Ground = Floor.ImpactPoint;
					bFound = true;
				}
				if (bFound) { break; }
			}
			if (!bFound) { UE_LOG(LogZS, Warning, TEXT("Raid: %s starts inside something at %s and there is no clear ground near it."), *CallSign.ToString(), *Ground.ToCompactString()); }
		}
	}
	const FTransform At(FRotator(0.f, Yaw, 0.f), Ground + FVector(0.f, 0.f, 96.f));
	AZSRaidSoldier* S = GetWorld()->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!S)
	{
		return nullptr;
	}
	S->Team = Team;
	S->BodyIndex = Body;
	S->GunId = GunId;
	S->CallSign = CallSign;
	S->bLeader = bLeader;
	S->Toughness = Toughness;
	S->Wears = Wears;
	S->FinishSpawning(At);
	return S;
}

static TAutoConsoleVariable<float> CVarRaidHitSpacing(TEXT("zs.Raid.HitSpacing"), 1.f,
	TEXT("Raid: the least time between two hits on the team leader, by how far away the shooter is: 0.25 s under 15 m, 0.8 s at 30 m, 1.8 s at 45 m, 3.1 s at 60 m, 4.7 s at 75 m, 6 s past 90 m, times this. 0 = no limit (every round on target lands)."));
static TAutoConsoleVariable<int32> CVarRaidAimedShooters(TEXT("zs.Raid.AimedShooters"), 3,
	TEXT("Raid: how many guards at once shoot to hit any one man (the rest fire wide). 0 = all of them."));

bool AZSGameMode_Raid::ClaimAimedShot(AZSRaidSoldier* Shooter, AActor* Target)
{
	const int32 Max = AimedShootersHere > 0 ? AimedShootersHere : CVarRaidAimedShooters.GetValueOnGameThread();
	if (!Shooter || !Target || Max <= 0 || Shooter->Team != EZSRaidTeam::Hostile)
	{
		return true;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Shooter->AimedAt.Get() == Target && Now < Shooter->AimedUntil)
	{
		// His turn: it lasts while he keeps at it, up to six seconds, then somebody else's, if somebody is waiting.
		bool bWaiter = false;
		if (Now - Shooter->AimedSince > 6.0)
		{
			for (const AZSRaidSoldier* S : Soldiers)
			{
				// (One holder steps down for one man waiting: not all of them at once.)
				bWaiter |= S && S != Shooter && S->IsFit() && S->AimedWaitTarget.Get() == Target && Now - S->AimedWaitTime < 2.0 && S->AimedWaitTime > LastAimedYield;
			}
		}
		if (bWaiter)
		{
			LastAimedYield = Now;
			Shooter->AimedUntil = 0.0;
			Shooter->AimedRestUntil = Now + 4.0;
			return false;
		}
		Shooter->AimedUntil = Now + 2.5;
		return true;
	}
	if (Now < Shooter->AimedRestUntil)
	{
		return false;   // (he stepped down for a man who was waiting)
	}
	int32 Others = 0;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		Others += S && S != Shooter && S->IsFit() && S->AimedAt.Get() == Target && Now < S->AimedUntil ? 1 : 0;
	}
	if (Others >= Max)
	{
		Shooter->AimedWaitTarget = Target;
		Shooter->AimedWaitTime = Now;
		return false;
	}
	Shooter->AimedAt = Target;
	Shooter->AimedSince = Now;
	Shooter->AimedUntil = Now + 2.5;
	return true;
}

int32 AZSGameMode_Raid::CountLooking() const
{
	int32 N = 0;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		N += S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && !S->IsHunter() && !S->bSentOut && (S->GetState() == EZSRaidState::Investigate || S->IsChasing()) ? 1 : 0;
	}
	return N;
}

int32 AZSGameMode_Raid::CountFit(EZSRaidTeam Team) const
{
	int32 N = 0;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		N += S && S->Team == Team && S->IsFit() ? 1 : 0;
	}
	return N;
}

void AZSGameMode_Raid::ReportNoise(const FVector& About, const FVector& From, float Radius, EZSRaidTeam Maker, bool bGunfire)
{
	// (Hearing never adds or removes a soldier, so the list is walked as it stands.)
	const FVector Where = Maker == EZSRaidTeam::Hostile ? About : From;
	if (bGunfire)
	{
		LastShotFrom = From;
		LastShotTime = GetWorld()->GetTimeSeconds();
		if (AZSStreetLife* Street = AZSStreetLife::Get(GetWorld())) { Street->Scare(From, FMath::Clamp(Radius, 1500.f, AZSRaidTerrain::SealPlace == 4 ? 5500.f : 9000.f));      /* (a quarter that has heard it every day: the next street goes on) */ }
		// The villagers and the compound's workers: everyone runs for a door (or gets down where he is).
		for (AZSRaidCivilian* C : Civilians)
		{
			if (C)
			{
				C->HearShooting(From);
			}
		}
	}
	// Everyone in earshot knows; only a handful go to look (nearest first), and the rest stand to where they are. A
	// compound that empties itself out of the gate at the first shot is not a defended compound.
	TArray<TPair<float, AZSRaidSoldier*>, TInlineAllocator<48>> Hearers;
	int32 Looking = 0;
	for (AZSRaidSoldier* S : Soldiers)
	{
		if (!S || S->Team != EZSRaidTeam::Hostile || !S->IsFit())
		{
			continue;
		}
		Looking += !S->IsHunter() && !S->bSentOut && (S->GetState() == EZSRaidState::Investigate || S->IsChasing()) ? 1 : 0;
		if (FVector::DistSquared(S->GetActorLocation(), From) < FMath::Square(Radius))
		{
			Hearers.Emplace(FVector::DistSquared(S->GetActorLocation(), Where), S);
		}
	}
	if (Hearers.Num() == 0)
	{
		return;
	}
	if (bGunfire && Maker == EZSRaidTeam::Seal)
	{
		RaiseAlarm(Where);
	}
	Hearers.Sort([](const TPair<float, AZSRaidSoldier*>& L, const TPair<float, AZSRaidSoldier*>& R) { return L.Key < R.Key; });
	int32 Send = FMath::Max(0, 5 - Looking);
	for (const TPair<float, AZSRaidSoldier*>& H : Hearers)
	{
		AZSRaidSoldier* S = H.Value;
		const EZSRaidState St = S->GetState();
		if (St == EZSRaidState::Investigate || St == EZSRaidState::Combat)
		{
			S->HearNoise(Where, bGunfire);   // already about it: he corrects where
		}
		else if (!S->bHoldsPost && Send > 0 && H.Key < FMath::Square(5500.f))
		{
			S->HearNoise(Where, bGunfire);
			--Send;
		}
		else
		{
			S->StandTo(Where, bGunfire);
		}
	}
}

void AZSGameMode_Raid::RaiseAlarm(const FVector& Where, bool bByLookout)
{
	if (bAlarm)
	{
		return;
	}
	bAlarm = true;
	AlarmDelay = bByLookout ? 1.2 : 3.5;   // (the man in the tower has the whole yard under him to shout at)
	AlarmTime = GetWorld()->GetTimeSeconds();
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->bSpotted = true;
	}
	AlarmWhere = Where;
	UE_LOG(LogZS, Log, TEXT("Raid alarm: the compound knows (%d guards fit)%s."), CountFit(EZSRaidTeam::Hostile), bByLookout ? TEXT(": a tower lookout saw them") : TEXT(""));
}

void AZSGameMode_Raid::ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where)
{
	if (!Spotter)
	{
		return;
	}
	if (Spotter->Team == EZSRaidTeam::Hostile)
	{
		EnemyShout(Spotter, bAlarm ? EShout::Contact : EShout::Alarm);
		RaiseAlarm(Where, Spotter->bLookout);   // a guard who has seen them is shouting about it
	}
	else
	{
		CalloutContact(Spotter, Enemy, Where);
	}
	// A shout carries 30 m; the SEALs are on a radio and all hear it.
	const float Reach = Spotter->Team == EZSRaidTeam::Seal ? 1.e7f : 3000.f;
	for (AZSRaidSoldier* S : Soldiers)
	{
		if (S && S != Spotter && S->Team == Spotter->Team && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Spotter->GetActorLocation()) < FMath::Square(Reach))
		{
			S->AlertTo(Where, Enemy);
		}
	}
}

void AZSGameMode_Raid::NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer)
{
	if (!Soldier)
	{
		return;
	}
	const FVector At = Soldier->GetActorLocation();
	const bool bInside = FMath::Abs(At.X) < ZSRaidLayout::CompoundHalfX && FMath::Abs(At.Y) < ZSRaidLayout::CompoundHalfY;
	const bool bByYou = Killer && Killer->IsPlayerController();
	if (bByYou && Soldier->Team == EZSRaidTeam::Hostile && Soldier->GetPlayerRounds() > 0)
	{
		// (The balance tests: how many of the leader's rounds it takes.)
		DevKillRounds += Soldier->GetPlayerRounds();
		++DevKillsCounted;
	}
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>(); GS && (Garrison.Contains(Soldier) || Soldier == Broker || Pursuit.Contains(Soldier)) && !IsMissionOver())
	{
		(bByYou ? GS->KillsByYou : GS->KillsBySquad) += 1;
		bBrokerByYou |= bByYou && Soldier == Broker;
		if (Pursuit.Contains(Soldier))
		{
			++GS->Tally.PatrolDown;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Raid: %s %s down %s, by %s (%d guards, %d of the squad still up)"), Soldier->Team == EZSRaidTeam::Seal ? TEXT("SEAL") : TEXT("guard"),
		*Soldier->CallSign.ToString(), bInside ? TEXT("inside the wall") : TEXT("outside the wall"),
		bByYou ? TEXT("you") : (Soldier->Team == EZSRaidTeam::Seal ? TEXT("the guards") : TEXT("the squad")), CountFit(EZSRaidTeam::Hostile), CountFit(EZSRaidTeam::Seal));
	CalloutDeath(Soldier, Killer);
	// The man beside him says so.
	if (Soldier->Team == EZSRaidTeam::Hostile)
	{
		const AZSRaidSoldier* Mate = nullptr;
		float Best = FMath::Square(FMath::Min(1500.f, DeathHeardAt()));
		for (const AZSRaidSoldier* S : Soldiers)
		{
			if (S && S != Soldier && S->Team == EZSRaidTeam::Hostile && S->IsFit())
			{
				const float D2 = FVector::DistSquared(S->GetActorLocation(), At);
				if (D2 < Best) { Best = D2; Mate = S; }
			}
		}
		EnemyShout(Mate, EShout::ManDown);
	}
	// A man going down is heard and seen by those close to him.
	if (Soldier->Team == EZSRaidTeam::Hostile)
	{
		const FVector Where = Soldier->GetActorLocation();
		for (AZSRaidSoldier* S : Soldiers)
		{
			if (S && S != Soldier && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Where) < FMath::Square(DeathHeardAt()))
			{
				S->HearNoise(Where, false);
			}
		}
	}
}

void AZSGameMode_Raid::NotifyPlayerShot(const FVector& From, const FVector& Direction, bool bSuppressed)
{
	// A rifle carries a long way over open sand; a suppressed one is only heard close by, and as a noise to go and
	// look at, not as gunfire (no alarm).
	ReportNoise(From, From, bSuppressed ? QuietShotHeardAt() : 9000.f, EZSRaidTeam::Seal, !bSuppressed);
	// (A can on the barrel is not silence: men went on buying carpets with a rifle going off five metres from them. 2 Jan 2027.)
	if (AZSStreetLife* Street = bSuppressed ? AZSStreetLife::Get(GetWorld()) : nullptr) { Street->Scare(From, 1800.f); }
}

void AZSGameMode_Raid::NotifyPlayerRound(const FVector& From, const FVector& Direction)
{
	// Rounds going past a man's head: he gets down, whatever he was doing. Only as far as the round goes: not the
	// men on the other side of the wall it hit (but the man kneeling behind the crate it hit is kept down).
	LastFightTime = GetWorld()->GetTimeSeconds();
	if (AZSGameState_Raid* TallyGS = GetGameState<AZSGameState_Raid>(); TallyGS && bMissionStarted && !IsMissionOver())
	{
		++TallyGS->Tally.Rounds;
	}
	const FVector Dir = Direction.GetSafeNormal();
	float Reach = 9000.f;
	FHitResult Wall;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidRound), false, UGameplayStatics::GetPlayerPawn(this, 0));
	if (GetWorld()->LineTraceSingleByChannel(Wall, From, From + Dir * Reach, ECC_Visibility, Q))
	{
		Reach = Wall.Distance;
	}
	for (AZSRaidSoldier* S : Soldiers)
	{
		if (!S || S->Team != EZSRaidTeam::Hostile || !S->IsFit())
		{
			continue;
		}
		const FVector To = S->GetChestLocation() - From;
		const float Along = FVector::DotProduct(To, Dir);
		if (Along > 150.f && (Along < Reach || ((S->IsInCover() || S->IsDucked()) && Along < Reach + 280.f)) && (To - Dir * Along).SizeSquared() < FMath::Square(170.f))
		{
			S->Suppress(1.6f);
			if (!S->IsAlerted())
			{
				S->HearNoise(From, false);
			}
		}
	}
}

void AZSGameMode_Raid::DevCommand(AZSPlayerController* PC, const FString& What, float A, float B, float C)
{
#if !UE_BUILD_SHIPPING
	AZSPlayerCharacter* Char = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!Char)
	{
		return;
	}
	if (DevExtra(What, A)) { return; }
	if (What == TEXT("where"))
	{
		// Where the player stands, how far above the ground function, and how fast (tests: fell through? moving?).
		const FVector L = Char->GetActorLocation();
		const UZSMovementComponent* Move = Char->GetZSMovement();
		UE_LOG(LogZS, Log, TEXT("Raid where: %s feet %.0f above ground, speed %.0f, jog %.0f sprint %.0f crouch %.0f accel %.0f"), *L.ToCompactString(),
			L.Z - Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - AZSRaidTerrain::HeightAt(L.X, L.Y), Char->GetVelocity().Size2D(),
			Move ? Move->JogSpeed : 0.f, Move ? Move->SprintSpeed : 0.f, Move ? Move->CrouchSpeed : 0.f, Move ? Move->GetMaxAcceleration() : 0.f);
	}
	else if (What == TEXT("cam"))
	{
		// The camera as drawn against the plain aim: how far the body cam has the frame off the control rotation.
		const UZSCameraComponent* Cam = Char->GetFirstPersonCamera();
		FVector ViewLoc = FVector::ZeroVector;
		FRotator ViewRot = FRotator::ZeroRotator;
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
		const FRotator Off = (ViewRot - PC->GetControlRotation()).GetNormalized();
		UE_LOG(LogZS, Log, TEXT("Raid cam: bodycam %.2f, view off aim pitch %.2f yaw %.2f roll %.2f, %.0f cm from the head, fov %.1f"),
			Cam->GetBodyCamAmount(), Off.Pitch, Off.Yaw, Off.Roll,
			FVector::Dist(ViewLoc, Char->GetMesh()->GetSocketLocation(TEXT("head"))), PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 0.f);
	}
	else if (What == TEXT("turn"))
	{
		// Swing the view A degrees over B seconds (0.5 when not given): a test of the body cam's roll into turns.
		// (Advanced in Tick.)
		DevTurnLeft = A;
		DevTurnRate = A / (B > 0.f ? FMath::Max(B, 0.05f) : 0.5f);
	}
	else if (What == TEXT("spawn") || What == TEXT("spawnback"))
	{
		// A men of side A (0 = the squad, 1 = guards) B metres in front of you, C of them in a line; "spawn" has them
		// facing you, "spawnback" facing away.
		const EZSRaidTeam Team = A < 0.5f ? EZSRaidTeam::Seal : EZSRaidTeam::Hostile;
		const int32 Count = FMath::Clamp(FMath::RoundToInt32(C), 1, 40);
		const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector P = Char->GetActorLocation() + Fwd * FMath::Max(B, 2.f) * 100.f + Right * (i - (Count - 1) * 0.5f) * 260.f;
			const bool bSeal = Team == EZSRaidTeam::Seal;
			// (At the height you stand at: a roof, the terrace; on open sand the ground under them.)
			const float FeetZ = Char->GetActorLocation().Z - Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			SpawnSoldier(Team, FVector(P.X, P.Y, FMath::Max(FeetZ, AZSRaidTerrain::HeightAt(P.X, P.Y)) + 50.f), Yaw.Yaw + (What == TEXT("spawn") ? 180.f : 0.f), bSeal ? (i % 2 == 0 ? 4 : 0) : 1 + (i % 3),
				bSeal ? FName(TEXT("AR_M4")) : FName(i % 3 == 2 ? TEXT("AR_AKS74T") : TEXT("AR_AKS74")), FText::FromString(FString::Printf(TEXT("%s %d"), bSeal ? TEXT("Test SEAL") : TEXT("Test guard"), i + 1)));
		}
	}
	else if (What == TEXT("parade"))
	{
		// "parade 0|1|2 [turn] [metres]": the SEAL team, the eight fighters or the seven outfits in a row in front of you, each
		// turned that far from facing you (tests: every pose and coat from every side). The last row goes.
		static TArray<TWeakObjectPtr<AZSRaidSoldier>> Row;
		for (const TWeakObjectPtr<AZSRaidSoldier>& R : Row) { if (R.IsValid()) { R->Destroy(); } }
		Row.Reset();
		static const TCHAR* Guns[] = { TEXT("SF_AK"), TEXT("SF_AK"), TEXT("SF_PKM"), TEXT("SF_AK"), TEXT("SF_SVD"), TEXT("SF_AK"), TEXT("SF_AK"), TEXT("SF_RPG") };
		// "parade 3": outfits, one to a line in Saved/WearRow.txt, on the operator's own body.
		TArray<FString> Outfits;
		const int32 Kind = FMath::RoundToInt32(A);
		if (Kind == 3) { FFileHelper::LoadFileToStringArray(Outfits, *(FPaths::ProjectSavedDir() / TEXT("WearRow.txt"))); Outfits.RemoveAll([](const FString& L) { return L.TrimStartAndEnd().IsEmpty(); }); }
		// "parade 4": the team's point man doing the clips named in Saved/MoRow.txt, one to a line (tests: a filmed walk beside the pack's).
		if (Kind == 4) { FFileHelper::LoadFileToStringArray(Outfits, *(FPaths::ProjectSavedDir() / TEXT("MoRow.txt"))); Outfits.RemoveAll([](const FString& L) { return L.TrimStartAndEnd().IsEmpty(); }); }
		const int32 Count = Kind >= 3 ? Outfits.Num() : Kind == 0 ? 4 : Kind == 1 ? ZSCharacterCatalog::FighterBodies : ZSCharacterCatalog::SealBodies;
		const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		for (int32 i = 0; i < Count; ++i)
		{
			static const int32 Team[] = { ZSCharacterCatalog::SealBody, ZSCharacterCatalog::MarksmanBody, ZSCharacterCatalog::SealBody + 1, ZSCharacterCatalog::CorpsmanBody };
			static const TCHAR* TeamGuns[] = { TEXT("SF_CQB"), TEXT("SF_DMR"), TEXT("SF_LMG"), TEXT("SF_SCAR") };
			const FVector P = Char->GetActorLocation() + Fwd * (C > 0.f ? C : 5.f) * 100.f + Right * (i - (Count - 1) * 0.5f) * (Count > 4 ? 115.f : 150.f);
			AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, FVector(P.X, P.Y, AZSRaidTerrain::HeightAt(P.X, P.Y) + 50.f), Yaw.Yaw + 180.f + B,
				Kind == 3 ? ZSCharacterCatalog::KitBody : Kind == 4 ? ZSCharacterCatalog::SealBody : Kind == 0 ? Team[i] : Kind == 1 ? ZSCharacterCatalog::Fighter(i) : ZSCharacterCatalog::SealBody + i, Kind == 0 ? FName(TeamGuns[FMath::Min(i, 3)]) : Kind == 1 ? FName(Guns[i % UE_ARRAY_COUNT(Guns)]) : FName(TEXT("SF_CQB")), FText::FromString(TEXT("Row")));
			if (S && Kind == 3) { S->Rewear(Outfits[i].TrimStartAndEnd()); }
			if (S && Kind == 4)
			{
				if (UZSPlayerBodyAnimInstance* An = Cast<UZSPlayerBodyAnimInstance>(S->GetMesh()->GetAnimInstance())) { An->SetPoseClip(LoadObject<UAnimSequence>(nullptr, *Outfits[i].TrimStartAndEnd()), 0.f); }
			}
			if (S) { S->SetRiding(true); Row.Add(S); }
		}
	}
	else if (What == TEXT("at"))
	{
		// Stand at (A, B) on the floor at height C (tests: inside a building, where ZSWarp would land on its roof).
		// (Never under the sand: out in the desert the ground can stand metres above the height asked for.)
		const float Z = FMath::Max(C, AZSRaidTerrain::HeightAt(A, B));
		const bool bMoved = Char->TeleportTo(FVector(A, B, Z + 100.f), Char->GetActorRotation());
		UE_LOG(LogZS, Log, TEXT("Raid test: at %.0f %.0f %.0f%s"), A, B, C, bMoved ? TEXT("") : TEXT(" FAILED (something in the way)"));
	}
	else if (What == TEXT("steep"))
	{
		// Stand on the steepest sand within A metres of (B, C), across the slope (tests: feet on a slope).
		const float R = FMath::Max(A, 5.f) * 100.f;
		float Best = -1.f;
		FVector2D BestAt(B, C), BestGrad(1.f, 0.f);
		for (float X = B - R; X <= B + R; X += 150.f)
		{
			for (float Y = C - R; Y <= C + R; Y += 150.f)
			{
				const FVector2D G((AZSRaidTerrain::HeightAt(X + 60.f, Y) - AZSRaidTerrain::HeightAt(X - 60.f, Y)) / 120.f,
					(AZSRaidTerrain::HeightAt(X, Y + 60.f) - AZSRaidTerrain::HeightAt(X, Y - 60.f)) / 120.f);
				if (G.Size() > Best)
				{
					Best = G.Size();
					BestAt = FVector2D(X, Y);
					BestGrad = G;
				}
			}
		}
		const float Z = AZSRaidTerrain::HeightAt(BestAt.X, BestAt.Y);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(BestGrad.Y, BestGrad.X)) + 90.f;   // (along the contour)
		Char->TeleportTo(FVector(BestAt.X, BestAt.Y, Z + 100.f), FRotator(0.f, Yaw, 0.f));
		PC->SetControlRotation(FRotator(0.f, Yaw, 0.f));
		UE_LOG(LogZS, Log, TEXT("Raid test: steepest sand at %.0f %.0f, %.0f deg, facing %.0f"), BestAt.X, BestAt.Y, FMath::RadiansToDegrees(FMath::Atan(Best)), Yaw);
	}
	else if (What == TEXT("face"))
	{
		PC->SetControlRotation(FRotator(B, A, 0.f));   // (yaw A, pitch B)
	}
	else if (What == TEXT("gun"))
	{
		// Hand you the armory's gun number A (tests: how it sits in the hands). Nothing is saved.
		const TArray<ZSWeaponCatalog::FEntry>& All = ZSWeaponCatalog::All();
		const int32 Index = FMath::RoundToInt32(A);
		if (All.IsValidIndex(Index) && Char->GetWeaponComponent())
		{
			Char->GetWeaponComponent()->GiveWeapon(All[Index].ItemId, TArray<FName>());
			UE_LOG(LogZS, Log, TEXT("Raid test: gun %d is %s"), Index, *All[Index].ItemId.ToString());
		}
	}
	else if (What == TEXT("squad"))
	{
		// Where each partner is against where he should be.
		for (const AZSRaidSoldier* S : Squad)
		{
			FVector Slot;
			float Yaw = 0.f;
			const bool bSlot = IsValid(S) && GetSquadSlot(S, Slot, Yaw);
			if (IsValid(S))
			{
				const FVector To = S->GetActorLocation() - Char->GetActorLocation();
				UE_LOG(LogZS, Log, TEXT("Raid squad: %s %s, %.1f m from you (%s of your heading), %.1f m from his place, speed %.0f%s"), *S->CallSign.ToString(),
					S->IsFit() ? TEXT("up") : TEXT("down"), To.Size2D() / 100.f, FVector::DotProduct(To, FRotator(0.f, SquadHeading, 0.f).Vector()) > 0.f ? TEXT("ahead") : TEXT("behind"),
					bSlot ? FVector::Dist2D(S->GetFeetLocation(), Slot) / 100.f : -1.f, S->GetVelocity().Size2D(), S->bIsCrouched ? TEXT(", kneeling") : TEXT(""));
			}
		}
		UE_LOG(LogZS, Log, TEXT("Raid squad: %s, heading %.0f, leader %s"), bSquadFile ? TEXT("file") : TEXT("wedge"), SquadHeading, bSquadLeaderStill ? TEXT("stopped") : TEXT("moving"));
		LogSquadStats();
	}
	else if (What == TEXT("kill"))
	{
		// The nearest A guards (1 when not given) killed by a round from where you stand; B 1 = to the head. (Tests: the
		// deaths. With zs.Anim.DeathClip set, every one plays that clip.)
		TArray<AZSRaidSoldier*> Near;
		for (AZSRaidSoldier* S : TActorRange<AZSRaidSoldier>(GetWorld()))
		{
			if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit())
			{
				Near.Add(S);
			}
		}
		const FVector Me = Char->GetActorLocation();
		Near.Sort([&Me](const AZSRaidSoldier& L, const AZSRaidSoldier& R) { return FVector::DistSquared(L.GetActorLocation(), Me) < FVector::DistSquared(R.GetActorLocation(), Me); });
		for (int32 i = 0; i < FMath::Min(FMath::Max(FMath::RoundToInt32(A), 1), Near.Num()); ++i)
		{
			FHitResult Hit;
			Hit.ImpactPoint = Hit.Location = Near[i]->GetActorLocation() + FVector(0.f, 0.f, B > 0.5f ? 70.f : 40.f);
			Hit.BoneName = B > 0.5f ? FName(TEXT("head")) : FName(TEXT("spine_03"));
			const FVector Dir = (Hit.ImpactPoint - Char->GetPawnViewLocation()).GetSafeNormal();
			UGameplayStatics::ApplyPointDamage(Near[i], 9999.f, Dir, Hit, PC, Char, nullptr);
		}
	}
	else if (What == TEXT("duck"))
	{
		// Every guard still standing ducks for A seconds, as under fire. (Tests: deaths from a crouch.)
		for (AZSRaidSoldier* S : TActorRange<AZSRaidSoldier>(GetWorld()))
		{
			if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit())
			{
				S->Suppress(FMath::Max(A, 1.f));
				S->Crouch();
			}
		}
	}
	else if (What == TEXT("civ"))
	{
		// (A test of the rules of engagement: one of your rounds into the nearest civilian - A 1 = a killing one, else
		// a graze; B 1 = put you beside him first, looking at him.)
		AZSRaidCivilian* Best = nullptr;
		float BestD = 1e12f;
		for (AZSRaidCivilian* Civ : Civilians)
		{
			const float D = Civ && Civ->IsAlive() && (C < 0.5f || C > 1.5f || Civ->HasTool()) && (C < 2.5f || Civ->IsWoman()) ? FVector::DistSquared(Civ->GetActorLocation(), Char->GetActorLocation()) : 1e12f;      // (a third number: one with something in his hands)
			if (D < BestD) { BestD = D; Best = Civ; }
		}
		if (Best)
		{
			if (B > 0.5f)
			{
				const FVector At = Best->GetActorLocation() - Best->GetActorForwardVector() * (B > 1.5f ? 115.f : 380.f);      // (B 2: within arm's reach, and no round at all)
				Char->SetActorLocation(FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y) + 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation((Best->GetActorLocation() - Char->GetActorLocation()).Rotation());
			}
			FHitResult Hit;
			Hit.ImpactPoint = Hit.Location = Best->GetActorLocation() + FVector(0.f, 0.f, 40.f);
			Hit.BoneName = TEXT("spine_03");
			const FVector Dir = (Hit.ImpactPoint - Char->GetPawnViewLocation()).GetSafeNormal();
			if (B > 1.5f) { return; }
			// (C 2: the round is one of the team's, not yours.)
			AController* Whose = PC;
			if (C > 1.5f) { for (AZSRaidSoldier* Mate : Squad) { if (Mate && Mate->IsFit() && Mate->GetController()) { Whose = Mate->GetController(); break; } } }
			UGameplayStatics::ApplyPointDamage(Best, A > 0.5f ? 9999.f : 12.f, Dir, Hit, Whose, Whose->GetPawn(), nullptr);
			UE_LOG(LogZS, Log, TEXT("Raid test: a round into civilian %s (%s)."), *Best->GetName(), A > 0.5f ? TEXT("killing") : TEXT("graze"));
		}
	}
	else if (What == TEXT("stick"))
	{
		// "stick AMOUNT SECONDS SPEED": the right stick pushed sideways for so many real seconds, with the world at SPEED hundredths of its pace
		// (the breach's slow moment). How far he turned goes to the log.
		const float Was = UGameplayStatics::GetGlobalTimeDilation(this), Pace = FMath::Clamp((C > 0.f ? C : 100.f) / 100.f, 0.1f, 1.f);
		UGameplayStatics::SetGlobalTimeDilation(this, Pace);
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_RightX, IE_Axis, A));
		const double T0 = FPlatformTime::Seconds();
		const float Yaw0 = PC->GetControlRotation().Yaw;
		TWeakObjectPtr<APlayerController> Who(PC);
		TWeakObjectPtr<AZSGameMode_Raid> Mode(this);
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Who, Mode, T0, Yaw0, Pace, Was]()
		{
			if (!Who.IsValid() || !Mode.IsValid()) { return; }
			const double Took = FPlatformTime::Seconds() - T0;
			const float Turned = FMath::Abs(FRotator::NormalizeAxis(Who->GetControlRotation().Yaw - Yaw0));
			UE_LOG(LogZS, Log, TEXT("PROVE stick: world at %.0f %% of its pace, %.2f real seconds, turned %.0f degrees: %.0f a real second."), Pace * 100.f, Took, Turned, Turned / FMath::Max(Took, 0.01));
			Who->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_RightX, IE_Axis, 0.f));
			UGameplayStatics::SetGlobalTimeDilation(Mode.Get(), Was);
		}), FMath::Max(B, 0.1f) * Pace, false);
	}
	else if (What == TEXT("stance"))
	{
		// "stance": how he stands now. "stance 1": and CROUCH goes to HOLD, for this run only.
		if (A > 0.5f) { UZSGameUserSettings::Get()->bToggleCrouch = false; }
		UE_LOG(LogZS, Log, TEXT("PROVE stance: crouch on %s, he %s."), UZSGameUserSettings::Get()->bToggleCrouch ? TEXT("TOGGLE") : TEXT("HOLD"), Char->IsProne() ? TEXT("lies down") : Char->bIsCrouched ? TEXT("crouches") : TEXT("stands"));
	}
	else if (What == TEXT("prove"))
	{
		// (Tests of rules no picture shows: what happened goes to the log. 0: a rocket nobody is left to answer for, two metres off. 1: your own grenade,
		// A3 centimetres ahead of you, whatever stands between. 2: a charge. 3: where each of the team is to be by his orders.)
		AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
		const FVector Ahead = Char->GetActorLocation() + FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() * FMath::Max(B, 50.f);
		auto Say = [Char, GS](const TCHAR* When) { UE_LOG(LogZS, Log, TEXT("PROVE %s: health %.0f, %d grenades on his account."), When, Char->GetHealthComponent()->GetHealth(), GS ? GS->Tally.YourGrenades : -1); };
		const int32 Which = FMath::RoundToInt32(A);
		if (Which == 0)
		{
			Say(TEXT("before the rocket"));
			AZSSealRocket* R = GetWorld()->SpawnActor<AZSSealRocket>(AZSSealRocket::StaticClass(), FTransform(Ahead + FVector(0.f, 0.f, 900.f)));
			GrenadeBlast(Ahead, 560.f, nullptr, R);
			if (R) { R->Destroy(); }
			Say(TEXT("after the rocket"));
		}
		else if (Which == 1)
		{
			Say(TEXT("before the grenade"));
			if (AZSGrenade* G = GetWorld()->SpawnActor<AZSGrenade>(AZSGrenade::StaticClass(), FTransform(Ahead))) { G->Fuse = C > 0.f ? C : 0.4f; G->Launch(FVector::ZeroVector, PC); }
			FTimerHandle After;
			GetWorldTimerManager().SetTimer(After, FTimerDelegate::CreateWeakLambda(this, [Say]() { Say(TEXT("after the grenade")); }), (C > 0.f ? C : 0.4f) + 0.3f, false);
		}
		else if (Which == 4)
		{
			// (The pause menu's AMMUNITION row, turned in the middle of a mission.)
			UZSGameUserSettings* Set = UZSGameUserSettings::Get();
			Set->bCombatLoad = !Set->bCombatLoad;
			UE_LOG(LogZS, Log, TEXT("PROVE ammunition: the setting says %s, this mission runs on %s."), Set->bCombatLoad ? TEXT("COMBAT LOAD") : TEXT("UNLIMITED"), UZSGameUserSettings::bCombatLoadNow ? TEXT("COMBAT LOAD") : TEXT("UNLIMITED"));
		}
		else if (Which == 5)
		{
			// (A save cut off half way, one full of noughts, one gone: in a slot of its own, never the player's. The levels say which save was read.)
			const FString Slot(TEXT("ProveSave"));
			const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
			auto Write = [&Slot](int32 Level) { UZSSaveGame* P = NewObject<UZSSaveGame>(); P->Level = Level; return UZSProfileSubsystem::WriteSlot(P, Slot); };
			auto Read = [&Slot](const TCHAR* When) { const UZSSaveGame* P = Cast<UZSSaveGame>(UZSProfileSubsystem::ReadSlot(Slot)); UE_LOG(LogZS, Log, TEXT("PROVE save, %s: level %d."), When, P ? P->Level : -1); };
			TArray<uint8> Bytes;
			const bool bOne = Write(11), bTwo = Write(12);
			UE_LOG(LogZS, Log, TEXT("PROVE save: written at level 11 (%d), then at level 12 (%d)."), bOne, bTwo);
			Read(TEXT("whole"));
			FFileHelper::LoadFileToArray(Bytes, *File); Bytes.SetNum(Bytes.Num() / 2); FFileHelper::SaveArrayToFile(Bytes, *File);
			Read(TEXT("cut in half"));
			FMemory::Memzero(Bytes.GetData(), Bytes.Num()); FFileHelper::SaveArrayToFile(Bytes, *File);
			Read(TEXT("full of noughts"));
			Write(13);
			Read(TEXT("written again over the damaged one"));
			IFileManager::Get().Delete(*File);
			Read(TEXT("gone"));
			for (const TCHAR* Tail : { TEXT(""), TEXT("_new"), TEXT("_before") }) { UGameplayStatics::DeleteGameInSlot(Slot + Tail, 0); }
		}
		else if (Which == 2) { Say(TEXT("before the charge")); GrenadeBlast(Ahead + Ahead - Char->GetActorLocation(), 500.f, PC, nullptr); Say(TEXT("after the charge")); }
		else
		{
			for (int32 i = 0; i < Squad.Num(); ++i)
			{
				if (!Squad[i]) { continue; }
				const FVector To = OrderSlots.IsValidIndex(i) ? OrderSlots[i] : FVector::ZeroVector;
				UE_LOG(LogZS, Log, TEXT("PROVE order %d: %s is %s, %.1f m from his place%s, %.1f m from you."), int32(SquadOrder), *Squad[i]->CallSign.ToString(), Squad[i]->IsFit() ? TEXT("up") : TEXT("down"),
					FVector::Dist2D(Squad[i]->GetActorLocation(), To) / 100.0, To.IsZero() ? TEXT(" (NONE)") : TEXT(""), FVector::Dist2D(Squad[i]->GetActorLocation(), Char->GetActorLocation()) / 100.0);
			}
		}
	}
	else if (What == TEXT("clap"))
	{
		// (A test of the room's echo: one short knock A metres ahead, the same each time, falling off as a footstep does.)
		static TStrongObjectPtr<USoundAttenuation> Knock;
		if (!Knock.IsValid())
		{
			Knock.Reset(NewObject<USoundAttenuation>(GetTransientPackage()));
			Knock->Attenuation.AttenuationShapeExtents = FVector(400.f);
			Knock->Attenuation.FalloffDistance = 2500.f;
		}
		if (USoundBase* Short = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Footsteps/fs_concrete_1.fs_concrete_1")))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Short, Char->GetActorLocation() + FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() * FMath::Max(A, 1.f) * 100.f, 4.f, 1.f, 0.f, Knock.Get());
		}
	}
	else if (What == TEXT("flash"))
	{
		// (A test: the breach's flashbang, A metres ahead of you - 6 if not given.)
		FlashBang(Char->GetActorLocation() + FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector() * FMath::Max(A > 0.f ? A : 6.f, 1.f) * 100.f - FVector(0.f, 0.f, 40.f));
	}
	else if (What == TEXT("order"))
	{
		GiveOrder(static_cast<EZSRaidOrder>(FMath::Clamp(FMath::RoundToInt32(A), 0, 3)));
	}
	else if (What == TEXT("enter"))
	{
		// "ZSRaid enter 1|0": the Enter key goes down / comes up, as if he had pressed it (tests: holding to skip a ride).
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter, A > 0.5f ? IE_Pressed : IE_Released, A > 0.5f ? 1.f : 0.f));
	}
	else if (What == TEXT("next"))
	{
		// (A test turning the briefing's pages; "next 1" skips the rest of it. On the ride in: skip to the dismount.)
		if (IsInsertion()) { SkipInsertion(); } else { AdvanceBriefing(A > 0.5f); }
	}
	else if (What == TEXT("tac"))
	{
		AZSRaidSoldier::PrintTactics(A > 0.5f);      // (what the other side did in its fights so far)
	}
	else if (What == TEXT("press"))
	{
		// "press KEY SECONDS": a real press, held that long (tests of what a finger does). KEY: 0 Enter, 1 Space, 2 the pad's A.
		// (3: the pad's A by the whole way a pad's press comes in, through the window first. 2 goes straight to the player's input, which
		// is why no test saw A fire the gun. 4: the pad's Y the same way, which turns a scope.)
		// (5: E. 6: the pad's X. 7: the pad's cross, up.)
		// (8: G, the grenade. 9: V, the strike. 10: the left mouse button. 11: Left Alt. 12: F. 13: F3. 14: C. 15: the pad's B.)
		if (((A > 2.5f && A < 4.5f) || (A > 5.5f && A < 7.5f)) && FSlateApplication::IsInitialized())
		{
			const FKeyEvent Press(A > 6.5f ? EKeys::Gamepad_DPad_Up : A > 5.5f ? EKeys::Gamepad_FaceButton_Left : A > 3.5f ? EKeys::Gamepad_FaceButton_Top : EKeys::Gamepad_FaceButton_Bottom, FModifierKeysState(), 0, false, 0, 0);
			FSlateApplication::Get().ProcessKeyDownEvent(Press);
			FTimerHandle Up;
			GetWorldTimerManager().SetTimer(Up, FTimerDelegate::CreateLambda([Press]() { if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().ProcessKeyUpEvent(Press); } }), FMath::Max(B, 0.05f), false);
			return;
		}
		const FKey Key = A > 15.5f ? EKeys::Two : A > 14.5f ? EKeys::Gamepad_FaceButton_Right : A > 13.5f ? EKeys::C : A > 12.5f ? EKeys::F3 : A > 11.5f ? EKeys::F : A > 10.5f ? EKeys::LeftAlt : A > 9.5f ? EKeys::LeftMouseButton : A > 8.5f ? EKeys::V : A > 7.5f ? EKeys::G : A > 4.5f ? EKeys::E : A > 1.5f ? EKeys::Gamepad_FaceButton_Bottom : A > 0.5f ? EKeys::SpaceBar : EKeys::Enter;
		TWeakObjectPtr<APlayerController> Who(PC);
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Who, Key]() { if (Who.IsValid()) { Who->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f)); } }), FMath::Max(B, 0.05f), false);
	}
	else if (What == TEXT("far"))
	{
		ZSRaidFarTest(Char, PC, A, B);
	}
	else if (What == TEXT("walls"))
	{
		ZSRaidWallTest(Char, PC, FMath::RoundToInt32(A), FMath::RoundToInt32(B));
	}
	else if (What == TEXT("quitwhenover"))
	{
		bDevQuitWhenOver = true;   // (a bot run: no need to sit on the end screen until the launcher's clock runs out)
	}
	else if (What == TEXT("down"))
	{
		// A partner (0-2) shot down through the real damage path; "down 0 1" helps him up again at once.
		const int32 i = FMath::Clamp(FMath::RoundToInt32(A), 0, FMath::Max(Squad.Num() - 1, 0));
		if (Squad.IsValidIndex(i) && Squad[i])
		{
			if (B > 0.5f)
			{
				Squad[i]->GetUp(0.5f);
			}
			else
			{
				UGameplayStatics::ApplyDamage(Squad[i], 9999.f, nullptr, nullptr, nullptr);
			}
		}
	}
	else if (What == TEXT("goto"))
	{
		// Beside a partner (0-2), standing or lying.
		const int32 i = FMath::Clamp(FMath::RoundToInt32(A), 0, FMath::Max(Squad.Num() - 1, 0));
		if (Squad.IsValidIndex(i) && Squad[i])
		{
			const FVector At = Squad[i]->GetDownLocation();
			Char->SetActorLocation(FVector(At.X - 90.f, At.Y, AZSRaidTerrain::HeightAt(At.X - 90.f, At.Y) + 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(FRotator(-6.f, 0.f, 0.f));      // (looking at him)
		}
	}
	else if (What == TEXT("tp"))
	{
		// "ZSRaid tp X Y Yaw": stand at X, Y (metres) on the ground, facing Yaw (tests: framing a shot of somewhere).
		const FVector2D At(A * 100.f, B * 100.f);
		Char->SetActorLocation(FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y) + 100.f), false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(-4.f, C, 0.f));
		Char->SetActorRotation(FRotator(0.f, C, 0.f));   // (the body too: "ZSWar tank D" puts the tank ahead of the body)
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->SetGameCameraCutThisFrame();   // (no motion blur smeared across the jump)
		}
		UE_LOG(LogZS, Log, TEXT("Raid tp: %s facing %.0f."), *Char->GetActorLocation().ToCompactString(), C);
	}
	else if (What == TEXT("over"))
	{
		// "ZSRaid over X Y Span": the ground from straight above, X, Y (metres) in the middle, Span metres from top to bottom, north up (the briefing's picture).
		const float High = 90000.f, Fov = FMath::RadiansToDegrees(2.f * FMath::Atan(C * 50.f / High));
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(FVector(A * 100.f, B * 100.f, High), FRotator(-90.f, 0.f, 0.f));
		Cam->GetCameraComponent()->SetFieldOfView(Fov);
		Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
		PC->SetViewTarget(Cam);
	}
	else if (What == TEXT("eye"))
	{
		// "ZSRaid eye X Y H": a camera there (metres), H above the compound's gate, looking at the compound (the menu's picture of the operation).
		const int32 Op = AZSGameMode_Seal::GetOperation();      // (in the cities: the middle of the quarter, or the bomb)
		const FVector At(A * 100.f, B * 100.f, (Op >= 2 ? (Op == 4 ? 200.f : 0.f) : 1106.f) + C * 100.f), Gate = Op == 2 ? FVector(0.f, 0.f, 300.f) : Op == 3 ? FVector(9000.f, -5800.f, 200.f) : Op >= 4 ? FVector(0.f, 0.f, 500.f) : FVector(9000.f, 900.f, 1300.f);
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(At, (Gate - At).Rotation());
		Cam->GetCameraComponent()->SetFieldOfView(40.f);
		Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
		PC->SetViewTarget(Cam);
	}
	else if (What == TEXT("look"))
	{
		// "ZSRaid look N K [side]": a camera on soldier N (K 0) or villager N (K 1), and what is under his feet (the body check names them).
		// "ZSRaid look N 2 [side]": a camera that goes along beside the Nth of the team.
		if (B > 1.5f && Squad.IsValidIndex(FMath::RoundToInt32(A)) && IsValid(Squad[FMath::RoundToInt32(A)]))
		{
			AZSRaidSoldier* M = Squad[FMath::RoundToInt32(A)];
			ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(M->GetActorLocation(), M->GetActorRotation());
			Cam->AttachToActor(M, FAttachmentTransformRules::KeepWorldTransform);
			const FVector From = FRotator(0.f, C, 0.f).Vector() * 330.f + FVector(0.f, 0.f, 15.f);
			Cam->SetActorRelativeLocation(From);
			Cam->SetActorRelativeRotation((FVector(0.f, 0.f, -8.f) - From).Rotation());
			Cam->GetCameraComponent()->SetFieldOfView(48.f);
			Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
			PC->SetViewTarget(Cam);
			return;
		}
		const FString Name = FString::Printf(TEXT("%s_%d"), B > 0.5f ? TEXT("ZSRaidCivilian") : TEXT("ZSRaidSoldier"), FMath::RoundToInt32(A));
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			if (It->GetName() != Name) { continue; }
			const FVector At = It->GetActorLocation(), Eye = At + It->GetActorRotation().RotateVector(FVector(230.f, C + 90.f, 20.f));
			ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - FVector(0.f, 0.f, 25.f) - Eye).Rotation());
			Cam->GetCameraComponent()->SetFieldOfView(60.f);
			Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
			PC->SetViewTarget(Cam);
			for (const FName Bone : { FName(TEXT("ball_l")), FName(TEXT("ball_r")) })
			{
				const FVector F = It->GetMesh()->GetBoneLocation(Bone);
				const float Low = At.Z - It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				TArray<FHitResult> Hits;
				FCollisionQueryParams Q;
				Q.AddIgnoredActor(*It);
				GetWorld()->LineTraceMultiByObjectType(Hits, FVector(F.X, F.Y, Low + 45.f), FVector(F.X, F.Y, Low - 60.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q);
				FString Under;
				for (const FHitResult& H : Hits) { Under += FString::Printf(TEXT(" %s/%s at %.1f;"), *GetNameSafe(H.GetComponent()), H.GetComponent() && Cast<UStaticMeshComponent>(H.GetComponent()) ? *GetNameSafe(Cast<UStaticMeshComponent>(H.GetComponent())->GetStaticMesh()) : TEXT("-"), H.ImpactPoint.Z - Low); }
				UE_LOG(LogZS, Log, TEXT("Raid look: %s %s %.1f over his capsule's foot; under it:%s; he stands on %s."), *Name, *Bone.ToString(), F.Z - Low, *Under, *GetNameSafe(It->GetCharacterMovement()->CurrentFloor.HitResult.GetComponent()));
			}
		}
	}
	else if (What == TEXT("bring"))
	{
		// "ZSRaid bring": the squad, to a few metres behind you (tests: pictures of what they do at a place you were put down).
		const FVector Back = -FRotator(0.f, PC->GetControlRotation().Yaw, 0.f).Vector(), Side = FVector::CrossProduct(FVector::UpVector, Back);
		for (int32 i = 0; i < Squad.Num(); ++i)
		{
			if (!IsValid(Squad[i]) || !Squad[i]->IsFit()) { continue; }
			const FVector P = Char->GetActorLocation() + Back * (250.f + 90.f * i) + Side * (i - 1) * 190.f;
			Squad[i]->TeleportTo(FVector(P.X, P.Y, Char->GetActorLocation().Z + 25.f), Char->GetActorRotation(), false, true);
		}
	}
	else if (What == TEXT("lift"))
	{
		// "ZSRaid lift 3.4": that many metres up from where he stands (tests: the floor above).
		Char->SetActorLocation(Char->GetActorLocation() + FVector(0.f, 0.f, A * 100.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	else if (What == TEXT("end"))
	{
		// "ZSRaid end 1": over, won (0: lost) - for the debrief's pictures.
		TestEnd(A > 0.5f);
	}
	else if (What == TEXT("ff"))
	{
		// One of your rifle rounds into a partner (0-2): the friendly-fire rule.
		const int32 i = FMath::Clamp(FMath::RoundToInt32(A), 0, FMath::Max(Squad.Num() - 1, 0));
		if (Squad.IsValidIndex(i) && Squad[i] && B > 0.5f)
		{
			// The real thing: look at him, pull the trigger for a moment (the rifle's own trace and damage).
			TWeakObjectPtr<AZSRaidSoldier> Him(Squad[i]);
			TWeakObjectPtr<AZSPlayerCharacter> Me(Char);
			const float Before = Squad[i]->GetHealth()->GetHealth();
			auto LookAtHim = [Him, Me]()
			{
				APlayerController* PC = Me.IsValid() ? Cast<APlayerController>(Me->GetController()) : nullptr;
				if (PC && Him.IsValid() && PC->PlayerCameraManager)
				{
					PC->SetControlRotation((Him->GetChestLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
				}
			};
			LookAtHim();
			FTimerHandle T1, T2, T3;
			GetWorldTimerManager().SetTimer(T1, FTimerDelegate::CreateWeakLambda(this, LookAtHim), 0.25f, false);
			GetWorldTimerManager().SetTimer(T2, FTimerDelegate::CreateWeakLambda(this, [Me, LookAtHim]()
			{
				LookAtHim();
				if (Me.IsValid() && Me->GetWeaponComponent()) { Me->GetWeaponComponent()->SetTriggerHeld(true); }
			}), 0.5f, false);
			GetWorldTimerManager().SetTimer(T3, FTimerDelegate::CreateWeakLambda(this, [this, Me, Him, Before]()
			{
				if (Me.IsValid() && Me->GetWeaponComponent()) { Me->GetWeaponComponent()->SetTriggerHeld(false); }
				const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
				UE_LOG(LogZS, Log, TEXT("Raid friendly fire (real rounds): %.1f off %s; the debrief counts %d of your hits on your own men, %d rounds fired."),
					Him.IsValid() ? Before - Him->GetHealth()->GetHealth() : -1.f, Him.IsValid() ? *Him->CallSign.ToString() : TEXT("?"), GS ? GS->Tally.OwnFire : 0, GS ? GS->Tally.Rounds : 0);
			}), 0.8f, false);
		}
		else if (Squad.IsValidIndex(i) && Squad[i])
		{
			const float Before = Squad[i]->GetHealth()->GetHealth();
			UGameplayStatics::ApplyPointDamage(Squad[i], 34.f, Char->GetActorForwardVector(), FHitResult(), Char->GetController(), Char, nullptr);
			UE_LOG(LogZS, Log, TEXT("Raid friendly fire: a 34 round of yours took %.1f off %s (zs.Raid.FriendlyFire %.2f)."), Before - Squad[i]->GetHealth()->GetHealth(), *Squad[i]->CallSign.ToString(), FriendlyFireScale());
		}
	}
	else if (What == TEXT("take"))
	{
		// Interact as the key does (tests: take a dead fighter's rifle). Says what was in reach.
		UZSInteractionComponent* I = Char ? Char->GetInteraction() : nullptr;
		AActor* Focus = I ? I->GetFocused() : nullptr;
		UE_LOG(LogZS, Log, TEXT("Raid test: interact with %s"), Focus ? *Focus->GetName() : TEXT("nothing in reach"));
		AZSRaidGunPickup* Nearest = nullptr;
		for (TActorIterator<AZSRaidGunPickup> It(GetWorld()); It && Char; ++It)
		{
			const FVector D = Char->GetActorTransform().InverseTransformPosition(It->GetActorLocation());
			UE_LOG(LogZS, Log, TEXT("Raid test:   %s at %.0f ahead, %.0f right, %.0f up of you"), *It->GetName(), D.X, D.Y, D.Z);
			if (D.Size() < 300.f && (!Nearest || FVector::Dist(It->GetActorLocation(), Char->GetActorLocation()) < FVector::Dist(Nearest->GetActorLocation(), Char->GetActorLocation())))
			{
				Nearest = *It;
			}
		}
		if (I && Focus)
		{
			I->TryInteract();
		}
		else if (Nearest)
		{
			Nearest->Interact(Char);   // (a test's view may not be on it: the nearest within 3 m)
		}
	}
	else if (What == TEXT("restart") || What == TEXT("leave"))
	{
		// The pause menu's two ways out. (Once a launch: the test's steps start again with the level.)
		static bool bDone = false;
		if (!bDone)
		{
			bDone = true;
			AbandonMission(What == TEXT("restart"));
		}
		else
		{
			UE_LOG(LogZS, Log, TEXT("Raid %s: already done once this launch."), *What);
		}
	}
	else if (What == TEXT("ammo"))
	{
		// To one of the garrison's two ammunition points (0 or 1) with no grenades: stand there and it fills you up.
		const TArray<FVector>& Points = AZSRaidCompound::AmmoPoints();
		const int32 i = FMath::Clamp(FMath::RoundToInt32(A), 0, Points.Num() - 1);
		Char->Grenades = 0;
		Char->TeleportTo(Points[i] + FVector(-190.f, -40.f, 10.f), FRotator(0.f, 10.f, 0.f), false, true);
		if (APlayerController* CharPC = Cast<APlayerController>(Char->GetController())) { CharPC->SetControlRotation(FRotator(-12.f, 10.f, 0.f)); }
		UE_LOG(LogZS, Log, TEXT("Raid ammo: at point %d, %s."), i, *Points[i].ToCompactString());
	}
	else if (What == TEXT("fxnear"))
	{
		// Every effect burning within A metres (30) of the camera, nearest first (tests: what filled the screen).
		const FVector Eye = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Char->GetActorLocation();
		const float Reach = (A > 0.f ? A : 30.f) * 100.f;
		TArray<TPair<float, FString>> Found;
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			if (It->GetWorld() != GetWorld() || !It->IsActive() || !It->GetAsset()) { continue; }
			const float D = FVector::Dist(Eye, It->GetComponentLocation());
			if (D > Reach) { continue; }
			const FVector L = PC->GetControlRotation().UnrotateVector(It->GetComponentLocation() - Eye) / 100.f;
			Found.Emplace(D, FString::Printf(TEXT("%s of %s, %.1f m (ahead %.1f, right %.1f, up %.1f), scale %.2f, %s, bounds %.1f m"), *It->GetAsset()->GetName(),
				It->GetOwner() ? *It->GetOwner()->GetName() : TEXT("-"), D / 100.f, L.X, L.Y, L.Z, It->GetComponentScale().X, GetWorld()->GetTimeSeconds() - It->GetLastRenderTime() < 0.2 ? TEXT("on screen") : TEXT("off screen"),
				It->Bounds.SphereRadius / 100.f));
		}
		Found.Sort([](const TPair<float, FString>& X, const TPair<float, FString>& Y) { return X.Key < Y.Key; });
		UE_LOG(LogZS, Log, TEXT("FX near: %d within %.0f m"), Found.Num(), Reach / 100.f);
		for (int32 i = 0; i < FMath::Min(Found.Num(), 14); ++i) { UE_LOG(LogZS, Log, TEXT("FX near:   %s"), *Found[i].Value); }
	}
	else if (What == TEXT("fps"))
	{
		LogFrameRate(TEXT("since the last report"));
	}
	else if (What == TEXT("debrief"))
	{
		if (const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
		{
			const FZSRaidTally& T = GS->Tally;
			UE_LOG(LogZS, Log, TEXT("Raid debrief: gate %.0f s, jackpot %.0f s, alarm %.0f s; rounds %d, on target %d; hits taken %d; own fire %d; men down %d, helped by you %d, by the team %d; grenades yours %d, theirs %d; patrol %d of %d; verdict: %s"),
				T.GateTime, T.JackpotTime, T.AlarmAt, T.Rounds, T.RoundsOnTarget, T.HitsTaken, T.OwnFire, T.MenDown, T.HelpedByYou, T.HelpedByTeam, T.YourGrenades, T.TheirGrenades,
				T.PatrolDown, T.PatrolTotal, *GS->Verdict);
		}
	}
	else if (What == TEXT("frag"))
	{
		// A grenade of theirs lobbed at you from 12 m ahead (0), or one of yours going off 4 m ahead (1).
		const FVector Fwd = Char->GetActorForwardVector().GetSafeNormal2D();
		if (A > 0.5f)
		{
			GrenadeBlast(Char->GetActorLocation() + Fwd * 400.f, 480.f, Char->GetController(), nullptr);
		}
		else
		{
			AZSRaidSoldier* Thrower = nullptr;
			float Nearest = FMath::Square(2500.f);
			for (AZSRaidSoldier* S : Soldiers)
			{
				if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Char->GetActorLocation()) < Nearest)
				{
					Nearest = FVector::DistSquared(S->GetActorLocation(), Char->GetActorLocation());
					Thrower = S;
				}
			}
			if (!Thrower)
			{
				Thrower = SpawnSoldier(EZSRaidTeam::Hostile, Char->GetActorLocation() + Fwd * 1200.f, 180.f, 1, TEXT("AR_RD704"));
			}
			if (EnemyGrenadesLeft < 1)
			{
				EnemyGrenadesLeft = 1;
			}
			UE_LOG(LogZS, Log, TEXT("Raid frag test: %s."), ThrowEnemyGrenade(Thrower, Char->GetActorLocation() - FVector(0.f, 0.f, 80.f)) ? TEXT("thrown") : TEXT("no clear lob"));
		}
	}
	else if (What == TEXT("sound"))
	{
		LogAudio();
	}
	else if (What == TEXT("alarm"))
	{
		RaiseAlarm(Char->GetActorLocation(), A > 0.5f);   // (a test: as if a guard, or with 1 a tower lookout, had seen him here)
	}
	else if (What == TEXT("exfil"))
	{
		// Straight to the way out (a test of the extraction): the Broker taken as confirmed, the leader put just
		// inside the east wall's gateway side with his team.
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>(); GS && bMissionStarted && !bMissionOff && !IsMissionOver() && GS->Phase != EZSRaidPhase::Exfil)
		{
			GS->bConfirmed = true;
			SetPhase(EZSRaidPhase::Exfil);
			const FVector At = AZSRaidTerrain::OnGround(FVector2D(-4300.f, 1500.f), 100.f);
			Char->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
			for (int32 i = 0; i < Squad.Num(); ++i)
			{
				if (Squad[i] && Squad[i]->IsFit())
				{
					Squad[i]->SetActorLocation(AZSRaidTerrain::OnGround(FVector2D(-4500.f - 150.f * i, 1200.f + 250.f * i), 100.f), false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
			UE_LOG(LogZS, Log, TEXT("Raid test: straight to the way out."));
		}
	}
	else if (What == TEXT("hurt"))
	{
		// A rounds' worth of guard fire into the player (default 1), through the real damage path: the death test.
		for (int32 i = 0; i < FMath::Max(1, FMath::RoundToInt32(A)); ++i)
		{
			UGameplayStatics::ApplyDamage(Char, 22.f, nullptr, nullptr, nullptr);
		}
	}
	else if (What == TEXT("nav"))
	{
		// Can a man walk from the gate to each place that matters? (The stair, the rooms, the ways in, the ends of the map.)
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		const TArray<TPair<FString, FVector>>& Probes = AZSRaidCompound::NavProbes();
		int32 Ok = 0;
		for (const TPair<FString, FVector>& P : Probes)
		{
			FNavLocation On;
			const bool bOn = Nav && Nav->ProjectPointToNavigation(P.Value, On, FVector(120.f, 120.f, 160.f));
			bool bPath = false;
			float Length = 0.f;
			if (bOn)
			{
				if (const UNavigationPath* Path = Nav->FindPathToLocationSynchronously(GetWorld(), FVector(-3000.f, 150.f, 0.f), On.Location))
				{
					bPath = Path->IsValid() && !Path->IsPartial();
					Length = Path->GetPathLength();
				}
			}
			Ok += bOn && bPath ? 1 : 0;
			UE_LOG(LogZS, Log, TEXT("Raid nav: %-22s %s, %s (%.0f m from the gate)"), *P.Key, bOn ? TEXT("on the mesh") : TEXT("NOT ON THE MESH"),
				bPath ? TEXT("path") : TEXT("NO PATH"), Length / 100.f);
		}
		UE_LOG(LogZS, Log, TEXT("Raid nav: %d of %d places reachable from the gate%s"), Ok, Probes.Num(),
			Nav && Nav->IsNavigationBuildInProgress() ? TEXT(" (the NavMesh is still building: ask again)") : TEXT(""));
		// The three ways in, each walked through its own opening: a path that goes round by another way is a fail.
		struct FWayIn { const TCHAR* Name; FVector Outside; FVector Inside; };
		const FWayIn Ways[] = { { TEXT("gate"), AZSRaidTerrain::OnGround(FVector2D(-3950.f, 0.f)), FVector(-3250.f, 0.f, 0.f) },
			{ TEXT("back door"), AZSRaidTerrain::OnGround(FVector2D(3750.f, 1575.f)), FVector(3300.f, 1575.f, 0.f) },
			{ TEXT("breach"), AZSRaidTerrain::OnGround(FVector2D(-1330.f, -3350.f)), FVector(-1330.f, -2700.f, 0.f) } };
		int32 WaysOk = 0;
		for (const FWayIn& W : Ways)
		{
			const UNavigationPath* Path = Nav ? Nav->FindPathToLocationSynchronously(GetWorld(), W.Outside, W.Inside) : nullptr;
			const float Straight = FVector::Dist(W.Outside, W.Inside);
			const float Length = Path && Path->IsValid() && !Path->IsPartial() ? Path->GetPathLength() : -1.f;
			const bool bThrough = Length > 0.f && Length < Straight * 1.5f;
			WaysOk += bThrough ? 1 : 0;
			UE_LOG(LogZS, Log, TEXT("Raid way in: %-10s %s (%.1f m walked, %.1f m straight)"), W.Name, bThrough ? TEXT("open") : TEXT("NOT PASSABLE"), Length / 100.f, Straight / 100.f);
		}
		UE_LOG(LogZS, Log, TEXT("Raid way in: %d of %d open"), WaysOk, int32(UE_ARRAY_COUNT(Ways)));
	}
	else if (What == TEXT("soldiers"))
	{
		// Everyone with a gun: state, health, what he knows, rounds fired.
		static const TCHAR* Names[] = { TEXT("guard"), TEXT("patrol"), TEXT("investigate"), TEXT("combat"), TEXT("follow"), TEXT("hold"), TEXT("moveto"), TEXT("down"), TEXT("dead") };
		for (const AZSRaidSoldier* S : Soldiers)
		{
			if (S)
			{
				UE_LOG(LogZS, Log, TEXT("Raid soldier: %s [%s] %s%s%s hp %.0f alerted %d sees %d notice %.2f fired %d, %.0f cm from you, feet %.0f above ground, speed %.0f, at %s"),
					*S->CallSign.ToString(), S->Team == EZSRaidTeam::Seal ? TEXT("SEAL") : TEXT("hostile"), Names[int32(S->GetState())], S->IsInCover() ? TEXT(" in-cover") : TEXT(""), S->IsDucked() ? TEXT(" ducked") : TEXT(""), S->GetHealth()->GetHealth(),
					S->IsAlerted() ? 1 : 0, S->SeesTarget() ? 1 : 0, S->GetNotice(), S->GetShotsFired(), FVector::Dist(S->GetActorLocation(), Char->GetActorLocation()),
					S->GetFeetLocation().Z - AZSRaidTerrain::HeightAt(S->GetActorLocation().X, S->GetActorLocation().Y), S->GetVelocity().Size2D(), *S->GetActorLocation().ToCompactString());
			}
		}
		const UZSHealthComponent* Mine = Char->GetHealthComponent();
		UE_LOG(LogZS, Log, TEXT("Raid count: %d guards and %d of the squad fit; you: hp %.0f dead %d"), CountFit(EZSRaidTeam::Hostile), CountFit(EZSRaidTeam::Seal),
			Mine ? Mine->GetHealth() : 0.f, Mine && Mine->IsDead() ? 1 : 0);
	}
	else if (What == TEXT("floors"))
	{
		// Where can they walk near the goal? A picture in the log, half a metre a letter: the height of the NavMesh over the
		// goal's own ground floor in half metres (0..9, a..), '.' none; then the way there from here.
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		// (ZSRaid floors 3.3: round him, that many metres up.)
		const FVector Goal = A > 0.f ? Char->GetNavAgentLocation() + FVector(0.f, 0.f, A * 100.f) : BotGoal();
		if (Nav)
		{
			for (float X = Goal.X + 900.f; X >= Goal.X - 1100.f; X -= 40.f)
			{
				FString Row;
				for (float Y = Goal.Y - 700.f; Y <= Goal.Y + 1500.f; Y += 40.f)
				{
					TCHAR C = TEXT('.');
					for (float Z = Goal.Z + 60.f; Z > Goal.Z - 420.f && C == TEXT('.'); Z -= 40.f)
					{
						FNavLocation On;
						if (Nav->ProjectPointToNavigation(FVector(X, Y, Z), On, FVector(12.f, 12.f, 22.f)))
						{
							const int32 H = FMath::Clamp(FMath::RoundToInt32((On.Location.Z - Goal.Z + 330.f) / 40.f), 0, 15);
							C = H < 10 ? TEXT('0') + H : TEXT('a') + (H - 10);
						}
					}
					Row.AppendChar(C);
				}
				UE_LOG(LogZS, Log, TEXT("Seal nav %6.0f %s"), X, *Row);
			}
			if (const UNavigationPath* Way = UNavigationSystemV1::FindPathToLocationSynchronously(this, Char->GetActorLocation(), Goal))
			{
				FString Pts;
				for (const FVector& V : Way->PathPoints) { Pts += FString::Printf(TEXT(" (%.0f,%.0f,%.0f)"), V.X, V.Y, V.Z); }
				UE_LOG(LogZS, Log, TEXT("Seal nav: way to %s %s%s"), *Goal.ToCompactString(), Way->IsPartial() ? TEXT("PARTIAL") : TEXT("whole"), *Pts);
			}
		}
	}
	else if (What == TEXT("nvg")) { AZSRaidTerrain::SetNightVision(A > 0.5f); }
	else if (What == TEXT("rec") || What == TEXT("recstop"))
	{
		// What the speakers get, as a sound file (Saved/BouncedWavFiles/raid.wav; Tools/Test/sound.py measures it).
		// (A window that is not in front is silent: a test's never is.)
		if (What == TEXT("rec")) { FApp::SetUnfocusedVolumeMultiplier(1.f); UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 60.f); }
		else { UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("raid"), FString()); FApp::SetUnfocusedVolumeMultiplier(0.f); }
	}
	else if (What == TEXT("trigger"))
	{
		// "trigger SECONDS": your own trigger held that long (a burst to listen to or record).
		if (UZSWeaponComponent* W = Char->GetWeaponComponent())
		{
			W->SetTriggerHeld(true);
			TWeakObjectPtr<UZSWeaponComponent> Gun(W);
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Gun]() { if (Gun.IsValid()) { Gun->SetTriggerHeld(false); } }), FMath::Max(A, 0.05f), false);
		}
	}
	else if (What == TEXT("bot"))
	{
		// 1 = aim at and shoot the nearest guard in view; 0 = hands off.
		BotMode = FMath::RoundToInt32(A);
		BotDrySince = -1.0;
		bBotDryGaveUp = false;
		if (BotMode == 0 && Char->GetWeaponComponent())
		{
			Char->GetWeaponComponent()->SetTriggerHeld(false);
			Char->GetWeaponComponent()->SetADSHeld(false);
		}
	}
	else if (What == TEXT("sprint") || What == TEXT("crouch") || What == TEXT("dash"))
	{
		// Tests of the moves: "ZSRaid sprint 1|0" holds the sprint; "ZSRaid crouch 1|0" presses / lets go of crouch
		// (at a sprint, a slide); "ZSRaid dash" the dodge roll the way the stick points (with "ZSRaid walk").
		if (UZSMovementComponent* Move = Char->GetZSMovement())
		{
			if (What == TEXT("sprint")) { Move->SetSprintInput(A > 0.f); }
			else if (What == TEXT("crouch")) { if (A > 0.f) { Move->HandleCrouchPressed(false); } else { Move->HandleCrouchReleased(false); } }
			else { Move->RequestDash(); }
			UE_LOG(LogZS, Log, TEXT("Raid move test: %s %.0f (speed %.0f, sliding %d)."), *What, A, Char->GetVelocity().Size2D(), Move->IsSliding() ? 1 : 0);
		}
	}
	else if (What == TEXT("pitch"))
	{
		// Look up (+) or down (-) A degrees, the same way (tests: the sky - the flyovers). ("look" is the gear report.)
		PC->SetControlRotation(FRotator(A, PC->GetControlRotation().Yaw, 0.f));
	}
	else if (What == TEXT("holds"))
	{
		// "holds MODE WHO ONLY": see HoldSheet. (ONLY: one man, counted from 1; 0 = all.)
		HoldSheet(PC, FMath::RoundToInt32(A), FMath::RoundToInt32(B), FMath::RoundToInt32(C) - 1);
	}
	else if (What == TEXT("pinch"))
	{
		TestPinch(Char, A > 0.f ? A : 8.f);
	}
	else if (What == TEXT("up"))
	{
		// "ZSRaid up Z": the same place with his feet at height Z in metres (tests: a floor upstairs, a desk).
		Char->SetActorLocation(FVector(Char->GetActorLocation().X, Char->GetActorLocation().Y, A * 100.f + Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	else if (What == TEXT("walk"))
	{
		// Push the stick forward (1), back (-1) or let go (0) until told otherwise (tests: the prone crawl, a walk).
		DevWalk = FMath::Clamp(A, -1.f, 1.f);
	}
	else if (What == TEXT("arms"))
	{
		// The hero's first-person arms (0-10) and tint, tried on: zs.FP.Arms. (-1: dressed again in what zs.FP.Arms says.)
		if (A < 0.f)
		{
			Char->ApplyLook();
		}
		else if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.FP.Arms")))
		{
			Var->Set(*FString::Printf(TEXT("%d %d"), FMath::RoundToInt32(A), FMath::RoundToInt32(B)), ECVF_SetByConsole);
			Char->ApplyLook();
		}
	}
	else if (What == TEXT("leanclick"))
	{
		Char->ClickLean(A < 0.f ? -1 : 1);   // (as the D-pad does it)
	}
	else if (What == TEXT("lean"))
	{
		// Hold a lean: -1 left, 1 right, 0 let go.
		Char->SetLeanHeld(FMath::RoundToInt32(A));
	}
	else if (What == TEXT("wall"))
	{
		// A test wall ahead and to one side (A: -1 = it covers your left, so you peek round its right end; 1 = the
		// other way): 3 m high, 4 m long, 1.2 m in front of you.
		const float Side = A >= 0.f ? 1.f : -1.f;
		const FRotator Yaw(0.f, PC->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		// Its end reaches 70 cm past your centre line: the shoulder camera looks into it until you lean out. With A at
		// 2 or more (-2 or less), only 30 cm: in cover you are at its end (tests: aiming round the edge).
		const float Reach = FMath::Abs(A) >= 2.f ? 170.f : 130.f;
		const FVector Centre = Feet + Fwd * 120.f + Right * Side * Reach + FVector(0.f, 0.f, 150.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AStaticMeshActor* Wall = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Centre, Yaw, Params))
		{
			Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Wall->SetActorScale3D(FVector(0.3f, 4.f, 3.f));
			if (UMaterialInterface* Mud = AZSRaidTerrain::LoadSurface(true))
			{
				Wall->GetStaticMeshComponent()->SetMaterial(0, Mud);
			}
		}
	}
	else if (What == TEXT("look"))
	{
		// What One is wearing and what lights him (tests: a look that changes in the middle of the mission).
		TArray<UPrimitiveComponent*> Prims;
		Char->GetComponents<UPrimitiveComponent>(Prims);
		TArray<AActor*> Attached;
		Char->GetAttachedActors(Attached, true, true);
		for (AActor* Att : Attached) { TArray<UPrimitiveComponent*> More; Att->GetComponents<UPrimitiveComponent>(More); Prims.Append(More); }
		for (UPrimitiveComponent* P : Prims)
		{
			if (!P || !P->IsVisible() || P->GetNumMaterials() == 0) { continue; }
			FString Mats;
			for (int32 i = 0; i < FMath::Min(P->GetNumMaterials(), 4); ++i)
			{
				const UMaterialInterface* M = P->GetMaterial(i);
				Mats += (M ? M->GetName() : FString(TEXT("none"))) + TEXT(" ");
			}
			UE_LOG(LogZS, Log, TEXT("Raid look: %s (%s) ch %d%d%d overlay %s mats %s"), *P->GetName(), *P->GetOwner()->GetName(), P->LightingChannels.bChannel0, P->LightingChannels.bChannel1,
				P->LightingChannels.bChannel2, (Cast<UMeshComponent>(P) && Cast<UMeshComponent>(P)->GetOverlayMaterial()) ? *Cast<UMeshComponent>(P)->GetOverlayMaterial()->GetName() : TEXT("-"), *Mats);
		}
		for (TObjectIterator<ULightComponent> It; It; ++It)
		{
			if (It->GetWorld() == GetWorld() && It->IsVisible() && It->Intensity > 0.f && !It->IsA<UDirectionalLightComponent>()
				&& FVector::Dist(It->GetComponentLocation(), Char->GetActorLocation()) < 800.f)
			{
				UE_LOG(LogZS, Log, TEXT("Raid look: light %s on %s at %.0f cm, intensity %.2f, ch %d%d%d"), *It->GetName(), It->GetOwner() ? *It->GetOwner()->GetName() : TEXT("?"),
					FVector::Dist(It->GetComponentLocation(), Char->GetActorLocation()), It->Intensity, It->LightingChannels.bChannel0, It->LightingChannels.bChannel1, It->LightingChannels.bChannel2);
			}
		}
	}
	else if (What == TEXT("puff"))
	{
		// A bullet strike where the shot would land, and four more beside it a metre and a half apart (tests: the look
		// of each surface's dust, with zs.Raid.ImpactSurface).
		const FVector P = Char->GetAimPoint(20000.f);
		const FVector Right = FRotationMatrix(FRotator(0.f, Char->GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
		for (int32 i = -2; i <= 2; ++i)
		{
			FHitResult H;
			H.ImpactPoint = H.Location = P + Right * (150.f * i);
			H.ImpactNormal = H.Normal = FVector::UpVector;
			ZSRaidGunFX::Impact(this, H, (P - Char->GetActorLocation()).GetSafeNormal(), i == 0 ? 1.5f : 1.f);
		}
		UE_LOG(LogZS, Log, TEXT("Raid puff at %s"), *P.ToCompactString());
	}
	else if (What == TEXT("sight"))
	{
		// A tap of aim (tests: the sight view on, or off again if it was on).
		if (UZSWeaponComponent* WC = Char->GetWeaponComponent())
		{
			if (WC->UsesFPSights())
			{
				WC->SetADSHeld(!WC->IsADSHeld(), true);   // (first person: aim held until asked again)
			}
			else
			{
				WC->SetADSHeld(true, true);
				WC->SetADSHeld(false, true);
			}
			UE_LOG(LogZS, Log, TEXT("Raid sight: %s"), (WC->IsSightView() || (WC->UsesFPSights() && WC->IsADSHeld())) ? TEXT("down the sights") : TEXT("over the shoulder"));
		}
	}
	else if (What == TEXT("sightinfo"))
	{
		// Where the sight view's eye is against the gun, the head and the shoulder camera (tests).
		if (const UZSWeaponComponent* WC = Char->GetWeaponComponent())
		{
			FVector Eye;
			const bool bEye = WC->GetSightEye(Eye);
			const AZSWeaponBase* W = WC->GetCurrentWeapon();
			const APlayerCameraManager* Cam = PC->PlayerCameraManager;
			UE_LOG(LogZS, Log, TEXT("Raid sightinfo: sight %d alpha %.2f ads %.2f aim %.2f; eye %s (%d); camera %s; head %s; gun %s hidden %d; muzzle %s; cover %d"),
				WC->IsSightView() ? 1 : 0, WC->GetSightAlpha(), WC->GetADSAlpha(), Char->GetAimAlpha(), *Eye.ToCompactString(), bEye ? 1 : 0,
				Cam ? *Cam->GetCameraLocation().ToCompactString() : TEXT("-"), *Char->GetMesh()->GetSocketLocation(TEXT("head")).ToCompactString(),
				W ? *W->GetActorLocation().ToCompactString() : TEXT("-"), W ? int32(W->IsHidden()) : -1, W ? *W->GetMuzzleWorldLocation().ToCompactString() : TEXT("-"),
				Char->GetCover() && Char->GetCover()->IsInCover() ? 1 : 0);
			// (Round 6, main: what each of the held gun's meshes is drawn with - a material still compiling, or one that
			// failed, is drawn as the engine's default grey.)
			if (W)
			{
				TInlineComponentArray<UStaticMeshComponent*> Meshes(const_cast<AZSWeaponBase*>(W));
				for (const UStaticMeshComponent* Part : Meshes)
				{
					UMaterialInterface* M = Part ? Part->GetMaterial(0) : nullptr;
					UMaterial* Base = M ? M->GetMaterial() : nullptr;
					const FMaterialResource* R = Base ? Base->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr;
					TArray<FString> Errors;
#if WITH_EDITOR
					if (R) { Errors = R->GetCompileErrors(); }
#endif
					UE_LOG(LogZS, Log, TEXT("Raid sightinfo part: %s visible %d mesh %s material %s (base %s) default %d compiling-or-failed %d shader map %d errors %d %s"),
						*Part->GetName(), Part->IsVisible() ? 1 : 0, Part->GetStaticMesh() ? *Part->GetStaticMesh()->GetName() : TEXT("-"),
						M ? *M->GetPathName() : TEXT("-"), Base ? *Base->GetName() : TEXT("-"),
						Base && Base->IsDefaultMaterial() ? 1 : 0, Base && Base->IsCompilingOrHadCompileError(GMaxRHIShaderPlatform) ? 1 : 0,
						R && R->IsGameThreadShaderMapComplete() ? 1 : 0, Errors.Num(),
						Errors.Num() > 0 ? *Errors[0] : TEXT(""));
				}
			}
			// (And every light near the eye: a lamp a hand's width away outshines the sun on what is that close.)
			for (TObjectIterator<ULightComponent> It; It; ++It)
			{
				const ULightComponent* Lt = *It;
				if (!Lt || Lt->GetWorld() != GetWorld() || Lt->IsA<UDirectionalLightComponent>() || FVector::Dist(Lt->GetComponentLocation(), Eye) > 300.f)
				{
					continue;
				}
				UE_LOG(LogZS, Log, TEXT("Raid sightinfo light: %s of %s, %.0f cm from the eye, visible %d, intensity %.3f, channels %d%d%d"),
					*Lt->GetName(), Lt->GetOwner() ? *Lt->GetOwner()->GetName() : TEXT("-"), FVector::Dist(Lt->GetComponentLocation(), Eye),
					Lt->IsVisible() ? 1 : 0, Lt->Intensity, Lt->LightingChannels.bChannel0 ? 1 : 0, Lt->LightingChannels.bChannel1 ? 1 : 0, Lt->LightingChannels.bChannel2 ? 1 : 0);
			}
		}
	}
	else if (What == TEXT("aim"))
	{
		// Where the shot would land right now, and how far away (tests: does a lean clear the corner?).
		const FVector P = Char->GetAimPoint(20000.f);
		UE_LOG(LogZS, Log, TEXT("Raid aim: lean %.2f, shot lands %.0f cm away at %s"), Char->GetLean(),
			FVector::Dist(P, Char->GetActorLocation()), *P.ToCompactString());
	}
	else
	{
		UE_LOG(LogZS, Warning, TEXT("ZSRaid: unknown command '%s'"), *What);
	}
#endif
}

TArray<FZSInventoryWeapon> AZSGameMode_Raid::GetLoadoutWeapons() const
{
	TArray<FZSInventoryWeapon> Out;
	if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		const FZSLoadout Loadout = Profile->GetLoadout(Profile->GetActiveLoadoutIndex());
		for (const FGuid& Id : { Loadout.Primary, Loadout.Secondary })
		{
			if (const FZSInventoryWeapon* W = Id.IsValid() ? Profile->FindWeapon(Id) : nullptr)
			{
				Out.Add(*W);
			}
		}
	}
	return Out;
}

void AZSGameMode_Raid::LogFrameRate(const TCHAR* What)
{
	// (With the last frame's split: the game thread, the render thread and the GPU - which one holds the frame back.)
	UE_LOG(LogZS, Log, TEXT("Raid frame rate (%s): %.0f a second on average over %.0f s (%d frames), worst frame %.0f ms; %d soldiers alive. Last frame: game %.1f ms, render %.1f ms, GPU %.1f ms."), What,
		DevFrameTime > 0.0 ? DevFrames / DevFrameTime : 0.0, DevFrameTime, DevFrames, DevWorstFrame * 1000.f, CountFit(EZSRaidTeam::Hostile) + CountFit(EZSRaidTeam::Seal),
		FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
	UE_LOG(LogZS, Log, TEXT("Raid time, ms a frame on average: %s."), *FZSCost::TakeAverages());
	DevFrames = 0;
	DevFrameTime = 0.0;
	DevWorstFrame = 0.f;
}

static TAutoConsoleVariable<float> CVarRaidFirstRounds(TEXT("zs.Raid.FirstRounds"), 1.f,
	TEXT("SEAL raid: after nine quiet seconds, this many seconds of their fire go past the player before one may hit him (half as long again on STANDARD; 0 = at once)."));

static TAutoConsoleVariable<float> CVarRaidLastChance(TEXT("zs.Raid.LastChance"), 1.5f,
	TEXT("SEAL raid: badly hurt (under half), he has this many seconds after each hit before the next one may land: time to get behind something (half as long again on STANDARD; 0 = none)."));

void AZSGameMode_Raid::LeaderShotAt()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAtLeader > 9.0) { LeaderFireBegan = Now; }
	LastAtLeader = Now;
}

// (STANDARD says "You can take a hit or two more", and until 2 January their rounds hurt the same on both settings.)
float AZSGameMode_Raid::LeaderHurt()
{
	if (!AZSRaidTerrain::IsSealTheatre()) { return 1.f; }
	static IConsoleVariable* Opposition = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.Hardcore"));
	const int32 K = Opposition ? Opposition->GetInt() : -1;
	return (K < 0 ? UZSGameUserSettings::Get()->bHardcoreRaid : K > 0) ? 1.f : 0.75f;
}

bool AZSGameMode_Raid::MayHitLeader(float Distance) const
{
	if (GetWorld()->GetTimeSeconds() < NoHitBefore) { return false; }
	if (AZSRaidTerrain::IsSealTheatre())
	{
		static IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.Hardcore"));
		const int32 K = V ? V->GetInt() : -1;
		const bool bHard = K < 0 ? UZSGameUserSettings::Get()->bHardcoreRaid : K > 0;
		if (GetWorld()->GetTimeSeconds() - LeaderFireBegan < CVarRaidFirstRounds.GetValueOnGameThread() * (bHard ? 1.0 : 1.5)) { return false; }
		const APawn* Leader = UGameplayStatics::GetPlayerPawn(this, 0);
		const UZSHealthComponent* Health = Leader ? Leader->FindComponentByClass<UZSHealthComponent>() : nullptr;
		if (Health && Health->GetHealth() < 0.5f * Health->MaxHealth && GetWorld()->GetTimeSeconds() - LastLeaderHit < CVarRaidLastChance.GetValueOnGameThread() * (bHard ? 1.0 : 1.5)) { return false; }
	}
	const float Scale = CVarRaidHitSpacing.GetValueOnGameThread();
	if (Scale <= 0.f)
	{
		return true;
	}
	// (Up close it is nothing: four or five hits and he is dead inside two seconds. At the far end of the approach it
	// is long enough to run to something, shoot back, or get his breath: the regeneration starts at seven seconds.)
	const float Spacing = FMath::Min(0.25f + 0.3f * FMath::Pow(FMath::Max(Distance - 1500.f, 0.f) / 1000.f, 1.5f), 6.f) * Scale;
	return GetWorld()->GetTimeSeconds() - LastLeaderHit >= Spacing;
}

bool AZSGameMode_Raid::JustHitLeader(const AActor* Who) const
{
	return Who && LeaderHitBy.Get() == Who && GetWorld()->GetTimeSeconds() - LastLeaderHit < 5.0;
}

void AZSGameMode_Raid::NoteLeaderHit(const AZSRaidSoldier* By, float Distance)
{
	LastLeaderHit = GetWorld()->GetTimeSeconds();
	// (One man hit him four times at 29 to 15 m, and three team mates beside him shot at others.)
	LeaderHitBy = By;
	if (By && AZSRaidTerrain::IsSealTheatre()) { for (AZSRaidSoldier* S : Squad) { if (S && S->IsFit()) { S->SetPrize(const_cast<AZSRaidSoldier*>(By), 4000.f); } } }
#if !UE_BUILD_SHIPPING
	UE_LOG(LogZS, Log, TEXT("Raid: %s hits you from %.0f m."), By ? *By->CallSign.ToString() : TEXT("?"), Distance / 100.f);
#endif
}
