// Kestrel's three partners as a team: where each of them should be round the team leader, and how the team moves.
// (Part of AZSGameMode_Raid; what each man does about it is AZSRaidSoldier::ThinkFollow.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Player/ZSPlayerCharacter.h"
#include "Combat/ZSHealthComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Player/ZSPlayerController.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarRaidSquadSpacing(TEXT("zs.Raid.SquadSpacing"), 1.f,
	TEXT("Raid: how spread out the squad moves (1 = as designed; 0.7 = tight; 1.5 = loose)."));

void AZSGameMode_Raid::TickSquad(float DeltaSeconds)
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	UWorld* World = GetWorld();
	if (!Me || Squad.Num() == 0 || !bMissionStarted || ExfilStage >= 3)
	{
		return;   // (nobody, or they are in the truck)
	}
	const double Now = World->GetTimeSeconds();
	const FVector Lead = Me->GetActorLocation();
	const FVector LeadFeet = Lead - FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector Vel = Me->GetVelocity();
	const float Speed = Vel.Size2D();

	TickOrders(DeltaSeconds);

	// The team's heading is the way the leader is walking, not the way he is looking: the formation does not swing
	// round him every time he turns his head. Standing still, it keeps the last one.
	if (!bSquadHeadingSet)
	{
		SquadHeading = Me->GetActorRotation().Yaw;
		bSquadHeadingSet = true;
		SquadStillSince = SquadMovedAt = Now;
	}
	if (Speed > 120.f)
	{
		// Backing away from something he is facing does not turn the team round: "behind him" stays behind his back,
		// not between him and what he is shooting at.
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Me->GetControlRotation().Yaw, Vel.Rotation().Yaw)) < 110.f)
		{
			SquadHeading = FMath::RInterpTo(FRotator(0.f, SquadHeading, 0.f), FRotator(0.f, Vel.Rotation().Yaw, 0.f), DeltaSeconds, 2.5f).Yaw;
		}
		SquadStillSince = Now;
	}
	if (Speed > 60.f)
	{
		SquadMovedAt = Now;
	}
	bSquadLeaderStill = Now - SquadStillSince > 2.5;
	bSquadLeaderCrouched = Me->bIsCrouched && Now - SquadMovedAt > 0.6;   // (crouched and stopped: a crouch-walk is followed at a crouch-walk)
	bSquadLeaderLow = Me->bIsCrouched && Speed < 400.f;   // (crouched, not sliding)
	bSquadRun = Speed > 330.f;

	// The team leader takes a round: somebody says so.
	if (const UZSHealthComponent* Health = Me->GetHealthComponent())
	{
		const float Hp = Health->IsDead() ? 0.f : Health->GetHealth();
		if (Hp < SquadLeaderHp - 0.5f && Hp > 0.f && Now - LastYouHitCallout > 10.0
			&& Callout(NearestOfSquad(Lead), Hp < Health->MaxHealth * 0.45f ? TEXT("One, you're hit bad! Get behind something!") : TEXT("One's hit! Covering!"), 2))
		{
			LastYouHitCallout = Now;
		}
		SquadLeaderHp = Hp;
	}

	// Open ground: a wedge behind the leader, a few metres apart. Among the buildings: a file, close up, that will go
	// through a door one after another.
	const float Edge = bSquadFile ? 600.f : 300.f;   // (in at 3 m from the wall, out at 6: no re-forming along the line)
	const bool bInside = FMath::Abs(Lead.X) < ZSRaidLayout::CompoundHalfX + Edge && FMath::Abs(Lead.Y) < ZSRaidLayout::CompoundHalfY + Edge;
	if (bInside != bSquadFile)
	{
		bSquadFile = bInside;
		UE_LOG(LogZS, Log, TEXT("Raid squad: %s"), bSquadFile ? TEXT("closing up into a file (among the buildings)") : TEXT("opening out into a wedge (open ground)"));
	}
	static const FVector2D Wedge[] = { FVector2D(-230.f, -270.f), FVector2D(-230.f, 270.f), FVector2D(-480.f, 0.f) };
	static const FVector2D File[] = { FVector2D(-170.f, -60.f), FVector2D(-320.f, 60.f), FVector2D(-470.f, -50.f) };
	const float Spacing = FMath::Clamp(CVarRaidSquadSpacing.GetValueOnGameThread(), 0.5f, 2.5f);

	// A few times a second is plenty (each slot is a NavMesh look-up and a trace).
	if (Now < SquadNextSlots)
	{
		return;
	}
	SquadNextSlots = Now + 0.2;
	SquadSlotsSerial = OrderSerial;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	const FRotator Heading(0.f, SquadHeading, 0.f);
	SquadSlots.SetNum(Squad.Num());
	SquadSlotYaw.SetNum(Squad.Num());
	SquadSlotOk.SetNumZeroed(Squad.Num());
	int32 Place = 0;   // the men still on their feet close up the formation
	for (int32 i = 0; i < Squad.Num(); ++i)
	{
		const AZSRaidSoldier* S = Squad[i];
		if (!IsValid(S) || !S->IsFit())
		{
			SquadSlots[i] = FVector::ZeroVector;
			continue;
		}
		const int32 P = FMath::Min(Place++, 2);
		if (SquadOrder != EZSRaidOrder::Follow && OrderSlots.IsValidIndex(i) && !OrderSlots[i].IsZero())
		{
			// Sent somewhere, or told to stay: that is his place, watching the way the order pointed.
			SquadSlots[i] = OrderSlots[i];
			SquadSlotYaw[i] = OrderDir.Rotation().Yaw + (P == 0 ? -40.f : (P == 1 ? 40.f : 0.f));
			SquadSlotOk[i] = true;
			// (Not in front of the leader's rifle while he is using it: beside the place, for now.)
			FVector OutOf;
			float Lat = 0.f;
			if (InLeadersLine(SquadSlots[i], OutOf, Lat) && Nav)
			{
				// (Either side, and never the far side of a wall from the place itself.)
				for (const float Step : { 200.f - Lat, -(200.f + Lat) })
				{
					FNavLocation Beside;
					FHitResult Hit;
					FCollisionQueryParams SQ(SCENE_QUERY_STAT(ZSRaidOrderSide), false);
					if (Nav->ProjectPointToNavigation(OrderSlots[i] + OutOf * Step, Beside, FVector(60.f, 60.f, 150.f))
						&& !World->LineTraceSingleByChannel(Hit, OrderSlots[i] + FVector(0.f, 0.f, 100.f), Beside.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, SQ))
					{
						SquadSlots[i] = Beside.Location;
						break;
					}
				}
			}
			continue;
		}
		const FVector2D Off = (bSquadFile ? File[P] : Wedge[P] * Spacing);
		// Stopped, each man covers his own arc: left man left, right man right, the last man the way they came.
		SquadSlotYaw[i] = SquadHeading + (P == 2 ? 180.f : (Off.Y < 0.f ? -65.f : 65.f));
		// Three shapes, best first: his place in the formation; straight behind the leader, one after another (no
		// room: a wall, a drop); close beside and behind him (backed into a corner). Never in front of him.
		auto Eval = [&](int32 Try, FVector& Out) -> bool
		{
			const FVector Local = Try == 0 ? FVector(Off.X, Off.Y, 0.f) : (Try == 1 ? FVector(-150.f * (P + 1), 0.f, 0.f) : FVector(-50.f - 30.f * P, (P % 2 ? 1.f : -1.f) * (120.f + 50.f * P), 0.f));
			const FVector Want = LeadFeet + Heading.RotateVector(Local);
			FNavLocation On;
			if (!Nav || !Nav->ProjectPointToNavigation(Want, On, FVector(120.f, 120.f, 300.f)))
			{
				return false;
			}
			// On his level (a stair is a slope, not another floor), not on top of him, not the other side of a wall.
			const float Flat = FVector::Dist2D(On.Location, LeadFeet);
			if (FMath::Abs(On.Location.Z - LeadFeet.Z) > 150.f + 0.7f * Flat || Flat < 110.f)
			{
				return false;
			}
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidSlot), false, Me);
			if (World->LineTraceSingleByChannel(Hit, LeadFeet + FVector(0.f, 0.f, 150.f), On.Location + FVector(0.f, 0.f, 150.f), ECC_Visibility, Q))
			{
				return false;
			}
			// Not in a doorway, and not in front of his rifle.
			if (IsNarrowPlace(On.Location))
			{
				return false;
			}
			FVector Side;
			float Lateral = 0.f;
			if (InLeadersLine(On.Location, Side, Lateral))
			{
				FNavLocation Beside;
				if (!Nav->ProjectPointToNavigation(On.Location + Side * (200.f - Lateral), Beside, FVector(60.f, 60.f, 150.f)))
				{
					return false;
				}
				On = Beside;
			}
			Out = On.Location;
			return true;
		};
		SquadSlotTry.SetNumZeroed(Squad.Num());
		SquadSlotBetterSince.SetNumZeroed(Squad.Num());
		FVector Found = FVector::ZeroVector;
		int32 First = -1;
		for (int32 Try = 0; Try < 3 && First < 0; ++Try)
		{
			First = Eval(Try, Found) ? Try : -1;
		}
		if (First < 0)
		{
			// Nowhere good: where he is, if that is near the leader, else close behind him.
			SquadSlots[i] = FVector::DistSquared2D(S->GetFeetLocation(), LeadFeet) < FMath::Square(500.f) ? S->GetFeetLocation() : LeadFeet + Heading.RotateVector(FVector(-140.f * (P + 1), 0.f, 0.f));
			SquadSlotOk[i] = false;
			continue;
		}
		// A shape is kept until it fails; a better one is taken back only once it has been good for a second (so a man
		// walking along a wall is not thrown from one place to another five times a second).
		FVector Kept;
		if (First >= SquadSlotTry[i])
		{
			SquadSlotBetterSince[i] = 0.0;   // (the better shape is not on offer: its second starts again)
		}
		if (First < SquadSlotTry[i] && Eval(SquadSlotTry[i], Kept))
		{
			SquadSlotBetterSince[i] = SquadSlotBetterSince[i] > 0.0 ? SquadSlotBetterSince[i] : Now;
			if (Now - SquadSlotBetterSince[i] < 1.0)
			{
				Found = Kept;
				First = SquadSlotTry[i];
			}
		}
		if (First != SquadSlotTry[i] || First == 0)
		{
			SquadSlotBetterSince[i] = 0.0;
		}
		SquadSlotTry[i] = First;
		SquadSlots[i] = Found;
		SquadSlotOk[i] = true;
	}

	// When the shooting has stopped for a while, somebody says so. (Not while anyone on either side still has a man
	// in his sights, and not while the leader is shooting: see NotifyPlayerRound.)
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (IsValid(S) && S->IsFit() && S->HasTargetInSight())
		{
			LastFightTime = Now;
			bCalledClear = bCalledClear && S->Team != EZSRaidTeam::Seal;
		}
	}
	if (!bCalledClear && Now - LastFightTime > 7.0 && !IsMissionOver())
	{
		static const TCHAR* Lines[] = { TEXT("Clear."), TEXT("No movement."), TEXT("We're clear, One."), TEXT("Clear here.") };
		if (Callout(NearestOfSquad(Lead), Lines[FMath::RandRange(0, 3)], 1))
		{
			bCalledClear = true;
			LastContactCallout = -100.0;   // (whoever shows up after "clear" is news)
			for (const AZSRaidSoldier* Man : Soldiers)
			{
				if (Man)
				{
					Man->ContactCalledAt = -100.0;
				}
			}
		}
	}

	// What the HUD shows of each man.
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->Mates.SetNum(Squad.Num());
		for (int32 i = 0; i < Squad.Num(); ++i)
		{
			const AZSRaidSoldier* S = Squad[i];
			FZSRaidMate& Mate = GS->Mates[i];
			if (!IsValid(S))
			{
				Mate.bUp = false;
				Mate.Status = FZSRaidMate::Lost;
				Mate.Health = 0.f;
				Mate.BleedLeft = 0.f;
				continue;
			}
			Mate.Name = S->CallSign.ToString().ToUpper();
			Mate.bUp = S->IsFit();
			Mate.Where = S->IsDown() ? S->GetDownLocation() : S->GetActorLocation();
			Mate.Man = S;
			const UZSHealthComponent* Hp = S->GetHealth();
			Mate.Health = Mate.bUp && Hp ? FMath::Clamp(Hp->GetHealth() / FMath::Max(Hp->MaxHealth, 1.f), 0.f, 1.f) : 0.f;
			Mate.BleedLeft = S->GetBleedLeft();
			Mate.TimesDown = S->GetTimesDown();
			Mate.Status = !Mate.bUp ? (S->IsDown() ? FZSRaidMate::Down : FZSRaidMate::Lost) : (S->IsReloading() ? FZSRaidMate::Reloading : (S->IsFighting() ? (S->IsInCover() ? FZSRaidMate::InCover : FZSRaidMate::Contact)
				: (S->GetVelocity().SizeSquared2D() > FMath::Square(60.f) ? FZSRaidMate::Moving : (SquadOrder == EZSRaidOrder::Follow ? FZSRaidMate::OnYou : FZSRaidMate::Holding))));
		}
	}

