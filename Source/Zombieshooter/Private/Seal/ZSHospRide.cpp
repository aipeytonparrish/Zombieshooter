// AMBER WARD's way in: two hummers up the avenue under the smoke, as far as the roadblock; the team out from behind them.

#include "Raid/ZSGameMode_Raid.h"
#include "Seal/ZSGameMode_Hosp.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ZSPlayerCharacter.h"
#include "Raid/ZSRaidSoldier.h"
#include "Seal/ZSSealDust.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSStreetLife.h"
#include "Seal/ZSSealMenus.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarHospRide(TEXT("zs.Hosp.Ride"), 1, TEXT("AMBER WARD: 1 = the film of the drive in; 0 = a cut to black, and he is there."));

namespace
{
	constexpr float Cruise = 850.f, Rolling = 13.f, BrakeFor = 2.6f, MarketAt = 5.2f, LowAt = 9.f, InsideAt = 11.6f, StopAt = Rolling + BrakeFor, LastSecond = 24.f;
	/** How far it still has to go, T seconds in (cm), and how fast it goes. */
	float ToGo(float T) { const float B = FMath::Clamp(StopAt - T, 0.f, BrakeFor); return FMath::Max(0.f, Rolling - T) * Cruise + Cruise * B * B / (2.f * BrakeFor); }
	float SpeedAt(float T) { return T < Rolling ? Cruise : Cruise * FMath::Clamp((StopAt - T) / BrakeFor, 0.f, 1.f); }
}

void AZSGameMode_Hosp::ParkCars()
{
	if (Cars.Num() > 0) { return; }
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Seal/Props/SM_hp_hummer.SM_hp_hummer"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh) { return; }
	for (const TCHAR* Name : { TEXT("car0"), TEXT("car1") })
	{
		const FZSSealLayout& L = AZSSealMap::Layout();
		FVector At = L.Point(Name);
		At.Z = AZSSealMap::HeightAt(At.X, At.Y);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), At, FRotator(0.f, 180.f, 0.f), Params))      // (the scan's nose is at its -X)
		{
			A->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(Mesh);
			A->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
			Cars.Add(A);
			CarStops.Add(At);
		}
	}
}

void AZSGameMode_Hosp::BeginInsertion()
{
	Super::BeginInsertion();
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC || Cars.Num() < 2 || CVarHospRide.GetValueOnGameThread() == 0) { return; }
	bDriving = true;
	bInsertionSkipped = false;
	bSkipKeyFresh = false;
	TalkBeat = 0;
	CameraShot = -1;
	OutBeat = 0;
	GS->InsertionOutTime = -100.f;
	GS->bDismounted = false;
	Me->DisableInput(PC);
	SpawnSquad();
	RideAlong(Me, true);
	if (!Double) { Double = SpawnSoldier(EZSRaidTeam::Seal, Me->GetActorLocation(), 0.f, GetPlayerBody(), ZSSealMenus::Primary(this), FText::GetEmpty()); }
	if (Double) { Double->SetCanBeDamaged(false); }
	for (AZSRaidSoldier* S : Riders()) { S->SetRiding(true); S->SetActorHiddenInGame(true); if (S->GetGun()) { S->GetGun()->SetActorHiddenInGame(true); } }
	RoadDust = NewObject<UZSSealDust>(this);
	RoadDust->RegisterComponent();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Me->GetActorTransform(), Params);
	if (IntroCam)
	{
		IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		RideCamera(0.f);
		PC->SetViewTarget(IntroCam);
	}
}

TArray<AZSRaidSoldier*> AZSGameMode_Hosp::Riders() const
{
	TArray<AZSRaidSoldier*> Out;
	for (AZSRaidSoldier* S : Squad) { if (IsValid(S)) { Out.Add(S); } }
	if (IsValid(Double)) { Out.Add(Double); }
	return Out;
}

void AZSGameMode_Hosp::SkipInsertion()
{
	if (bDriving && IntroStage == 2) { bInsertionSkipped = true; }
}

