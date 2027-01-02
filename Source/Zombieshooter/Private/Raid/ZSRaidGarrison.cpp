// The Sarab Network's garrison: thirty-five men at posts, on patrols, in the towers and round the Broker, and what
// they do as the alarm goes up in stages. (Part of AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Core/ZSCost.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCompound.h"
#include "Player/ZSPlayerCharacter.h"
#include "Combat/ZSHealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSRaid"

static TAutoConsoleVariable<float> CVarRaidBodyguardToughness(TEXT("zs.Raid.BodyguardToughness"), 1.25f,
	TEXT("Raid: how much more it takes to put down one of the Broker's own ten than an ordinary guard (1 = the same)."));
static TAutoConsoleVariable<int32> CVarRaidFlanking(TEXT("zs.Raid.Flanking"), 1,
	TEXT("Raid: 1 = once you have stayed put a while, a guard goes round to take you from the side (one at a time; the team warns you which side). 0 = they hold their own cover."));
static TAutoConsoleVariable<float> CVarRaidFlankAfter(TEXT("zs.Raid.FlankAfter"), 6.f,
	TEXT("Raid: seconds you stay within a few metres of one place before a guard goes round your side."));
static TAutoConsoleVariable<float> CVarRaidFlankGap(TEXT("zs.Raid.FlankGap"), 18.f,
	TEXT("Raid: least seconds between one guard going round your side and the next."));
static TAutoConsoleVariable<int32> CVarRaidPatrols(TEXT("zs.Raid.Patrols"), 1,
	TEXT("Raid: 1 = six of the garrison walk patrol routes (two pairs in the yards, two men outside the wall); 0 = they stand at posts."));

void AZSGameMode_Raid::SpawnGarrison()
{
	if (bGarrisonSpawned)
	{
		return;
	}
	bGarrisonSpawned = true;
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const TArray<FZSRaidPost>& Posts = AZSRaidCompound::GuardPosts();
	const TArray<TArray<FVector>>& Routes = AZSRaidCompound::PatrolRoutes();
	// (Mostly the bundle's AKS-74s; a drum here and there; a few older rifles.)
	const FName Rifles[] = { TEXT("AR_AKS74"), TEXT("AR_AKS74"), TEXT("AR_AKS74T"), TEXT("AR_AKS74"), TEXT("AR_RD704"), TEXT("AR_MK47") };
	const bool bPatrols = CVarRaidPatrols.GetValueOnGameThread() != 0;
	const float Tough = FMath::Clamp(CVarRaidBodyguardToughness.GetValueOnGameThread(), 0.5f, 4.f);
	int32 Walkers = 0, Lookouts = 0, Inner = 0;
	for (int32 i = 0; i < Posts.Num(); ++i)
	{
		const FZSRaidPost& P = Posts[i];
		const bool bWalks = bPatrols && Routes.IsValidIndex(P.Route) && Routes[P.Route].Num() >= 2;
		// (A man who walks a route starts somewhere along it.)
		const FVector Where = bWalks ? Routes[P.Route][P.RouteStart % Routes[P.Route].Num()] : P.Where;
		AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Hostile, Where, P.Yaw, 1 + (i % 3), Rifles[i % UE_ARRAY_COUNT(Rifles)],
			P.bInner ? LOCTEXT("Bodyguard", "Bodyguard") : (P.bTower ? LOCTEXT("Sentry", "Sentry") : LOCTEXT("Guard", "Guard")), false, P.bInner ? Tough : 1.f);
		if (!S)
		{
			continue;
		}
		S->SetGuardPost(S->GetFeetLocation(), P.Yaw);
		Garrison.Add(S);
		// The towers, the roofs and the Broker's own men stay where they are, whatever they hear.
		S->bHoldsPost = P.bHigh || P.bInner;
		if (bWalks)
		{
			TArray<FVector> Route;
			for (int32 k = 0; k < Routes[P.Route].Num(); ++k)
			{
				Route.Add(Routes[P.Route][(P.RouteStart + k) % Routes[P.Route].Num()]);
			}
			S->SetPatrol(Route);
			++Walkers;
		}
		if (P.bTower)
		{
			// A lookout: he sees further and wider than a man at a door, and when it is he who sees you the whole
			// compound knows at once.
			S->SightRange = 8000.f;
			S->SightHalfAngle = 85.f;
			S->bLookout = true;
			++Lookouts;
		}
		else if (P.bHigh)
		{
			S->SightRange = 6800.f;
		}
		if (P.bInner)
		{
			// The Broker's own: better shots, and they do not panic.
			S->BaseHitChance = 0.42f;
			++Inner;
		}
		if (P.bReserve)
		{
			Reserve.Add(S);
		}
		if (P.bGate)
		{
			GateGuards.Add(S);
		}
	}
	const FVector BrokerAt = AZSRaidCompound::BrokerSpot();
	Broker = SpawnSoldier(EZSRaidTeam::Hostile, BrokerAt, 180.f, 2, TEXT("PST_P9"), LOCTEXT("Broker", "The Broker"), true);
	if (Broker)
	{
		Broker->SetGuardPost(Broker->GetFeetLocation(), 180.f);
		Broker->bHoldsPost = true;   // he stays in his room behind his men
	}
	else
	{
		UE_LOG(LogZS, Error, TEXT("Raid: the Broker could not be placed in his room."));
	}
	BrokerLastSpot = BrokerAt;
	if (GS)
	{
		GS->GuardsTotal = Garrison.Num();
	}
	UE_LOG(LogZS, Log, TEXT("Raid garrison: %d men: %d on patrol, %d tower lookouts, %d of the Broker's own (x%.2f), %d in reserve at the barracks, %d at the gate."),
		Garrison.Num(), Walkers, Lookouts, Inner, Tough, Reserve.Num(), GateGuards.Num());
}

