#include "Rounds/ZSRoundManagerComponent.h"
#include "World/ZSAtmosphereSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Zombies/ZSZombieBase.h"
#include "Movement/ZSMovementComponent.h"
#include "World/ZSSpawnPoint.h"
#include "World/ZSBarricade.h"
#include "World/ZSPickup.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSCameraComponent.h"
#include "Engine/CurveTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Zombieshooter.h"
#include "UI/ZSHUD.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponBase.h"
#include "Profile/ZSLoot.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Combat/ZSHealthComponent.h"
#include "NavigationSystem.h"

namespace
{
	TArray<TWeakObjectPtr<AZSPickup>> GPickups;
}

UZSRoundManagerComponent::UZSRoundManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	RoundCurves = TSoftObjectPtr<UCurveTable>(FSoftObjectPath(TEXT("/Game/ZS/Data/CT_ZSRounds.CT_ZSRounds")));
}

void UZSRoundManagerComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadedCurves = RoundCurves.LoadSynchronous();
	if (!LoadedCurves)
	{
		UE_LOG(LogZS, Warning, TEXT("Round CurveTable %s not found - using built-in round formulas."), *RoundCurves.ToString());
	}
	// The round-change ritual: a rising drone into a hit as a round starts, a bell toll when it's cleared
	// (Tools/Audio/gen_round_stings.py). Pitched explosions if those aren't imported.
	if (!RoundStartSound)
	{
		RoundStartSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Rounds/ZS_RoundStart.ZS_RoundStart"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		bRitualStings = RoundStartSound != nullptr;
	}
	if (!RoundEndSound)
	{
		RoundEndSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Rounds/ZS_RoundEnd.ZS_RoundEnd"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!RoundStartSound)
	{
		RoundStartSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Large_3-1_Cue.Explosion_Large_3-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!RoundEndSound)
	{
		RoundEndSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Medium_1-1_Cue.Explosion_Medium_1-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}


	AZSZombieBase::PreloadMeshes(PreloadedZombieMeshes);
	GPickups.Reset();
	PhaseTimer = bOpenWorld ? FMath::Min(PreGameDuration, 5.f) : PreGameDuration;   // the open world: a short insertion
	if (AZSGameState_Survival* GS = GetState())
	{
		GS->Phase = EZSRoundPhase::PreGame;
		GS->PhaseTimeLeft = PhaseTimer;
	}
}

AZSGameState_Survival* UZSRoundManagerComponent::GetState() const
{
	return GetWorld() ? GetWorld()->GetGameState<AZSGameState_Survival>() : nullptr;
}

APawn* UZSRoundManagerComponent::GetPlayerPawn() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

// ---- Tuning ---------------------------------------------------------------------------------

FZSRoundTuning UZSRoundManagerComponent::GetTuning(int32 Round) const
{
	const float R = static_cast<float>(FMath::Max(Round, 1));
	FZSRoundTuning T;
	// Built-in formulas (also what Data/ZSRounds.csv was generated from). ~1,000 zombies over 20 rounds.
	T.ZombieCount = FMath::RoundToInt((6.f + 2.6f * R + 0.12f * R * R) * 1.25f);   // x1.25: run length tuning (M12)
	T.HealthMultiplier = 1.f + 0.1f * (R - 1.f);
	// Intensity pass: a denser, faster horde from round 1 (more alive at once, quicker spawns, sprinters from round 2).
	T.SpeedMultiplier = FMath::Min(1.4f, 1.f + 0.02f * (R - 1.f));
	T.RunnerChance = FMath::Clamp((R - 1.f) * 0.05f, 0.f, 0.65f);
	T.SpawnInterval = FMath::Max(0.3f, 1.4f - 0.07f * (R - 1.f));
	T.MaxAlive = FMath::Min(32, FMath::RoundToInt(12.f + 2.f * R));

	if (LoadedCurves)
	{
		static const FString Ctx(TEXT("ZSRounds"));
		auto Eval = [this, R](const TCHAR* Row, float Fallback)
		{
			if (const FRealCurve* Curve = LoadedCurves->FindCurve(FName(Row), Ctx, false))
			{
				return Curve->Eval(R, Fallback);
			}
			return Fallback;
		};
		T.ZombieCount = FMath::RoundToInt(Eval(TEXT("ZombieCount"), T.ZombieCount));
		T.HealthMultiplier = Eval(TEXT("HealthMultiplier"), T.HealthMultiplier);
		T.SpeedMultiplier = Eval(TEXT("SpeedMultiplier"), T.SpeedMultiplier);
		T.RunnerChance = Eval(TEXT("RunnerChance"), T.RunnerChance);
		T.SpawnInterval = Eval(TEXT("SpawnInterval"), T.SpawnInterval);
		T.MaxAlive = FMath::RoundToInt(Eval(TEXT("MaxAlive"), T.MaxAlive));
	}
	// Black Ops style health: linear early, then compounding 10 % a round from round 10, so the knife and the starting
	// guns stop one-shotting and the Forge matters (round 10 x2.0, round 15 x3.2, round 20 x5.1).
	if (R >= 10.f)
	{
		T.HealthMultiplier = FMath::Max(T.HealthMultiplier, 1.8f * FMath::Pow(1.1f, R - 9.f));
	}
	// Rounds 1-3 shamble (no sprinters at all, even in surges); sprinters ease in from round 4 (owner playtest).
	T.RunnerChance = R < 4.f ? 0.f : FMath::Min(T.RunnerChance, 0.04f + 0.04f * (R - 3.f));
	T.MaxAlive = FMath::Clamp(T.MaxAlive, 1, MaxAliveCeiling);
	// The game's pace slows the horde with the player (and spaces the spawns to match).
	const float Pace = ZSGamePace();
	T.SpeedMultiplier *= Pace;
	T.SpawnInterval /= Pace;
	return T;
}

// ---- Flow -----------------------------------------------------------------------------------

void UZSRoundManagerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AZSGameState_Survival* GS = GetState();
	if (!GS || bRunOver)
	{
		return;
	}
	GS->RunTime += DeltaTime;
	if (bOpenWorld)
	{
		TickField();
	}

	switch (GS->Phase)
	{
	case EZSRoundPhase::PreGame:
	case EZSRoundPhase::Break:
		PhaseTimer -= DeltaTime;
		GS->PhaseTimeLeft = FMath::Max(0.f, PhaseTimer);
		if (PhaseTimer <= 0.f)
		{
			// The open world's first threat is the operation's (a night op starts harder).
			StartRound(bOpenWorld && GS->Round == 0 ? FMath::Clamp(GS->StartThreat, 1, MaxThreat) : GS->Round + 1);
		}
		break;

	case EZSRoundPhase::Active:
	{
		SpawnTimer -= DeltaTime;
		TickDirector(DeltaTime);
		if (bOpenWorld)
		{
			// Endless: the threat level climbs on a clock, the far-behind are recycled, and the population is topped
			// up around the player (or around the LZ while the exfil is held).
			ThreatTimer += DeltaTime;
			if (ThreatTimer >= ThreatInterval && GS->Round < MaxThreat && !bSiege)
			{
				RaiseThreat();
			}
			RecycleTimer -= DeltaTime;
			if (RecycleTimer <= 0.f)
			{
				RecycleTimer = 2.f;
				RecycleFarZombies();
			}
			ToSpawn = 1000000;
			TickHorde(DeltaTime);
			TickBlackout(DeltaTime);
			LODTimer -= DeltaTime;
			if (LODTimer <= 0.f)
			{
				LODTimer = 0.5f;
				TickZombieLOD();
			}
		}
		const bool bHordeOn = bOpenWorld && GetState() && GetState()->HordeState == 2;
		if (bHordeOn && HordeToSpawn > 0)
		{
			// The mob pours in from its side, a few a second, as many alive as the caps allow (its own, and 100 in all).
			HordeSpawnTimer -= DeltaTime;
			if (HordeSpawnTimer <= 0.f && HordeMembers.Num() < HordeAliveCap && Alive < 100)
			{
				bHordeSpawning = true;
				const bool bOk = SpawnOne();
				bHordeSpawning = false;
				HordeSpawnTimer = bOk ? FMath::FRandRange(0.06f, 0.12f) : 0.2f;
				HordeFailTime = bOk ? 0.f : HordeFailTime + 0.2f;
				bHordeSwung = bOk ? false : bHordeSwung;
				bHordeFallback |= HordeFailTime >= 6.f;
			}
		}
		// The open world surges from the very start (the owner: more intensity); round-based maps from SurgeFromRound.
		if (GS->Round >= (bOpenWorld ? 1 : SurgeFromRound) && !bBossRound && ReliefLeft <= 0.f && SurgeLeft <= 0 && !(bOpenWorld && (bSiege || bHordeOn)))
		{
			// A player who is coping gets the next horde sooner; one who is struggling, later. No horde while they're
			// already pressed (above 0.6); one is forced after 45 s of build-up (100 s in the open world, where the
			// 60-90 s timer is the rhythm).
			SurgeTimer -= DeltaTime * FMath::Lerp(1.3f, 0.7f, Intensity);
			if ((SurgeTimer <= 0.f && Intensity <= 0.6f) || BuildUpTime >= (bOpenWorld ? 100.f : 45.f))
			{
				SurgeTimer = bOpenWorld ? FMath::FRandRange(60.f, 90.f) : SurgeInterval * FMath::FRandRange(0.8f, 1.2f);
				if (ToSpawn >= 4)
				{
					StartSurge();
				}
				else
				{
					BuildUpTime = 0.f;
				}
			}
		}
		// A surge pours its zombies in quickly and may go a few over the live cap. The exfil siege adds its own.
		// (While a horde is on you the trickle pauses: the horde is the fight. Not during the exfil hold: the siege
		// always gets its own.)
		if ((!bHordeOn || bSiege) && ToSpawn > 0 && Alive - HordeMembers.Num() < Tuning.MaxAlive + (SurgeLeft > 0 ? 6 : 0) + (bSiege ? 12 : 0) && SpawnTimer <= 0.f)
		{
			const bool bSurging = SurgeLeft > 0;
			if (SpawnOne())
			{
				SurgeLeft = FMath::Max(0, SurgeLeft - 1);
				// In relief the trickle slows right down: a breather after a peak.
				const bool bDark = bOpenWorld && GS->BlackoutState == 2;
				SpawnTimer = bSiege ? FMath::FRandRange(0.25f, 0.45f)
					: (bSurging ? 0.2f : Tuning.SpawnInterval * FMath::FRandRange(0.7f, 1.3f) * GetReliefSpawnScale() * (bDark ? 0.65f : 1.f));
			}
			else
			{
				SpawnTimer = 0.25f;   // every point in view: try again soon (the surge keeps its count)
			}
		}
		GS->ZombiesRemaining = bOpenWorld ? Alive : ToSpawn + Alive;
		// The last stragglers (all spawned, two or fewer left) break into a run after 20 s, so a round never stalls
		// on one shambler lost at the back of the map.
		if (ToSpawn <= 0 && Alive > 0 && Alive <= 2 && !bBossRound)
		{
			StragglerTime += DeltaTime;
			if (StragglerTime >= 20.f && !bStragglersHurried)
			{
				bStragglersHurried = true;
				for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
				{
					if (!It->IsDead() && !It->IsBoss())
					{
						It->Hurry(340.f * ZSGamePace());
					}
				}
				UE_LOG(LogZS, Log, TEXT("Last %d zombie(s) hurried"), Alive);
			}
		}
		else
		{
			StragglerTime = 0.f;
			bStragglersHurried = false;
		}
		if (ToSpawn <= 0 && Alive <= 0 && !bBossRound)
		{
			// Round cleared.
			GS->Phase = EZSRoundPhase::Break;
			PhaseTimer = BreakDuration;
			GS->PhaseTimeLeft = PhaseTimer;
			PlayStinger(RoundEndSound, 0.35f, 0.55f);
			UE_LOG(LogZS, Log, TEXT("Round %d cleared - break %.0f s"), GS->Round, BreakDuration);
			// The round's last kill plays out in slow motion for a moment (0.4 s real time).
			UGameplayStatics::SetGlobalTimeDilation(this, 0.35f);
			FTimerHandle SlowMo;
			GetWorld()->GetTimerManager().SetTimer(SlowMo, FTimerDelegate::CreateWeakLambda(GetOwner(), [World = GetWorld()]()
			{
				UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
			}), 0.4f * 0.35f, false);
			if (bBlitzRound)
			{
				// Survived the blitz: a bonus and every gun topped up.
				bBlitzRound = false;
				GS->bBlitzRound = false;
				if (AZSGameMode_Survival* BlitzGM = Cast<AZSGameMode_Survival>(GetOwner()))
				{
					BlitzGM->AddReward(150, 500, NSLOCTEXT("ZS", "BlitzSurvived", "BLITZ SURVIVED - AMMO REFILLED"), true);
				}
				if (const AZSPlayerCharacter* P = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
				{
					if (UZSWeaponComponent* W = P->GetWeaponComponent()) { W->RefillAllAmmo(); }
				}
			}
			if (AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner()))
			{
				GM->OnRoundCleared(GS->Round);
			}
		}
		break;
	}

	default:
		break;
	}
}

