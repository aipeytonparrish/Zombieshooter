#include "World/ZSMachines.h"
#include "Player/ZSPlayerCharacter.h"
#include "Movement/ZSMovementComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSGoreSubsystem.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombies/ZSZombieBase.h"
#include "UI/ZSHUD.h"
#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Zombieshooter.h"

namespace
{
	const TCHAR* BuySoundPath = TEXT("/Game/InfimaGames/TacticalFPSAnimations/Weapons/AssaultRifle/Audio/Handling/Foley/A_TFA_AR_Handling_Cue.A_TFA_AR_Handling_Cue");
	const TCHAR* BoomSmall = TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Small_1-1_Cue.Explosion_Small_1-1_Cue");
	const TCHAR* BoomLarge = TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Large_3-1_Cue.Explosion_Large_3-1_Cue");
	const TCHAR* FireBurst = TEXT("/Game/RealisticFireFX/FX/FireBallBurst/NS_FireBurst_1.NS_FireBurst_1");
	const TCHAR* FireFloor = TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_02.NS_FireFloor_02");
	const TCHAR* SparkBurst = TEXT("/Game/RealisticFireFX/FX/Spark/Burst/NS_Spark_01.NS_Spark_01");
	const TCHAR* SparkLoop = TEXT("/Game/RealisticFireFX/FX/Spark/Loop/NS_SparkLoop_03.NS_SparkLoop_03");

	template <typename T>
	T* LoadQuiet(const TCHAR* Path)
	{
		return LoadObject<T>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	AZSGameState_Survival* SurvivalState(const UObject* Ctx)
	{
		return Ctx && Ctx->GetWorld() ? Ctx->GetWorld()->GetGameState<AZSGameState_Survival>() : nullptr;
	}
}

// =============================================================================================
// Base
// =============================================================================================

AZSMachineBase::AZSMachineBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(45.f, 50.f, 100.f));
	Box->SetCollisionProfileName(TEXT("NoCollision"));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionObjectType(ECC_WorldDynamic);   // not "level geometry" (zombie wall checks)
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);
	RootComponent = Box;

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Box);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(14.f);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Box);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(LightIntensity);
	Light->SetAttenuationRadius(450.f);
	Light->SetCastShadows(false);   // shadowless local lights (see the GPU-hang notes)
}

bool AZSMachineBase::IsPowerOn(const UWorld* World)
{
	const AZSGameState_Survival* GS = World ? World->GetGameState<AZSGameState_Survival>() : nullptr;
	return GS && GS->bPowerOn;
}

void AZSMachineBase::BeginPlay()
{
	Super::BeginPlay();
	BuySound = LoadQuiet<USoundBase>(BuySoundPath);
	Light->SetIntensity(LightIntensity);   // subclasses set LightIntensity after the base constructor made the light
	bPowerSeen = IsPowerOn(GetWorld());
	OnPowerChanged(bPowerSeen || !bNeedsPower);
}

void AZSMachineBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bOn = IsPowerOn(GetWorld());
	if (bOn && !bPowerSeen)
	{
		bPowerSeen = true;
		PowerFlicker = 1.4f + FMath::FRand() * 0.6f;
		OnPowerChanged(true);
	}
	if (PowerFlicker > 0.f)
	{
		PowerFlicker -= DeltaSeconds;
		Light->SetIntensity(PowerFlicker > 0.f && FMath::FRand() < 0.45f ? 0.f : LightIntensity);
	}
}

bool AZSMachineBase::Pay(AZSPlayerCharacter* Player, int32 Price) const
{
	AZSGameState_Survival* GS = SurvivalState(this);
	if (!GS || Price <= 0)
	{
		return GS != nullptr || Price <= 0;
	}
	if (GS->RunCash < Price)
	{
		AZSHUD::Toast(Player, FText::Format(NSLOCTEXT("ZS", "MachinePoor", "NEED ${0} MORE"), FText::AsNumber(Price - GS->RunCash)));
		return false;
	}
	GS->RunCash -= Price;
	return true;
}

bool AZSMachineBase::CheckPower(AZSPlayerCharacter* Player) const
{
	if (bNeedsPower && !IsPowerOn(GetWorld()))
	{
		AZSHUD::Toast(Player, NSLOCTEXT("ZS", "MachineNoPower", "NO POWER - START THE GENERATOR"));
		return false;
	}
	return true;
}

void AZSMachineBase::PlayBuySound(USoundBase* Sound) const
{
	if (USoundBase* S = Sound ? Sound : BuySound.Get())
	{
		UGameplayStatics::PlaySound2D(this, S);
	}
}

