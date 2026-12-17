// Operation Ember Tide, start to finish: who is on the ground, what the team is doing now, and how it ends.
// (Part of AZSGameMode_Raid; the fighters themselves are in ZSRaidSoldier.cpp.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidTruck.h"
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
	[[maybe_unused]] const TCHAR* PhaseName(EZSRaidPhase P)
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

FVector AZSGameMode_Raid::SquadStartPlace(int32 Index) const
{
	// The wedge behind the leader, where he starts.
	static const FVector2D Offsets[] = { FVector2D(-230.f, -270.f), FVector2D(-230.f, 270.f), FVector2D(-480.f, 0.f) };
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const FVector2D Off = Offsets[FMath::Clamp(Index, 0, 2)];
	const FVector At = (Me ? Me->GetActorLocation() : FVector(ZSRaidLayout::DropOff, 0.f)) + FRotator(0.f, Me ? Me->GetActorRotation().Yaw : 0.f, 0.f).RotateVector(FVector(Off.X, Off.Y, 0.f));
	return FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y));
}

void AZSGameMode_Raid::SpawnSquad()
{
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me || Squad.Num() > 0)
	{
		return;
	}
	struct FMate { const TCHAR* Name; int32 Body; FName Gun; FVector2D Offset; };
	const FMate Mates[] = { { TEXT("Mako"), 4, TEXT("AR_M4"), FVector2D(-230.f, -270.f) }, { TEXT("Brick"), 0, TEXT("AR_M4A1"), FVector2D(-230.f, 270.f) },
		{ TEXT("Doc"), 4, TEXT("AR_M4"), FVector2D(-480.f, 0.f) } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Mates); ++i)
	{
		const FMate& M = Mates[i];
		if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, SquadStartPlace(i) + FVector(0.f, 0.f, 50.f), Me->GetActorRotation().Yaw, M.Body, M.Gun, FText::FromString(M.Name)))
		{
			S->SetFollow(Me, M.Offset);
			// The team leader is never body-blocked by his own men (a doorway with a partner in it is the worst
			// thing a squad game can do): they pass through each other, and the partner steps aside anyway.
			Me->GetCapsuleComponent()->IgnoreActorWhenMoving(S, true);
			S->GetCapsuleComponent()->IgnoreActorWhenMoving(Me, true);
			Squad.Add(S);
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
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty")))
	{
		bMissionOff = true;
		GS->Objective = FText::GetEmpty();
		UE_LOG(LogZS, Log, TEXT("Raid: empty desert (no garrison, no squad, no mission)."));
		return;
	}
#endif

	// ---- The Sarab Network's men: 35 at their posts and on their rounds, and the Broker in his room ----
	SpawnGarrison();   // (once: already there if they were placed on the dismount's cut)

	// ---- Kestrel: three partners round the team leader (already here if they rode in with him) ----
	SpawnSquad();
	bSquadHeadingSet = false;   // (the way the leader faces now, not the way he sat in the truck)
	for (AZSRaidSoldier* S : Squad)
	{
		if (S)
		{
			S->SetRiding(false);
		}
	}
	GS->SquadTotal = Squad.Num();
	UE_LOG(LogZS, Log, TEXT("Raid: %d guards of the Sarab Network in the compound (and the Broker %s); Kestrel is %d and you."), GS->GuardsTotal, Broker ? TEXT("in his room") : TEXT("MISSING"), Squad.Num());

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
		DevFrames = 0;
		DevFrameTime = 0.0;
		DevWorstFrame = 0.f;
		GS->Objective = LOCTEXT("ObjApproach", "Move up on the compound");
		GS->ObjectiveLabel = LOCTEXT("LblGate", "GATE");
		GS->ObjectivePoint = AZSRaidTerrain::OnGround(ZSRaidLayout::Gate, 150.f);
		break;
	case EZSRaidPhase::Assault:
		GS->Objective = LOCTEXT("ObjAssault", "Find the Broker and take him down");
		GS->ObjectiveLabel = LOCTEXT("LblHouse", "MAIN HOUSE");
		GS->ObjectivePoint = FVector(1050.f, 500.f, 200.f);
		if (GS->Tally.GateTime < 0.f) { GS->Tally.GateTime = GS->MissionTime; }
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
		if (GS->Tally.JackpotTime < 0.f) { GS->Tally.JackpotTime = GS->MissionTime; }
		break;
	default:
		GS->Objective = FText::GetEmpty();
		GS->bObjectivePoint = false;
		GS->EndTime = GetWorld()->GetTimeSeconds();
		if (NewPhase == EZSRaidPhase::Success || NewPhase == EZSRaidPhase::Failed)
		{
			// (The squad panel is a fifth of a second behind: the debrief wants each man as he is now.)
			for (int32 i = 0; i < Squad.Num() && i < GS->Mates.Num(); ++i)
			{
				if (IsValid(Squad[i]))
				{
					GS->Mates[i].TimesDown = Squad[i]->GetTimesDown();
					GS->Mates[i].bUp = Squad[i]->IsFit();
					GS->Mates[i].Status = Squad[i]->IsFit() ? GS->Mates[i].Status : (Squad[i]->IsDown() ? FZSRaidMate::Down : FZSRaidMate::Lost);
				}
			}
			GS->Verdict = MakeVerdict();
			UE_LOG(LogZS, Log, TEXT("Raid debrief: %s"), *GS->Verdict);
		}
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
	if (!bInCallout)
	{
		// A line from the mission itself (Anchor, a code word, the Broker): the team's chatter waits for it.
		LastCalloutTime = GetWorld()->GetTimeSeconds();
		LastCalloutPriority = 5;
	}
	AudioRadio(Line);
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
	if (!IsValid(Broker))
	{
		return BrokerLastSpot;   // (gone altogether: where he last was)
	}
	// (A dead man is a ragdoll: the body is where its hips are, not where he was standing. Unless the ragdoll has
	// gone somewhere silly, through the floor or off the map: then where he fell.)
	if (!Broker->IsAlive() && Broker->GetMesh())
	{
		const FVector Hips = Broker->GetMesh()->GetBoneLocation(TEXT("pelvis"));
		if (!Hips.ContainsNaN() && !Hips.IsNearlyZero(1.f) && Hips.Z > AZSRaidTerrain::HeightAt(Hips.X, Hips.Y) - 60.f && FVector::Dist(Hips, Broker->GetActorLocation()) < 1500.f)
		{
			return Hips;
		}
	}
	return Broker->GetActorLocation();
}

