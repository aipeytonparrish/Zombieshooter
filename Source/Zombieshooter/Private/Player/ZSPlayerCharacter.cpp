#include "Player/ZSPlayerCharacter.h"
#include "Engine/OverlapResult.h"
#include "Zombies/ZSPackSubsystem.h"
#include "Core/ZSGearCatalog.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "Zombies/ZSZombieBase.h"
#include "EngineUtils.h"
#include "Player/ZSCameraComponent.h"
#include "Player/ZSPlayerController.h"
#include "Movement/ZSMovementComponent.h"
#include "Input/ZSInputSet.h"
#include "Core/ZSGameUserSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Player/ZSFirstPersonArmsComponent.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Interaction/ZSInteractionComponent.h"
#include "Core/ZSGameMode_Sandbox.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Core/ZSCharacterCatalog.h"
#include "Player/ZSBodyGlovesComponent.h"
#include "Profile/ZSProfileSubsystem.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSequence.h"
#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSCoverComponent.h"
#include "Bunker/ZSBunkerGameMode.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Zombieshooter.h"
#include "HAL/IConsoleManager.h"
#include "UI/ZSHUD.h"
#include "GameFramework/PlayerStart.h"
#include "World/ZSGrenade.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "NavigationInvokerComponent.h"
#include "Components/SpotLightComponent.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Raid/ZSGameMode_Raid.h"

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarZSCamInspect(TEXT("zs.CamInspect"), 0,
	TEXT("Dev: look at the player's hands up close. 1 = from the right, 2 = from the front-left, 3 = from above-right, 4 = from the left. 5 = the nearest living zombie's face. 6 = overhead. 7 / 8 = the head from the front / side."));
static TAutoConsoleVariable<int32> CVarZSThirdPerson(TEXT("zs.ThirdPerson"), 0,
	TEXT("Dev: 1 = the retired over-the-shoulder camera (read when the player spawns). 0 = first person (the game)."));