void UZSRoundManagerComponent::StartRound(int32 Round)
{
	SpawnBlockedSince = -1.f;
	PowerUpsThisRound = 0;
	KillsSincePowerUp = FMath::Min(KillsSincePowerUp, 20);
	SpawnPoints.Reset();
	for (TActorIterator<AZSSpawnPoint> It(GetWorld()); It; ++It)
	{
		SpawnPoints.Add(*It);
	}
	if (Round == 1 || (GetState() && GetState()->Round == 0))
	{
		UE_LOG(LogZS, Log, TEXT("Round manager: %d spawn points%s."), SpawnPoints.Num(), SpawnPoints.Num() == 0 ? TEXT(" (using a ring around the player)") : TEXT(""));
	}
	AZSGameState_Survival* GS = GetState();
	Tuning = bOpenWorld ? GetOpenTuning(Round) : GetTuning(Round);
	ToSpawn = bOpenWorld ? 1000000 : Tuning.ZombieCount;
	bBossRound = !bOpenWorld && Round == GS->WinRound;
	if (bBossRound)
	{
		// Boss round: the Abomination plus a small escort; its roars call in more.
		ToSpawn = 10;
		Tuning.MaxAlive = FMath::Min(Tuning.MaxAlive, 18);
	}
	// Blitz: every 5th round before the boss, the whole round sprints (a few fewer of them, more at once).
	bBlitzRound = !bOpenWorld && !bBossRound && Round >= 10 && Round % 5 == 0;
	if (bBlitzRound)
	{
		ToSpawn = FMath::Max(6, FMath::RoundToInt(ToSpawn * 0.7f));
		Tuning.MaxAlive = FMath::Min(Tuning.MaxAlive + 4, MaxAliveCeiling + 4);
	}
	GS->bBlitzRound = bBlitzRound;
	SpawnTimer = 0.5f;
	// First surge early, while most of the round is still to come (none in a blitz). The open world gives the player
	// a minute to get their bearings first.
	SurgeTimer = bBlitzRound ? 1.e6f : (bOpenWorld ? 40.f : 9.f);
	SurgeLeft = 0;
	ReliefLeft = 0.f;
	ReliefTime = 0.f;
	BuildUpTime = 0.f;
	Intensity = 0.f;
	GS->Intensity = 0.f;
	GS->DirectorPhase = 0;
	GS->Round = Round;
	GS->Phase = EZSRoundPhase::Active;
	GS->RoundStartTime = GetWorld()->GetTimeSeconds();
	if (AZSGameMode_Survival* RoundGM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>()) { RoundGM->OnRoundStarted(Round); }
	GS->ZombiesRemaining = ToSpawn + Alive;
	PlayStinger(RoundStartSound, 0.45f, 0.6f);
	if (bBossRound)
	{
		SpawnBoss();
	}
	UE_LOG(LogZS, Log, TEXT("%s %d: %d zombies, health x%.2f, speed x%.2f, runners %.0f%%, interval %.2fs, max alive %d"), bOpenWorld ? TEXT("Threat") : TEXT("Round"),
		Round, Tuning.ZombieCount, Tuning.HealthMultiplier, Tuning.SpeedMultiplier, Tuning.RunnerChance * 100.f, Tuning.SpawnInterval, Tuning.MaxAlive);
}

// ---- Open world -------------------------------------------------------------------------------

FZSRoundTuning UZSRoundManagerComponent::GetOpenTuning(int32 Threat) const
{
	// A dense, pushy crowd (the city is big): a few sprinters from the start, more every level, tougher and quicker
	// every level (threat 12: health x3.2).
	const float T = static_cast<float>(FMath::Clamp(Threat, 1, MaxThreat));
	FZSRoundTuning R;
	R.ZombieCount = 1000000;
	// 2026-12-14 (owner): 20% more health and a little faster than the first expedition tuning, for pace and energy.
	R.HealthMultiplier = 1.62f + 0.144f * (T - 1.f);
	R.SpeedMultiplier = FMath::Min(1.5f, 1.22f + 0.025f * (T - 1.f));
	R.RunnerChance = FMath::Min(0.5f, 0.08f + 0.04f * (T - 1.f));
	// Three times the crowd of before (45 alive at threat 1, up to 90): the city should feel overrun.
	R.SpawnInterval = FMath::Max(0.2f, 0.55f - 0.03f * (T - 1.f));
	// 2026-12-15 (owner): zombies scattered all over the map from the start (the field), so the hunters - the ones that
	// keep coming - are a little fewer: 36 at threat 1, up to 80.
	R.MaxAlive = FMath::Min(80, FMath::RoundToInt(36.f + 4.f * (T - 1.f)));
	const float Pace = ZSGamePace();
	R.SpeedMultiplier *= Pace;
	R.SpawnInterval /= Pace;
	return R;
}

void UZSRoundManagerComponent::RaiseThreat()
{
	AZSGameState_Survival* GS = GetState();
	if (!GS)
	{
		return;
	}
	ThreatTimer = 0.f;
	++GS->Round;
	GS->ThreatTime = GetWorld()->GetTimeSeconds();
	Tuning = GetOpenTuning(GS->Round);
	PlayStinger(RoundStartSound, 0.35f, 0.55f);
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		GM->OnRoundStarted(GS->Round);
	}
	UE_LOG(LogZS, Log, TEXT("Threat %d: health x%.2f, speed x%.2f, runners %.0f%%, interval %.2fs, max alive %d"),
		GS->Round, Tuning.HealthMultiplier, Tuning.SpeedMultiplier, Tuning.RunnerChance * 100.f, Tuning.SpawnInterval, Tuning.MaxAlive);
}

void UZSRoundManagerComponent::SetSiege(bool bOn, const FVector& Center)
{
	bSiege = bOn;
	SiegeCenter = Center;
	if (bOn)
	{
		SpawnTimer = 0.f;
		SurgeLeft = 0;   // the siege brings its own
		bAlphaPending = false;
		Tuning.RunnerChance = FMath::Min(0.6f, Tuning.RunnerChance + 0.3f);
		LurkGroupLeft = 0;
		// The rotor wakes the quarter (120 m round the LZ), not the whole city's field in one frame.
		AZSZombieBase::AlertNoise(GetWorld(), Center, FMath::Max(RecycleDistance, 12000.f), 1.f);
	}
	else if (const AZSGameState_Survival* GS = GetState())
	{
		Tuning = GetOpenTuning(GS->Round);
	}
	UE_LOG(LogZS, Log, TEXT("Siege %s at %s"), bOn ? TEXT("on") : TEXT("off"), *Center.ToCompactString());
}

