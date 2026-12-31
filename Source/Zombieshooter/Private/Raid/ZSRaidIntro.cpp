// Before the team's boots hit the sand: the commander's briefing, then the ride in. (Part of AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Components/StaticMeshComponent.h"
#include "Raid/ZSRaidLayout.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "UI/ZSHUD.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Zombieshooter.h"

namespace
{
	/** "Go again" from the end screen goes straight in: the man has heard the briefing. (Lives across the restart.) */
	bool GRaidSkipIntroOnce = false;
}

void AZSGameMode_Raid::SkipIntroNextTime()
{
	GRaidSkipIntroOnce = true;
}

bool AZSGameMode_Raid::IsBriefing() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return GS && GS->Phase == EZSRaidPhase::Briefing;
}

bool AZSGameMode_Raid::TickIntro(float DeltaSeconds)
{
	// True while the intro has the game (the mission has not begun).
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC || IntroStage >= 3)
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (IntroStage == 0)
	{
		if (Now < 0.3f)
		{
			return true;
		}
		bool bIntro = !GRaidSkipIntroOnce;
		GRaidSkipIntroOnce = false;
#if !UE_BUILD_SHIPPING
		// Automated runs go straight to the mission unless they ask for the intro.
		// (-ZSAutoShot=T and its kin carry a value, so they are looked for as text.)
		if ((FCString::Stristr(FCommandLine::Get(), TEXT("-ZSAuto")) && !FParse::Param(FCommandLine::Get(), TEXT("ZSRaidIntro"))) || FParse::Param(FCommandLine::Get(), TEXT("ZSRaidNoIntro"))
			|| FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty")))
		{
			bIntro = false;
		}
#endif
		GS->bIntroPending = false;
		if (!bIntro)
		{
			EndIntro();   // (also gives him his controls, if a menu opened and closed in the first instant kept them back)
			return false;
		}
		IntroStage = 1;
		GS->Phase = EZSRaidPhase::Briefing;
		GS->BriefingPage = 0;
		GS->BriefingPageTime = Now;
		GS->BriefingPageReadTime = AZSRaidTerrain::IsSealTheatre() ? 3.4f : AZSHUD::RaidBriefingPageLength(0, GS);
		Me->DisableInput(PC);
		if (UZSWeaponComponent* W = Me->GetWeaponComponent())
		{
			W->SetTriggerHeld(false);   // (whatever he was holding down as the level came up)
			W->SetADSHeld(false);
		}
		UE_LOG(LogZS, Log, TEXT("Raid phase: briefing"));
		return true;
	}
	if (IntroStage == 1)
	{
		return true;   // (the pages turn on ENTER / A: AdvanceBriefing)
	}
	// Stage 2: the ride in. Mule over the dunes at dusk, the team in the back; it brakes behind the last ridge, they
	// get out, it goes. Then his own eyes.
	const float T = Now - GS->InsertionTime;
	if (!Truck)
	{
		// (No truck: nothing to watch.)
		EndIntro();
		return false;
	}
	if (InsertionBeat == 0 && T > 5.9f)
	{
		Radio(TEXT("MULE"), TEXT("Two minutes, Kestrel. Lights are off. Hold on to something."));
		InsertionBeat = 1;
	}
	if (InsertionBeat == 1 && T > 10.4f)
	{
		Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. Target is still on site. Nothing moving outside the wall."));
		InsertionBeat = 2;
	}
	if (InsertionBeat < 3 && Truck->IsStopped() && (bInsertionSkipped || Now - DismountTime > 0.5))
	{
		Dismount();
	}
	else if (InsertionBeat < 3 && !Truck->IsStopped())
	{
		DismountTime = Now;   // (half a second at rest before the tailgate drops)
	}
	const double Since = Now - DismountTime;
	if (InsertionBeat == 3 && Since > (bInsertionSkipped ? 0.1 : 1.7))
	{
		// Mule turns for home, and waits out there for the word.
		// (Straight on for a few metres first, the way it is pointing: no pivot on the spot.)
		const FVector2D Stop(Truck->GetActorLocation().X, Truck->GetActorLocation().Y);
		const FVector2D Nose(Truck->GetActorForwardVector().GetSafeNormal2D());
		Truck->StartRun({ Stop, Stop + Nose * 650.f, Stop + FVector2D(1350.f, 700.f), Stop + FVector2D(1850.f, 1680.f), Stop + FVector2D(950.f, 2980.f), Stop + FVector2D(-2350.f, 3680.f),
			Stop + FVector2D(-9850.f, 4080.f), Stop + FVector2D(-21850.f, 4680.f) }, 1400.f, false);
		Truck->SetHideWhenStopped(true);
		InsertionBeat = 4;
	}
	if (InsertionBeat == 4 && Since > (bInsertionSkipped ? 0.2 : 3.0))
	{
		PC->SetViewTargetWithBlend(Me, bInsertionSkipped ? 0.f : 1.2f, VTBlend_EaseInOut, 2.f);
		if (bInsertionSkipped && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		GS->InsertionOutTime = Now;
		InsertionBeat = 5;
	}
	if (InsertionBeat == 5 && Since > (bInsertionSkipped ? 0.3 : 4.3))
	{
		EndIntro();
		return false;
	}
	UpdateInsertionCamera(T);
	return true;
}

void AZSGameMode_Raid::EndIntro()
{
	// His own eyes and his own hands again, whatever state the ride was in.
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (IntroStage == 2 && InsertionBeat < 3)
	{
		Dismount();   // (however the ride ended, nobody is left kneeling in the back of it)
	}
	IntroStage = 3;
	if (GS && (GS->Phase == EZSRaidPhase::Briefing || GS->Phase == EZSRaidPhase::Insertion))
	{
		GS->Phase = EZSRaidPhase::Approach;   // (the mission sets its own phase when it starts; the empty desert has none)
	}
	if (Me && PC)
	{
		if (PC->GetViewTarget() != Me)
		{
			PC->SetViewTarget(Me);
		}
		const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PC);
		if (!(ZPC && ZPC->IsMenuOpen()))
		{
			Me->EnableInput(PC);   // (with a menu open, closing it gives him his input back)
		}
	}
	if (IntroCam)
	{
		IntroCam->Destroy();
		IntroCam = nullptr;
	}
}