static TAutoConsoleVariable<float> CVarZSCamInspectDist(TEXT("zs.CamInspectDist"), 75.f, TEXT("Dev: zs.CamInspect distance (cm)."));
#endif
// The raid's camera: very close over the shoulder, closer still when aiming. Read every frame, so they tune live.
static TAutoConsoleVariable<float> CVarRaidCamDist(TEXT("zs.Raid.CamDist"), 112.f, TEXT("Raid camera: distance behind the shoulder (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamSide(TEXT("zs.Raid.CamSide"), 52.f, TEXT("Raid camera: how far out to the side of the head (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamUp(TEXT("zs.Raid.CamUp"), 12.f, TEXT("Raid camera: height above the eye line (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamAimDist(TEXT("zs.Raid.CamAimDist"), 58.f, TEXT("Raid camera: distance behind the shoulder while aiming (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamAimSide(TEXT("zs.Raid.CamAimSide"), 47.f, TEXT("Raid camera: side offset while aiming (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamAimUp(TEXT("zs.Raid.CamAimUp"), 8.f, TEXT("Raid camera: height while aiming (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamFOV(TEXT("zs.Raid.CamFOV"), -6.f, TEXT("Raid camera: field of view added to the settings FOV (degrees)."));
static TAutoConsoleVariable<float> CVarRaidLeanCam(TEXT("zs.Raid.LeanCam"), 38.f, TEXT("Raid lean: how far the camera goes out to the side at a full lean (cm)."));
static TAutoConsoleVariable<float> CVarRaidLeanBody(TEXT("zs.Raid.LeanBody"), 22.f, TEXT("Raid lean: how far the upper body tips at a full lean (degrees)."));
static TAutoConsoleVariable<float> CVarRaidLeanRoll(TEXT("zs.Raid.LeanRoll"), 6.f, TEXT("Raid lean: how far the picture tilts at a full lean (degrees; 0 = level)."));
static TAutoConsoleVariable<float> CVarRaidRegenDelay(TEXT("zs.Raid.RegenDelay"), 7.f, TEXT("Raid: seconds without being hit before the player's health starts to come back. Read at spawn."));
static TAutoConsoleVariable<float> CVarRaidRegenRate(TEXT("zs.Raid.RegenRate"), 9.f, TEXT("Raid: health per second once it does (0 = none). Read at spawn."));
static TAutoConsoleVariable<float> CVarRaidAgility(TEXT("zs.Raid.Agility"), 1.f,
	TEXT("Raid: how much quicker on the feet than the zombie modes (0 = the same, 1 = the default: faster to start, stop and turn, quicker crouched). Read when the player spawns."));
static TAutoConsoleVariable<float> CVarZSViewModelFOV(TEXT("zs.ViewModelFOV"), 80.f,
	TEXT("Field of view the arms and held gun are drawn with (the world uses the settings FOV). 0 = same as the world."));
static TAutoConsoleVariable<float> CVarZSViewModelScale(TEXT("zs.ViewModelScale"), 0.6f,
	TEXT("Depth squash of the arms / held gun toward the camera (keeps them out of walls). 1 = none."));

namespace
{
	/** First person is the game; the over-the-shoulder camera survives only as a dev option. */
	bool ZSWantsFirstPerson()
	{
#if UE_BUILD_SHIPPING
		return true;
#else
		return CVarZSThirdPerson.GetValueOnGameThread() == 0;
#endif
	}
}

AZSPlayerCharacter::AZSPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UZSMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);

	// Eye heights are measured from the capsule centre: standing eye ~160 cm, crouched ~86 cm above the floor.
	BaseEyeHeight = 70.f;
	CrouchedEyeHeight = 34.f;

	JumpMaxCount = 2;       // ground jump + double jump
	JumpMaxHoldTime = 0.f;  // every press is a discrete jump

	// Third person: the body turns itself (toward the crosshair when aiming, toward travel otherwise) - see UpdateFacing.
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// Open map: navigation is generated in a 75 m circle round the player (zombies spawn inside 52 m) and dropped
	// beyond 95 m. Other maps' navigation systems ignore invokers.
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(7500.f, 9500.f);

	ShoulderBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("ShoulderBoom"));
	ShoulderBoom->SetupAttachment(GetCapsuleComponent());
	ShoulderBoom->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	ShoulderBoom->TargetArmLength = ArmLength;
	ShoulderBoom->SocketOffset = ShoulderOffset;
	ShoulderBoom->bUsePawnControlRotation = true;
	ShoulderBoom->bDoCollisionTest = true;
	ShoulderBoom->ProbeSize = 14.f;
	ShoulderBoom->ProbeChannel = ECC_Camera;
	ShoulderBoom->bEnableCameraLag = true;
	ShoulderBoom->CameraLagSpeed = 22.f;
	ShoulderBoom->CameraLagMaxDistance = 60.f;

	FirstPersonCamera = CreateDefaultSubobject<UZSCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(ShoulderBoom, USpringArmComponent::SocketName);

	// The weapon light: a tight warm beam from just below and right of the eye (shadowless, like every local light).
	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(FirstPersonCamera);
	Flashlight->SetRelativeLocation(FVector(70.f, 8.f, -10.f));   // past the gun, so the gun itself is not blown out
	// No inverse-square falloff: a wall at arm's length is not blown white, a room 6 m deep still reads.
	Flashlight->SetUseInverseSquaredFalloff(false);
	Flashlight->SetLightFalloffExponent(2.f);
	Flashlight->SetIntensity(3.f);
	Flashlight->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	Flashlight->SetAttenuationRadius(2400.f);
	Flashlight->SetInnerConeAngle(13.f);
	Flashlight->SetOuterConeAngle(30.f);
	Flashlight->SetCastShadows(false);
	Flashlight->SetVolumetricScatteringIntensity(0.35f);
	Flashlight->SetVisibility(false);
	// Movement feel tuned down for a camera behind the body: a little roadie-run bounce, no strafe lean.
	FirstPersonCamera->BobVerticalAmplitude = 0.9f;
	FirstPersonCamera->BobHorizontalAmplitude = 0.5f;
	FirstPersonCamera->BobSprintAmplitudeScale = 2.6f;
	FirstPersonCamera->StrafeTilt = 0.f;
	FirstPersonCamera->SlideTilt = 3.f;
	FirstPersonCamera->WallRunTilt = 7.f;
	FirstPersonCamera->SprintFOVKick = 4.f;
	FirstPersonCamera->BaseFOVOffset = ThirdPersonFOVOffset;

	// Retired first-person arms (kept so old code paths stay valid; never shown).
	FirstPersonArms = CreateDefaultSubobject<UZSFirstPersonArmsComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(GetCapsuleComponent());
	FirstPersonArms->SetHiddenInGame(true);

	// The held gun hangs off this; UZSWeaponComponent places it in world space every frame (in the hands, on the aim).
	ViewModelRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ViewModelRoot"));
	ViewModelRoot->SetupAttachment(GetCapsuleComponent());

	AnimatedArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("AnimatedArms"));
	AnimatedArms->SetupAttachment(ViewModelRoot);
	AnimatedArms->SetOnlyOwnerSee(true);
	AnimatedArms->SetCastShadow(false);
	AnimatedArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AnimatedArms->SetVisibility(false);
	AnimatedArms->SetHiddenInGame(true);
	AnimatedArms->bUseAttachParentBound = false;
	AnimatedArms->SetBoundsScale(4.f);

	WeaponComponent = CreateDefaultSubobject<UZSWeaponComponent>(TEXT("WeaponComponent"));

	HealthComponent = CreateDefaultSubobject<UZSHealthComponent>(TEXT("Health"));
	HealthComponent->MaxHealth = 100.f;
	HealthComponent->RegenDelay = 3.f;
	HealthComponent->RegenRate = 50.f;
	// Armor plates (pickups): 3 x 50, starts empty.
	HealthComponent->MaxArmor = 150.f;
	HealthComponent->StartingArmor = 0.f;
	HealthComponent->ArmorAbsorption = 0.7f;

	Interaction = CreateDefaultSubobject<UZSInteractionComponent>(TEXT("Interaction"));
	Cover = CreateDefaultSubobject<UZSCoverComponent>(TEXT("Cover"));

	// The survivor body (profile look) is the player you see.
	GetMesh()->SetOwnerNoSee(false);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

UZSPlayerBodyAnimInstance* AZSPlayerCharacter::GetBodyAnim() const
{
	return GetMesh() ? Cast<UZSPlayerBodyAnimInstance>(GetMesh()->GetAnimInstance()) : nullptr;
}

FVector AZSPlayerCharacter::GetAimRayStart(const FVector& Dir) const
{
	const FVector Cam = FirstPersonCamera->GetComponentLocation();
	if (bFirstPerson)
	{
		return Cam;
	}
	// Where the ray passes the player (a little before, so a zombie in your face still counts).
	const float Along = FVector::DotProduct(GetActorLocation() - Cam, Dir) - 45.f;
	return Cam + Dir * FMath::Max(0.f, Along);
}

FVector AZSPlayerCharacter::GetAimPoint(float MaxRange) const
{
	const FVector Dir = GetControlRotation().Vector();
	const FVector Start = GetAimRayStart(Dir);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSAimPoint), true, this);
	if (WeaponComponent)
	{
		if (AZSWeaponBase* W = WeaponComponent->GetCurrentWeapon()) { Params.AddIgnoredActor(W); }
	}
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Dir * MaxRange, ZS_TRACE_WEAPON, Params))
	{
		return Hit.ImpactPoint;
	}
	return Start + Dir * MaxRange;
}

UZSMovementComponent* AZSPlayerCharacter::GetZSMovement() const
{
	return Cast<UZSMovementComponent>(GetCharacterMovement());
}

FVector AZSPlayerCharacter::ViewModelVisualLocation(const FVector& WorldPoint, float* OutDepthScale) const
{
	if (OutDepthScale) { *OutDepthScale = 1.f; }
	const UCameraComponent* Cam = FirstPersonCamera;
	if (!bFirstPerson || !Cam)
	{
		return WorldPoint;
	}
	const float S = Cam->bEnableFirstPersonScale ? FMath::Clamp(Cam->FirstPersonScale, 0.05f, 1.f) : 1.f;
	float K = 1.f;
	if (Cam->bEnableFirstPersonFieldOfView && Cam->FirstPersonFieldOfView > 1.f)
	{
		K = FMath::Tan(FMath::DegreesToRadians(Cam->FieldOfView * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(Cam->FirstPersonFieldOfView * 0.5f));
	}
	const FTransform View = Cam->GetComponentTransform();
	FVector L = View.InverseTransformPosition(WorldPoint) * S;
	L.Y *= K;
	L.Z *= K;
	if (OutDepthScale) { *OutDepthScale = S * K; }   // apparent size on screen
	return View.TransformPosition(L);
}

void AZSPlayerCharacter::BeginPlay()
{
	PlayFootstep(0.f, false);   // loads the footstep sets now, not on the first stride

	// Survival: one jump, no wall-run or air dash (roofs and ledges stay out of reach; the zombies set the pace).
	if (GetWorld() && GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		JumpMaxCount = 1;
		if (UZSMovementComponent* SurvivalMove = GetZSMovement())
		{
			SurvivalMove->bSurvivalMoveset = true;
			SurvivalMove->MaxAirDashes = 0;
		}
		// Load the blast / burn / arc effects now, not on the first throw or proc in the middle of a fight.
		const TCHAR* Warm[] = {
			TEXT("/Game/RealisticFireFX/FX/FireBallBurst/NS_FireBurst_1.NS_FireBurst_1"),
			TEXT("/Game/RealisticFireFX/FX/Spark/Burst/NS_Spark_01.NS_Spark_01"),
			TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Large_3-1_Cue.Explosion_Large_3-1_Cue") };
		for (const TCHAR* Path : Warm)
		{
			if (UObject* O = LoadObject<UObject>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { PreloadedFX.Add(O); }
		}
	}
	// The arms set must be chosen before the arms component's own BeginPlay picks its default.
	if (const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		const int32 ArmsIndex = ZSCharacterCatalog::ResolveArms(Profile->GetLook());
		if (USkeletalMesh* Arms = ZSCharacterCatalog::LoadArms(ArmsIndex))
		{
			FirstPersonArms->ArmsMesh = Arms;
		}
	}
	// The SEAL mission: over the shoulder always, and feet on the ground (one jump, no wall-run or air dash).
	bRaid = GetWorld() && GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() != nullptr;
	if (bRaid)
	{
		JumpMaxCount = 1;
		if (UZSMovementComponent* RaidMove = GetZSMovement())
		{
			RaidMove->bSurvivalMoveset = true;
			RaidMove->MaxAirDashes = 0;
			RaidMove->ApplyRaidAgility(CVarRaidAgility.GetValueOnGameThread());
			if (const IConsoleVariable* Pace = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.Pace")))
			{
				RaidMove->ApplyRaidPace(Pace->GetFloat());
			}
		}
		// Four or five hits and you are dead: no armor, and health that comes back slowly and late (hits in a fight
		// add up; you only recover by getting out of it).
		HealthComponent->MaxArmor = 0.f;
		HealthComponent->StartingArmor = 0.f;
		HealthComponent->RegenDelay = FMath::Max(CVarRaidRegenDelay.GetValueOnGameThread(), 0.f);
		HealthComponent->RegenRate = FMath::Max(CVarRaidRegenRate.GetValueOnGameThread(), 0.f);
	}
	bFirstPerson = ZSWantsFirstPerson() && !bRaid;
	Super::BeginPlay();
	CurrentEyeHeight = BaseEyeHeight;
	ApplyViewMode();   // (bFirstPerson itself is read before Super::BeginPlay, so the weapons spawn in the right mode)
	// Same gloved arms mesh as the code-posed arms; used with animated weapons.
	if (USkeletalMesh* ArmsMesh = FirstPersonArms->ArmsMesh.LoadSynchronous())
	{
		AnimatedArms->SetSkeletalMeshAsset(ArmsMesh);
	}
	HealthComponent->OnDamaged.AddDynamic(this, &ThisClass::HandleDamaged);
	HealthComponent->OnDeath.AddDynamic(this, &ThisClass::HandleDeath);

	ApplyLook();
	if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		LookChangedHandle = Profile->OnLookChanged.AddUObject(this, &ThisClass::ApplyLook);
	}
}

void AZSPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HeartbeatComp)
	{
		HeartbeatComp->Stop();   // it isn't owned by the pawn: a pawn swapped out at low health would leave it beating
	}
	if (BreathComp)
	{
		BreathComp->Stop();
	}
	if (UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this))
	{
		Profile->OnLookChanged.Remove(LookChangedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AZSPlayerCharacter::ApplyLook()
{
	const UZSProfileSubsystem* Profile = UZSProfileSubsystem::Get(this);
	if (!Profile)
	{
		return;
	}
	FZSCharacterLook Look = Profile->GetLook();   // (the saved look: the SEAL team issue is shown at base only, see ZSBunkerMenus::WornLook)
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("ZSBody="), Look.Body);   // tests: play as another body (nothing is saved)
#endif

	// Body: the survivor you play as, animated by the rifle set (code-driven, UZSPlayerBodyAnimInstance).
	USkeletalMesh* LookBody = ZSCharacterCatalog::LoadBody(Look.Body);
	if (!LookBody) { LookBody = ZSCharacterCatalog::LoadBody(0); }   // that body's pack is not on this PC
	if (USkeletalMesh* Body = ZSGearCatalog::OutfitMesh(LookBody, Look.Face))
	{
		GetMesh()->SetSkeletalMeshAsset(Body);
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetAnimInstanceClass(UZSPlayerBodyAnimInstance::StaticClass());
		BodyIdle = ZSCharacterCatalog::LoadIdle(Look.Body);
		BodyRun = ZSCharacterCatalog::LoadRun(Look.Body);
		bBodyRunning = false;
		const UZSPlayerBodyAnimInstance* BodyAnim = GetBodyAnim();
		// The safe house is unarmed: the survivor's own relaxed idle / run there (the rifle set is for matches).
		const bool bUnarmedHub = GetWorld() && GetWorld()->GetAuthGameMode<AZSBunkerGameMode>() != nullptr;
		if (!BodyAnim || !BodyAnim->HasClips() || bUnarmedHub || FParse::Param(FCommandLine::Get(), TEXT("ZSNoBodyAnim")))
		{
			// Rifle pack missing on this PC: the survivor's own idle / run.
			if (!bUnarmedHub)
			{
				UE_LOG(LogZS, Warning, TEXT("Player body: RifleAnimsetPro clips missing - using the survivor's idle / run"));
			}
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			if (BodyIdle) { GetMesh()->PlayAnimation(BodyIdle, true); }
		}
	}

	// Worn gear on the head; in a match it also adds armor (capacity, and that much to start with).
	FZSCharacterLook Worn = Look;
#if !UE_BUILD_SHIPPING
	// Tests: -ZSGear=FACE_BANDANA_RED,HEAD_HOOD_BLK wears those (nothing is saved).
	FString GearStr;
	if (FParse::Value(FCommandLine::Get(), TEXT("ZSGear="), GearStr, false))
	{
		TArray<FString> Ids;
		GearStr.ParseIntoArray(Ids, TEXT(","));
		for (const FString& Id : Ids)
		{
			if (const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(FName(*Id)))
			{
				ZSGearCatalog::WornIn(Worn, G->Slot) = G->Id;
			}
		}
	}
#endif
	// The modular survivor shows its own parts (mask, pack, kit...) instead of the bolt-on head pieces.
	const bool bModular = ZSGearCatalog::IsModularBody(GetMesh());
	ZSGearCatalog::ApplyOutfit(GetMesh(), Worn);
	auto BoltOn = [](FName Id) { const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id); return G && !G->bModularOnly ? Id : NAME_None; };
	ZSGearCatalog::ApplyToBody(this, GetMesh(), BoltOn(Worn.Face), BoltOn(Worn.Head), GearParts);
	for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(bBodyHiddenForCamera); Part->bCastHiddenShadow = true; } }
	if (GetWorld() && GetWorld()->GetAuthGameMode<AZSGameMode_Survival>() && HealthComponent)
	{
		const float GearArmor = ZSGearCatalog::ArmorBonus(Worn, bModular);
		HealthComponent->MaxArmor = 150.f + GearArmor;
		if (!bGearArmorGiven && GearArmor > 0.f)
		{
			bGearArmorGiven = true;
			HealthComponent->AddArmor(GearArmor);
		}
	}

	// The same gloves on the body's own hands (what everyone else, your shadow and the third-person camera see).
	BodyGloves = ZSCharacterCatalog::ApplyBodyGloves(GetMesh(), BodyGloves, Look);
	if (BodyGloves) { BodyGloves->SetOwnerNoSee(bBodyHiddenForCamera); BodyGloves->bCastHiddenShadow = true; }

	// Arms set + tint (both the code-posed and the animated-rig arms).
	const int32 ArmsIndex = ZSCharacterCatalog::ResolveArms(Look);
	const int32 Tint = ZSCharacterCatalog::ResolveTint(Look);
	if (USkeletalMesh* Arms = ZSCharacterCatalog::LoadArms(ArmsIndex))
	{
		if (FirstPersonArms->GetSkinnedAsset() != Arms)
		{
			FirstPersonArms->ArmsMesh = Arms;
			FirstPersonArms->SetArmsMesh(Arms);
		}
		if (AnimatedArms->GetSkinnedAsset() != Arms)
		{
			AnimatedArms->SetSkeletalMeshAsset(Arms);
		}
	}
	ZSCharacterCatalog::ApplyTint(FirstPersonArms, Tint);
	ZSCharacterCatalog::ApplyTint(AnimatedArms, Tint);
	// Re-show the right arms for the held weapon (SetArmsMesh changes visibility).
	if (WeaponComponent && WeaponComponent->GetCurrentWeapon())
	{
		WeaponComponent->SetupArmsFor(WeaponComponent->GetCurrentWeapon());
	}
	else
	{
		FirstPersonArms->SetVisibility(false);
	}
}

void AZSPlayerCharacter::UpdateBodyAnim()
{
	if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim())
	{
		const UZSMovementComponent* Move = GetZSMovement();
		FZSBodyAnimInput In;
		In.LocalVelocity = GetActorRotation().UnrotateVector(GetVelocity());
		In.bCrouched = bIsCrouched;
		In.bFalling = Move && Move->IsFalling();
		In.bSliding = Move && Move->IsSliding();
		In.bSprinting = Move && Move->IsSprinting();
		In.bWallRunning = Move && Move->IsWallRunning();
		In.AimPitch = FRotator::NormalizeAxis(GetControlRotation().Pitch);
		In.AimAlpha = AimAlpha;
		In.bLowCover = Cover && Cover->IsLowCover() && !Cover->IsPoppedOut();
		In.bHighCover = Cover && Cover->IsHighCover();
		In.bMantling = Move && Move->IsMantling();
		const float Yaw = GetActorRotation().Yaw;
		const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
		In.YawRate = Dt > KINDA_SMALL_NUMBER ? FMath::FindDeltaAngleDegrees(LastBodyYaw, Yaw) / Dt : 0.f;
		LastBodyYaw = Yaw;
		if (WeaponComponent && WeaponComponent->GetCurrentWeapon())
		{
			In.FireAlpha = FMath::Clamp(1.f - (WeaponComponent->GetTimeSinceShot() - 0.08f) / 0.15f, 0.f, 1.f);
		}
		Body->SetInput(In);
		return;
	}
	const bool bRun = GetVelocity().Size2D() > 120.f;
	if (bRun != bBodyRunning && GetMesh()->GetSkinnedAsset())
	{
		bBodyRunning = bRun;
		if (UAnimSequence* Anim = bRun ? BodyRun.Get() : BodyIdle.Get())
		{
			GetMesh()->PlayAnimation(Anim, true);
		}
	}
}

