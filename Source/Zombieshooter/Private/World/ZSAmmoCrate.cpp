#include "World/ZSAmmoCrate.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponComponent.h"
#include "UI/ZSHUD.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Combat/ZSHealthComponent.h"
#include "Engine/World.h"

namespace
{
	/** In a survival run the crate costs (Black Ops style: ammo is part of the economy) and needs 30 s to restock.
	 *  Training maps and the safe house stay free. */
	int32 CrateCost(const UObject* Ctx)
	{
		const AZSGameState_Survival* GS = Ctx->GetWorld() ? Ctx->GetWorld()->GetGameState<AZSGameState_Survival>() : nullptr;
		if (GS && GS->bExpedition)
		{
			// The city: cheap and everywhere (the fight is long, and kills pay little); a little dearer as the threat rises.
			return FMath::Min(400, 100 + 25 * FMath::Max(0, GS->Round - 1));
		}
		return GS ? FMath::Min(1500, 250 + 50 * FMath::Max(0, GS->Round - 1)) : 0;
	}
}

namespace
{
	const TCHAR* BoxPath(const TCHAR* Name)
	{
		static TMap<FString, FString> Cache;
		FString& P = Cache.FindOrAdd(Name);
		if (P.IsEmpty())
		{
			P = FString::Printf(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/%s.%s"), Name, Name);
		}
		return *P;
	}
}

AZSAmmoCrate::AZSAmmoCrate()
{
	PrimaryActorTick.bCanEverTick = false;

	auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		if (Parent)
		{
			M->SetupAttachment(Parent);
		}
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return M;
	};

	Base = MakeMesh(TEXT("Base"), nullptr);
	RootComponent = Base;
	BoxA = MakeMesh(TEXT("BoxA"), Base);
	BoxB = MakeMesh(TEXT("BoxB"), Base);

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Base);
	Collision->SetUsingAbsoluteScale(true);
	Collision->SetBoxExtent(FVector(48.f, 52.f, 32.f));
	Collision->SetRelativeLocation(FVector(5.f, -4.f, 20.f));
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);
	Collision->SetCanEverAffectNavigation(true);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Base);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(20.f);
	Light->SetAttenuationRadius(350.f);
	Light->SetLightColor(FLinearColor(1.f, 0.8f, 0.4f));
	Light->SetCastShadows(false);

}

void AZSAmmoCrate::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisuals();
	if (!RefillSound)
	{
		RefillSound = LoadObject<USoundBase>(nullptr,
			TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Audio/Handling/Magazine/A_TFA_AR_Mag_Insert_Cue.A_TFA_AR_Mag_Insert_Cue"),
			nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void AZSAmmoCrate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisuals();
}

void AZSAmmoCrate::ApplyVisuals()
{

	UStaticMesh* Big = LoadObject<UStaticMesh>(nullptr, BoxPath(TEXT("SM_Ammobox_50")), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Small = LoadObject<UStaticMesh>(nullptr, BoxPath(TEXT("SM_Ammobox_556_NATO_Closed")), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Mid = LoadObject<UStaticMesh>(nullptr, BoxPath(TEXT("SM_Ammobox_762_NATO_Closed")), nullptr, LOAD_NoWarn | LOAD_Quiet);

	if (Big && Small && Mid)
	{
		// Open .50 cal can on the floor (scaled up a little so it reads at distance), two closed cans beside it.
		Base->SetStaticMesh(Big);
		Base->SetRelativeScale3D(FVector(1.6f));
		BoxA->SetStaticMesh(Mid);
		BoxA->SetRelativeLocationAndRotation(FVector(32.f, 0.f, 0.f), FRotator(0.f, 80.f, 0.f));
		BoxB->SetStaticMesh(Small);
		BoxB->SetRelativeLocationAndRotation(FVector(30.f, 4.f, 17.f), FRotator(0.f, 20.f, 0.f));
	}
	else
	{
		// Placeholder: olive crate.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		Base->SetStaticMesh(Cube);
		Base->SetRelativeScale3D(FVector(0.9f, 0.6f, 0.5f));
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.12f, 0.15f, 0.05f));
			Base->SetMaterial(0, MID);
		}
	}
}

FText AZSAmmoCrate::GetInteractPrompt() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now < ReadyAt)
	{
		return FText::Format(NSLOCTEXT("ZS", "CrateRestock", "RESTOCKING - {0}s"), FText::AsNumber(FMath::CeilToInt(ReadyAt - Now)));
	}
	const int32 Cost = CrateCost(this);
	return Cost > 0 ? FText::Format(NSLOCTEXT("ZS", "RefillAmmoArmorCost", "AMMO + ARMOR  ${0}"), FText::AsNumber(Cost))
		: NSLOCTEXT("ZS", "RefillAmmo", "REFILL AMMO");
}

void AZSAmmoCrate::Interact(AZSPlayerCharacter* Player)
{
	if (!Player)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < ReadyAt)
	{
		return;
	}
	const int32 Cost = CrateCost(this);
	// Paid caches (a run) also hand out an armor plate: armor doesn't regenerate, and with no drops in the open world
	// this is the way back to it. Tops armor up to CrateArmor.
	constexpr float CrateArmor = 75.f;
	UZSHealthComponent* HC = Player->GetHealthComponent();
	const bool bArmorLow = Cost > 0 && HC && HC->GetArmor() < CrateArmor - 1.f;
	if (Cost > 0 && !bArmorLow && Player->GetWeaponComponent() && Player->GetWeaponComponent()->AreReservesFull())
	{
		AZSHUD::Toast(Player, NSLOCTEXT("ZS", "CrateFull", "AMMO ALREADY FULL"));
		return;
	}
	if (Cost > 0)
	{
		AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
		if (!GS || GS->RunCash < Cost)
		{
			AZSHUD::Toast(Player, FText::Format(NSLOCTEXT("ZS", "CratePoor", "NEED ${0} MORE"), FText::AsNumber(Cost - (GS ? GS->RunCash : 0))));
			return;
		}
		GS->RunCash -= Cost;
		ReadyAt = Now + 30.0;
	}
	if (UZSWeaponComponent* Weapons = Player->GetWeaponComponent())
	{
		// Paid (in a run): spare ammo only, it isn't a free reload. Free crates elsewhere fill everything.
		if (Cost > 0) { Weapons->RefillAllReserves(); } else { Weapons->RefillAllAmmo(); }
	}
	if (RefillSound)
	{
		UGameplayStatics::PlaySound2D(this, RefillSound);
	}
	if (bArmorLow && HC)
	{
		HC->AddArmor(CrateArmor - HC->GetArmor());
	}
	AZSHUD::Toast(Player, bArmorLow ? NSLOCTEXT("ZS", "AmmoArmorRefilled", "AMMO AND ARMOR REFILLED") : NSLOCTEXT("ZS", "AmmoRefilled", "AMMO REFILLED"));
	if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this)) { Missions->Record(EZSMissionStat::CratesUsed); }
}
