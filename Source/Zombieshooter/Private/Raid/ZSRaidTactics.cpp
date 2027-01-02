// How the other side fights (round 11). The owner, 2 January 2027: "the enemy logic is terrible ... how they operate, how they fight".
//
// What was wrong: every man decided alone. He knew only low cover (kneel behind it, stand to shoot), so at a wall, a corner or a doorway
// he stood in the open; he rose from the same spot until he died there; from far off he ran straight at you; and when they lost you they
// filed one after the other to the same place.
//
// Now they fight in teams of up to four:
//  - a man in the open looks for cover at once, low cover or a corner he can lean out of, and sprints there by the way that shows him least;
//  - from cover he comes out to shoot, goes back in, and after a few times changes his place, because you know it;
//  - a team closes in by bounds: some move while the others shoot, never more than half of them on their feet;
//  - two go round the side together when you have sat still, one team at a time;
//  - what one sees, his team knows; when they have lost you they search different places, in pairs, the rest watching;
//  - how near they want to be goes by the gun in their hands.
//
// zs.Soldier.Tactics 0 is the old way, for a comparison (ZSRaid tac prints what they did).

#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Core/ZSCost.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombieshooter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarSoldierTactics(TEXT("zs.Soldier.Tactics"), 1,
	TEXT("SEAL raids: 1 = the other side fights in teams, from corners and walls, by bounds (round 11). 0 = every man for himself, as before."));
static TAutoConsoleVariable<int32> CVarSoldierTacTrack(TEXT("zs.Soldier.TacTrack"), 0,
	TEXT("Tests: 1 = twice a second, where every man on the other side is and what he is at, in the log (for a plan of the fight)."));

namespace
{
	/** What they did, a fifth of a second at a time, while they had somebody to fight (ZSRaid tac). */
	struct FTacCount
	{
		int32 All = 0, Still = 0, AtHim = 0, Going = 0, Cover = 0, Shots = 0, Corner = 0, Low = 0, Changed = 0, Bounds = 0, Flanks = 0, Searches = 0;
	};
	FTacCount GTac;
	int32 GTacFrame = -1, GTacLooks = 0;

	FName GunOf(const AZSWeaponBase* Gun, FName Id) { return Gun && !Gun->ItemId.IsNone() ? Gun->ItemId : Id; }
}

bool AZSRaidSoldier::UsesTactics() const
{
	return Team == EZSRaidTeam::Hostile && CVarSoldierTactics.GetValueOnGameThread() != 0 && AZSRaidTerrain::IsSealTheatre() && Raid.IsValid() && !Mount.IsValid() && !IsRocketMan();
}

void AZSRaidSoldier::PrintTactics(bool bReset)
{
	const double N = FMath::Max(1, GTac.All) / 100.0;
	UE_LOG(LogZS, Log, TEXT("TACTICS %d: in a fight %.0f s (all men together): in plain sight of whom they fight %.0f%% standing still, %.0f%% going straight at him; %.0f%% on the way to cover, %.0f%% in cover. %d corners, %d low walls, %d changed places, %d bounds, %d flanks, %d searches."),
		CVarSoldierTactics.GetValueOnGameThread(), GTac.All * 0.2, GTac.Still / N, GTac.AtHim / N, GTac.Going / N, GTac.Cover / N, GTac.Corner, GTac.Low, GTac.Changed, GTac.Bounds, GTac.Flanks, GTac.Searches);
	if (bReset) { GTac = FTacCount(); }
}

