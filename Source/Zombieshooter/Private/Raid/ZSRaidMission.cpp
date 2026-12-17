// Operation Ember Tide, start to finish: who is on the ground, what the team is doing now, and how it ends.
// (Part of AZSGameMode_Raid; the fighters themselves are in ZSRaidSoldier.cpp.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCompound.h"
#include "Core/ZSLevelCatalog.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSPlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Movement/ZSMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSRaid"

namespace
{
	const TCHAR* PhaseName(EZSRaidPhase P)
	{
		switch (P)
		{
		case EZSRaidPhase::Approach: return TEXT("approach");
		case EZSRaidPhase::Assault: return TEXT("assault");
		case EZSRaidPhase::Confirm: return TEXT("confirm");
		case EZSRaidPhase::Exfil: return TEXT("exfil");
		case EZSRaidPhase::Success: return TEXT("success");
		default: return TEXT("failed");
		}
	}
}

void AZSGameMode_Raid::StartMission()
{
	bMissionStarted = true;
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me)
	{
		return;
	}
	GS->MissionTime = 0.f;
	// (Tests of one thing at a time want an empty desert.)
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty")))
	{
		bMissionOff = true;
		GS->Objective = FText::GetEmpty();
		UE_LOG(LogZS, Log, TEXT("Raid: empty desert (no garrison, no squad, no mission)."));
		return;
	}

	// ---- The Sarab Network's men: 35 at their posts, and the Broker in his room ----
	const TArray<FZSRaidPost>& Posts = AZSRaidCompound::GuardPosts();
	const FName Rifles[] = { TEXT("AR_RD704"), TEXT("AR_RD704"), TEXT("AR_MK47") };
	for (int32 i = 0; i < Posts.Num(); ++i)
	{
		const FZSRaidPost& P = Posts[i];
		if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Hostile, P.Where, P.Yaw, 1 + (i % 3), Rifles[i % UE_ARRAY_COUNT(Rifles)],
			P.bInner ? LOCTEXT("Bodyguard", "Bodyguard") : LOCTEXT("Guard", "Guard")))
		{
			S->SetGuardPost(S->GetFeetLocation(), P.Yaw);
		}
	}
	const FVector BrokerAt = AZSRaidCompound::BrokerSpot();
	Broker = SpawnSoldier(EZSRaidTeam::Hostile, BrokerAt, 180.f, 2, TEXT("PST_P9"), LOCTEXT("Broker", "The Broker"), true);
	if (Broker)
	{
		Broker->SetGuardPost(Broker->GetFeetLocation(), 180.f);
	}
	GS->GuardsTotal = CountFit(EZSRaidTeam::Hostile);

	// ---- Kestrel: three partners round the team leader ----
	struct FMate { const TCHAR* Name; int32 Body; FName Gun; FVector2D Offset; };
	const FMate Mates[] = { { TEXT("Mako"), 4, TEXT("AR_M4"), FVector2D(210.f, -230.f) }, { TEXT("Brick"), 0, TEXT("AR_M4A1"), FVector2D(-150.f, 210.f) },
		{ TEXT("Doc"), 4, TEXT("AR_M4"), FVector2D(-310.f, -130.f) } };
	const FRotator Facing(0.f, Me->GetActorRotation().Yaw, 0.f);
	for (const FMate& M : Mates)
	{
		const FVector At = Me->GetActorLocation() + Facing.RotateVector(FVector(M.Offset.X, M.Offset.Y, 0.f));
		if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y) + 50.f), Facing.Yaw, M.Body, M.Gun, FText::FromString(M.Name)))
		{
			S->SetFollow(Me, M.Offset);
			Squad.Add(S);
		}
	}
	GS->SquadTotal = Squad.Num();
	UE_LOG(LogZS, Log, TEXT("Raid: %d of the Sarab Network in the compound (the Broker %s); Kestrel is %d and you."), GS->GuardsTotal, Broker ? TEXT("in his room") : TEXT("MISSING"), Squad.Num());

	SetPhase(EZSRaidPhase::Approach);
	Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. The Broker is in the main house. You are clear to move."));
	CodeWord(TEXT("AMBER"), TEXT("dismounted"));
}