#if !UE_BUILD_SHIPPING
	// Tests: how well the team keeps together, and how often a partner is standing in the leader's line of fire.
	if (!IsMissionOver() && bMissionStarted && !bMissionOff && ExfilStage < 3)
	{
		const FVector Aim = Me->GetControlRotation().Vector();
		for (int32 i = 0; i < Squad.Num(); ++i)
		{
			const AZSRaidSoldier* S = Squad[i];
			if (!IsValid(S) || !S->IsFit())
			{
				continue;
			}
			const FVector To = S->GetChestLocation() - Lead;
			const float D = To.Size();
			++SquadStatSamples;
			SquadStatDist += D;
			SquadStatMaxDist = FMath::Max(SquadStatMaxDist, D);
			SquadStatFar += D > 1500.f ? 1 : 0;
			const float Along = FVector::DotProduct(To, Aim);
			SquadStatInLine += Along > 60.f && Along < 2500.f && (To - Aim * Along).SizeSquared() < FMath::Square(70.f) ? 1 : 0;
		}
	}
#endif
}

bool AZSGameMode_Raid::GetSquadSlot(const AZSRaidSoldier* Soldier, FVector& OutSlot, float& OutFaceYaw, bool* bOutGood) const
{
	const int32 i = Squad.IndexOfByKey(Soldier);
	if (!SquadSlots.IsValidIndex(i) || SquadSlots[i].IsZero())
	{
		return false;
	}
	OutSlot = SquadSlots[i];
	OutFaceYaw = SquadSlotYaw[i];
	if (bOutGood)
	{
		*bOutGood = SquadSlotOk.IsValidIndex(i) && SquadSlotOk[i];
	}
	return true;
}