const TCHAR* AZSGameMode_Raid::SquadVoice() const
{
	for (const AZSRaidSoldier* S : Squad)
	{
		if (IsValid(S) && S->IsFit())
		{
			const FString Name = S->CallSign.ToString();
			return Name == TEXT("Mako") ? TEXT("MAKO") : (Name == TEXT("Brick") ? TEXT("BRICK") : TEXT("DOC"));
		}
	}
	return TEXT("ANCHOR");
}

void AZSGameMode_Raid::LeaveEndScreen(bool bAgain)
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || !IsMissionOver() || bLeaving || GetWorld()->GetTimeSeconds() - GS->EndTime < 2.5f)
	{
		return;
	}
	bLeaving = true;
	if (bAgain)
	{
		SkipIntroNextTime();   // (he has heard the briefing)
	}
	const FString Bunker = ZSLevelCatalog::BunkerURL();
	if (!bAgain && FPackageName::DoesPackageExist(Bunker))
	{
		UGameplayStatics::OpenLevel(this, FName(*Bunker));
	}
	else
	{
		GetWorld()->ServerTravel(TEXT("?Restart"), false);
	}
}

void AZSGameMode_Raid::AbandonMission(bool bRestart)
{
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;
	UE_LOG(LogZS, Log, TEXT("Raid: %s (from the pause menu). Nothing is kept and nothing is lost."), bRestart ? TEXT("starting the mission again") : TEXT("leaving for the bunker"));
	const FString Bunker = ZSLevelCatalog::BunkerURL();
	if (!bRestart && FPackageName::DoesPackageExist(Bunker))
	{
		UGameplayStatics::OpenLevel(this, FName(*Bunker));
	}
	else
	{
		SkipIntroNextTime();   // (he has heard the briefing)
		GetWorld()->ServerTravel(TEXT("?Restart"), false);
	}
}

void AZSGameMode_Raid::NotePlayerHit()
{
	// (A shotgun's pellets are one pull of the trigger: once a frame.)
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>(); GS && !IsMissionOver() && TallyHitFrame != GFrameCounter)
	{
		TallyHitFrame = GFrameCounter;
		GS->Tally.RoundsOnTarget = FMath::Min(GS->Tally.RoundsOnTarget + 1, GS->Tally.Rounds);
	}
}