void AZSPlayerCharacter::UpdateFacing(float DeltaSeconds)
{
	const UZSMovementComponent* Move = GetZSMovement();
	const UWorld* World = GetWorld();
	if (!Controller || !Move || !World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const UZSWeaponComponent* WC = WeaponComponent;
	const bool bHasGun = WC && WC->GetCurrentWeapon();
	const bool bMovementOwnsYaw = Move->IsSprinting() || Move->IsSliding() || Move->IsWallRunning() || Move->IsMantling() || Move->IsDashing() ||
		(Cover && Cover->IsVaulting());
	const bool bCoverRelaxed = Cover && Cover->IsInCover() && !Cover->IsPoppedOut() && !Cover->IsBlindFiring();
	const bool bWantsAim = bHasGun && !bMovementOwnsYaw && !bCoverRelaxed &&
		(WC->IsADSHeld() || WC->IsTriggerHeld() || Now < AimHoldUntil || WC->GetWeaponState() == EZSWeaponState::Melee);
	AimAlpha = FMath::FInterpTo(AimAlpha, bWantsAim ? 1.f : 0.f, DeltaSeconds, bWantsAim ? 14.f : 5.f);

	const float ControlYaw = GetControlRotation().Yaw;
	const float ActorYaw = GetActorRotation().Yaw;
	float TargetYaw = ActorYaw;
	float Speed = 10.f;
	const FVector Vel2D(GetVelocity().X, GetVelocity().Y, 0.f);
	if (Cover && Cover->IsInCover() && !bWantsAim)
	{
		TargetYaw = Cover->GetFacingYaw();
		Speed = 12.f;
	}
	else if (bWantsAim)
	{
		TargetYaw = ControlYaw;
		Speed = 24.f;
	}
	else if (bMovementOwnsYaw && Vel2D.SizeSquared() > 40.f * 40.f)
	{
		TargetYaw = Vel2D.Rotation().Yaw;
		Speed = 14.f;
	}
	else if (!LastMoveInput.IsNearlyZero())
	{
		// Turn toward the stick (not the velocity) so a sprint starts at once in any direction.
		TargetYaw = GetWorldMoveInput().Rotation().Yaw;
		Speed = 11.f;
	}
	else if (FMath::Abs(FMath::FindDeltaAngleDegrees(ActorYaw, ControlYaw)) > 110.f)
	{
		// Standing still and the camera swung round behind: turn to face where we're looking.
		TargetYaw = ControlYaw;
		Speed = 5.f;
	}
	const float NewYaw = FMath::FixedTurn(ActorYaw, TargetYaw, FMath::Abs(FMath::FindDeltaAngleDegrees(ActorYaw, TargetYaw)) * FMath::Min(1.f, Speed * DeltaSeconds) + 60.f * DeltaSeconds);
	SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

void AZSPlayerCharacter::ApplyViewMode()
{
	bFirstPerson = ZSWantsFirstPerson() && !bRaid;
	if (!bFirstPerson)
	{
		return;
	}
	// First person: the camera rides the capsule at eye height and the controller turns the body.
	bUseControllerRotationYaw = true;
	ShoulderBoom->SetActive(false);
	FirstPersonCamera->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	FirstPersonCamera->SetRelativeLocationAndRotation(FVector(0.f, 0.f, CurrentEyeHeight), FRotator::ZeroRotator);
	FirstPersonCamera->bUsePawnControlRotation = true;
	// The camera's own first-person feel (the constructor toned it down for the shoulder camera).
	const UZSCameraComponent* Def = GetDefault<UZSCameraComponent>();
	FirstPersonCamera->BobVerticalAmplitude = Def->BobVerticalAmplitude;
	FirstPersonCamera->BobHorizontalAmplitude = Def->BobHorizontalAmplitude;
	FirstPersonCamera->BobSprintAmplitudeScale = Def->BobSprintAmplitudeScale;
	FirstPersonCamera->StrafeTilt = Def->StrafeTilt;
	FirstPersonCamera->SlideTilt = Def->SlideTilt;
	FirstPersonCamera->WallRunTilt = Def->WallRunTilt;
	FirstPersonCamera->SprintFOVKick = Def->SprintFOVKick;
	FirstPersonCamera->BaseFOVOffset = 0.f;
	// The arms and gun are drawn with their own, narrower field of view (and squashed toward the lens so they never
	// poke through walls) - the world keeps the player's FOV.
	const float VMFOV = CVarZSViewModelFOV.GetValueOnGameThread();
	FirstPersonCamera->SetEnableFirstPersonFieldOfView(VMFOV > 1.f);
	FirstPersonCamera->SetFirstPersonFieldOfView(FMath::Clamp(VMFOV, 40.f, 120.f));
	const float VMScale = CVarZSViewModelScale.GetValueOnGameThread();
	FirstPersonCamera->SetEnableFirstPersonScale(VMScale < 0.999f);
	FirstPersonCamera->SetFirstPersonScale(FMath::Clamp(VMScale, 0.05f, 1.f));
	FirstPersonArms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	AnimatedArms->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	// Arms and the held gun hang off the camera; the body is only seen in its shadow.
	FirstPersonArms->AttachToComponent(FirstPersonCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	if (FirstPersonArms->HasArms())
	{
		FirstPersonArms->PlaceRelativeToCamera();
	}
	FirstPersonArms->SetHiddenInGame(false);
	ViewModelRoot->AttachToComponent(FirstPersonCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	ViewModelRoot->SetHiddenInGame(false);   // (not propagated: the guns' rig driver meshes stay hidden)
	// Cover in first person: only a wall right next to you (a sprint + B near a wall still slides into it).
	if (Cover)
	{
		Cover->Reach = 120.f;
		Cover->SprintReach = 160.f;
	}
	AnimatedArms->SetHiddenInGame(false);
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->bCastHiddenShadow = true;
	bBodyHiddenForCamera = true;
	for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(true); Part->bCastHiddenShadow = true; } }
	if (BodyGloves) { BodyGloves->SetOwnerNoSee(true); BodyGloves->bCastHiddenShadow = true; }
}

void AZSPlayerCharacter::UpdateCameraRig(float DeltaSeconds)
{
	const UZSMovementComponent* Move = GetZSMovement();
	const UZSWeaponComponent* WC = WeaponComponent;
	const AZSWeaponBase* W = WC ? WC->GetCurrentWeapon() : nullptr;
	const float Ads = WC ? WC->GetADSAlpha() : 0.f;
	const float AdsEase = Ads * Ads * (3.f - 2.f * Ads);
	RigSprint = FMath::FInterpTo(RigSprint, Move && Move->IsSprinting() ? 1.f : 0.f, DeltaSeconds, 5.f);
	RigCover = FMath::FInterpTo(RigCover, Cover && Cover->IsInCover() && Ads < 0.3f ? 1.f : 0.f, DeltaSeconds, 5.f);
	ShoulderSide = FMath::FInterpTo(ShoulderSide, bRightShoulder ? 1.f : -1.f, DeltaSeconds, 9.f);

	float Arm = ArmLength;
	FVector Offset = ShoulderOffset;
	if (bRaid)
	{
		// Very close: the head and shoulder fill the near side of the frame; aiming pushes in over the shoulder.
		const float Dist = FMath::Clamp(CVarRaidCamDist.GetValueOnGameThread(), 40.f, 400.f);
		const FVector Hip(0.f, CVarRaidCamSide.GetValueOnGameThread(), CVarRaidCamUp.GetValueOnGameThread());
		Arm = FMath::Lerp(Dist, Dist * 0.9f, RigSprint);
		Offset = FMath::Lerp(Hip, FVector(0.f, Hip.Y * 0.82f, Hip.Z - 8.f), RigSprint);
		Arm = FMath::Lerp(Arm, Dist * 1.08f, RigCover);
		Offset = FMath::Lerp(Offset, FVector(0.f, Hip.Y + 10.f, Hip.Z + 16.f), RigCover);
		Arm = FMath::Lerp(Arm, FMath::Clamp(CVarRaidCamAimDist.GetValueOnGameThread(), 20.f, 400.f), AdsEase);
		Offset = FMath::Lerp(Offset, FVector(0.f, CVarRaidCamAimSide.GetValueOnGameThread(), CVarRaidCamAimUp.GetValueOnGameThread()), AdsEase);
		FirstPersonCamera->BaseFOVOffset = CVarRaidCamFOV.GetValueOnGameThread();
	}
	else
	{
		Arm = FMath::Lerp(Arm, SprintArmLength, RigSprint);
		Offset = FMath::Lerp(Offset, SprintShoulderOffset, RigSprint);
		Arm = FMath::Lerp(Arm, CoverArmLength, RigCover);
		Offset = FMath::Lerp(Offset, CoverShoulderOffset, RigCover);
		Arm = FMath::Lerp(Arm, AimArmLength, AdsEase);
		Offset = FMath::Lerp(Offset, AimShoulderOffset, AdsEase);
	}

	// High-power scopes: fully in, the view moves to the eye (the HUD draws the scope picture).
	const bool bScoped = W && W->bScopeOverlay && W->IsScopedView();
	if (bScoped != bScopedFP)
	{
		bScopedFP = bScoped;
		ShoulderBoom->bEnableCameraLag = !bScoped;
	}
	if (bScopedFP)
	{
		Arm = 0.f;
		Offset = FVector(18.f, 0.f, 4.f);
	}
	Offset.Y *= ShoulderSide;
	if (bRaid && LeanAlpha != 0.f && !bScopedFP)
	{
		// Leaning: the camera goes out with the head, and down a touch as the body tips.
		Offset.Y += LeanAlpha * FMath::Clamp(CVarRaidLeanCam.GetValueOnGameThread(), 0.f, 90.f);
		Offset.Z -= FMath::Abs(LeanAlpha) * 5.f;
	}
	ShoulderBoom->TargetArmLength = Arm;
	ShoulderBoom->SocketOffset = Offset;

	// Never look out from inside the body's own head (backed into a corner, or scoped).
	const float HeadDist = FVector::Dist(FirstPersonCamera->GetComponentLocation(), GetMesh()->GetSocketLocation(TEXT("head")));
	bool bHide = bScopedFP || HeadDist < 38.f;
#if !UE_BUILD_SHIPPING
	// Dev close-up of the hands on the gun: the camera only moves (the aim keeps coming from the control rotation).
	if (CVarZSCamInspect.GetValueOnGameThread() == 5)
	{
		const AZSZombieBase* Best = nullptr;
		float BestD = 1e12f;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (!It->IsDead() && D < BestD && It->GetMesh()->DoesSocketExist(TEXT("head")))
			{
				Best = *It;
				BestD = D;
			}
		}
		if (Best)
		{
			const FVector Head = Best->GetMesh()->GetSocketLocation(TEXT("head")) + FVector(0.f, 0.f, 6.f);
			const FVector CamPos = Head + (Best->GetActorForwardVector() + FVector(0.f, 0.f, 0.1f)).GetSafeNormal() * CVarZSCamInspectDist.GetValueOnGameThread();
			const FTransform Socket = ShoulderBoom->GetSocketTransform(USpringArmComponent::SocketName);
			FirstPersonCamera->bUsePawnControlRotation = false;
			FirstPersonCamera->SetRelativeTransform(FTransform((Head - CamPos).Rotation(), CamPos).GetRelativeTransform(Socket));
		}
	}
	else if (const int32 Inspect = CVarZSCamInspect.GetValueOnGameThread(); Inspect > 0 && GetMesh()->DoesSocketExist(TEXT("hand_r")))
	{
		const FVector F = GetActorForwardVector(), R = GetActorRightVector(), U = FVector::UpVector;
		// 7 / 8: the head (worn gear) from the front / the side.
		const FVector Center = Inspect >= 7 && Inspect <= 9 ? GetMesh()->GetSocketLocation(TEXT("head")) + U * 8.f
			: (GetMesh()->GetSocketLocation(TEXT("hand_r")) + GetMesh()->GetSocketLocation(TEXT("hand_l"))) * 0.5f;
		const FVector Dir = Inspect == 9 ? (F + R * 0.9f + U * 0.15f) : Inspect == 7 ? (F + U * 0.1f) : Inspect == 8 ? (R + F * 0.3f + U * 0.1f) : Inspect == 6 ? (U - F * 0.6f) : Inspect == 1 ? (R + F * 0.35f + U * 0.2f) : Inspect == 2 ? (F - R * 0.6f + U * 0.25f) : Inspect == 3 ? (R * 0.6f + U + F * 0.3f) : (-R + F * 0.3f + U * 0.15f);
		const FVector CamPos = Center + Dir.GetSafeNormal() * CVarZSCamInspectDist.GetValueOnGameThread();
		const FTransform Socket = ShoulderBoom->GetSocketTransform(USpringArmComponent::SocketName);
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetRelativeTransform(FTransform((Center - CamPos).Rotation(), CamPos).GetRelativeTransform(Socket));
		bHide = false;
	}
#endif
	if (bHide != bBodyHiddenForCamera)
	{
		bBodyHiddenForCamera = bHide;
		GetMesh()->SetOwnerNoSee(bHide);
		for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(bHide); } }
		if (BodyGloves) { BodyGloves->SetOwnerNoSee(bHide); }
		ViewModelRoot->SetHiddenInGame(bHide, true);   // (not SetVisibility: scoped-only parts keep their own visibility)
	}
}

// =============================================================================================
// Tick
// =============================================================================================