void UZSRoundManagerComponent::RecycleFarZombies()
{
	const APawn* Player = GetPlayerPawn();
	if (!Player)
	{
		return;
	}
	const FVector P = Player->GetActorLocation();
	int32 Removed = 0, Living = 0;
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		AZSZombieBase* Z = *It;
		if (Z->IsDead() || Z->IsActorBeingDestroyed())
		{
			continue;
		}
		if (Z->bField)
		{
			// The field keeps its numbers: one left chasing far behind (out of view) stands about where it got to.
			if (!Z->IsLurking() && !HordeMembers.Contains(Z) && FVector::DistSquared2D(Z->GetActorLocation(), P) > FMath::Square(RecycleDistance)
				&& !IsVisibleToPlayer(Z->GetActorLocation() + FVector(0.f, 0.f, 60.f)))
			{
				Z->ReturnToLurk();
			}
			continue;
		}
		if (Z->IsBoss() || FVector::DistSquared2D(Z->GetActorLocation(), P) < FMath::Square(RecycleDistance)
			|| IsVisibleToPlayer(Z->GetActorLocation() + FVector(0.f, 0.f, 60.f)))
		{
			++Living;
			continue;
		}
		Z->OnKilled.RemoveAll(this);
		// A horde member left behind comes round again (running off doesn't end the horde).
		if (HordeMembers.Contains(Z) && GetState() && GetState()->HordeState == 2)
		{
			HordeMembers.Remove(Z);
			++HordeToSpawn;
		}
		Z->Destroy();
		++Removed;
	}
	// The open world runs for 40 minutes: re-count rather than trust the running tally (a zombie destroyed without
	// dying, e.g. fallen out of the world, never decrements it, and the phantoms would thin the spawns out over time).
	Alive = Living;
	if (Removed > 0)
	{
		UE_LOG(LogZS, Verbose, TEXT("Recycled %d far zombie(s)"), Removed);
	}
}

bool UZSRoundManagerComponent::PickOpenSpawnLocation(FVector& OutLocation, FRotator& OutRotation, float MinOverride, float MaxOverride) const
{
	const APawn* Player = GetPlayerPawn();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Player || !Nav)
	{
		return false;
	}
	const FVector P = Player->GetActorLocation();
	// Round the player as they roam; round the LZ (closer in) while the exfil is held.
	const FVector Center = bSiege ? SiegeCenter : P;
	const float MinD = bSiege ? 1800.f : (MinOverride > 0.f ? MinOverride : OpenSpawnMin);
	const float MaxD = bSiege ? 3600.f : (MaxOverride > 0.f ? MaxOverride : OpenSpawnMax);
	// Mostly ahead of where the player is heading, so the street they walk into is the one that's alive.
	const FVector Vel = Player->GetVelocity();
	const float Heading = Vel.SizeSquared2D() > 10000.f ? Vel.Rotation().Yaw : Player->GetActorRotation().Yaw;
	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		const float Yaw = (!bSiege && Attempt % 3 != 2) ? Heading + FMath::FRandRange(-110.f, 110.f) : FMath::FRandRange(0.f, 360.f);
		const FVector Flat = Center + FRotator(0.f, Yaw, 0.f).Vector() * FMath::FRandRange(MinD, MaxD);
		FNavLocation OnNav;
		if (!Nav->ProjectPointToNavigation(Flat, OnNav, FVector(400.f, 400.f, 1500.f)))
		{
			continue;
		}
		const FVector Candidate = OnNav.Location + FVector(0.f, 0.f, 95.f);
		if (FVector::Dist2D(Candidate, P) < (bSiege ? 1400.f : MinD * 0.8f) || FMath::Abs(Candidate.Z - P.Z) > 1500.f)
		{
			continue;
		}
		// Never pop out in plain view; the siege may use a far, visible spot after a while (they're running in).
		if (IsVisibleToPlayer(Candidate) && !(bSiege && Attempt >= 14 && FVector::Dist2D(Candidate, P) > 2600.f))
		{
			continue;
		}
		// Not on a roof or in a sealed basement: it must be able to walk to the player (a full path, not a partial one).
		if (const ANavigationData* NavData = Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
		{
			FNavLocation PlayerOnNav;
			if (Nav->ProjectPointToNavigation(P, PlayerOnNav, FVector(200.f, 200.f, 300.f)))
			{
				FPathFindingQuery Query(this, *NavData, OnNav.Location, PlayerOnNav.Location);
				Query.SetAllowPartialPaths(false);
				if (!Nav->TestPathSync(Query))
				{
					continue;
				}
			}
		}
		OutLocation = Candidate;
		OutRotation = FRotator(0.f, (P - Candidate).Rotation().Yaw, 0.f);
		return true;
	}
	return false;
}

void UZSRoundManagerComponent::EndRun()
{
	bRunOver = true;
	if (AZSGameState_Survival* GS = GetState())
	{
		GS->Phase = EZSRoundPhase::GameOver;
	}
}

void UZSRoundManagerComponent::SkipToRound(int32 Round)
{
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		It->OnKilled.RemoveAll(this);
		It->Destroy();
	}
	Alive = 0;
	if (AZSGameState_Survival* GS = GetState())
	{
		GS->Round = FMath::Max(0, Round - 1);
	}
	StartRound(FMath::Max(1, Round));
}

void UZSRoundManagerComponent::ForceBlackout()
{
	if (AZSGameState_Survival* GS = GetState())
	{
		GS->BlackoutState = 0;
		BlackoutAt = GS->RunTime;
	}
}

void UZSRoundManagerComponent::TickBlackout(float DeltaTime)
{
	AZSGameState_Survival* GS = GetState();
	if (!GS || GS->BlackoutState == 3)
	{
		return;
	}
	if (BlackoutAt < 0.f)
	{
		BlackoutAt = FMath::FRandRange(BlackoutEarliest, BlackoutLatest);
		UE_LOG(LogZS, Log, TEXT("Blackout due at %.0f s"), BlackoutAt);
	}
	UZSAtmosphereSubsystem* Air = GetWorld()->GetSubsystem<UZSAtmosphereSubsystem>();
	AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner());
	if (GS->BlackoutState == 0)
	{
		// Never on top of a horde or the exfil hold, nor straight after a horde: it waits for a quiet moment.
		if (GS->RunTime < BlackoutAt || GS->HordeState != 0 || GS->RunTime - LastHordeEnd < 30.f || bSiege || GS->Phase != EZSRoundPhase::Active)
		{
			return;
		}
		GS->BlackoutState = 1;
		GS->BlackoutLeft = BlackoutWarning;
		if (Air) { Air->SetBlackout(0.f, true); }
		if (GM) { GM->Announce(TEXT("Blackout"), NSLOCTEXT("ZS", "PowerFailing", "POWER FAILING"), 3, NSLOCTEXT("ZS", "PowerFailingSub", "FLASHLIGHT: L / D-PAD DOWN")); }
		UE_LOG(LogZS, Log, TEXT("Blackout: warning at %.0f s"), GS->RunTime);
		return;
	}
	GS->BlackoutLeft -= DeltaTime;
	if (GS->BlackoutState == 1 && GS->BlackoutLeft <= 0.f)
	{
		GS->BlackoutState = 2;
		GS->BlackoutLeft = BlackoutDuration;
		GS->BlackoutFrom = GS->RunTime;
		if (Air) { Air->SetBlackout(1.f, false); }
		// Torches on: in the dark nobody should have to hunt for the key first.
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			AZSPlayerCharacter* Char = It->IsValid() ? Cast<AZSPlayerCharacter>((*It)->GetPawn()) : nullptr;
			if (Char && !Char->IsFlashlightOn()) { Char->ToggleFlashlight(); }
		}
		// The dark comes with a rush, and an alpha leads it.
		SurgeLeft = FMath::Max(SurgeLeft, 12 + 2 * FMath::Min(GS->Round, 5));
		bAlphaPending = true;
		BuildUpTime = 0.f;
		GS->DirectorPhase = 1;
		if (RoundStartSound) { UGameplayStatics::PlaySound2D(this, RoundStartSound, 0.45f, 0.7f); }
		if (GM) { GM->Announce(TEXT("Blackout"), NSLOCTEXT("ZS", "Blackout", "BLACKOUT"), 3, NSLOCTEXT("ZS", "BlackoutSub", "LOOT FOUND IN THE DARK IS WORTH DOUBLE")); }
		UE_LOG(LogZS, Log, TEXT("Blackout: lights out at %.0f s (surge %d)"), GS->RunTime, SurgeLeft);
	}
	else if (GS->BlackoutState == 2 && GS->BlackoutLeft <= 0.f)
	{
		GS->BlackoutState = 3;
		GS->BlackoutLeft = 0.f;
		GS->BlackoutTo = GS->RunTime;
		if (Air) { Air->SetBlackout(0.f, false); }
		if (GM) { GM->Announce(TEXT("Blackout"), NSLOCTEXT("ZS", "PowerBack", "POWER RESTORED"), 2, FText::GetEmpty()); }
		UE_LOG(LogZS, Log, TEXT("Blackout: power back at %.0f s"), GS->RunTime);
	}
}

void UZSRoundManagerComponent::StartSurge()
{
	AZSGameState_Survival* GS = GetState();
	const int32 Round = GS ? GS->Round : 1;
	// Open world: a rush of 10-20 from one side, sprinters among them - short, sharp, then a breather.
	SurgeLeft = bOpenWorld ? 10 + 2 * FMath::Min(Round, 5) + FMath::RoundToInt((1.f - Intensity) * 4.f)
		: FMath::Min(ToSpawn, 4 + Round / 3 + FMath::RoundToInt((1.f - Intensity) * 4.f));
	BuildUpTime = 0.f;
	if (GS) { GS->DirectorPhase = 1; }
	bAlphaPending = bOpenWorld && (Round >= 2 || FMath::FRand() < 0.5f);
	// A surge is a deep boom, not the round-change ritual (the same cue, preloaded at begin play).
	if (RoundStartSound)
	{
		UGameplayStatics::PlaySound2D(this, RoundStartSound, 0.3f, 0.85f);
	}
	if (AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner()))
	{
		if (bOpenWorld)
		{
			// (Not "horde": that is the big mob every five minutes.)
			GM->Announce(TEXT("Horde"), NSLOCTEXT("ZS", "RushSurge", "THEY HEARD YOU"), 2, NSLOCTEXT("ZS", "RushSub", "RUNNERS INBOUND"));
		}
		else
		{
			GM->Announce(TEXT("Horde"), NSLOCTEXT("ZS", "HordeSurge", "HORDE INCOMING"), 3, NSLOCTEXT("ZS", "HordeSub", "HOLD THE LINE"));
		}
	}
	if (bOpenWorld)
	{
		// The air thickens while they come: the far blocks fade for half a minute, then clear as the rush dies down.
		if (UZSAtmosphereSubsystem* Atmo = GetWorld()->GetSubsystem<UZSAtmosphereSubsystem>()) { Atmo->PulseFog(1.6f, 32.f); }
	}
	UE_LOG(LogZS, Log, TEXT("Horde surge: %d zombies (intensity %.2f)"), SurgeLeft, Intensity);
}