UMaterialInterface* AZSMachineBase::GlowMaterial()
{
	return LoadQuiet<UMaterialInterface>(TEXT("/Game/ZS/Materials/M_ZS_Glow.M_ZS_Glow"));
}

UStaticMeshComponent* AZSMachineBase::AddMesh(const TCHAR* Path, const FTransform& Relative, FName Name)
{
	UStaticMesh* M = LoadQuiet<UStaticMesh>(Path);
	if (!M)
	{
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name, RF_Transient);
	C->SetupAttachment(Box);
	C->SetStaticMesh(M);
	C->SetRelativeTransform(Relative);
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCanEverAffectNavigation(true);
	C->RegisterComponent();
	return C;
}

UStaticMeshComponent* AZSMachineBase::AddGlowPanel(const FTransform& Relative, const FLinearColor& Color, FName Name)
{
	UStaticMeshComponent* C = AddMesh(TEXT("/Engine/BasicShapes/Cube.Cube"), Relative, Name);
	if (!C)
	{
		return nullptr;
	}
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	if (UMaterialInterface* Glow = GlowMaterial())
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Glow, C);
		MID->SetVectorParameterValue(TEXT("Color"), Color * 0.45f);
		MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		MID->SetScalarParameterValue(TEXT("Fresnel"), 0.f);
		C->SetMaterial(0, MID);
	}
	return C;
}

// =============================================================================================
// Generator
// =============================================================================================

AZSPowerSwitch::AZSPowerSwitch()
{
	bNeedsPower = false;
	Cost = 0;
	Generator = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Generator"));
	Generator->SetupAttachment(Box);
	Generator->SetRelativeLocation(FVector(0.f, 0.f, -45.f));
	Generator->SetRelativeScale3D(FVector(1.35f));
	Generator->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetBoxExtent(FVector(60.f, 70.f, 50.f));
	Label->SetRelativeLocation(FVector(0.f, 0.f, 95.f));
	Label->SetText(NSLOCTEXT("ZS", "GenLabel", "GENERATOR"));
	Light->SetRelativeLocation(FVector(40.f, 0.f, 70.f));
	Light->SetLightColor(FLinearColor(1.f, 0.12f, 0.05f));
	Light->SetAttenuationRadius(260.f);
	LightIntensity = 4.f;
}

void AZSPowerSwitch::BeginPlay()
{
	if (USkeletalMesh* M = LoadQuiet<USkeletalMesh>(TEXT("/Game/InteractionAnimation/Meshes/SkeletalMesh/SKM_Generator.SKM_Generator")))
	{
		Generator->SetSkeletalMeshAsset(M);
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ZSPowerLight")))
		{
			TArray<ULightComponent*> Lights;
			It->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				PowerLights.Add({ L, L->Intensity });
				if (!IsPowerOn(GetWorld())) { L->SetIntensity(L->Intensity * 0.3f); }
			}
		}
	}
	Super::BeginPlay();
}

void AZSPowerSwitch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bOn = IsPowerOn(GetWorld());
	// A nudge for new players: rounds 2 and 4 without power, say where the generator is and what it does.
	if (const AZSGameState_Survival* GS = SurvivalState(this); GS && !bOn && GS->Round != TipRound && (GS->Round == 2 || GS->Round == 4))
	{
		TipRound = GS->Round;
		if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			AZSHUD::Toast(P, NSLOCTEXT("ZS", "PowerTip", "TIP: START THE GENERATOR (GENERATOR ROOM) TO POWER PERKS, THE FORGE AND TRAPS"));
		}
	}
	if (bOn && WarmUp < 0.f && PowerLights.Num() > 0)
	{
		WarmUp = 1.6f;   // the power just came on (from here or the ZSPower command)
	}
	FlickerTimer -= DeltaSeconds;
	if (FlickerTimer > 0.f)
	{
		return;
	}
	FlickerTimer = 0.08f;
	if (!bOn)
	{
		// No power: a few of the dim bulbs stutter.
		for (FPowerLight& P : PowerLights)
		{
			if (ULightComponent* L = P.Light.Get(); L && FMath::FRand() < 0.06f)
			{
				L->SetIntensity(P.Full * (FMath::FRand() < 0.5f ? 0.05f : 0.3f));
			}
		}
	}
	else if (WarmUp > 0.f)
	{
		WarmUp -= 0.08f;
		const bool bDone = WarmUp <= 0.f;
		for (FPowerLight& P : PowerLights)
		{
			if (ULightComponent* L = P.Light.Get())
			{
				L->SetIntensity(bDone || FMath::FRand() < 0.6f ? P.Full : P.Full * 0.2f);
			}
		}
		if (bDone)
		{
			WarmUp = 0.f;
		}
	}
}

