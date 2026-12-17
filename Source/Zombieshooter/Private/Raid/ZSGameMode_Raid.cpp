#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCompound.h"
#include "NavigationPath.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Profile/ZSProfileSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Player/ZSPlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/CapsuleComponent.h"
#include "Zombieshooter.h"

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

void AZSGameMode_Raid::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		if (!IsMissionOver())
		{
			GS->MissionTime += DeltaSeconds;
		}
	}
	TickMission(DeltaSeconds);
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

AZSRaidSoldier* AZSGameMode_Raid::SpawnSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Body, FName GunId, const FText& CallSign, bool bLeader)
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
	S->FinishSpawning(At);
	return S;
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
	for (AZSRaidSoldier* S : Soldiers)
	{
		if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), From) < FMath::Square(Radius))
		{
			S->HearNoise(Maker == EZSRaidTeam::Hostile ? About : From, bGunfire);
		}
	}
}

void AZSGameMode_Raid::ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where)
{
	if (!Spotter)
	{
		return;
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
	UE_LOG(LogZS, Log, TEXT("Raid: %s %s down (%d guards, %d of the squad still up)"), Soldier->Team == EZSRaidTeam::Seal ? TEXT("SEAL") : TEXT("guard"),
		*Soldier->CallSign.ToString(), CountFit(EZSRaidTeam::Hostile), CountFit(EZSRaidTeam::Seal));
	// A man going down is heard and seen by those close to him.
	if (Soldier->Team == EZSRaidTeam::Hostile)
	{
		const FVector Where = Soldier->GetActorLocation();
		for (AZSRaidSoldier* S : Soldiers)
		{
			if (S && S != Soldier && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Where) < FMath::Square(1600.f))
			{
				S->HearNoise(Where, false);
			}
		}
	}
}

void AZSGameMode_Raid::NotifyPlayerShot(const FVector& From, bool bSuppressed)
{
	// A rifle carries a long way over open sand; a suppressed one is only heard close by.
	ReportNoise(From, From, bSuppressed ? 1800.f : 9000.f, EZSRaidTeam::Seal, true);
}

void AZSGameMode_Raid::DevCommand(AZSPlayerController* PC, const FString& What, float A, float B, float C)
{
#if !UE_BUILD_SHIPPING
	AZSPlayerCharacter* Char = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!Char)
	{
		return;
	}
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
		FVector ViewLoc;
		FRotator ViewRot;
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
				bSeal ? FName(TEXT("AR_M4")) : FName(TEXT("AR_RD704")), FText::FromString(FString::Printf(TEXT("%s %d"), bSeal ? TEXT("Test SEAL") : TEXT("Test guard"), i + 1)));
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
		const FWayIn Ways[] = { { TEXT("gate"), FVector(-3950.f, 0.f, 0.f), FVector(-3250.f, 0.f, 0.f) }, { TEXT("back door"), FVector(3750.f, 1575.f, 0.f), FVector(3300.f, 1575.f, 0.f) },
			{ TEXT("breach"), FVector(-1330.f, -3350.f, 0.f), FVector(-1330.f, -2700.f, 0.f) } };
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
				UE_LOG(LogZS, Log, TEXT("Raid soldier: %s [%s] %s hp %.0f alerted %d sees %d notice %.2f fired %d, %.0f cm from you, feet %.0f above ground, speed %.0f"),
					*S->CallSign.ToString(), S->Team == EZSRaidTeam::Seal ? TEXT("SEAL") : TEXT("hostile"), Names[int32(S->GetState())], S->GetHealth()->GetHealth(),
					S->IsAlerted() ? 1 : 0, S->SeesTarget() ? 1 : 0, S->GetNotice(), S->GetShotsFired(), FVector::Dist(S->GetActorLocation(), Char->GetActorLocation()),
					S->GetFeetLocation().Z - AZSRaidTerrain::HeightAt(S->GetActorLocation().X, S->GetActorLocation().Y), S->GetVelocity().Size2D());
			}
		}
		const UZSHealthComponent* Mine = Char->GetHealthComponent();
		UE_LOG(LogZS, Log, TEXT("Raid count: %d guards and %d of the squad fit; you: hp %.0f dead %d"), CountFit(EZSRaidTeam::Hostile), CountFit(EZSRaidTeam::Seal),
			Mine ? Mine->GetHealth() : 0.f, Mine && Mine->IsDead() ? 1 : 0);
	}
	else if (What == TEXT("bot"))
	{
		// 1 = aim at and shoot the nearest guard in view; 0 = hands off.
		BotMode = FMath::RoundToInt32(A);
		if (BotMode == 0 && Char->GetWeaponComponent())
		{
			Char->GetWeaponComponent()->SetTriggerHeld(false);
			Char->GetWeaponComponent()->SetADSHeld(false);
		}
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
		// Its end reaches 70 cm past your centre line: the shoulder camera looks into it until you lean out.
		const FVector Centre = Feet + Fwd * 120.f + Right * Side * 130.f + FVector(0.f, 0.f, 150.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AStaticMeshActor* Wall = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Centre, Yaw, Params))
		{
			Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Wall->SetActorScale3D(FVector(0.3f, 4.f, 3.f));
			if (UMaterialInterface* Mud = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_RaidMud.M_ZS_RaidMud"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Wall->GetStaticMeshComponent()->SetMaterial(0, Mud);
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