void AZSGameMode_Raid::LogSquadStats() const
{
#if !UE_BUILD_SHIPPING
	if (SquadStatSamples > 0)
	{
		UE_LOG(LogZS, Log, TEXT("Raid squad stats: %d samples; mean %.1f m from the leader, furthest %.1f m, more than 15 m away %.1f%% of the time, in his line of fire %.2f%% of the time"),
			SquadStatSamples, SquadStatDist / SquadStatSamples / 100.f, SquadStatMaxDist / 100.f, 100.f * SquadStatFar / SquadStatSamples, 100.f * SquadStatInLine / SquadStatSamples);
	}
#endif
}

// ---- What the team says ------------------------------------------------------------------------------------------

namespace
{
	const TCHAR* Upper(const AZSRaidSoldier* S)
	{
		const FString Name = S ? S->CallSign.ToString() : FString();
		return Name == TEXT("Mako") ? TEXT("MAKO") : (Name == TEXT("Brick") ? TEXT("BRICK") : (Name == TEXT("Doc") ? TEXT("DOC") : TEXT("KESTREL")));
	}
}

FString AZSGameMode_Raid::DescribeBearing(const FVector& Where) const
{
	// Told the way a man on the team would tell it: off the way the leader is facing, and how far.
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me)
	{
		return TEXT("ahead");
	}
	const FVector To = Where - Me->GetActorLocation();
	const float Yaw = FMath::FindDeltaAngleDegrees(Me->GetControlRotation().Yaw, To.Rotation().Yaw);
	const TCHAR* Side = FMath::Abs(Yaw) < 25.f ? TEXT("front") : (FMath::Abs(Yaw) > 150.f ? TEXT("behind us") : (FMath::Abs(Yaw) < 65.f ? (Yaw < 0.f ? TEXT("front left") : TEXT("front right"))
		: (FMath::Abs(Yaw) > 115.f ? (Yaw < 0.f ? TEXT("back left") : TEXT("back right")) : (Yaw < 0.f ? TEXT("left") : TEXT("right")))));
	const int32 Metres = FMath::Max(5, FMath::RoundToInt32(To.Size2D() / 500.f) * 5);
	// (Up high: on a roof or a tower, not merely on higher ground than the leader.)
	const bool bHigh = Where.Z - 90.f - AZSRaidTerrain::HeightAt(Where.X, Where.Y) > 200.f && To.Z > 150.f;
	return FString::Printf(TEXT("%s, %d metres%s"), Side, Metres, bHigh ? TEXT(", up high") : TEXT(""));
}