void UZSRoundManagerComponent::TickDirector(float DeltaTime)
{
	// Build-up -> horde -> relief, roughly every 50-90 s. Intensity rises with damage taken (health and armor) and with
	// zombies close by; it only decays when the player has room to breathe, and faster during relief.
	AZSGameState_Survival* GS = GetState();
	const AZSPlayerCharacter* Player = Cast<AZSPlayerCharacter>(GetPlayerPawn());
	const UZSHealthComponent* HC = Player ? Player->GetHealthComponent() : nullptr;
	if (!GS || !HC)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Health = HC->GetHealth(), Armor = HC->GetArmor();
	if (LastPlayerHealth >= 0.f)
	{
		const float Lost = FMath::Max(0.f, LastPlayerHealth - Health) / 120.f + FMath::Max(0.f, LastPlayerArmor - Armor) / 240.f;
		if (Lost > 0.f)
		{
			Intensity += Lost;
			LastHurtTime = Now;
		}
	}
	LastPlayerHealth = Health;
	LastPlayerArmor = Armor;

	ScanTimer -= DeltaTime;
	if (ScanTimer <= 0.f)
	{
		ScanTimer = 0.25f;
		CloseZombies = 0;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && FVector::DistSquared(It->GetActorLocation(), Player->GetActorLocation()) < FMath::Square(600.f))
			{
				++CloseZombies;
			}
		}
	}
	Intensity += FMath::Min(CloseZombies, 6) * 0.015f * DeltaTime;
	if (ReliefLeft > 0.f)
	{
		Intensity -= 0.10f * DeltaTime;
	}
	else if (CloseZombies <= 2 && Now - LastHurtTime > 3.f)
	{
		Intensity -= 0.05f * DeltaTime;
	}
	Intensity = FMath::Clamp(Intensity, 0.f, 1.f);

	if (ReliefLeft > 0.f)
	{
		ReliefLeft -= DeltaTime;
		ReliefTime += DeltaTime;
		// At least 10 s, then until the player has calmed down (capped at 20 s).
		if (ReliefTime >= 20.f || (ReliefTime >= 10.f && Intensity < 0.35f))
		{
			ReliefLeft = 0.f;
			GS->DirectorPhase = 0;
			BuildUpTime = 0.f;
			UE_LOG(LogZS, Log, TEXT("Director: relief over (%.0f s, intensity %.2f)"), ReliefTime, Intensity);
		}
	}
	else if (Intensity >= 0.85f)
	{
		ReliefLeft = 20.f;
		ReliefTime = 0.f;
		GS->DirectorPhase = 2;
		UE_LOG(LogZS, Log, TEXT("Director: peak - relief"));
	}
	else if (SurgeLeft <= 0 && GS->DirectorPhase == 1)
	{
		GS->DirectorPhase = 0;
		BuildUpTime = 0.f;
	}
	if (GS->DirectorPhase == 0)
	{
		BuildUpTime += DeltaTime;
	}
	GS->Intensity = Intensity;
}

float UZSRoundManagerComponent::GetReliefSpawnScale() const
{
	if (ReliefLeft <= 0.f || bBossRound)
	{
		return 1.f;
	}
	return bBlitzRound ? 1.5f : 2.5f;
}

void UZSRoundManagerComponent::OpenZone(FName Zone)
{
	if (!Zone.IsNone())
	{
		OpenZones.Add(Zone);
		UE_LOG(LogZS, Log, TEXT("Zone opened: %s"), *Zone.ToString());
	}
}

bool UZSRoundManagerComponent::RelocateStraggler(AZSZombieBase* Zombie, bool bForce)
{
	if (!Zombie || Zombie->IsDead() || (!bForce && IsVisibleToPlayer(Zombie->GetActorLocation())))
	{
		return false;
	}
	// A fresh point, never the one it's stuck at (a spawn point wedged against scenery used to catch the same zombie
	// over and over, and the round never ended).
	FVector Loc;
	FRotator Rot;
	bool bRunners = true;
	bool bFound = false;
	for (int32 Try = 0; Try < 6 && !bFound; ++Try)
	{
		bFound = PickSpawnLocation(Loc, Rot, bRunners, false, bForce) && FVector::Dist2D(Loc, Zombie->GetActorLocation()) > 150.f;
	}
	if (!bFound || !Zombie->TeleportTo(Loc, Rot))
	{
		return false;
	}
	const AZSSpawnPoint* From = LastPickedPoint.Get();
	Zombie->SetBarricade(From ? From->Barricade.Get() : nullptr);
	Zombie->ResetGroundHeight();
	return true;
}

void UZSRoundManagerComponent::PlayStinger(USoundBase* Sound, float Volume, float Pitch) const
{
	if (Sound)
	{
		// The made-for-it stings play as they are; the explosion stand-ins are pitched down.
		UGameplayStatics::PlaySound2D(this, Sound, bRitualStings ? 0.9f : Volume, bRitualStings ? 1.f : Pitch);
	}
}

// ---- Spawning -------------------------------------------------------------------------------

bool UZSRoundManagerComponent::IsVisibleToPlayer(const FVector& Point) const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Fwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
	const FVector Target = Point + FVector(0.f, 0.f, 80.f);
	const FVector To = (Target - Eye).GetSafeNormal();
	const float HalfFOV = FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f + 15.f);
	if (FVector::DotProduct(Fwd, To) < FMath::Cos(HalfFOV))
	{
		return false;   // outside the view cone
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSSpawnLOS), false, PC->GetPawn());
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Params);
}

bool UZSRoundManagerComponent::PickSpawnLocation(FVector& OutLocation, FRotator& OutRotation, bool& bOutAllowRunners, bool bForSpawn, bool bAllowVisible) const
{
	const APawn* Player = GetPlayerPawn();
	if (!Player)
	{
		return false;
	}
	const FVector P = Player->GetActorLocation();
	bOutAllowRunners = true;
	LastPickedPoint = nullptr;

	if (bOpenWorld)
	{
		const bool bFound = PickOpenSpawnLocation(OutLocation, OutRotation);
		if (bForSpawn)
		{
			SpawnBlockedSince = bFound ? -1.f : (SpawnBlockedSince < 0.f ? GetWorld()->GetTimeSeconds() : SpawnBlockedSince);
		}
		return bFound;
	}

	if (SpawnPoints.Num() > 0)
	{
		// Valid = enabled, in the distance band, out of view. Pick randomly among the closest few so the horde
		// arrives from varied directions without spawning on the far side of the map.
		TArray<TPair<float, const AZSSpawnPoint*>> Valid;
		TArray<const AZSSpawnPoint*> AnyOpen;   // last resort: an open point even if the player can see it
		TArray<const AZSSpawnPoint*> TooClose;  // open but inside the minimum distance (the player is standing on them)
		const AZSSpawnPoint* Fallback = nullptr;
		float FallbackDist = 0.f;
		bool bZoned = false;
		for (const AZSSpawnPoint* SP : SpawnPoints)
		{
			bZoned |= SP && !SP->Zone.IsNone();
			if (!SP || !SP->bEnabled || !IsZoneOpen(SP->Zone))
			{
				continue;
			}
			const float D = FVector::Dist(SP->GetActorLocation(), P);
			if (D < (SP->MinPlayerDistance >= 0.f ? SP->MinPlayerDistance : MinSpawnDistance))
			{
				TooClose.Add(SP);
				continue;
			}
			AnyOpen.Add(SP);
			if (IsVisibleToPlayer(SP->GetActorLocation()))
			{
				continue;
			}
			if (D <= MaxSpawnDistance)
			{
				Valid.Emplace(D, SP);
			}
			else if (!Fallback || D < FallbackDist)
			{
				Fallback = SP;
				FallbackDist = D;
			}
		}
		Valid.Sort([](const TPair<float, const AZSSpawnPoint*>& A, const TPair<float, const AZSSpawnPoint*>& B) { return A.Key < B.Key; });
		const AZSSpawnPoint* Chosen = Valid.Num() > 0 ? Valid[FMath::RandRange(0, FMath::Min(Valid.Num(), 4) - 1)].Value : Fallback;
		const float Now = GetWorld()->GetTimeSeconds();
		if (bForSpawn && Chosen)
		{
			SpawnBlockedSince = -1.f;
		}
		else if (bForSpawn && SpawnBlockedSince < 0.f)
		{
			SpawnBlockedSince = Now;
		}
		// Every point is in view: wait (the spawn timer retries) rather than pop a zombie in front of the player. Only
		// if that goes on for a while (the player staring down the only open spawn, or standing on them) use one anyway:
		// a boarded spawn room first (they still have to break in), else the farthest open point.
		if (!Chosen && (bForSpawn ? (SpawnBlockedSince >= 0.f && Now - SpawnBlockedSince > VisibleSpawnGrace) : bAllowVisible))
		{
			TArray<const AZSSpawnPoint*>& Pool = AnyOpen.Num() > 0 ? AnyOpen : TooClose;
			float FarD = -1.f;
			for (const AZSSpawnPoint* SP : Pool)
			{
				const float D = FVector::Dist(SP->GetActorLocation(), P) + (SP->Barricade ? 100000.f : 0.f);
				if (D > FarD) { FarD = D; Chosen = SP; }
			}
		}
		if (Chosen)
		{
			// Small jitter so a group from one point doesn't stack.
			OutLocation = Chosen->GetActorLocation() + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0.f);
			OutRotation = FRotator(0.f, (P - OutLocation).Rotation().Yaw, 0.f);
			bOutAllowRunners = Chosen->bAllowRunners;
			LastPickedPoint = Chosen;
			if (Chosen->Barricade)
			{
				OutLocation = Chosen->GetActorLocation() + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 0.f);
				OutRotation = FRotator(0.f, (Chosen->Barricade->GetActorLocation() - OutLocation).Rotation().Yaw, 0.f);
			}
			return true;
		}
		if (bZoned)
		{
			return false;   // a ring could land outside the opened area (behind a closed door)
		}
	}

	// No usable spawn points: a ring around the player, behind or out of sight.
	for (int32 Attempt = 0; Attempt < 16; ++Attempt)
	{
		const float Yaw = FMath::FRandRange(0.f, 360.f);
		const float Dist = FMath::FRandRange(MinSpawnDistance * 1.2f, MinSpawnDistance * 2.5f);
		const FVector Flat = P + FRotator(0.f, Yaw, 0.f).Vector() * Dist;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSSpawnGround), false, Player);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Flat + FVector(0.f, 0.f, 500.f), Flat - FVector(0.f, 0.f, 1500.f), ECC_Visibility, Params))
		{
			continue;
		}
		const FVector Candidate = Hit.ImpactPoint + FVector(0.f, 0.f, 95.f);
		if (IsVisibleToPlayer(Candidate) && Attempt < 12)
		{
			continue;
		}
		OutLocation = Candidate;
		OutRotation = FRotator(0.f, (P - Candidate).Rotation().Yaw, 0.f);
		return true;
	}
	return false;
}