void AZSGameMode_Raid::SetPhase(EZSRaidPhase NewPhase)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	GS->Phase = NewPhase;
	GS->bObjectivePoint = true;
	switch (NewPhase)
	{
	case EZSRaidPhase::Approach:
		GS->Objective = LOCTEXT("ObjApproach", "Move up on the compound");
		GS->ObjectiveLabel = LOCTEXT("LblGate", "GATE");
		GS->ObjectivePoint = AZSRaidTerrain::OnGround(ZSRaidLayout::Gate, 150.f);
		break;
	case EZSRaidPhase::Assault:
		GS->Objective = LOCTEXT("ObjAssault", "Find the Broker and take him down");
		GS->ObjectiveLabel = LOCTEXT("LblHouse", "MAIN HOUSE");
		GS->ObjectivePoint = FVector(1050.f, 500.f, 200.f);
		break;
	case EZSRaidPhase::Confirm:
		GS->Objective = LOCTEXT("ObjConfirm", "Confirm the Broker is down");
		GS->ObjectiveLabel = LOCTEXT("LblBroker", "THE BROKER");
		GS->ObjectivePoint = GetBrokerLocation() + FVector(0.f, 0.f, 60.f);
		break;
	case EZSRaidPhase::Exfil:
		GS->Objective = LOCTEXT("ObjExfil", "Get the team to the extraction point");
		GS->ObjectiveLabel = LOCTEXT("LblExfil", "EXTRACTION");
		GS->ObjectivePoint = AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction, 150.f);
		break;
	default:
		GS->Objective = FText::GetEmpty();
		GS->bObjectivePoint = false;
		GS->EndTime = GetWorld()->GetTimeSeconds();
		break;
	}
	UE_LOG(LogZS, Log, TEXT("Raid phase: %s (%.0f s in; %d of %d guards down; squad %d of %d up)"), PhaseName(NewPhase), GS->MissionTime, GS->GuardsDown, GS->GuardsTotal,
		GS->SquadUp, GS->SquadTotal);
}

void AZSGameMode_Raid::Radio(const TCHAR* Who, const FString& Line)
{
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->RadioWho = Who;
		GS->RadioLine = Line;
		GS->RadioTime = GetWorld()->GetTimeSeconds();
	}
	UE_LOG(LogZS, Log, TEXT("Raid radio: %s: %s"), Who, *Line);
}

void AZSGameMode_Raid::CodeWord(const TCHAR* Word, const TCHAR* Meaning)
{
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->CodeWord = Word;
		GS->CodeWordMeaning = Meaning;
		GS->CodeWordTime = GetWorld()->GetTimeSeconds();
	}
	UE_LOG(LogZS, Log, TEXT("Raid code word: %s (%s)"), Word, Meaning);
}

FVector AZSGameMode_Raid::GetBrokerLocation() const
{
	if (!Broker)
	{
		return AZSRaidCompound::BrokerSpot();
	}
	// (A dead man is a ragdoll: the body is where its hips are, not where he was standing.)
	if (!Broker->IsAlive() && Broker->GetMesh())
	{
		return Broker->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	}
	return Broker->GetActorLocation();
}

bool AZSGameMode_Raid::IsMissionOver() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return GS && (GS->Phase == EZSRaidPhase::Success || GS->Phase == EZSRaidPhase::Failed);
}

bool AZSGameMode_Raid::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	if (bMissionOff)
	{
		return false;   // the empty desert: the sandbox's respawn
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (GS && !IsMissionOver())
	{
		GS->EndReason = LOCTEXT("FailDead", "Kestrel One is down. The team pulled out without the Broker.");
		if (GS->Phase == EZSRaidPhase::Exfil)
		{
			GS->EndReason = LOCTEXT("FailDeadExfil", "Kestrel One went down on the way out. The Broker is confirmed; the team carried their leader home.");
		}
		SetPhase(EZSRaidPhase::Failed);
		Radio(TEXT("MAKO"), TEXT("Anchor, Kestrel Two. Kestrel One is down. I say again, One is down."));
	}
	return true;   // no respawn: this is the end of the mission
}