bool AZSGameMode_Raid::Callout(const AZSRaidSoldier* Speaker, const FString& Line, int32 Priority)
{
	// One voice at a time: a line is not talked over unless what comes next matters more.
	const double Now = GetWorld()->GetTimeSeconds();
	if (!IsValid(Speaker) || !Speaker->IsFit() || IsMissionOver())
	{
		return false;
	}
	// (A man down is always said. A line from the mission itself is left on screen longer than the team's chatter.)
	// An answer to an order (4) comes at once whatever was last said: a key that gets no answer looks dead.
	if (Priority < 6 && Now - LastCalloutTime < (LastCalloutPriority >= 6 ? 3.0 : (Priority > LastCalloutPriority || Priority >= 4 ? 0.8 : (LastCalloutPriority >= 5 ? 5.0 : 3.2))))
	{
		return false;
	}
	bInCallout = true;
	Radio(Upper(Speaker), Line);
	bInCallout = false;
	LastCalloutTime = Now;
	LastCalloutPriority = Priority;
	return true;
}

void AZSGameMode_Raid::CalloutContact(const AZSRaidSoldier* Spotter, const AActor* Enemy, const FVector& Where)
{
	const double Now = GetWorld()->GetTimeSeconds();
	LastFightTime = Now;
	bCalledClear = false;
	// Not every man he sees: the first of a group, and not the same men again because somebody changed target.
	// (By man, not by place: two more coming round the same corner are news.)
	const AZSRaidSoldier* Seen = Cast<AZSRaidSoldier>(Enemy);
	if (Now - LastContactCallout < 6.0 || (Seen && Now - Seen->ContactCalledAt < 25.0)
		|| (!Seen && Now - LastContactCallout < 25.0 && FVector::DistSquared(Where, LastContactWhere) < FMath::Square(1500.f)))
	{
		return;
	}
	TArray<const AZSRaidSoldier*, TInlineAllocator<8>> Called;
	if (Seen)
	{
		Called.Add(Seen);
	}
	// How many of them are about there.
	int32 Count = 0;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Where) < FMath::Square(900.f))
		{
			// (Only the ones he can see: not a man on the other side of the wall.)
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidCount), false, Spotter);
			if (Spotter && !GetWorld()->LineTraceSingleByChannel(Hit, Spotter->GetEyeLocation(), S->GetChestLocation(), ECC_Visibility, Q))
			{
				++Count;
				Called.AddUnique(S);
			}
		}
	}
	Count = FMath::Max(Count, 1);
	const TCHAR* Many = Count >= 4 ? TEXT("Contact, several of them, ") : (Count == 3 ? TEXT("Three, ") : (Count == 2 ? TEXT("Two, ") : TEXT("Contact ")));
	if (Callout(Spotter, FString(Many) + DescribeBearing(Where) + TEXT("."), 2))
	{
		LastContactCallout = Now;
		LastContactWhere = Where;
		for (const AZSRaidSoldier* S : Called)
		{
			S->ContactCalledAt = Now;
		}
	}
}

const AZSRaidSoldier* AZSGameMode_Raid::NearestOfSquad(const FVector& Where, const AZSRaidSoldier* Not) const
{
	const AZSRaidSoldier* Best = nullptr;
	float BestD = 1.e12f;
	for (const AZSRaidSoldier* S : Squad)
	{
		if (IsValid(S) && S != Not && S->IsFit())
		{
			const float D = FVector::DistSquared(S->GetActorLocation(), Where);
			if (D < BestD)
			{
				BestD = D;
				Best = S;
			}
		}
	}
	return Best;
}

void AZSGameMode_Raid::CalloutDeath(const AZSRaidSoldier* Soldier, const AController* Killer)
{
	if (!Soldier || IsMissionOver())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Soldier->Team == EZSRaidTeam::Seal)
	{
		// The worst news there is: it cuts in over anything.
		if (const AZSRaidSoldier* Mate = NearestOfSquad(Soldier->GetActorLocation(), Soldier))
		{
			// (Shot down for good, or not reached in time.)
			Callout(Mate, Soldier->GetTimesDown() > 0 ? FString::Printf(TEXT("We've lost %s. He's gone."), *Soldier->CallSign.ToString())
				: FString::Printf(TEXT("%s is down! Man down!"), *Soldier->CallSign.ToString()), 6);
		}
		return;
	}
	LastFightTime = Now;
	bCalledClear = false;
	if (Soldier == Broker)
	{
		return;   // (the mission says that one itself)
	}
	const AZSRaidSoldier* Shooter = Killer ? Cast<AZSRaidSoldier>(Killer->GetPawn()) : nullptr;
	if (Shooter && Shooter->Team == EZSRaidTeam::Seal)
	{
		if (Now - LastKillCallout > 5.0)
		{
			static const TCHAR* Lines[] = { TEXT("Tango down."), TEXT("He's down."), TEXT("Got him."), TEXT("One down.") };
			if (Callout(Shooter, Lines[FMath::RandRange(0, 3)], 1))
			{
				LastKillCallout = Now;
			}
		}
	}
	else if (Killer && Killer->IsPlayerController() && Now - LastKillCallout > 14.0 && FMath::FRand() < 0.4f)
	{
		// Now and then, a word for the team leader's shooting.
		static const TCHAR* Lines[] = { TEXT("Good kill, One."), TEXT("He's down, One."), TEXT("Nice shot.") };
		if (Callout(NearestOfSquad(Soldier->GetActorLocation()), Lines[FMath::RandRange(0, 2)], 0))
		{
			LastKillCallout = Now;
		}
	}
}