bool UZSRoundManagerComponent::SpawnOne()
{
	FVector Loc;
	FRotator Rot;
	bool bAllowRunners = true;
	// Open world: some spawns are lurking packs further out (standing about in the street until they notice you).
	bool bLurk = false;
	if (bHordeSpawning)
	{
		if (!PickHordeLocation(Loc, Rot))
		{
			return false;
		}
	}
	else if (bOpenWorld && !bSiege && SurgeLeft <= 0)
	{
		// Lurkers never take more than 40% of the population (they persist; the hunters are what keep coming).
		int32 Lurking = 0;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It) { Lurking += It->IsLurking() && !It->bField; }
		if (Lurking >= FMath::Max(2, FMath::FloorToInt(Tuning.MaxAlive * 0.4f)))
		{
			LurkGroupLeft = 0;
		}
		const APawn* Player = GetPlayerPawn();
		if (LurkGroupLeft > 0)
		{
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			FNavLocation Near;
			if (Nav && Player && Nav->GetRandomReachablePointInRadius(LurkAnchor, 320.f, Near) && !IsVisibleToPlayer(Near.Location + FVector(0.f, 0.f, 95.f))
				&& FVector::Dist2D(Near.Location, Player->GetActorLocation()) > OpenSpawnMin)
			{
				Loc = Near.Location + FVector(0.f, 0.f, 95.f);
				Rot = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
				bLurk = true;
				--LurkGroupLeft;
			}
			else
			{
				LurkGroupLeft = 0;   // the player can see the spot now: the pack stays short
			}
		}
		const float LurkShare = FieldWanted > 0 ? 0.f : LurkerShare;   // the field stands about all over the city already
		if (!bLurk && Lurking < FMath::FloorToInt(Tuning.MaxAlive * 0.4f) && FMath::FRand() < LurkShare
			&& PickOpenSpawnLocation(Loc, Rot, OpenSpawnMax * 0.62f, FMath::Min(OpenSpawnMax * 1.12f, 7200.f)))   // inside the 75 m NavMesh
		{
			bLurk = true;
			LurkAnchor = Loc - FVector(0.f, 0.f, 95.f);
			LurkGroupLeft = FMath::RandRange(1, 3);
		}
	}
	if (!bLurk && !bHordeSpawning && !PickSpawnLocation(Loc, Rot, bAllowRunners))
	{
		static double LastWarn = -100.0;
		if (GetWorld()->GetTimeSeconds() - LastWarn > 10.0)
		{
			LastWarn = GetWorld()->GetTimeSeconds();
			UE_LOG(LogZS, Log, TEXT("SpawnOne: no spawn point out of view yet (points=%d) - waiting"), SpawnPoints.Num());
		}
		return false;
	}

	const FTransform T(Rot, Loc);
	AZSZombieBase* Z = GetWorld()->SpawnActorDeferred<AZSZombieBase>(AZSZombieBase::StaticClass(), T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);   // a blocked spawn used to just fail
	if (!Z)
	{
		UE_LOG(LogZS, Warning, TEXT("SpawnOne: spawn blocked at %s"), *Loc.ToCompactString());
		return false;
	}
	const bool bDark = bOpenWorld && GetState() && GetState()->BlackoutState == 2;
	const float RunnerChance = Tuning.RunnerChance + (SurgeLeft > 0 && Tuning.RunnerChance > 0.f ? (bOpenWorld ? 0.3f : 0.2f) : 0.f)   // surges bring sprinters (from round 4)
		+ (bDark ? 0.25f : 0.f);   // the dark brings them at any threat
	Z->ZombieType = (bAllowRunners && (bBlitzRound || FMath::FRand() < RunnerChance)) ? EZSZombieType::Runner : EZSZombieType::Walker;
	// The middle pace: from round 3 a growing share of walkers jog (8% a round, up to 45%).
	if (Z->ZombieType == EZSZombieType::Walker && GetState() && GetState()->Round >= 3)
	{
		Z->bJogger = FMath::FRand() < FMath::Min(0.45f, (GetState()->Round - 2) * 0.08f);
	}
	// Specials join from round 4 on (Brutes from round 10, at most 2 alive).
	if (const AZSGameState_Survival* RoundGS = GetState())
	{
		const int32 Round = RoundGS->Round;
		struct FSpecial { EZSZombieType Type; int32 FromRound; float Chance; };
		static const FSpecial Specials[] = {
			{ EZSZombieType::Crawler, 4, 0.06f }, { EZSZombieType::Exploder, 5, 0.05f }, { EZSZombieType::Spitter, 7, 0.05f },
			{ EZSZombieType::Screamer, 9, 0.03f }, { EZSZombieType::Brute, 10, 0.025f } };
		float Roll = bBlitzRound ? 2.f : FMath::FRand();   // no specials in a blitz
		for (const FSpecial& S : Specials)
		{
			if (Round < S.FromRound) { continue; }
			const float Chance = S.Chance * FMath::Min(2.f, 1.f + (Round - S.FromRound) * 0.06f);
			if (Roll < Chance)
			{
				int32 Brutes = 0;
				for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It) { Brutes += (!It->IsDead() && It->ZombieType == EZSZombieType::Brute); }
				if (S.Type != EZSZombieType::Brute || Brutes < 2) { Z->ZombieType = S.Type; }
				break;
			}
			Roll -= Chance;
		}
	}
	Z->bLurker = bLurk;
	// Each open-world surge is led by an alpha (the first of the rush).
	if (bAlphaPending && bOpenWorld && !bLurk && !bHordeSpawning && SurgeLeft > 0)
	{
		bAlphaPending = false;
		Z->ZombieType = EZSZombieType::Runner;
		Z->bAlpha = true;
	}
	// Open world: a share of the walkers are plated (8% at threat 1, up to 30%).
	if (bOpenWorld && Z->ZombieType == EZSZombieType::Walker && GetState())
	{
		Z->bArmored = FMath::FRand() < FMath::Min(0.3f, 0.08f + 0.025f * (GetState()->Round - 1));
	}
	if (bLurk && Z->ZombieType != EZSZombieType::Runner && Z->ZombieType != EZSZombieType::Walker)
	{
		Z->ZombieType = EZSZombieType::Walker;   // specials come hunting; packs are walkers (and the odd sprinter)
	}
	if (bHordeSpawning)
	{
		// A mob: mostly joggers, a fifth sprinting at the front, the odd special; no Brutes.
		const int32 Threat = GetState() ? GetState()->Round : 1;
		const float Roll = FMath::FRand();
		if (Z->ZombieType == EZSZombieType::Brute || Roll < 0.6f)
		{
			Z->ZombieType = Roll < FMath::Min(0.35f, 0.18f + 0.02f * Threat) ? EZSZombieType::Runner : EZSZombieType::Walker;
		}
		Z->bJogger = Z->ZombieType == EZSZombieType::Walker && FMath::FRand() < 0.65f;
	}
	Z->HealthMultiplier = Tuning.HealthMultiplier;
	Z->SpeedMultiplier = Tuning.SpeedMultiplier;
	if (const AZSSpawnPoint* From = LastPickedPoint.Get())
	{
		Z->SetBarricade(From->Barricade.Get());
	}
	Z->FinishSpawning(T);
	if (!IsValid(Z))
	{
		UE_LOG(LogZS, Warning, TEXT("SpawnOne: zombie invalid after FinishSpawning at %s"), *Loc.ToCompactString());
		--ToSpawn;   // counted as gone, so the round can still finish
		return true;
	}
	Z->OnKilled.AddUObject(this, &ThisClass::HandleZombieKilled);
	if (bHordeSpawning)
	{
		HordeMembers.Add(Z);
		HordeToSpawn = FMath::Max(0, HordeToSpawn - 1);
	}
	else
	{
		UE_LOG(LogZS, Log, TEXT("Spawned %s at %s%s%s"), *Z->GetName(), *Loc.ToCompactString(), Z->Barricade ? *FString::Printf(TEXT(" (outside %s)"), *Z->Barricade->GetName()) : TEXT(""),
			bLurk ? TEXT(" (lurking)") : TEXT(""));
	}
	--ToSpawn;
	++Alive;
	return true;
}

