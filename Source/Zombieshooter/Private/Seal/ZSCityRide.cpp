// PAPER KITE's way in: the team in the back of a yellow taxi, through the traffic of the city to the kerb where the mission starts.

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ZSPlayerCharacter.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Seal/ZSCityMan.h"
#include "Seal/ZSCityTaxi.h"
#include "Seal/ZSGameMode_Ops.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealMenus.h"
#include "Seal/ZSStreetLife.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarCityTaxi(TEXT("zs.City.Taxi"), 1, TEXT("PAPER KITE: 1 = the team comes in the taxi; 0 = a cut to black, and he is there."));
static TAutoConsoleVariable<float> CVarCityTaxiRun(TEXT("zs.City.TaxiRun"), 19000.f, TEXT("PAPER KITE: how far the taxi drives before the kerb (cm)."));
static TAutoConsoleVariable<float> CVarCityTaxiGlance(TEXT("zs.City.TaxiGlance"), -24.f, TEXT("PAPER KITE: in the taxi, left alone: how far round he looks out of his own window (degrees)."));

namespace
{
	// The man at the kerb's door first, the one in front with him; then along the bench. The player's own seat is the last.
	struct FLeave { int32 Seat; float At; };
	const FLeave Leave[] = { { AZSCityTaxi::Front, 0.55f }, { AZSCityTaxi::BackRight, 0.75f }, { AZSCityTaxi::BackMiddle, 2.0f } };
	constexpr float DoubleAt = 3.1f;
}

void AZSGameMode_City::BeginInsertion()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Start = AZSSealMap::Layout().Point(TEXT("start"));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (GS && Me && PC && Life && CVarCityTaxi.GetValueOnGameThread() != 0)
	{
		Taxi = GetWorld()->SpawnActor<AZSCityTaxi>(AZSCityTaxi::StaticClass(), FTransform(FVector(0.f, 0.f, -9000.f)), Params);
		if (Taxi && (!Taxi->HasBody() || !Life->Hire(Taxi, 230.f, Start, CVarCityTaxiRun.GetValueOnGameThread(), 820.f, TaxiStop, TaxiYaw))) { Taxi->Destroy(); Taxi = nullptr; }
	}
	Super::BeginInsertion();
	if (!Taxi) { return; }
	AddTickPrerequisiteActor(Taxi);
	Taxi->AddTickPrerequisiteActor(Life);
	bInsertionSkipped = false;
	bSkipKeyFresh = false;
	TalkBeat = 0;
	CameraShot = -1;
	DownAt = -1.0;
	RideBeat = 0;
	GS->InsertionOutTime = -100.f;
	GS->bDismounted = false;
	Me->DisableInput(PC);
	SpawnSquad();
	static const int32 Seats[] = { AZSCityTaxi::Front, AZSCityTaxi::BackRight, AZSCityTaxi::BackMiddle };
	for (int32 i = 0; i < Squad.Num() && i < 3; ++i) { Taxi->Seat(Squad[i], Seats[i]); }
	RideAlong(Me, true);
	if (!Double) { Double = SpawnSoldier(EZSRaidTeam::Seal, Start + FVector(0.f, 0.f, 200.f), 0.f, GetPlayerBody(), ZSSealMenus::Primary(this), FText::GetEmpty()); }
	if (Double) { Double->SetCanBeDamaged(false); Taxi->Seat(Double, AZSCityTaxi::BackLeft); }
	// The driver: one of the city's own.
	const FTransform Where(FRotator::ZeroRotator, Start + FVector(0.0, 0.0, 300.0));
	if (AZSRaidCivilian* D = GetWorld()->SpawnActorDeferred<AZSRaidCivilian>(AZSRaidCivilian::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		D->Look = AZSCityMan::MenLooks[1];
		D->FinishSpawning(Where);
		D->RideIn(Taxi, AZSCityTaxi::SeatAt(AZSCityTaxi::Driver), 0.f, true);
		Cabbie = D;
	}
	IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Taxi->GetActorTransform(), Params);
	if (IntroCam)
	{
		IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		TaxiCamera(0.f);
		PC->SetViewTarget(IntroCam);
	}
}

void AZSGameMode_City::SkipInsertion()
{
	if (!Taxi || IntroStage != 2 || bInsertionSkipped || RideBeat > 1) { return; }
	bInsertionSkipped = true;
}

