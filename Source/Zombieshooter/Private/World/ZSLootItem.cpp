#include "World/ZSLootItem.h"
#include "Core/ZSValuableCatalog.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Player/ZSPlayerCharacter.h"
#include "UI/ZSHUD.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

TArray<TWeakObjectPtr<AZSLootItem>> AZSLootItem::Registry;

AZSLootItem::AZSLootItem()
{
	PrimaryActorTick.bCanEverTick = false;

	// A generous use sphere: small things on the ground are hard to put a crosshair on.
	UseSphere = CreateDefaultSubobject<USphereComponent>(TEXT("UseSphere"));
	RootComponent = UseSphere;
	UseSphere->SetSphereRadius(42.f);
	UseSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseSphere->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(UseSphere);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
	Mesh->bCastDynamicShadow = true;

	Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(UseSphere);
	Glint->SetCastShadows(false);
	Glint->SetAttenuationRadius(220.f);
	Glint->SetVisibility(false);
}

void AZSLootItem::BeginPlay()
{
	Super::BeginPlay();
	Registry.Add(this);
}

void AZSLootItem::EndPlay(const EEndPlayReason::Type Reason)
{
	Registry.RemoveAllSwap([this](const TWeakObjectPtr<AZSLootItem>& V) { return !V.IsValid() || V.Get() == this; });
	Super::EndPlay(Reason);
}

void AZSLootItem::Setup(const FZSValuable& InValuable)
{
	Valuable = InValuable;
	const ZSValuableCatalog::FEntry* E = ZSValuableCatalog::Find(Valuable.Id);
	UStaticMesh* SM = nullptr;
	if (E && E->Mesh)
	{
		SM = LoadObject<UStaticMesh>(nullptr, E->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!SM)
		{
			// Not cooked or moved: it shows as a painted block, so say so rather than fail quietly.
			UE_LOG(LogZS, Warning, TEXT("Valuable %s: mesh %s did not load; shown as a painted block"), *Valuable.Id.ToString(), E->Mesh);
		}
	}
	const bool bGold = !SM;
	if (bGold)
	{
		SM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
	Mesh->SetStaticMesh(SM);
	if (SM)
	{
		// Lie on the ground at its catalog size, at a random turn.
		const FBox B = SM->GetBoundingBox();
		FVector Scale;
		if (bGold)
		{
			Scale = (E ? E->PaintSize : FVector(30.f, 14.f, 9.f)) / 100.f;   // the engine cube is 1 m: a 30 x 14 x 9 cm bar by default
		}
		else
		{
			// A little larger than life, so it reads from a few metres away.
			const FVector Ext = B.GetSize();
			Scale = FVector(1.25f * (E ? E->Size : 30.f) / FMath::Max3(Ext.X, Ext.Y, Ext.Z * 0.6 + 1.0));
		}
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetRelativeRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
		// The use sphere's centre sits a little above the ground; the mesh's bottom on the ground.
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, -UseSphere->GetUnscaledSphereRadius() * 0.5f - B.Min.Z * Scale.Z));
	}
	if (bGold)
	{
		if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, this);
			const FLinearColor Col = E ? E->Paint : FLinearColor(0.85f, 0.6f, 0.12f);
			MID->SetVectorParameterValue(TEXT("Color"), Col);
			MID->SetVectorParameterValue(TEXT("Emissive"), Col * 0.29f);
			Mesh->SetMaterial(0, MID);
		}
	}
	// Rare things glint gold (a small, shadowless light): seen across a street at dusk.
	if (Valuable.Tier >= 2)
	{
		Glint->SetLightColor(ZSValuableCatalog::TierColor(2));
		Glint->SetIntensity(520.f);
		Glint->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
		Glint->SetVisibility(true);
	}
}

FVector AZSLootItem::GetLabelPoint() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 45.f);
}

FText AZSLootItem::GetInteractPrompt() const
{
	return FText::Format(NSLOCTEXT("ZS", "TakeValuable", "TAKE {0}  ${1}"), FText::FromString(Valuable.Name.ToUpper()), FText::AsNumber(Valuable.Value));
}

bool AZSLootItem::CanInteract(const AZSPlayerCharacter* Player) const
{
	return !bTaken && GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>() != nullptr;
}

void AZSLootItem::Interact(AZSPlayerCharacter* Player)
{
	AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	if (bTaken || !GM)
	{
		return;
	}
	bTaken = true;
	GM->AddValuable(Valuable, GetActorLocation());
	static const TCHAR* Sounds[] = {
		TEXT("/Game/ZS/Audio/Expedition/ZS_Pickup_Cheap.ZS_Pickup_Cheap"),
		TEXT("/Game/ZS/Audio/Expedition/ZS_Pickup_Medium.ZS_Pickup_Medium"),
		TEXT("/Game/ZS/Audio/Expedition/ZS_Pickup_Rare.ZS_Pickup_Rare") };
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, Sounds[FMath::Min<int32>(Valuable.Tier, 2)], nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySound2D(this, S, Valuable.Tier >= 2 ? 0.9f : 0.7f);
	}
	AZSHUD::Toast(Player, FText::Format(NSLOCTEXT("ZS", "TookValuable", "+ {0}   ${1}"), FText::FromString(Valuable.Name), FText::AsNumber(Valuable.Value)));
	Destroy();
}