void AZSGameMode_Raid::TickMission(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me)
	{
		return;
	}
	if (!bMissionStarted)
	{
		if (GetWorld()->GetTimeSeconds() > 0.4f)
		{
			StartMission();
		}
		return;
	}
	if (bMissionOff)
	{
		return;
	}
	GS->GuardsDown = GS->GuardsTotal - CountFit(EZSRaidTeam::Hostile);
	GS->SquadUp = CountFit(EZSRaidTeam::Seal);
	const FVector P = Me->GetActorLocation();
	const bool bAlive = Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead();

	// The Broker going down is what the whole thing turns on, whenever it happens.
	if (!GS->bBrokerDown && Broker && !Broker->IsAlive())
	{
		GS->bBrokerDown = true;
		if (GS->Phase == EZSRaidPhase::Approach || GS->Phase == EZSRaidPhase::Assault)
		{
			SetPhase(EZSRaidPhase::Confirm);
			Radio(TEXT("MAKO"), TEXT("That's him. Broker is down. Get eyes on and confirm."));
		}
	}

	switch (GS->Phase)
	{
	case EZSRaidPhase::Approach:
	{
		const float ToGate = FVector2D::Distance(FVector2D(P), ZSRaidLayout::Gate);
		if (!bCalledBrass && ToGate < 6500.f)
		{
			bCalledBrass = true;
			CodeWord(TEXT("BRASS"), TEXT("at the wall"));
			Radio(TEXT("KESTREL ONE"), TEXT("Anchor, Kestrel. BRASS."));
		}
		if (FMath::Abs(P.X) < ZSRaidLayout::CompoundHalfX + 40.f && FMath::Abs(P.Y) < ZSRaidLayout::CompoundHalfY + 40.f)
		{
			SetPhase(EZSRaidPhase::Assault);
			CodeWord(TEXT("COPPER"), TEXT("inside the wall"));
			Radio(TEXT("KESTREL ONE"), TEXT("Anchor, Kestrel. COPPER. Moving on the main house."));
		}
		break;
	}
	case EZSRaidPhase::Confirm:
	{
		// Stand over him for a moment: the face against the picture you were given.
		const FVector Body = GetBrokerLocation();
		GS->ObjectivePoint = Body + FVector(0.f, 0.f, 60.f);
		const bool bOver = bAlive && FVector::Dist2D(P, Body) < 240.f && FMath::Abs(P.Z - Body.Z) < 220.f;
		ConfirmHeld = bOver ? ConfirmHeld + DeltaSeconds : FMath::Max(0.f, ConfirmHeld - DeltaSeconds * 2.f);
		GS->ConfirmProgress = FMath::Clamp(ConfirmHeld / 1.6f, 0.f, 1.f);
		if (GS->ConfirmProgress >= 1.f)
		{
			GS->bConfirmed = true;
			GS->ConfirmProgress = 0.f;
			SetPhase(EZSRaidPhase::Exfil);
			CodeWord(TEXT("JACKPOT"), TEXT("the Broker is confirmed"));
			Radio(TEXT("ANCHOR"), TEXT("Copy JACKPOT. Mule is rolling to the extraction point. Get out of there, Kestrel."));
		}
		break;
	}
	case EZSRaidPhase::Exfil:
	{
		if (!bCalledDelta && (FMath::Abs(P.X) > ZSRaidLayout::CompoundHalfX + 300.f || FMath::Abs(P.Y) > ZSRaidLayout::CompoundHalfY + 300.f))
		{
			bCalledDelta = true;
			CodeWord(TEXT("DELTA"), TEXT("moving to extraction"));
			Radio(TEXT("KESTREL ONE"), TEXT("Anchor, Kestrel. DELTA. Coming out."));
		}
		if (bAlive && FVector2D::Distance(FVector2D(P), ZSRaidLayout::Extraction) < 700.f)
		{
			GS->EndReason = LOCTEXT("WinReason", "The Broker is confirmed down and Kestrel is out.");
			SetPhase(EZSRaidPhase::Success);
			CodeWord(TEXT("EMBER"), TEXT("extracted"));
			Radio(TEXT("ANCHOR"), TEXT("Copy EMBER. Good work, Kestrel. Come home."));
			// Nothing more can happen to him.
			Me->SetCanBeDamaged(false);
			if (APlayerController* PC = Cast<APlayerController>(Me->GetController()))
			{
				Me->DisableInput(PC);
			}
			if (UZSWeaponComponent* W = Me->GetWeaponComponent())
			{
				W->SetTriggerHeld(false);
				W->SetADSHeld(false);
			}
		}
		break;
	}
	case EZSRaidPhase::Success:
	case EZSRaidPhase::Failed:
	{
		// The end screen: back to the bunker, or again.
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (PC && GetWorld()->GetTimeSeconds() - GS->EndTime > 2.5f && !bLeaving)
		{
			if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
			{
				bLeaving = true;
				const FString Bunker = ZSLevelCatalog::BunkerURL();
				if (FPackageName::DoesPackageExist(Bunker))
				{
					UGameplayStatics::OpenLevel(this, FName(*Bunker));
				}
				else
				{
					GetWorld()->ServerTravel(TEXT("?Restart"), false);
				}
			}
			else if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))
			{
				bLeaving = true;
				GetWorld()->ServerTravel(TEXT("?Restart"), false);
			}
		}
		break;
	}
	default:
		break;
	}
}

// ---- The test bot ------------------------------------------------------------------------------------------------

