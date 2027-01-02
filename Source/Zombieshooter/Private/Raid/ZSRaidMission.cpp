// Operation Ember Tide, start to finish: who is on the ground, what the team is doing now, and how it ends.
// (Part of AZSGameMode_Raid; the fighters themselves are in ZSRaidSoldier.cpp.)

#include "Raid/ZSFaces.h"
#include "Core/ZSCost.h"
#include "Raid/ZSVoices.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealMap.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidTruck.h"
#include "War/ZSWarTown.h"
#include "War/ZSWarLeader.h"
#include "EngineUtils.h"
#include "Core/ZSLevelCatalog.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSPlayerController.h"
#include "Player/ZSPlayerCharacter.h"
#include "Movement/ZSMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarRaidCheckpoints(TEXT("zs.Raid.Checkpoints"), 1,
	TEXT("Raid: 1 = each new objective is a checkpoint: go down and you are back there a few seconds later, the team with you, the fight as it stands (the debrief counts it). 0 = going down ends the mission."));
static TAutoConsoleVariable<float> CVarRaidCheckpointGrace(TEXT("zs.Raid.CheckpointGrace"), 3.f,
	TEXT("Raid: seconds back at a checkpoint in which nothing hurts you (to get into cover)."));
static TAutoConsoleVariable<int32> CVarRaidEnemyChatter(TEXT("zs.Raid.EnemyChatter"), 1,
	TEXT("The garrison's shouts to each other, close by, as subtitles in translation (contact, reloading, grenade, man down, pinned). 0 = off."));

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

bool AZSGameMode_Raid::IsNamedTarget(const AActor* Who) const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return Who && GS && GS->OpsNamed.Get() == Who;
}

FVector AZSGameMode_Raid::SquadStartPlace(int32 Index) const
{
	// The wedge behind the leader, where he starts.
	static const FVector2D Offsets[] = { FVector2D(-230.f, -270.f), FVector2D(-230.f, 270.f), FVector2D(-480.f, 0.f) };
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const FVector2D Off = Offsets[FMath::Clamp(Index, 0, 2)];
	FVector At = (Me ? Me->GetActorLocation() : FVector(ZSRaidLayout::DropOff, 0.f)) + FRotator(0.f, Me ? Me->GetActorRotation().Yaw : 0.f, 0.f).RotateVector(FVector(Off.X, Off.Y, 0.f));
	// (Inside the fence round the map: by the lake you come ashore two metres from it, and the team began standing in it, stuck,
	// until the leader was half way up the beach. Round 10.)
	if (AZSRaidTerrain::IsSealTheatre() && AZSSealMap::GetPlaceNow() != 0)
	{
		const FBox2D A = AZSSealMap::Layout().Area;
		if (A.bIsValid && A.GetExtent().X > 500.0 && A.GetExtent().Y > 500.0)
		{
			At.X = FMath::Clamp(At.X, A.Min.X + 70.0, A.Max.X - 70.0);
			At.Y = FMath::Clamp(At.Y, A.Min.Y + 70.0, A.Max.Y - 70.0);
		}
	}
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
	SpawnCivilians();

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
		SetObjective(LOCTEXT("ObjApproach", "Move up on the compound with the team"), LOCTEXT("LblGate", "GATE"), AZSRaidTerrain::OnGround(ZSRaidLayout::Gate, 150.f));
		break;
	case EZSRaidPhase::Assault:
		bHuntingBroker = false;
		AssaultStart = GetWorld()->GetTimeSeconds();
		SetObjective(LOCTEXT("ObjAssault", "Clear the main house"), LOCTEXT("LblHouse", "MAIN HOUSE"), FVector(1050.f, 500.f, 200.f));
		if (GS->Tally.GateTime < 0.f) { GS->Tally.GateTime = GS->MissionTime; }
		break;
	case EZSRaidPhase::Confirm:
		SetObjective(LOCTEXT("ObjConfirm", "Confirm the kill: stand over the Broker"), LOCTEXT("LblBroker", "THE BROKER"), GetBrokerLocation() + FVector(0.f, 0.f, 60.f));
		break;
	case EZSRaidPhase::Exfil:
		SetObjective(LOCTEXT("ObjExfil", "Get the team to the extraction point"), LOCTEXT("LblExfil", "EXTRACTION"), AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction, 150.f));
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
			// (A mission called off over the people in it: "next time, sooner" is not what command would say to that.)
			if (NewPhase == EZSRaidPhase::Failed && (GS->CiviliansKilled > 0 || GS->CiviliansHurt > 1) && AZSRaidTerrain::IsSealTheatre()) { GS->Verdict = TEXT("Those were the people we came for. Remember them next time."); }
			UE_LOG(LogZS, Log, TEXT("Raid debrief: %s"), *GS->Verdict);
			// (And says it, as the words come up on the page: some were recorded, and none was ever heard.)
			if (AZSRaidTerrain::IsSealTheatre() && !GS->Verdict.IsEmpty())
			{
				FTimerHandle Later;
				GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					const AZSGameState_Raid* Now = GetGameState<AZSGameState_Raid>();
					if (UZSVoices* Voices = Now ? UZSVoices::Get(this) : nullptr) { Voices->Say(TEXT("ANCHOR"), Now->Verdict, nullptr, true); }
				}), 3.6f, false);
			}
		}
		break;
	}
	UE_LOG(LogZS, Log, TEXT("Raid phase: %s (%.0f s in; %d of %d guards down; squad %d of %d up)"), PhaseName(NewPhase), GS->MissionTime, GS->GuardsDown, GS->GuardsTotal,
		GS->SquadUp, GS->SquadTotal);
}

void AZSGameMode_Raid::SetObjective(const FText& Text, const FText& Label, const FVector& Point, bool bQuiet)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	if (bQuiet)
	{
		GS->Objective = Text;
	}
	else if (!GS->Objective.EqualTo(Text))
	{
		GS->PrevObjective = GS->Objective;
		GS->Objective = Text;
		GS->ObjectiveTime = GetWorld()->GetTimeSeconds();
		LastNudge = GetWorld()->GetTimeSeconds();
		Nudges = 0;
		UE_LOG(LogZS, Log, TEXT("Raid objective: %s"), *Text.ToString());
		TakeCheckpoint();
	}
	GS->ObjectiveLabel = Label;
	GS->ObjectivePoint = Point;
	GS->bObjectivePoint = true;
}

bool AZSGameMode_Raid::SpawnIntel(const FVector& Near)
{
	// The Broker's ledger (names, money, routes) and loose papers, on the floor beside him.
	UStaticMesh* Book = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/UndergroundBunker/Meshes/SM_Book_1.SM_Book_1"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Book)
	{
		return false;
	}
	const AActor* Me = UGameplayStatics::GetPlayerCharacter(this, 0);
	FVector At = Near;
	// (On the floor he lies on: beside him, toward you, so it is in plain view.)
	const FVector Side = Me ? (Me->GetActorLocation() - Near).GetSafeNormal2D() : FVector::ForwardVector;
	FHitResult Floor;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidIntel), false);
	if (IsValid(Broker)) { Q.AddIgnoredActor(Broker); }
	const FVector From = Near + Side * 70.f + FVector(0.f, 0.f, 80.f);
	if (GetWorld()->LineTraceSingleByChannel(Floor, From, From - FVector(0.f, 0.f, 320.f), ECC_Visibility, Q))
	{
		At = Floor.ImpactPoint;
	}
	auto Prop = [this](UStaticMesh* Mesh, const FVector& Where, float Yaw, float Scale)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Where, FRotator(0.f, Yaw, 0.f), SP);
		if (!A)
		{
			return;
		}
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		A->SetActorScale3D(FVector(Scale));
		IntelProps.Add(A);
	};
	Prop(Book, At + FVector(0.f, 0.f, 1.f), FMath::FRandRange(0.f, 360.f), 1.f);
	for (const TCHAR* Paper : { TEXT("/Game/UndergroundBunker/Meshes/SM_Paper01.SM_Paper01"), TEXT("/Game/UndergroundBunker/Meshes/SM_Paper03.SM_Paper03") })
	{
		if (UStaticMesh* P = LoadObject<UStaticMesh>(nullptr, Paper, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Prop(P, At + FVector(FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-35.f, 35.f), 0.5f), FMath::FRandRange(0.f, 360.f), 1.f);
		}
	}
	IntelPoint = At;
	UE_LOG(LogZS, Log, TEXT("Raid: the Broker's ledger is on the floor at %s."), *At.ToCompactString());
	return true;
}

