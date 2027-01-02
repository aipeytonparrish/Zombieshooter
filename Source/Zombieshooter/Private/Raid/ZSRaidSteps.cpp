// What the others' boots sound like. Until 2 January 2027 nobody but the player made a sound when he walked: a man came up behind him
// at a run and the first he heard of it was the rifle.
#include "Raid/ZSRaidSoldier.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Raid/ZSVoices.h"
#include "Seal/ZSSealKit.h"
#include "Sound/SoundAttenuation.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarRaidSteps(TEXT("zs.Raid.Steps"), 1.f, TEXT("Missions: how loud the others' steps are (0 = silent, as it was)."));
static TAutoConsoleVariable<int32> CVarTestHeadset(TEXT("zs.Test.Headset"), -1, TEXT("Tests: 1 = as if the Sound-Cancelling Headset were on, 0 = as if not, and every step goes to the log (-1: as he is dressed)."));

void AZSRaidSoldier::TickSteps(float DeltaSeconds)
{
	const float Loud = CVarRaidSteps.GetValueOnGameThread();
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Speed = float(GetVelocity().Size2D());
	if (Loud <= 0.f || !Move || Move->MovementMode != MOVE_Walking || Speed < 45.f || IsHidden()) { return; }
	const bool bRun = Speed > 300.f;
	StepRun += Speed * DeltaSeconds;
	if (StepRun < (bRun ? 190.f : bIsCrouched ? 115.f : 145.f)) { return; }
	StepRun = 0.f;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) { return; }
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 10.f);
	const bool bOurs = Team == EZSRaidTeam::Seal;
	const float Reach = bRun ? 2600.f : bIsCrouched ? 900.f : 1700.f;
	if (FVector::DistSquared(Feet, PC->PlayerCameraManager->GetCameraLocation()) > FMath::Square(Reach)) { return; }

	static TArray<TWeakObjectPtr<USoundBase>> Sets[4];      // concrete, metal, wood, dirt
	static TWeakObjectPtr<USoundAttenuation> Fall;
	if (!Fall.IsValid())
	{
		static const TCHAR* Names[] = { TEXT("fs_concrete"), TEXT("fs_metal"), TEXT("fs_wood"), TEXT("fs_dirt") };
		static const int32 Count[] = { 4, 4, 3, 4 };
		for (int32 k = 0; k < 4; ++k)
		{
			Sets[k].Reset();
			for (int32 i = 1; i <= Count[k]; ++i)
			{
				if (USoundBase* S = UZSVoices::Sound(*FString::Printf(TEXT("%s_%d"), Names[k], i), TEXT("/Game/ZS/Audio/Footsteps"))) { S->AddToRoot(); Sets[k].Add(S); }
			}
		}
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
		A->AddToRoot();
		A->Attenuation.bAttenuate = true;
		A->Attenuation.bSpatialize = true;
		A->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		A->Attenuation.dBAttenuationAtMax = -36.f;
		A->Attenuation.AttenuationShapeExtents = FVector(160.f);
		A->Attenuation.FalloffDistance = 2500.f;
		A->Attenuation.bEnableOcclusion = true;      // (through a wall: duller and softer, but there)
		A->Attenuation.OcclusionVolumeAttenuation = 0.55f;
		A->Attenuation.OcclusionLowPassFilterFrequency = 1800.f;
		A->Attenuation.OcclusionTraceChannel = ECC_Visibility;
		Fall = A;
	}
	// (A whole street running is a noise, not sixty pairs of boots: a dozen steps in any third of a second.)
	static double Window = 0.0;
	static int32 InWindow = 0;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - Window > 0.33 || Now < Window) { Window = Now; InWindow = 0; }
	if (++InWindow > 12) { return; }
	int32 Set = 0;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidStep), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Feet, Feet - FVector(0.f, 0.f, 70.f), ECC_Visibility, Q))
	{
		const EZSSurface Under = UZSBloodSubsystem::SurfaceOf(Hit);
		Set = Under == EZSSurface::Metal ? 1 : Under == EZSSurface::Wood ? 2 : Under == EZSSurface::Dirt ? 3 : 0;
	}
	if (Sets[Set].Num() == 0) { return; }
	// (Louder in a headset made for it: that is what it is sold for.)
	const int32 Try = CVarTestHeadset.GetValueOnGameThread();
	const bool bHears = Try >= 0 ? Try > 0 : ZSSealKit::Current(this).Item[int32(ZSSealKit::ESlot::Ears)] == TEXT("EARS_DEFEND");
	const float Volume = Loud * (bRun ? 1.f : bIsCrouched ? 0.35f : 0.7f) * (bOurs ? 0.45f : 1.f) * (bHears ? 1.5f : 1.f);
	if (USoundBase* S = Sets[Set][FMath::RandHelper(Sets[Set].Num())].Get()) { UGameplayStatics::PlaySoundAtLocation(this, S, Feet, Volume, FMath::FRandRange(0.9f, 1.06f), 0.f, Fall.Get()); }
	if (Try >= 0) { UE_LOG(LogZS, Log, TEXT("Steps: one at volume %.2f"), Volume); }
	if (static bool bTold = false; !bTold)
	{
		bTold = true;
		UE_LOG(LogZS, Log, TEXT("Steps: the first heard, %s %.0f m off on %s (surface %d)."), bOurs ? TEXT("one of ours") : TEXT("one of theirs"), FVector::Dist(Feet, PC->PlayerCameraManager->GetCameraLocation()) / 100.f, *GetNameSafe(Hit.GetComponent()), Set);
	}
}
