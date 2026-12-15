#include "World/ZSLootCrate.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Core/ZSValuableCatalog.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Player/ZSPlayerCharacter.h"
#include "Combat/ZSHealthComponent.h"
#include "UI/ZSHUD.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

TArray<TWeakObjectPtr<AZSLootCrate>> AZSLootCrate::Registry;

namespace
{
	// Search time, finds (min, max) and tier odds per kind.
	constexpr float SearchSeconds[3] = { 1.5f, 2.2f, 3.0f };
	constexpr int32 FindsMin[3] = { 2, 3, 3 };
	constexpr int32 FindsMax[3] = { 3, 4, 5 };
	constexpr float SearchReach = 450.f;   // the use prompt reaches ~3.4 m to the padded box's surface
}

AZSLootCrate::AZSLootCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	UseBox = CreateDefaultSubobject<UBoxComponent>(TEXT("UseBox"));
	RootComponent = UseBox;
	UseBox->SetBoxExtent(FVector(50.f));
	UseBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseBox->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);
	UseBox->SetCanEverAffectNavigation(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(UseBox);
	// Solid (you and the dead walk round it), but it doesn't carve the NavMesh: it's small and placed against walls.
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(UseBox);
	Glow->SetCastShadows(false);
	Glow->SetAttenuationRadius(170.f);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(6.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.25f));
	Glow->SetVolumetricScatteringIntensity(0.f);
}

FText AZSLootCrate::KindName(uint8 InKind)
{
	switch (InKind)
	{
	case 2: return NSLOCTEXT("ZS", "CrateLocker", "SUPPLY LOCKER");
	case 1: return NSLOCTEXT("ZS", "CrateMilitary", "MILITARY CRATE");
	default: return NSLOCTEXT("ZS", "CrateSupply", "SUPPLY BOX");
	}
}

FText AZSLootCrate::GetKindName() const
{
	return KindName(Kind);
}

void AZSLootCrate::Setup(uint8 InKind, float InDepth, const FVector& WallDir)
{
	Kind = FMath::Min<uint8>(InKind, 2);
	Depth = FMath::Clamp(InDepth, 0.f, 1.f);
	static const TCHAR* Supply[] = {
		TEXT("/Game/UndergroundBunker/Meshes/SM_box1.SM_box1"),
		TEXT("/Game/UndergroundBunker/Meshes/SM_box2.SM_box2"),
		TEXT("/Game/UndergroundBunker/Meshes/SM_box3.SM_box3") };
	const TCHAR* Path = Kind == 2 ? TEXT("/Game/UndergroundBunker/Meshes/SM_Locker.SM_Locker")
		: (Kind == 1 ? TEXT("/Game/UndergroundBunker/Meshes/SM_WeaponBox.SM_WeaponBox") : Supply[FMath::RandRange(0, 2)]);
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SM)
	{
		SM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
	Mesh->SetStaticMesh(SM);
	// Real-world sizes: a box ~70 cm, a crate ~110 cm long, a locker ~190 cm tall. Keep the model's own scale unless
	// it's far off.
	const FBox B = SM ? SM->GetBoundingBox() : FBox(FVector(-50.f), FVector(50.f));
	const FVector Ext = B.GetSize();
	const float Want = Kind == 2 ? 190.f : (Kind == 1 ? 110.f : 70.f);
	const float Have = Kind == 2 ? Ext.Z : Ext.GetMax();
	float S = 1.f;
	if (Have > KINDA_SMALL_NUMBER && (Have > Want * 1.5f || Have < Want * 0.6f))
	{
		S = Want / Have;
	}
	Mesh->SetRelativeScale3D(FVector(S));
	// Seat it: the actor (and the use box round the model) sits at the model's middle; the model's bottom on the
	// ground it was spawned on; centred.
	const FVector Center = B.GetCenter() * S;
	const FVector Half = Ext * S * 0.5f;
	LabelHeight = Ext.Z * S + 60.f;
	UseBox->SetBoxExtent(FVector(Half.X + 25.f, Half.Y + 25.f, Half.Z + 15.f));
	Mesh->SetRelativeLocation(FVector(-Center.X, -Center.Y, -B.Min.Z * S - (Half.Z + 15.f)));
	SetActorLocation(GetActorLocation() + FVector(0.f, 0.f, Half.Z + 15.f));
	Glow->SetRelativeLocation(FVector(0.f, 0.f, Half.Z + 40.f));
	// Back to the wall (the thin side along it), stepped off it by its own depth.
	if (!WallDir.IsNearlyZero())
	{
		const bool bLongX = Ext.X >= Ext.Y;
		const float Yaw = WallDir.Rotation().Yaw + (bLongX ? 90.f : 0.f);
		SetActorRotation(FRotator(0.f, Yaw, 0.f));
		const float HalfDepth = (bLongX ? Ext.Y : Ext.X) * S * 0.5f;
		SetActorLocation(GetActorLocation() - WallDir.GetSafeNormal2D() * (HalfDepth + 8.f));
	}
	else
	{
		SetActorRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
	}
	// A faint warm glint so the better ones catch the eye in the dark (none on the plain boxes).
	Glow->SetIntensity(Kind == 2 ? 1.6f : 1.1f);
	Glow->SetVisibility(Kind > 0);
}

void AZSLootCrate::BeginPlay()
{
	Super::BeginPlay();
	Registry.RemoveAll([](const TWeakObjectPtr<AZSLootCrate>& W) { return !W.IsValid(); });
	Registry.Add(this);
}

void AZSLootCrate::EndPlay(const EEndPlayReason::Type Reason)
{
	Registry.Remove(this);
	Super::EndPlay(Reason);
}

