#include "World/ZSFireSpot.h"
#include "World/ZSSmokeColumn.h"
#include "Components/PointLightComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"

AZSFireSpot::AZSFireSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;   // the flicker doesn't need every frame
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Flames = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Flames"));
	Flames->SetupAttachment(RootComponent);
	Flames->SetAutoActivate(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Glow->SetLightColor(FLinearColor(1.f, 0.48f, 0.16f));
	Glow->SetCastShadows(false);   // local lights stay shadowless (the shadow budget is the sun's)
	Glow->SetVolumetricScatteringIntensity(1.5f);
	Glow->bUseInverseSquaredFalloff = false;
	Glow->SetLightFalloffExponent(2.f);
}

void AZSFireSpot::BeginPlay()
{
	Super::BeginPlay();
	const float S = FMath::Clamp(Strength, 0.3f, 2.5f);
	if (UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/RealisticFireFX/FX/Campfire/NS_CampFire_01.NS_CampFire_01"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Flames->SetAsset(Sys);
		Flames->SetRelativeScale3D(FVector(0.55f * S));
		Flames->Activate(true);
	}
	BaseIntensity = 5.f * S;
	Glow->SetIntensity(BaseIntensity);
	Glow->SetAttenuationRadius(900.f + 700.f * S);
	FlickerPhase = FMath::FRandRange(0.f, 100.f);

	FActorSpawnParameters P;
	P.Owner = this;
	Smoke = GetWorld()->SpawnActor<AZSSmokeColumn>(AZSSmokeColumn::StaticClass(), GetActorLocation() + FVector(0.f, 0.f, 80.f * S), FRotator::ZeroRotator, P);
	if (Smoke)
	{
		Smoke->Size = FVector2D(90.f * S, 900.f + 700.f * S);
		Smoke->RiseSpeed = 200.f + 60.f * S;
		Smoke->Life = 12.f + 4.f * S;
		Smoke->Rate = 1.6f + 0.8f * S;
		Smoke->Opacity = 0.45f;
		Smoke->EmberRate = 4.f + 4.f * S;
	}
}

void AZSFireSpot::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Smoke)
	{
		Smoke->Destroy();
	}
	Super::EndPlay(Reason);
}

void AZSFireSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Flames breathe: two slow waves and a fast flutter.
	FlickerPhase += DeltaSeconds;
	const float F = 0.82f + 0.1f * FMath::Sin(FlickerPhase * 2.3f) + 0.06f * FMath::Sin(FlickerPhase * 5.7f + 1.3f) + 0.05f * FMath::FRandRange(-1.f, 1.f);
	Glow->SetIntensity(BaseIntensity * F);
}