void AZSGameMode_Raid::NoteOwnFire()
{
	// (Once a frame, like the rounds on target: a shotgun's pellets are one pull, and one grenade is one mistake.)
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>(); GS && !IsMissionOver() && TallyOwnFrame != GFrameCounter)
	{
		TallyOwnFrame = GFrameCounter;
		++GS->Tally.OwnFire;
	}
}

void AZSGameMode_Raid::NoteHelped(bool bByYou)
{
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>(); GS && !IsMissionOver())
	{
		++(bByYou ? GS->Tally.HelpedByYou : GS->Tally.HelpedByTeam);
	}
}

FString AZSGameMode_Raid::MakeVerdict() const
{
	// The commander's last word: what it cost, said plainly.
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return FString();
	}
	TArray<FString> Lost;
	int32 Hurt = 0;
	for (const FZSRaidMate& Mate : GS->Mates)
	{
		if (Mate.Status == FZSRaidMate::Lost)
		{
			Lost.Add(Mate.Name.Left(1) + Mate.Name.Mid(1).ToLower());
		}
		else if (Mate.TimesDown > 0)
		{
			++Hurt;
		}
	}
	const FString LostNames = Lost.Num() == 0 ? FString() : (Lost.Num() == 1 ? Lost[0] : (Lost.Num() == 2 ? Lost[0] + TEXT(" and ") + Lost[1] : Lost[0] + TEXT(", ") + Lost[1] + TEXT(" and ") + Lost[2]));
	if (GS->Phase != EZSRaidPhase::Success)
	{
		if (GS->bConfirmed)
		{
			return Lost.Num() >= 3 ? TEXT("The Broker is finished. Nobody from Kestrel came back. We are going in to bring them home.")
				: TEXT("The Broker is finished. Kestrel One did not come back. The team is bringing him home.");
		}
		return Lost.Num() > 0
			? FString::Printf(TEXT("Kestrel One and %s. The Broker is still out there. We go again."), *LostNames)
			: FString(TEXT("Kestrel One is down and the Broker is still out there. We go again."));
	}
	if (Lost.Num() > 0)
	{
		return FString::Printf(TEXT("The Broker is finished, and it cost us %s. Bring the rest of them home."), *LostNames);
	}
	if (Hurt > 0)
	{
		return TEXT("Everybody came home, and not everybody walked to the truck. The Broker is finished. Good work, Kestrel.");
	}
	if (GS->Tally.AlarmAt < 0.f || (GS->Tally.GateTime >= 0.f && GS->Tally.AlarmAt > GS->Tally.GateTime))
	{
		return TEXT("Inside the wall before they knew it. Four out, four back, the Broker confirmed. Textbook, Kestrel.");
	}
	return TEXT("Four out, four back, and the Broker confirmed. Good work, Kestrel.");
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
		if (GS->bConfirmed)
		{
			GS->EndReason = LOCTEXT("FailDeadExfil", "Kestrel One went down on the way out. The Broker is confirmed.");
		}
		else if (GS->bBrokerDown)
		{
			GS->EndReason = LOCTEXT("FailDeadUnconfirmed", "Kestrel One is down. The Broker was hit, but nobody confirmed him.");
		}
		SetPhase(EZSRaidPhase::Failed);
		if (CountFit(EZSRaidTeam::Seal) > 0)
		{
			Radio(SquadVoice(), TEXT("Anchor, Kestrel. Kestrel One is down. I say again, One is down."));
		}
		else
		{
			Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. Radio check. Kestrel, respond. ... Nothing heard."));
		}
	}
	return true;   // no respawn: this is the end of the mission
}