void UZSRoundManagerComponent::HandleZombieKilled(AZSZombieBase* Zombie, AController* Killer, bool bHeadshot)
{
	if (!Zombie || !Zombie->bField)
	{
		Alive = FMath::Max(0, Alive - 1);
	}
	if (AZSGameState_Survival* GS = GetState())
	{
		const bool bByPlayer = Killer && Killer->IsPlayerController();
		if (bByPlayer)
		{
			++GS->Kills;
			GS->Headshots += bHeadshot ? 1 : 0;
			if (AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner()))
			{
				GM->RewardKill(Zombie, bHeadshot);
			}
		}
		GS->ZombiesRemaining = ToSpawn + Alive;
	}
	if (Zombie && !bRunOver)
	{
		// Killed outside its window (still on the far side of the boards): the drop lands just inside, where the
		// player can reach it.
		FVector DropAt = Zombie->GetActorLocation();
		if (Zombie->Barricade)
		{
			DropAt = Zombie->Barricade->GetInsidePoint() + FVector(0.f, 0.f, 60.f);
		}
		MaybeDropPickup(DropAt + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 0.f));
		MaybeDropLoot(Zombie, DropAt);
	}
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<float> CVarLootDropScale(TEXT("zs.LootDropScale"), 1.f, TEXT("Dev: multiplies the loot-gun drop chance."));
#endif

void UZSRoundManagerComponent::MaybeDropLoot(const AZSZombieBase* Zombie, const FVector& At)
{
	const AZSGameState_Survival* GS = GetState();
	if (!GS || !Zombie)
	{
		return;
	}
	const bool bBoss = Zombie->ZombieType == EZSZombieType::Boss;
	const bool bBrute = Zombie->ZombieType == EZSZombieType::Brute;
	if (bOpenWorld && !bBoss && !bBrute && !Zombie->IsSpecial())
	{
		return;   // the open world: ordinary infected carry nothing; the city's crates and valuables are the loot
	}
	const float Chance = bBoss ? 1.f : bBrute ? 0.35f : (LootDropBase + LootDropPerRound * GS->Round) * (Zombie->IsSpecial() ? 2.f : 1.f);
#if !UE_BUILD_SHIPPING
	const float DevScale = CVarLootDropScale.GetValueOnGameThread();
#else
	const float DevScale = 1.f;
#endif
	if (FMath::FRand() >= Chance * DevScale)
	{
		return;
	}
	// A gun the player has unlocked (not the always-stocked starters), primaries more often.
	const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this);
	const int32 Level = Profile ? Profile->GetUnlockLevel() : 1;
	TArray<FName> Pool;
	for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
	{
		if (E.Class && !E.bStarter && E.RequiredLevel <= Level)
		{
			Pool.Add(E.ItemId);
			if (E.bPrimary) { Pool.Add(E.ItemId); }
		}
	}
	if (Pool.Num() == 0)
	{
		return;
	}
	FRandomStream Rng(FMath::Rand());
	const float Luck = FMath::Clamp(GS->Round / 25.f, 0.f, 1.f) + (bBoss ? 0.6f : (bBrute ? 0.3f : 0.f));
	const EZSRarity Rarity = bBoss ? FMath::Max(EZSRarity::Rare, ZSLoot::PickRarity(Rng, Luck)) : ZSLoot::PickRarity(Rng, Luck);
	const FZSInventoryWeapon Loot = ZSLoot::Roll(Pool[Rng.RandRange(0, Pool.Num() - 1)], Rarity, GS->Round, Rng);
	if (bBoss)
	{
		// The boss's death ends the run moments later: its gun goes straight into the bag.
		if (AZSGameState_Survival* MGS = GetState()) { MGS->RunLoot.Add(Loot); }
		if (AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner()))
		{
			GM->Announce(TEXT("Exotic"), NSLOCTEXT("ZS", "AnnBossLoot", "BOSS LOOT"), 6, ZSLoot::Describe(Loot));
		}
		UE_LOG(LogZS, Log, TEXT("Boss loot: %s"), *ZSLoot::Describe(Loot).ToString());
		return;
	}

	FVector Ground = At + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLootGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Ground, Ground - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
	{
		Ground = Hit.ImpactPoint;
	}
	const FTransform T(FRotator::ZeroRotator, Ground + FVector(0.f, 0.f, 10.f));
	if (AZSPickup* Pickup = GetWorld()->SpawnActorDeferred<AZSPickup>(AZSPickup::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Pickup->Type = EZSPickupType::Loot;
		Pickup->Loot = Loot;
		Pickup->FinishSpawning(T);
		UE_LOG(LogZS, Log, TEXT("Loot dropped: %s"), *ZSLoot::Describe(Loot).ToString());
	}
}