bool AZSGameMode_Raid::IsInsertion() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	return GS && GS->Phase == EZSRaidPhase::Insertion && IntroStage == 2;
}

void AZSGameMode_Raid::BeginInsertion()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const float Now = GetWorld()->GetTimeSeconds();
	IntroStage = 2;
	InsertionBeat = 0;
	InsertionShot = -1;
	DismountTime = Now;
	bInsertionSkipped = false;
	GS->Phase = EZSRaidPhase::Insertion;
	GS->InsertionTime = Now;
	GS->InsertionOutTime = -100.f;
	GS->bDismounted = false;
	UE_LOG(LogZS, Log, TEXT("Raid phase: insertion"));
	if (!Me || !PC)
	{
		return;
	}
	// Mule: up the track from the south, and it stops beside where the team will stand.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// (Up the worn track: the points below lie on it, whatever the drop-off. Nineteen seconds or so at speed.)
	const FVector2D TrackIn[] = { FVector2D(-46000.f, -1860.f), FVector2D(-38500.f, -930.f), FVector2D(-31000.f, 0.f), FVector2D(-23500.f, 450.f) };
	Truck = GetWorld()->SpawnActor<AZSRaidTruck>(AZSRaidTruck::StaticClass(), FTransform(FVector(TrackIn[0] + FVector2D(500.f, 0.f), 0.f)), Params);
	if (Truck && !Truck->HasBody())
	{
		UE_LOG(LogZS, Warning, TEXT("Raid: the truck's model is missing: no ride in."));
		Truck->Destroy();
		Truck = nullptr;
	}
	if (!Truck)
	{
		return;
	}
	AddTickPrerequisiteActor(Truck);   // (the camera in the bed reads where the truck is this frame)
	{
		// (Its parts stay loaded after it drives off: it comes back for the extraction.)
		TArray<UStaticMeshComponent*> Meshes;
		Truck->GetComponents(Meshes);
		for (const UStaticMeshComponent* M : Meshes)
		{
			if (M && M->GetStaticMesh()) { KeptAssets.AddUnique(M->GetStaticMesh()); }
		}
	}
	const FVector2D Stop = ZSRaidLayout::DropOff + FVector2D(-150.f, 540.f);
	Truck->StartRun({ TrackIn[0], TrackIn[1], TrackIn[2], TrackIn[3], ZSRaidLayout::DropOff + FVector2D(-3500.f, 800.f), Stop }, 1600.f, true);
	// The team in the back.
	SpawnSquad();
	Truck->Seat(Me, 2);
	int32 SeatIndex = 0;
	for (AZSRaidSoldier* S : Squad)
	{
		if (S)
		{
			S->SetRiding(true);
			Truck->Seat(S, SeatIndex == 2 ? 3 : SeatIndex);
			++SeatIndex;
		}
	}
	// And something to watch it through.
	IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Truck->GetActorTransform(), Params);
	if (IntroCam)
	{
		IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		UpdateInsertionCamera(0.f);
		PC->SetViewTarget(IntroCam);
	}
}