void AZSPlayerCharacter::UpdatePlayBounds(float DeltaSeconds)
{
	UZSMovementComponent* Move = GetZSMovement();
	const UZSHealthComponent* HC = GetHealthComponent();
	if (!Move || (HC && HC->IsDead()))
	{
		ResetPlayBounds();
		return;
	}
	const FVector Loc = GetActorLocation();
	const FVector Feet = Loc - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	// Fell through a floor or off the edge of the map (nothing solid below at all): straight back.
	if (bHasSafeSpot && Move->IsFalling() && Loc.Z < SafeSpot.Z - 700.f)
	{
		FHitResult Floor;
		FCollisionQueryParams FP(SCENE_QUERY_STAT(ZSFallCheck), false, this);
		if (!GetWorld()->LineTraceSingleByChannel(Floor, Loc, Loc - FVector(0.f, 0.f, 4000.f), ECC_Pawn, FP))
		{
			ReturnToSafeSpot(false);
			return;
		}
	}
	// Time away from reachable ground counts in the air too when up above it (hopping about on a roof), but not while
	// dropping or sliding down to lower ground: that gets a fresh second once it lands.
	if (bHasSafeSpot && (Move->IsMovingOnGround() || Feet.Z > SafeSpot.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 100.f))
	{
		OffGroundTime += DeltaSeconds;
	}
	BoundsTimer -= DeltaSeconds;
	if (BoundsTimer > 0.f || !Move->IsMovingOnGround())
	{
		return;
	}
	BoundsTimer = 0.25f;
	if (!Move->HasPlayAnchor())
	{
		// Survival: measure reachability from the player start (on the NavMesh), not wherever the player first lands.
		Move->SetPlayAnchor(PlayAnchorPoint());
	}
	// The open map: the valley floor is the operation area; walking out of it turns you back.
	const AZSGameMode_Expedition* Expedition = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	if (Expedition && bHasSafeSpot && !Expedition->IsInOperationArea(Loc))
	{
		ReturnToSafeSpot(true);
		return;
	}
	if (Move->IsReachableGround(Feet, 120.f))
	{
		SafeSpot = Loc;
		bHasSafeSpot = true;
		OffGroundTime = 0.f;
		// The NavMesh only exists near the player there, so "reachable" is measured from a rolling anchor: the last
		// confirmed street spot 30 m back (a roof still has no path down to it; the far side of the city never matters).
		if (Expedition && FVector::DistSquared2D(Move->GetPlayAnchor(), Feet) > FMath::Square(3000.f))
		{
			Move->SetPlayAnchor(Feet);
		}
		return;
	}
	// Off the zombies' ground. On the same level (a gap behind a car, the edge of the NavMesh) is fine; up on a roof or
	// down somewhere the map doesn't go is not.
	const float SafeFeetZ = SafeSpot.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!bHasSafeSpot || FMath::Abs(Feet.Z - SafeFeetZ) <= 100.f)
	{
		OffGroundTime = 0.f;
	}
	else if (OffGroundTime >= 1.f)
	{
		ReturnToSafeSpot(true);
	}
}

FVector AZSPlayerCharacter::PlayAnchorPoint() const
{
	const FVector Here = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const APlayerStart* Best = nullptr;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (!Best || FVector::DistSquared(It->GetActorLocation(), Here) < FVector::DistSquared(Best->GetActorLocation(), Here)) { Best = *It; }
	}
	if (!Best)
	{
		UE_LOG(LogZS, Warning, TEXT("Play area: no PlayerStart; measuring from where the player first stood"));
		return Here;
	}
	return Best->GetActorLocation() - FVector(0.f, 0.f, Best->GetCapsuleComponent() ? Best->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f);
}

bool AZSPlayerCharacter::TeleportTo(const FVector& DestLocation, const FRotator& DestRotation, bool bIsATest, bool bNoCheck)
{
	const bool bOk = Super::TeleportTo(DestLocation, DestRotation, bIsATest, bNoCheck);
	if (bOk && !bIsATest && !bReturningToSafeSpot)
	{
		ResetPlayBounds();
	}
	return bOk;
}

void AZSPlayerCharacter::ReturnToSafeSpot(bool bOutOfBounds)
{
	OffGroundTime = 0.f;
	BoundsTimer = 0.5f;
	GetCharacterMovement()->StopMovementImmediately();
	bReturningToSafeSpot = true;
	if (!TeleportTo(SafeSpot, GetActorRotation()))   // checked: nudged clear of a zombie standing there
	{
		TeleportTo(SafeSpot, GetActorRotation(), false, true);
	}
	bReturningToSafeSpot = false;
	AZSHUD::Toast(this, bOutOfBounds ? NSLOCTEXT("ZS", "OutOfBounds", "Out of bounds") : NSLOCTEXT("ZS", "FellOut", "Back on solid ground"));
	UE_LOG(LogZS, Warning, TEXT("Play area: player put back at %s (%s)"), *SafeSpot.ToCompactString(),
		bOutOfBounds ? TEXT("off the zombies' ground") : TEXT("fell through the map"));
}

void AZSPlayerCharacter::ToggleFlashlight()
{
	if (!Flashlight) { return; }
	Flashlight->SetVisibility(!Flashlight->IsVisible());
	if (USoundBase* Click = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/UI/ZS_UI_Move.ZS_UI_Move"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySound2D(this, Click, 0.7f, Flashlight->IsVisible() ? 1.15f : 0.9f);
	}
}

bool AZSPlayerCharacter::IsFlashlightOn() const
{
	return Flashlight && Flashlight->IsVisible();
}

void AZSPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Lurkers caught in the beam close by turn on you; with a weapon light fitted the beam is brighter and longer, and
	// everything in it is marked (+10 % damage).
	FlashlightCheck -= DeltaSeconds;
	if (IsFlashlightOn() && FlashlightCheck <= 0.f)
	{
		FlashlightCheck = 0.3f;
		const AZSWeaponBase* Gun = WeaponComponent ? WeaponComponent->GetCurrentWeapon() : nullptr;
		const bool bTac = Gun && Gun->Stats.bTacLight;
		if (bTac != bTacLightOn)
		{
			bTacLightOn = bTac;
			Flashlight->SetIntensity(bTac ? 4.5f : 3.f);
			Flashlight->SetAttenuationRadius(bTac ? 3800.f : 2400.f);
			Flashlight->SetInnerConeAngle(bTac ? 10.f : 13.f);
			Flashlight->SetOuterConeAngle(bTac ? 24.f : 30.f);
		}
		const FVector Eye = Flashlight->GetComponentLocation();
		const FVector Dir = Flashlight->GetForwardVector();
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			AZSZombieBase* Z = *It;
			if (Z->IsDead()) { continue; }
			if (bTac && !Z->IsLurking())
			{
				const FVector To = Z->GetActorLocation() + FVector(0.f, 0.f, 40.f) - Eye;
				const float D = To.Size();
				if (D < 2500.f && FVector::DotProduct(To / FMath::Max(D, 1.f), Dir) > 0.93f)
				{
					FHitResult Block;
					FCollisionQueryParams LQ(SCENE_QUERY_STAT(ZSTacLight), false, this);
					LQ.AddIgnoredActor(Z);
					if (!GetWorld()->LineTraceSingleByChannel(Block, Eye, Eye + To, ECC_Visibility, LQ))
					{
						Z->LitUntil = GetWorld()->GetTimeSeconds() + 0.45f;
					}
				}
				continue;
			}
			if (!Z->IsLurking()) { continue; }
			const FVector To = Z->GetActorLocation() + FVector(0.f, 0.f, 40.f) - Eye;
			const float D = To.Size();
			if (D > 1500.f || FVector::DotProduct(To / FMath::Max(D, 1.f), Dir) < 0.9f) { continue; }
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSFlashlight), false, this);
			Q.AddIgnoredActor(Z);
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + To, ECC_Visibility, Q))
			{
				Z->WakeUp(true);
			}
		}
	}
	if (!bFirstPerson)
	{
		UpdateFacing(DeltaSeconds);
	}
	else
	{
		// The shadow carries the gun up (the body itself is never seen in first person).
		AimAlpha = WeaponComponent && WeaponComponent->GetCurrentWeapon() ? 1.f : 0.f;
	}
	UpdateBodyAnim();
	if (!bFirstPerson)
	{
		UpdateLean(DeltaSeconds);
		UpdateCameraRig(DeltaSeconds);
	}

	UZSMovementComponent* Move = GetZSMovement();

	// Held: for the first moments your head is wrenched round to the thing that has you; after that the aim is yours
	// again (put a round in its face). The hold ends with the zombie's.
	if (AZSZombieBase* Held = Grabber.Get())
	{
		const double HeldFor = GetWorld()->GetTimeSeconds() - GrabStart;
		if (Held->IsDead() || (!Held->IsGrabbing() && HeldFor > 0.1) || HeldFor > 3.2 || (HealthComponent && HealthComponent->IsDead()))
		{
			EndGrab(false);
		}
		else if (HeldFor < 0.45 && Controller && FirstPersonCamera)
		{
			const FRotator Want = (Held->GetActorLocation() + FVector(0.f, 0.f, 58.f) - FirstPersonCamera->GetComponentLocation()).Rotation();
			Controller->SetControlRotation(FMath::RInterpTo(Controller->GetControlRotation(), Want, DeltaSeconds, 8.f));
		}
	}
	else if (Grabber.IsStale())
	{
		EndGrab(false);   // it was destroyed with you in its arms
	}

	// The key that was holding your breath is still down and the aim is gone: in hold-sprint mode that is a sprint.
	if (bSprintKeyIsBreath && Move && WeaponComponent && !WeaponComponent->IsADSHeld())
	{
		bSprintKeyIsBreath = false;
		if (!bSprintKeyToggle) { Move->SetSprintInput(true); }
	}

	// Toggle-sprint ends when the player stops moving, or when movement dropped the intent (e.g. crouched).
	if (bSprintToggled && Move)
	{
		TimeWithoutMoveInput = LastMoveInput.Size() < 0.1f ? TimeWithoutMoveInput + DeltaSeconds : 0.f;
		if (TimeWithoutMoveInput > 0.15f || !Move->GetSprintInput())
		{
			bSprintToggled = false;
			Move->SetSprintInput(false);
		}
	}

	UpdatePlayBounds(DeltaSeconds);
	UpdateEyeHeight(DeltaSeconds);
	FirstPersonCamera->UpdateFeel(DeltaSeconds, Move);
	TickFootsteps(DeltaSeconds);
	TickBodyHits(DeltaSeconds);

	// Left 4 Dead style: the world drains of colour as you get close to death.
	if (const UZSHealthComponent* HC = GetHealthComponent())
	{
		const float Frac = HC->GetHealth() / FMath::Max(HC->MaxHealth, 1.f);
		const float Target = HC->IsDead() ? 0.f : (Frac < 0.3f ? FMath::Lerp(0.15f, 1.f, Frac / 0.3f) : 1.f);
		LowHealthSaturation = FMath::FInterpTo(LowHealthSaturation, Target, DeltaSeconds, 3.f);
		FPostProcessSettings& PP = FirstPersonCamera->PostProcessSettings;
		// Dread: bodies on top of you that you cannot see. The edges close in, a little colour bleeds out, the lens
		// smears, and the heartbeat comes up under it. It rises fast and lets go slowly.
		const UZSPackSubsystem* Pack = GetWorld()->GetSubsystem<UZSPackSubsystem>();
		const float DreadTarget = (Pack && !HC->IsDead()) ? Pack->GetDread() : 0.f;
		DreadAlpha = FMath::FInterpTo(DreadAlpha, DreadTarget, DeltaSeconds, DreadTarget > DreadAlpha ? 3.f : 0.9f);
		const float Sat = LowHealthSaturation * (1.f - 0.25f * DreadAlpha);
		PP.bOverride_ColorSaturation = Sat < 0.995f;
		PP.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);
		PP.bOverride_SceneFringeIntensity = DreadAlpha > 0.02f;
		PP.SceneFringeIntensity = 1.8f * DreadAlpha;
		// Aiming down the sights narrows the world a little: the edges darken as the sight comes up.
		const float Ads = WeaponComponent ? WeaponComponent->GetADSAlpha() : 0.f;
		const float AdsVignette = FMath::Lerp(0.4f, 0.75f, Ads);
		PP.bOverride_VignetteIntensity = LowHealthSaturation < 0.995f || Ads > 0.01f || DreadAlpha > 0.02f;
		PP.VignetteIntensity = FMath::Max3(FMath::Lerp(0.9f, 0.4f, LowHealthSaturation), AdsVignette, FMath::Lerp(0.4f, 0.88f, DreadAlpha));

		// And a heartbeat in your ears, louder and quicker the closer you are to going down.
		const float Danger = HC->IsDead() ? 0.f : FMath::Max(FMath::Clamp((1.f - LowHealthSaturation) / 0.85f, 0.f, 1.f), 0.5f * DreadAlpha);
		if (Danger > 0.02f && IsLocallyControlled())
		{
			if (!HeartbeatComp && !bTriedHeartbeat)
			{
				bTriedHeartbeat = true;
				if (USoundBase* Beat = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Ambience/ZS_Heartbeat.ZS_Heartbeat"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					HeartbeatComp = UGameplayStatics::CreateSound2D(this, Beat, 1.f, 1.f, 0.f, nullptr, false, false);
				}
			}
			if (HeartbeatComp)
			{
				if (!HeartbeatComp->IsPlaying())
				{
					HeartbeatComp->Play();
				}
				HeartbeatComp->SetVolumeMultiplier(0.95f * Danger);
				HeartbeatComp->SetPitchMultiplier(1.f + 0.3f * Danger);
			}
		}
		else if (HeartbeatComp && HeartbeatComp->IsPlaying())
		{
			HeartbeatComp->Stop();
		}

		// And your own breath: nothing at a walk, hard and fast after a long run. Held with your breath, loud after it.
		{
			const float Exertion = (Move && !HC->IsDead()) ? Move->GetExertion() : 0.f;
			const bool bHeld = WeaponComponent && WeaponComponent->IsHoldingBreath();
			const bool bGasp = WeaponComponent && WeaponComponent->IsGasping() && !HC->IsDead();
			const float Want = bHeld ? 0.f : FMath::Max(FMath::Clamp((Exertion - 0.3f) / 0.6f, 0.f, 1.f), bGasp ? 0.7f : 0.f);
			BreathLevel = FMath::FInterpTo(BreathLevel, Want, DeltaSeconds, bHeld ? 12.f : (Want > BreathLevel ? 2.5f : 0.9f));
			if (BreathLevel > 0.03f && IsLocallyControlled())
			{
				if (!BreathComp && !bTriedBreath)
				{
					bTriedBreath = true;
					if (USoundBase* Breath = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Breathing/breath_winded.breath_winded"), nullptr, LOAD_NoWarn | LOAD_Quiet))
					{
						BreathComp = UGameplayStatics::CreateSound2D(this, Breath, 1.f, 1.f, 0.f, nullptr, false, false);
						if (BreathComp) { BreathComp->bIsUISound = false; }
					}
				}
				if (BreathComp)
				{
					if (!BreathComp->IsPlaying()) { BreathComp->Play(); }
					BreathComp->SetVolumeMultiplier(FMath::Max(0.001f, 0.5f * BreathLevel));
					BreathComp->SetPitchMultiplier(FMath::Lerp(0.88f, 1.15f, FMath::Max(Exertion, bGasp ? 0.8f : 0.f)));
				}
			}
			else if (BreathComp && BreathComp->IsPlaying())
			{
				BreathComp->Stop();
			}
		}
	}

	// Dust off the floor while sliding.
	if (Move && Move->IsSliding())
	{
		SlideDustTimer -= DeltaSeconds;
		if (SlideDustTimer <= 0.f)
		{
			SlideDustTimer = 0.06f;
			if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
			{
				const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.f);
				FX->SpawnDust(Feet + GetVelocity().GetSafeNormal2D() * 60.f, GetVelocity() * 0.25f, FMath::Clamp(GetVelocity().Size2D() / 900.f, 0.5f, 1.2f));
			}
		}
	}

	if (const AZSPlayerController* PC = Cast<AZSPlayerController>(GetController()))
	{
		if (PC->IsMovementDebugVisible())
		{
			DrawMovementDebug();
		}
	}
}