void AZSGameMode_City::TaxiCamera(float Dt)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Taxi || !IntroCam || !PC || !Life) { return; }
	const float T = GetWorld()->GetTimeSeconds() - GetGameState<AZSGameState_Raid>()->InsertionTime, Left = Life->HiredLeft();
	// Along with it through the traffic; in with him; from up a balcony as it comes past; and the kerb.
	const int32 Shot = DownAt > 0.0 || Left < 1500.f ? 3 : T < 6.5f ? 0 : Left < 5200.f ? 2 : 1;
	const bool bCut = Shot != CameraShot;
	const FTransform At(FRotator(0.f, Taxi->GetActorRotation().Yaw, 0.f), Taxi->GetActorLocation());
	FVector Eye = FVector::ZeroVector;
	FRotator Turn = FRotator::ZeroRotator;
	float Fov = 60.f;
	if (USkeletalMeshComponent* M = IsValid(Double) ? Double->GetMesh() : nullptr) { if (Shot == 1) { M->HideBoneByName(TEXT("neck_01"), PBO_None); } else if (bCut) { M->UnHideBoneByName(TEXT("neck_01")); } }
	if (Shot == 1)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		float Dx = 0.f, Dy = 0.f, Sx = 0.f, Sy = 0.f;
		PC->GetInputMouseDelta(Dx, Dy);
		PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick, Sx, Sy);
		const float Y = Dx * 1.6f + (FMath::Abs(Sx) < 0.2f ? 0.f : Sx * 90.f * Dt), P = Dy * 1.6f + (FMath::Abs(Sy) < 0.2f ? 0.f : Sy * 60.f * Dt);
		if (FMath::Abs(Y) + FMath::Abs(P) > 0.01f) { LookedAt = Now; }
		if (bCut) { SeatTime = 0.f; Look = FRotator(-4.f, 26.f, 0.f); }
		SeatTime += Dt;
		// Left alone: the men beside him and in front, out of his own window at the street, then ahead through the glass.
		const FRotator Rest = SeatTime < 3.2f ? FRotator(-5.f, 30.f, 0.f) : SeatTime < 7.f ? FRotator(-3.f, CVarCityTaxiGlance.GetValueOnGameThread(), 0.f) : FRotator(-3.f, 12.f, 0.f);
		Look.Yaw = FMath::Clamp(Look.Yaw + Y, -115.f, 110.f);
		Look.Pitch = FMath::Clamp(Look.Pitch + P, -60.f, 35.f);
		if (Now - LookedAt > 3.0) { Look = FMath::RInterpTo(Look, Rest, Dt, 1.3f); }
		Eye = Taxi->GetSeatEye(AZSCityTaxi::BackLeft);
		Turn = (At.GetRotation() * Look.Quaternion()).Rotator();
		Fov = 88.f;
	}
	else
	{
		FVector To;
		if (Shot == 0)
		{
			const float K = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(T / 6.5f, 0.f, 1.f));
			Eye = At.TransformPosition(FMath::Lerp(FVector(760.f, 250.f, 215.f), FVector(470.f, 275.f, 165.f), K));
			To = At.TransformPosition(FVector(20.f, 0.f, 105.f));
			Fov = 50.f;
		}
		else if (Shot == 2)
		{
			FVector Road, Fwd;
			Life->HiredRoad(2300.f, Road, Fwd);
			Eye = Road + FVector(-Fwd.Y, Fwd.X, 0.f) * 390.f + FVector(0.f, 0.f, 430.f);
			To = At.TransformPosition(FVector(0.f, 0.f, 90.f));
			Fov = 46.f;
		}
		else
		{
			// (Over the kerbstones, where nobody walks, behind where it stops and low: it comes past, and they get out and go the way he will be looking.)
			const FTransform Stop(FRotator(0.f, TaxiYaw, 0.f), TaxiStop);
			const float K = FMath::Clamp(DownAt > 0.0 ? float(GetWorld()->GetTimeSeconds() - DownAt) / 5.f : 0.f, 0.f, 1.f);
			Eye = Stop.TransformPosition(FMath::Lerp(FVector(-760.f, 150.f, 176.f), FVector(-640.f, 160.f, 168.f), K));
			To = Stop.TransformPosition(FVector(90.f, 130.f, 92.f));
			Fov = 54.f;
		}
		Turn = (To - Eye).Rotation();
	}
	CameraShot = Shot;
	IntroCam->SetActorLocationAndRotation(Eye, Turn);
	IntroCam->GetCameraComponent()->SetFieldOfView(Fov);
	if (bCut && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

void AZSGameMode_City::LeaveTaxi(AZSPlayerCharacter* Me, const FVector& Feet, float Yaw)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector P = Feet;
	P.Z = AZSSealMap::HeightAt(P.X, P.Y);
	Me->SetActorLocationAndRotation(P + FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (PC) { PC->SetControlRotation(FRotator(-2.f, Yaw, 0.f)); }
	RideAlong(Me, false);      // (the double goes; he is himself again)
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->bDismounted = true; GS->InsertionOutTime = GetWorld()->GetTimeSeconds(); }
}