void AZSGameMode_Raid::NudgeTowardObjective()
{
	// Where it is, from where you stand: ahead, left, right or behind, how far, and up or down a floor.
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!GS || !Me || !PC || !GS->bObjectivePoint || GS->Objective.IsEmpty())
	{
		return;
	}
	const FVector To = GS->ObjectivePoint - Me->GetActorLocation();
	const float Metres = To.Size2D() / 100.f;
	const float Rel = FMath::FindDeltaAngleDegrees(PC->GetControlRotation().Yaw, To.Rotation().Yaw);
	const TCHAR* Way = FMath::Abs(Rel) < 40.f ? TEXT("dead ahead") : (FMath::Abs(Rel) > 140.f ? TEXT("behind you") : (Rel > 0.f ? TEXT("on your right") : TEXT("on your left")));
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (What is on the screen is what he says: the place and the floor were never spoken, and the marker shows both.)
		FString Turn = Way;
		Turn[0] = FChar::ToUpper(Turn[0]);
		const TCHAR* First[] = { TEXT("One, we need to move."), TEXT("Eyes up, One."), TEXT("Clock's running.") };
		Radio(SquadVoice(), FString::Printf(TEXT("%s %s, %.0f meters."), First[Nudges % 3], *Turn, Metres));
		++Nudges;
		return;
	}
	// (Floors only inside the compound's walls: out on the sand a point up a dune is "up the rise", not a floor.)
	const bool bIndoorsish = FMath::Abs(GS->ObjectivePoint.X) < ZSRaidLayout::CompoundHalfX && FMath::Abs(GS->ObjectivePoint.Y) < ZSRaidLayout::CompoundHalfY;
	const TCHAR* Floor = bIndoorsish ? (To.Z > 230.f ? TEXT(", one floor up") : (To.Z < -280.f ? TEXT(", below us") : TEXT("")))
		: (To.Z > 300.f ? TEXT(", up the rise") : TEXT(""));
	// (The place, said as a man would say it - "Gate's dead ahead" - not the objective's own sentence read out over the
	// radio: "Move up on the compound with the team: dead ahead, 22 metres.")
	FString Place = GS->ObjectiveLabel.ToString().ToLower();
	if (Place.IsEmpty())
	{
		Place = TEXT("the objective");
	}
	Place = Place.Replace(TEXT("broker"), TEXT("Broker"));
	Place[0] = FChar::ToUpper(Place[0]);
	FString Line;
	switch (Nudges % 3)
	{
	case 0: Line = FString::Printf(TEXT("One, we need to move. %s, %s, %.0f meters%s."), *Place, Way, Metres, Floor); break;
	case 1: Line = FString::Printf(TEXT("Eyes up, One. %s is %s, %.0f meters%s."), *Place, Way, Metres, Floor); break;
	default: Line = FString::Printf(TEXT("Clock's running. %s: %.0f meters, %s%s."), *Place, Metres, Way, Floor); break;
	}
	++Nudges;
	Radio(SquadVoice(), Line);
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
	AZSRaidSoldier* Speaker = nullptr;
	for (AZSRaidSoldier* S : Soldiers)
	{
		if (IsValid(S) && !S->CallSign.IsEmpty() && S->CallSign.ToString().Equals(Who, ESearchCase::IgnoreCase)) { Speaker = S; break; }
	}
	UZSVoices* Voices = UZSVoices::Get(this);
	const float Spoken = Voices ? Voices->Say(Who, Line, Speaker, !bInCallout) : 0.f;
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->RadioFor = Spoken; }
	AudioRadio(Line, Spoken);
	if (Spoken <= 0.f && Speaker) { UZSFaces::Speak(Speaker, FMath::Clamp(Line.Len() * 0.062f, 0.7f, 7.f)); }      // (his lips move with it; a recording moves them itself)
	UE_LOG(LogZS, Log, TEXT("Raid radio: %s: %s"), Who, *Line);
}

void AZSGameMode_Raid::EnemyShout(const AZSRaidSoldier* Who, EShout Kind)
{
	if (CVarRaidEnemyChatter.GetValueOnGameThread() == 0 || !Who || Who->Team != EZSRaidTeam::Hostile || !Who->IsFit() || IsMissionOver())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastEnemyShout < (Kind == EShout::Grenade ? 1.0 : 3.5))
	{
		return;
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const float Metres = Cam ? FVector::Dist(Cam->GetCameraLocation(), Who->GetActorLocation()) / 100.f : 1000.f;
	if (Metres > (Kind == EShout::Alarm ? 60.f : 35.f))
	{
		return;
	}
	// Plain, short, what men in a fight actually shout; in their own tongue, given here as the subtitle would give it.
	static const TCHAR* Contact[] = { TEXT("There! By the wall!"), TEXT("They're here! Get up, get up!"), TEXT("Soldiers! Shoot!"), TEXT("Over there, in the open!") };
	static const TCHAR* Reload[] = { TEXT("Reloading! Cover me!"), TEXT("I'm empty! Cover!"), TEXT("Magazine! Keep shooting!") };
	static const TCHAR* Grenade[] = { TEXT("Grenade! Throwing!"), TEXT("Take this! Grenade!") };
	static const TCHAR* ManDown[] = { TEXT("They got him! He's down!"), TEXT("Brother's hit! Help him!"), TEXT("Man down! Man down!"), TEXT("He's dead! Fall back to the house!") };
	static const TCHAR* Pinned[] = { TEXT("Too much fire! Stay down!"), TEXT("I can't get up!"), TEXT("Where are they shooting from?") };
	static const TCHAR* Alarm[] = { TEXT("Up! To the walls! To the walls!"), TEXT("Wake up! Soldiers outside!") };
	static const TCHAR* Flank[] = { TEXT("Go round! Go round the side!"), TEXT("I'm going round, keep him down!"), TEXT("Get on his side, quick!") };
	// 1947: soldiers in a village, not militia on a wall.
	static const TCHAR* WarContact[] = { TEXT("Contact! In the street!"), TEXT("There! By the tank!"), TEXT("Open fire! Open fire!"), TEXT("Movement by the houses!") };
	static const TCHAR* WarManDown[] = { TEXT("Man down! Medic!"), TEXT("They got him! Pull him back!"), TEXT("He's down! Keep firing!"), TEXT("Lost another one!") };
	static const TCHAR* WarAlarm[] = { TEXT("Alarm! Everyone up!"), TEXT("To the guns! They're in the town!") };
	const bool bWarLines = IsWar();
	TArrayView<const TCHAR* const> Lines;
	switch (Kind)
	{
	case EShout::Contact: Lines = bWarLines ? TArrayView<const TCHAR* const>(WarContact) : TArrayView<const TCHAR* const>(Contact); break;
	case EShout::ManDown: Lines = bWarLines ? TArrayView<const TCHAR* const>(WarManDown) : TArrayView<const TCHAR* const>(ManDown); break;
	case EShout::Alarm: Lines = bWarLines ? TArrayView<const TCHAR* const>(WarAlarm) : TArrayView<const TCHAR* const>(Alarm); break;
	case EShout::Reload: Lines = Reload; break;
	case EShout::Grenade: Lines = Grenade; break;
	case EShout::Pinned: Lines = Pinned; break;
	case EShout::Flank: Lines = Flank; break;
	default: Lines = Alarm; break;
	}
	const FString Line = Lines[(ShoutTurn++ + int32(GetTypeHash(Who->GetFName()) & 0xff)) % Lines.Num()];
	LastEnemyShout = Now;
	UZSVoices* Voices = UZSVoices::Get(this);
	const float Spoken = Voices ? Voices->Shout(const_cast<AZSRaidSoldier*>(Who), Line, EnemyTongue()) : 0.f;
	UZSFaces::Speak(Who, Spoken > 0.f ? Spoken : FMath::Clamp(Line.Len() * 0.07f, 0.8f, 3.f));
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->ShoutLine = Line;
		GS->ShoutTime = GetWorld()->GetTimeSeconds();
	}
	UE_LOG(LogZS, Log, TEXT("Raid shout (%s, %.0f m): %s"), *Who->CallSign.ToString(), Metres, *Line);
}