void AZSRaidSoldier::CountTactics()
{
	if (Team != EZSRaidTeam::Hostile || State != EZSRaidState::Combat || !Target.IsValid()) { return; }
	++GTac.All;
	const FVector V = GetVelocity();
	const float Speed = V.Size2D();
	if (bInCover) { ++GTac.Cover; }
	else if (bGoingToCover) { ++GTac.Going; }
	else if (bTargetVisible && Speed < 40.f) { ++GTac.Still; }
	else if (bTargetVisible && ((LastKnown - GetActorLocation()).GetSafeNormal2D() | V.GetSafeNormal2D()) > 0.8) { ++GTac.AtHim; }
	if (CVarSoldierTacTrack.GetValueOnGameThread() != 0 && GetWorld()->GetTimeSeconds() >= TacTrackNext)
	{
		TacTrackNext = GetWorld()->GetTimeSeconds() + 0.5;
		const APawn* Him = UGameplayStatics::GetPlayerPawn(this, 0);
		const FVector P = GetActorLocation(), H = Him ? Him->GetActorLocation() : FVector::ZeroVector;
		UE_LOG(LogZS, Log, TEXT("TACPOS %.1f %u %.0f %.0f %d %d %.0f %.0f"), GetWorld()->GetTimeSeconds(), GetUniqueID(), P.X, P.Y, bInCover ? 2 : bGoingToCover ? 1 : 0, bTargetVisible ? 1 : 0, H.X, H.Y);
	}
}

// ---- Who is with whom ------------------------------------------------------------------------------------------------

void AZSRaidSoldier::TeamUp()
{
	// (With whoever is near by, four at the most; he stays with them while he is within reach of any.)
	TacTeamCheck = GetWorld()->GetTimeSeconds() + FMath::FRandRange(1.5, 2.5);
	TMap<int32, int32> Size;
	int32 Best = -1;
	double BestD = FMath::Square(2600.0);
	bool bStill = false;
	for (const AZSRaidSoldier* S : Raid->GetSoldiers()) { if (S && S != this && S->Team == Team && S->IsFit() && S->TacTeam >= 0) { ++Size.FindOrAdd(S->TacTeam); } }
	for (const AZSRaidSoldier* S : Raid->GetSoldiers())
	{
		if (!S || S == this || S->Team != Team || !S->IsFit() || S->TacTeam < 0 || S->State != EZSRaidState::Combat) { continue; }
		const double D = FVector::DistSquared(S->GetActorLocation(), GetActorLocation());
		if (S->TacTeam == TacTeam) { bStill |= D < FMath::Square(4500.0); continue; }
		if (D < BestD && Size.FindRef(S->TacTeam) < 4) { BestD = D; Best = S->TacTeam; }
	}
	if (TacTeam >= 0 && bStill) { return; }
	static int32 Next = 0;
	if (Best >= 0) { TacTeam = Best; }
	else if (TacTeam < 0) { TacTeam = Next++; }
}

void AZSRaidSoldier::ForTeam(TFunctionRef<void(AZSRaidSoldier&)> Do) const
{
	for (AZSRaidSoldier* S : Raid->GetSoldiers()) { if (S && S != this && S->Team == Team && S->TacTeam == TacTeam && S->IsFit() && S->State == EZSRaidState::Combat) { Do(*S); } }
}

bool AZSRaidSoldier::MayMoveNow() const
{
	// Never more than half a team on its feet, and somebody who can shoot while they are.
	int32 Of = 1, Up = 0, Ready = 0, All = 0;
	ForTeam([&](AZSRaidSoldier& S) { ++Of; if (S.bGoingToCover) { ++Up; } else if (S.bInCover || S.bTargetVisible) { ++Ready; } });
	for (const AZSRaidSoldier* S : Raid->GetSoldiers()) { All += S && S->Team == Team && S->IsFit() && S->bGoingToCover ? 1 : 0; }
	return Of == 1 ? All < 7 : Up < FMath::Max(1, Of / 2) && (Ready > 0 || TimeSinceSeen > 4.f) && All < 7;
}

float AZSRaidSoldier::WantedRange() const
{
	if (AssaultTo > 0.f) { return FMath::Max(AssaultTo, 700.f); }
	const EZSWeaponClass C = Gun ? Gun->Stats.WeaponClass : EZSWeaponClass::AssaultRifle;
	const float Own = 0.85f + 0.3f * float(GetUniqueID() % 11) / 10.f;      // (no two the same)
	switch (C)
	{
	case EZSWeaponClass::Shotgun: return 1100.f * Own;
	case EZSWeaponClass::SMG: return 1700.f * Own;
	case EZSWeaponClass::Marksman: return 7000.f * Own;
	case EZSWeaponClass::LMG: return 4200.f * Own;
	default: return 2700.f * Own;
	}
}

// ---- A place to fight from -------------------------------------------------------------------------------------------

