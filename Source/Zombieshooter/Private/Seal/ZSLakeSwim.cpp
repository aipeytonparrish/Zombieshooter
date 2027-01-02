// STILL WATER's way in: a dark helicopter a man's height over the lake, four men out of its doors, their heads across the water, and up through the reeds.

#include "Raid/ZSGameMode_Raid.h"
#include "Seal/ZSGameMode_Lake.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/ZSPlayerCharacter.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSLakeLamps.h"
#include "Seal/ZSSealDust.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealMenus.h"
#include "Weapons/ZSWeaponBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarLakeSwim(TEXT("zs.Lake.Swim"), 1, TEXT("STILL WATER: 1 = the film of the way in; 0 = a cut to black, and he is at the shore."));

static TAutoConsoleVariable<float> CVarLakeFilmLight(TEXT("zs.Lake.FilmLight"), 130.f, TEXT("STILL WATER: the cold light on the men in the film of the way in (candelas)."));

namespace
{
	// The film's cuts, in seconds: the helicopter comes, the drop, faces in the water, the lights ahead of them, the shore; and the end.
	constexpr float DropAt = 8.2f, FacesAt = 13.4f, LightsAt = 18.6f, ShoreAt = 23.4f, CloseAt = 27.7f, EndAt = 32.f;
	const int32 DropSeat[] = { AZSSealHelo::DoorFront, AZSSealHelo::DoorBack, AZSSealHelo::FarDoor, AZSSealHelo::Bench };
	const float LeavesAt[] = { 9.3f, 10.1f, 10.6f, 11.5f };
	const FVector2D InRow[] = { FVector2D(0.0, 0.0), FVector2D(-190.0, 210.0), FVector2D(-230.0, -230.0), FVector2D(-470.0, 30.0) };
}

void AZSGameMode_Lake::BeginInsertion()
{
	Super::BeginInsertion();
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC || CVarLakeSwim.GetValueOnGameThread() == 0) { return; }
	RideAlong(Me, true);
	if (!NeedHelo()) { RideAlong(Me, false); return; }
	bSwimming = true;
	bInsertionSkipped = false;
	bSkipKeyFresh = false;
	TalkBeat = 0;
	CameraShot = -1;
	GS->InsertionOutTime = -100.f;
	GS->bDismounted = false;
	Me->DisableInput(PC);
	Helo->SetActorTickEnabled(true);
	Helo->SetHideWhenDone(true);
	Helo->Fly(TEXT("hover"));
	Helo->SetInside(false);
	SpawnSquad();
	for (AZSRaidSoldier* S : Squad) { if (S) { S->SetRiding(true); S->SetActorHiddenInGame(true); if (S->GetGun()) { S->GetGun()->SetActorHiddenInGame(true); } } }
	for (int32 i = 0; i < 4; ++i)
	{
		AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, Helo->GetActorLocation() + FVector(0.0, 0.0, 300.0), 0.f, ZSCharacterCatalog::KitBody, i == 0 ? ZSSealMenus::Primary(this) : FName(TEXT("SF_SMG")), FText::GetEmpty(), false, 1.f, i == 0 ? FString() : MateWears(i - 1));
		if (!S) { continue; }
		// (The first man out is the player: his own suit and his own gun, the ones he comes ashore with.)
		if (i == 0) { S->Rearm(ZSSealGuns::Primary(this), ZSSealGuns::Fitted(this, ZSSealGuns::Primary(this))); }
		S->SetCanBeDamaged(false);
		Helo->Seat(S, DropSeat[i]);
		Divers.Add(S);
	}
	SleepValley(true);      // (till he is ashore nobody in there sees, hears or shoots)
	Spray = NewObject<UZSSealDust>(this);
	Spray->RegisterComponent();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Helo->GetActorTransform(), Params);
	if (IntroCam)
	{
		FilmLight = NewObject<USpotLightComponent>(IntroCam);      // (not on the game mode: the engine hides that one, and a light on it with it)
		FilmLight->SetMobility(EComponentMobility::Movable);
		FilmLight->IntensityUnits = ELightUnits::Candelas;
		FilmLight->SetOuterConeAngle(38.f);
		FilmLight->SetInnerConeAngle(20.f);
		FilmLight->SetAttenuationRadius(5000.f);
		FilmLight->SetLightColor(FLinearColor(0.55f, 0.72f, 1.f));
		FilmLight->SetIntensity(0.f);
		FilmLight->RegisterComponent();
		// (Round 11: and a second from behind them, so that a black suit on black water has an edge.)
		RimLight = NewObject<USpotLightComponent>(IntroCam);
		RimLight->SetMobility(EComponentMobility::Movable);
		RimLight->IntensityUnits = ELightUnits::Candelas;
		RimLight->SetOuterConeAngle(34.f);
		RimLight->SetInnerConeAngle(20.f);
		RimLight->SetAttenuationRadius(3500.f);
		RimLight->SetLightColor(FLinearColor(0.62f, 0.78f, 1.f));
		RimLight->SetCastShadows(false);
		RimLight->SetIntensity(0.f);
		RimLight->RegisterComponent();
		IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		FPostProcessSettings& PP = IntroCam->GetCameraComponent()->PostProcessSettings;
		PP.bOverride_AutoExposureMinBrightness = true;
		PP.AutoExposureMinBrightness = AZSRaidTerrain::NightFloor();
		SwimCamera(0.f);
		PC->SetViewTarget(IntroCam);
	}
}