// ---- Orders: follow me, hold here, move up there, breach that ----------------------------------------------------

void AZSGameMode_Raid::GiveOrder(EZSRaidOrder Order)
{
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	UWorld* World = GetWorld();
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!Me || !GS || !bMissionStarted || bMissionOff || IsMissionOver() || (Me->GetHealthComponent() && Me->GetHealthComponent()->IsDead()))
	{
		return;
	}
	const FVector Lead = Me->GetActorLocation();
	const FVector LeadFeet = Lead - FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const AZSRaidSoldier* Voice = NearestOfSquad(Lead);
	if (!Voice)
	{
		return;   // nobody left to order
	}
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	const ANavigationData* NavData = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	const double Now = World->GetTimeSeconds();
	// (Built aside and only made the standing order once it is known to be good: a refused order changes nothing.)
	TArray<FVector> NewSlots;
	NewSlots.Init(FVector::ZeroVector, Squad.Num());
	FVector NewPoint = LeadFeet;
	FVector NewDir = FRotator(0.f, Me->GetControlRotation().Yaw, 0.f).Vector();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidOrder), false, Me);
	// A place a man can stand: on the NavMesh, not a doorway, and not the other side of a wall from the place meant.
	auto Place = [&](const FVector& Want, const FVector& Along, const FVector* From, FVector& Out) -> bool
	{
		for (const float Shift : { 0.f, 170.f, -170.f, 340.f })
		{
			FNavLocation On;
			FHitResult Hit;
			if (Nav && Nav->ProjectPointToNavigation(Want + Along * Shift, On, FVector(150.f, 150.f, 220.f)) && !IsNarrowPlace(On.Location)
				&& (!From || !World->LineTraceSingleByChannel(Hit, *From + FVector(0.f, 0.f, 100.f), On.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, Q)))
			{
				Out = On.Location;
				return true;
			}
		}
		return false;
	};

	if (Order == EZSRaidOrder::Hold)
	{
		for (int32 i = 0; i < Squad.Num(); ++i)
		{
			if (IsValid(Squad[i]) && Squad[i]->IsFit())
			{
				const FVector Feet = Squad[i]->GetFeetLocation();
				if (!Place(Feet, NewDir, &Feet, NewSlots[i]))
				{
					NewSlots[i] = Feet;
				}
			}
		}
	}
	else if (Order != EZSRaidOrder::Follow)
	{
		// The place he is looking at: the floor under the point his eye falls on.
		const FVector Aim = Me->GetControlRotation().Vector();
		const FVector Start = Me->GetAimRayStart(Aim);
		FHitResult Hit;
		FVector P = Start + Aim * 2500.f;
		float Sight = 6000.f;   // how far he can see along that line before something solid
		if (World->LineTraceSingleByChannel(Hit, Start, Start + Aim * 6000.f, ECC_Visibility, Q))
		{
			P = Hit.ImpactPoint - Aim * 70.f;   // (a step back off the wall he pointed at)
			Sight = Hit.Distance;
		}
		FHitResult Floor;
		if (World->LineTraceSingleByChannel(Floor, P + FVector(0.f, 0.f, 30.f), P - FVector(0.f, 0.f, 900.f), ECC_Visibility, Q))
		{
			P = Floor.ImpactPoint;
		}
		FNavLocation On;
		bool bGood = Nav && Nav->ProjectPointToNavigation(P, On, FVector(200.f, 200.f, 150.f));
		if (bGood && NavData)
		{
			// And somewhere his men can walk to (not a roof with no stair, not an island).
			const FPathFindingResult Path = Nav->FindPathSync(FPathFindingQuery(Voice, *NavData, Voice->GetFeetLocation(), On.Location));
			bGood = Path.IsSuccessful() && !Path.IsPartial();
		}
		if (!bGood)
		{
			Callout(Voice, TEXT("Can't get there, One."), 4);
			return;
		}
		P = On.Location;
		FVector Dir = (P - LeadFeet).GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			Dir = NewDir;
		}
		if (Order == EZSRaidOrder::Breach)
		{
			// A breach is at a way in: the first gap in a wall (a door, the gate, the hole) on the line from him to the
			// place he pointed at, as far as he can see along it. Looking through the gate at the yard means the gate.
			const float Len = FMath::Min(FVector::Dist2D(P, LeadFeet), Sight);
			auto IsGap = [&](const FVector& Feet) -> bool
			{
				const FVector C = Feet + FVector(0.f, 0.f, 110.f);
				for (const FVector& Axis : { FVector::ForwardVector, FVector::RightVector })
				{
					FHitResult A, B;
					if (World->LineTraceSingleByChannel(A, C, C + Axis * 520.f, ECC_Visibility, Q) && World->LineTraceSingleByChannel(B, C, C - Axis * 520.f, ECC_Visibility, Q)
						&& FMath::Abs(A.ImpactNormal.Z) < 0.4f && FMath::Abs(B.ImpactNormal.Z) < 0.4f && A.Distance + B.Distance < 640.f
						// (A gap in a wall, not the middle of a small room: the wall is only as thick as a wall.)
						&& !IsGapDeep(Feet, Axis))
					{
						return true;
					}
				}
				return false;
			};
			for (float D = 100.f; D <= Len; D += 25.f)
			{
				FNavLocation At;
				FVector Sample = LeadFeet + Dir * D;
				Sample.Z = FMath::Lerp(LeadFeet.Z, P.Z, FMath::Clamp(D / FMath::Max(Len, 1.f), 0.f, 1.f));
				if (Nav->ProjectPointToNavigation(Sample, At, FVector(30.f, 30.f, 160.f)) && IsGap(At.Location))
				{
					P = At.Location;
					break;
				}
			}
		}
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir);
		NewPoint = P;
		NewDir = Dir;
		// Move up: a line abreast at the place. Breach: stacked short of it, either side of the way in.
		static const FVector2D Up[] = { FVector2D(0.f, -180.f), FVector2D(0.f, 180.f), FVector2D(-200.f, 110.f) };
		static const FVector2D Stack[] = { FVector2D(-150.f, -140.f), FVector2D(-150.f, 140.f), FVector2D(-330.f, -140.f) };
		const FVector Short = P - Dir * 60.f;
		int32 Slot = 0;
		for (int32 i = 0; i < Squad.Num(); ++i)
		{
			if (IsValid(Squad[i]) && Squad[i]->IsFit())
			{
				const FVector2D Off = (Order == EZSRaidOrder::Breach ? Stack : Up)[FMath::Min(Slot++, 2)];
				if (!Place(P + Dir * Off.X + Right * Off.Y, -Dir, Order == EZSRaidOrder::Breach ? &Short : &P, NewSlots[i]))
				{
					NewSlots[i] = P;
				}
			}
		}
	}
	// The order stands.
	OrderSlots = MoveTemp(NewSlots);
	OrderPoint = NewPoint;
	OrderDir = NewDir;
	BreachStage = 0;
	BreachStageSince = Now;
	++OrderSerial;
	SquadNextSlots = 0.0;   // (the men's places are the new order's from the next frame)
	SquadOrder = Order;
	GS->SquadOrder = Order;
	GS->OrderPoint = OrderPoint;
	GS->OrderTime = Now;
	Callout(Voice, Order == EZSRaidOrder::Follow ? (FMath::RandBool() ? TEXT("On you.") : TEXT("Roger, moving with you."))
		: (Order == EZSRaidOrder::Hold ? (FMath::RandBool() ? TEXT("Holding here.") : TEXT("Roger, holding."))
		: (Order == EZSRaidOrder::Breach ? TEXT("Stacking up.") : (FMath::RandBool() ? TEXT("Moving.") : TEXT("Roger, moving up.")))), 4);
	UE_LOG(LogZS, Log, TEXT("Raid order: %s%s"), Order == EZSRaidOrder::Follow ? TEXT("follow me") : (Order == EZSRaidOrder::Hold ? TEXT("hold here") : (Order == EZSRaidOrder::MoveUp ? TEXT("move up to ") : TEXT("breach at "))),
		Order == EZSRaidOrder::MoveUp || Order == EZSRaidOrder::Breach ? *OrderPoint.ToCompactString() : TEXT(""));
}