void AZSPlayerCharacter::UpdateEyeHeight(float DeltaSeconds)
{
	// A critically damped spring (no snap at the start, no long tail): quick going down into a crouch or slide, a
	// touch slower rising back up so the get-up reads as a smooth push off the floor.
	{
		const float Omega = CurrentEyeHeight < BaseEyeHeight - 0.5f ? 11.f : 16.f;   // rising : dropping
		const float Dt = FMath::Min(DeltaSeconds, 1.f / 20.f);
		const float X = CurrentEyeHeight - BaseEyeHeight;
		const float Exp = FMath::Exp(-Omega * Dt);
		const float Tmp = (EyeHeightVel + Omega * X) * Dt;
		EyeHeightVel = (EyeHeightVel - Omega * Tmp) * Exp;
		CurrentEyeHeight = BaseEyeHeight + (X + Tmp) * Exp;
	}
	if (bFirstPerson)
	{
		FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, CurrentEyeHeight));
		return;
	}
	// The boom pivots at head height and follows crouches / slides / low cover down.
	ShoulderBoom->SetRelativeLocation(FVector(0.f, 0.f, CurrentEyeHeight - 4.f));
}

void AZSPlayerCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	// The capsule centre just dropped; compensate so the camera glides down instead of snapping.
	if (const UZSMovementComponent* Move = GetZSMovement(); Move && Move->DidLastCrouchMaintainBase())
	{
		CurrentEyeHeight += ScaledHalfHeightAdjust;
	}
}

void AZSPlayerCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	if (const UZSMovementComponent* Move = GetZSMovement(); Move && Move->DidLastCrouchMaintainBase())
	{
		CurrentEyeHeight -= ScaledHalfHeightAdjust;
	}
}

static TAutoConsoleVariable<int32> CVarZSBodyHits(TEXT("zs.BodyHits"), 1,
	TEXT("1: a slide, dash or dive into zombies throws them aside (tackle / barge) and a long drop slams the ones round you. 0: off."));

void AZSPlayerCharacter::RegisterBodyHit(int32 Kind, int32 Count)
{
	const double Now = GetWorld()->GetTimeSeconds();
	BodyHitCount = (Kind == BodyHitKind && Now - BodyHitTime < 1.5) ? BodyHitCount + Count : Count;
	BodyHitKind = Kind;
	BodyHitTime = Now;
	if (UZSMovementComponent* Move = GetZSMovement())
	{
		Move->RefillTacSprint();
		Move->AddExertion(0.03f * Count);
	}
	if (FirstPersonCamera) { FirstPersonCamera->AddShotPunch(FMath::Min(1.f + 0.35f * Count, 2.2f)); }
	static USoundBase* Thud = nullptr;
	static bool bTriedThud = false;
	if (!bTriedThud)
	{
		bTriedThud = true;
		Thud = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Audio/Melee/A_TFA_Melee_Impact_Cue.A_TFA_Melee_Impact_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Thud) { Thud->AddToRoot(); }
	}
	if (Thud) { UGameplayStatics::PlaySound2D(this, Thud, 0.85f, Kind == 3 ? 0.6f : 0.78f); }
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->PlayDynamicForceFeedback(FMath::Min(0.5f + 0.15f * Count, 1.f), 0.18f, true, true, true, true);
	}
	UE_LOG(LogZS, Log, TEXT("Body hit: %s threw %d (chain %d) at %.0f cm/s"), Kind == 1 ? TEXT("tackle") : (Kind == 2 ? TEXT("barge") : TEXT("slam")),
		Count, BodyHitCount, GetVelocity().Size2D());
}

void AZSPlayerCharacter::TickBodyHits(float DeltaSeconds)
{
	UZSMovementComponent* Move = GetZSMovement();
	if (!Move || !IsLocallyControlled() || CVarZSBodyHits.GetValueOnGameThread() == 0 || (HealthComponent && HealthComponent->IsDead()))
	{
		return;
	}
	const bool bSlide = Move->IsSliding();
	if (!bSlide && !Move->IsDashing() && !Move->IsDiving())
	{
		return;
	}
	const FVector Vel = GetVelocity();
	if (Vel.SizeSquared2D() < FMath::Square(bSlide ? 420.f : 300.f))
	{
		return;
	}
	BodyHitScan -= DeltaSeconds;
	if (BodyHitScan > 0.f)
	{
		return;
	}
	BodyHitScan = 0.05f;
	const FVector Dir = Vel.GetSafeNormal2D();
	const FVector Me = GetActorLocation();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ZSBodyHit), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Me + Dir * 55.f, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(95.f), Query);
	TArray<AZSZombieBase*, TInlineAllocator<8>> Seen;
	int32 Thrown = 0;
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	for (const FOverlapResult& O : Overlaps)
	{
		AZSZombieBase* Z = Cast<AZSZombieBase>(O.GetActor());
		if (!Z || Z->IsDead() || Seen.Contains(Z))
		{
			continue;
		}
		Seen.Add(Z);
		const FVector To = Z->GetActorLocation() - Me;
		if (FMath::Abs(To.Z) > 140.f || FVector::DotProduct(To.GetSafeNormal2D(), Dir) < 0.15f)
		{
			continue;   // behind you, or on another floor
		}
		if (GetWorld()->LineTraceTestByObjectType(Me + FVector(0.f, 0.f, 30.f), Z->GetActorLocation() + FVector(0.f, 0.f, 30.f), Solid, Query))
		{
			continue;   // the other side of a wall or a boarded window
		}
		// Thrown the way you are going and off to its own side of your path, so the lane opens (dead centre: a side
		// of its own, so the slide does not run into it again).
		const FVector Flat(To.X, To.Y, 0.f);
		FVector Side = (Flat - Dir * FVector::DotProduct(Flat, Dir)).GetSafeNormal(8.f);
		if (Side.IsNearlyZero())
		{
			Side = FVector::CrossProduct(FVector::UpVector, Dir) * ((Z->GetUniqueID() & 1) ? 1.f : -1.f);
		}
		if (Z->Shove((Dir + Side * 0.7f).GetSafeNormal(), false, bSlide ? 520.f : 440.f))
		{
			++Thrown;
		}
	}
	if (Thrown > 0)
	{
		if (bSlide)
		{
			// Each body costs the slide some of its speed.
			const float Keep = FMath::Pow(0.88f, static_cast<float>(Thrown));
			Move->Velocity.X *= Keep;
			Move->Velocity.Y *= Keep;
		}
		RegisterBodyHit(bSlide ? 1 : 2, Thrown);
	}
}

void AZSPlayerCharacter::Landed(const FHitResult& Hit)
{
	const float FallSpeed = -GetCharacterMovement()->Velocity.Z;
	Super::Landed(Hit);
	// A long drop lands like a hammer: everything on its feet within arm's reach is thrown outward.
	// (The bar rises with the game's pace, so a double jump on flat ground never counts as a drop.)
	const float SlamSpeed = 900.f * FMath::Max(1.f, ZSGamePace() / 0.8f);
	if (FallSpeed > SlamSpeed && CVarZSBodyHits.GetValueOnGameThread() != 0 && IsLocallyControlled() && !(HealthComponent && HealthComponent->IsDead()))
	{
		const FVector Me = GetActorLocation();
		const float Reach = FMath::GetMappedRangeValueClamped(FVector2D(SlamSpeed, SlamSpeed * 2.f), FVector2D(230.f, 340.f), FallSpeed);
		int32 Thrown = 0;
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
		const FCollisionQueryParams SlamQuery(SCENE_QUERY_STAT(ZSSlam), false, this);
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It && Thrown < 8; ++It)
		{
			if (It->IsDead() || It->IsDormant())
			{
				continue;
			}
			const FVector To = It->GetActorLocation() - Me;
			if (To.SizeSquared2D() > FMath::Square(Reach) || FMath::Abs(To.Z) > 150.f)
			{
				continue;
			}
			if (GetWorld()->LineTraceTestByObjectType(Me + FVector(0.f, 0.f, 30.f), It->GetActorLocation() + FVector(0.f, 0.f, 30.f), Solid, SlamQuery))
			{
				continue;   // behind a wall
			}
			if (It->Shove(To.GetSafeNormal2D().IsNearlyZero() ? GetActorForwardVector() : To.GetSafeNormal2D(), false, 540.f)) { ++Thrown; }
		}
		if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			for (int32 i = 0; i < 6; ++i)
			{
				const FVector Out = FRotator(0.f, i * 60.f + FMath::FRandRange(-20.f, 20.f), 0.f).Vector();
				FX->SpawnDust(Hit.ImpactPoint + Out * 40.f + FVector(0.f, 0.f, 6.f), Out * 220.f + FVector(0.f, 0.f, 60.f), 1.3f);
			}
		}
		if (Thrown > 0) { RegisterBodyHit(3, Thrown); }
		UE_LOG(LogZS, Log, TEXT("Hard landing at %.0f cm/s: reach %.0f cm, %d thrown"), FallSpeed, Reach, Thrown);
	}
	FirstPersonCamera->AddLandingImpact(FallSpeed);
	PlayFootstep(FMath::Clamp(FallSpeed / 900.f, 0.35f, 1.3f), true);
	StepDistance = 0.f;
}