void AZSPowerSwitch::OnPowerChanged(bool bOnIn)
{
	const bool bOn = IsPowerOn(GetWorld());   // the generator itself doesn't need power: go by the real state
	SetActorTickInterval(0.f);
	Light->SetLightColor(bOn ? FLinearColor(0.2f, 1.f, 0.3f) : FLinearColor(1.f, 0.12f, 0.05f));
	Label->SetTextRenderColor(bOn ? FColor(90, 255, 120) : FColor(255, 90, 60));
	Label->SetText(bOn ? NSLOCTEXT("ZS", "GenOn", "POWER ON") : NSLOCTEXT("ZS", "GenLabel", "GENERATOR"));
	if (bOn)
	{
		// Every light tagged ZSPowerLight comes on with it.
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("ZSPowerLight")))
			{
				TArray<ULightComponent*> Lights;
				It->GetComponents(Lights);
				for (ULightComponent* L : Lights) { L->SetVisibility(true); }
			}
		}
		if (!Exhaust)
		{
			if (UNiagaraSystem* Sys = LoadQuiet<UNiagaraSystem>(SparkLoop))
			{
				Exhaust = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Box, NAME_None, FVector(-20.f, 30.f, 40.f), FRotator::ZeroRotator,
					FVector(0.35f), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
			}
		}
	}
}

FText AZSPowerSwitch::GetInteractPrompt() const
{
	return NSLOCTEXT("ZS", "GenPrompt", "START THE GENERATOR");
}

bool AZSPowerSwitch::CanInteract(const AZSPlayerCharacter* Player) const
{
	return !bStarting && !IsPowerOn(GetWorld());
}

void AZSPowerSwitch::Interact(AZSPlayerCharacter* Player)
{
	if (bStarting || IsPowerOn(GetWorld()))
	{
		return;
	}
	bStarting = true;
	float Delay = 1.2f;
	if (UAnimSequence* Pull = LoadQuiet<UAnimSequence>(TEXT("/Game/InteractionAnimation/Animation/Generator/AS_Mesh_Generator_PullingCord_Success.AS_Mesh_Generator_PullingCord_Success")))
	{
		Generator->PlayAnimation(Pull, false);
		Delay = FMath::Clamp(Pull->GetPlayLength() * 0.8f, 0.4f, 2.5f);
	}
	PlayBuySound();
	TWeakObjectPtr<AZSPlayerCharacter> Who = Player;
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, Who]() { TurnOn(Who.Get()); }), Delay, false);
}

void AZSPowerSwitch::TurnOn(AZSPlayerCharacter* Player)
{
	AZSGameState_Survival* GS = SurvivalState(this);
	if (!GS)
	{
		return;
	}
	GS->bPowerOn = true;
	GS->PowerOnTime = GetWorld()->GetTimeSeconds();
	GS->AddPopup(NSLOCTEXT("ZS", "PowerPopup", "POWER RESTORED"), true);
	if (Player)
	{
		AZSHUD::Toast(Player, NSLOCTEXT("ZS", "PowerToast", "POWER ON - PERKS, THE FORGE AND TRAPS ARE LIVE"));
	}
	if (USoundBase* S = LoadQuiet<USoundBase>(BoomSmall))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation(), 0.6f, 0.5f);   // the engine catching, low and heavy
	}
	UE_LOG(LogZS, Log, TEXT("Power on (%s)"), *GetName());
}

// =============================================================================================
// Perk machine
// =============================================================================================

AZSPerkMachine::AZSPerkMachine()
{
	Box->SetBoxExtent(FVector(40.f, 45.f, 100.f));
	Label->SetRelativeLocation(FVector(36.f, 0.f, 128.f));   // just over the cabinet (rooms are 3 m high)
	Label->SetWorldSize(11.f);
	Light->SetRelativeLocation(FVector(70.f, 0.f, 60.f));
	LightIntensity = 14.f;
}

void AZSPerkMachine::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Label->SetText(FText::Format(NSLOCTEXT("ZS", "PerkLabel", "{0}\n{1}  ${2}"), AZSGameState_Survival::PerkName(Perk),
		AZSGameState_Survival::PerkBlurb(Perk), FText::AsNumber(Cost)));
}

void AZSPerkMachine::BeginPlay()
{
	BuildLook();
	Super::BeginPlay();
}