uint8 AZSRaidSoldier::JudgeSpot(const FVector& Feet, const FVector& EnemyChest, FVector& OutPeek) const
{
	// 1 = something low: he kneels behind it and stands up to shoot. 2 = a corner: he stands behind it and steps out to shoot. 0 = neither.
	UWorld* World = GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidTacSpot), false, this);
	if (const AActor* Enemy = Target.Get()) { Q.AddIgnoredActor(Enemy); }
	const FVector Eye = EnemyChest + FVector(0.0, 0.0, 30.0);
	FHitResult Hit;
	const FVector Stand = Feet + FVector(0.0, 0.0, 128.0);
	const bool bStandHid = World->LineTraceSingleByChannel(Hit, Stand, Eye, ECC_Visibility, Q);
	if (!bStandHid)
	{
		OutPeek = Feet;
		return CoverHides(Feet, EnemyChest) ? 1 : 0;
	}
	// (A far wall is no corner: he would have half the street to cross to see round it.)
	if (Hit.Distance > 260.f || Cast<APawn>(Hit.GetActor())) { return 0; }
	const FVector To = (EnemyChest - Feet).GetSafeNormal2D(), Right(-To.Y, To.X, 0.0);
	const float First = GetUniqueID() % 2 ? 1.f : -1.f;
	for (const float Out : { 75.f, 115.f, 155.f })
	{
		for (const float Side : { First, -First })
		{
			const FVector Peek = Feet + Right * (Side * Out);
			if (World->LineTraceTestByChannel(Peek + FVector(0.0, 0.0, 140.0), Eye, ECC_Visibility, Q)) { continue; }
			// (He can get there sideways, and there is floor under it.)
			if (World->LineTraceTestByChannel(Feet + FVector(0.0, 0.0, 60.0), Peek + FVector(0.0, 0.0, 60.0), ECC_Visibility, Q)) { continue; }
			FHitResult Floor;
			if (!World->LineTraceSingleByChannel(Floor, Peek + FVector(0.0, 0.0, 60.0), Peek - FVector(0.0, 0.0, 70.0), ECC_Visibility, Q)) { continue; }
			OutPeek = FVector(Peek.X, Peek.Y, Floor.ImpactPoint.Z);
			return 2;
		}
	}
	return 0;
}

void AZSRaidSoldier::BeginLook(const FVector& Feet, float Radius, float CloserThan, bool bFar)
{
	Look11 = FTacLook();
	Look11.bOn = true;
	Look11.bFar = bFar;
	Look11.Centre = Feet;
	Look11.Radius = Radius;
	Look11.CloserThan = CloserThan;
	Look11.Turn = FMath::FRandRange(0.f, 2.f * PI);
}