void AZSPlayerCharacter::TickFootsteps(float DeltaSeconds)
{
	UZSMovementComponent* Move = GetZSMovement();
	if (!Move || !IsLocallyControlled())
	{
		return;
	}
	const bool bSliding = Move->IsSliding();
	if (bSliding && !bWasSlidingForSound)
	{
		// The scrape of a slide (one shot, dies with the slide).
		static USoundBase* Slide = nullptr;
		static bool bTried = false;
		if (!bTried)
		{
			bTried = true;
			Slide = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Footsteps/fs_slide.fs_slide"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Slide) { Slide->AddToRoot(); }
		}
		if (Slide)
		{
			UGameplayStatics::PlaySound2D(this, Slide, 0.55f, FMath::FRandRange(0.95f, 1.05f));
		}
		StepDistance = 0.f;
	}
	bWasSlidingForSound = bSliding;

	const bool bOnGround = Move->IsMovingOnGround() && !bSliding && !Move->IsMantling();
	const FVector Pos = GetActorLocation();
	if (!bOnGround)
	{
		bHadStepPos = false;
		return;
	}
	if (bHadStepPos)
	{
		StepDistance += FVector::Dist2D(Pos, LastStepPos);
	}
	LastStepPos = Pos;
	bHadStepPos = true;
	const float Speed = GetVelocity().Size2D();
	if (Speed < 40.f)
	{
		StepDistance = FMath::Min(StepDistance, 60.f);   // the first step after setting off comes soon
		return;
	}
	const bool bSprint = Move->IsSprinting();
	const bool bCrouch = Move->IsCrouching();
	const float Stride = bSprint ? 205.f : (bCrouch ? 120.f : 160.f);
	if (StepDistance >= Stride)
	{
		StepDistance = 0.f;
		PlayFootstep(bSprint ? 1.f : (bCrouch ? 0.35f : 0.65f), false);
	}
}

void AZSPlayerCharacter::PlayFootstep(float Strength, bool bLanding)
{
	static TArray<USoundBase*> Sets[5];   // Concrete, Metal, Wood, Dirt, Landing
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		auto Load = [](TArray<USoundBase*>& Into, const TCHAR* Base, int32 Count)
		{
			for (int32 i = 1; i <= Count; ++i)
			{
				const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/Footsteps/%s_%d.%s_%d"), Base, i, Base, i);
				if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { S->AddToRoot(); Into.Add(S); }
			}
		};
		Load(Sets[0], TEXT("fs_concrete"), 4);
		Load(Sets[1], TEXT("fs_metal"), 4);
		Load(Sets[2], TEXT("fs_wood"), 3);
		Load(Sets[3], TEXT("fs_dirt"), 4);
		Load(Sets[4], TEXT("fs_land"), 2);
	}
	if (Strength <= 0.f)
	{
		return;   // BeginPlay's preload
	}
	int32 Set = 0;
	if (!bLanding || Sets[4].Num() == 0)
	{
		// What's under the boot: the same surface read the bullet impacts use.
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSFootstep), false, this);
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 10.f);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Feet, Feet - FVector(0.f, 0.f, 70.f), ECC_Visibility, Q))
		{
			switch (UZSBloodSubsystem::SurfaceOf(Hit))
			{
			case EZSSurface::Metal: Set = 1; break;
			case EZSSurface::Wood:  Set = 2; break;
			case EZSSurface::Dirt:  Set = 3; break;
			default: Set = 0; break;
			}
		}
	}
	else
	{
		Set = 4;
	}
	if (Sets[Set].Num() > 0)
	{
		USoundBase* S = Sets[Set][FMath::RandRange(0, Sets[Set].Num() - 1)];
		const float Volume = bLanding ? 0.7f * Strength : 0.42f * Strength;
		UGameplayStatics::PlaySound2D(this, S, Volume, FMath::FRandRange(0.93f, 1.07f));
	}
	// Steps carry: lurkers hear a sprint from 10 m, a jog from 6 m, a landing from further; a crouch-walk is silent.
	const UZSMovementComponent* Move = GetZSMovement();
	float Radius = 0.f;
	if (bLanding) { Radius = 900.f * Strength; }
	else if (Move && Move->IsSprinting()) { Radius = 1000.f; }
	else if (Move && !Move->IsCrouching()) { Radius = 600.f; }
	if (Radius > 0.f)
	{
		AZSZombieBase::AlertNoise(GetWorld(), GetActorLocation(), Radius);
	}
}

// =============================================================================================
// Jump rules
// =============================================================================================

bool AZSPlayerCharacter::CanJumpInternal_Implementation() const
{
	// Engine default forbids jumping while crouched; we allow it (and slide-hops) - the movement
	// component stands the player up as part of the jump.
	return JumpIsAllowedInternal();
}

bool AZSPlayerCharacter::CanJumpWhileFalling() const
{
	// Coyote time: a ground jump is still allowed briefly after running off a ledge.
	const UZSMovementComponent* Move = GetZSMovement();
	return Move && Move->CanCoyoteJump();
}

// =============================================================================================
// Input
// =============================================================================================

void AZSPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC)
	{
		UE_LOG(LogZS, Error, TEXT("%s: input component is not an EnhancedInputComponent. Check DefaultInput.ini."), *GetName());
		return;
	}

	AZSPlayerController* PC = Cast<AZSPlayerController>(GetController());
	if (!PC)
	{
		UE_LOG(LogZS, Error, TEXT("%s: not possessed by an AZSPlayerController - input not bound."), *GetName());
		return;
	}

	const UZSInputSet* Set = PC->GetInputSet();

	EIC->BindAction(Set->Move, ETriggerEvent::Triggered, this, &ThisClass::Input_Move);
	EIC->BindAction(Set->Move, ETriggerEvent::Completed, this, &ThisClass::Input_MoveCompleted);
	EIC->BindAction(Set->LookMouse, ETriggerEvent::Triggered, this, &ThisClass::Input_LookMouse);
	EIC->BindAction(Set->LookGamepad, ETriggerEvent::Triggered, this, &ThisClass::Input_LookGamepad);
	EIC->BindAction(Set->LookGamepad, ETriggerEvent::Completed, this, &ThisClass::Input_LookGamepadCompleted);

	EIC->BindAction(Set->Jump, ETriggerEvent::Started, this, &ThisClass::Input_JumpStarted);
	EIC->BindAction(Set->Jump, ETriggerEvent::Completed, this, &ThisClass::Input_JumpCompleted);
	EIC->BindAction(Set->Lethal, ETriggerEvent::Started, this, &ThisClass::Input_Lethal);
	EIC->BindAction(Set->CrouchSlide, ETriggerEvent::Started, this, &ThisClass::Input_CrouchStarted);
	EIC->BindAction(Set->CrouchSlide, ETriggerEvent::Completed, this, &ThisClass::Input_CrouchCompleted);
	EIC->BindAction(Set->SprintGamepad, ETriggerEvent::Started, this, &ThisClass::Input_SprintGamepadStarted);
	EIC->BindAction(Set->SprintGamepad, ETriggerEvent::Completed, this, &ThisClass::Input_SprintGamepadCompleted);
	EIC->BindAction(Set->SprintKeyboard, ETriggerEvent::Started, this, &ThisClass::Input_SprintKeyboardStarted);
	EIC->BindAction(Set->SprintKeyboard, ETriggerEvent::Completed, this, &ThisClass::Input_SprintKeyboardCompleted);
	EIC->BindAction(Set->Dash, ETriggerEvent::Started, this, &ThisClass::Input_Dash);
	EIC->BindAction(Set->ToggleMovementDebug, ETriggerEvent::Started, this, &ThisClass::Input_ToggleMovementDebug);

	EIC->BindAction(Set->Fire, ETriggerEvent::Started, this, &ThisClass::Input_FireStarted);
	EIC->BindAction(Set->Fire, ETriggerEvent::Completed, this, &ThisClass::Input_FireCompleted);
	EIC->BindAction(Set->AimDownSights, ETriggerEvent::Started, this, &ThisClass::Input_ADSStarted);
	EIC->BindAction(Set->AimDownSights, ETriggerEvent::Completed, this, &ThisClass::Input_ADSCompleted);
	EIC->BindAction(Set->Reload, ETriggerEvent::Started, this, &ThisClass::Input_Reload);
	EIC->BindAction(Set->SwitchWeapon, ETriggerEvent::Started, this, &ThisClass::Input_SwitchWeapon);
	EIC->BindAction(Set->FireMode, ETriggerEvent::Started, this, &ThisClass::Input_FireMode);
	EIC->BindAction(Set->Interact, ETriggerEvent::Started, this, &ThisClass::Input_Interact);
	EIC->BindAction(Set->Melee, ETriggerEvent::Started, this, &ThisClass::Input_Melee);
	EIC->BindAction(Set->Cover, ETriggerEvent::Started, this, &ThisClass::Input_Cover);
	EIC->BindAction(Set->ShoulderSwap, ETriggerEvent::Started, this, &ThisClass::Input_ShoulderSwap);
	// The SEAL mission's lean (these do nothing in the other modes): D-pad left / Q = left, D-pad right / X / E = right.
	EIC->BindAction(Set->ShoulderSwap, ETriggerEvent::Completed, this, &ThisClass::Input_ShoulderSwapReleased);
	EIC->BindAction(Set->Tactical, ETriggerEvent::Started, this, &ThisClass::Input_LeanLeftStarted);
	EIC->BindAction(Set->Tactical, ETriggerEvent::Completed, this, &ThisClass::Input_LeanLeftCompleted);
	EIC->BindAction(Set->LeanRightKey, ETriggerEvent::Started, this, &ThisClass::Input_LeanRightKeyStarted);
	EIC->BindAction(Set->LeanRightKey, ETriggerEvent::Completed, this, &ThisClass::Input_LeanRightKeyCompleted);
}