bool AZSGameMode_City::TickIntro(float DeltaSeconds)
{
	if (IntroStage != 2 || !Taxi) { return Super::TickIntro(DeltaSeconds); }
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const double Now = GetWorld()->GetTimeSeconds();
	const FTransform Stop(FRotator(0.f, TaxiYaw, 0.f), TaxiStop);
	auto Done = [&]()
	{
		Taxi->OpenDoors(false);
		Taxi->LetGo();
		if (Life) { Life->HiredGo(); }
		EndIntro();
		return false;
	};
	if (!GS || !Me || !PC || !Life || !IntroCam) { RideAlong(Me, false); return Done(); }
	const float T = float(Now - GS->InsertionTime);
	Taxi->SetSpeed(Life->HiredSpeed());
	if (RideBeat < 2)
	{
		const bool bKey = PC->IsInputKeyDown(EKeys::Enter) || PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
		bSkipKeyFresh |= !bKey;
		GS->SkipHold = bKey && bSkipKeyFresh ? FMath::Min(1.f, GS->SkipHold + DeltaSeconds / 0.67f) : 0.f;
		// (Held, or held up in the traffic for longer than anybody wants to watch.)
		if (GS->SkipHold >= 1.f || T > 75.f) { SkipInsertion(); }
		if (bInsertionSkipped)
		{
			Life->HiredJump();
			static const FVector Spots[] = { FVector(150.f, 330.f, 0.f), FVector(-170.f, 300.f, 0.f), FVector(-60.f, 420.f, 0.f) };
			for (int32 i = 0; i < Squad.Num() && i < 3; ++i)
			{
				FVector P = Stop.TransformPosition(Spots[i]);
				P.Z = AZSSealMap::HeightAt(P.X, P.Y);
				if (Squad[i] && Squad[i]->GetAttachParentActor()) { AZSSealHelo::Unseat(Squad[i], P, TaxiYaw); }
			}
			LeaveTaxi(Me, Stop.TransformPosition(FVector(20.f, 390.f, 0.f)), TaxiYaw);
			PC->SetViewTarget(Me);
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
			UE_LOG(LogZS, Log, TEXT("PAPER KITE: the ride in was skipped after %.1f s."), T);
			return Done();
		}
	}
	struct FTalk { float At; const TCHAR* Who; const TCHAR* Line; };
	static const FTalk Talk[] = {
		{ 1.6f, TEXT("ANCHOR"), TEXT("Kestrel, Anchor. The driver is one of ours. He stops at the curb, and he was never there.") },
		{ 8.2f, TEXT("MAKO"), TEXT("Rifles down, below the glass. Nobody looks twice at a taxi.") },
		{ 13.6f, TEXT("BRICK"), TEXT("Whole city is out today. He could be any one of them.") },
		{ 18.6f, TEXT("MAKO"), TEXT("Look at the hands. He will not let go of that telephone.") } };
	if (TalkBeat < UE_ARRAY_COUNT(Talk) && T > Talk[TalkBeat].At && DownAt < 0.0) { Radio(Talk[TalkBeat].Who, Talk[TalkBeat].Line); ++TalkBeat; }
	if (DownAt < 0.0 && Life->HiredLeft() < 12.f && Life->HiredSpeed() < 12.f)
	{
		DownAt = Now;
		Taxi->OpenDoors(true);
		Radio(TEXT("MAKO"), TEXT("This is it. Out, curb side. Go."));
		UE_LOG(LogZS, Log, TEXT("PAPER KITE: the taxi is at the kerb %.1f s after leaving."), T);
	}
	if (DownAt > 0.0 && RideBeat < 2)
	{
		const float Since = float(Now - DownAt);
		for (int32 i = 0; i < 3; ++i)
		{
			if (!Squad.IsValidIndex(i) || !Squad[i] || Squad[i]->GetAttachParentActor() != Taxi) { continue; }
			Taxi->GetOut(Squad[i], Leave[i].Seat, Since - Leave[i].At);      // (on his feet he takes his place round the player, on the pavement)
		}
		if (RideBeat == 0 && Double && Taxi->GetOut(Double, AZSCityTaxi::BackLeft, Since - DoubleAt)) { RideBeat = 1; BeatAt = Now; }
		if ((RideBeat == 1 && Now - BeatAt > 0.25) || Since > 9.f)
		{
			// From the kerb into his own eyes, where he stands.
			const FVector Feet = Double ? Double->GetActorLocation() : Stop.TransformPosition(FVector(-94.f, 180.f, 0.f));
			TaxiCamera(DeltaSeconds);
			LeaveTaxi(Me, Feet, TaxiYaw + 4.f);
			PC->SetViewTarget(Me);      // (a cut: a glide from ahead of him would swing half round)
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
			RideBeat = 2;
			BeatAt = Now;
			Taxi->OpenDoors(false);
			return true;
		}
	}
	if (RideBeat == 2) { return Now - BeatAt > 0.15 ? Done() : true; }
	TaxiCamera(DeltaSeconds);
	return true;
}