void AZSGameMode_Raid::Dismount()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me)
	{
		return;
	}
	// Out: the leader where the mission starts him, his men in their wedge behind him, all looking at the target.
	const FVector Drop(ZSRaidLayout::DropOff.X, ZSRaidLayout::DropOff.Y, AZSRaidTerrain::HeightAt(ZSRaidLayout::DropOff.X, ZSRaidLayout::DropOff.Y));
	AZSRaidTruck::Unseat(Me, Drop, 0.f);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetControlRotation(FRotator(0.f, 0.f, 0.f));
	}
	for (int32 i = 0; i < Squad.Num(); ++i)
	{
		if (Squad[i])
		{
			AZSRaidTruck::Unseat(Squad[i], SquadStartPlace(i), 0.f);
		}
	}
	InsertionBeat = 3;
	DismountTime = GetWorld()->GetTimeSeconds();
	GS->bDismounted = true;
	// (The garrison takes its posts on this cut, not on the first frame he has his hands back.)
	if (!FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty")))
	{
		SpawnGarrison();
		SpawnCivilians();
	}
	Radio(TEXT("MULE"), TEXT("This is you. Call DELTA and I come and get you. Good hunting."));
	UE_LOG(LogZS, Log, TEXT("Raid insertion: dismounted %.1f s in%s."), GetWorld()->GetTimeSeconds() - GS->InsertionTime, bInsertionSkipped ? TEXT(" (skipped)") : TEXT(""));
}

void AZSGameMode_Raid::SkipInsertion()
{
	if (IntroStage != 2 || !Truck || bInsertionSkipped || InsertionBeat >= 4)
	{
		return;
	}
	bInsertionSkipped = true;
	if (InsertionBeat < 3)
	{
		Truck->FinishRun();
	}
}