void AZSGameMode_Raid::EnemySays(AZSRaidSoldier* Who, const TCHAR* Line, float WithinMetres)
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Who || !Who->IsFit() || !Cam || Now - LastEnemyShout < 2.5) { return; }
	const float Metres = float(FVector::Dist(Cam->GetCameraLocation(), Who->GetActorLocation()) / 100.0);
	if (Metres > WithinMetres) { return; }
	LastEnemyShout = Now;
	UZSVoices* Voices = UZSVoices::Get(this);
	const float Spoken = Voices ? Voices->Shout(Who, Line, EnemyTongue()) : 0.f;
	UZSFaces::Speak(Who, Spoken > 0.f ? Spoken : 1.2f);
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->ShoutLine = Line; GS->ShoutTime = Now; }
	UE_LOG(LogZS, Log, TEXT("Raid says (%s, %.0f m): %s"), *Who->CallSign.ToString(), Metres, Line);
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
	if (bAgain || !ZSLevelCatalog::OpenBase(this))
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
	UE_LOG(LogZS, Log, TEXT("Raid: %s (from the pause menu). Nothing is kept and nothing is lost."), bRestart ? TEXT("starting the mission again") : TEXT("leaving for base"));
	if (bRestart || !ZSLevelCatalog::OpenBase(this))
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
	if (GS->bRulesBroken)
	{
		return TEXT("You were sent in to get one man, not to shoot the people who live next door to him. Hand in your badge.");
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
		const TCHAR* BrokerLine = GS->bBrokerDown ? TEXT("The Broker was hit, but nobody confirmed him.") : TEXT("The Broker is still out there.");
		return Lost.Num() > 0
			? FString::Printf(TEXT("We lost Kestrel One and %s. %s We go again."), *LostNames, BrokerLine)
			: FString::Printf(TEXT("Kestrel One is down. %s We go again."), BrokerLine);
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

void AZSGameMode_Raid::TakeCheckpoint()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (CVarRaidCheckpoints.GetValueOnGameThread() == 0 || !GS || !Me || !PC || bMissionOff || IsMissionOver()
		|| GS->Phase < EZSRaidPhase::Approach || GS->Phase > EZSRaidPhase::Exfil)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	// Not now, but soon: in mid-air, down (or on the way back from it), or in the middle of a fight; a checkpoint taken
	// with a man shooting at him would only bring him back to be shot again. It waits up to a minute for a quiet moment.
	bool bWait = GS->IsRetrying(Now) || (Me->GetHealthComponent() && Me->GetHealthComponent()->IsDead());
	const UCharacterMovementComponent* CM = Me->GetCharacterMovement();
	bWait = bWait || !CM || !CM->IsMovingOnGround() || Now - Me->GetLastDamageTime() < 4.0;
	if (!bWait)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidCheckpoint), false, Me);
		for (const AZSRaidSoldier* S : Soldiers)
		{
			if (!S || !S->IsFit() || S->Team != EZSRaidTeam::Hostile)
			{
				continue;
			}
			const float D = FVector::Dist(S->GetActorLocation(), Me->GetActorLocation());
			FHitResult Hit;
			Q.ClearIgnoredSourceObjects();
			Q.AddIgnoredActor(Me);
			Q.AddIgnoredActor(S);
			if (D < 900.f || (D < 2500.f && !GetWorld()->LineTraceSingleByChannel(Hit, S->GetActorLocation() + FVector(0.f, 0.f, 60.f), Me->GetActorLocation() + FVector(0.f, 0.f, 60.f), ECC_Visibility, Q)))
			{
				bWait = true;   // (a fighter close, or one in plain sight of him)
				break;
			}
		}
	}
	if (bWait)
	{
		if (CheckpointDueUntil < 0.f)
		{
			CheckpointDueUntil = Now + 60.f;
		}
		return;
	}
	CheckpointDueUntil = -1.f;
	CheckpointFeet = Me->GetActorLocation() - FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	CheckpointView = PC->GetControlRotation();
	bHasCheckpoint = true;
	GS->CheckpointTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogZS, Log, TEXT("Raid checkpoint at %s (%s)."), *CheckpointFeet.ToCompactString(), PhaseName(GS->Phase));
}

void AZSGameMode_Raid::RetryFromCheckpoint()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me || IsMissionOver())
	{
		return;
	}
	Me->RaidRevive(CheckpointFeet, CheckpointView, CVarRaidCheckpointGrace.GetValueOnGameThread());
	GS->RadioLine.Empty();   // ("One is down" stayed under him for a second after he was back on his feet.)
	// The partners who are still fit come back to him (those near him already stay where they are).
	const FVector Ahead = CheckpointView.Vector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Ahead);
	const FVector Spots[] = { -Ahead * 220.f + Right * 120.f, -Ahead * 260.f - Right * 140.f, -Ahead * 420.f };
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	// (A man lying wounded gets up with the retry: his bleed-out kept running through the fade, and a retry could
	// quietly cost the team a man.)
	for (AZSRaidSoldier* Mate : Squad)
	{
		if (IsValid(Mate) && Mate->IsDown())
		{
			Mate->GetUp(0.6f);
		}
	}
	for (int32 i = 0, k = 0; i < Squad.Num(); ++i)
	{
		AZSRaidSoldier* Mate = Squad[i];
		if (!IsValid(Mate) || !Mate->IsFit() || FVector::Dist2D(Mate->GetActorLocation(), CheckpointFeet) < 1500.f)
		{
			continue;
		}
		// A spot on the NavMesh that he can see from where One stands (not the far side of a wall, not off a roof's edge);
		// the nearer ones if the planned one will not do; and if none will, he stays where he is.
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidRetry), false, Me);
		Q.AddIgnoredActor(Mate);
		const FVector Tries[] = { Spots[k % UE_ARRAY_COUNT(Spots)], -Ahead * 160.f + Right * 90.f, -Ahead * 160.f - Right * 90.f, -Ahead * 120.f };
		++k;
		bool bPlaced = false;
		for (const FVector& Try : Tries)
		{
			FNavLocation On;
			FHitResult Hit;
			if (!Nav || !Nav->ProjectPointToNavigation(CheckpointFeet + Try, On, FVector(120.f, 120.f, 150.f)) || FMath::Abs(On.Location.Z - CheckpointFeet.Z) > 150.f
				|| GetWorld()->LineTraceSingleByChannel(Hit, CheckpointFeet + FVector(0.f, 0.f, 100.f), On.Location + FVector(0.f, 0.f, 100.f), ECC_Visibility, Q))
			{
				continue;
			}
			Mate->TeleportTo(On.Location + FVector(0.f, 0.f, Mate->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), FRotator(0.f, CheckpointView.Yaw, 0.f));
			bPlaced = true;
			break;
		}
		if (!bPlaced)
		{
			UE_LOG(LogZS, Log, TEXT("Raid retry: no clear spot by the checkpoint for %s: he stays where he is."), *Mate->GetName());
		}
	}
	// (Back to following him: a standing Hold or Breach order would walk them straight back into the fight.)
	SquadOrder = EZSRaidOrder::Follow;
	bSquadRun = false;
	GS->DeathCamTime = -100.f;
	UE_LOG(LogZS, Log, TEXT("Raid: back to the checkpoint (%d time%s)."), GS->Retries, GS->Retries == 1 ? TEXT("") : TEXT("s"));
}