void AZSPerkMachine::BuildLook()
{
	const FLinearColor C = AZSGameState_Survival::PerkColor(Perk);
	// The cabinet's door faces the pack's -Y: turned so it faces the actor's +X (out into the room). Floor at the actor's
	// feet (actor origin 100 cm up, the box's centre).
	AddMesh(TEXT("/Game/PostApocalypticPack/Models/Props/SM_eletric-box.SM_eletric-box"),
		FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, 0.f, -100.f), FVector(1.f)), TEXT("Cabinet"));
	Sign = AddGlowPanel(FTransform(FRotator::ZeroRotator, FVector(33.f, 0.f, 72.f), FVector(0.02f, 0.5f, 0.32f)), C, TEXT("Sign"));
	// Lit edges down the front, so the machine reads from across the room.
	for (const float Y : { -31.f, 31.f })
	{
		if (UStaticMeshComponent* Strip = AddGlowPanel(FTransform(FRotator::ZeroRotator, FVector(31.f, Y, 0.f), FVector(0.02f, 0.03f, 1.9f)), C, NAME_None))
		{
			Strips.Add(Strip);
		}
	}
	Label->SetTextRenderColor(C.ToFColor(true));
	Label->SetText(FText::Format(NSLOCTEXT("ZS", "PerkLabel", "{0}\n{1}  ${2}"), AZSGameState_Survival::PerkName(Perk),
		AZSGameState_Survival::PerkBlurb(Perk), FText::AsNumber(Cost)));
	Light->SetLightColor(C);
}

void AZSPerkMachine::OnPowerChanged(bool bOn)
{
	if (Sign) { Sign->SetVisibility(bOn); }
	for (UStaticMeshComponent* S : Strips) { if (S) { S->SetVisibility(bOn); } }
	Light->SetVisibility(bOn);
	Label->SetVisibility(true);
}

FText AZSPerkMachine::GetInteractPrompt() const
{
	if (AZSGameState_Survival::HasPerkIn(GetWorld(), Perk))
	{
		return FText::Format(NSLOCTEXT("ZS", "PerkHave", "{0} - YOU HAVE IT"), AZSGameState_Survival::PerkName(Perk));
	}
	if (!IsPowerOn(GetWorld()))
	{
		return FText::Format(NSLOCTEXT("ZS", "PerkNoPower", "{0} - NEEDS POWER"), AZSGameState_Survival::PerkName(Perk));
	}
	return FText::Format(NSLOCTEXT("ZS", "PerkBuy", "BUY {0}  ${1}"), AZSGameState_Survival::PerkName(Perk), FText::AsNumber(Cost));
}

void AZSPerkMachine::Interact(AZSPlayerCharacter* Player)
{
	if (!Player || AZSGameState_Survival::HasPerkIn(GetWorld(), Perk) || !CheckPower(Player) || !Pay(Player, Cost))
	{
		return;
	}
	ApplyPerk(Player, Perk);
	PlayBuySound();
	AZSHUD::Toast(Player, FText::Format(NSLOCTEXT("ZS", "PerkGot", "{0}: {1}"), AZSGameState_Survival::PerkName(Perk), AZSGameState_Survival::PerkBlurb(Perk)));
}

void AZSPerkMachine::ApplyPerk(AZSPlayerCharacter* Player, EZSPerk Perk)
{
	AZSGameState_Survival* GS = SurvivalState(Player);
	if (!Player || !GS || GS->HasPerk(Perk))
	{
		return;   // once per run (the dev command could stack Fleet Foot)
	}
	GS->SetPerk(Perk, true);
	UZSHealthComponent* HC = Player->GetHealthComponent();
	switch (Perk)
	{
	case EZSPerk::IronHide:
		if (HC)
		{
			HC->MaxHealth = 200.f;
			HC->Heal(200.f);
		}
		break;
	case EZSPerk::FleetFoot:
		if (UZSMovementComponent* Move = Player->GetZSMovement())
		{
			Move->JogSpeed *= 1.12f;
			Move->SprintSpeed *= 1.12f;
		}
		break;
	case EZSPerk::SecondWind:
		if (HC)
		{
			HC->bCheatDeath = true;
			HC->OnCheatedDeath.RemoveAll(Player);
			HC->OnCheatedDeath.AddWeakLambda(Player, [Player]() { SecondWindBlast(Player); });
		}
		break;
	default:
		break;   // read where they apply (UZSWeaponComponent)
	}
}