FVector AZSPlayerCharacter::GetWorldMoveInput() const
{
	if (!Controller || LastMoveInput.IsNearlyZero())
	{
		return FVector::ZeroVector;
	}
	const FRotationMatrix YawMatrix(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
	return YawMatrix.GetUnitAxis(EAxis::X) * LastMoveInput.Y + YawMatrix.GetUnitAxis(EAxis::Y) * LastMoveInput.X;
}

void AZSPlayerCharacter::Input_Cover(const FInputActionValue& Value)
{
	if (!Cover)
	{
		return;
	}
	if (Cover->IsInCover())
	{
		Cover->ExitCover();
	}
	else
	{
		Cover->TryEnterCover(GetWorldMoveInput());
	}
}

void AZSPlayerCharacter::Input_ShoulderSwap(const FInputActionValue& Value)
{
	if (bFirstPerson)
	{
		// First person has no shoulder: the same button (X / D-pad right) inspects the gun.
		if (WeaponComponent) { WeaponComponent->Inspect(); }
		return;
	}
	if (bRaid)
	{
		// The SEAL mission: held = lean right (and the camera goes to the right shoulder; lean left puts it back).
		bLeanRightHeld = true;
		bRightShoulder = true;
		return;
	}
	SwapShoulder();
}

void AZSPlayerCharacter::Input_ShoulderSwapReleased(const FInputActionValue& Value)
{
	bLeanRightHeld = false;
}

void AZSPlayerCharacter::DisableInput(APlayerController* PlayerController)
{
	Super::DisableInput(PlayerController);
	// Death, menus: a lean key let go while the pawn is not listening would never be seen to come up.
	bLeanLeftHeld = bLeanRightHeld = bLeanRightKeyHeld = false;
}

void AZSPlayerCharacter::Input_LeanLeftStarted(const FInputActionValue& Value)
{
	if (bRaid)
	{
		bLeanLeftHeld = true;
		bRightShoulder = false;
	}
}

void AZSPlayerCharacter::Input_LeanLeftCompleted(const FInputActionValue& Value)
{
	bLeanLeftHeld = false;
}

void AZSPlayerCharacter::Input_LeanRightKeyStarted(const FInputActionValue& Value)
{
	// E is also "interact": with something to use in front of you the key does that and nothing else (the interact
	// handler runs first and stamps the frame when it used the press).
	if (bRaid && !(Interaction && Interaction->GetFocused()) && InteractUsedFrame != GFrameCounter)
	{
		bLeanRightKeyHeld = true;
		bRightShoulder = true;
	}
}

void AZSPlayerCharacter::Input_LeanRightKeyCompleted(const FInputActionValue& Value)
{
	bLeanRightKeyHeld = false;
}

void AZSPlayerCharacter::SetLeanHeld(int32 Side)
{
	bLeanLeftHeld = Side < 0;
	bLeanRightHeld = Side > 0;
	bLeanRightKeyHeld = false;
	if (Side != 0 && bRaid)
	{
		bRightShoulder = Side > 0;
	}
}

float AZSPlayerCharacter::GetLeanBodyDegrees() const
{
	return LeanAlpha * FMath::Clamp(CVarRaidLeanBody.GetValueOnGameThread(), 0.f, 40.f);
}

float AZSPlayerCharacter::GetLeanCameraRoll() const
{
	return LeanAlpha * FMath::Clamp(CVarRaidLeanRoll.GetValueOnGameThread(), 0.f, 20.f);
}

void AZSPlayerCharacter::UpdateLean(float DeltaSeconds)
{
	float Want = 0.f;
	const bool bRightHeld = bLeanRightHeld || bLeanRightKeyHeld;
	if (bRaid && (bLeanLeftHeld || bRightHeld))
	{
		// Feet planted or walking: not at a sprint, in the air, sliding, vaulting, in the cover system's own peek,
		// through a scope (that view has no shoulder to lean from), held by something, or dead.
		const UZSMovementComponent* Move = GetZSMovement();
		const bool bCan = Move && Move->IsMovingOnGround() && !Move->IsSprinting() && !Move->IsSliding() &&
			!(Cover && (Cover->IsInCover() || Cover->IsVaulting())) && !bScopedFP && !(HealthComponent && HealthComponent->IsDead());
		if (bCan)
		{
			Want = (bRightHeld ? 1.f : 0.f) - (bLeanLeftHeld ? 1.f : 0.f);
		}
	}
	if (Want != 0.f)
	{
		// The body squares up to the view (weapon ready), so it tips the way the camera goes.
		HoldAim(0.2f);
	}
	if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim())
	{
		Body->SetLean(GetLeanBodyDegrees());
	}
	LeanAlpha = FMath::FInterpTo(LeanAlpha, Want, DeltaSeconds, 10.f);
	if (Want == 0.f && FMath::Abs(LeanAlpha) < 0.003f)
	{
		LeanAlpha = 0.f;
	}
}

FVector2D AZSPlayerCharacter::ApplyRadialDeadZone(const FVector2D& Raw, float Inner, float Outer)
{
	const float Magnitude = Raw.Size();
	if (Magnitude <= Inner || Magnitude <= KINDA_SMALL_NUMBER)
	{
		return FVector2D::ZeroVector;
	}
	const float Scaled = FMath::Clamp((Magnitude - Inner) / FMath::Max(Outer - Inner, 0.01f), 0.f, 1.f);
	return Raw / Magnitude * Scaled;
}

void AZSPlayerCharacter::Input_Move(const FInputActionValue& Value)
{
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();

	// Radial dead zone for the stick; keyboard values (0 / 1 / 1.41 diagonal) come out normalised.
	const FVector2D Input = ApplyRadialDeadZone(Value.Get<FVector2D>(), Settings->GamepadMoveDeadZone, Settings->GamepadOuterDeadZone);
	LastMoveInput = Input;
	if (Input.IsNearlyZero() || !Controller)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix YawMatrix(YawRotation);
	if (Cover && Cover->IsInCover())
	{
		// The cover component turns the stick into moving along the wall (or leaving it).
		Cover->HandleMoveInput(YawMatrix.GetUnitAxis(EAxis::X) * Input.Y + YawMatrix.GetUnitAxis(EAxis::Y) * Input.X);
		return;
	}
	if (Cover && Cover->IsVaulting())
	{
		return;
	}
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Input.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Input.X);
}

void AZSPlayerCharacter::Input_MoveCompleted(const FInputActionValue& Value)
{
	LastMoveInput = FVector2D::ZeroVector;
}

void AZSPlayerCharacter::Input_LookMouse(const FInputActionValue& Value)
{
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	const FVector2D Delta = Value.Get<FVector2D>();
	const float Scale = MouseDegreesPerCount * Settings->MouseSensitivity * (WeaponComponent ? WeaponComponent->GetLookInputScale(false) : 1.f);
	const float InvertY = Settings->bInvertMouseY ? -1.f : 1.f;

	AddControllerYawInput(Delta.X * Scale);
	AddControllerPitchInput(Delta.Y * Scale * InvertY);
}

void AZSPlayerCharacter::Input_LookGamepad(const FInputActionValue& Value)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float DeltaSeconds = World->GetDeltaSeconds();
	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();

	const FVector2D Stick = ApplyRadialDeadZone(Value.Get<FVector2D>(), Settings->GamepadLookDeadZone, Settings->GamepadOuterDeadZone);
	const float Magnitude = Stick.Size();
	if (Magnitude <= 0.f)
	{
		GamepadFullDeflectionTime = 0.f;
		return;
	}

	// Response curve on the magnitude keeps the direction exact while giving fine control near centre.
	const FVector2D Direction = Stick / Magnitude;
	const float Curved = FMath::Pow(Magnitude, Settings->GamepadResponseExponent);
	const float Sensitivity = Settings->GamepadLookSensitivity * (WeaponComponent ? WeaponComponent->GetLookInputScale(true) : 1.f);
	// The owner's controller reports stick-up as -Y, so the non-inverted default flips it (push up = look up).
	const float InvertY = Settings->bInvertGamepadY ? 1.f : -1.f;

	float YawRate = Direction.X * Curved * GamepadYawRate * Sensitivity;
	const float PitchRate = Direction.Y * Curved * GamepadPitchRate * Sensitivity * InvertY;

	// Look acceleration: holding the stick fully sideways ramps up turn speed for fast 180s.
	if (Settings->bGamepadLookAcceleration && Magnitude >= 0.97f && FMath::Abs(Direction.X) > 0.8f)
	{
		GamepadFullDeflectionTime += DeltaSeconds;
		const float Ramp = FMath::Clamp((GamepadFullDeflectionTime - GamepadAccelDelay) / FMath::Max(GamepadAccelRampTime, 0.01f), 0.f, 1.f);
		YawRate += FMath::Sign(Direction.X) * Ramp * GamepadAccelExtraYawRate * Sensitivity;
	}
	else
	{
		GamepadFullDeflectionTime = 0.f;
	}

	AddControllerYawInput(YawRate * DeltaSeconds);
	AddControllerPitchInput(PitchRate * DeltaSeconds);
}

void AZSPlayerCharacter::Input_LookGamepadCompleted(const FInputActionValue& Value)
{
	GamepadFullDeflectionTime = 0.f;
}

void AZSPlayerCharacter::Input_JumpStarted(const FInputActionValue& Value)
{
	if (Cover && Cover->IsVaulting())
	{
		return;
	}
	if (Cover && Cover->IsInCover())
	{
		// A in cover: vault low cover; at high cover it just steps off the wall.
		if (!Cover->TryVault())
		{
			Cover->ExitCover();
		}
		return;
	}
	Jump();
}

void AZSPlayerCharacter::Input_JumpCompleted(const FInputActionValue& Value)
{
	StopJumping();
}

void AZSPlayerCharacter::Input_Lethal(const FInputActionValue& Value)
{
	ThrowGrenade();
}

void AZSPlayerCharacter::ThrowGrenade()
{
	if (!GetWorld()->GetAuthGameMode<AZSGameMode_Survival>() && !bRaid)
	{
		return;   // no charges in the safe house (the SEAL mission has them: two grenades)
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const UZSHealthComponent* HC = GetHealthComponent();
	if (Grenades <= 0 || Now < NextGrenadeTime || (HC && HC->IsDead()) || !Controller)
	{
		if (Grenades <= 0) { AZSHUD::Toast(this, bRaid ? NSLOCTEXT("ZS", "NoGrenades", "No grenades left") : NSLOCTEXT("ZS", "NoCharges", "No pipe charges")); }
		return;
	}
	const FRotator Aim = Controller->GetControlRotation();
	// (Over the shoulder the camera is behind him: it leaves his hand, not the lens.)
	const FVector Eye = bRaid ? GetActorLocation() + FVector(0.f, 0.f, 58.f) : FirstPersonCamera->GetComponentLocation();
	const FVector Fwd = Aim.Vector();
	const FVector Right = FRotationMatrix(Aim).GetUnitAxis(EAxis::Y);
	FVector Start = Eye + Fwd * 45.f + Right * 18.f - FVector(0.f, 0.f, 12.f);
	// Never spawn it on the far side of a wall you're pressed against.
	FHitResult Wall;
	FCollisionQueryParams WP(SCENE_QUERY_STAT(ZSGrenadeStart), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Wall, Eye, Start, ECC_Visibility, WP))
	{
		Start = Wall.ImpactPoint - Fwd * 10.f;
	}
	FActorSpawnParameters P;
	P.Owner = this;
	P.Instigator = this;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AZSGrenade* G = GetWorld()->SpawnActor<AZSGrenade>(AZSGrenade::StaticClass(), Start, Aim, P))
	{
		const FVector Dir = (Fwd + FVector(0.f, 0.f, 0.2f)).GetSafeNormal();
		G->Launch(Dir * 1500.f + GetVelocity() * 0.5f, Controller);
		--Grenades;
		UE_LOG(LogTemp, Log, TEXT("Pipe charge thrown from %s (%d left)"), *Start.ToCompactString(), Grenades);
		NextGrenadeTime = Now + 0.8;
		if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim())
		{
			Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Melee, 0.45f);
		}
		if (USoundBase* Whoosh = LoadObject<USoundBase>(nullptr, TEXT("/Game/InfimaGames/TacticalFPSAnimations/Common/Audio/Melee/A_TFA_Melee_Whoosh_Cue.A_TFA_Melee_Whoosh_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UGameplayStatics::PlaySound2D(this, Whoosh, 0.6f, 0.8f);
		}
	}
}

void AZSPlayerCharacter::Input_CrouchStarted(const FInputActionValue& Value)
{
	// B / C is the cover button when there's cover in reach (a sprint slides you into it), otherwise crouch / slide.
	bCrouchPressWasCover = false;
	if (Cover && Cover->IsInCover())
	{
		Cover->ExitCover();
		bCrouchPressWasCover = true;
		return;
	}
	if (Cover && !bIsCrouched && Cover->TryEnterCover(GetWorldMoveInput()))
	{
		bCrouchPressWasCover = true;
		return;
	}
	if (UZSMovementComponent* Move = GetZSMovement())
	{
		Move->HandleCrouchPressed(UZSGameUserSettings::Get()->bToggleCrouch);
	}
}

void AZSPlayerCharacter::Input_CrouchCompleted(const FInputActionValue& Value)
{
	if (bCrouchPressWasCover)
	{
		bCrouchPressWasCover = false;
		return;
	}
	if (UZSMovementComponent* Move = GetZSMovement())
	{
		Move->HandleCrouchReleased(UZSGameUserSettings::Get()->bToggleCrouch);
	}
}

void AZSPlayerCharacter::StartSprint(bool bToggleMode)
{
	UZSMovementComponent* Move = GetZSMovement();
	if (!Move)
	{
		return;
	}

	// Aimed through a scope, or with the sights swinging: the sprint key holds your breath instead (the sights steady;
	// let go, or run out of air, and it ends). Any other time it sprints - and breaks the aim - as it always has.
	if (WeaponComponent && WeaponComponent->CanHoldBreath())
	{
		WeaponComponent->SetBreathInput(true);
		bSprintKeyIsBreath = true;
		bSprintKeyToggle = bToggleMode;
		return;
	}
	const double PressTime = GetWorld()->GetRealTimeSeconds();
	const bool bDoubleTap = PressTime - LastSprintPress < 0.35;
	LastSprintPress = bDoubleTap ? -10.0 : PressTime;   // a third tap starts a new count

	// Sprinting out of cover: roadie-run away from it.
	if (Cover && Cover->IsInCover())
	{
		Cover->ExitCover();
	}
	// Sprinting from a crouch stands you up.
	if (bIsCrouched && !Move->IsSliding())
	{
		UnCrouch();
	}

	if (bToggleMode)
	{
		bSprintToggled = bDoubleTap ? true : !bSprintToggled;
		TimeWithoutMoveInput = 0.f;
		Move->SetSprintInput(bSprintToggled);
	}
	else
	{
		Move->SetSprintInput(true);
	}
	// Tapped twice: the tactical sprint, a few seconds flat out (gun up out of the way, breath gone after).
	if (bDoubleTap && Move->TryTacticalSprint())
	{
		if (FirstPersonCamera)
		{
			FirstPersonCamera->AddShotPunch(0.35f);
		}
	}
}