bool AZSGameMode_Raid::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	if (bMissionOff)
	{
		return false;   // the empty desert: the sandbox's respawn
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (GS && !IsMissionOver() && bHasCheckpoint && CVarRaidCheckpoints.GetValueOnGameThread() != 0 && GS->Phase >= EZSRaidPhase::Approach && GS->Phase <= EZSRaidPhase::Exfil)
	{
		// Down, with a checkpoint to go back to: the camera rises off him, the screen goes black, and he is back there.
		GS->RetryDeathTime = GetWorld()->GetTimeSeconds();
		++GS->Retries;
		Radio(SquadVoice(), TEXT("Anchor, Kestrel. Kestrel One is down. I say again, One is down."));
		GetWorldTimerManager().SetTimer(RetryTimer, this, &AZSGameMode_Raid::RetryFromCheckpoint, AZSGameState_Raid::RetryAt, false);
		UE_LOG(LogZS, Log, TEXT("Raid: Kestrel One is down; back to the checkpoint in %.1f s."), AZSGameState_Raid::RetryAt);
		return true;
	}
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
		// The camera rises off him for a few seconds before the debrief comes up (everything that counts from the
		// end counts from then).
		GS->DeathCamTime = GetWorld()->GetTimeSeconds();
		GS->EndTime = GS->DeathCamTime + 2.8f;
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
	if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		// (Where he has dug in, and since when: the garrison sends a man round the side of a man who stays put.)
		if (FVector::DistSquared2D(Me->GetActorLocation(), CampAnchor) > FMath::Square(300.f))
		{
			CampAnchor = Me->GetActorLocation();
			CampSince = GetWorld()->GetTimeSeconds();
		}
	}
	if (CheckpointDueUntil > 0.f)
	{
		if (GetWorld()->GetTimeSeconds() > CheckpointDueUntil)
		{
			CheckpointDueUntil = -1.f;
		}
		else
		{
			TakeCheckpoint();
		}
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
	TickSearchlights(DeltaSeconds);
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
		LightTowers();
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
			GS->RadioLine.Empty();   // (The line before - "the outside stair" - hung on under CONFIRM THE KILL.)
			// (Once he has hit the floor: called the instant the round landed, he was still on one knee in the doorway.)
			FTimerHandle Call;
			GetWorldTimerManager().SetTimer(Call, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (!IsMissionOver())
				{
					Radio(SquadVoice(), TEXT("That's him. Broker is down. Get eyes on and confirm."));
				}
			}), 1.1f, false);
			SlowForBroker(IsValid(Broker) ? Broker->GetActorLocation() : BrokerLastSpot);
		}
	}

	// No headway on the objective for a while (and not near it): the team says where it is.
	{
		const double NowS = GetWorld()->GetTimeSeconds();
		if (bAlive && !IsMissionOver() && GS->bObjectivePoint && NowS - LastNudge > (Nudges == 0 ? 40.0 : 55.0)
			&& FVector::Dist(P, GS->ObjectivePoint) > 1200.f && (GS->Phase != EZSRaidPhase::Exfil || GS->bMuleWaiting))
		{
			LastNudge = NowS;
			NudgeTowardObjective();
		}
	}

	switch (GS->Phase)
	{
	case EZSRaidPhase::Assault:
	{
		// In the house (or after a while), the hunt narrows: the marker goes on the Broker, wherever he has gone to ground.
		const double NowS = GetWorld()->GetTimeSeconds();
		const FVector Him = IsValid(Broker) ? Broker->GetActorLocation() : BrokerLastSpot;
		const bool bInHouse = FVector::Dist2D(P, FVector(1050.f, 500.f, 0.f)) < 1400.f;
		if (!bHuntingBroker && (bInHouse || NowS - AssaultStart > 50.0))
		{
			bHuntingBroker = true;
			// (Upstairs: the door to the upper room, at the head of the outside stair. Otherwise the room he was in.)
			BrokerHuntPoint = Him.Z > 250.f ? FVector(1920.f, 500.f, 355.f + 150.f) : Him + FVector(0.f, 0.f, 90.f);
			SetObjective(LOCTEXT("ObjFind", "Find the Broker and take him down"), LOCTEXT("LblBrokerHunt", "THE BROKER"), BrokerHuntPoint);
			GS->PrevObjective = FText::GetEmpty();   // (the house is not cleared: the hunt narrows, nothing is done)
			// (Said from outside too, when the hunt starts on the clock: "not on this floor" was heard in the yard.)
			const bool bUp = Him.Z - P.Z > 230.f;
			// (Inside its walls, not just near its door: the hunt starts 14 m out, in the yard in front of it.)
			const bool bInside = P.X > 1050.f && P.X < 2750.f && P.Y > -150.f && P.Y < 1150.f;
			Radio(SquadVoice(), bInside ? (bUp ? TEXT("He's not on this floor. He went up - take the stairs.")
					: TEXT("Broker's in here somewhere. Slow down, check every room."))
				: (bUp ? TEXT("Broker's gone up top in the main house. Outside stair - we take it together.")
					: TEXT("Broker's gone to ground in the main house. We go in and dig him out.")));
		}
		if (bHuntingBroker)
		{
			// The marker goes once he is close to it or can see the man: from there it is his eyes, not a diamond.
			bool bSees = false;
			if (IsValid(Broker) && FVector::DistSquared(P, Him) < FMath::Square(1500.f))
			{
				FHitResult Hit;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidHunt), false, UGameplayStatics::GetPlayerPawn(this, 0));
				bSees = !GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 60.f), Him + FVector(0.f, 0.f, 40.f), ECC_Visibility, Q) || Hit.GetActor() == Broker;
			}
			GS->ObjectivePoint = BrokerHuntPoint;
			GS->bObjectivePoint = !bSees && FVector::DistSquared(P, BrokerHuntPoint) > FMath::Square(450.f);
		}
		break;
	}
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
		if (GS->bConfirmed)
		{
			// Then his ledger, from the floor beside him: stand over it a moment.
			GS->ObjectivePoint = IntelPoint + FVector(0.f, 0.f, 50.f);
			const bool bAtIntel = bAlive && FVector::Dist2D(P, IntelPoint) < 210.f && FMath::Abs(P.Z - IntelPoint.Z) < 230.f;
			ConfirmHeld = bAtIntel ? ConfirmHeld + DeltaSeconds : FMath::Max(0.f, ConfirmHeld - DeltaSeconds * 2.f);
			GS->ConfirmProgress = FMath::Clamp(ConfirmHeld / 1.3f, 0.f, 1.f);
			GS->ProgressLabel = TEXT("TAKING THE LEDGER");
			if (GS->ConfirmProgress >= 1.f)
			{
				GS->bIntelTaken = true;
				GS->ConfirmProgress = 0.f;
				GS->ProgressLabel.Empty();
				ConfirmHeld = 0.f;
				for (AActor* Prop : IntelProps)
				{
					if (IsValid(Prop)) { Prop->Destroy(); }
				}
				IntelProps.Reset();
				SetPhase(EZSRaidPhase::Exfil);
				CodeWord(TEXT("LEDGER"), TEXT("the intel is in hand"));
				Radio(TEXT("ANCHOR"), TEXT("Good copy on the ledger. Clear the wall and call DELTA. Mule meets you at the point."));
			}
			break;
		}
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
			ConfirmHeld = 0.f;
			CodeWord(TEXT("JACKPOT"), TEXT("the Broker is confirmed"));
			if (SpawnIntel(Body))
			{
				GS->bIntelStep = true;
				SetObjective(LOCTEXT("ObjIntel", "Take the Broker's ledger"), LOCTEXT("LblIntel", "LEDGER"), IntelPoint + FVector(0.f, 0.f, 50.f));
				Radio(TEXT("ANCHOR"), TEXT("Copy JACKPOT. He keeps a ledger - names, money, routes. It's on him. Bring it out."));
			}
			else
			{
				SetPhase(EZSRaidPhase::Exfil);
				Radio(TEXT("ANCHOR"), TEXT("Copy JACKPOT. Clear the wall and call DELTA. Mule meets you at the point."));
			}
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