bool AZSRaidSoldier::TickLook(const FVector& EnemyChest)
{
	// A handful of places at a time, and only so many men a frame: the whole of it costs less than one old search did. True: it is done.
	if (!Look11.bOn) { return true; }
	if (GTacFrame != int32(GFrameCounter)) { GTacFrame = int32(GFrameCounter); GTacLooks = 0; }
	if (GTacLooks >= 2) { return false; }
	++GTacLooks;
	const FZSCost Cost(TEXT("tactics"));
	const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav) { Look11.bOn = false; return true; }
	constexpr int32 Most = 46;
	const FVector Me = GetFeetLocation();
	const double MyOff = FVector::Dist2D(Me, EnemyChest);
	for (int32 k = 0; k < 9 && Look11.Next < Most; ++k)
	{
		// (A spiral: the near ones first, every way round.)
		const int32 i = Look11.Next++;
		const float R = Look11.Radius * FMath::Sqrt(float(i) / Most), A = Look11.Turn + i * 2.39996f;
		FNavLocation On;
		if (!Nav->ProjectPointToNavigation(Look11.Centre + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.0), On, FVector(70.f, 70.f, 220.f))) { continue; }
		const FVector Feet = On.Location;
		const double ToEnemy = FVector::Dist2D(Feet, EnemyChest), Way = FVector::Dist2D(Me, Feet);
		if (ToEnemy < 550.0 || (Look11.CloserThan > 0.f && ToEnemy > Look11.CloserThan)) { continue; }
		if (!BadCoverSpot.IsZero() && FVector::DistSquared2D(BadCoverSpot, Feet) < FMath::Square(180.0)) { continue; }
		// (Not where he has just been seen: a new place is four metres off at least.)
		if (bInCover && FVector::DistSquared2D(CoverSpot, Feet) < FMath::Square(400.0)) { continue; }
		if (bHoldsPost && bHasPost && FVector::DistSquared2D(PostLocation, Feet) > FMath::Square(420.0)) { continue; }
		if (bHoldsPost && FMath::Abs(Feet.Z - Me.Z) > 120.0) { continue; }
		if (!bHunter && !bHoldsPost && bHasPost && FVector::DistSquared2D(PostLocation, Feet) > FMath::Square(5500.0)) { continue; }
		FVector Peek;
		const uint8 Kind = JudgeSpot(Feet, EnemyChest, Peek);
		if (Kind == 0) { continue; }
		bool bTaken = false;
		double Crowd = 0.0;
		for (const AZSRaidSoldier* S : Raid->GetSoldiers())
		{
			if (!S || S == this) { continue; }
			if (!S->IsFit()) { if (S->GetMesh() && FVector::DistSquared2D(S->GetMesh()->Bounds.Origin, Feet) < FMath::Square(110.0)) { bTaken = true; break; } continue; }
			const FVector At = S->bGoingToCover || S->bInCover ? S->CoverSpot : S->GetFeetLocation();
			const double D = FVector::Dist2D(At, Feet);
			if (D < 170.0) { bTaken = true; break; }
			if (S->Team == Team && D < 500.0) { Crowd += 500.0 - D; }
			else if (S->Team != Team && D < 900.0) { Crowd += 1500.0; }
		}
		if (bTaken) { continue; }
		const double Want = WantedRange();
		double Cost_ = Way * (Look11.bFar ? 0.35 : 1.0) + Crowd * 0.8 + FMath::Abs(ToEnemy - Want) * 0.28 + FMath::Max(0.0, MyOff - ToEnemy - 1600.0) * 0.5 - (Kind == 2 ? 120.0 : 0.0) + FMath::FRandRange(0.0, 90.0);
		Look11.Found.Emplace(Cost_, FTacSpot{ Feet, Peek, Kind });
	}
	// (Enough to choose from, and near by: he does not weigh up forty places with rounds going past.)
	if (Look11.Next < Most && !(Look11.Found.Num() >= 4 && Look11.Next >= 18)) { return false; }
	Look11.bOn = false;
	Look11.Found.Sort([](const TPair<double, FTacSpot>& A, const TPair<double, FTacSpot>& B) { return A.Key < B.Key; });
	// The best few weighed by what the way there shows of him, and whether there is one.
	const ANavigationData* NavData = Nav->GetDefaultNavDataInstance();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidTacWay), false, this);
	if (const AActor* Enemy = Target.Get()) { Q.AddIgnoredActor(Enemy); }
	double Best = 1.e9;
	Look11.bHave = false;
	for (int32 i = 0; i < FMath::Min(4, Look11.Found.Num()); ++i)
	{
		const FTacSpot& S = Look11.Found[i].Value;
		double C = Look11.Found[i].Key;
		if (C >= Best) { break; }
		const double Straight = FVector::Dist2D(Me, S.Feet);
		if (Straight > 110.0 && NavData)
		{
			const FPathFindingResult Path = const_cast<UNavigationSystemV1*>(Nav)->FindPathSync(FPathFindingQuery(this, *NavData, GetActorLocation(), S.Feet));
			if (!Path.IsSuccessful() || Path.IsPartial() || !Path.Path.IsValid() || Path.Path->GetLength() > FMath::Max(Straight * (Look11.bFar ? 3.0 : 2.0), 700.0)) { continue; }
			C += (Path.Path->GetLength() - Straight) * 0.6;
			const TArray<FNavPathPoint>& P = Path.Path->GetPathPoints();
			for (int32 j = 1; j < FMath::Min(P.Num(), 6); ++j)
			{
				const FVector Mid = (P[j - 1].Location + P[j].Location) * 0.5 + FVector(0.0, 0.0, 120.0);
				if (!GetWorld()->LineTraceTestByChannel(Mid, EnemyChest, ECC_Visibility, Q)) { C += FVector::Dist2D(P[j - 1].Location, P[j].Location) * 0.7; }
			}
		}
		if (C < Best) { Best = C; Look11.Best = S; Look11.bHave = true; }
	}
	Look11.Found.Reset();
	return true;
}