FVector AZSLootCrate::GetLabelPoint() const
{
	return Glow->GetComponentLocation() + FVector(0.f, 0.f, 30.f);
}

float AZSLootCrate::GetSearchProgress() const
{
	if (!SearchingPlayer.IsValid())
	{
		return bOpened ? 1.f : 0.f;
	}
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - SearchStart) / SearchSeconds[Kind], 0.f, 1.f);
}

FText AZSLootCrate::GetInteractPrompt() const
{
	return FText::Format(Kind == 2 ? NSLOCTEXT("ZS", "CrateForce", "FORCE {0}") : NSLOCTEXT("ZS", "CrateSearch", "SEARCH {0}"), GetKindName());
}

bool AZSLootCrate::CanInteract(const AZSPlayerCharacter* Player) const
{
	return !bOpened && !SearchingPlayer.IsValid() && GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>() != nullptr;
}

void AZSLootCrate::Interact(AZSPlayerCharacter* Player)
{
	if (!Player || !CanInteract(Player))
	{
		return;
	}
	SearchingPlayer = Player;
	SearchStart = GetWorld()->GetTimeSeconds();
	NextRummage = SearchStart;
	SetActorTickEnabled(true);
}

void AZSLootCrate::CancelSearch()
{
	SearchingPlayer.Reset();
	SetActorTickEnabled(false);
}

void AZSLootCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AZSPlayerCharacter* Player = SearchingPlayer.Get();
	const UZSHealthComponent* Health = Player ? Player->GetHealthComponent() : nullptr;
	const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
	if (!GS || GS->Phase == EZSRoundPhase::GameOver || GS->ExfilState == 2)
	{
		CancelSearch();   // the run is over (or you're on the bird)
		return;
	}
	if (!Player || (Health && Health->IsDead()) || FVector::Dist(Player->GetActorLocation(), GetActorLocation()) > SearchReach)
	{
		if (Player && !(Health && Health->IsDead()))
		{
			AZSHUD::Toast(Player, NSLOCTEXT("ZS", "SearchStopped", "SEARCH STOPPED - STAY CLOSE"));
		}
		CancelSearch();
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextRummage)
	{
		// Rummaging: the clack of things being shoved about.
		static const TCHAR* Rummage[] = {
			TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-1_Cue.Handle_Ammo_1-1_Cue"),
			TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-4_Cue.Handle_Ammo_1-4_Cue"),
			TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-7_Cue.Handle_Ammo_1-7_Cue"),
			TEXT("/Game/GunSoundsPackVol1/Foley/cue/Handle_Ammo_1-10_Cue.Handle_Ammo_1-10_Cue") };
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, Rummage[FMath::RandRange(0, 3)], nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation(), 0.55f, FMath::FRandRange(0.8f, 1.05f));
		}
		NextRummage = Now + FMath::FRandRange(0.35f, 0.55f);
	}
	if (Now - SearchStart >= SearchSeconds[Kind])
	{
		Open(Player);
	}
}

void AZSLootCrate::Open(AZSPlayerCharacter* Player)
{
	CancelSearch();
	bOpened = true;
	Glow->SetVisibility(false);
	if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this)) { Missions->Record(EZSMissionStat::CratesSearched); }
	AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	if (!GM)
	{
		return;
	}
	FRandomStream Rand(FMath::Rand());
	const int32 Finds = Rand.RandRange(FindsMin[Kind], FindsMax[Kind]);
	// Odds of a rare and of a valuable (else scrap), by kind, better deeper in.
	// (A city's worth of containers holds ~$70,000; the $10,000 target is 6-10 of them, or fewer with luck.)
	const float RareOdds[3] = { 0.01f + 0.02f * Depth, 0.04f + 0.05f * Depth, 0.08f + 0.08f * Depth };
	const float MidOdds[3] = { 0.28f + 0.10f * Depth, 0.50f + 0.10f * Depth, 0.55f + 0.10f * Depth };
	TArray<FZSValuable> Found;
	uint8 Best = 0;
	for (int32 i = 0; i < Finds; ++i)
	{
		const float Roll = Rand.FRand();
		const uint8 Tier = Roll < RareOdds[Kind] ? 2 : (Roll < RareOdds[Kind] + MidOdds[Kind] ? 1 : 0);
		const AZSGameState_Survival* LootGS = GetWorld() ? GetWorld()->GetGameState<AZSGameState_Survival>() : nullptr;
		const FZSValuable V = ZSValuableCatalog::Roll(ZSValuableCatalog::Pick(Tier, Rand, LootGS ? LootGS->LootRegion : NAME_None), Rand, LootGS ? LootGS->LootScale : 1.f);
		GM->AddValuable(V, GetActorLocation());
		Found.Add(V);
		Best = FMath::Max(Best, V.Tier);
	}
	static const TCHAR* Sounds[] = {
		TEXT("/Game/ZS/Audio/Expedition/ZS_Pickup_Cheap.ZS_Pickup_Cheap"),
		TEXT("/Game/ZS/Audio/Expedition/ZS_Pickup_Medium.ZS_Pickup_Medium"),
		TEXT("/Game/ZS/Audio/Expedition/ZS_Pickup_Rare.ZS_Pickup_Rare") };
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, Sounds[Best], nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySound2D(this, S, Best >= 2 ? 0.95f : 0.75f);
	}
	AZSHUD::ShowLootReveal(Player, GetKindName(), Found);
	UE_LOG(LogZS, Log, TEXT("Expedition: searched %s, %d finds (best tier %d)"), *GetKindName().ToString(), Found.Num(), Best);
}

bool AZSLootCrate::IsSearchingBy(const APawn* Pawn) const
{
	return Pawn && SearchingPlayer.Get() == Pawn;
}