void AZSGameMode_Lake::SkipInsertion()
{
	if (bSwimming && IntroStage == 2) { bInsertionSkipped = true; }
}

/** Where diver i is, and how he moves, T seconds into the film. */
void AZSGameMode_Lake::MoveDivers(float T, float Dt)
{
	const FVector Start = AZSSealMap::Layout().Point(TEXT("start"));
	for (int32 i = 0; i < Divers.Num(); ++i)
	{
		AZSRaidSoldier* S = Divers[i];
		if (!S) { continue; }
		const float Half = S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Out = T - LeavesAt[i];
		if (T < FacesAt)
		{
			if (Out <= 0.f) { continue; }
			if (S->GetAttachParentActor())
			{
				S->SetMenuPose(6, 1.1f);
				S->RemoveTickPrerequisiteActor(Helo);
				S->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
				FallFrom[i] = S->GetActorLocation();
				bWet[i] = false;
			}
			// (He pushes himself off the edge, and the lake is where the fall ends.)
			const float Air = FMath::Max(0.f, Out - 0.28f);
			const FVector Side = S->GetActorForwardVector() * FMath::Min(95.f * Out, 120.f);
			const FVector P = FallFrom[i] + FVector(Side.X, Side.Y, -490.0 * Air * Air);
			S->SetActorLocation(P);
			if (!bWet[i] && P.Z - Half < 0.0)
			{
				bWet[i] = true;
				const FVector At(P.X, P.Y, 4.0);
				Cue(*FString::Printf(TEXT("ZS_Splash_%d"), i % 2), 0.9f, &At, FMath::FRandRange(0.92f, 1.06f));
				for (int32 k = 0; k < 22 && Spray; ++k)
				{
					const FVector Way = FRotator(0.f, k * 17.f + FMath::FRandRange(0.f, 9.f), 0.f).Vector();
					Spray->Puff(At + Way * 22.f, Way * FMath::FRandRange(40.f, 170.f) + FVector(0.0, 0.0, FMath::FRandRange(60.f, 330.f)), 26.f, FMath::FRandRange(70.f, 150.f), FMath::FRandRange(0.5f, 1.2f), 0.75f);
				}
			}
		}
		else if (T < ShoreAt)
		{
			// Only their heads: bent forward under the surface, going for the shore.
			if (S->GetMenuPose() != 1) { S->SetMenuPose(1, i * 0.7f); }
			const double X = -17500.0 + (T - FacesAt) * 92.0 + InRow[i].X;
			const float Bob = 3.f * FMath::Sin(T * 1.9f + i * 1.7f);
			S->SetActorLocationAndRotation(FVector(X, Start.Y + InRow[i].Y, -168.0 + Half + Bob), FRotator(-16.f + 2.f * FMath::Sin(T * 1.3f + i), FMath::Sin(T * 0.5f + i) * 5.f, 0.f));
		}
		else
		{
			// Up out of it on their own feet, low, the guns ready.
			if (!bWading[i])
			{
				bWading[i] = true;
				S->SetMenuPose(0);
				S->SetRiding(false);
				S->HoldStill(0.45f, false);
				FVector Feet = Start + FVector(-230.0 + InRow[i].X * 0.8, InRow[i].Y, 0.0);
				Feet.Z = AZSSealMap::HeightAt(Feet.X, Feet.Y);
				S->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				S->SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, Half + 4.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
				S->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
			S->GetCharacterMovement()->MaxWalkSpeed = S->GetCharacterMovement()->MaxWalkSpeedCrouched = 128.f;
			S->AddMovementInput(FVector::ForwardVector, 1.f);
			const FVector Feet = S->GetActorLocation() - FVector(0.0, 0.0, S->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			if (Spray && Feet.Z < -12.0 && FMath::FRand() < Dt * 5.f) { Spray->Puff(FVector(Feet.X + 20.0, Feet.Y + FMath::FRandRange(-30.f, 30.f), 2.0), FVector(40.0, 0.0, 12.0), 12.f, 46.f, 0.7f, 0.35f); }
		}
	}
}

void AZSGameMode_Lake::SwimCamera(float T)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!IntroCam || !Helo || !PC) { return; }
	const int32 Shot = T < DropAt ? 0 : T < FacesAt ? 1 : T < LightsAt ? 2 : T < ShoreAt ? 3 : T < CloseAt ? 4 : 5;
	const FVector Start = AZSSealMap::Layout().Point(TEXT("start"));
	FVector Eye, To;
	float Fov = 52.f;
	if (Shot == 0)
	{
		// Low over the lake as it comes out of the dark.
		Eye = FVector(-22500.0, -9300.0, 120.0 + 6.0 * T);
		To = Helo->GetActorLocation() + FVector(0.0, 0.0, 120.0);
		Fov = 44.f;
	}
	else if (Shot == 1)
	{
		const FTransform At(FRotator(0.f, Helo->GetActorRotation().Yaw, 0.f), Helo->GetActorLocation());
		Eye = At.TransformPosition(FVector(560.0 - 14.0 * (T - DropAt), 1050.0, 0.0));
		Eye.Z = 95.0;
		To = At.TransformPosition(FVector(0.0, 80.0, 60.0));
		To.Z -= 70.0;
		Fov = 50.f;
	}
	else
	{
		const double X = -17500.0 + (FMath::Min(T, ShoreAt) - FacesAt) * 92.0;
		if (Shot == 2) { Eye = FVector(X + 330.0 + 12.0 * (T - FacesAt), Start.Y + 130.0, 26.0); To = FVector(X - 120.0, Start.Y - 10.0, 14.0); Fov = 42.f; }
		else if (Shot == 3) { Eye = FVector(X - 830.0, Start.Y - 150.0, 58.0); To = FVector(-6000.0, -3600.0, 620.0); Fov = 46.f; }
		else
		{
			const float K = FMath::Clamp((T - ShoreAt) / (EndAt - ShoreAt), 0.f, 1.f);
			Eye = Start + FVector(430.0 + 90.0 * K, 230.0, 0.0);
			Eye.Z = FMath::Max(0.f, AZSSealMap::HeightAt(Eye.X, Eye.Y)) + 62.0;
			To = Start + FVector(FMath::Lerp(-260.0, 140.0, double(K)), 20.0, 84.0 - Start.Z);
			Fov = 40.f;
			if (Shot == 5 && Divers.Num() > 0 && Divers[0])
			{
				// The man himself, close, walking past the lens: what he wears is what you bought.
				const FVector Him = Divers[0]->GetActorLocation();
				const double Near = (T - CloseAt) / FMath::Max(0.1, double(EndAt - CloseAt));
				Eye = Him + FVector(265.0 - 40.0 * Near, 120.0 + 30.0 * Near, 0.0);
				Eye.Z = FMath::Max(FMath::Max(0.0, double(AZSSealMap::HeightAt(Eye.X, Eye.Y))) + 40.0, Him.Z + 12.0 + 16.0 * Near);
				To = Him + FVector(0.0, 0.0, 52.0 + 8.0 * Near);
				Fov = 36.f;
			}
		}
	}
	if (IsValid(FilmLight))
	{
		// (What the moon would do, had there been one: from behind and beside them, never into the lens.)
		const FVector On = Shot == 1 ? Helo->GetActorLocation() : To, From = Shot == 2 ? FVector(-500.0, 900.0, 620.0) : Shot >= 4 ? FVector(700.0, 700.0, 380.0) : FVector(-1400.0, -1500.0, 900.0);
		FilmLight->SetWorldLocationAndRotation(On + From, (-From).Rotation());
		FilmLight->SetIntensity(Shot == 3 ? 0.f : CVarLakeFilmLight.GetValueOnGameThread() * (Shot == 0 ? 8.f : Shot == 2 ? 2.f : Shot == 1 ? 4.f : Shot == 5 ? 1.5f : 2.f));
		if (IsValid(RimLight))
		{
			const FVector Back(-720.0, -520.0, 420.0);
			RimLight->SetWorldLocationAndRotation(On + Back, (-Back).Rotation());
			RimLight->SetIntensity(Shot >= 4 ? CVarLakeFilmLight.GetValueOnGameThread() * (Shot == 5 ? 3.2f : 4.5f) : 0.f);
		}
	}
	const bool bCut = Shot != CameraShot;
	CameraShot = Shot;
	IntroCam->SetActorLocationAndRotation(Eye, (To - Eye).Rotation());
	IntroCam->GetCameraComponent()->SetFieldOfView(Fov);
	if (bCut && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

bool AZSGameMode_Lake::TickIntro(float DeltaSeconds)
{
	if (IntroStage != 2 || !bSwimming)
	{
		const bool bOn = Super::TickIntro(DeltaSeconds);
		// (While the orders are on the screen nobody down there fires a shot: his men had one of the patrol on the ground before he had read them.)
		if (bOn && !bAsleep && Squad.Num() > 0) { bAsleep = true; SleepValley(true); }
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
	struct FTalk { float At; const TCHAR* Who; const TCHAR* Line; };
	static const FTalk Talk[] = {
		{ 0.8f, TEXT("LONGBOW"), TEXT("Kestrel, lake is flat and there is no moon to speak of. Lights are off. Two minutes.") },
		{ 7.0f, TEXT("LONGBOW"), TEXT("Ten feet over the water. Out you go.") },
		{ 14.2f, TEXT("MAKO"), TEXT("Heads low. No splashing. Make for the reeds.") },
		{ 19.4f, TEXT("BRICK"), TEXT("Somebody told me this was the warm lake.") },
		{ 26.4f, TEXT("MAKO"), TEXT("Masks off, goggles down. Nobody shoots until One does.") } };
	if (TalkBeat < UE_ARRAY_COUNT(Talk) && T > Talk[TalkBeat].At) { Radio(Talk[TalkBeat].Who, Talk[TalkBeat].Line); ++TalkBeat; }
	Backdrop(TEXT("ZS_LakeNightLoop"), 0.55f);
	Backdrop(TEXT("ZS_LakeWaterLoop"), T > FacesAt ? 0.8f : 0.3f);
	Backdrop(TEXT("ZS_WadeLoop"), T > FacesAt ? T > ShoreAt ? 0.9f : 0.45f : 0.f);
	if (!bInsertionSkipped && T < EndAt)
	{
		MoveDivers(T, DeltaSeconds);
		SwimCamera(T);
		return true;
	}
	// ---- His own eyes, at the edge of the reeds ----
	Backdrop(TEXT("ZS_WadeLoop"), 0.f);
	if (UAudioComponent* Wade = Backdrops.FindRef(TEXT("ZS_WadeLoop"))) { Wade->FadeOut(1.2f, 0.f); }
	for (AZSRaidSoldier* S : Divers)
	{
		if (!S) { continue; }
		Soldiers.Remove(S);
		if (AZSWeaponBase* Gun = S->GetGun()) { Gun->Destroy(); }
		S->Destroy();
	}
	Divers.Reset();
	if (Helo) { Helo->Destroy(); Helo = nullptr; }
	for (AZSRaidSoldier* S : Squad) { if (S) { S->SetRiding(false); S->SetActorHiddenInGame(false); if (S->GetGun()) { S->GetGun()->SetActorHiddenInGame(false); } } }
	RideAlong(Me, false);
	SleepValley(false);
	if (Lamps) { Lamps->Spare = Me->GetActorLocation(); Lamps->SpareUntil = GetWorld()->GetTimeSeconds() + 40.0; }
	if (IsValid(FilmLight)) { FilmLight->DestroyComponent(); FilmLight = nullptr; }
	if (IsValid(RimLight)) { RimLight->DestroyComponent(); RimLight = nullptr; }
	bSwimming = false;
	GS->bDismounted = true;
	GS->InsertionOutTime = GetWorld()->GetTimeSeconds();
	PC->SetViewTarget(Me);
	if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); PC->PlayerCameraManager->StartCameraFade(1.f, 1.f, 0.6f, FLinearColor::Black, false, true); }
	// (Round 11: black till the goggles are up. The first picture through his own eyes was a flash of daylight: the eye still open from the film, the goggles not yet on.)
	FTimerHandle GogglesUp;
	GetWorldTimerManager().SetTimer(GogglesUp, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const APlayerController* Eyes = GetWorld()->GetFirstPlayerController();
		if (Eyes && Eyes->PlayerCameraManager) { Eyes->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.8f, FLinearColor::Black, false, false); }
	}), 0.6f, false);
	UE_LOG(LogZS, Log, TEXT("STILL WATER: ashore %.1f s after the film began%s."), T, bInsertionSkipped ? TEXT(" (skipped)") : TEXT(""));
	EndIntro();
	return false;
}