bool AZSGameMode_Raid::IsGapDeep(const FVector& Feet, const FVector& Axis) const
{
	// Walls close on both sides for more than a wall's thickness along the way through: a passage or a small room,
	// not a doorway.
	const FVector Through = FVector::CrossProduct(FVector::UpVector, Axis);
	const FVector C = Feet + FVector(0.f, 0.f, 110.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidGapDeep), false);
	for (const float Step : { 110.f, -110.f })
	{
		FHitResult A, B, Shut;
		const FVector At = C + Through * Step;
		if (GetWorld()->LineTraceSingleByChannel(Shut, C, At, ECC_Visibility, Q))
		{
			continue;   // (a wall that way: it does not open out there)
		}
		if (!(GetWorld()->LineTraceSingleByChannel(A, At, At + Axis * 520.f, ECC_Visibility, Q) && GetWorld()->LineTraceSingleByChannel(B, At, At - Axis * 520.f, ECC_Visibility, Q)
			&& A.Distance + B.Distance < 640.f))
		{
			return false;   // it opens out a metre along: a doorway
		}
	}
	return true;
}

void AZSGameMode_Raid::TickOrders(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerController* PC = Cast<AZSPlayerController>(World->GetFirstPlayerController());
	if (!GS || !PC || !bMissionStarted || bMissionOff || IsMissionOver() || IsOutro())
	{
		return;
	}
	// ---- The keys: 1 follow, 2 hold, 3 move up, 4 breach. Pad: View tapped = follow/hold, held = move up (breach
	// while aiming). ----
	if (!PC->IsMenuOpen())
	{
		if (PC->WasInputKeyJustPressed(EKeys::One)) { GiveOrder(EZSRaidOrder::Follow); }
		else if (PC->WasInputKeyJustPressed(EKeys::Two)) { GiveOrder(EZSRaidOrder::Hold); }
		else if (PC->WasInputKeyJustPressed(EKeys::Three)) { GiveOrder(EZSRaidOrder::MoveUp); }
		else if (PC->WasInputKeyJustPressed(EKeys::Four)) { GiveOrder(EZSRaidOrder::Breach); }
		if (PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))
		{
			PadOrderDown = Now;
		}
		else if (PadOrderDown > 0.0 && PC->IsInputKeyDown(EKeys::Gamepad_Special_Left) && Now - PadOrderDown > 0.35)
		{
			PadOrderDown = 0.0;
			const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(PC->GetPawn());
			GiveOrder(Me && Me->GetWeaponComponent() && Me->GetWeaponComponent()->IsADSHeld() ? EZSRaidOrder::Breach : EZSRaidOrder::MoveUp);
		}
		else if (PadOrderDown > 0.0 && !PC->IsInputKeyDown(EKeys::Gamepad_Special_Left))
		{
			PadOrderDown = 0.0;
			GiveOrder(SquadOrder == EZSRaidOrder::Follow ? EZSRaidOrder::Hold : EZSRaidOrder::Follow);
		}
	}
	else
	{
		PadOrderDown = 0.0;   // (a press that ended inside a menu is not an order)
	}

	// ---- Getting there; and a breach in two beats: stack, then in and fan out ----
	if (SquadOrder == EZSRaidOrder::Breach || SquadOrder == EZSRaidOrder::MoveUp)
	{
		bool bAllThere = true;
		bool bAnyone = false;
		bool bContact = false;
		for (int32 i = 0; i < Squad.Num(); ++i)
		{
			if (IsValid(Squad[i]) && Squad[i]->IsFit() && OrderSlots.IsValidIndex(i))
			{
				bAnyone = true;
				// (Judged here, against the place this order gave him: not by the man, whose own idea of his place
				// is a fifth of a second old when the order changes.)
				// (Or the place beside it he was moved to, out of the leader's line of fire.)
				const FVector Feet = Squad[i]->GetFeetLocation();
				const bool bAtOrder = FVector::DistSquared2D(Feet, OrderSlots[i]) < FMath::Square(240.f) && FMath::Abs(Feet.Z - OrderSlots[i].Z) < 200.f;
				const bool bAtSlot = SquadSlotsSerial == OrderSerial && SquadSlots.IsValidIndex(i) && !SquadSlots[i].IsZero() && FVector::DistSquared2D(SquadSlots[i], OrderSlots[i]) < FMath::Square(420.f)
					&& FVector::DistSquared2D(Feet, SquadSlots[i]) < FMath::Square(200.f) && FMath::Abs(Feet.Z - SquadSlots[i].Z) < 200.f;
				if (bAtOrder || bAtSlot)
				{
					Squad[i]->MarkArrived(OrderSerial);
				}
				bAllThere &= Squad[i]->HasArrived(OrderSerial);
				bContact |= Squad[i]->HasTargetInSight();
			}
		}
		if (!bAnyone)
		{
			return;
		}
		if (SquadOrder == EZSRaidOrder::MoveUp)
		{
			// There (or as near as they are going to get): they hold it.
			if (bAllThere || Now - BreachStageSince > 30.0)
			{
				SquadOrder = EZSRaidOrder::Hold;
				GS->SquadOrder = SquadOrder;
				UE_LOG(LogZS, Log, TEXT("Raid order: moved up%s"), bAllThere ? TEXT("") : TEXT(" (not everyone made it to his place)"));
				if (bAllThere && !bContact)
				{
					Callout(NearestOfSquad(OrderPoint), TEXT("Set."), 1);
				}
			}
		}
		else if (BreachStage == 0 && (bAllThere || Now - BreachStageSince > 12.0))
		{
			BreachStage = 1;
			BreachStageSince = Now;
			++OrderSerial;
			SquadNextSlots = 0.0;
			// In: past the way in and out to both sides of it, so nobody stops in the door. (Shallower when the room
			// is small; never the other side of its far wall.)
			const FVector Right = FVector::CrossProduct(FVector::UpVector, OrderDir);
			static const FVector2D In[] = { FVector2D(520.f, -240.f), FVector2D(520.f, 240.f), FVector2D(780.f, 0.f) };
			UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
			const FVector Inside = OrderPoint + OrderDir * 120.f + FVector(0.f, 0.f, 100.f);
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidBreachIn), false);
			int32 Slot = 0;
			for (int32 i = 0; i < Squad.Num(); ++i)
			{
				if (IsValid(Squad[i]) && Squad[i]->IsFit() && OrderSlots.IsValidIndex(i))
				{
					const FVector2D Off = In[FMath::Min(Slot++, 2)];
					FNavLocation On;
					for (const float Scale : { 1.f, 0.65f, 0.4f })
					{
						FHitResult Hit;
						if (Nav && Nav->ProjectPointToNavigation(OrderPoint + OrderDir * Off.X * Scale + Right * Off.Y * Scale, On, FVector(120.f, 120.f, 220.f))
							&& FMath::Abs(On.Location.Z - OrderPoint.Z) < 150.f && !IsNarrowPlace(On.Location)
							&& !World->LineTraceSingleByChannel(Hit, Inside, On.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, Q))
						{
							OrderSlots[i] = On.Location;
							break;
						}
					}
				}
			}
			Callout(NearestOfSquad(OrderPoint), TEXT("Breaching!"), 4);
			UE_LOG(LogZS, Log, TEXT("Raid order: breach - going in"));
		}
		else if (BreachStage == 1 && (bAllThere || Now - BreachStageSince > 9.0))
		{
			// In: they hold what they have taken until told otherwise. (Anyone still on his way keeps coming.)
			SquadOrder = bAllThere ? EZSRaidOrder::Hold : EZSRaidOrder::MoveUp;
			GS->SquadOrder = SquadOrder;
			BreachStageSince = Now;
			UE_LOG(LogZS, Log, TEXT("Raid order: breach - in%s"), bAllThere ? TEXT("") : TEXT(" (not everyone made it to his place)"));
			if (!bContact)
			{
				Callout(NearestOfSquad(OrderPoint), TEXT("We're in. Clear."), 2);
			}
		}
	}
}