void UZSRoundManagerComponent::MaybeDropPickup(const FVector& Location)
{
	GPickups.RemoveAll([](const TWeakObjectPtr<AZSPickup>& P) { return !P.IsValid(); });
	// Power-ups: rarer, one on the ground at a time.
	EZSPickupType PowerUp = EZSPickupType::Health;
	bool bPowerUp = false;
	const bool bPowerUpOnGround = GPickups.ContainsByPredicate([](const TWeakObjectPtr<AZSPickup>& P) { return ZSIsPowerUpPickup(P->Type); });
	// The open world has no power-ups (a round-mode thing): kills there only drop the odd ammo box.
	const bool bCanDrop = !bOpenWorld && PowerUpsThisRound < MaxPowerUpsPerRound && !bPowerUpOnGround;
	if (bCanDrop)
	{
		++KillsSincePowerUp;   // the dry spell only counts kills that could have dropped one
	}
	if (bCanDrop && (FMath::FRand() < PowerUpDropChance || KillsSincePowerUp >= PowerUpPityKills))
	{
		// The cycle: a shuffled deck with the common ones in twice (Overkill, Payday, One Shot, Resupply x2; Scorched
		// Earth, Fortify, Clearance x1). Drawn from the top, reshuffled when empty.
		if (PowerUpCycle.Num() == 0)
		{
			PowerUpCycle = { EZSPickupType::Overkill, EZSPickupType::Overkill, EZSPickupType::Payday, EZSPickupType::Payday,
				EZSPickupType::OneShot, EZSPickupType::OneShot, EZSPickupType::Resupply, EZSPickupType::Resupply,
				EZSPickupType::ScorchedEarth, EZSPickupType::Fortify, EZSPickupType::Clearance };
			for (int32 i = PowerUpCycle.Num() - 1; i > 0; --i)
			{
				PowerUpCycle.Swap(i, FMath::RandRange(0, i));
			}
		}
		PowerUp = PowerUpCycle.Pop(EAllowShrinking::No);
		bPowerUp = true;
		++PowerUpsThisRound;
		KillsSincePowerUp = 0;
		UE_LOG(LogZS, Log, TEXT("Power-up drop %d this round (%d left in the cycle)"), PowerUpsThisRound, PowerUpCycle.Num());
	}
	// The open world: kills also drop ammo boxes (about one in nine), so a long fight away from the caches is possible.
	// Ammo boxes have their own cap (4 on the ground), so boxes left lying (full reserves) never block health/armor.
	int32 AmmoOnGround = 0;
	for (const TWeakObjectPtr<AZSPickup>& Weak : GPickups) { AmmoOnGround += Weak->Type == EZSPickupType::Ammo ? 1 : 0; }
	const bool bAmmoDrop = !bPowerUp && bOpenWorld && AmmoOnGround < 4 && FMath::FRand() < OpenAmmoDropChance;
	if (!bPowerUp && !bAmmoDrop && (bOpenWorld || GPickups.Num() - AmmoOnGround >= MaxPickupsAlive || FMath::FRand() >= PickupDropChance))
	{
		return;
	}
	FHitResult Hit;
	FVector Ground = Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSPickupGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location, Location - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
	{
		Ground = Hit.ImpactPoint;
	}
	const FTransform T(FRotator::ZeroRotator, Ground + FVector(0.f, 0.f, 10.f));
	if (AZSPickup* Pickup = GetWorld()->SpawnActorDeferred<AZSPickup>(AZSPickup::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Pickup->Type = bPowerUp ? PowerUp : (bAmmoDrop ? EZSPickupType::Ammo : (FMath::FRand() < ArmorDropShare ? EZSPickupType::Armor : EZSPickupType::Health));
		Pickup->FinishSpawning(T);
		GPickups.Add(Pickup);
		UE_LOG(LogZS, Log, TEXT("Dropped %s pickup"), bAmmoDrop ? TEXT("ammo") : (Pickup->Type == EZSPickupType::Armor ? TEXT("armor") : TEXT("health")));
	}
}

AZSZombieBase* UZSRoundManagerComponent::SpawnLurkerAt(const FVector& Location, float Yaw, int32 ForceType)
{
	// Not past the crowd cap by much, and only where the NavMesh is (so it can walk out of wherever it stands).
	if (bRunOver || Alive >= Tuning.MaxAlive + 12)
	{
		return nullptr;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation OnNav;
	if (!Nav || !Nav->ProjectPointToNavigation(Location - FVector(0.f, 0.f, 95.f), OnNav, FVector(60.f, 60.f, 150.f)))
	{
		return nullptr;
	}
	const FTransform T(FRotator(0.f, Yaw, 0.f), OnNav.Location + FVector(0.f, 0.f, 95.f));
	AZSZombieBase* Z = GetWorld()->SpawnActorDeferred<AZSZombieBase>(AZSZombieBase::StaticClass(), T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Z)
	{
		return nullptr;
	}
	Z->ZombieType = ForceType >= 0 ? static_cast<EZSZombieType>(ForceType)
		: (FMath::FRand() < Tuning.RunnerChance ? EZSZombieType::Runner : EZSZombieType::Walker);
	Z->bLurker = true;
	Z->bArmored = Z->ZombieType == EZSZombieType::Walker && FMath::FRand() < 0.25f;   // stash-house guards are often plated
	Z->HealthMultiplier = Tuning.HealthMultiplier;
	Z->SpeedMultiplier = Tuning.SpeedMultiplier;
	Z->FinishSpawning(T);
	if (!IsValid(Z))
	{
		return nullptr;
	}
	Z->OnKilled.AddUObject(this, &ThisClass::HandleZombieKilled);
	++Alive;
	return Z;
}

void UZSRoundManagerComponent::SpawnExtra(int32 Count)
{
	ToSpawn += FMath::Max(0, Count);
	SpawnTimer = 0.f;
}

void UZSRoundManagerComponent::SpawnBoss()
{
	// Farthest spawn point from the player (or a ring around them).
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	FVector Loc = Player ? Player->GetActorLocation() + Player->GetActorForwardVector() * 2500.f : FVector::ZeroVector;
	float Best = -1.f;
	for (const AZSSpawnPoint* SP : SpawnPoints)
	{
		if (!SP || !Player) { continue; }
		const float D = FVector::Dist(SP->GetActorLocation(), Player->GetActorLocation());
		if (D > Best && D < 6000.f) { Best = D; Loc = SP->GetActorLocation(); }
	}
	Loc.Z += 120.f;   // room for the scaled capsule
	const FTransform T(Player ? (Player->GetActorLocation() - Loc).GetSafeNormal2D().Rotation() : FRotator::ZeroRotator, Loc);
	AZSZombieBase* Boss = GetWorld()->SpawnActorDeferred<AZSZombieBase>(AZSZombieBase::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Boss)
	{
		UE_LOG(LogZS, Error, TEXT("Boss failed to spawn at %s"), *Loc.ToCompactString());
		return;
	}
	Boss->ZombieType = EZSZombieType::Boss;
	Boss->FinishSpawning(T);
	Boss->OnKilled.AddUObject(this, &ThisClass::HandleZombieKilled);
	Boss->OnKilled.AddLambda([this](AZSZombieBase*, AController*, bool)
	{
		if (AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner())) { GM->OnBossKilled(); }
	});
	++Alive;
	UE_LOG(LogZS, Log, TEXT("Boss spawned at %s"), *Loc.ToCompactString());
}

// ---------------------------------------------------------------------------------------------------------------------
// Open-world hordes and crowd detail.

namespace
{
	FText CompassWord(float Yaw)
	{
		// The map's north is +X (yaw 0), east +Y (yaw 90).
		static const TCHAR* Words[] = { TEXT("NORTH"), TEXT("NORTH-EAST"), TEXT("EAST"), TEXT("SOUTH-EAST"), TEXT("SOUTH"), TEXT("SOUTH-WEST"), TEXT("WEST"), TEXT("NORTH-WEST") };
		const int32 I = ((FMath::RoundToInt(FRotator::NormalizeAxis(Yaw) / 45.f) % 8) + 8) % 8;
		return FText::FromString(Words[I]);
	}
}

bool UZSRoundManagerComponent::PickHordeLocation(FVector& OutLocation, FRotator& OutRotation) const
{
	const APawn* Player = GetPlayerPawn();
	const AZSGameState_Survival* GS = GetState();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	if (!Player || !GS || !Nav || !NavData)
	{
		return false;
	}
	const FVector P = Player->GetActorLocation();
	// Nothing on its side for a while (the map's edge, a dead end): they come from wherever they can.
	if (bHordeFallback)
	{
		return PickOpenSpawnLocation(OutLocation, OutRotation, 4000.f, 6800.f);
	}
	FNavLocation PlayerOnNav;
	const bool bPlayerOnNav = Nav->ProjectPointToNavigation(P, PlayerOnNav, FVector(200.f, 200.f, 300.f));
	for (int32 Attempt = 0; Attempt < 6; ++Attempt)
	{
		// A 60-degree front, 50-68 m out (inside the NavMesh the player carries); they're meant to be seen coming.
		const float Yaw = GS->HordeYaw + FMath::FRandRange(-30.f, 30.f) + (Attempt >= 4 ? FMath::FRandRange(-40.f, 40.f) : 0.f);
		const FVector Flat = P + FRotator(0.f, Yaw, 0.f).Vector() * FMath::FRandRange(5000.f, 6800.f);
		FNavLocation OnNav;
		if (!Nav->ProjectPointToNavigation(Flat, OnNav, FVector(500.f, 500.f, 1500.f))
			|| FMath::Abs(OnNav.Location.Z - P.Z) > 1500.f || FVector::Dist2D(OnNav.Location, P) < 4000.f)
		{
			continue;
		}
		if (bPlayerOnNav)
		{
			FPathFindingQuery Query(this, *NavData, OnNav.Location, PlayerOnNav.Location);
			Query.SetAllowPartialPaths(false);
			if (!Nav->TestPathSync(Query))
			{
				continue;
			}
		}
		OutLocation = OnNav.Location + FVector(0.f, 0.f, 95.f);
		OutRotation = FRotator(0.f, (P - OutLocation).Rotation().Yaw, 0.f);
		return true;
	}
	return false;
}

void UZSRoundManagerComponent::TickHorde(float DeltaTime)
{
	AZSGameState_Survival* GS = GetState();
	const APawn* Player = GetPlayerPawn();
	if (!GS || !Player)
	{
		return;
	}
	HordeMembers.RemoveAll([](const TWeakObjectPtr<AZSZombieBase>& W) { return !W.IsValid() || W->IsDead(); });
	AZSGameMode_Survival* GM = Cast<AZSGameMode_Survival>(GetOwner());
	const bool bBlackout = GS->BlackoutState == 1 || GS->BlackoutState == 2;
	switch (GS->HordeState)
	{
	case 0:
		// The clock stops while the exfil is held (the siege is its own fight) and through the blackout.
		if (!bSiege && !bBlackout)
		{
			HordeClock += DeltaTime;
		}
		GS->NextHordeIn = FMath::Max(0.f, HordeInterval - HordeClock);
		if (HordeClock >= HordeInterval && !bSiege && !bBlackout)
		{
			// From a side with an open approach (a street that leads to the player), else anywhere.
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			float Yaw = FMath::FRandRange(0.f, 360.f);
			for (int32 Try = 0; Nav && Try < 8; ++Try)
			{
				const float TryYaw = FMath::FRandRange(0.f, 360.f);
				FNavLocation OnNav;
				if (Nav->ProjectPointToNavigation(Player->GetActorLocation() + FRotator(0.f, TryYaw, 0.f).Vector() * 6000.f, OnNav, FVector(500.f, 500.f, 1500.f)))
				{
					Yaw = TryYaw;
					break;
				}
			}
			++HordeNum;
			HordeToSpawn = FMath::Min(200, 110 + 30 * (HordeNum - 1) + 4 * (GS->Round - 1));
			HordeWarnLeft = HordeWarning;
			bHordeFallback = false;
			bHordeSwung = false;
			HordeFailTime = 0.f;
			HordeTime = 0.f;
			GS->HordeState = 1;
			GS->HordeYaw = Yaw;
			GS->HordeSize = HordeToSpawn;
			GS->HordeLeft = HordeToSpawn;
			GS->HordeEta = HordeWarnLeft;
			if (GM)
			{
				GM->Announce(TEXT("Horde"), NSLOCTEXT("ZS", "HordeInbound", "HORDE INBOUND"), 4,
					FText::Format(NSLOCTEXT("ZS", "HordeInboundSub", "{0} INFECTED FROM THE {1}  -  FIND COVER"), FText::AsNumber(HordeToSpawn), CompassWord(Yaw)));
			}
			if (USoundBase* Horn = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Large_3-1_Cue.Explosion_Large_3-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				UGameplayStatics::PlaySound2D(this, Horn, 0.45f, 0.55f);
			}
			UE_LOG(LogZS, Log, TEXT("Horde %d inbound: %d from yaw %.0f"), HordeNum, HordeToSpawn, Yaw);
		}
		break;
	case 1:
		HordeWarnLeft -= DeltaTime;
		GS->HordeEta = FMath::Max(0.f, HordeWarnLeft);
		if (HordeWarnLeft <= 0.f)
		{
			GS->HordeState = 2;
			GS->HordeMarks.Add(GS->RunTime);
			HordeSpawnTimer = 0.f;
			// A surge cut off by the horde doesn't resume afterwards in what should be the breather.
			SurgeLeft = 0;
			bAlphaPending = false;
			GS->DirectorPhase = 0;
			if (GM)
			{
				GM->Announce(TEXT("HereTheyCome"), NSLOCTEXT("ZS", "HordeHere", "HERE THEY COME"), 4,
					FText::Format(NSLOCTEXT("ZS", "HordeHereSub", "FROM THE {0}"), CompassWord(GS->HordeYaw)));
			}
			UE_LOG(LogZS, Log, TEXT("Horde %d on the player"), HordeNum);
		}
		break;
	default:
	{
		HordeTime += DeltaTime;
		// Its side has gone dead for 3 s: the horde swings round to an open side from where the player is now.
		if (HordeFailTime >= 3.f && !bHordeSwung)
		{
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			for (int32 Try = 0; Nav && Try < 8; ++Try)
			{
				const float TryYaw = FMath::FRandRange(0.f, 360.f);
				FNavLocation OnNav;
				if (Nav->ProjectPointToNavigation(Player->GetActorLocation() + FRotator(0.f, TryYaw, 0.f).Vector() * 6000.f, OnNav, FVector(500.f, 500.f, 1500.f)))
				{
					GS->HordeYaw = TryYaw;
					bHordeSwung = true;
					UE_LOG(LogZS, Log, TEXT("Horde %d swings round to yaw %.0f"), HordeNum, TryYaw);
					break;
				}
			}
		}
		GS->HordeLeft = HordeToSpawn + HordeMembers.Num();
		// Over when it's all spawned and the last handful are down (the stragglers just join the crowd), or after
		// 4 minutes whatever happens.
		const bool bTimedOut = HordeTime >= FMath::Max(240.f, 60.f + 1.5f * GS->HordeSize);   // big hordes at high threat feed in slower
		if ((HordeToSpawn <= 0 && HordeMembers.Num() <= 5) || bTimedOut)
		{
			HordeMembers.Reset();
			HordeToSpawn = 0;
			HordeTime = 0.f;
			HordeFailTime = 0.f;
		}
		if (HordeToSpawn <= 0 && HordeMembers.Num() == 0 && bTimedOut)
		{
			GS->HordeState = 0;
			HordeClock = 0.f;
			LastHordeEnd = GS->RunTime;
			UE_LOG(LogZS, Log, TEXT("Horde %d timed out"), HordeNum);
		}
		else if (HordeToSpawn <= 0 && HordeMembers.Num() == 0)
		{
			GS->HordeState = 0;
			HordeClock = 0.f;
			LastHordeEnd = GS->RunTime;
			const int32 Cash = 250 + 100 * HordeNum;
			const int32 XP = 400 + 150 * HordeNum;
			if (GM)
			{
				GM->Announce(TEXT("RoundSurvived"), NSLOCTEXT("ZS", "HordeRepelled", "HORDE REPELLED"), 4,
					FText::Format(NSLOCTEXT("ZS", "HordeRepelledSub", "+${0}  +{1} XP"), FText::AsNumber(Cash), FText::AsNumber(XP)));
				GM->AddReward(XP, Cash, NSLOCTEXT("ZS", "HordeBonus", "HORDE REPELLED"), true);
			}
			UE_LOG(LogZS, Log, TEXT("Horde %d repelled"), HordeNum);
		}
		break;
	}
	}
}

void UZSRoundManagerComponent::TickZombieLOD()
{
	// A crowd of a hundred: the near ones get everything, the far ones move at a lower rate and cast no shadow.
	const APawn* Player = GetPlayerPawn();
	if (!Player)
	{
		return;
	}
	const FVector P = Player->GetActorLocation();
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		AZSZombieBase* Z = *It;
		if (Z->IsDead())
		{
			continue;
		}
		const float D = FVector::Dist(Z->GetActorLocation(), P);
		if (Z->bField)
		{
			// Asleep far off (lurking only), awake inside a margin (no flapping at the line).
			if (!Z->IsDormant() && Z->IsLurking() && !Z->IsInvestigating() && D > FieldSleepDistance)
			{
				Z->SetDormant(true);
			}
			else if (Z->IsDormant() && D < FieldSleepDistance - 1000.f)
			{
				Z->SetDormant(false);
			}
			if (Z->IsDormant())
			{
				if (USkeletalMeshComponent* Mesh = Z->GetMesh(); Mesh && Mesh->CastShadow) { Mesh->SetCastShadow(false); }
				continue;
			}
		}
		const float Interval = D < 2500.f ? 0.f : (D < 4500.f ? 1.f / 30.f : 1.f / 15.f);
		if (UCharacterMovementComponent* Move = Z->GetCharacterMovement(); Move && !FMath::IsNearlyEqual(Move->PrimaryComponentTick.TickInterval, Interval))
		{
			Move->SetComponentTickInterval(Interval);
		}
		if (USkeletalMeshComponent* Mesh = Z->GetMesh())
		{
			// Off beyond 48 m, back on inside 42 m (no flapping at the line).
			if (Mesh->CastShadow && D > 4800.f)
			{
				Mesh->SetCastShadow(false);
			}
			else if (!Mesh->CastShadow && D < 4200.f)
			{
				Mesh->SetCastShadow(true);
			}
		}
	}
}