bool AZSRaidSoldier::GoTo(const FTacSpot& Spot)
{
	if (bIsCrouched) { UnCrouch(); }
	if (bInCover) { ++GTac.Changed; }
	bInCover = bDucked = bPeeking = bTucked = false;
	TacSlide = false;
	NextRepathTime = 0.0;
	if (!MoveToward(Spot.Feet, true, 20.f)) { BadCoverSpot = Spot.Feet; return false; }
	CoverSpot = Spot.Feet;
	TacPeek = Spot.Peek;
	TacKind = Spot.Kind;
	CoverFails = 0;
	CoverRunStart = StateTime;
	bGoingToCover = true;
	return true;
}

// ---- The fight -------------------------------------------------------------------------------------------------------

void AZSRaidSoldier::TickTacSlide(float Dt)
{
	// The step out from a corner and back: a pace or two, looking at him all the while (the path follower stops a body's width short of a place).
	if (!TacSlide || State != EZSRaidState::Combat) { TacSlide = false; return; }
	const FVector To = (TacSlideTo - GetFeetLocation()) * FVector(1.0, 1.0, 0.0);
	TacSlideFor += Dt;
	if (To.SizeSquared() < FMath::Square(12.0) || TacSlideFor > 1.6f) { TacSlide = false; return; }
	GetCharacterMovement()->MaxWalkSpeed = FMath::Clamp(float(To.Size()) * 4.f, 90.f, 230.f);
	AddMovementInput(To.GetSafeNormal(), 1.f);
}

void AZSRaidSoldier::Out(bool bOut)
{
	const double Now = GetWorld()->GetTimeSeconds();
	bPeeking = bOut;
	if (TacKind == 2)
	{
		bTucked = !bOut;
		bDucked = false;
		if (bIsCrouched) { UnCrouch(); }
		TacSlide = true;
		TacSlideFor = 0.f;
		TacSlideTo = bOut ? TacPeek : CoverSpot;
	}
	else
	{
		bDucked = !bOut;
		if (bOut) { UnCrouch(); } else { Crouch(); DuckUntil = Now + 0.5; }
	}
	bool bMatesUp = false;
	ForTeam([&](AZSRaidSoldier& S) { bMatesUp |= S.bGoingToCover; });
	if (bOut)
	{
		TacUntil = Now + (IsMachineGunner() ? FMath::FRandRange(3.5, 6.0) : FMath::FRandRange(1.5, 2.9)) * (bMatesUp ? 1.5 : 1.0);
		// (He looks over his sights before he fires; a man who pops up shooting was unfair and looked it.)
		NextBurstTime = FMath::Max(NextBurstTime, Now + FMath::FRandRange(0.35, 0.65));
	}
	else
	{
		++TacPeeks;
		TacUntil = Now + FMath::FRandRange(0.9, 2.3) * (bMatesUp ? 0.5 : 1.0);
	}
}

