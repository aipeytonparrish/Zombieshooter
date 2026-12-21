// The way out: Mule comes back to the extraction point, a patrol comes in off the desert to cut the team off, and the
// team gets in the truck. (Part of AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTruck.h"
#include "Player/ZSPlayerCharacter.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSRaid"

static TAutoConsoleVariable<int32> CVarRaidExfilPatrol(TEXT("zs.Raid.ExfilPatrol"), 8,
	TEXT("Men in the patrol that comes in off the desert when the team calls DELTA (two groups; 0 = none)."));

void AZSGameMode_Raid::SpawnPursuit(const FVector& PlayerAt)
{
	const int32 Want = FMath::Clamp(CVarRaidExfilPatrol.GetValueOnGameThread(), 0, 16);
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (Want <= 0 || !Me || !Nav)
	{
		return;
	}
	// Places a patrol could be coming from: north of the way out, south of it, beyond the extraction point, and
	// round the north-east corner of the wall. The two he cannot see from where he is, furthest first choice.
	static const FVector2D Spots[] = { FVector2D(3500.f, 17000.f), FVector2D(-13000.f, 11500.f), FVector2D(1500.f, 26500.f), FVector2D(7000.f, 9000.f) };
	struct FPick { FVector At; bool bUnseen; float Dist; };
	TArray<FPick> Picks;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidPursuit), false, Me);
	for (const FVector2D& Spot : Spots)
	{
		FNavLocation On;
		if (!Nav->ProjectPointToNavigation(FVector(Spot.X, Spot.Y, AZSRaidTerrain::HeightAt(Spot.X, Spot.Y)), On, FVector(400.f, 400.f, 600.f)))
		{
			continue;
		}
		FHitResult Hit;
		const float Dist = FVector::Dist2D(On.Location, PlayerAt);
		const bool bUnseen = GetWorld()->LineTraceSingleByChannel(Hit, PlayerAt + FVector(0.f, 0.f, 60.f), On.Location + FVector(0.f, 0.f, 150.f), ECC_Visibility, Q);
		if (Dist > 6000.f)
		{
			Picks.Add({ On.Location, bUnseen, Dist });
		}
	}
	Picks.Sort([](const FPick& A, const FPick& B) { return A.bUnseen != B.bUnseen ? A.bUnseen : (A.bUnseen ? A.Dist < B.Dist : A.Dist > B.Dist); });
	const int32 Groups = FMath::Min(Picks.Num(), 2);
	if (Groups == 0)
	{
		UE_LOG(LogZS, Warning, TEXT("Raid: nowhere to bring the patrol in from."));
		return;
	}
	const FName Rifles[] = { TEXT("AR_AKS74"), TEXT("AR_AKS74T"), TEXT("AR_RD704") };
	int32 Made = 0;
	for (int32 g = 0; g < Groups; ++g)
	{
		const int32 Men = Want / Groups + (g < Want % Groups ? 1 : 0);
		const FVector To = (PlayerAt - Picks[g].At).GetSafeNormal2D();
		const FVector Across = FVector::CrossProduct(FVector::UpVector, To);
		for (int32 i = 0; i < Men; ++i)
		{
			// A loose line abreast, a few metres between men.
			FVector At = Picks[g].At + Across * ((i - (Men - 1) * 0.5f) * 320.f) - To * (i % 2 == 0 ? 0.f : 260.f);
			FNavLocation On;
			if (Nav->ProjectPointToNavigation(At, On, FVector(300.f, 300.f, 600.f)))
			{
				At = On.Location;
			}
			if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Hostile, At + FVector(0.f, 0.f, 50.f), To.Rotation().Yaw, 1 + (Made % 3), Rifles[Made % UE_ARRAY_COUNT(Rifles)], LOCTEXT("Patrol", "Patrol")))
			{
				S->SetHunter(true);
				S->AlertTo(PlayerAt, Me);
				Pursuit.Add(S);
				++Made;
				if (AZSGameState_Raid* TallyGS = GetGameState<AZSGameState_Raid>())
				{
					++TallyGS->Tally.PatrolTotal;
				}
			}
		}
		UE_LOG(LogZS, Log, TEXT("Raid: a patrol group of %d at %s, %.0f m from you, %s."), Men, *Picks[g].At.ToCompactString(), Picks[g].Dist / 100.f, Picks[g].bUnseen ? TEXT("out of sight") : TEXT("IN SIGHT"));
	}
}