void AZSPerkMachine::SecondWindBlast(AZSPlayerCharacter* Player)
{
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	if (AZSGameState_Survival* GS = World->GetGameState<AZSGameState_Survival>())
	{
		GS->SetPerk(EZSPerk::SecondWind, false);
		GS->AddPopup(NSLOCTEXT("ZS", "SecondWindPopup", "SECOND WIND!"), true);
	}
	UE_LOG(LogZS, Log, TEXT("Second Wind: shrugged off a killing blow"));
	// A shockwave: everything close is torn apart, the rest thrown back.
	const FVector Me = Player->GetActorLocation();
	for (TActorIterator<AZSZombieBase> It(World); It; ++It)
	{
		if (It->IsDead() || It->IsBoss())
		{
			continue;
		}
		const FVector To = It->GetActorLocation() - Me;
		const float D = To.Size();
		if (D < 450.f)
		{
			FPointDamageEvent Ev;
			Ev.Damage = 5000.f;
			Ev.ShotDirection = To.GetSafeNormal();
			Ev.HitInfo.ImpactPoint = It->GetActorLocation();
			It->TakeDamage(Ev.Damage, Ev, Player->GetController(), Player);
		}
		else if (D < 1000.f)
		{
			It->LaunchCharacter(To.GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 250.f), true, true);
		}
	}
	if (USoundBase* S = LoadQuiet<USoundBase>(BoomLarge))
	{
		UGameplayStatics::PlaySoundAtLocation(Player, S, Me);
	}
	AZSHUD::Toast(Player, NSLOCTEXT("ZS", "SecondWindToast", "SECOND WIND - YOU GOT BACK UP"));
}

// =============================================================================================
// The Forge
// =============================================================================================

AZSUpgradeStation::AZSUpgradeStation()
{
	Cost = 5000;
	Box->SetBoxExtent(FVector(40.f, 70.f, 100.f));
	Label->SetRelativeLocation(FVector(30.f, 0.f, 120.f));
	Label->SetWorldSize(22.f);
	Label->SetTextRenderColor(FColor(255, 140, 40));
	Light->SetRelativeLocation(FVector(80.f, 0.f, 40.f));
	Light->SetLightColor(FLinearColor(1.f, 0.4f, 0.08f));
	LightIntensity = 45.f;
}

void AZSUpgradeStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Label->SetText(FText::Format(NSLOCTEXT("ZS", "ForgeLabel", "THE FORGE\nUPGRADE YOUR GUN  ${0}"), FText::AsNumber(Cost)));
}

void AZSUpgradeStation::BeginPlay()
{
	BuildLook();
	Super::BeginPlay();
}

void AZSUpgradeStation::BuildLook()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	// The wall panel stands out from its back face (the pack's +Y): turned to stand out along the actor's +X.
	AddMesh(TEXT("/Game/PostApocalypticPack/Models/Props/SM_eletric-panel3.SM_eletric-panel3"),
		FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, -12.f, -100.f), FVector(1.f)), TEXT("Panel"));
	// A glowing slot along the front where the gun goes in.
	AddGlowPanel(FTransform(FRotator::ZeroRotator, FVector(10.f, 0.f, -10.f), FVector(0.02f, 0.9f, 0.06f)), FLinearColor(1.f, 0.35f, 0.05f), TEXT("Slot"));
	Label->SetText(FText::Format(NSLOCTEXT("ZS", "ForgeLabel", "THE FORGE\nUPGRADE YOUR GUN  ${0}"), FText::AsNumber(Cost)));
}

void AZSUpgradeStation::OnPowerChanged(bool bOn)
{
	Light->SetVisibility(bOn);
	if (bOn)
	{
		if (UNiagaraSystem* Sys = LoadQuiet<UNiagaraSystem>(SparkLoop))
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Box, NAME_None, FVector(12.f, 40.f, 30.f), FRotator::ZeroRotator, FVector(0.4f),
				EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
		}
	}
}

FText AZSUpgradeStation::GetInteractPrompt() const
{
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const AZSWeaponBase* W = Char && Char->GetWeaponComponent() ? Char->GetWeaponComponent()->GetCurrentWeapon() : nullptr;
	if (!IsPowerOn(GetWorld()))
	{
		return NSLOCTEXT("ZS", "ForgeNoPower", "THE FORGE - NEEDS POWER");
	}
	if (W && W->IsForged())
	{
		return NSLOCTEXT("ZS", "ForgeDone", "THIS GUN IS ALREADY FORGED");
	}
	return FText::Format(NSLOCTEXT("ZS", "ForgePrompt", "FORGE {0}  ${1}"), W ? W->Stats.DisplayName : FText::GetEmpty(), FText::AsNumber(Cost));
}