void AZSGameMode_Raid::UpdateInsertionCamera(float T)
{
	if (!IntroCam || !Truck)
	{
		return;
	}
	const FVector At = Truck->GetActorLocation();
	const FVector Fwd = Truck->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	const float Time = GetWorld()->GetTimeSeconds();
	FVector Cam, Look;
	float Fov = 50.f, Roll = 0.f;
	const int32 Shot = InsertionBeat >= 3 ? 3 : (T < 6.f ? 0 : (T < 11.2f ? 1 : 2));
	if (Shot != InsertionShot)
	{
		InsertionShot = Shot;
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->SetGameCameraCutThisFrame();   // (no smearing of the last shot into this one)
		}
	}
	if (InsertionBeat >= 3)
	{
		// On the ground: low behind the team, the truck beyond them, the ridge and the last light beyond that.
		const FVector Drop(ZSRaidLayout::DropOff, 0.f);
		const float Push = FMath::Clamp(float(Time - DismountTime) / 4.f, 0.f, 1.f);
		Cam = Drop + FVector(-1080.f + 160.f * Push, -360.f, 0.f);
		Look = Drop + FVector(200.f, 240.f, 0.f);
		Cam.Z = AZSRaidTerrain::HeightAt(Cam.X, Cam.Y) + 95.f;
		Look.Z = AZSRaidTerrain::HeightAt(Look.X, Look.Y) + 110.f;
		Fov = 52.f;
	}
	else if (T < 6.f)
	{
		// From the side of the track, a long lens following it in.
		const FVector Ahead = Truck->GetPathPoint(11200.f);
		const FVector Way = (Truck->GetPathPoint(11400.f) - Truck->GetPathPoint(11000.f)).GetSafeNormal2D();
		Cam = Ahead + FVector::CrossProduct(FVector::UpVector, Way) * -820.f;
		Cam.Z = AZSRaidTerrain::HeightAt(Cam.X, Cam.Y) + 105.f;
		Look = At + FVector(0.f, 0.f, 95.f);
		Fov = 34.f;
	}
	else if (T < 11.2f && Truck->IsArmoured())
	{
		// Up through the commander's hatch: over the hull and the gun mount, the dunes running at it.
		const FVector S = Truck->GetSize();
		Cam = Truck->GetActorTransform().TransformPosition(FVector(-S.X * 0.12f, -S.Y * 0.16f, S.Z + 62.f));
		Look = Cam + Fwd * 1400.f - FVector(0.f, 0.f, 190.f);
		Roll = Truck->GetActorRotation().Roll * 0.7f;
		Cam += FVector(0.f, 0.f, 1.6f * FMath::Sin(Time * 9.f));
		Fov = 62.f;
	}
	else if (T < 11.2f)
	{
		// In the back with them: over their heads and the cab, at where they are going.
		Cam = Truck->GetActorTransform().TransformPosition(FVector(-330.f, 46.f, 232.f));
		Look = Cam + Fwd * 1000.f - FVector(0.f, 0.f, 150.f);
		Roll = Truck->GetActorRotation().Roll * 0.6f;
		Cam += FVector(0.f, 0.f, 1.2f * FMath::Sin(Time * 11.f));
		Fov = 66.f;
	}
	else
	{
		// Ahead and to one side, looking back at it as it brakes.
		Cam = At + Fwd * (700.f + Truck->GetDistanceLeft() * 0.25f) - Right * 520.f;
		Cam.Z = AZSRaidTerrain::HeightAt(Cam.X, Cam.Y) + 120.f;
		Look = At + FVector(0.f, 0.f, 85.f);
		Fov = 44.f;
	}
	FRotator Rot = (Look - Cam).Rotation();
	// (A hand-held camera: it breathes.)
	Rot.Pitch += 0.25f * FMath::Sin(Time * 1.7f);
	Rot.Yaw += 0.3f * FMath::Sin(Time * 1.1f + 2.f);
	Rot.Roll = Roll;
	IntroCam->SetActorLocationAndRotation(Cam, Rot);
	IntroCam->GetCameraComponent()->SetFieldOfView(Fov);
}

void AZSGameMode_Raid::AdvanceBriefing(bool bAll)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IntroStage != 1)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// A first press finishes the page that is still being read out; the next one turns it.
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (One page of orders; the key works once the valley is ready.)
		if (bAll || Now - GS->BriefingPageTime >= GS->BriefingPageReadTime) { BeginInsertion(); }
		return;
	}
	if (!bAll && Now - GS->BriefingPageTime < GS->BriefingPageReadTime)
	{
		GS->BriefingPageTime = Now - 1000.f;
		return;
	}
	if (!bAll && GS->BriefingPage + 1 < AZSGameState_Raid::BriefingPages)
	{
		++GS->BriefingPage;
		GS->BriefingPageTime = Now;
		GS->BriefingPageReadTime = AZSHUD::RaidBriefingPageLength(GS->BriefingPage, GS);
		return;
	}
	BeginInsertion();
}