void AZSGameMode_Raid::TickMission(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	if (IsMissionOver())
	{
		// The end screen: ENTER / A (the controller's menu-confirm) is back to the bunker; R / Y is again. Nothing
		// else moves any more (the tally stays as it was at the end).
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PC);
		if (ExfilStage >= 3)
		{
			UpdateOutroCamera();   // (behind the debrief the truck is still going away)
		}
		if (PC && !(ZPC && ZPC->IsMenuOpen()) && (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
		{
			LeaveEndScreen(true);
		}
		return;
	}
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me)
	{
		if (GetWorld()->GetTimeSeconds() > 2.f)
		{
			GS->bIntroPending = false;   // (no pawn: whatever is wrong, it is not hidden behind a black screen)
		}
		return;
	}
	if (!bMissionStarted)
	{
		if (!TickIntro(DeltaSeconds) && GetWorld()->GetTimeSeconds() > 0.4f)
		{
			StartMission();
		}
		return;
	}
	if (bMissionOff)
	{
		return;
	}
	// Off the edge of the world (the desert has no fence): that is the end of him.
	if (Me->GetActorLocation().Z < AZSRaidTerrain::HeightAt(Me->GetActorLocation().X, Me->GetActorLocation().Y) - 3000.f && Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead())
	{
		Me->GetHealthComponent()->Kill(nullptr, nullptr);
		return;
	}
	// The alarm takes a few seconds to get round: then every guard is standing to, facing the trouble.
	if (bAlarm && !bAlarmPassed && GetWorld()->GetTimeSeconds() - AlarmTime > AlarmDelay)
	{
		bAlarmPassed = true;
		GS->bAlarm = true;
		GS->AlarmTime = GetWorld()->GetTimeSeconds();
		if (GS->Tally.AlarmAt < 0.f) { GS->Tally.AlarmAt = GS->MissionTime; }
		for (AZSRaidSoldier* S : Soldiers)
		{
			if (S && S->Team == EZSRaidTeam::Hostile)
			{
				S->StandTo(AlarmWhere, true);
			}
		}
		if (!IsMissionOver())
		{
			Radio(SquadVoice(), TEXT("They know we're here. Whole compound is standing to."));
		}
	}
	int32 Down = 0, Up = 0;
	for (const AZSRaidSoldier* S : Garrison)
	{
		Down += IsValid(S) && S->IsFit() ? 0 : 1;
	}
	for (const AZSRaidSoldier* S : Squad)
	{
		Up += IsValid(S) && S->IsFit() ? 1 : 0;
	}
	GS->GuardsDown = Down;
	GS->SquadUp = Up;
	if (IsValid(Broker) && Broker->IsAlive())
	{
		BrokerLastSpot = Broker->GetActorLocation();
	}
	const FVector P = Me->GetActorLocation();
	const bool bAlive = Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead();
	if (GS->Tally.GateTime < 0.f && !IsMissionOver() && GS->Phase >= EZSRaidPhase::Approach
		&& FMath::Abs(P.X) < ZSRaidLayout::CompoundHalfX && FMath::Abs(P.Y) < ZSRaidLayout::CompoundHalfY)
	{
		GS->Tally.GateTime = GS->MissionTime;
	}

	// The Broker going down is what the whole thing turns on, whenever it happens.
	// (A Broker who is gone altogether, however that happened, counts as down where he last was: never a mission
	// that cannot end.)
	if (!GS->bBrokerDown && (!IsValid(Broker) || !Broker->IsAlive()))
	{
		GS->bBrokerDown = true;
		if (GS->Phase == EZSRaidPhase::Approach || GS->Phase == EZSRaidPhase::Assault)
		{
			SetPhase(EZSRaidPhase::Confirm);
			Radio(SquadVoice(), TEXT("That's him. Broker is down. Get eyes on and confirm."));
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
		// (Over the body, or over where he fell if the body has ended up somewhere a man cannot stand.)
		const FVector Fell = IsValid(Broker) ? Broker->GetActorLocation() : BrokerLastSpot;
		const bool bOver = bAlive && ((FVector::Dist2D(P, Body) < 240.f && FMath::Abs(P.Z - Body.Z) < 220.f) || (FVector::Dist2D(P, Fell) < 200.f && FMath::Abs(P.Z - Fell.Z) < 220.f));
		ConfirmHeld = bOver ? ConfirmHeld + DeltaSeconds : FMath::Max(0.f, ConfirmHeld - DeltaSeconds * 2.f);
		GS->ConfirmProgress = FMath::Clamp(ConfirmHeld / 1.6f, 0.f, 1.f);
		if (GS->ConfirmProgress >= 1.f)
		{
			GS->bConfirmed = true;
			GS->ConfirmProgress = 0.f;
			SetPhase(EZSRaidPhase::Exfil);
			CodeWord(TEXT("JACKPOT"), TEXT("the Broker is confirmed"));
			Radio(TEXT("ANCHOR"), TEXT("Copy JACKPOT. Get clear of the wall and call DELTA: Mule will meet you at the extraction point."));
		}
		break;
	}
	case EZSRaidPhase::Exfil:
		TickExfil(DeltaSeconds, Me, bAlive);
		break;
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
	if ((Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead()) || (bMission && (IsMissionOver() || IsOutro())))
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
	FVector BestAt = FVector::ZeroVector;
	float BestD = 1.e9f;
	const float Reach = bMission ? 7000.f : 12000.f;
	FCollisionQueryParams SquadQ(SCENE_QUERY_STAT(ZSRaidBot), false, Char);
	for (const AZSRaidSoldier* Mate : Squad)
	{
		SquadQ.AddIgnoredActor(Mate);
	}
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
		FCollisionQueryParams Q = SquadQ;
		Q.AddIgnoredActor(S);
		// The chest if it shows; the head if he is behind something (as a person would aim).
		FVector At = S->GetChestLocation();
		if (GetWorld()->LineTraceSingleByChannel(Hit, From, At, ECC_Visibility, Q))
		{
			At = S->GetEyeLocation() + FVector(0.f, 0.f, 4.f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, From, At, ECC_Visibility, Q))
			{
				continue;
			}
		}
		Best = S;
		BestD = D;
		BestAt = At;
	}
	// Playing the mission: a fight that is going nowhere (nobody dropped for a while) is not a reason to stand in the
	// open for ever: move on for a few seconds, then look again.
	if (bMission && GS->GuardsDown != BotLastDown)
	{
		BotLastDown = GS->GuardsDown;
		BotLastKill = Now;
	}
	if (bMission && Best && Now >= BotAdvanceUntil && Now - FMath::Max(BotLastKill, BotAdvanceUntil) > 8.0)
	{
		BotAdvanceUntil = Now + 4.0;
	}
	if (bMission && Now < BotAdvanceUntil)
	{
		Best = nullptr;
	}
	// Playing the mission with nothing left to shoot with (no spare magazines, and the one in the gun nearly gone): to
	// the garrison's ammunition, past whoever is in the way. (Not once the Broker is confirmed: the way out is shorter.)
	bool bDry = false;
	if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); bMission && W && GS->Phase < EZSRaidPhase::Exfil && !bBotDryGaveUp)
	{
		bDry = !W->HasInfiniteReserve() && W->GetReserveAmmo() <= 0 && W->GetAmmoInMag() <= W->Stats.MagSize / 3;
	}
	if (bDry)
	{
		if (BotDrySince < 0.0)
		{
			BotDrySince = Now;
			UE_LOG(LogZS, Log, TEXT("Raid bot: out of ammunition; going for the garrison's."));
		}
		else if (Now - BotDrySince > 40.0)
		{
			// (Could not get there: carry on with what is in the gun.)
			bBotDryGaveUp = true;
			bDry = false;
			UE_LOG(LogZS, Log, TEXT("Raid bot: could not reach the ammunition in 40 s; carrying on without."));
		}
		Best = bDry ? nullptr : Best;
	}
	else
	{
		BotDrySince = bBotDryGaveUp ? BotDrySince : -1.0;
	}
	// (Gave up on the ammunition and nothing at all left in the gun: nothing to aim, so he keeps walking.)
	if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); bMission && bBotDryGaveUp && W && !W->HasInfiniteReserve() && W->GetReserveAmmo() <= 0 && W->GetAmmoInMag() <= 0)
	{
		Best = nullptr;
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
		const FRotator Want = (BestAt - From).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, 14.f));
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, Want.Vector()), -1.0, 1.0)));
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
	case EZSRaidPhase::Exfil: Goal = Truck && GS->bMuleWaiting ? Truck->GetActorLocation() : AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction); break;
	default: Goal = GetBrokerLocation(); break;
	}
	if (bDry)
	{
		float Nearest = 1.e12f;
		for (const FVector& Tin : AZSRaidCompound::AmmoPoints())
		{
			if (const float D2 = FVector::DistSquared2D(Tin, Char->GetActorLocation()); D2 < Nearest)
			{
				Nearest = D2;
				Goal = FVector(Tin.X, Tin.Y, 0.f);
			}
		}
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