void AZSUpgradeStation::Interact(AZSPlayerCharacter* Player)
{
	AZSWeaponBase* W = Player && Player->GetWeaponComponent() ? Player->GetWeaponComponent()->GetCurrentWeapon() : nullptr;
	if (!W || !CheckPower(Player))
	{
		return;
	}
	if (W->IsForged())
	{
		AZSHUD::Toast(Player, NSLOCTEXT("ZS", "ForgeAlready", "ALREADY FORGED - BRING ANOTHER GUN"));
		return;
	}
	if (!Pay(Player, Cost))
	{
		return;
	}
	W->Forge();
	if (UNiagaraSystem* Sys = LoadQuiet<UNiagaraSystem>(SparkBurst))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Sys, GetActorTransform().TransformPosition(FVector(14.f, 0.f, -10.f)));
	}
	if (USoundBase* S = LoadQuiet<USoundBase>(BoomSmall))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation(), 0.35f, 1.6f);   // a hiss and clank
	}
	PlayBuySound();
	AZSHUD::Toast(Player, FText::Format(NSLOCTEXT("ZS", "ForgeDoneToast", "{0} - {1}, HITS HARDER, BIGGER MAGS"), W->Stats.DisplayName, ZSForgedRounds::Name(W->GetForgedRound())));
}

// =============================================================================================
// Fire trap
// =============================================================================================

AZSFireTrap::AZSFireTrap()
{
	Cost = 1000;
	Lever = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Lever"));
	Lever->SetupAttachment(Box);
	Lever->SetRelativeLocation(FVector(0.f, 0.f, -100.f));
	Lever->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
	Lever->SetRelativeScale3D(FVector(0.75f));
	Lever->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetBoxExtent(FVector(35.f, 45.f, 100.f));
	Label->SetRelativeLocation(FVector(20.f, 0.f, 30.f));
	Label->SetWorldSize(11.f);
	Label->SetTextRenderColor(FColor(255, 150, 60));
	Light->SetRelativeLocation(FVector(40.f, 0.f, 20.f));
	Light->SetLightColor(FLinearColor(1.f, 0.5f, 0.1f));
	LightIntensity = 8.f;
	Light->SetAttenuationRadius(220.f);
}

FBox AZSFireTrap::TrapBox() const
{
	return FBox(TrapOffset - TrapExtent, TrapOffset + TrapExtent);
}

void AZSFireTrap::BeginPlay()
{
	if (USkeletalMesh* M = LoadQuiet<USkeletalMesh>(TEXT("/Game/InteractionAnimation/Meshes/SkeletalMesh/SKM_Lever.SKM_Lever")))
	{
		Lever->SetSkeletalMeshAsset(M);
	}
	Label->SetText(FText::Format(NSLOCTEXT("ZS", "TrapLabel", "FIRE TRAP  ${0}"), FText::AsNumber(Cost)));
	// Flames on a grid across the floor of the trap box, off until it's lit.
	if (UNiagaraSystem* Sys = LoadQuiet<UNiagaraSystem>(FireFloor))
	{
		const int32 NX = FMath::Clamp(FMath::RoundToInt(TrapExtent.X / 70.f), 1, 4);
		const int32 NY = FMath::Clamp(FMath::RoundToInt(TrapExtent.Y / 70.f), 1, 4);
		for (int32 ix = 0; ix < NX; ++ix)
		{
			for (int32 iy = 0; iy < NY; ++iy)
			{
				FVector P(TrapOffset.X - TrapExtent.X + TrapExtent.X * 2.f * (ix + 0.5f) / NX,
					TrapOffset.Y - TrapExtent.Y + TrapExtent.Y * 2.f * (iy + 0.5f) / NY, TrapOffset.Z);
				// On the floor, wherever it is (the box reaches below it).
				const FVector W = GetActorTransform().TransformPosition(P);
				FHitResult Floor;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTrapFloor), false, this);
				P.Z = GetWorld()->LineTraceSingleByChannel(Floor, W + FVector(0.f, 0.f, 50.f), W - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q)
					? GetActorTransform().InverseTransformPosition(Floor.ImpactPoint + FVector(0.f, 0.f, 2.f)).Z : TrapOffset.Z - TrapExtent.Z + 2.f;
				UNiagaraComponent* F = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Box, NAME_None, P, FRotator::ZeroRotator, FVector(1.1f),
					EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None, false);
				if (F)
				{
					F->Deactivate();
					Flames.Add(F);
				}
			}
		}
	}
	FireLight = NewObject<UPointLightComponent>(this, TEXT("FireLight"), RF_Transient);
	FireLight->SetupAttachment(Box);
	FireLight->SetRelativeLocation(TrapOffset + FVector(0.f, 0.f, -TrapExtent.Z + 80.f));
	FireLight->SetIntensityUnits(ELightUnits::Candelas);
	FireLight->SetIntensity(0.f);
	FireLight->SetAttenuationRadius(FMath::Max(TrapExtent.X, TrapExtent.Y) * 3.f);
	FireLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f));
	FireLight->SetCastShadows(false);
	FireLight->RegisterComponent();
	Super::BeginPlay();
}