FVector AZSGameMode_Raid::BotGoal() const
{
	return GetBrokerLocation();
}

FVector AZSGameMode_Raid::BotExfilGoal() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return Truck && GS && GS->bMuleWaiting ? Truck->GetActorLocation() : AZSRaidTerrain::OnGround(ZSRaidLayout::Extraction);
}

const TArray<FVector>& AZSGameMode_Raid::GetAmmoPoints() const
{
	return AZSRaidCompound::AmmoPoints();
}

bool AZSGameMode_Raid::BotCover(const AZSPlayerCharacter* Char, FVector& Out) const
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Char || !Nav)
	{
		return false;
	}
	const FVector Here = Char->GetActorLocation();
	const float Half = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidBotCover), false, Char);
	TArray<FVector> Eyes;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (!S) { continue; }
		Q.AddIgnoredActor(S);
		if (S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::Dist(S->GetActorLocation(), Here) < 14000.f) { Eyes.Add(S->GetEyeLocation()); }
	}
	for (const AZSRaidSoldier* Mate : Squad) { Q.AddIgnoredActor(Mate); }
	for (TActorIterator<AZSWarLeader> It(GetWorld()); It; ++It)
	{
		Q.AddIgnoredActor(*It);
		if (It->IsAlive()) { Eyes.Add(It->GetActorLocation() + FVector(0.f, 0.f, 60.f)); }
	}
	auto Seen = [&](const FVector& Feet)
	{
		int32 N = 0;
		for (const FVector& E : Eyes)
		{
			// (His chest and his head: behind a waist-high wall he stood up and was shot in the face.)
			FHitResult Hit;
			for (const float Up : { 110.f, 165.f })
			{
				if (!GetWorld()->LineTraceSingleByChannel(Hit, E, Feet + FVector(0.f, 0.f, Up), ECC_Visibility, Q)) { ++N; break; }
			}
		}
		return N;
	};
	const FVector Feet = Here - FVector(0.f, 0.f, Half);
	if (Seen(Feet) == 0)
	{
		Out = Feet;
		return true;
	}
	for (const float Far : { 250.f, 500.f, 850.f, 1250.f, 1700.f })
	{
		for (int32 k = 0; k < 16; ++k)
		{
			const FVector Try = Feet + FRotator(0.f, 22.5f * k, 0.f).Vector() * Far;
			FNavLocation On;
			if (Nav->ProjectPointToNavigation(Try, On, FVector(120.f, 120.f, 200.f)) && FMath::Abs(On.Location.Z - Feet.Z) < 200.f && Seen(On.Location) == 0)
			{
				Out = On.Location;
				return true;
			}
		}
	}
	return false;
}