void AZSGameMode_Raid::TickExfil(float DeltaSeconds, AZSPlayerCharacter* Me, bool bAlive)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || !Me)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation();
	const FVector2D X = ZSRaidLayout::Extraction;

	// ---- DELTA: clear of the wall. Mule rolls, and so does a patrol. ----
	if (ExfilStage == 0 && (FMath::Abs(P.X) > ZSRaidLayout::CompoundHalfX + 300.f || FMath::Abs(P.Y) > ZSRaidLayout::CompoundHalfY + 300.f))
	{
		ExfilStage = 1;
		ExfilStageTime = Now;
		ExfilBeat = 0;
		CodeWord(TEXT("DELTA"), TEXT("moving to extraction"));
		Radio(TEXT("KESTREL ONE"), TEXT("Anchor, Kestrel. DELTA. Coming out."));
		if (!Truck)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Truck = GetWorld()->SpawnActor<AZSRaidTruck>(AZSRaidTruck::StaticClass(), FTransform(FVector(X.X - 32000.f, X.Y + 1000.f, 0.f)), Params);
		}
		if (Truck)
		{
			// Up from the south, and it stops on the point with its nose to the north.
			Truck->SetYieldTo(Me);
			Truck->StartRun({ X + FVector2D(-32000.f, 1000.f), X + FVector2D(-22000.f, 2500.f), X + FVector2D(-11000.f, 1200.f), X + FVector2D(-3500.f, 300.f), X + FVector2D(0.f, 240.f) }, 1500.f, true);
		}
		SpawnPursuit(P);
	}
	if (ExfilStage == 0)
	{
		return;
	}
	const float Since = float(Now - ExfilStageTime);

	// ---- The patrol is told where the team is as long as anyone can see it running ----
	if (ExfilStage <= 2 && Now >= NextHuntUpdate)
	{
		NextHuntUpdate = Now + 4.0;
		for (AZSRaidSoldier* S : Pursuit)
		{
			if (S && S->IsFit() && !S->SeesTarget())
			{
				S->AlertTo(P, Me);
			}
		}
	}

	if (ExfilStage == 1)
	{
		if (ExfilBeat == 0 && Since > 3.5f)
		{
			ExfilBeat = 1;
			// (The time said is the timer's: it read 20 while Mule said thirty.)
			const int32 Eta = Truck ? FMath::Max(5, FMath::CeilToInt32((Truck->GetDistanceLeft() / 1500.f + 1.5f) / 5.f) * 5) : 0;
			Radio(TEXT("MULE"), Truck ? FString::Printf(TEXT("Mule is rolling. %d seconds to the point."), Eta) : FString(TEXT("Mule is at the point.")));
		}
		if (ExfilBeat == 1 && Since > 9.f)
		{
			ExfilBeat = 2;
			if (Pursuit.Num() > 0)
			{
				Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. Foot patrol inbound off the desert, moving to cut you off. Keep moving."));
			}
		}
		GS->MuleEta = Truck ? Truck->GetDistanceLeft() / 1500.f + 1.5f : 0.f;
		if (!Truck || Truck->IsStopped())
		{
			ExfilStage = 2;
			ExfilStageTime = Now;
			GS->bMuleWaiting = true;
			GS->MuleEta = 0.f;
			SetObjective(LOCTEXT("ObjBoard", "Get aboard Mule"), LOCTEXT("LblMule", "MULE"), GS->ObjectivePoint);
			GS->PrevObjective = FText::GetEmpty();   // (the team is not at the point yet: Mule got there first, nothing is done)
			Radio(TEXT("MULE"), TEXT("Mule is on the point. Move it, Kestrel!"));
			UE_LOG(LogZS, Log, TEXT("Raid: Mule is at the extraction point (%.0f s after DELTA)."), Since);
		}
		return;
	}

	if (ExfilStage == 2)
	{
		// At the truck: a moment to get the team aboard, then it goes.
		const FVector TruckAt = Truck ? Truck->GetActorLocation() : AZSRaidTerrain::OnGround(X);
		// (Just over the roof, not on the hull: 80 cm up, a review saw it float well clear of the M1134.)
		GS->ObjectivePoint = TruckAt + FVector(0.f, 0.f, Truck ? Truck->GetSize().Z + 30.f : 190.f);
		const bool bAt = bAlive && FVector::Dist2D(P, TruckAt) < 560.f && FMath::Abs(P.Z - TruckAt.Z) < 300.f;
		if (bAt && BoardHeld <= 0.f && SquadOrder != EZSRaidOrder::Follow)
		{
			GiveOrder(EZSRaidOrder::Follow);   // (nobody is left holding a corner)
		}
		BoardHeld = bAt ? BoardHeld + DeltaSeconds : FMath::Max(0.f, BoardHeld - DeltaSeconds * 2.f);
		GS->ConfirmProgress = FMath::Clamp(BoardHeld / 1.8f, 0.f, 1.f);
		GS->ProgressLabel = TEXT("MOUNTING UP");
		if (GS->ConfirmProgress < 1.f)
		{
			return;
		}
		// ---- In, and away ----
		ExfilStage = 3;
		ExfilStageTime = Now;
		GS->ConfirmProgress = 0.f;
		GS->bObjectivePoint = false;
		GS->OutroTime = Now;
		Me->SetCanBeDamaged(false);
		APlayerController* PC = Cast<APlayerController>(Me->GetController());
		if (PC)
		{
			Me->DisableInput(PC);
		}
		if (UZSWeaponComponent* W = Me->GetWeaponComponent())
		{
			W->SetTriggerHeld(false);
			W->SetADSHeld(false);
		}
		int32 Home = 0;
		Boarding.Reset();
		BoardingSeat.Reset();
		bOutroRolling = false;
		AllAboardAt = -1.f;
		if (Truck)
		{
			Truck->Seat(Me, 2);
			// (A review: "All four of us, coming home" over an empty vehicle - the team was put inside the hull, out of
			// sight, the moment One got there. Now they file up to the back of it in front of the camera first, a man
			// at a time, and Mule pulls away once the last is in.)
			const FVector Fwd = Truck->GetActorForwardVector().GetSafeNormal2D();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Fwd);
			const FVector Rear = TruckAt - Fwd * (Truck->GetSize().X * 0.5f + 150.f);
			int32 SeatIndex = 0;
			for (AZSRaidSoldier* S : Squad)
			{
				if (S && S->IsDown())
				{
					S->GetUp(0.25f);   // (a wounded man is carried to the truck: nobody is left lying out there)
				}
				if (S && S->IsFit())
				{
					S->SetCanBeDamaged(false);
					S->StandDown();
					S->SetRiding(true);
					// (Each in his own lane: in one lane the last man walked into the back of the one before and stood.)
					const FVector2D At2D = FVector2D(Rear - Fwd * (100.f * SeatIndex) + Side * (SeatIndex - 1) * 70.f);
					const float Half = S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
					S->SetActorLocationAndRotation(FVector(At2D.X, At2D.Y, AZSRaidTerrain::HeightAt(At2D.X, At2D.Y) + Half + 4.f), Fwd.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
					Boarding.Add(S);
					BoardingSeat.Add(SeatIndex == 2 ? 3 : SeatIndex);
					++SeatIndex;
					++Home;
				}
			}
			const FVector2D Stop(TruckAt.X, TruckAt.Y);
			const FVector2D Nose(Truck->GetActorForwardVector().GetSafeNormal2D());
			OutroRun = { Stop, Stop + Nose * 650.f, Stop + FVector2D(1700.f, 800.f), Stop + FVector2D(2300.f, 2000.f), Stop + FVector2D(1200.f, 3600.f), Stop + FVector2D(-2500.f, 4300.f),
				Stop + FVector2D(-12000.f, 4200.f), Stop + FVector2D(-30000.f, 3000.f) };
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (!IntroCam)
			{
				IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Truck->GetActorTransform(), Params);
			}
			if (IntroCam && PC)
			{
				IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
				OutroCamAt = TruckAt + Truck->GetActorForwardVector() * -620.f + Truck->GetActorRightVector() * -560.f;
				OutroCamAt.Z = AZSRaidTerrain::HeightAt(OutroCamAt.X, OutroCamAt.Y) + 90.f;
				UpdateOutroCamera();
				PC->SetViewTarget(IntroCam);
				if (PC->PlayerCameraManager)
				{
					PC->PlayerCameraManager->SetGameCameraCutThisFrame();
				}
			}
		}
		CodeWord(TEXT("EMBER"), TEXT("extracted"));
		Radio(TEXT("KESTREL ONE"), Home >= Squad.Num() ? TEXT("Anchor, Kestrel. EMBER. All four of us, coming home.") : (Home > 0 ? TEXT("Anchor, Kestrel. EMBER. We are coming home short.") : TEXT("Anchor, Kestrel One. EMBER. I am the only one coming home.")));
		UE_LOG(LogZS, Log, TEXT("Raid: aboard with %d of %d of the squad; Mule is leaving."), Home, Squad.Num());
		return;
	}

	// ---- Stage 3: the team filing aboard, the truck going away over the dunes, then the debrief ----
	UpdateOutroCamera();
	// (3 s left the last two a metre short of the hull in most runs - they went in from there: 3.6, a little brisker.)
	const float BoardBeat = Boarding.Num() > 0 ? 3.6f : 0.f;
	if (Truck)
	{
		const FVector Fwd = Truck->GetActorForwardVector().GetSafeNormal2D();
		// (Up to the back of the hull - its collision stops him there - and he is aboard.)
		const float RearLine = FVector::DotProduct(Truck->GetActorLocation(), Fwd) - Truck->GetSize().X * 0.5f - 45.f;
		for (int32 i = 0; i < Boarding.Num(); ++i)
		{
			AZSRaidSoldier* S = Boarding[i].Get();
			if (!S)
			{
				continue;
			}
			// A walk up to the back of the hull; through it, he is aboard.
			// (One after another, half a second apart: all at once, one man's chest went into the back of the man ahead.)
			const float Start = 0.5f * i;
			if (Since < Start)
			{
				continue;
			}
			// (Or stopped against something - the ramp's hinge, the man ahead - for want of a step: he is in.)
			const bool bBlocked = Since > Start + 0.8f && S->GetVelocity().Size2D() < 25.f;
			if (Since < BoardBeat && !bBlocked && FVector::DotProduct(S->GetActorLocation(), Fwd) < RearLine)
			{
				S->AddMovementInput(Fwd, 0.95f);
				continue;
			}
			UE_LOG(LogZS, Log, TEXT("Raid outro: %s aboard %.1f s in, %.0f cm short of the hull."), *S->CallSign.ToString(), Since,
				FMath::Max(0.f, RearLine - FVector::DotProduct(S->GetActorLocation(), Fwd)));
			Truck->Seat(S, BoardingSeat[i]);
			Boarding[i] = nullptr;
		}
		bool bAnyOut = false;
		for (const TWeakObjectPtr<AZSRaidSoldier>& B : Boarding)
		{
			bAnyOut |= B.IsValid();
		}
		if (!bAnyOut && AllAboardAt < 0.f)
		{
			AllAboardAt = Since;
		}
		// (Rolls once the last man is in - a beat after - or when the time is up.)
		if (!bOutroRolling && (Since >= BoardBeat || (AllAboardAt >= 0.f && Since >= AllAboardAt + 0.6f)) && OutroRun.Num() >= 2)
		{
			bOutroRolling = true;
			Truck->StartRun(OutroRun, 1500.f, false);
		}
	}
	if (ExfilBeat < 10 && Since > 3.3f + BoardBeat * 0.5f)
	{
		ExfilBeat = 10;
		Radio(TEXT("ANCHOR"), TEXT("Copy EMBER. Good work, Kestrel. Come home."));
	}
	if (Since > 5.5f + BoardBeat)
	{
		GS->EndReason = LOCTEXT("WinReason", "The Broker is confirmed down and Kestrel is out.");
		SetPhase(EZSRaidPhase::Success);
	}
}