void AZSGameMode_Raid::TickGarrison(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("garrison"));
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me || !bMissionStarted || bMissionOff || IsMissionOver())
	{
		return;
	}
	if (GS->Phase >= EZSRaidPhase::Confirm)
	{
		if (GS->AlarmStage == 1)
		{
			GS->AlarmStage = 0;   // (nobody is left looking: not SUSPICIOUS for the rest of the night)
		}
		return;   // (the Broker is down: what the garrison does now is the fight out, not the alarm going up)
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation();

	// ---- Stage 1: somebody has heard or half-seen something and gone to look ----
	if (!bAlarm)
	{
		int32 Looking = 0;
		for (const AZSRaidSoldier* S : Garrison)
		{
			Looking += S && S->IsFit() && (S->GetState() == EZSRaidState::Investigate || S->IsChasing()) ? 1 : 0;
		}
		if (Looking > 0)
		{
			LastSuspicion = Now;
			if (GS->AlarmStage == 0 && Now - LastSuspicionCall > 25.0
				&& Callout(NearestOfSquad(P), FMath::RandBool() ? TEXT("They heard something. Hold up.") : TEXT("One of them is coming to look. Stay low."), 2))
			{
				LastSuspicionCall = Now;
			}
		}
		const int32 Stage = Now - LastSuspicion < 6.0 ? 1 : 0;
		if (Stage != GS->AlarmStage)
		{
			GS->AlarmStage = Stage;
			UE_LOG(LogZS, Log, TEXT("Raid alarm stage: %s"), Stage ? TEXT("suspicious") : TEXT("quiet"));
		}
		return;
	}
	// ---- Stage 2: seen. Stage 3: the alarm has gone round (TickMission stands everyone to). ----
	const int32 Was = GS->AlarmStage;
	if (GS->AlarmStage < 2)
	{
		GS->AlarmStage = 2;
	}
	if (bAlarmPassed && GS->AlarmStage < 3)
	{
		GS->AlarmStage = 3;
	}
	// The reserve: the men resting at the barracks are sent to where the trouble is, a few seconds after the alarm.
	if (bAlarmPassed && !bReserveSent && Now - AlarmTime > AlarmDelay + 5.5)
	{
		bReserveSent = true;
		// (No further than just outside the wall: they defend the compound, they do not march out into the desert.)
		FVector To = AlarmWhere;
		To.X = FMath::Clamp(To.X, -ZSRaidLayout::CompoundHalfX - 500.f, ZSRaidLayout::CompoundHalfX + 500.f);
		To.Y = FMath::Clamp(To.Y, -ZSRaidLayout::CompoundHalfY - 500.f, ZSRaidLayout::CompoundHalfY + 500.f);
		if (To != AlarmWhere)
		{
			To.Z = AZSRaidTerrain::HeightAt(To.X, To.Y);
		}
		FNavLocation OnNav;
		if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()); Nav && Nav->ProjectPointToNavigation(To, OnNav, FVector(400.f, 400.f, 300.f)))
		{
			To = OnNav.Location;
		}
		int32 Sent = 0;
		for (AZSRaidSoldier* S : Reserve)
		{
			if (S && S->IsFit() && S->GetState() != EZSRaidState::Combat)
			{
				// (His post is there now: he does not walk back to bed when he has had his look.)
				S->SetGuardPost(To + FVector((Sent % 2 ? 1.f : -1.f) * 160.f, (Sent / 2 ? 1.f : -1.f) * 160.f, 0.f), (AlarmWhere - To).Rotation().Yaw);
				S->bSentOut = true;
				S->HearNoise(To, true);
				++Sent;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Raid garrison: %d of the reserve sent from the barracks to %s."), Sent, *To.ToCompactString());
		if (Sent > 0)
		{
			Callout(NearestOfSquad(P), TEXT("They're sending men out from the barracks."), 2);
		}
	}
	// ---- Stage 4: lockdown. The team is inside the wall (or the alarm is old): the gate guards fall back behind the
	// yard wall, the men outside come in, and the Broker goes to ground in the corner of his room. ----
	const bool bInside = FMath::Abs(P.X) < ZSRaidLayout::CompoundHalfX && FMath::Abs(P.Y) < ZSRaidLayout::CompoundHalfY;
	if (GS->AlarmStage == 3 && Now - AlarmTime > AlarmDelay + (bInside ? 11.0 : 25.0))
	{
		GS->AlarmStage = 4;
		static const FVector2D Behind[] = { FVector2D(-1810.f, 380.f), FVector2D(-1810.f, 760.f) };
		int32 Fell = 0;
		for (int32 i = 0; i < GateGuards.Num(); ++i)
		{
			if (AZSRaidSoldier* S = GateGuards[i]; S && S->IsFit())
			{
				const FVector2D B = Behind[i % UE_ARRAY_COUNT(Behind)];
				S->SetGuardPost(FVector(B.X, B.Y, 0.f), 180.f);
				++Fell;
			}
		}
		const TArray<TArray<FVector>>& Routes = AZSRaidCompound::PatrolRoutes();
		int32 CameIn = 0;
		for (AZSRaidSoldier* S : Garrison)
		{
			// (The walkers outside the wall: on to the south yard's round.)
			if (S && S->IsFit() && S->IsOnPatrolOutside() && Routes.Num() > 0)
			{
				TArray<FVector> Round;
				for (int32 k = 0; k < Routes[0].Num(); ++k)
				{
					Round.Add(Routes[0][(k + 1 + CameIn * 2) % Routes[0].Num()]);   // (the second man half a lap from the first)
				}
				S->SetGuardPost(Round[0], 180.f);
				S->SetPatrol(Round);
				++CameIn;
			}
		}
		bool bMoved = false;
		if (Broker && Broker->IsFit())
		{
			// (The corner furthest from the door, if a man can stand there.)
			UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
			const FVector Spot = AZSRaidCompound::BrokerSpot();
			FNavLocation On;
			if (Nav && Nav->ProjectPointToNavigation(FVector(2610.f, 10.f, Spot.Z), On, FVector(120.f, 120.f, 80.f)))
			{
				Broker->SetGuardPost(On.Location, 150.f);
				bMoved = true;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Raid alarm stage: lockdown (%d gate guards fall back, %d walkers come in, the Broker %s)."), Fell, CameIn, bMoved ? TEXT("goes to his corner") : TEXT("stays put"));
		Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. They're locking down. The Broker will go to ground in the house."));
	}
	if (GS->AlarmStage != Was && GS->AlarmStage < 4)
	{
		UE_LOG(LogZS, Log, TEXT("Raid alarm stage: %s"), GS->AlarmStage == 2 ? TEXT("spotted") : TEXT("alerted"));
	}
}

float AZSGameMode_Raid::PlayerStillFor() const
{
	return float(GetWorld()->GetTimeSeconds() - CampSince);
}

bool AZSGameMode_Raid::MayFlank(const AZSRaidSoldier* Who, const AActor* Target) const
{
	if (IsInsertion()) { return false; }   // (nobody goes round the side of a helicopter: the team called it out from their seats)
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	// (In the valley a man will go round one of the leader's team as well: they fight as four, and are fought as four.)
	const bool bMate = Target != Me && AZSRaidTerrain::IsSealTheatre() && Cast<AZSRaidSoldier>(Target) != nullptr;
	if (CVarRaidFlanking.GetValueOnGameThread() == 0 || !Who || !Me || (Target != Me && !bMate) || IsMissionOver())
	{
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bMate)
	{
		if (CastChecked<AZSRaidSoldier>(Target)->IsRiding()) { return false; }   // (nobody goes round the side of a helicopter)
		const float D = FVector::Dist2D(Who->GetActorLocation(), Target->GetActorLocation());
		return Now - LastFlankTime >= FMath::Max(FlankGapHere, 3.f) && D > 1200.f && D < FlankFarHere;
	}
	if (Now - LastFlankTime < FMath::Max(FlankGapHere >= 0.f ? FlankGapHere : CVarRaidFlankGap.GetValueOnGameThread(), 3.f)
		|| PlayerStillFor() < (FlankAfterHere >= 0.f ? FlankAfterHere : CVarRaidFlankAfter.GetValueOnGameThread()))
	{
		return false;
	}
	const float D = FVector::Dist2D(Who->GetActorLocation(), Me->GetActorLocation());
	// (Past about 27 m no spot round the side passes the cover search's "not a run toward him" test: not worth asking.)
	return D > 700.f && D < FlankFarHere;
}

static TAutoConsoleVariable<int32> CVarSealFallBack(TEXT("zs.Seal.FallBack"), 1,
	TEXT("SEAL raid: 1 = a man whose group is dead runs back to the next one; 0 = he fights where he stands, as before round 5."));

bool AZSGameMode_Raid::WhereToFallBack(const AZSRaidSoldier* Who, const AActor* Enemy, FVector& Out) const
{
	if (CVarSealFallBack.GetValueOnGameThread() == 0 || !Who || !Enemy || IsMissionOver() || GetWorld()->GetTimeSeconds() - LastFallBackTime < 5.0)
	{
		return false;
	}
	const FVector Me = Who->GetActorLocation(), Foe = Enemy->GetActorLocation();
	const float FoeOff = FVector::Dist2D(Me, Foe);
	if (FoeOff < 1200.f) { return false; }   // (too close to turn his back)
	int32 Dead = 0, Near = 0;
	float Best = 9000.f;
	bool bFound = false;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (!IsValid(S) || S == Who || S->Team != Who->Team) { continue; }
		const FVector At = S->GetActorLocation();
		const float D = FVector::Dist2D(At, Me);
		if (!S->IsFit()) { Dead += D < 2200.f ? 1 : 0; continue; }
		if (D < 2200.f) { ++Near; continue; }
		if (D < Best && FVector::Dist2D(At, Foe) > FoeOff + 800.f) { Best = D; Out = At; bFound = true; }
	}
	return bFound && Dead >= 2 && Near <= 1;
}

void AZSGameMode_Raid::NoteFallBack(const AZSRaidSoldier* Who, const FVector& Spot)
{
	LastFallBackTime = GetWorld()->GetTimeSeconds();
	++FellBack;
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Me && FVector::Dist2D(Me->GetActorLocation(), Who->GetActorLocation()) < 7000.f)
	{
		static const TCHAR* const Lines[] = { TEXT("They're falling back!"), TEXT("He's running for his friends. Stay on them."), TEXT("They're pulling back. Keep the pressure on.") };
		Callout(NearestOfSquad(Me->GetActorLocation()), Lines[FellBack % 3], 2);
	}
	UE_LOG(LogZS, Log, TEXT("Raid: %s falls back %.0f m to the next of his own."), *Who->GetName(), FVector::Dist2D(Spot, Who->GetActorLocation()) / 100.f);
}

