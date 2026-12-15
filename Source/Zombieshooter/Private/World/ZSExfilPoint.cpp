#include "World/ZSExfilPoint.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Player/ZSPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Zombieshooter.h"

namespace
{
	UStaticMesh* LoadMesh(const TCHAR* Path)
	{
		return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Scale a mesh component so its footprint's longest side is Size cm. */
	void FitWidth(UStaticMeshComponent* C, float Size)
	{
		if (C && C->GetStaticMesh())
		{
			const FVector Ext = C->GetStaticMesh()->GetBoundingBox().GetSize();
			const float Longest = FMath::Max3(Ext.X, Ext.Y, 1.0);
			C->SetRelativeScale3D(FVector(Size / Longest));
		}
	}
}

AZSExfilPoint::AZSExfilPoint()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// A field LZ (open ground, no pad): the field radio on a weapons crate is the thing you use.
	Crate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crate"));
	Crate->SetupAttachment(RootComponent);
	Crate->SetStaticMesh(LoadMesh(TEXT("/Game/UndergroundBunker/Meshes/SM_WeaponBox.SM_WeaponBox")));
	Radio = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Radio"));
	Radio->SetupAttachment(Crate);
	Radio->SetStaticMesh(LoadMesh(TEXT("/Game/UndergroundBunker/Meshes/SM_Radio.SM_Radio")));
	Radio->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UseBox = CreateDefaultSubobject<UBoxComponent>(TEXT("UseBox"));
	UseBox->SetupAttachment(RootComponent);
	UseBox->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	UseBox->SetBoxExtent(FVector(75.f, 60.f, 55.f));
	UseBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseBox->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);

	// The flare: a tall green column of light over the pad, seen from anywhere in the valley.
	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(RootComponent);
	Beam->SetStaticMesh(LoadMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Beam->SetRelativeLocation(FVector(-350.f, 0.f, 3000.f));
	Beam->SetRelativeScale3D(FVector(0.9f, 0.9f, 60.f));
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beam->SetCastShadow(false);

	Flare = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flare"));
	Flare->SetupAttachment(RootComponent);
	Flare->SetRelativeLocation(FVector(-350.f, 0.f, 250.f));
	Flare->SetLightColor(FLinearColor(0.3f, 1.f, 0.35f));
	Flare->SetIntensity(9000.f);
	Flare->SetAttenuationRadius(2400.f);
	Flare->SetCastShadows(false);
}

void AZSExfilPoint::BeginPlay()
{
	Super::BeginPlay();
	FitWidth(Crate, 110.f);
	if (Radio && Radio->GetStaticMesh() && Crate->GetStaticMesh())
	{
		// Sit the radio on the crate's lid.
		const FBox CrateBox = Crate->GetStaticMesh()->GetBoundingBox();
		const FVector RadioExt = Radio->GetStaticMesh()->GetBoundingBox().GetSize();
		Radio->SetRelativeScale3D(FVector(45.f / FMath::Max3(RadioExt.X, RadioExt.Y, 1.0)) / Crate->GetRelativeScale3D());
		Radio->SetRelativeLocation(FVector(0.f, 0.f, CrateBox.Max.Z - Radio->GetStaticMesh()->GetBoundingBox().Min.Z * Radio->GetRelativeScale3D().Z));
	}
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Glow.M_ZS_Glow"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Glow, this);
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 1.f, 0.3f) * 3.f);
		MID->SetScalarParameterValue(TEXT("Opacity"), 0.22f);
		MID->SetScalarParameterValue(TEXT("Fresnel"), 2.5f);
		Beam->SetMaterial(0, MID);
	}
	else
	{
		Beam->SetVisibility(false);
	}
}

FText AZSExfilPoint::GetInteractPrompt() const
{
	const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
	if (GS && !GS->bObjectiveDone)
	{
		return NSLOCTEXT("ZS", "ExfilEarly", "CALL EXFIL - keep everything you found (no operation bonus yet)");
	}
	return NSLOCTEXT("ZS", "ExfilCall", "CALL EXFIL");
}

bool AZSExfilPoint::CanInteract(const AZSPlayerCharacter* Player) const
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	return GM && GM->CanCallExfil();
}

void AZSExfilPoint::Interact(AZSPlayerCharacter* Player)
{
	if (AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>())
	{
		GM->CallExfil();
	}
}

void AZSExfilPoint::SetHolding(bool bInHolding)
{
	bHolding = bInHolding;
	Flare->SetLightColor(bHolding ? FLinearColor(1.f, 0.25f, 0.15f) : FLinearColor(0.3f, 1.f, 0.35f));
}

void AZSExfilPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The flare flickers like burning magnesium; faster and harder while the hold is on.
	const float T = GetWorld()->GetTimeSeconds();
	const float Flicker = 0.8f + 0.2f * FMath::Sin(T * (bHolding ? 23.f : 11.f)) * FMath::Sin(T * 7.3f);
	Flare->SetIntensity((bHolding ? 16000.f : 9000.f) * Flicker);
}