void AZSGameMode_Raid::UpdateOutroCamera()
{
	if (!IntroCam || !Truck)
	{
		return;
	}
	// From the sand beside where it stood: it pulls away and the camera follows it round.
	const float Time = GetWorld()->GetTimeSeconds();
	FVector Look = Truck->GetActorLocation() + FVector(0.f, 0.f, 100.f);
	if (Boarding.Num() > 0)
	{
		// (First on the back of the hull, where the team files aboard - framed on the middle of it, they were off the
		// edge of the picture - then round with it as it pulls away.)
		const FVector Fwd = Truck->GetActorForwardVector().GetSafeNormal2D();
		const FVector RearAt = Truck->GetActorLocation() - Fwd * (Truck->GetSize().X * 0.5f + 160.f) + FVector(0.f, 0.f, 70.f);
		Look = FMath::Lerp(RearAt, Look, FMath::SmoothStep(2.2f, 3.8f, float(Time - ExfilStageTime)));
	}
	FRotator Rot = (Look - OutroCamAt).Rotation();
	Rot.Pitch += 0.25f * FMath::Sin(Time * 1.7f);
	Rot.Yaw += 0.3f * FMath::Sin(Time * 1.1f + 2.f);
	IntroCam->SetActorLocationAndRotation(OutroCamAt, Rot);
	IntroCam->GetCameraComponent()->SetFieldOfView(46.f);
}

#undef LOCTEXT_NAMESPACE