void AZSRaidSoldier::SearchFor(float Dt)
{
	// Lost him. Two of a team go and look, each somewhere else; the rest keep their guns on where he was.
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Ahead = 0;
	ForTeam([&](AZSRaidSoldier& S) { Ahead += S.bSearching ? 1 : 0; });
	if (!bSearching)
	{
		if (Ahead >= 2 || bHoldsPost || (!bHunter && Raid->CountLooking() >= 6)) { return; }
		bSearching = true;
		++GTac.Searches;
		TacSearchLeg = 0;
		TacSearchTo = FVector::ZeroVector;
		TacSearchSide = Ahead == 0 ? 0.f : (GetUniqueID() % 2 ? 1.f : -1.f);
	}
	bInCover = bDucked = bTucked = bPeeking = bGoingToCover = false;
	if (bIsCrouched) { UnCrouch(); }
	if (TacSearchTo.IsZero())
	{
		// The first goes where he was last seen; the second comes at it from the side; then each to the ways he may have gone from there.
		const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		const FVector In = (LastKnown - GetActorLocation()).GetSafeNormal2D(), Right(-In.Y, In.X, 0.0);
		FVector Want = LastKnown + Right * (TacSearchSide * 900.0);
		if (TacSearchLeg > 0) { Want = LastKnown + (In * 700.0 + Right * 900.0 * (TacSearchSide == 0.f ? (TacSearchLeg % 2 ? 1.0 : -1.0) : TacSearchSide)) * double(TacSearchLeg); }
		FNavLocation On;
		TacSearchTo = Nav && Nav->ProjectPointToNavigation(Want, On, FVector(500.f, 500.f, 300.f)) ? On.Location : LastKnown;
		TacSearchBy = Now + 14.0;
	}
	const float Off = FVector::Dist2D(TacSearchTo, GetActorLocation());
	bChasing = true;
	if (Off > 130.f && Now < TacSearchBy)
	{
		// (Runs the first of it, then walks, the gun up.)
		if (MoveToward(TacSearchTo, Off > 1800.f, 60.f)) { if (Off <= 1800.f) { GetCharacterMovement()->MaxWalkSpeed = 210.f; } return; }
	}
	StopMoving();
	// There: a look about, and on.
	if (TacSearchLookUntil < Now - 3.0) { TacSearchLookUntil = Now + FMath::FRandRange(1.4, 2.4); LookYaw = GetActorRotation().Yaw + FMath::FRandRange(50.f, 110.f) * (FMath::RandBool() ? 1.f : -1.f); return; }
	if (Now < TacSearchLookUntil) { return; }
	TacSearchLookUntil = -100.0;
	TacSearchTo = FVector::ZeroVector;
	if (++TacSearchLeg >= 3)
	{
		bSearching = false;
		if (bHunter) { TimeSinceSeen = 0.f; TacSearchLeg = 0; if (const AActor* P = Prize.IsValid() ? Prize.Get() : PressTo.Get()) { LastKnown = P->GetActorLocation(); } return; }      // (sent for him: he is told again where he is)
		Target = nullptr;
		EnterState(EZSRaidState::Investigate);
	}
}