FText AZSFireTrap::GetInteractPrompt() const
{
	if (!IsPowerOn(GetWorld()))
	{
		return NSLOCTEXT("ZS", "TrapNoPower", "FIRE TRAP - NEEDS POWER");
	}
	if (ActiveLeft > 0.f)
	{
		return NSLOCTEXT("ZS", "TrapBurning", "FIRE TRAP BURNING");
	}
	if (CooldownLeft > 0.f)
	{
		return FText::Format(NSLOCTEXT("ZS", "TrapCooling", "FIRE TRAP COOLING DOWN  {0}s"), FText::AsNumber(FMath::CeilToInt(CooldownLeft)));
	}
	return FText::Format(NSLOCTEXT("ZS", "TrapPrompt", "LIGHT THE FIRE TRAP  ${0}"), FText::AsNumber(Cost));
}

bool AZSFireTrap::CanInteract(const AZSPlayerCharacter* Player) const
{
	return true;   // the prompt shows its state
}

void AZSFireTrap::Interact(AZSPlayerCharacter* Player)
{
	if (ActiveLeft > 0.f || CooldownLeft > 0.f || !CheckPower(Player) || !Pay(Player, Cost))
	{
		return;
	}
	Owner = Player ? Player->GetController() : nullptr;
	if (UAnimSequence* Pull = LoadQuiet<UAnimSequence>(TEXT("/Game/InteractionAnimation/Animation/Lever/AS_Mesh_Lever_FrontToBack.AS_Mesh_Lever_FrontToBack")))
	{
		Lever->PlayAnimation(Pull, false);
	}
	PlayBuySound();
	SetBurning(true);
	if (USoundBase* S = LoadQuiet<USoundBase>(BoomSmall))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, GetActorTransform().TransformPosition(TrapOffset), 0.5f, 0.7f);   // whoomph
	}
}

void AZSFireTrap::SetBurning(bool bOn)
{
	ActiveLeft = bOn ? ActiveTime : 0.f;
	for (UNiagaraComponent* F : Flames)
	{
		if (F) { bOn ? F->Activate(true) : F->Deactivate(); }
	}
	if (!bOn)
	{
		CooldownLeft = CooldownTime;
		FireLight->SetIntensity(0.f);
		if (UAnimSequence* Back = LoadQuiet<UAnimSequence>(TEXT("/Game/InteractionAnimation/Animation/Lever/AS_Mesh_Lever_BackToFront.AS_Mesh_Lever_BackToFront")))
		{
			Lever->PlayAnimation(Back, false);
		}
	}
}

void AZSFireTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (CooldownLeft > 0.f)
	{
		CooldownLeft = FMath::Max(0.f, CooldownLeft - DeltaSeconds);
	}
	if (ActiveLeft <= 0.f)
	{
		return;
	}
	ActiveLeft -= DeltaSeconds;
	FireLight->SetIntensity(60.f + 40.f * FMath::FRand());
	const FTransform T = GetActorTransform();
	const FBox Local = TrapBox();
	// Burn what's inside, four times a second (~260 a second; even brutes don't walk through for long). Plain damage, not
	// point hits: a hit every frame meant blood spray and a flinch 20 times a second per zombie.
	BurnTimer -= DeltaSeconds;
	if (BurnTimer <= 0.f)
	{
		BurnTimer = 0.25f;
		TArray<AZSZombieBase*> Inside;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && Local.IsInside(T.InverseTransformPosition(It->GetActorLocation()))) { Inside.Add(*It); }
		}
		for (AZSZombieBase* Z : Inside)
		{
			if (IsValid(Z) && !Z->IsDead())
			{
				Z->TakeDamage(65.f * (Z->IsBoss() ? 0.3f : 1.f), FDamageEvent(UDamageType::StaticClass()), Owner.Get(), this);
			}
		}
	}
	PlayerBurnTimer -= DeltaSeconds;
	if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0); P && PlayerBurnTimer <= 0.f && Local.IsInside(T.InverseTransformPosition(P->GetActorLocation())))
	{
		PlayerBurnTimer = 0.5f;
		UGameplayStatics::ApplyDamage(P, 10.f, nullptr, this, UDamageType::StaticClass());
	}
	if (ActiveLeft <= 0.f)
	{
		SetBurning(false);
	}
}

// =============================================================================================
// Explosive barrel
// =============================================================================================

AZSExplosiveBarrel::AZSExplosiveBarrel()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	Tags.Add(TEXT("ZSShootable"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Mesh);
	Flash->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Flash->SetIntensityUnits(ELightUnits::Candelas);
	Flash->SetIntensity(0.f);
	Flash->SetAttenuationRadius(1400.f);
	Flash->SetLightColor(FLinearColor(1.f, 0.55f, 0.15f));
	Flash->SetCastShadows(false);
}

