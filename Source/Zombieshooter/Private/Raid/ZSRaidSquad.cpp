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
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarRaidSquadSpacing(TEXT("zs.Raid.SquadSpacing"), 1.f,
	TEXT("Raid: how spread out the squad moves (1 = as designed; 0.7 = tight; 1.5 = loose)."));

void AZSGameMode_Raid::TickSquad(float DeltaSeconds)
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	UWorld* World = GetWorld();
	if (!Me || Squad.Num() == 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const FVector Lead = Me->GetActorLocation();
	const FVector LeadFeet = Lead - FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector Vel = Me->GetVelocity();
	const float Speed = Vel.Size2D();

	// The team's heading is the way the leader is walking, not the way he is looking: the formation does not swing
	// round him every time he turns his head. Standing still, it keeps the last one.
	if (!bSquadHeadingSet)
	{
		SquadHeading = Me->GetActorRotation().Yaw;
		bSquadHeadingSet = true;
	}
	if (Speed > 120.f)
	{
		SquadHeading = FMath::RInterpTo(FRotator(0.f, SquadHeading, 0.f), FRotator(0.f, Vel.Rotation().Yaw, 0.f), DeltaSeconds, 2.5f).Yaw;
		SquadStillSince = Now;
	}
	bSquadLeaderStill = Now - SquadStillSince > 2.5;
	bSquadLeaderCrouched = Me->bIsCrouched;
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
	const bool bInside = FMath::Abs(Lead.X) < ZSRaidLayout::CompoundHalfX + 300.f && FMath::Abs(Lead.Y) < ZSRaidLayout::CompoundHalfY + 300.f;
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
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	const FRotator Heading(0.f, SquadHeading, 0.f);
	SquadSlots.SetNum(Squad.Num());
	SquadSlotYaw.SetNum(Squad.Num());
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
		const FVector2D Off = (bSquadFile ? File[P] : Wedge[P] * Spacing);
		// Stopped, each man covers his own arc: left man left, right man right, the last man the way they came.
		SquadSlotYaw[i] = SquadHeading + (P == 2 ? 180.f : (Off.Y < 0.f ? -65.f : 65.f));
		FVector Want = LeadFeet + Heading.RotateVector(FVector(Off.X, Off.Y, 0.f));
		bool bOk = false;
		for (int32 Try = 0; Try < 3 && !bOk; ++Try)
		{
			if (Try == 1)
			{
				// No room there (a wall, a drop): straight behind the leader instead, one after another.
				Want = LeadFeet + Heading.RotateVector(FVector(-150.f * (P + 1), 0.f, 0.f));
			}
			else if (Try == 2)
			{
				Want = LeadFeet + Heading.RotateVector(FVector(120.f * (P + 1), (P % 2 ? 90.f : -90.f), 0.f));   // backed into a corner: beside him
			}
			FNavLocation On;
			if (!Nav || !Nav->ProjectPointToNavigation(Want, On, FVector(120.f, 120.f, 160.f)))
			{
				continue;
			}
			// Not on the other side of a wall from him, and on his level.
			if (FMath::Abs(On.Location.Z - LeadFeet.Z) > 150.f)
			{
				continue;
			}
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidSlot), false, Me);
			if (World->LineTraceSingleByChannel(Hit, Lead, On.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, Q))
			{
				continue;
			}
			SquadSlots[i] = On.Location;
			bOk = true;
		}
		if (!bOk)
		{
			SquadSlots[i] = LeadFeet + Heading.RotateVector(FVector(-140.f * (P + 1), 0.f, 0.f));
		}
	}

	// When the shooting has stopped for a while, somebody says so.
	for (const AZSRaidSoldier* S : Squad)
	{
		if (IsValid(S) && S->IsFit() && S->HasTargetInSight())
		{
			LastFightTime = Now;
			bCalledClear = false;
		}
	}
	if (!bCalledClear && Now - LastFightTime > 7.0 && !IsMissionOver())
	{
		static const TCHAR* Lines[] = { TEXT("Clear."), TEXT("No movement."), TEXT("We're clear, One."), TEXT("Clear here.") };
		if (Callout(NearestOfSquad(Lead), Lines[FMath::RandRange(0, 3)], 1))
		{
			bCalledClear = true;
		}
	}

#if !UE_BUILD_SHIPPING
	// Tests: how well the team keeps together, and how often a partner is standing in the leader's line of fire.
	if (!IsMissionOver() && bMissionStarted && !bMissionOff)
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

bool AZSGameMode_Raid::GetSquadSlot(const AZSRaidSoldier* Soldier, FVector& OutSlot, float& OutFaceYaw) const
{
	const int32 i = Squad.IndexOfByKey(Soldier);
	if (!SquadSlots.IsValidIndex(i) || SquadSlots[i].IsZero())
	{
		return false;
	}
	OutSlot = SquadSlots[i];
	OutFaceYaw = SquadSlotYaw[i];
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
	return FString::Printf(TEXT("%s, %d metres%s"), Side, Metres, To.Z > 250.f ? TEXT(", up high") : TEXT(""));
}

bool AZSGameMode_Raid::Callout(const AZSRaidSoldier* Speaker, const FString& Line, int32 Priority)
{
	// One voice at a time: a line is not talked over unless what comes next matters more.
	const double Now = GetWorld()->GetTimeSeconds();
	if (!IsValid(Speaker) || !Speaker->IsFit() || IsMissionOver())
	{
		return false;
	}
	if (Now - LastCalloutTime < (Priority > LastCalloutPriority ? 0.8 : 3.2))
	{
		return false;
	}
	LastCalloutTime = Now;
	LastCalloutPriority = Priority;
	Radio(Upper(Speaker), Line);
	return true;
}

void AZSGameMode_Raid::CalloutContact(const AZSRaidSoldier* Spotter, const AActor* Enemy, const FVector& Where)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastContactCallout < 6.0)
	{
		return;   // (not every man he sees: the first of a group)
	}
	// How many of them are about there.
	int32 Count = 0;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		Count += S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Where) < FMath::Square(900.f) ? 1 : 0;
	}
	const TCHAR* Many = Count >= 4 ? TEXT("Contact, several of them, ") : (Count == 3 ? TEXT("Three, ") : (Count == 2 ? TEXT("Two, ") : TEXT("Contact ")));
	if (Callout(Spotter, FString(Many) + DescribeBearing(Where) + TEXT("."), 2))
	{
		LastContactCallout = Now;
	}
	bCalledClear = false;
	LastFightTime = Now;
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
			Callout(Mate, FString::Printf(TEXT("%s is down! Man down!"), *Soldier->CallSign.ToString()), 3);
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