bool AZSRaidSoldier::ThinkTactics(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bHasLastKnown) { return false; }
	if (Now >= TacTeamCheck || TacTeam < 0) { TeamUp(); }
	bChasing = false;
	// What one sees, his team knows.
	ForTeam([&](AZSRaidSoldier& S)
	{
		if (S.Target.IsValid() && S.TimeSinceSeen + 0.7f < TimeSinceSeen && FVector::DistSquared(S.GetActorLocation(), GetActorLocation()) < FMath::Square(4000.0))
		{
			Target = S.Target;
			LastKnown = S.LastKnown;
			TimeSinceSeen = S.TimeSinceSeen + 0.7f;
			bSearching = false;
		}
	});
	AActor* Enemy = Target.Get();
	FVector Chest = LastKnown + FVector(0.0, 0.0, 30.0), Head;
	if (bTargetVisible && Enemy) { GetTargetPoints(Enemy, Chest, Head); bSearching = false; }
	const double Off = FVector::Dist2D(Chest, GetActorLocation());
	const double Want = WantedRange();
	const bool bHurt = Health && Health->GetHealth() < 0.45f * Health->MaxHealth;
	const bool bPinned = Now < SuppressedUntil - 0.3;

	if (bGoingToCover)
	{
		const double ToSpot = FVector::Dist2D(GetActorLocation(), CoverSpot);
		if (ToSpot < 75.0)
		{
			bGoingToCover = false;
			bInCover = true;
			TacPeeks = 0;
			TacPeekMost = bHurt ? 5 : FMath::RandRange(2, 4);
			StopMoving();
			++(TacKind == 2 ? GTac.Corner : GTac.Low);
			Out(false);
			TacPeeks = 0;
			TacUntil = Now + FMath::FRandRange(0.5, 1.1);
			NextCoverSearch = Now + 2.0;
			return true;
		}
		if (StateTime - CoverRunStart > (bFlanked && !bFlankDone ? 22.f : 10.f) || !MoveToward(CoverSpot, true, 20.f)) { BadCoverSpot = CoverSpot; bGoingToCover = false; StopMoving(); }
		else { GetCharacterMovement()->MaxWalkSpeed = 520.f; return true; }
	}

	if (!bTargetVisible && TimeSinceSeen > PushDelay + 5.f && Now >= ReloadUntil && !bPinned)
	{
		SearchFor(Dt);
		if (bSearching || State != EZSRaidState::Combat) { return true; }
		if (TimeSinceSeen > 26.f && !bHunter)
		{
			Target = nullptr;
			StandTo(LastKnown, true);
			EnterState(StartState);
			return true;
		}
	}

	// ---- Where next? ----
	const bool bMayGo = !bHoldsPost && Now >= ReloadUntil && !bPinned;
	if (bMayGo && !bFellBack && Now >= NextFallBackCheck && Enemy)
	{
		NextFallBackCheck = Now + FMath::FRandRange(1.5, 3.0);
		FVector To;
		if (Raid->WhereToFallBack(this, Enemy, To))
		{
			const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
			FNavLocation On;
			if (Nav && Nav->ProjectPointToNavigation(To, On, FVector(300.f, 300.f, 300.f)) && GoTo({ On.Location, On.Location, 1 })) { bFellBack = true; Raid->NoteFallBack(this, On.Location); return true; }
		}
	}
	if (bMayGo && !bFlanked && !bHurt && Now >= NextFlankCheck && Enemy && !Look11.bOn)
	{
		NextFlankCheck = Now + FMath::FRandRange(1.5, 3.0);
		if (Raid->MayFlank(this, Enemy))
		{
			// Two together, by the same side, the nearer one leading.
			const FVector P = Chest - FVector(0.0, 0.0, 120.0), Away = (GetActorLocation() - P).GetSafeNormal2D(), Right(-Away.Y, Away.X, 0.0);
			const float Side = ((GetActorLocation() - P) | Right) >= 0.0 ? 1.f : -1.f;
			const double Reach = FMath::Clamp(Off * 0.8, 900.0, 3800.0);
			auto Round = [&](AZSRaidSoldier& S, float Turn)
			{
				S.BeginLook(P + Away.RotateAngleAxis(Side * Turn, FVector::UpVector) * Reach, 1400.f, 0.f, true);
				S.bFlanked = true;
				S.bFlankDone = false;
			};
			Round(*this, 72.f);
			++GTac.Flanks;
			AZSRaidSoldier* Mate = nullptr;
			double Nearest = FMath::Square(1800.0);
			ForTeam([&](AZSRaidSoldier& S) { const double D = FVector::DistSquared(S.GetActorLocation(), GetActorLocation()); if (D < Nearest && !S.bHoldsPost && !S.bFlanked && !S.bGoingToCover && !S.IsMachineGunner()) { Nearest = D; Mate = &S; } });
			if (Mate) { Round(*Mate, 58.f); }
			Raid->NoteFlank(this, Look11.Centre);
		}
	}
	const bool bRound = bFlanked && !bFlankDone;
	if (Look11.bOn)
	{
		if (TickLook(Chest))
		{
			if (!Look11.bHave)
			{
				// (Nothing there: wider the next time.)
				TacWiden = FMath::Min(TacWiden + 1, 3);
				NextCoverSearch = Now + (bInCover ? 3.0 : 0.6);
				if (bRound) { bFlankDone = true; }
			}
			else { bHaveNext = true; TacNextGood = Now + 3.0; }
		}
	}
	else if (!bHaveNext && Now >= NextCoverSearch && Now >= TacLookNext)
	{
		const FVector To = (Chest - GetActorLocation()).GetSafeNormal2D(), Right(-To.Y, To.X, 0.0);
		const bool bTooFar = Off > Want + 600.0;
		if (!bInCover)
		{
			BeginLook(GetFeetLocation(), 1000.f + 500.f * TacWiden, 0.f);
			TacLookNext = Now + 0.8;
		}
		else if (TacPeeks >= TacPeekMost && bMayGo && !bHurt)
		{
			// They know where he shoots from. Nearer, if he would be nearer; else a few metres to one side.
			if (bTooFar && !IsMachineGunner())
			{
				BeginLook(GetFeetLocation() + To * FMath::Min(1500.0, Off - Want) + Right * FMath::FRandRange(-700.0, 700.0), 1100.f, float(Off) - 250.f);
				++GTac.Bounds;
			}
			else { BeginLook(GetFeetLocation() + Right * FMath::FRandRange(-600.0, 600.0), 1000.f, 0.f); }
			TacLookNext = Now + 4.0;
		}
	}
	if (bHaveNext)
	{
		if (Now > TacNextGood) { bHaveNext = false; }
		else if ((!bInCover || MayMoveNow()) && Now >= ReloadUntil && !(bInCover && bPinned))
		{
			bHaveNext = false;
			TacWiden = 0;
			if (bRound) { bFlankDone = true; }
			if (bHoldsPost && FVector::Dist2D(GetFeetLocation(), Look11.Best.Feet) < 60.0) { CoverSpot = Look11.Best.Feet; }
			if (GoTo(Look11.Best)) { return true; }
		}
	}

	if (bInCover)
	{
		// Still cover? He may have come round it.
		if (Now >= TacCheckAt)
		{
			TacCheckAt = Now + 0.8;
			if (bTargetVisible || TimeSinceSeen < 1.5f)
			{
				FVector Peek;
				const uint8 Kind = JudgeSpot(CoverSpot, Chest, Peek);
				if (Kind == 0) { ++CoverFails; } else { CoverFails = 0; TacKind = Kind; TacPeek = Peek; }
				if (CoverFails >= 2)
				{
					CoverFails = 0;
					bInCover = bDucked = bTucked = bPeeking = false;
					TacSlide = false;
					NextCoverSearch = TacLookNext = 0.0;
					Look11.bOn = bHaveNext = false;
					return true;
				}
			}
		}
		if (bPeeking)
		{
			const bool bHit = Now - LastHitReactTime < 0.6;
			if (Now >= TacUntil || Now < ReloadUntil || bHit || (bPinned && !IsMachineGunner())) { Out(false); if (bHit) { TacUntil += 1.2; TacPeeks = FMath::Max(TacPeeks, TacPeekMost); } }
		}
		else if (Now >= TacUntil && Now >= ReloadUntil && !bPinned)
		{
			Out(true);
		}
		return true;
	}

	// ---- In the open, with nothing to get behind yet: down on a knee and shooting, or up and nearer in a slant, not both at once ----
	if (bMayGo && Off > Want + 1500.0 && Now >= TacOpenNext && MayMoveNow() && !bMoving)
	{
		TacOpenNext = Now + FMath::FRandRange(5.0, 8.0);
		const FVector To = (Chest - GetActorLocation()).GetSafeNormal2D();
		const FVector Slant = To.RotateAngleAxis((FMath::RandBool() ? 1.f : -1.f) * FMath::FRandRange(25.f, 45.f), FVector::UpVector);
		const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		FNavLocation On;
		if (Nav && Nav->ProjectPointToNavigation(GetFeetLocation() + Slant * FMath::FRandRange(900.0, 1300.0), On, FVector(250.f, 250.f, 300.f)))
		{
			if (bIsCrouched) { UnCrouch(); }
			bDucked = false;
			NextRepathTime = 0.0;
			++GTac.Bounds;
			if (MoveToward(On.Location, true, 40.f)) { GetCharacterMovement()->MaxWalkSpeed = 480.f; TacRunUntil = Now + 3.2; return true; }
		}
	}
	if (bMoving && Now < TacRunUntil) { GetCharacterMovement()->MaxWalkSpeed = 480.f; return true; }
	if (bMoving) { StopMoving(); }
	if (!bIsCrouched && Off > 900.0 && !bHoldsPost) { Crouch(); }
	else if (bIsCrouched && (Off <= 900.0 || (!bTargetVisible && Now > DuckUntil && !bPinned))) { UnCrouch(); }      // (he sees nothing down there: up)
	bDucked = false;
	return true;
}