bool AZSGameMode_Raid::IsNarrowPlace(const FVector& Feet, float Reach) const
{
	// A doorway or a gap in a wall: something solid close on both sides. (The compound is built square to the
	// compass, so two pairs of traces find every door in it.)
	const UWorld* World = GetWorld();
	const FVector C = Feet + FVector(0.f, 0.f, 110.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidNarrow), false);
	auto Blocked = [&](const FVector& D)
	{
		FHitResult Hit;
		// (A wall, not the side of a dune.)
		return World->LineTraceSingleByChannel(Hit, C, C + D * Reach, ECC_Visibility, Q) && FMath::Abs(Hit.ImpactNormal.Z) < 0.4f;
	};
	return (Blocked(FVector::ForwardVector) && Blocked(-FVector::ForwardVector)) || (Blocked(FVector::RightVector) && Blocked(-FVector::RightVector));
}

bool AZSGameMode_Raid::InLeadersLine(const FVector& Point, FVector& OutSide, float& OutLateral) const
{
	// The leader is aiming or shooting, and that place is in front of his rifle.
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const UZSWeaponComponent* Weapon = Me ? Me->GetWeaponComponent() : nullptr;
	if (!Weapon || !(Weapon->IsADSHeld() || Weapon->IsTriggerHeld()))
	{
		return false;
	}
	FVector Aim = Me->GetControlRotation().Vector();
	Aim.Z = 0.f;
	Aim.Normalize();
	FVector To = Point - Me->GetActorLocation();
	To.Z = 0.f;
	const float Along = FVector::DotProduct(To, Aim);
	const FVector Lateral = To - Aim * Along;
	OutLateral = Lateral.Size();
	if (Along < 40.f || Along > 2200.f || OutLateral > 100.f)
	{
		return false;
	}
	OutSide = OutLateral > 5.f ? Lateral / OutLateral : FVector::CrossProduct(FVector::UpVector, Aim);
	return true;
}