void AZSPlayerCharacter::StopSprint(bool bToggleMode)
{
	if (!bToggleMode)
	{
		if (UZSMovementComponent* Move = GetZSMovement())
		{
			Move->SetSprintInput(false);
		}
	}
}

void AZSPlayerCharacter::Input_SprintGamepadStarted(const FInputActionValue& Value)
{
	AimHoldUntil = -10.f;
	StartSprint(UZSGameUserSettings::Get()->bToggleSprintGamepad);
}

void AZSPlayerCharacter::Input_SprintGamepadCompleted(const FInputActionValue& Value)
{
	if (WeaponComponent) { WeaponComponent->SetBreathInput(false); }
	bSprintKeyIsBreath = false;
	StopSprint(UZSGameUserSettings::Get()->bToggleSprintGamepad);
}

void AZSPlayerCharacter::Input_SprintKeyboardStarted(const FInputActionValue& Value)
{
	AimHoldUntil = -10.f;
	StartSprint(UZSGameUserSettings::Get()->bToggleSprintKeyboard);
}

void AZSPlayerCharacter::Input_SprintKeyboardCompleted(const FInputActionValue& Value)
{
	if (WeaponComponent) { WeaponComponent->SetBreathInput(false); }
	bSprintKeyIsBreath = false;
	StopSprint(UZSGameUserSettings::Get()->bToggleSprintKeyboard);
}

static TAutoConsoleVariable<int32> CVarZSGrab(TEXT("zs.Grab"), 1,
	TEXT("Zombie grabs: 1 a walker whose swing lands can hang on and bite until shoved off, 0 never, 2 every landed swing grabs (testing)."));

bool AZSPlayerCharacter::TryBeginGrab(AZSZombieBase* By)
{
	UWorld* World = GetWorld();
	UZSMovementComponent* Move = GetZSMovement();
	const int32 Mode = CVarZSGrab.GetValueOnGameThread();
	if (!By || !World || !Move || Mode == 0 || Grabber.IsValid() || !HealthComponent || HealthComponent->IsDead())
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	const float Frac = HealthComponent->GetHealth() / FMath::Max(HealthComponent->MaxHealth, 1.f);
	if (Move->IsDashing() || Move->IsSliding() || Move->IsMantling() || !Move->IsMovingOnGround() || (Cover && Cover->IsInCover()))
	{
		return false;
	}
	// From behind it gets its arms round you far more often than face to face.
	const FVector To = (By->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector Look = Controller ? FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector() : GetActorForwardVector();
	const bool bBehind = FVector::DotProduct(Look, To) < 0.1f;
	// (Never under half health: the bites of one unbroken hold must not be what kills you.)
	if (Mode != 2 && (Now < NextGrabAllowed || Frac < 0.5f || FMath::FRand() > (bBehind ? 0.6f : 0.3f)))
	{
		return false;
	}
	Grabber = By;
	GrabStart = Now;
	NextGrabAllowed = Now + 16.0;
	Move->SetGrabbed(2.8f);
	CancelSprint();
	if (FirstPersonCamera) { FirstPersonCamera->AddShotPunch(1.8f); }
	UE_LOG(LogZS, Log, TEXT("Grabbed by %s (%s), health %.0f"), *By->GetName(), bBehind ? TEXT("from behind") : TEXT("face to face"), HealthComponent->GetHealth());
	return true;
}

void AZSPlayerCharacter::EndGrab(bool bBrokeFree)
{
	AZSZombieBase* Z = Grabber.Get();
	if (!Z && !Grabber.IsStale())
	{
		return;
	}
	Grabber.Reset();
	if (UZSMovementComponent* Move = GetZSMovement()) { Move->SetGrabbed(0.f); }
	const double Now = GetWorld()->GetTimeSeconds();
	UE_LOG(LogZS, Log, TEXT("Grab ended after %.1f s: %s"), Now - GrabStart, bBrokeFree ? TEXT("broke free") : TEXT("let go"));
	if (bBrokeFree)
	{
		GrabBrokenTime = Now;
		if (FirstPersonCamera) { FirstPersonCamera->AddShotPunch(1.2f); }
		if (Z && !Z->IsDead())
		{
			Z->BreakGrab((Z->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
		}
	}
}

void AZSPlayerCharacter::DevDash()
{
	Input_Dash(FInputActionValue());
}

void AZSPlayerCharacter::Input_Dash(const FInputActionValue& Value)
{
	if (Grabber.IsValid())
	{
		if (const UZSMovementComponent* Held = GetZSMovement(); !Held || Held->GetDashCooldownRemaining() > 0.f)
		{
			return;   // no dash left in you: it still has you
		}
		EndGrab(true);   // tear out of its arms
	}
	if (Cover && Cover->IsVaulting())
	{
		return;
	}
	if (Cover && Cover->IsInCover())
	{
		// Roll out of cover in the stick's direction (dash keeps its own cooldown).
		Cover->ExitCover();
	}
	if (UZSMovementComponent* Move = GetZSMovement())
	{
		Move->RequestDash();
	}
}

void AZSPlayerCharacter::Input_ToggleMovementDebug(const FInputActionValue& Value)
{
	if (AZSPlayerController* PC = Cast<AZSPlayerController>(GetController()))
	{
		PC->ToggleMovementDebug();
	}
}

void AZSPlayerCharacter::CancelSprint()
{
	bSprintToggled = false;
	if (UZSMovementComponent* Move = GetZSMovement())
	{
		Move->SetSprintInput(false);
	}
}

void AZSPlayerCharacter::Input_FireStarted(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->SetTriggerHeld(true); } }
void AZSPlayerCharacter::Input_FireCompleted(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->SetTriggerHeld(false); } }
void AZSPlayerCharacter::Input_ADSStarted(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->SetADSHeld(true); } }
void AZSPlayerCharacter::Input_ADSCompleted(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->SetADSHeld(false); } }
void AZSPlayerCharacter::Input_Reload(const FInputActionValue& Value)
{
	// X is both Reload and Interact on the controller: looking at an interactable means interact, not reload.
	if (Interaction && Interaction->GetFocused())
	{
		return;
	}
	if (WeaponComponent) { WeaponComponent->RequestReload(); }
}

void AZSPlayerCharacter::Input_Interact(const FInputActionValue& Value)
{
	if (Interaction && Interaction->TryInteract())
	{
		InteractUsedFrame = GFrameCounter;
		// Reach out with the support hand (doors, buys, switches).
		if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim(); Body && !Body->IsPlayingAction(UZSPlayerBodyAnimInstance::EAction::Reload) &&
			!(Cover && Cover->IsVaulting()))
		{
			Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Interact, 0.85f);
		}
	}
}
void AZSPlayerCharacter::Input_SwitchWeapon(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->RequestSwitchWeapon(); } }
void AZSPlayerCharacter::Input_FireMode(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->RequestCycleFireMode(); } }
void AZSPlayerCharacter::Input_Melee(const FInputActionValue& Value)
{
	if (WeaponComponent)
	{
		HoldAim(0.7f);
		WeaponComponent->RequestMelee();
	}
}

// =============================================================================================
// Debug
// =============================================================================================

void AZSPlayerCharacter::DrawMovementDebug() const
{
	if (!GEngine)
	{
		return;
	}
	const UZSMovementComponent* Move = GetZSMovement();
	if (!Move)
	{
		return;
	}

	const UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	GEngine->AddOnScreenDebugMessage(7001, 0.f, FColor::Green, FString::Printf(TEXT("[ZS] %s"), *Move->GetDebugStateString()));
	GEngine->AddOnScreenDebugMessage(7002, 0.f, FColor::Silver, FString::Printf(TEXT("[ZS] FOV %.0f (+%.1f kick)  eye %.0f  move (%.2f, %.2f)  sprint-toggle %s"),
		Settings->FieldOfView, FirstPersonCamera->FieldOfView - Settings->FieldOfView, CurrentEyeHeight,
		LastMoveInput.X, LastMoveInput.Y, bSprintToggled ? TEXT("on") : TEXT("off")));
	GEngine->AddOnScreenDebugMessage(7003, 0.f, FColor::Silver,
		TEXT("[ZS] Pad: L3 roadie run | A jump x2 / vault | B cover / crouch-slide | LB dash | D-pad Right shoulder.   KB: Shift / Space / C,Ctrl,F / Alt / X"));
}

// =============================================================================================
// Health
// =============================================================================================

void AZSPlayerCharacter::HandleDamaged(UZSHealthComponent* InHealth, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	LastDamageTime = GetWorld()->GetTimeSeconds();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->PlayDynamicForceFeedback(0.7f, 0.2f, true, true, true, true);
	}
	if (DamageCauser && DamageCauser != this)
	{
		AZSHUD::NotifyDamageFrom(this, DamageCauser->GetActorLocation(), Damage);   // the red arc that says which way
	}
	// The SEAL mission's body cam takes the hit too.
	if (Damage >= 3.f)
	{
		FirstPersonCamera->AddBodyCamJolt(FMath::Clamp(Damage / 25.f, 0.3f, 1.5f));
	}
	// A zombie's swipe drags you for half a second.
	if (DamageCauser && DamageCauser->IsA<AZSZombieBase>())
	{
		if (UZSMovementComponent* M = GetZSMovement()) { M->ApplyHitSlow(0.5f); }
	}
	// Flinch from the side the hit came from (upper body only; never over a reload or a melee swing).
	if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim(); Body && Damage >= 8.f && DamageCauser &&
		!Body->IsPlayingAction(UZSPlayerBodyAnimInstance::EAction::Reload) && !Body->IsPlayingAction(UZSPlayerBodyAnimInstance::EAction::Melee) &&
		!Body->IsPlayingAction(UZSPlayerBodyAnimInstance::EAction::Vault) && !(Cover && Cover->IsVaulting()))
	{
		const FVector To = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const float Side = FVector::DotProduct(To, GetActorRightVector());
		if (Damage >= 30.f)
		{
			Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::HitHeavy, 0.8f);   // a big hit staggers
		}
		else
		{
			Body->PlayAction(FMath::Abs(Side) < 0.5f ? UZSPlayerBodyAnimInstance::EAction::HitFront :
				(Side > 0.f ? UZSPlayerBodyAnimInstance::EAction::HitRight : UZSPlayerBodyAnimInstance::EAction::HitLeft), 0.55f);
		}
	}
}

void AZSPlayerCharacter::HandleDeath(UZSHealthComponent* InHealth, AController* Killer, AActor* DamageCauser)
{
	const bool bHandledByMode = [this]()
	{
		AZSGameMode_Sandbox* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Sandbox>();
		return GM && GM->HandlePlayerDeath(this);
	}();
	// Sandbox behaviour: freeze, then respawn. Milestone 5's survival mode turns this into game over.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}
	CancelSprint();
	if (Cover)
	{
		Cover->ForceReset();
	}
	if (WeaponComponent)
	{
		WeaponComponent->SetTriggerHeld(false);
		WeaponComponent->SetADSHeld(false);
	}
	if (bHandledByMode)
	{
		return;
	}
	FTimerHandle Respawn;
	GetWorldTimerManager().SetTimer(Respawn, FTimerDelegate::CreateUObject(this, &ThisClass::SandboxRespawn), SandboxRespawnDelay, false);
}

void AZSPlayerCharacter::SandboxRespawn()
{
	ResetPlayBounds();
	if (Cover)
	{
		Cover->ForceReset();
	}
	if (AGameModeBase* GM = GetWorld()->GetAuthGameMode())
	{
		if (AActor* Start = GM->FindPlayerStart(GetController()))
		{
			TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
			if (Controller)
			{
				Controller->SetControlRotation(Start->GetActorRotation());
			}
		}
	}
	HealthComponent->Revive();
	if (UZSMovementComponent* Lungs = GetZSMovement()) { Lungs->ResetStamina(); }   // a fresh pair of lungs with the fresh life
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		EnableInput(PC);
	}
	if (WeaponComponent)
	{
		WeaponComponent->RefillAllAmmo();
	}
}