void AZSGameMode_Raid::NoteFlank(const AZSRaidSoldier* Who, const FVector& Spot)
{
	LastFlankTime = GetWorld()->GetTimeSeconds();
	++FlanksRun;
	EnemyShout(Who, EShout::Flank);
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Me)
	{
		return;
	}
	// Which side of the way he is looking: what the team calls.
	const FVector Look = PC->GetControlRotation().Vector().GetSafeNormal2D();
	const FVector To = (Spot - Me->GetActorLocation()).GetSafeNormal2D();
	const float Side = FVector::CrossProduct(Look, To).Z;
	const bool bBehind = FVector::DotProduct(Look, To) < -0.3f;
	const FString Line = bBehind ? TEXT("Flanker! He's working round behind us!")
		: (Side > 0.f ? TEXT("Flanker, right side! He's going round on your right!") : TEXT("Flanker, left side! Watch your left!"));
	Callout(NearestOfSquad(Me->GetActorLocation()), Line, 4);   // (said at once: it is a warning, not chatter)
	UE_LOG(LogZS, Log, TEXT("Raid: %s goes round the side, to %s (%.0f m from you)."), *Who->GetName(), *Spot.ToCompactString(), FVector::Dist2D(Spot, Me->GetActorLocation()) / 100.f);
}

#undef LOCTEXT_NAMESPACE