bool AZSGameMode_Raid::MakeWay(const AZSRaidSoldier* Soldier, FVector& OutStep) const
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me || !Soldier)
	{
		return false;
	}
	FVector Side = FVector::ZeroVector;
	float Step = 0.f;
	float Lateral = 0.f;
	FVector To = Soldier->GetActorLocation() - Me->GetActorLocation();
	const float Climb = FMath::Abs(To.Z);
	To.Z = 0.f;
	const float D = To.Size();
	FHitResult Wall;
	FCollisionQueryParams WQ(SCENE_QUERY_STAT(ZSRaidMakeWaySee), false, Me);
	// In front of his rifle: only a man he could actually hit (same floor, nothing between), and a man working from
	// cover a way off is left in it.
	// (From where his rounds leave, to the man's chest or head: over a low wall counts, a floor between does not.)
	const FVector AimDir = Me->GetControlRotation().Vector();
	const FVector Muzzle = Me->GetAimRayStart(AimDir);
	auto OffLine = [&Muzzle, &AimDir](const FVector& P)
	{
		const FVector V = P - Muzzle;
		const float T = FVector::DotProduct(V, AimDir);
		return T <= 0.f ? 1.e6f : (V - AimDir * T).Size();
	};
	// (A leader on the terrace aiming level over a man in the yard is not aiming at him.)
	const bool bNearLine = FMath::Min(OffLine(Soldier->GetChestLocation()), OffLine(Soldier->GetEyeLocation())) < 215.f;
	if (bNearLine && InLeadersLine(Soldier->GetActorLocation(), Side, Lateral) && !(Soldier->IsInCover() && D > 500.f)
		&& (!GetWorld()->LineTraceSingleByChannel(Wall, Muzzle, Soldier->GetChestLocation(), ECC_Visibility, WQ)
			|| !GetWorld()->LineTraceSingleByChannel(Wall, Muzzle, Soldier->GetEyeLocation(), ECC_Visibility, WQ)))
	{
		Step = 200.f - Lateral;   // out of his line of fire
	}
	else
	{
		Lateral = 0.f;
		Side = FVector::ZeroVector;
		FVector Vel = Me->GetVelocity();
		Vel.Z = 0.f;
		if (D < 75.f && Climb < 160.f)
		{
			// Standing in the same place as him (they pass through each other): out of it, whichever way is his.
			Side = D > 5.f ? To / D : Soldier->GetActorRightVector();
			Step = 150.f;
		}
		else if (D < 150.f && Climb < 160.f && Vel.SizeSquared() > FMath::Square(90.f) && FVector::DotProduct(Vel.GetSafeNormal(), To / D) > 0.55f)
		{
			// In his way: he is walking into the man.
			const FVector Way = Vel.GetSafeNormal();
			const FVector Lat = To - Way * FVector::DotProduct(To, Way);
			Side = Lat.SizeSquared() > 25.f ? Lat.GetSafeNormal() : FVector::CrossProduct(FVector::UpVector, Way);
			Step = 180.f;
		}
	}
	if (Step <= 0.f)
	{
		return false;
	}
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	const FVector Feet = Soldier->GetFeetLocation();
	for (const float Sign : { 1.f, -1.f })
	{
		// (The other side is further: across the line and out of it.)
		const FVector Want = Feet + Side * (Sign > 0.f ? Step : -(Step + 2.f * Lateral));
		FNavLocation On;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidMakeWay), false, Soldier);
		if (Nav && Nav->ProjectPointToNavigation(Want, On, FVector(60.f, 60.f, 150.f))
			&& !GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0.f, 0.f, 100.f), On.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, Q))
		{
			OutStep = On.Location;
			return true;
		}
	}
	return false;
}