void AZSGameMode_Hosp::RideCamera(float T)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!IntroCam || Cars.Num() < 2 || !PC) { return; }
	const int32 Shot = T < MarketAt ? 3 : T < LowAt ? 4 : T < InsideAt ? 0 : T < StopAt ? 1 : 2;
	const FVector Car = Cars[0]->GetActorLocation();
	FVector Eye, To;
	float Fov = 50.f;
	if (Shot == 3)
	{
		// From over the roofs, coming down behind them: the city, as far as there is any.
		const float K = FMath::SmoothStep(0.f, MarketAt + 1.f, T);
		Eye = FVector(Car.X - 3000.0, -150.0, FMath::Lerp(3600.0, 1150.0, double(K)));
		To = Eye + FVector(10000.0, 250.0, FMath::Lerp(-2300.0, -900.0, double(K)));
		Fov = 66.f;
	}
	else if (Shot == 4)
	{
		// From between the stalls on the market's pavement, as they go by.
		Eye = FVector(-25300.0, 1250.0, 172.0);
		To = Car + FVector(120.0, 0.0, 120.0);
		Fov = 58.f;
	}
	else if (Shot == 0)
	{
		// At the roadside, low, the burning wells behind them.
		Eye = CarStops[0] + FVector(-1750.0, 470.0, 78.0);
		To = Car + FVector(0.0, -60.0, 130.0);
		Fov = 42.f;
	}
	else if (Shot == 1)
	{
		// Over the bonnet: where they are going.
		Eye = Car + FVector(-60.0, -70.0, 262.0) + FVector(0.0, 0.0, 1.6 * FMath::Sin(T * 9.f));
		To = Car + FVector(6000.0, -300.0, 420.0);
		Fov = 64.f;
	}
	else
	{
		const float K = FMath::Clamp((T - StopAt) / 6.f, 0.f, 1.f);
		Eye = CarStops[0] + FMath::Lerp(FVector(880.0, -760.0, 120.0), FVector(980.0, -700.0, 112.0), double(K));
		To = CarStops[0] + FVector(40.0, -190.0, 95.0);
		Fov = 50.f;
	}
	const bool bCut = Shot != CameraShot;
	CameraShot = Shot;
	IntroCam->SetActorLocationAndRotation(Eye, (To - Eye).Rotation());
	IntroCam->GetCameraComponent()->SetFieldOfView(Fov);
	if (bCut && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

bool AZSGameMode_Hosp::TickIntro(float DeltaSeconds)
{
	if (IntroStage != 2 || !bDriving)
	{
		const bool bOn = Super::TickIntro(DeltaSeconds);
		if (bOn && !bAsleep && Squad.Num() > 0) { bAsleep = true; SleepValley(true); }      // (no war while the orders are on the screen)
		return bOn;
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC) { return Super::TickIntro(DeltaSeconds); }
	const float T = GetWorld()->GetTimeSeconds() - GS->InsertionTime;
	const bool bKey = PC->IsInputKeyDown(EKeys::Enter) || PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
	bSkipKeyFresh |= !bKey;
	GS->SkipHold = bKey && bSkipKeyFresh ? FMath::Min(1.f, GS->SkipHold + DeltaSeconds / 0.67f) : 0.f;
	if (GS->SkipHold >= 1.f) { SkipInsertion(); }
	const float Now = bInsertionSkipped ? LastSecond : T, Gap = ToGo(Now);
	// ---- The cars ----
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		const float Lag = i * 260.f * FMath::Min(1.f, Gap / 2600.f);      // (the second closes up as they stop)
		FVector P = CarStops[i] - FVector(Gap + Lag, 0.0, 0.0);
		P.Z = AZSSealMap::HeightAt(P.X, P.Y);
		const float V = SpeedAt(Now), Dive = Now > Rolling && Now < StopAt ? -1.3f : 0.f;
		Cars[i]->SetActorLocationAndRotation(P, FRotator(-Dive + 0.35f * FMath::Sin(Now * 7.f + i) * V / Cruise, 180.f, 0.5f * FMath::Sin(Now * 5.3f + i * 2.f) * V / Cruise));
		if (RoadDust && V > 60.f && FMath::FRand() < DeltaSeconds * 16.f * V / Cruise) { RoadDust->Puff(P + FVector(-230.0, FMath::FRandRange(-90.f, 90.f), 25.0), FVector(-60.0, FMath::FRandRange(-40.f, 40.f), 45.0), 90.f, 420.f, 2.4f, 0.4f); }
	}
	struct FTalk { float At; const TCHAR* Who; const TCHAR* Line; };
	static const FTalk Talk[] = {
		{ 2.2f, TEXT("BRICK"), TEXT("Look at that sky. It is noon, and I cannot find the sun.") },
		{ 11.9f, TEXT("MAKO"), TEXT("Hold on. Roadblock at the crossing. We walk from here.") } };
	if (!bInsertionSkipped && TalkBeat < UE_ARRAY_COUNT(Talk) && T > Talk[TalkBeat].At) { Radio(Talk[TalkBeat].Who, Talk[TalkBeat].Line); ++TalkBeat; }
	Backdrop(TEXT("ZS_TruckEngine"), bInsertionSkipped ? 0.f : FMath::GetMappedRangeValueClamped(FVector2f(0.f, Cruise), FVector2f(0.28f, 0.9f), SpeedAt(Now)));
	// ---- Out, from behind them ----
	const FVector Start = AZSSealMap::Layout().Point(TEXT("start"));
	if (OutBeat == 0 && Now >= StopAt)
	{
		OutBeat = 1;
		// (Shots at the roadblock: everyone who was on the avenue runs, past them and into the side streets.)
		if (Life) { Life->Scare(FVector(-13500.0, 0.0, 0.0), 9000.f); }
		const FVector From[] = { CarStops[0] + FVector(-340.0, 150.0, 0.0), CarStops[1] + FVector(-340.0, 20.0, 0.0), CarStops[1] + FVector(-470.0, -60.0, 0.0) };
		int32 i = 0;
		for (AZSRaidSoldier* S : Riders())
		{
			FVector P = S == Double ? CarStops[0] + FVector(-330.0, -60.0, 0.0) : From[FMath::Min(i++, 2)];
			P.Z = AZSSealMap::HeightAt(P.X, P.Y);
			S->SetActorTickEnabled(true);
			S->GetCharacterMovement()->SetComponentTickEnabled(true);
			S->SetHoldFire(true);
			AZSSealHelo::Unseat(S, P, 0.f);
			if (S != Double) { S->SetRiding(true); }      // (walked by the film until he is himself again)
			S->SetActorHiddenInGame(false);
			if (S->GetGun()) { S->GetGun()->SetActorHiddenInGame(false); }
		}
		if (Double) { Double->HoldStill(0.25f, false); }
	}
	if (OutBeat == 1 && !bInsertionSkipped)
	{
		const FVector Spots[] = { Start + FVector(-330.0, 330.0, 0.0), Start + FVector(-420.0, -300.0, 0.0), Start + FVector(-640.0, 60.0, 0.0) };
		for (int32 i = 0; i < Squad.Num() && i < 3; ++i)
		{
			if (!IsValid(Squad[i])) { continue; }
			// (Round the outside of the cars, not through them.)
			const FVector P = Squad[i]->GetActorLocation(), Side = i == 0 ? CarStops[0] + FVector(-240.0, 300.0, 0.0) : CarStops[1] + FVector(250.0, i == 1 ? -230.0 : 260.0, 0.0);
			const FVector Aim = P.X < Side.X - 30.0 ? FVector(FMath::Max(Side.X - 200.0, P.X), Side.Y, 0.0) : Spots[i];
			const FVector Go = P.X < Side.X - 30.0 && FMath::Abs(P.Y - Side.Y) < 70.0 ? FVector(Side.X + 60.0, Side.Y, 0.0) : Aim;
			if (FVector::Dist2D(P, Spots[i]) < 80.0) { continue; }
			Squad[i]->GetCharacterMovement()->MaxWalkSpeed = 300.f;
			Squad[i]->AddMovementInput((Go - P).GetSafeNormal2D(), 1.f);
		}
	}
	bool bThere = bInsertionSkipped || Now >= LastSecond || !Double;
	if (OutBeat == 1 && Double && !bInsertionSkipped)
	{
		// Out past the car's near side, and up beside the first wall.
		const FVector P = Double->GetActorLocation(), Side = CarStops[0] + FVector(-240.0, -250.0, 0.0);
		const FVector Aim = P.X < Side.X + 40.0 && P.Y > Side.Y + 60.0 ? Side : Start;
		Double->GetCharacterMovement()->MaxWalkSpeed = 310.f;
		Double->AddMovementInput((Aim - P).GetSafeNormal2D(), 1.f);
		bThere |= FVector::Dist2D(P, Start) < 90.0;
	}
	if (!bThere) { RideCamera(T); return true; }
	// ---- His own eyes ----
	if (UAudioComponent* Engine = Backdrops.FindRef(TEXT("ZS_TruckEngine"))) { Engine->FadeOut(2.5f, 0.f); }
	FVector Feet = Double && !bInsertionSkipped ? Double->GetActorLocation() : Start;
	Feet.Z = AZSSealMap::HeightAt(Feet.X, Feet.Y);
	Me->SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator::ZeroRotator);
	RideAlong(Me, false);
	for (AZSRaidSoldier* S : Squad) { if (IsValid(S)) { S->SetRiding(false); } }
	bDriving = false;
	GS->bDismounted = true;
	GS->InsertionOutTime = GetWorld()->GetTimeSeconds();
	PC->SetViewTarget(Me);
	if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	UE_LOG(LogZS, Log, TEXT("AMBER WARD: on his feet %.1f s after the drive began%s."), T, bInsertionSkipped ? TEXT(" (skipped)") : TEXT(""));
	EndIntro();
	return false;
}