void AZSGameMode_Raid::TickBot(float DeltaSeconds)
{
#if !UE_BUILD_SHIPPING
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AZSPlayerCharacter* Char = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	UZSWeaponComponent* Weapons = Char ? Char->GetWeaponComponent() : nullptr;
	if (!Weapons)
	{
		return;
	}
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const bool bMission = BotMode == 2 && GS && bMissionStarted && !bMissionOff;
	UZSMovementComponent* Move = Char->GetZSMovement();
	const double Now = GetWorld()->GetTimeSeconds();
	if ((Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead()) || (bMission && IsMissionOver()))
	{
		Weapons->SetTriggerHeld(false);
		Weapons->SetADSHeld(false);
		if (Move) { Move->SetSprintInput(false); }
		return;
	}
	// The nearest guard the shot can reach. (Playing the mission, he fights what is close and walks past the rest.)
	const FVector Dir = PC->GetControlRotation().Vector();
	const FVector From = Char->GetAimRayStart(Dir);
	const AZSRaidSoldier* Best = nullptr;
	float BestD = 1.e9f;
	const float Reach = bMission ? 7000.f : 12000.f;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (!S || S->Team != EZSRaidTeam::Hostile || !S->IsFit() || (S == BotSkip.Get() && Now < BotSkipUntil))
		{
			continue;
		}
		const float D = FVector::Dist(S->GetActorLocation(), Char->GetActorLocation());
		if (D >= BestD || D > Reach)
		{
			continue;
		}
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidBot), false, Char);
		Q.AddIgnoredActor(S);
		for (const AZSRaidSoldier* Mate : Squad)
		{
			Q.AddIgnoredActor(Mate);
		}
		if (GetWorld()->LineTraceSingleByChannel(Hit, From, S->GetChestLocation(), ECC_Visibility, Q))
		{
			continue;
		}
		Best = S;
		BestD = D;
	}
	if (Best)
	{
		// One man at a time; if he cannot be put down in a few seconds (a wall's edge in the way), leave him for now.
		if (Best != BotTarget.Get())
		{
			BotTarget = Best;
			BotTargetSince = Now;
		}
		else if (bMission && Now - BotTargetSince > 6.0)
		{
			BotSkip = Best;
			BotSkipUntil = Now + 6.0;
		}
		const FRotator Want = (Best->GetChestLocation() - From).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, 14.f));
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Dir, Want.Vector())));
		Weapons->SetADSHeld(BestD > 1200.f);
		// Short bursts, as a person would.
		Weapons->SetTriggerHeld(Off < 1.0f && FMath::Fmod(Now, 0.5) < 0.3);
		if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); W && W->GetAmmoInMag() <= 0)
		{
			Weapons->RequestReload();
		}
		if (Move) { Move->SetSprintInput(false); }
		return;
	}
	BotTarget = nullptr;
	Weapons->SetTriggerHeld(false);
	Weapons->SetADSHeld(false);
	if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); W && W->GetAmmoInMag() < W->Stats.MagSize / 2)
	{
		Weapons->RequestReload();
	}
	if (!bMission)
	{
		return;
	}

	// ---- Nobody to shoot: on to the objective, along the NavMesh ----
	FVector Goal;
	switch (GS->Phase)
	{
	case EZSRaidPhase::Exfil: Goal = AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction); break;
	default: Goal = GetBrokerLocation(); break;
	}
	const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (Now >= BotNextPath)
	{
		BotNextPath = Now + 0.5;
		BotPath.Reset();
		BotPathIndex = 0;
		if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
		{
			FNavLocation On;
			const FVector To = Nav->ProjectPointToNavigation(Goal, On, FVector(200.f, 200.f, 300.f)) ? On.Location : Goal;
			if (const UNavigationPath* Path = Nav->FindPathToLocationSynchronously(GetWorld(), Feet, To))
			{
				if (Path->IsValid() && Path->PathPoints.Num() > 1)
				{
					BotPath = Path->PathPoints;
					BotPathIndex = 1;
				}
			}
		}
		if (Now >= BotNextLog)
		{
			BotNextLog = Now + 5.0;
			UE_LOG(LogZS, Log, TEXT("Raid bot: %s, at %s, %.0f m to go, path %d points, hp %.0f, %d of %d guards down"), PhaseName(GS->Phase), *Feet.ToCompactString(),
				FVector::Dist(Feet, Goal) / 100.f, BotPath.Num(), Char->GetHealthComponent() ? Char->GetHealthComponent()->GetHealth() : 0.f, GS->GuardsDown, GS->GuardsTotal);
		}
	}
	while (BotPath.IsValidIndex(BotPathIndex) && BotPathIndex < BotPath.Num() - 1 && FVector::Dist2D(Feet, BotPath[BotPathIndex]) < 90.f)
	{
		++BotPathIndex;
	}
	const FVector Next = BotPath.IsValidIndex(BotPathIndex) ? BotPath[BotPathIndex] : Goal;
	FVector Step = Next - Feet;
	Step.Z = 0.f;
	if (Step.SizeSquared() > FMath::Square(25.f))
	{
		Step.Normalize();
		Char->AddMovementInput(Step, 1.f);
		if (Move) { Move->SetSprintInput(FVector::Dist2D(Feet, Goal) > 1500.f); }
		const FRotator Want(0.f, Step.Rotation().Yaw, 0.f);
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, 6.f));
	}
	else if (Move)
	{
		Move->SetSprintInput(false);
	}
#endif
}

#undef LOCTEXT_NAMESPACE