// ---- The field: the city's standing population ----

static TAutoConsoleVariable<int32> CVarFieldCount(TEXT("zs.Field.Count"), -1, TEXT("Dev: zombies scattered over the open world at the start (-1: the map's own number)."));

void UZSRoundManagerComponent::TickField()
{
	// The NavMesh only exists round the player (it's built at runtime near them), so the field is placed by the same
	// street-spot search as the valuables: flat ground at street level, in the streets, yards and lots.
	const APawn* Player = GetPlayerPawn();
	if (!Player || !Cast<AZSGameMode_Expedition>(GetOwner()))
	{
		return;
	}
	if (FieldWanted < 0)
	{
		FieldWanted = CVarFieldCount.GetValueOnGameThread() >= 0 ? CVarFieldCount.GetValueOnGameThread() : FieldCount;
		FieldStartTime = FPlatformTime::Seconds();
		FieldRand.Initialize(FMath::Rand());
	}
	if (FieldPlaced >= FieldWanted)
	{
		return;
	}
	// A few a frame, within a time budget: the city fills during the insertion without a hitch.
	const double Start = FPlatformTime::Seconds();
	const int32 MaxAttempts = FieldWanted * 60;
	while (FieldPlaced < FieldWanted && FieldAttempts < MaxAttempts && FPlatformTime::Seconds() - Start < 0.004)
	{
		++FieldAttempts;
		PlaceFieldPack();
	}
	if (FieldPlaced >= FieldWanted || FieldAttempts >= MaxAttempts)
	{
		UE_LOG(LogZS, Log, TEXT("Field: %d zombies placed over the city in %.1f s (%d tries)"), FieldPlaced, FPlatformTime::Seconds() - FieldStartTime, FieldAttempts);
		FieldWanted = FieldPlaced;   // done (short if the map had no room)
	}
}

bool UZSRoundManagerComponent::PlaceFieldPack()
{
	const APawn* Player = GetPlayerPawn();
	const AZSGameMode_Expedition* GM = Cast<AZSGameMode_Expedition>(GetOwner());
	if (!Player || !GM)
	{
		return false;
	}
	FVector L, WallDir;
	// Now and then a pack by the abandoned traffic (lurking among the cars), the rest anywhere in the streets.
	const TArray<FVector>& Ambush = GM->GetAmbushSpots();
	if (FieldAmbush < Ambush.Num() && FieldRand.FRand() < 0.2f)
	{
		L = Ambush[FieldAmbush++];
		WallDir = FVector::ZeroVector;
	}
	else if (!GM->FindStreetSpot(FieldRand, 0.6f, L, WallDir))
	{
		return false;
	}
	const FVector P = Player->GetActorLocation();
	const AZSGameState_Survival* GS = GetState();
	const FVector LZ = GS ? GS->LZ : P;
	// Not at the LZ or on top of the player, and not popping into view nearby (far off in the haze is fine).
	const float DP = FVector::Dist2D(L, P);
	if (FVector::Dist2D(L, LZ) < 4500.f || DP < 3500.f)
	{
		return false;
	}
	if (DP < 9000.f && IsVisibleToPlayer(L + FVector(0.f, 0.f, 95.f)))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSFieldSpot), false);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(34.f, 86.f);
	if (!WallDir.IsZero())
	{
		L -= WallDir * 45.f;   // a step out from the wall (the spot hugs it; a body is wider than a can)
	}
	auto Fits = [&](const FVector& Foot) { return !GetWorld()->OverlapAnyTestByChannel(Foot + FVector(0.f, 0.f, 96.f), FQuat::Identity, ECC_Pawn, Body, Params); };
	if (!Fits(L))
	{
		return false;
	}
	// Packs: alone, in twos and threes, the odd group of four or five.
	const float Roll = FieldRand.FRand();
	const int32 Pack = FMath::Min(FieldWanted - FieldPlaced, Roll < 0.3f ? 1 : (Roll < 0.6f ? 2 : (Roll < 0.85f ? 3 : FieldRand.RandRange(4, 5))));
	const FZSRoundTuning FT = GetOpenTuning(GS ? FMath::Max(1, GS->StartThreat) : 1);
	for (int32 i = 0; i < Pack; ++i)
	{
		FVector At = L;
		if (i > 0)
		{
			// Round the first, on the same ground (not up on a wreck or down a step).
			const FVector Try = L + FRotator(0.f, FieldRand.FRandRange(0.f, 360.f), 0.f).Vector() * FieldRand.FRandRange(110.f, 380.f);
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Try + FVector(0.f, 0.f, 150.f), Try - FVector(0.f, 0.f, 250.f), ECC_Visibility, Params)
				|| FMath::Abs(Hit.ImpactPoint.Z - L.Z) > 50.f || Hit.ImpactNormal.Z < 0.85f || !Fits(Hit.ImpactPoint)
				|| (DP < 9000.f && IsVisibleToPlayer(Hit.ImpactPoint + FVector(0.f, 0.f, 95.f))))
			{
				continue;
			}
			At = Hit.ImpactPoint;
		}
		if (SpawnFieldZombie(At, FieldRand.FRandRange(0.f, 360.f), FT))
		{
			++FieldPlaced;
		}
	}
	return true;
}

AZSZombieBase* UZSRoundManagerComponent::SpawnFieldZombie(const FVector& Location, float Yaw, const FZSRoundTuning& FieldTuning)
{
	// Feet on the ground (capsule half-height 90): it may sleep before its movement ever ticks.
	const FTransform T(FRotator(0.f, Yaw, 0.f), Location + FVector(0.f, 0.f, 91.f));
	AZSZombieBase* Z = GetWorld()->SpawnActorDeferred<AZSZombieBase>(AZSZombieBase::StaticClass(), T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Z)
	{
		return nullptr;
	}
	// Mostly shamblers standing about; a few joggers, the odd sprinter, some plated.
	Z->ZombieType = FMath::FRand() < FieldTuning.RunnerChance ? EZSZombieType::Runner : EZSZombieType::Walker;
	Z->bJogger = Z->ZombieType == EZSZombieType::Walker && FMath::FRand() < 0.2f;
	Z->bArmored = Z->ZombieType == EZSZombieType::Walker && FMath::FRand() < 0.1f;
	Z->bLurker = true;
	Z->bField = true;
	Z->HealthMultiplier = FieldTuning.HealthMultiplier;
	Z->SpeedMultiplier = FieldTuning.SpeedMultiplier;
	Z->FinishSpawning(T);
	if (!IsValid(Z))
	{
		return nullptr;
	}
	if (USkeletalMeshComponent* Mesh = Z->GetMesh())
	{
		Mesh->SetCachedMaxDrawDistance(14000.f);   // past 140 m the haze has them anyway
		Mesh->SetCastShadow(false);                // the LOD pass gives it back up close
	}
	Z->OnKilled.AddUObject(this, &ThisClass::HandleZombieKilled);
	FieldZombies.Add(Z);
	// Far off: asleep from the start (the crowd LOD pass wakes it as the player comes near).
	if (const APawn* Player = GetPlayerPawn(); Player && FVector::Dist2D(Player->GetActorLocation(), Location) > FieldSleepDistance)
	{
		Z->SetDormant(true);
	}
	return Z;
}