void AZSExplosiveBarrel::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = LoadQuiet<UStaticMesh>(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrel1.SM_barrel1")))
	{
		Mesh->SetStaticMesh(M);
		SetActorScale3D(FVector(0.62f));
	}
	else if (UStaticMesh* Cyl = LoadQuiet<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
	{
		Mesh->SetStaticMesh(Cyl);
		Mesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.8f));
	}
	// A red warning glow on the drum so it reads as "shoot me".
	if (UMaterialInterface* Glow = LoadQuiet<UMaterialInterface>(TEXT("/Game/ZS/Materials/M_ZS_Glow.M_ZS_Glow")))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Glow, this);
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.08f, 0.02f) * 2.f);
		MID->SetScalarParameterValue(TEXT("Opacity"), 0.35f);
		MID->SetScalarParameterValue(TEXT("Fresnel"), 3.f);
		Mesh->SetOverlayMaterial(MID);
	}
}

float AZSExplosiveBarrel::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bGone || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	Taken += DamageAmount;
	if (Taken >= Toughness)
	{
		Explode(EventInstigator);
	}
	return DamageAmount;
}

void AZSExplosiveBarrel::Explode(AController* By)
{
	if (bGone)
	{
		return;
	}
	bGone = true;
	ChainDelay = -1.f;
	const AZSGameState_Survival* GS = SurvivalState(this);
	GoneRound = GS ? GS->Round : 0;
	const FVector C = GetActorLocation() + FVector(0.f, 0.f, 50.f);
	Mesh->SetVisibility(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flash->SetVisibility(true);
	FlashLeft = 0.35f;

	if (UNiagaraSystem* Sys = LoadQuiet<UNiagaraSystem>(FireBurst))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Sys, C, FRotator::ZeroRotator, FVector(1.6f));
	}
	if (USoundBase* S = LoadQuiet<USoundBase>(BoomLarge))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, C);
	}
	// Zombies: full damage near the drum, falling off; close ones lose limbs (the blast "hits" an arm or leg).
	static const FName Limbs[] = { TEXT("thigh_l"), TEXT("thigh_r"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("calf_l"), TEXT("calf_r"), TEXT("head") };
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead())
		{
			continue;
		}
		const FVector To = It->GetActorLocation() - C;
		const float D = To.Size();
		if (D > Radius)
		{
			continue;
		}
		const float Falloff = 1.f - FMath::Square(D / Radius) * 0.75f;
		FPointDamageEvent Ev;
		Ev.Damage = Damage * Falloff * (It->IsBoss() ? 0.25f : 1.f);
		Ev.ShotDirection = (To.GetSafeNormal() + FVector(0.f, 0.f, 0.6f)).GetSafeNormal();
		Ev.HitInfo.ImpactPoint = It->GetActorLocation();
		if (D < Radius * 0.6f)
		{
			Ev.HitInfo.BoneName = Limbs[FMath::RandRange(0, UE_ARRAY_COUNT(Limbs) - 1)];
		}
		It->TakeDamage(Ev.Damage, Ev, By, this);
	}
	// The player: hurts, rarely kills.
	if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const float D = FVector::Dist(P->GetActorLocation(), C);
		if (D < Radius)
		{
			UGameplayStatics::ApplyDamage(P, 12.f + 45.f * (1.f - D / Radius), nullptr, this, UDamageType::StaticClass());
			AZSHUD::AddScreenBlood(P, 0.3f);
		}
	}
	// Other drums nearby go up a moment later.
	for (TActorIterator<AZSExplosiveBarrel> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->bGone && It->ChainDelay < 0.f && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < Radius * 0.9f)
		{
			It->ChainDelay = 0.18f + FMath::FRand() * 0.15f;
			It->ChainBy = By;
		}
	}
	if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->SpawnSplat(GetActorLocation() + FVector(0.f, 0.f, 2.f), FVector::UpVector, 140.f);   // scorch-dark splash
	}
}

void AZSExplosiveBarrel::Restore()
{
	bGone = false;
	Taken = 0.f;
	Mesh->SetVisibility(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void AZSExplosiveBarrel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashLeft > 0.f)
	{
		FlashLeft -= DeltaSeconds;
		Flash->SetIntensity(FMath::Max(0.f, FlashLeft / 0.35f) * 900.f);
	}
	if (ChainDelay >= 0.f)
	{
		ChainDelay -= DeltaSeconds;
		if (ChainDelay < 0.f)
		{
			Explode(ChainBy.Get());
		}
	}
	if (bGone && FlashLeft <= 0.f)
	{
		const AZSGameState_Survival* GS = SurvivalState(this);
		if (GS && GS->Round > GoneRound)
		{
			Restore();   // a fresh drum every round
		}
	}
}
