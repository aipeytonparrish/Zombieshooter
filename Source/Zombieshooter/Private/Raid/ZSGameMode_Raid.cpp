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
		if (!IsMissionOver() && !IsOutro())
		{
			GS->MissionTime += DeltaSeconds;
		}
	}
	TickMission(DeltaSeconds);
	TickGarrison(DeltaSeconds);
	TickCasualties(DeltaSeconds);
	TickAudio(DeltaSeconds);
	TickSquad(DeltaSeconds);
	// Tests: the frame rate, in real time.
	++DevFrames;
	DevFrameTime += FApp::GetDeltaTime();
	DevWorstFrame = FMath::Max(DevWorstFrame, float(FApp::GetDeltaTime()));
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

AZSRaidSoldier* AZSGameMode_Raid::SpawnSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Body, FName GunId, const FText& CallSign, bool bLeader, float Toughness)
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
	S->Toughness = Toughness;
	S->FinishSpawning(At);
	return S;
}

static TAutoConsoleVariable<float> CVarRaidHitSpacing(TEXT("zs.Raid.HitSpacing"), 1.f,
	TEXT("Raid: the least time between two hits on the team leader, by how far away the shooter is: 0.25 s under 15 m, 0.8 s at 30 m, 1.8 s at 45 m, 3.1 s at 60 m, 4.7 s at 75 m, 6 s past 90 m, times this. 0 = no limit (every round on target lands)."));
static TAutoConsoleVariable<int32> CVarRaidAimedShooters(TEXT("zs.Raid.AimedShooters"), 3,
	TEXT("Raid: how many guards at once shoot to hit any one man (the rest fire wide). 0 = all of them."));

bool AZSGameMode_Raid::ClaimAimedShot(AZSRaidSoldier* Shooter, AActor* Target)
{
	const int32 Max = CVarRaidAimedShooters.GetValueOnGameThread();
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
		if (Pursuit.Contains(Soldier))
		{
			++GS->Tally.PatrolDown;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Raid: %s %s down %s, by %s (%d guards, %d of the squad still up)"), Soldier->Team == EZSRaidTeam::Seal ? TEXT("SEAL") : TEXT("guard"),
		*Soldier->CallSign.ToString(), bInside ? TEXT("inside the wall") : TEXT("outside the wall"),
		bByYou ? TEXT("you") : (Soldier->Team == EZSRaidTeam::Seal ? TEXT("the guards") : TEXT("the squad")), CountFit(EZSRaidTeam::Hostile), CountFit(EZSRaidTeam::Seal));
	CalloutDeath(Soldier, Killer);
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

void AZSGameMode_Raid::NotifyPlayerShot(const FVector& From, const FVector& Direction, bool bSuppressed)
{
	// A rifle carries a long way over open sand; a suppressed one is only heard close by, and as a noise to go and
	// look at, not as gunfire (no alarm).
	ReportNoise(From, From, bSuppressed ? 1800.f : 9000.f, EZSRaidTeam::Seal, !bSuppressed);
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
	else if (What == TEXT("order"))
	{
		GiveOrder(static_cast<EZSRaidOrder>(FMath::Clamp(FMath::RoundToInt32(A), 0, 3)));
	}
	else if (What == TEXT("next"))
	{
		// (A test turning the briefing's pages; "next 1" skips the rest of it. On the ride in: skip to the dismount.)
		if (IsInsertion()) { SkipInsertion(); } else { AdvanceBriefing(A > 0.5f); }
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
		}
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
		if (APlayerController* PC = Cast<APlayerController>(Char->GetController())) { PC->SetControlRotation(FRotator(-12.f, 10.f, 0.f)); }
		UE_LOG(LogZS, Log, TEXT("Raid ammo: at point %d, %s."), i, *Points[i].ToCompactString());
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
				UE_LOG(LogZS, Log, TEXT("Raid soldier: %s [%s] %s%s%s hp %.0f alerted %d sees %d notice %.2f fired %d, %.0f cm from you, feet %.0f above ground, speed %.0f"),
					*S->CallSign.ToString(), S->Team == EZSRaidTeam::Seal ? TEXT("SEAL") : TEXT("hostile"), Names[int32(S->GetState())], S->IsInCover() ? TEXT(" in-cover") : TEXT(""), S->IsDucked() ? TEXT(" ducked") : TEXT(""), S->GetHealth()->GetHealth(),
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
		BotDrySince = -1.0;
		bBotDryGaveUp = false;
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

void AZSGameMode_Raid::LogFrameRate(const TCHAR* What)
{
	UE_LOG(LogZS, Log, TEXT("Raid frame rate (%s): %.0f a second on average over %.0f s (%d frames), worst frame %.0f ms; %d soldiers alive."), What,
		DevFrameTime > 0.0 ? DevFrames / DevFrameTime : 0.0, DevFrameTime, DevFrames, DevWorstFrame * 1000.f, CountFit(EZSRaidTeam::Hostile) + CountFit(EZSRaidTeam::Seal));
	DevFrames = 0;
	DevFrameTime = 0.0;
	DevWorstFrame = 0.f;
}

bool AZSGameMode_Raid::MayHitLeader(float Distance) const
{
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

void AZSGameMode_Raid::NoteLeaderHit(const AZSRaidSoldier* By, float Distance)
{
	LastLeaderHit = GetWorld()->GetTimeSeconds();
#if !UE_BUILD_SHIPPING
	UE_LOG(LogZS, Log, TEXT("Raid: %s hits you from %.0f m."), By ? *By->CallSign.ToString() : TEXT("?"), Distance / 100.f);
#endif
}