void AZSGameMode_Raid::TickBot(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("test player"));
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
	// (A watchdog over everything below: playing the mission and no 1.5 m from where he was in 20 s, whatever he was
	// doing, he is put on the navigation mesh 3 to 6 m on toward his goal. A whole-mission test stood a minute pressed
	// against a squad mate at the gate, in a branch the stuck check below never reached. The test bot only.)
	if (bMission && GS->Phase < EZSRaidPhase::Exfil)
	{
		const FVector Here = Char->GetActorLocation();
		if (BotWatchSince < 0.0 || FVector::Dist2D(Here, BotWatchAt) > 150.f)
		{
			BotWatchAt = Here;
			BotWatchSince = Now;
		}
		else if (Now - BotWatchSince > 20.0 && FVector::Dist2D(Here, BotGoal()) > 400.f)
		{
			BotWatchSince = Now;
			const FVector Toward = (BotGoal() - Here).GetSafeNormal2D();
			UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
			bool bPut = false;
			for (int32 Turn = 0; Turn < 8 && Nav && !bPut && !Toward.IsNearlyZero(); ++Turn)
			{
				const float Yaw = (Turn % 2 == 0 ? 1.f : -1.f) * 45.f * float((Turn + 1) / 2);
				const FVector Way = Toward.RotateAngleAxis(Yaw, FVector::UpVector);
				for (float Far = 300.f; Far <= 600.f && !bPut; Far += 150.f)
				{
					// (In the war, on the ground under that point: a whole-mission test stood frozen 2.2 m up on a ledge,
					// and a search 2 m round his middle never reached the ground.)
					FVector P = Here + Way * Far;
					FVector Box(100.f, 100.f, 200.f);
					const bool bWar = AZSRaidTerrain::IsWarTheatre();
					const float G = bWar ? AZSRaidTerrain::HeightAt(P.X, P.Y) : 0.f;
					if (bWar)
					{
						P.Z = G + 50.f;
						Box = FVector(100.f, 100.f, 120.f);
					}
					FNavLocation On;
					if (Nav->ProjectPointToNavigation(P, On, Box) && (!bWar || On.Location.Z - G < 120.f))
					{
						Char->TeleportTo(On.Location + FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f), Char->GetActorRotation(), false, true);
						UE_LOG(LogZS, Log, TEXT("Raid bot: no 1.5 m in 20 s at %s; put %.0f m on at %s (the test bot only)."), *Here.ToCompactString(), Far / 100.f, *On.Location.ToCompactString());
						BotNextPath = 0.0;
						bPut = true;
					}
				}
			}
		}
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
		if (D >= BestD || D > Reach || (bMission && BotLeaves(S, D)))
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
	// (Round 6, main: the Dread Commander is not one of the soldiers, so the bot never aimed at him - he fell to the
	// squad's rounds and the bot's strays, 3 minutes in one Berlin test and 15 in the next, with the bot pressed against
	// him the whole time. Now he is a target like any man, and first when he is about as near as the nearest guard.)
	const AZSWarLeader* BossBest = nullptr;
	FVector BossAt = FVector::ZeroVector;
	float BossD = 1.e9f;
	if (bMission && GS->Phase < EZSRaidPhase::Exfil)
	{
		for (TActorIterator<AZSWarLeader> It(GetWorld()); It; ++It)
		{
			const AZSWarLeader* L = *It;
			const float D = L && L->IsAlive() ? FVector::Dist(L->GetActorLocation(), Char->GetActorLocation()) : 1.e9f;
			if (D > Reach || D >= BossD)
			{
				continue;
			}
			FHitResult Hit;
			FCollisionQueryParams Q = SquadQ;
			Q.AddIgnoredActor(L);
			const FVector At = L->GetActorLocation() + FVector(0.f, 0.f, 40.f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, From, At, ECC_Visibility, Q))
			{
				continue;
			}
			BossBest = L;
			BossAt = At;
			BossD = D;
		}
	}
	if (FVector Mark; !Best && bMission && BotMark(Mark))
	{
		// (The man with the telephone; a rifle three hundred metres off: one aimed shot at a time, and never through anybody.)
		const FRotator Want = (Mark - From).Rotation();
		// (With seconds left a person takes the shot a careful one would not: somebody far behind him is no longer a reason to let the whole street go up.
		// And they follow a running man: the slower turn never caught up with him.)
		const bool bNow = GS->OpsClockLabel == TEXT("HE IS SETTING IT OFF");
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, bNow ? 35.f : 12.f));
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, Want.Vector()), -1.0, 1.0)));
		const double D = FVector::Dist(Mark, From);
		Weapons->SetADSHeld(true);
		if (Move) { Move->SetSprintInput(false); }
		const double Past = bNow ? 250.0 : 1200.0;
		const float Room = bNow ? 40.f : 75.f;
		Weapons->SetTriggerHeld(Weapons->GetADSAlpha() > 0.95f && Off < FMath::Clamp((bNow ? 1100.0 : D < 6000.0 ? 500.0 : 1100.0) / D, 0.03, 0.8) && FMath::Fmod(Now, D < 6000.0 ? 0.55 : 1.6) < 0.1 && !IsCivilianInLine(From, Mark + (Mark - From).GetSafeNormal() * Past, Room));
		// (Somebody in the way: he does not stand and wait, he walks to where the shot is clear.)
		auto Foul = [this, &Mark, Past, Room](const FVector& Eye) { return IsCivilianInLine(Eye, Mark + (Mark - Eye).GetSafeNormal() * Past, Room); };
		if (D < 6000.0 && Foul(From))
		{
			if (Now >= BotSideAt)
			{
				BotSideAt = Now + 0.8;
				BotSide = FVector::ZeroVector;
				const FVector Here = Char->GetActorLocation();
				FCollisionQueryParams Q = SquadQ;
				for (const double R : { 200.0, 400.0, 700.0, 1100.0 })
				{
					for (int32 k = 0; k < 16 && BotSide.IsZero(); ++k)
					{
						const FVector Step = FRotator(0.0, k * 22.5, 0.0).Vector() * R, Eye = From + Step;
						FHitResult Hit;
						if (Foul(Eye) || FVector::Dist2D(Eye, Mark) < 500.0) { continue; }
						if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Mark - (Mark - Eye).GetSafeNormal() * 60.0, ECC_Visibility, Q)) { continue; }
						if (GetWorld()->SweepSingleByChannel(Hit, Here + FVector(0.0, 0.0, 25.0), Here + Step + FVector(0.0, 0.0, 25.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.f, 60.f), Q)) { continue; }
						BotSide = Here + Step;
					}
					if (!BotSide.IsZero()) { break; }
				}
				if (BotSide.IsZero() && D > 900.0) { BotSide = Mark; }
			}
			if (!BotSide.IsZero()) { Char->AddMovementInput((BotSide - Char->GetActorLocation()).GetSafeNormal2D()); }
		}
		if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); W && W->GetAmmoInMag() <= 0) { Weapons->RequestReload(); }
		return;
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
	// (Never past a man who is close: he walked by one four metres off, without a shot, and was killed by him.)
	if (bMission && Now < BotAdvanceUntil && !(AZSRaidTerrain::IsSealTheatre() && Best && BestD < 3000.f))
	{
		Best = nullptr;
	}
	// (A charge burning beside him: he drops everything and runs. A whole-mission test in Berlin set the second flak gun's
	// charge, had no marker to go on to, and stood by it till it killed him - 22 Dec.)
	FVector FleeTo = FVector::ZeroVector;
	const bool bFlee = bMission && BotFlee(Char->GetActorLocation(), FleeTo);
	if (bFlee)
	{
		Best = nullptr;
		BossBest = nullptr;
	}
	// (Badly hurt: out of their sight till it comes back, as a person would - fighting only what is on top of him. Until
	// 22 Dec the whole-mission tests were played with -ZSAutoGod and nothing could hurt him; played mortal he stood in the
	// open at 7 of 100 and shot on. The test bot only.)
	bool bHide = false;
	if (const UZSHealthComponent* HC = Char->GetHealthComponent(); bMission && HC && !bFlee && GS->Phase <= EZSRaidPhase::Exfil)
	{
		const float Hp = HC->GetHealth() / FMath::Max(1.f, HC->MaxHealth);
		if (!bBotHurt && Hp < (AZSRaidTerrain::IsSealTheatre() ? 0.78f : 0.5f))      // (four rounds kill him here: he takes cover at the first, as a person does)
		{
			bBotHurt = true;
			BotHurtSince = Now;
			BotHideNext = 0.0;
			UE_LOG(LogZS, Log, TEXT("Raid bot: hurt (%.0f) - getting behind something."), HC->GetHealth());
		}
		else if (bBotHurt && (Hp > (AZSRaidTerrain::IsSealTheatre() ? 0.85f : 0.92f) || Now - BotHurtSince > (AZSRaidTerrain::IsSealTheatre() ? 34.0 : 25.0)))
		{
			bBotHurt = false;
		}
		if (bBotHurt)
		{
			if (Now >= BotHideNext)
			{
				BotHideNext = Now + 1.0;
				bBotHide = BotCover(Char, BotHideAt);
			}
			// (Already down behind something of his own: he stays there and lets it close.)
			if (bBotHide && !(Best && BestD < (AZSRaidTerrain::IsSealTheatre() ? 2200.f : 700.f)) && !(AZSRaidTerrain::IsSealTheatre() && BotFight == 2 && bBotSpot))
			{
				BotFight = 0;
				bHide = true;
				Best = nullptr;
				BossBest = nullptr;
			}
		}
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
	// (Going for the ship, only what is close stops him: in the last mission the drops kept coming and he stood in the
	// square shooting at men 30 m off till the test ran out.)
	// (SEALs: whoever can hit him from 45 m is his business. He ran for the boat past men at 17 to 28 m who shot him dead in eight seconds.)
	if (bMission && Best && GS->Phase >= EZSRaidPhase::Exfil && BestD > (AZSRaidTerrain::IsSealTheatre() ? 4500.f : 1500.f) && !BotHolds())
	{
		Best = nullptr;
	}
	// (And the close ones only for a while: holding for the lift a whole-mission test stood 262 m off the landing zone for
	// five minutes, putting down man after man as they came - 20 Dec. After 8 s of standing to fight on the way out, he
	// walks on for 5 s past whoever is there.)
	if (bMission && GS->Phase >= EZSRaidPhase::Exfil && !BotHolds())
	{
		if (Now < BotWalkOnUntil)
		{
			Best = nullptr;
		}
		else if (!Best)
		{
			BotOutFightSince = -1.0;
		}
		else if (BotOutFightSince < 0.0)
		{
			BotOutFightSince = Now;
		}
		else if (Now - BotOutFightSince > (AZSRaidTerrain::IsSealTheatre() ? 24.0 : 8.0))
		{
			BotWalkOnUntil = Now + 5.0;
			BotOutFightSince = -1.0;
			Best = nullptr;
			UE_LOG(LogZS, Log, TEXT("Raid bot: 8 s fighting on the way out; walking on toward the lift (the test bot only)."));
		}
	}
	// (Gave up on the ammunition and nothing at all left in the gun: nothing to aim, so he keeps walking.)
	if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); bMission && bBotDryGaveUp && W && !W->HasInfiniteReserve() && W->GetReserveAmmo() <= 0 && W->GetAmmoInMag() <= 0)
	{
		Best = nullptr;
	}
	// (Nearly in reach of his blade - two swings are the end of anyone: he turns and runs for two seconds, then fights on.)
	if (BossBest && BossD < 650.f && Now >= BotBossRunUntil)
	{
		BotBossRunUntil = Now + 2.2;
	}
	if (BossBest && Now < BotBossRunUntil)
	{
		const FVector Me = Char->GetActorLocation();
		const FVector Off2D = (Me - BossBest->GetActorLocation()).GetSafeNormal2D();
		FNavLocation On;
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		for (const float Turn : { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f, 120.f, -120.f })
		{
			const FVector Way = Off2D.RotateAngleAxis(Turn, FVector::UpVector);
			FVector HitAt;
			if (Nav && Nav->ProjectPointToNavigation(Me, On, FVector(150.f, 150.f, 250.f)) && !UNavigationSystemV1::NavigationRaycast(GetWorld(), On.Location, On.Location + Way * 700.f, HitAt))
			{
				PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Way.Rotation(), DeltaSeconds, 10.f));
				Weapons->SetTriggerHeld(false);
				Weapons->SetADSHeld(false);
				if (Move) { Move->SetSprintInput(true); }
				Char->AddMovementInput(Way, 1.f);
				return;
			}
		}
	}
	// (The Commander, when he shows: he stands and shoots, as anyone would at the big one walking at him.)
	if (BossBest && (!Best || BossD <= BestD + 800.f))
	{
		const FRotator Want = (BossAt - From).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, 14.f));
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, Want.Vector()), -1.0, 1.0)));
		Weapons->SetADSHeld(BossD > 1200.f);
		const FVector Beyond = BossAt + (BossAt - From).GetSafeNormal() * 1500.f;
		Weapons->SetTriggerHeld(Off < 1.5f && FMath::Fmod(Now, 0.5) < 0.3 && !IsCivilianInLine(From, Beyond, 110.f));
		if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); W && W->GetAmmoInMag() <= 0)
		{
			Weapons->RequestReload();
		}
		if (Move) { Move->SetSprintInput(false); }
		if (Now - BotBossLogAt > 10.0)
		{
			BotBossLogAt = Now;
			UE_LOG(LogZS, Log, TEXT("Raid bot: on the Dread Commander, %.0f m off, %.0f%% of him left."), BossD / 100.f, 100.f * BossBest->GetHealthFraction());
		}
		// (Out of the blade's reach: he gives ground as he shoots, round to whichever side is open.)
		if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()); Nav && BossD < 1100.f)
		{
			const FVector Me = Char->GetActorLocation();
			const FVector Off2D = (Me - BossBest->GetActorLocation()).GetSafeNormal2D();
			for (const float Turn : { 0.f, 35.f, -35.f, 70.f, -70.f, 100.f, -100.f })
			{
				const FVector Way = Off2D.RotateAngleAxis(Turn, FVector::UpVector);
				FVector HitAt;
				FNavLocation On;
				if (Nav->ProjectPointToNavigation(Me, On, FVector(150.f, 150.f, 250.f)) && !UNavigationSystemV1::NavigationRaycast(GetWorld(), On.Location, On.Location + Way * 300.f, HitAt))
				{
					Char->AddMovementInput(Way, 1.f);
					break;
				}
			}
		}
		return;
	}
	bool bToSpot = false;
	const bool bSneak = bMission && BotSneaks();
	if (bSneak && !Best && BotWaits())
	{
		BotCrouch(Char, true);
		Weapons->SetTriggerHeld(false);
		Weapons->SetADSHeld(false);
		if (const AZSWeaponBase* W = Weapons->GetCurrentWeapon(); W && W->GetAmmoInMag() < W->Stats.MagSize / 2) { Weapons->RequestReload(); }
		BotWatchSince = BotStuckSince = -1.0;
		return;
	}
	if (bMission && AZSRaidTerrain::IsSealTheatre() && !bFlee && !bHide && !bDry && !bSneak)
	{
		// (The SEAL raid: he fights the way a careful man would - ZSRaidBotFight.cpp.)
		const int32 What = TickBotFight(Char, Best, BestAt, BestD, DeltaSeconds);
		if (What == 1) { return; }
		bToSpot = What == 2;
		Best = nullptr;
		if (What == 0 && BotWaitsForSquad(Char))
		{
			if (BotWaitSince < 0.0) { BotWaitSince = Now; }
			if (Now - BotWaitSince < 6.0)
			{
				BotCrouch(Char, true);
				Weapons->SetTriggerHeld(false);
				Weapons->SetADSHeld(false);
				BotWatchSince = BotStuckSince = -1.0;
				return;
			}
		}
		else { BotWaitSince = -1.0; }
	}
	if (!(bHide && FVector::Dist2D(Char->GetActorLocation(), BotHideAt) < 70.f)) { if (!bToSpot || BotFight == 1) { BotCrouch(Char, bSneak); } }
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
		// (Never with a civilian on the line: he waits for the shot to clear, like anyone on the team.)
		// (And not with one behind him either: a miss carries on, and a round can go through.)
		Weapons->SetTriggerHeld(Off < 1.0f && FMath::Fmod(Now, 0.5) < 0.3 && !BotFoul(From, BestAt));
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
	case EZSRaidPhase::Exfil: Goal = BotExfilGoal(); break;
	default: Goal = BotGoal(); break;
	}
	if (bDry)
	{
		float Nearest = 1.e12f;
		for (const FVector& Tin : GetAmmoPoints())
		{
			if (const float D2 = FVector::DistSquared2D(Tin, Char->GetActorLocation()); D2 < Nearest)
			{
				Nearest = D2;
				Goal = FVector(Tin.X, Tin.Y, 0.f);
			}
		}
	}
	if (bFlee)
	{
		Goal = FleeTo;
	}
	if (bToSpot) { Goal = BotSpot; }
	else if (!bHide && !bFlee && bMission && AZSRaidTerrain::IsSealTheatre() && Now - BotContactAt > 2.5 && !bBotHurt)
	{
		// (A man of his down within reach and nobody shooting: he goes and gets him up - three seconds beside him.)
		const AZSRaidSoldier* Lies = nullptr;
		float Near = 4500.f;
		for (const AZSRaidSoldier* S : Squad)
		{
			const float D = S && S->IsDown() ? FVector::Dist2D(S->GetDownLocation(), Char->GetActorLocation()) : 1.e9f;
			if (D < Near) { Near = D; Lies = S; }
		}
		if (Lies)
		{
			if (Near < 190.f)
			{
				BotCrouch(Char, true);
				Weapons->SetTriggerHeld(false);
				Weapons->SetADSHeld(false);
				BotWatchSince = BotStuckSince = -1.0;
				return;
			}
			Goal = Lies->GetDownLocation();
		}
	}
	if (bHide)
	{
		Goal = BotHideAt;
		if (FVector::Dist2D(Char->GetActorLocation(), BotHideAt) < 70.f)
		{
			if (Move) { Move->SetSprintInput(false); }
			if (AZSRaidTerrain::IsSealTheatre()) { BotCrouch(Char, true); }
			BotWatchSince = -1.0;   // (waiting on purpose: neither of the stuck checks is to move him)
			BotStuckSince = -1.0;
			BotStuckAt = FVector(1.e9f, 1.e9f, 0.f);
			return;   // (behind it: he waits)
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
		// (Round the corner only once the way beyond it is open: at the head of the hospital's stairs he pushed at the railing for four minutes, till the bomb went off.)
		FVector Shut;
		if (AZSRaidTerrain::IsSealTheatre() && FVector::Dist2D(Feet, BotPath[BotPathIndex]) > 28.f && UNavigationSystemV1::NavigationRaycast(GetWorld(), Feet, BotPath[BotPathIndex + 1], Shut)) { break; }
		++BotPathIndex;
	}
	const FVector Next = BotPath.IsValidIndex(BotPathIndex) ? BotPath[BotPathIndex] : Goal;
	FVector Step = Next - Feet;
	Step.Z = 0.f;
	// (Short of the body over the confirm, and of Mule's hull at the mount-up, as a player stops: walking on to the
	// point itself, the test stood on the Broker and pressed the camera into the armour.)
	// (On the same floor: with the Broker dead upstairs, stopping under him on the floor below stalled the run.)
	const bool bShort = (GS->Phase == EZSRaidPhase::Confirm && FVector::Dist2D(Feet, Goal) < 170.f && FMath::Abs(Char->GetActorLocation().Z - Goal.Z) < 200.f)
		|| (GS->Phase == EZSRaidPhase::Exfil && GS->bMuleWaiting && !bToSpot && FVector::Dist2D(Feet, Goal) < (AZSRaidTerrain::IsSealTheatre() ? 190.f : 450.f));
	if (bShort)
	{
		Step = FVector::ZeroVector;
	}
	// (The path done at his feet with the goal still a few metres off on the same level - a codex orb in a gap of the
	// navigation mesh held a whole-mission test 2.5 m short of it for sixteen minutes, and the stuck check below needs a
	// step to take: straight at the goal, and the stuck check takes over if something is really in the way.)
	else if (Step.SizeSquared() < FMath::Square(25.f))
	{
		const float Left2D = FVector::Dist2D(Feet, Goal);
		if (Left2D > 120.f && Left2D < 600.f && FMath::Abs(Goal.Z - Feet.Z) < 250.f)
		{
			Step = Goal - Feet;
			Step.Z = 0.f;
		}
	}
	// (Up on a roof or a wall top with no way down on the navigation mesh: a whole-mission test chased a soldier up onto
	// one and stood there through the exfil, its path only the spot it stood on - so the stuck check below, which needs
	// a step to take, never ran. In the war, more than 2.5 m over the ground with a goal on the ground and no nearer it
	// for 6 s, he is put on the ground close by, toward the goal if he can be. The test bot only.)
	if (AZSRaidTerrain::IsWarTheatre() || (AZSRaidTerrain::IsSealTheatre() && BotPath.Num() <= 2 && FVector::Dist2D(Feet, Next) < 150.f))
	{
		const float OverGround = Feet.Z - AZSRaidTerrain::HeightAt(Feet.X, Feet.Y);
		const float ToGoal = FVector::Dist2D(Feet, Goal);
		const bool bGoalLow = Goal.Z - AZSRaidTerrain::HeightAt(Goal.X, Goal.Y) < 150.f;
		if (OverGround > 170.f && ToGoal > 300.f && bGoalLow)   // (250 to 170: a whole-mission test stood frozen on a ledge 2.2 m up)
		{
			if (BotHighSince < 0.0 || ToGoal < BotHighBest - 100.f)
			{
				BotHighSince = Now;
				BotHighBest = ToGoal;
			}
			else if (Now - BotHighSince > 6.0)
			{
				BotHighSince = -1.0;
				UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
				const FVector Toward = (Goal - Feet).GetSafeNormal2D();
				bool bPut = false;
				for (int32 Turn = 0; Turn < 8 && Nav && !bPut; ++Turn)
				{
					// (Toward the goal first, then either side of it, then back.)
					const float Yaw = (Turn % 2 == 0 ? 1.f : -1.f) * 45.f * float((Turn + 1) / 2);
					const FVector Way = Toward.RotateAngleAxis(Yaw, FVector::UpVector);
					for (int32 k = 1; k <= 10 && !bPut; ++k)
					{
						const FVector P = Feet + Way * (200.f * k);
						const float G = AZSRaidTerrain::HeightAt(P.X, P.Y);
						FNavLocation On;
						if (Nav->ProjectPointToNavigation(FVector(P.X, P.Y, G + 50.f), On, FVector(150.f, 150.f, 120.f)) && On.Location.Z - G < 120.f)
						{
							Char->TeleportTo(On.Location + FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f), Char->GetActorRotation(), false, true);
							UE_LOG(LogZS, Log, TEXT("Raid bot: up %.0f m with no way down at %s; put on the ground at %s (the test bot only)."), OverGround / 100.f, *Feet.ToCompactString(), *On.Location.ToCompactString());
							BotNextPath = 0.0;
							bPut = true;
						}
					}
				}
				if (!bPut)
				{
					UE_LOG(LogZS, Warning, TEXT("Raid bot: up %.0f m at %s and no ground near to put him on."), OverGround / 100.f, *Feet.ToCompactString());
				}
			}
		}
		else
		{
			BotHighSince = -1.0;
		}
	}
	// (Stuck against something the path runs through - our own tank parked at the gate held a whole-mission test against
	// its side for minutes: after two seconds without getting anywhere, step off sideways and back for two and a half seconds.)
	if (Step.SizeSquared() > FMath::Square(25.f))
	{
		if (FVector::Dist2D(Feet, BotStuckAt) > 60.f)
		{
			BotStuckAt = Feet;
			BotStuckSince = Now;
		}
		else if (BotStuckSince > 0.0 && Now - BotStuckSince > 2.0 && Now >= BotSidestepUntil)
		{
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Step.GetSafeNormal()) * (FMath::RandBool() ? 1.f : -1.f);
			BotSidestep = (Side - Step.GetSafeNormal() * 0.6f).GetSafeNormal();
			BotSidestepUntil = Now + 2.5;
			BotStuckSince = Now;
			UE_LOG(LogZS, Log, TEXT("Raid bot: stuck at %s; stepping round."), *Feet.ToCompactString());
			AZSWarTown::ExplainStuck(Char, Step);   // (round 6, map: what stopped him - a man, a tank, the ground, an invisible wall)
			// (Up on a heap of debris between two props, a whole-mission test stepped round for minutes, two short of the
			// quota: the second time in the same place he jumps as well, and the fifth he is put on his path.)
			if (FVector::Dist2D(Feet, BotStuckFirst) > 200.f)
			{
				BotStuckFirst = Feet;
				BotStuckTries = 0;
			}
			++BotStuckTries;
			if (BotStuckTries >= 2)
			{
				Char->Jump();
			}
			if (BotStuckTries >= 5)
			{
				FVector To = BotPath.IsValidIndex(BotPathIndex) ? BotPath[BotPathIndex] : Goal;
				// (Up on a desk the mesh nearest his feet was the roof's: his way starts from the floor he is on.)
				if (AZSRaidTerrain::IsSealTheatre() && FMath::Abs(To.Z - Feet.Z) > 150.f) { To = FVector(Feet.X, Feet.Y, Feet.Z - 100.f); }
				if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
				{
					FNavLocation On;
					// (A little short of the path point, toward where he stands: not into whatever the point is round.)
					const FVector Short = To + (Feet - To).GetSafeNormal2D() * FMath::Min(150.f, FVector::Dist2D(Feet, To) * 0.5f);
					if (Nav->ProjectPointToNavigation(Short, On, FVector(200.f, 200.f, AZSRaidTerrain::IsSealTheatre() ? 120.f : 300.f)))
					{
						To = On.Location;
					}
				}
				Char->TeleportTo(To + FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f), Char->GetActorRotation(), false, true);
				BotStuckTries = 0;
				BotSidestepUntil = -1.0;
				UE_LOG(LogZS, Log, TEXT("Raid bot: wedged at %s; put on his path at %s (the test bot only)."), *Feet.ToCompactString(), *To.ToCompactString());
			}
		}
	}
	if (Now < BotSidestepUntil)
	{
		Step = BotSidestep * 100.f;
	}
	if (Step.SizeSquared() > FMath::Square(25.f))
	{
		Step.Normalize();
		Char->AddMovementInput(Step, 1.f);
		// (In the valley he goes at his team's pace, looking, and runs only for cover or with the drive in his pocket.)
		const bool bRun = AZSRaidTerrain::IsSealTheatre() ? bToSpot || bHide || (GS->Phase == EZSRaidPhase::Exfil && FVector::Dist2D(Feet, Goal) > 1500.f && Now - BotContactAt > 8.0) : FVector::Dist2D(Feet, Goal) > 1500.f;
		if (Move) { Move->SetSprintInput(bRun && !bSneak); }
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
