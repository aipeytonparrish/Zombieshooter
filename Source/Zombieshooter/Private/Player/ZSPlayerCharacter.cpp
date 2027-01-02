#include "Player/ZSPlayerCharacter.h"
#include "Core/ZSCost.h"
#include "Raid/ZSVoices.h"
#include "Seal/ZSSealKit.h"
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
#include "Materials/MaterialInstanceDynamic.h"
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
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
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
#include "Components/PointLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSGameMode_Seal.h"
#include "Bunker/ZSBunkerMenus.h"
#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "War/ZSWarMarket.h"

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarCoverAutoShoulder(TEXT("zs.Cover.AutoShoulder"), 1,
	TEXT("1 = in cover the camera goes over the shoulder on the side you are working: round a left edge, or looking left along the wall, it takes the left shoulder so the left is as clear to aim at as the right (a swap of your own holds until the side changes); 0 = it stays where it was."));
static TAutoConsoleVariable<int32> CVarZSCamInspect(TEXT("zs.CamInspect"), 0,
	TEXT("Dev: look at the player's hands up close. 1 = from the right, 2 = from the front-left, 3 = from above-right, 4 = from the left. 5 = the nearest living zombie's face. 6 = overhead. 7 / 8 = the head from the front / side. 10 / 11 / 12 = the nearest squad mate's hands from his right / left / front; 13 / 14 = the nearest guard's from his right / left. 20-27 = his whole body from the front and every 45 degrees round by his left (24 = the back), 28 = from above, 29 = the back up close (set zs.CamInspectDist to 230 or so)."));
static TAutoConsoleVariable<int32> CVarZSThirdPerson(TEXT("zs.ThirdPerson"), 0,
	TEXT("Dev: 1 = the retired over-the-shoulder camera (read when the player spawns). 0 = first person (the game)."));
static TAutoConsoleVariable<float> CVarRaidSuppression(TEXT("zs.Raid.Suppression"), 1.f,
	TEXT("Raid: how hard rounds cracking past you press on the view - the edges close in and the camera jolts (1 = as tuned, 0 = off)."));
static TAutoConsoleVariable<float> CVarZSCamInspectDist(TEXT("zs.CamInspectDist"), 75.f, TEXT("Dev: zs.CamInspect distance (cm)."));
#endif
// The raid's camera: very close over the shoulder, closer still when aiming. Read every frame, so they tune live.
// (Further back and a touch lower, from 128 / 15 and 66 / 8 aiming: the owner wanted to see more round him.)
static TAutoConsoleVariable<float> CVarRaidCamDist(TEXT("zs.Raid.CamDist"), 205.f, TEXT("Raid camera: distance behind the shoulder (cm; 162 before 20 Dec, with the lens at -6 - round 4 took the Division 2 framing: a longer lens from further back, the man the same size)."));
static TAutoConsoleVariable<int32> CVarRaidThinFade(TEXT("zs.Raid.ThinFade"), 1,
	TEXT("Raid camera: 1 = a lamp post, pole or sign between the camera and you is hidden while it is in the way (its shadow stays); 0 = never."));
static TAutoConsoleVariable<float> CVarRaidCamSide(TEXT("zs.Raid.CamSide"), 52.f, TEXT("Raid camera: how far out to the side of the head (cm; 58 before 20 Dec)."));
static TAutoConsoleVariable<float> CVarRaidCamUp(TEXT("zs.Raid.CamUp"), 12.f, TEXT("Raid camera: height above the eye line (cm; 6 before 20 Dec)."));
static TAutoConsoleVariable<float> CVarRaidCamAimDist(TEXT("zs.Raid.CamAimDist"), 96.f,   // (104 to 96 with the camera higher, 20 Dec: aiming over the shoulder the head hid the gun)
	TEXT("Raid camera: distance behind the shoulder while aiming (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamAimSide(TEXT("zs.Raid.CamAimSide"), 60.f, TEXT("Raid camera: side offset while aiming (cm)."));
static TAutoConsoleVariable<float> CVarRaidCamAimUp(TEXT("zs.Raid.CamAimUp"), 11.f, TEXT("Raid camera: height while aiming (cm)."));
static TAutoConsoleVariable<float> CVarRaidCoverCamPull(TEXT("zs.Raid.CoverCamPull"), 1.45f,
	TEXT("Raid camera: how far the camera stands off in cover, as a share of its usual distance (1.45 of 205 cm = the body against the wall in full view; 1.75 of 162 before 20 Dec)."));
static TAutoConsoleVariable<int32> CVarRaidCamWallSlide(TEXT("zs.Raid.CamWallSlide"), 1,
	TEXT("Raid camera: with a wall at the shoulder, slide the camera in toward the middle instead of letting the arm squeeze up against the wall (0 = off)."));
static TAutoConsoleVariable<int32> CVarRaidChargeCam(TEXT("zs.Raid.ChargeCam"), 1,
	TEXT("1947: 1 = while you set a charge (the flak guns) the camera comes up over your head and in toward the middle, looking down at your hands - at the shoulder the gun's shield filled a third of the screen; 0 = it stays at the shoulder."));
static TAutoConsoleVariable<int32> CVarRaidConfirmCam(TEXT("zs.Raid.ConfirmCam"), 1,
	TEXT("Raid camera: while you confirm the Broker, the camera stands back and looks down on you and the body, with letterbox bars (0 = off)."));
static TAutoConsoleVariable<float> CVarRaidCamFOV(TEXT("zs.Raid.CamFOV"), -14.f, TEXT("Raid camera: field of view added to the settings FOV (degrees; -6 before 20 Dec: 76 against 84 at the default 90, the Division 2 lens - flatter, calmer, the man heavier)."));
// Round 4 (20 Dec): the Division 2 camera - it follows the body rather than being bolted to it, backs off a touch at a
// sprint, and eases into cover.
static TAutoConsoleVariable<FString> CVarRaidCamLag(TEXT("zs.Raid.CamLag"), TEXT("12 35 20"),
	TEXT("Raid camera: how it follows the body - the lag speed, the most it trails (cm) and the lag speed while aiming (22 60 22 before 20 Dec: bolted on). Lower = trails more."));
static TAutoConsoleVariable<float> CVarRaidCamSprintArm(TEXT("zs.Raid.CamSprintArm"), 1.04f,
	TEXT("Raid camera: the distance at a sprint, times the usual (0.9 before 20 Dec: in closer, the arcade way; above 1 it settles back)."));
static TAutoConsoleVariable<float> CVarRaidCoverCamTime(TEXT("zs.Raid.CoverCamTime"), 0.45f,
	TEXT("Raid camera: seconds the camera takes to ease out to its cover place and back, on a smooth spring (0 = the old quick exponential)."));
static TAutoConsoleVariable<float> CVarRaidLeanCam(TEXT("zs.Raid.LeanCam"), 38.f, TEXT("Raid lean: how far the camera goes out to the side at a full lean (cm)."));
static TAutoConsoleVariable<float> CVarRaidLeanBody(TEXT("zs.Raid.LeanBody"), 22.f, TEXT("Raid lean: how far the upper body tips at a full lean (degrees)."));
static TAutoConsoleVariable<float> CVarRaidLeanRoll(TEXT("zs.Raid.LeanRoll"), 6.f, TEXT("Raid lean: how far the picture tilts at a full lean (degrees; 0 = level)."));
static TAutoConsoleVariable<float> CVarRaidRegenDelay(TEXT("zs.Raid.RegenDelay"), 7.f, TEXT("Raid: seconds without being hit before the player's health starts to come back. Read at spawn."));
static TAutoConsoleVariable<float> CVarRaidRegenRate(TEXT("zs.Raid.RegenRate"), 9.f, TEXT("Raid: health per second once it does (0 = none). Read at spawn."));
static TAutoConsoleVariable<float> CVarRaidAgility(TEXT("zs.Raid.Agility"), 1.f,
	TEXT("Raid: how much quicker on the feet than the zombie modes (0 = the same, 1 = the default: faster to start, stop and turn, quicker crouched). Read when the player spawns."));
// Round 4 (20 Dec): the weight in the body's turn, and the turn into and out of cover.
static TAutoConsoleVariable<FString> CVarMoveFaceTurn(TEXT("zs.Move.FaceTurn"), TEXT("6.5 40"),
	TEXT("Mission: how quickly the body turns to the way the stick points while moving - the share of the gap closed each second, then a steady degrees a second on top (11 60 before 20 Dec: he spun on the spot)."));
static TAutoConsoleVariable<float> CVarMoveAimTurn(TEXT("zs.Move.AimTurn"), 18.f,
	TEXT("Mission: how quickly the body follows the camera while aiming (24 before 20 Dec; lower = the chest leads and the hips follow a beat behind)."));
static TAutoConsoleVariable<float> CVarCoverTurnEase(TEXT("zs.Cover.TurnEase"), 0.35f,
	TEXT("Cover: seconds the body's turn into cover (and back round out of it) takes to come up to speed, so it starts gently (0 = at once)."));
// Round 5 (motion-r5).
static TAutoConsoleVariable<float> CVarMoveAimWalk(TEXT("zs.Move.AimWalk"), 0.86f,
	TEXT("Mission: the walk while aiming is this share of the gun's own aiming speed again (a rifle's 0.72 of the jog becomes 0.62: a rifleman walking on his sights; 1 = as before 21 Dec)."));
static TAutoConsoleVariable<FString> CVarMoveLookTurn(TEXT("zs.Move.LookTurn"), TEXT("3.5 40"),
	TEXT("Mission, standing and not aiming: once the camera is round past 110 degrees the body turns to it this quickly (share of the gap a second, then degrees a second) - the feet step round with it (5 60 before 21 Dec: a spin)."));
static TAutoConsoleVariable<FString> CVarDevStick(TEXT("zs.Dev.Stick"), TEXT("0 0"),
	TEXT("Tests: hold the move stick at (right, forward), -1..1 each, from the camera - as the move keys would (strafes, back-pedals, a reversal); 0 0 lets go."));
// The owner, 22 Dec: "go back to first person camera like Call of Duty, 90 field of view."
static TAutoConsoleVariable<float> CVarFPFillNight(TEXT("zs.FP.FillNight"), 7.f,
	TEXT("First person at night (Berlin): the same, where there is no sky to light the arms and the gun."));
static TAutoConsoleVariable<float> CVarFPFill(TEXT("zs.FP.Fill"), 0.5f,
	TEXT("First person in the missions: how much of the hero's fill light reaches the arms and the gun at the hip (0 = none, they are black against a low sun)."));
static TAutoConsoleVariable<FString> CVarFPKey(TEXT("zs.FP.Key"), TEXT("1 0.75 0.6 0.35"),
	TEXT("First person in the missions: the light that models the gun and the hands - the key from the upper left and the rim from the right (candelas), the share of both left down the sights, and in the shade (0 0 = none, near-black against the sun as it was)."));
static TAutoConsoleVariable<FString> CVarFPArms(TEXT("zs.FP.Arms"), TEXT("0 2 0.05 0.052 0.028"),
	TEXT("1947, first person: which arms the hero shows (0-10), their tint (0 = as made: black sleeves; 2 = olive) and, after a tint, the cloth's own colour, red green blue - the olive drab of his uniform. Read when he is dressed."));
static TAutoConsoleVariable<FString> CVarSealFPArms(TEXT("zs.Seal.FPArms"), TEXT("0 2 0.24 0.19 0.13"),
	TEXT("SEAL raid, first person: arms, tint and cloth colour (as zs.FP.Arms): a tan combat shirt and tactical gloves."));
static TAutoConsoleVariable<float> CVarFPDodgeDip(TEXT("zs.FP.DodgeDip"), 42.f,
	TEXT("First person in the missions: how far the eye goes down in the dodge (cm, at its middle)."));
static TAutoConsoleVariable<int32> CVarRaidFirstPerson(TEXT("zs.Raid.FirstPerson"), 1,
	TEXT("Missions: 1 = first person, the eye camera with the arms and the gun in view, hold aim for the sights (the owner, 22 Dec); 0 = over the shoulder, as it was. Read when the player spawns."));
static TAutoConsoleVariable<float> CVarZSViewModelFOV(TEXT("zs.ViewModelFOV"), 80.f,
	TEXT("Field of view the arms and held gun are drawn with (the world uses the settings FOV). 0 = same as the world."));
static TAutoConsoleVariable<float> CVarZSViewModelScale(TEXT("zs.ViewModelScale"), 0.6f,
	TEXT("Depth squash of the arms / held gun toward the camera (keeps them out of walls). 1 = none."));

namespace
{
	/** First person is the game (the missions too, zs.Raid.FirstPerson); the over-the-shoulder camera survives only as an option. */
	bool ZSWantsFirstPerson(bool bMission)
	{
		if (bMission && CVarRaidFirstPerson.GetValueOnGameThread() == 0)
		{
			return false;
		}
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
	// Down the sights: the ray from the eye behind them (the picture's middle is where the round goes).
	FVector Eye;
	if (WeaponComponent && WeaponComponent->GetSightAlpha() > 0.5f && WeaponComponent->GetSightEye(Eye))
	{
		return Eye;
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

FVector AZSPlayerCharacter::ViewModelDrawnLocation(const FVector& WorldPoint) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const UCameraComponent* Cam = FirstPersonCamera;
	if (!bFirstPerson || !Cam || !PC || !PC->PlayerCameraManager)
	{
		return WorldPoint;
	}
	const FMinimalViewInfo& POV = PC->PlayerCameraManager->GetCameraCacheView();
	const float S = Cam->bEnableFirstPersonScale ? FMath::Clamp(Cam->FirstPersonScale, 0.05f, 1.f) : 1.f;
	const float K = Cam->bEnableFirstPersonFieldOfView && Cam->FirstPersonFieldOfView > 1.f
		? FMath::Tan(FMath::DegreesToRadians(POV.FOV * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(Cam->FirstPersonFieldOfView * 0.5f)) : 1.f;
	const FTransform View(POV.Rotation, POV.Location);
	FVector L = View.InverseTransformPosition(WorldPoint) * S;
	L.Y *= K;
	L.Z *= K;
	return View.TransformPosition(L);
}

void AZSPlayerCharacter::BeginPlay()
{
	// (No decals on the body: see AZSRaidSoldier::BeginPlay. Again a moment later, for the uniform's parts.)
	{
		auto NoDecals = [](AActor* A)
		{
			TInlineComponentArray<UPrimitiveComponent*> Parts(A);
			for (UPrimitiveComponent* M : Parts)
			{
				if (M->bReceivesDecals) { M->SetReceivesDecals(false); }
			}
		};
		NoDecals(this);
		FTimerHandle NoDecalsLater;
		GetWorldTimerManager().SetTimer(NoDecalsLater, FTimerDelegate::CreateWeakLambda(this, [this, NoDecals]() { NoDecals(this); }), 1.5f, false);
	}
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
	if (bRaid) { AZSGrenade::Preload(); }
	if (bRaid)
	{
		JumpMaxCount = 1;
		if (UZSMovementComponent* RaidMove = GetZSMovement())
		{
			RaidMove->bSurvivalMoveset = true;
			RaidMove->bVaultThinWalls = true;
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
		// The campaign: the hero's fitted gear is armour over his health (the helmet and the chest rig).
		if (const AZSGameMode_Raid* WarMode = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); WarMode && WarMode->IsWar() && ZSWar::PlayerSide(this) == EZSWarSide::US)
		{
			if (const FZSWarState* WarNow = ZSWar::State(this))
			{
				HealthComponent->MaxArmor = ZSWarGear::ArmourOf(*WarNow);
				HealthComponent->StartingArmor = HealthComponent->MaxArmor;
			}
		}
		HealthComponent->RegenDelay = FMath::Max(CVarRaidRegenDelay.GetValueOnGameThread(), 0.f);
		HealthComponent->RegenRate = FMath::Max(CVarRaidRegenRate.GetValueOnGameThread(), 0.f);
		// (The clinic: the hero's implants on his health, armour and healing - after the regeneration is set, which NANITE
		// BLOOD scales.)
		if (const AZSGameMode_Raid* WarMode = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); WarMode && WarMode->IsWar() && ZSWar::PlayerSide(this) == EZSWarSide::US)
		{
			if (const FZSWarState* WarNow = ZSWar::State(this))
			{
				ZSWarMarket::ApplyToHealth(*WarNow, HealthComponent);
			}
		}
	}
	bFirstPerson = ZSWantsFirstPerson(bRaid);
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
	FZSCharacterLook Look = Profile->GetLook();
	const AZSGameMode_Raid* LookRaid = GetWorld() ? GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() : nullptr;
	if (LookRaid && LookRaid->IsWar())
	{
		// 1947: the soldier of his side at his tier, as he is (no survivor's clothes or bolt-on gear).
		const FZSWarState* War = ZSWar::State(this);
		Look = FZSCharacterLook();
		// (The campaign: on the US side you are the one hero, the commando base the market's gear is fitted to.)
		Look.Body = ZSWar::PlayerSide(this) == EZSWarSide::US ? ZSCharacterCatalog::WarHeroBody
			: ZSWar::BodyFor(ZSWar::PlayerSide(this), War ? FMath::Clamp<int32>(War->Tier, 1, ZSWar::MaxTier) : 1);
	}
	else if (const AZSGameMode_Seal* SealRaid = Cast<AZSGameMode_Seal>(LookRaid))
	{
		// Afghanistan: the outfit he chose, whole (his shadow, his body when he falls).
		Look = FZSCharacterLook();
		Look.Body = SealRaid->GetPlayerBody();
	}
	else if (LookRaid)
	{
		// The SEAL mission: the team issue, as at base, until OWN LOOK is picked (ZSBunkerMenus::WornLook; it adds no armor).
		Look = ZSBunkerMenus::WornLook(Look);
	}
	else if (AZSRaidTerrain::IsSealTheatre())
	{
		Look = FZSCharacterLook();      // (the menus: nobody sees him, and he is in his own kit all the same)
		Look.Body = ZSCharacterCatalog::KitBody;
	}
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("ZSBody="), Look.Body);   // tests: play as another body (nothing is saved)
#endif

	// Body: the survivor you play as, animated by the rifle set (code-driven, UZSPlayerBodyAnimInstance).
	const bool bSealKit = Look.Body == ZSCharacterCatalog::KitBody && AZSRaidTerrain::IsSealTheatre();
	const ZSSealKit::FKit SealKit = bSealKit ? ZSSealKit::Current(this) : ZSSealKit::FKit();
	USkeletalMesh* LookBody = bSealKit ? ZSSealKit::LeaderMesh(SealKit) : nullptr;
	if (!LookBody) { LookBody = ZSCharacterCatalog::LoadBody(Look.Body); }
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
	// The campaign: the hero's helmet and chest rig from the market, on his own bones.
	if (LookRaid && LookRaid->IsWar() && ZSWar::PlayerSide(this) == EZSWarSide::US)
	{
		if (const FZSWarState* WarNow = ZSWar::State(this))
		{
			ZSWarGear::Dress(this, GetMesh(), *WarNow, WarGear);
		}
	}
	if (bSealKit) { ZSSealKit::Dress(this, GetMesh(), SealKit, WarGear); }
	for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(bBodyHiddenForCamera); Part->bCastHiddenShadow = true; } }
	SyncWarGearHide();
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
	int32 ArmsIndex = ZSCharacterCatalog::ResolveArms(Look);
	int32 Tint = ZSCharacterCatalog::ResolveTint(Look);
	FLinearColor Cloth(0.f, 0.f, 0.f, 0.f);
	if (LookRaid && (LookRaid->IsWar() || AZSRaidTerrain::IsSealTheatre()))
	{
		// (1947: the hero's own sleeves in first person, zs.FP.Arms "arms tint". The SEAL raid: tan combat shirt.)
		TArray<FString> V;
		(LookRaid->IsWar() ? CVarFPArms : CVarSealFPArms).GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(V);
		if (V.Num() > 0) { ArmsIndex = FMath::Clamp(FCString::Atoi(*V[0]), 0, ZSCharacterCatalog::Arms().Num() - 1); }
		if (V.Num() > 1) { Tint = FMath::Clamp(FCString::Atoi(*V[1]), 0, ZSCharacterCatalog::Tints().Num() - 1); }
		if (V.Num() > 4 && Tint > 0) { Cloth = FLinearColor(FCString::Atof(*V[2]), FCString::Atof(*V[3]), FCString::Atof(*V[4]), 1.f); }
	}
	FLinearColor Glove(0.f, 0.f, 0.f, 0.f);
	if (bSealKit) { ZSSealKit::Arms(SealKit, ArmsIndex, Glove, Cloth); Cloth.A = 1.f; Tint = FMath::Max(1, Tint); }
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
	if (Cloth.A > 0.f)
	{
		for (USkinnedMeshComponent* Sleeves : { static_cast<USkinnedMeshComponent*>(FirstPersonArms.Get()), static_cast<USkinnedMeshComponent*>(AnimatedArms.Get()) })
		{
			for (int32 i = 0; Sleeves && i < Sleeves->GetNumMaterials(); ++i)
			{
				UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Sleeves->GetMaterial(i));
				if (!MID) { continue; }
				if (bSealKit && Sleeves->GetSkinnedAsset() && Sleeves->GetSkinnedAsset()->GetMaterials().IsValidIndex(i))
				{
					// (His own uniform's cloth on the sleeve, his gloves' colour on the hands.)
					if (Sleeves->GetSkinnedAsset()->GetMaterials()[i].MaterialSlotName.ToString().Contains(TEXT("Sleeve")))
					{
						if (UMaterialInstanceDynamic* Own = ZSSealKit::Sleeve(SealKit, MID, Sleeves)) { Sleeves->SetMaterial(i, Own); }
						else { MID->SetVectorParameterValue(TEXT("Tint A"), Cloth); }
					}
					else if (Glove.A > 0.f)
					{
						static const TCHAR* Each[] = { TEXT("Tint A"), TEXT("Tint B"), TEXT("Tint C"), TEXT("Tint D") };
						static const float Shade[] = { 1.f, 0.72f, 0.5f, 0.6f };
						for (int32 t = 0; t < 4; ++t) { MID->SetVectorParameterValue(Each[t], FLinearColor(Glove.R * Shade[t], Glove.G * Shade[t], Glove.B * Shade[t], 1.f)); }
					}
					continue;
				}
				MID->SetVectorParameterValue(TEXT("Tint A"), Cloth);
			}
		}
	}
	// Re-show the right arms for the held weapon (SetArmsMesh changes visibility).
	if (WeaponComponent && WeaponComponent->GetCurrentWeapon())
	{
		WeaponComponent->SetupArmsFor(WeaponComponent->GetCurrentWeapon());
	}
	else
	{
		FirstPersonArms->SetVisibility(false);
	}
	// (No decals on what was just put on: see BeginPlay.)
	TInlineComponentArray<UPrimitiveComponent*> WornParts(this);
	for (UPrimitiveComponent* M : WornParts)
	{
		if (M->bReceivesDecals) { M->SetReceivesDecals(false); }
	}
}

void AZSPlayerCharacter::UpdateBodyAnim()
{
	if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim())
	{
		const UZSMovementComponent* Move = GetZSMovement();
		FZSBodyAnimInput In;
		In.LocalVelocity = GetActorRotation().UnrotateVector(GetVelocity());
		// (Getting up from prone to his feet he is still crouched - the capsule rises once he is up - but the body
		// plays the get-up to standing.)
		In.bCrouched = bIsCrouched && !(Move && Move->IsProneMove() && !bProne && !bProneUpToCrouch);
		In.bFalling = Move && Move->IsFalling();
		In.bSliding = Move && Move->IsSliding();
		In.bSprinting = Move && Move->IsSprinting();
		In.bWallRunning = Move && Move->IsWallRunning();
		In.AimPitch = FRotator::NormalizeAxis(GetControlRotation().Pitch);
		In.AimAlpha = AimAlpha;
		In.bLowCover = Cover && Cover->IsLowCover() && !Cover->IsPoppedOut();
		In.bHighCover = Cover && Cover->IsHighCover();
		In.bMantling = Move && Move->IsMantling();
		In.bProne = bProne;
		In.DashCount = Move ? Move->GetDashCount() : 0;
		In.DashLocal = Move ? GetActorTransform().InverseTransformVectorNoScale(Move->GetDashDirection()) : FVector::ForwardVector;
		const float Yaw = GetActorRotation().Yaw;
		const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
		In.YawRate = Dt > KINDA_SMALL_NUMBER ? FMath::FindDeltaAngleDegrees(LastBodyYaw, Yaw) / Dt : 0.f;
		LastBodyYaw = Yaw;
		// Round 4, the weight: how the velocity is changing (the upper body leans into it), whether the stick is let go
		// (the stopping steps), how far the braking still carries him, cover, and the roll handing control back.
		{
			const FVector Vel(GetVelocity().X, GetVelocity().Y, 0.f);
			const FVector AccW = Dt > KINDA_SMALL_NUMBER ? (Vel - LastBodyVel) / Dt : FVector::ZeroVector;
			LastBodyVel = Vel;
			In.LocalAccel = GetActorRotation().UnrotateVector(AccW).GetClampedToMaxSize(5000.f);
			In.bNoMoveInput = Move && Move->GetCurrentAcceleration().IsNearlyZero() && Move->IsMovingOnGround();
			In.StopDistance = Move ? Move->PredictStopDistance() : 0.f;
			In.bInCover = Cover && Cover->IsInCover();
			In.bRollControlBack = Move && !Move->IsRollScripted();
		}
		// Round 5 (motion-r5): the mission's player gets the omni movement (warp, turn in place, starts, pivots); the
		// stick in his own frame.
		In.bPlayerMotion = bRaid;
		In.bUpright = bRaid && AZSRaidTerrain::IsSealTheatre();
		// (Round a corner of cover he is carried on a curve, not walked: the legs are given its speed so they step it.)
		if (Cover && Cover->IsTurningCorner())
		{
			In.LocalVelocity = GetActorRotation().UnrotateVector(Cover->GetCornerVelocity());
		}
		if (Move)
		{
			// (This frame's stick where there is one - the movement's own acceleration is last frame's, and a reversal at a
			// jog had braked under the pivot's speed by the time the legs heard of it.)
			const FVector Pending = GetPendingMovementInputVector();
			const FVector Stick = Pending.SizeSquared2D() > 0.0001f ? Pending * 1000.f : Move->GetCurrentAcceleration();
			In.LocalStick = Stick.SizeSquared2D() > 1.f ? GetActorRotation().UnrotateVector(FVector(Stick.X, Stick.Y, 0.f).GetSafeNormal()) : FVector::ZeroVector;
		}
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

bool AZSPlayerCharacter::PickConfirmShot(const FVector& Target)
{
	// The body (or the ledger) on the floor, One standing over it: a camera 2.6 m off at a little over head height,
	// looking down across the two of them - from a three-quarter angle on his side, or whichever way the room has
	// space for. Picked once, so it holds still.
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSConfirmShot), false, this);
	float FloorZ = Target.Z - 60.f;
	FHitResult Down;
	// (The floor itself, by object type: by channel the ray stopped on the Broker's own ragdoll, or on a partner standing
	// over him, and the shot was framed on the air above.)
	if (World->LineTraceSingleByObjectType(Down, Target + FVector(0.f, 0.f, 20.f), Target - FVector(0.f, 0.f, 300.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
	{
		FloorZ = Down.ImpactPoint.Z;
	}
	// (+60 from the real floor: the shots were framed with the ray stopping on the body, about 25 cm up.)
	const FVector Body(Target.X, Target.Y, FloorZ + 60.f);
	const FVector Chest = GetActorLocation() + FVector(0.f, 0.f, 40.f);
	// (Between the two: nearer the body, with One standing on it, his hood was cut off by the top of the frame; with One
	// a step or two away, halfway up left the body on the floor under the bottom bar - lower then.)
	// (Low, from beyond the body, looking past it at One: the body across the foreground, One standing over it behind.
	// From the side and above, a review could not find the Broker in the picture - his legs at the bottom edge, the
	// middle of the frame bare floor - and took a partner for One.)
	FVector D0 = (GetActorLocation() - Body).GetSafeNormal2D();
	if (D0.IsNearlyZero())
	{
		D0 = GetActorForwardVector().GetSafeNormal2D();
	}
	// (Knee height and level, the body lay under the bottom bar: a little higher, looking a little down.)
	// (0.3: at 0.4, from a step further off, a review found the body under the bottom bar.)
	const FVector Look = FMath::Lerp(Body, Chest, 0.3f);
	// (Three-quarter first, either side; straight across; then wider, as the room allows.)
	static const float Angles[] = { 155.f, -155.f, 180.f, 130.f, -130.f, 105.f, -105.f, 80.f, -80.f };
	float BestRoom = -1.f;
	FVector BestPos = FVector::ZeroVector;
	for (const float A : Angles)
	{
		const FVector Dir = D0.RotateAngleAxis(A, FVector::UpVector);
		const FVector Want = Body + Dir * 320.f + FVector(0.f, 0.f, 115.f);
		const float WantDist = FVector::Dist(Look, Want);
		FHitResult Hit;
		const bool bHit = World->SweepSingleByChannel(Hit, Look, Want, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(18.f), Q);
		const float RawRoom = bHit ? Hit.Distance - 25.f : WantDist;
		// (Room to stand back is not enough: with the Broker fallen near a corner the camera stood back into it and
		// looked at a wall, the body out of sight below. Each angle has to see the body - a ray that stops on the body
		// itself counts - and is marked down if it cannot see One's head.)
		const FVector CamAt = Look + (Want - Look).GetSafeNormal() * FMath::Clamp(RawRoom, 0.f, WantDist);
		FHitResult Seen;
		// (A ray stopping on anyone - the body's own legs, laid toward the camera, or a partner who is hidden for the shot -
		// counts as seen: with only 90 cm round the hips allowed, the best angle was thrown out for the Broker's own feet.)
		const bool bBodySeen = !World->LineTraceSingleByChannel(Seen, CamAt, Body + FVector(0.f, 0.f, 5.f), ECC_Visibility, Q)
			|| FVector::Dist(Seen.ImpactPoint, Body) < 140.f || Cast<APawn>(Seen.GetActor()) != nullptr;
		const bool bOneSeen = !World->LineTraceSingleByChannel(Seen, CamAt, GetActorLocation() + FVector(0.f, 0.f, 60.f), ECC_Visibility, Q);
		const float Room = RawRoom - (bBodySeen ? 0.f : 1000.f) - (bOneSeen ? 0.f : 150.f);
		if (Room > BestRoom + 40.f)   // (an earlier, better angle wins unless a later one has clearly more room)
		{
			BestRoom = Room;
			BestPos = CamAt;
		}
		if (Room >= WantDist - 1.f)
		{
			break;   // (the full distance, at a good angle, both in sight: take it)
		}
	}
	if (BestRoom < 110.f)
	{
		return false;   // (nowhere to stand back: the shoulder camera's own pull-back will do)
	}
	ConfirmShotPos = BestPos;
	ConfirmShotRot = (Look - BestPos).Rotation();
	ConfirmBodyAt = Body;
	UE_LOG(LogZS, Log, TEXT("Confirm shot: %.0f cm off, looking down %.0f degrees."), FVector::Dist(BestPos, Look), -ConfirmShotRot.Pitch);
	return true;
}

void AZSPlayerCharacter::UpdateFacing(float DeltaSeconds)
{
	const UZSMovementComponent* Move = GetZSMovement();
	const UWorld* World = GetWorld();
	// (Not once he is down: death leaves cover, which asked the body to turn to the camera - it swung round as it fell.)
	if (!Controller || !Move || !World || (HealthComponent && HealthComponent->IsDead()))
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const UZSWeaponComponent* WC = WeaponComponent;
	const bool bHasGun = WC && WC->GetCurrentWeapon();
	// Round 5 (motion-r5), tests: zs.Dev.Stick holds the stick as the move keys would (from the camera).
	{
		static bool bDevStickHeld = false;
		// (Split again only when the string changes.)
		static FString DevStickLast = TEXT("?");
		static TArray<FString> Parts;
		const FString DevStickNow = CVarDevStick.GetValueOnGameThread();
		if (!DevStickNow.Equals(DevStickLast, ESearchCase::CaseSensitive))
		{
			DevStickLast = DevStickNow;
			Parts.Reset();
			DevStickNow.Replace(TEXT(","), TEXT(" ")).ParseIntoArrayWS(Parts);
		}
		const FVector2D Dev(Parts.Num() > 0 ? FMath::Clamp(FCString::Atof(*Parts[0]), -1.f, 1.f) : 0.f, Parts.Num() > 1 ? FMath::Clamp(FCString::Atof(*Parts[1]), -1.f, 1.f) : 0.f);
		if (!Dev.IsNearlyZero() && Controller && !(Cover && Cover->IsVaulting()))
		{
			bDevStickHeld = true;
			LastMoveInput = Dev;
			const FRotationMatrix YawMatrix(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
			if (Cover && Cover->IsInCover())
			{
				Cover->HandleMoveInput(YawMatrix.GetUnitAxis(EAxis::X) * Dev.Y + YawMatrix.GetUnitAxis(EAxis::Y) * Dev.X);   // (along the wall, as the keys do in cover)
			}
			else
			{
				AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Dev.Y);
				AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Dev.X);
			}
		}
		else if (bDevStickHeld)
		{
			bDevStickHeld = false;
			LastMoveInput = FVector2D::ZeroVector;
		}
	}
	// Round 5: the walk while aiming slower again (zs.Move.AimWalk) - the mission's player.
	if (bRaid)
	{
		if (UZSMovementComponent* AimMove = GetZSMovement())
		{
			const bool bSights = bHasGun && WC->IsADSHeld();
			AimWalkEase = FMath::FInterpConstantTo(AimWalkEase, bSights ? 1.f : 0.f, DeltaSeconds, 4.f);
			AimMove->SetAimMoveScale(FMath::Lerp(1.f, FMath::Clamp(CVarMoveAimWalk.GetValueOnGameThread(), 0.4f, 1.f), AimWalkEase));
		}
	}
	// (Rolling, the body keeps the heading it rolled from: the roll is played to the side or back, as the dash went.)
	const UZSPlayerBodyAnimInstance* RollBody = GetBodyAnim();
	const bool bRolling = RollBody && RollBody->IsRolling();
	const bool bMovementOwnsYaw = !bRolling && (Move->IsSprinting() || Move->IsSliding() || Move->IsWallRunning() || Move->IsMantling() || Move->IsDashing() ||
		(Cover && Cover->IsVaulting()));
	const bool bCoverRelaxed = Cover && Cover->IsInCover() && !Cover->IsPoppedOut() && !Cover->IsBlindFiring();
	const bool bWantsAim = bHasGun && !bMovementOwnsYaw && !bRolling && !bCoverRelaxed &&
		(WC->IsADSHeld() || WC->IsTriggerHeld() || Now < AimHoldUntil || WC->GetWeaponState() == EZSWeaponState::Melee);
	AimAlpha = FMath::FInterpTo(AimAlpha, bWantsAim ? 1.f : 0.f, DeltaSeconds, bWantsAim ? 14.f : 5.f);

	const float ControlYaw = GetControlRotation().Yaw;
	const float ActorYaw = GetActorRotation().Yaw;
	float TargetYaw = ActorYaw;
	float Speed = 10.f;
	const FVector Vel2D(GetVelocity().X, GetVelocity().Y, 0.f);
	const bool bInCoverNow = Cover && Cover->IsInCover();
	if (bRaid && bWasInCover && !bInCoverNow)
	{
		bTurnToLook = true;   // (back to the wall, he left it still facing the camera and stopped turning at 110 degrees, his head wrung round)
	}
	bWasInCover = bInCoverNow;
	// (Round 4: the turn into cover, and round again out of it, comes up to speed over zs.Cover.TurnEase.)
	if (bInCoverNow != bCoverTurnWas)
	{
		bCoverTurnWas = bInCoverNow;
		CoverTurnEase = 0.f;
	}
	const float EaseTime = CVarCoverTurnEase.GetValueOnGameThread();
	CoverTurnEase = EaseTime > 0.01f ? FMath::Min(1.f, CoverTurnEase + DeltaSeconds / EaseTime) : 1.f;
	const float CoverTurnScale = 0.2f + 0.8f * CoverTurnEase * CoverTurnEase * (3.f - 2.f * CoverTurnEase);
	float TurnMin = 60.f;
	if (bInCoverNow || bWantsAim || bMovementOwnsYaw || !LastMoveInput.IsNearlyZero())
	{
		bTurnToLook = false;
	}
	if (bRolling)
	{
		TargetYaw = ActorYaw;
	}
	else if (Cover && Cover->IsInCover() && !bWantsAim)
	{
		TargetYaw = Cover->GetFacingYaw();
		static IConsoleVariable* TurnVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Cover.TurnSpeed"));
		Speed = TurnVar ? FMath::Clamp(TurnVar->GetFloat(), 2.f, 30.f) : 8.f;
		Speed *= CoverTurnScale;
		TurnMin *= CoverTurnScale;
	}
	else if (bWantsAim)
	{
		TargetYaw = ControlYaw;
		Speed = 24.f;
		if (bRaid)
		{
			Speed = FMath::Clamp(CVarMoveAimTurn.GetValueOnGameThread(), 4.f, 40.f);
		}
	}
	else if (bMovementOwnsYaw && Vel2D.SizeSquared() > 40.f * 40.f)
	{
		TargetYaw = Vel2D.Rotation().Yaw;
		Speed = 14.f;
		if (bRaid)
		{
			// (Round 4: a sprint swings round a little slower too - zs.Move.FaceTurn, a third quicker than the jog.)
			TArray<FString> Turn;
			CVarMoveFaceTurn.GetValueOnGameThread().ParseIntoArrayWS(Turn);
			Speed = Turn.Num() > 0 ? FMath::Clamp(FCString::Atof(*Turn[0]) * 1.3f, 2.f, 30.f) : 14.f;
			TurnMin = Turn.Num() > 1 ? FMath::Clamp(FCString::Atof(*Turn[1]), 0.f, 360.f) : 60.f;
		}
	}
	else if (!LastMoveInput.IsNearlyZero())
	{
		// Turn toward the stick (not the velocity) so a sprint starts at once in any direction.
		TargetYaw = GetWorldMoveInput().Rotation().Yaw;
		Speed = 11.f;
		if (bRaid)
		{
			// (Round 4, the weight: he turns into the new way over a beat, his legs stepping round under him - zs.Move.FaceTurn.)
			TArray<FString> Turn;
			CVarMoveFaceTurn.GetValueOnGameThread().ParseIntoArrayWS(Turn);
			Speed = Turn.Num() > 0 ? FMath::Clamp(FCString::Atof(*Turn[0]), 2.f, 30.f) : 11.f;
			TurnMin = Turn.Num() > 1 ? FMath::Clamp(FCString::Atof(*Turn[1]), 0.f, 360.f) : 60.f;
		}
	}
	else if (bTurnToLook || FMath::Abs(FMath::FindDeltaAngleDegrees(ActorYaw, ControlYaw)) > 110.f)
	{
		// Standing still and the camera swung round behind: turn to face where we're looking. (The mission: all the way
		// round, not only back inside 110 degrees, where the head was left twisted over the shoulder.)
		TargetYaw = ControlYaw;
		Speed = 5.f;
		if (bRaid)
		{
			// (Round 5: a little slower, the feet stepping round with the body - zs.Move.LookTurn.)
			static FString LookLast = TEXT("?");
			static TArray<FString> Look;
			const FString LookNow = CVarMoveLookTurn.GetValueOnGameThread();
			if (!LookNow.Equals(LookLast, ESearchCase::CaseSensitive))
			{
				LookLast = LookNow;
				Look.Reset();
				LookNow.ParseIntoArrayWS(Look);
			}
			Speed = Look.Num() > 0 ? FMath::Clamp(FCString::Atof(*Look[0]), 1.f, 20.f) : 5.f;
			TurnMin = Look.Num() > 1 ? FMath::Clamp(FCString::Atof(*Look[1]), 0.f, 360.f) : 60.f;
		}
		Speed *= CoverTurnScale;
		TurnMin *= CoverTurnScale;
		bTurnToLook = bRaid && FMath::Abs(FMath::FindDeltaAngleDegrees(ActorYaw, ControlYaw)) > 20.f;
	}
	const float NewYaw = FMath::FixedTurn(ActorYaw, TargetYaw, FMath::Abs(FMath::FindDeltaAngleDegrees(ActorYaw, TargetYaw)) * FMath::Min(1.f, Speed * DeltaSeconds) + TurnMin * DeltaSeconds);
	SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

void AZSPlayerCharacter::ApplyViewMode()
{
	bFirstPerson = ZSWantsFirstPerson(bRaid);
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
	SyncWarGearHide();
	if (BodyGloves) { BodyGloves->SetOwnerNoSee(true); BodyGloves->bCastHiddenShadow = true; }
}

void AZSPlayerCharacter::SyncWarGearHide()
{
	for (int32 i = 0; i < WarGear.Num(); ++i)
	{
		if (USkeletalMeshComponent* G = WarGear[i])
		{
			// (0 the helmet: hidden with the head on the sights; 1 the chest rig: with the body.)
			// (The operator's kit: the first six are all on his head.)
			G->SetOwnerNoSee(bBodyHiddenForCamera || (i <= (WarGear.Num() > 2 ? 6 : 0) && bHeadHiddenForSights));
			G->bCastHiddenShadow = true;
		}
	}
}

void AZSPlayerCharacter::ShowScopeHidden()
{
	for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FScopeWas>& Was : ScopeHidden)
	{
		if (UPrimitiveComponent* P = Was.Key.Get())
		{
			P->SetOwnerNoSee(Was.Value.bNoSee);
			P->SetCastHiddenShadow(Was.Value.bHiddenShadow);
		}
	}
	const bool bHadAny = ScopeHidden.Num() > 0;
	ScopeHidden.Reset();
	ScopeGun.Reset();
	// The body, the gloves and the gear follow the camera's own hides, which may have changed while the scope was up:
	// what was saved was right for then, not now.
	if (bHadAny)
	{
		if (USkeletalMeshComponent* M = GetMesh()) { M->SetOwnerNoSee(bBodyHiddenForCamera); }
		if (BodyGloves) { BodyGloves->SetOwnerNoSee(bBodyHiddenForCamera); }
		for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(bBodyHiddenForCamera || bHeadHiddenForSights); } }
		SyncWarGearHide();
	}
}

void AZSPlayerCharacter::UpdateScopeHide(UZSWeaponComponent* WC)
{
	// A scope (one of the 1947 guns, whose sight is a solid lump - the HUD draws the glass): nothing of you or the gun in
	// the picture (the support hand filled a third of it, the barrel's glow strip glared under the reticle). Shadows stay.
	AZSWeaponBase* SightGun = WC ? WC->GetCurrentWeapon() : nullptr;
	const bool bThrough = SightGun && SightGun->Stats.OpticPower > 0.f && !SightGun->Stats.bSightScope && ZSScopeIsView() && UZSWeaponComponent::ScopeThrough(WC->GetSightAlpha()) > 0.01f;
	const bool bScopeClear = bThrough || (SightGun && SightGun->Stats.bSightScope && WC->GetSightAlpha() > 0.8f && !bScopedFP);
	// Out of the scope, or another gun in hand: everything put back first (a new gun is a new picture).
	if (ScopeHidden.Num() > 0 && (!bScopeClear || ScopeGun.Get() != SightGun))
	{
		ShowScopeHidden();
	}
	if (bScopeClear && ScopeHidden.Num() == 0)
	{
		ScopeGun = SightGun;
		TInlineComponentArray<UPrimitiveComponent*> Prims(this);
		TInlineComponentArray<UPrimitiveComponent*> GunPrims(SightGun);
		Prims.Append(GunPrims);
		for (UPrimitiveComponent* P : Prims)
		{
			if (P && P != GetCapsuleComponent() && P->IsVisible())
			{
				ScopeHidden.Add(P, FScopeWas{ P->bOwnerNoSee != 0, P->bCastHiddenShadow != 0 });
				P->SetCastHiddenShadow(true);
				P->SetOwnerNoSee(true);
			}
		}
	}
}

void AZSPlayerCharacter::FadeThinOccluders()
{
	const bool bOn = CVarRaidThinFade.GetValueOnGameThread() != 0 && IsRaid() && FirstPersonCamera && IsLocallyControlled();
	TSet<UPrimitiveComponent*> Now;
	if (bOn)
	{
		const FVector From = FirstPersonCamera->GetComponentLocation();
		const FVector Targets[] = { GetMesh()->GetSocketLocation(TEXT("head")), GetActorLocation(), GetActorLocation() + FVector(0.f, 0.f, 30.f) };
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSThinFade), false, this);
		for (const FVector& To : Targets)
		{
			TArray<FHitResult> Hits;
			GetWorld()->SweepMultiByChannel(Hits, From, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.f), Q);
			for (const FHitResult& H : Hits)
			{
				UPrimitiveComponent* C = H.GetComponent();
				if (!C || Cast<APawn>(H.GetActor()) || C->IsSimulatingPhysics())
				{
					continue;
				}
				// (Thin: under 40 cm across in both directions on the ground, and taller than it is wide - a post, not a crate.)
				const FVector E = C->Bounds.BoxExtent;
				if (E.X < 40.f && E.Y < 40.f && E.Z > 2.f * FMath::Max(E.X, E.Y))
				{
					Now.Add(C);
				}
			}
		}
	}
	for (int32 i = ThinHidden.Num() - 1; i >= 0; --i)
	{
		UPrimitiveComponent* C = ThinHidden[i].Get();
		if (!C || !Now.Contains(C))
		{
			if (C)
			{
				C->SetHiddenInGame(false);
			}
			ThinHidden.RemoveAt(i);
		}
	}
	for (UPrimitiveComponent* C : Now)
	{
		if (!C->bHiddenInGame)
		{
			C->bCastHiddenShadow = true;   // (its shadow stays on the street)
			C->SetHiddenInGame(true);
			ThinHidden.Add(C);
		}
	}
}

static TAutoConsoleVariable<float> CVarZSRollCamBack(TEXT("zs.Roll.CamBack"), 75.f,
	TEXT("Third person: how far the camera stands back during a dodge roll (cm; a slide takes 60%), so the whole body stays in the frame."));

void AZSPlayerCharacter::UpdateCameraRig(float DeltaSeconds)
{
	const UZSMovementComponent* Move = GetZSMovement();
	const UZSWeaponComponent* WC = WeaponComponent;
	const AZSWeaponBase* W = WC ? WC->GetCurrentWeapon() : nullptr;
	const float Ads = WC ? WC->GetADSAlpha() : 0.f;
	const float AdsEase = Ads * Ads * (3.f - 2.f * Ads);
	RigSprint = FMath::FInterpTo(RigSprint, Move && Move->IsSprinting() ? 1.f : 0.f, DeltaSeconds, 5.f);
	{
		const float CoverWant = Cover && Cover->IsInCover() && Ads < 0.3f ? 1.f : 0.f;
		const float CoverTime = bRaid ? CVarRaidCoverCamTime.GetValueOnGameThread() : 0.f;
		if (CoverTime > 0.02f)
		{
			// (Round 4: on a critically damped spring - it starts gently and settles without a tail, no jump on the first frame.)
			const float Step = CoverTime * 0.2f;   // (below half the smoothing time, where the spring holds; a long frame in steps)
			for (float Left = FMath::Min(DeltaSeconds, 0.5f); Left > KINDA_SMALL_NUMBER; Left -= Step)
			{
				FMath::CriticallyDampedSmoothing(RigCover, RigCoverVel, CoverWant, 0.f, FMath::Min(Left, Step), CoverTime * 0.5f);
			}
			RigCover = FMath::Clamp(RigCover, 0.f, 1.f);
		}
		else
		{
			RigCover = FMath::FInterpTo(RigCover, CoverWant, DeltaSeconds, 5.f);
			RigCoverVel = 0.f;
		}
	}
	// In cover the camera takes the shoulder on the side you are working: stepping out round a left edge, or looking left
	// along the wall, it goes over the left shoulder - a right-handed man still sees what he aims at on the left. It turns
	// only when that side changes, so a swap of your own holds until then.
	if (Cover && Cover->IsInCover() && !bFirstPerson && CVarCoverAutoShoulder.GetValueOnGameThread() != 0)
	{
		const FVector Into = -Cover->GetWallNormal();
		const FVector WallRight = FVector::CrossProduct(FVector::UpVector, Into).GetSafeNormal2D();
		const FVector Look = Controller ? Controller->GetControlRotation().Vector().GetSafeNormal2D() : GetActorForwardVector();
		const float LookSide = FVector::DotProduct(Look, WallRight);
		int32 Side = CoverShoulderSide;
		if (Cover->IsAtEdge() && ((WC && WC->IsADSHeld()) || Cover->IsPoppedOut()))
		{
			Side = Cover->GetEdgeSide() > 0.f ? 1 : -1;   // (stepping out round an edge: that edge's side)
		}
		else if (LookSide < -0.3f)
		{
			Side = -1;
		}
		else if (LookSide > 0.3f)
		{
			Side = 1;
		}
		else if (CoverShoulderSide == 0)
		{
			Side = Cover->GetFaceSide() > 0.f ? 1 : -1;
		}
		if (Side != CoverShoulderSide)
		{
			CoverShoulderSide = Side;
			bRightShoulder = Side > 0;
		}
	}
	else
	{
		if (CoverShoulderSide < 0 && !bLeanLeftHeld)
		{
			bRightShoulder = true;   // (out of cover the camera goes back to the right shoulder it was taken from)
		}
		CoverShoulderSide = 0;
	}
	ShoulderSide = FMath::FInterpTo(ShoulderSide, bRightShoulder ? 1.f : -1.f, DeltaSeconds, 9.f);

	float Arm = ArmLength;
	FVector Offset = ShoulderOffset;
	if (bRaid)
	{
		// Very close: the head and shoulder fill the near side of the frame; aiming pushes in over the shoulder.
		const float Dist = FMath::Clamp(CVarRaidCamDist.GetValueOnGameThread(), 40.f, 400.f);
		const FVector Hip(0.f, CVarRaidCamSide.GetValueOnGameThread(), CVarRaidCamUp.GetValueOnGameThread());
		Arm = FMath::Lerp(Dist, Dist * FMath::Clamp(CVarRaidCamSprintArm.GetValueOnGameThread(), 0.6f, 1.4f), RigSprint);
		Offset = FMath::Lerp(Hip, FVector(0.f, Hip.Y * 0.82f, Hip.Z - 8.f), RigSprint);
		// In cover the camera stands off (as a cover shooter's does): the whole upper body pressed to the wall in the
		// frame, the wall running away beside it, the open side ahead.
		const float CoverPull = FMath::Clamp(CVarRaidCoverCamPull.GetValueOnGameThread(), 1.f, 3.f);
		Arm = FMath::Lerp(Arm, Dist * CoverPull, RigCover);
		Offset = FMath::Lerp(Offset, FVector(0.f, Hip.Y + 24.f, Hip.Z + 6.f), RigCover);
		// Rolling or sliding he is half his height and fills the bottom of the frame from a shoulder this close (the
		// review saw only boots at the lens, then the top of his head): the camera stands back as well as dropping.
		{
			const UZSPlayerBodyAnimInstance* BodyA = GetBodyAnim();
			const UZSMovementComponent* MoveA = GetZSMovement();
			// (Round 4: by the roll pose's weight, so it lets go as he gets up, not before.)
			const float PullWant = FMath::Max(BodyA ? BodyA->GetRollWeight() : 0.f, (MoveA && MoveA->IsSliding()) ? 0.6f : 0.f);
			LowMovePull = FMath::FInterpTo(LowMovePull, PullWant, DeltaSeconds, PullWant > LowMovePull ? 7.f : 2.5f);
			Arm += FMath::Clamp(CVarZSRollCamBack.GetValueOnGameThread(), 0.f, 150.f) * LowMovePull;
		}
		Arm = FMath::Lerp(Arm, FMath::Clamp(CVarRaidCamAimDist.GetValueOnGameThread(), 20.f, 400.f), AdsEase);
		Offset = FMath::Lerp(Offset, FVector(0.f, CVarRaidCamAimSide.GetValueOnGameThread(), CVarRaidCamAimUp.GetValueOnGameThread()), AdsEase);
		FirstPersonCamera->BaseFOVOffset = CVarRaidCamFOV.GetValueOnGameThread();
		// (Round 4: the camera follows the body - zs.Raid.CamLag - and holds closer to it while aiming.)
		{
			TArray<FString> Lag;
			CVarRaidCamLag.GetValueOnGameThread().ParseIntoArrayWS(Lag);
			const float LagMove = Lag.Num() > 0 ? FMath::Clamp(FCString::Atof(*Lag[0]), 2.f, 60.f) : 22.f;
			const float LagAim = Lag.Num() > 2 ? FMath::Clamp(FCString::Atof(*Lag[2]), 2.f, 60.f) : LagMove;
			ShoulderBoom->CameraLagSpeed = FMath::Lerp(LagMove, LagAim, AdsEase);
			ShoulderBoom->CameraLagMaxDistance = Lag.Num() > 1 ? FMath::Clamp(FCString::Atof(*Lag[1]), 0.f, 150.f) : 60.f;
		}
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
	if (bRaid)
	{
		// The confirm over the Broker: the camera eases back and up and looks down on One and the body (rather than
		// the floor in front of his boots), held while the bar fills.
		const AZSGameState_Raid* RaidGS = GetWorld()->GetGameState<AZSGameState_Raid>();
		// (Only while the hold is filling, and never while he aims or fires: walking off, the bar drains for most of a
		// second, and the camera kept dragging his view - and his walk - back to the body; a guard showing up in the room
		// had One's aim pulled down to the floor.)
		const float Progress = RaidGS ? RaidGS->ConfirmProgress : 0.f;
		const bool bFilling = Progress > ConfirmProgressSeen + 0.0001f;
		ConfirmProgressSeen = Progress;
		const UZSWeaponComponent* MyWeapon = GetWeaponComponent();
		const bool bShooting = AimAlpha > 0.3f || (MyWeapon && (MyWeapon->IsADSHeld() || MyWeapon->IsTriggerHeld()));
		const bool bConfirming = RaidGS && RaidGS->Phase == EZSRaidPhase::Confirm && Progress > 0.02f && bFilling && !bShooting   // (the Broker, then his ledger)
			&& CVarRaidConfirmCam.GetValueOnGameThread() != 0;
		ConfirmCam = FMath::FInterpTo(ConfirmCam, bConfirming ? 1.f : 0.f, DeltaSeconds, bConfirming ? 3.f : 4.f);
		// 1947: setting a charge on a flak gun - the camera comes up over his head and in toward the middle, looking down
		// at his hands: at the shoulder it sat against the gun's shield, a wall of steel over a third of the screen.
		const bool bCharging = RaidGS && RaidGS->bWarSettingCharge && Progress > 0.02f && bFilling && !bShooting
			&& CVarRaidChargeCam.GetValueOnGameThread() != 0;
		ChargeCam = FMath::FInterpTo(ChargeCam, bCharging ? 1.f : 0.f, DeltaSeconds, bCharging ? 3.f : 4.f);
		if (ChargeCam > 0.001f)
		{
			const float E = FMath::InterpEaseInOut(0.f, 1.f, ChargeCam, 2.f);
			Arm = FMath::Lerp(Arm, 175.f, E);
			Offset = FMath::Lerp(Offset, FVector(0.f, 18.f, 105.f), E);
		}
		if (ConfirmCam > 0.001f)
		{
			const float E = FMath::InterpEaseInOut(0.f, 1.f, ConfirmCam, 2.f);
			Arm = FMath::Lerp(Arm, 210.f, E);
			Offset = FMath::Lerp(Offset, FVector(0.f, 70.f, 70.f), E);
			// (A set shot of the body with One over it, rather than the shoulder camera pulled back: in a small room the
			// arm folded against the wall and a review saw plaster and the top of his hood, with the body out of frame.)
			if (!bConfirmShotTried && bConfirming && RaidGS->bObjectivePoint)
			{
				bConfirmShotTried = true;
				bConfirmShot = PickConfirmShot(RaidGS->ObjectivePoint);
			}
			FirstPersonCamera->SetShotOverride(ConfirmShotPos, ConfirmShotRot, bConfirmShot ? E : 0.f);
			if (bConfirmShot)
			{
				// (A weak fill from the camera's side: in the dark room the Broker was a black shape with no face.)
				if (!ConfirmFill)
				{
					ConfirmFill = NewObject<UPointLightComponent>(this, TEXT("ConfirmFill"));
					ConfirmFill->SetupAttachment(GetRootComponent());
					ConfirmFill->SetUsingAbsoluteLocation(true);
					ConfirmFill->SetIntensityUnits(ELightUnits::Candelas);
					ConfirmFill->SetAttenuationRadius(500.f);
					ConfirmFill->SetSourceRadius(30.f);
					ConfirmFill->SetSoftSourceRadius(60.f);
					ConfirmFill->SetLightColor(FLinearColor(1.f, 0.9f, 0.78f));
					ConfirmFill->SetCastShadows(false);
					ConfirmFill->SetSpecularScale(0.3f);
					ConfirmFill->SetVolumetricScatteringIntensity(0.f);
					ConfirmFill->RegisterComponent();
				}
				// (Low beside the body on the camera's side, and weak: from by the lens at 5 cd it lit One's grey cloth
				// white and still left the body under him dark; 1.6 there still paled him - the room's own bulb is 7.)
				ConfirmFill->SetWorldLocation(ConfirmBodyAt + (ConfirmShotPos - ConfirmBodyAt).GetSafeNormal2D() * 110.f + FVector(0.f, 0.f, 30.f));
				ConfirmFill->SetAttenuationRadius(170.f);
				ConfirmFill->SetIntensity(0.45f * E);
				ConfirmFill->SetVisibility(true);
				// (Standing on the body, One hid it from any angle: he steps back off it - not while the stick is in use.)
				// (Last frame's input is this push itself: taken as the stick, it stepped every other frame and stuttered.)
				const bool bStick = !(GetLastMovementInputVector() - ConfirmStepPush).IsNearlyZero(0.05f);
				ConfirmStepPush = FVector::ZeroVector;
				if (bConfirming && RaidGS->bObjectivePoint && !bStick)
				{
					FVector Away = GetActorLocation() - RaidGS->ObjectivePoint;
					Away.Z = 0.f;
					const float Off = Away.Size();
					if (Off < 90.f)
					{
						// (Right on top of it, away from the set shot's camera - his own back could be toward it.)
						const FVector FromCam = (ConfirmBodyAt - ConfirmShotPos).GetSafeNormal2D();
						ConfirmStepPush = (Off > 5.f ? Away / Off : (FromCam.IsNearlyZero() ? -GetActorForwardVector() : FromCam)) * 0.5f;
						AddMovementInput(ConfirmStepPush.GetSafeNormal(), 0.5f);
					}
				}
			}
			if (Controller && bConfirming)
			{
				const FRotator R = Controller->GetControlRotation();
				if (ConfirmPitchBefore < -99.f)
				{
					ConfirmPitchBefore = FRotator::NormalizeAxis(R.Pitch);
				}
				// (And toward the body, or the ledger: facing a wall, the shot was a full frame of plaster with the body
				// behind him.)
				float Yaw = R.Yaw;
				const FVector ToBody = RaidGS->ObjectivePoint - GetActorLocation();
				if (RaidGS->bObjectivePoint && ToBody.Size2D() > 40.f)
				{
					Yaw = FMath::FInterpTo(R.Yaw, R.Yaw + FMath::FindDeltaAngleDegrees(R.Yaw, ToBody.Rotation().Yaw), DeltaSeconds, 2.f);
				}
				Controller->SetControlRotation(FRotator(FMath::FInterpTo(FRotator::NormalizeAxis(R.Pitch), -36.f, DeltaSeconds, 2.5f), Yaw, 0.f));
			}
			else if (Controller && ConfirmPitchBefore > -99.f && ConfirmCam > 0.05f)
			{
				// (Letting go: the view comes back up to where it was, near level - it was left looking at the floor for
				// the walk out.)
				const FRotator R = Controller->GetControlRotation();
				const float Back = FMath::Clamp(ConfirmPitchBefore, -12.f, 8.f);
				Controller->SetControlRotation(FRotator(FMath::FInterpTo(FRotator::NormalizeAxis(R.Pitch), Back, DeltaSeconds, 4.f), R.Yaw, 0.f));
			}
		}
		if (ConfirmCam <= 0.05f && !bConfirming)
		{
			ConfirmPitchBefore = -100.f;
		}
		if (ConfirmCam <= 0.001f && (bConfirmShot || bConfirmShotTried))
		{
			if (ConfirmFill)
			{
				ConfirmFill->SetVisibility(false);
			}
			bConfirmShot = false;
			bConfirmShotTried = false;
			FirstPersonCamera->SetShotOverride(ConfirmShotPos, ConfirmShotRot, 0.f);
		}
	}
	// Prone: the eye height brings the camera down to the ground with him; the arm stands off a little further, so the
	// view runs out over his back and the rifle rather than into the back of his helmet.
	{
		const UZSPlayerBodyAnimInstance* Body = GetBodyAnim();
		ProneCam = FMath::FInterpTo(ProneCam, Body ? Body->GetProneAlpha() : 0.f, DeltaSeconds, 5.f);
		if (ProneCam > 0.001f && !bScopedFP)
		{
			const float E = FMath::InterpEaseInOut(0.f, 1.f, ProneCam, 2.f) * (1.f - AdsEase * 0.6f);
			// (Higher and further out over the shoulder than first made: at 4 cm up, crawling, the camera sat behind his
			// boots with his spread legs filling the frame - b5_prone_05.)
			Arm += 45.f * E;
			Offset.Z += 26.f * E;
			Offset.Y += 12.f * E;
		}
	}
	Offset.Y *= ShoulderSide;
	if (bRaid && HealthComponent && HealthComponent->IsDead())
	{
		// Down: the camera lifts away and looks down on him, turning slowly, before the debrief comes up.
		DeathCam = FMath::FInterpConstantTo(DeathCam, 1.f, DeltaSeconds, 0.45f);
		const float E = FMath::InterpEaseInOut(0.f, 1.f, DeathCam, 2.f);
		Arm = FMath::Lerp(Arm, 400.f, E);
		Offset = FMath::Lerp(Offset, FVector::ZeroVector, E);   // (the arm turns about the body: it stays in the middle of the frame)
		if (Controller)
		{
			const FRotator R = Controller->GetControlRotation();
			Controller->SetControlRotation(FRotator(FMath::FInterpTo(FRotator::NormalizeAxis(R.Pitch), -48.f, DeltaSeconds, 0.8f), R.Yaw + 9.f * DeltaSeconds, 0.f));
		}
	}
	if (bRaid && LeanAlpha != 0.f)
	{
		// Leaning: the camera goes out with the head, and down a touch as the body tips.
		Offset.Y += LeanAlpha * FMath::Clamp(CVarRaidLeanCam.GetValueOnGameThread(), 0.f, 90.f);
		Offset.Z -= FMath::Abs(LeanAlpha) * 5.f;
	}
	if (bRaid && !bScopedFP && CVarRaidCamWallSlide.GetValueOnGameThread() != 0 && !(HealthComponent && HealthComponent->IsDead()))
	{
		// A wall at the shoulder: the camera comes in toward the middle (the far side of the head stays clear), and goes
		// back out slowly once there is room, so a doorway does not snap it from side to side.
		const float Want = FMath::Abs(Offset.Y);
		const float Sign = Offset.Y >= 0.f ? 1.f : -1.f;
		const FVector Pivot = ShoulderBoom->GetComponentLocation();
		const FVector Side = FRotator(0.f, GetControlRotation().Yaw, 0.f).RotateVector(FVector(0.f, Sign, 0.f));
		const FVector Back = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector() * -FMath::Min(Arm, 60.f);
		// (The room is measured over a fixed reach, so a shoulder swap, a lean or cover changing the wanted offset is
		// followed at once; only a wall coming close moves the camera in.)
		const float Reach = 130.f;
		float Room = Reach;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCamWallSlide), false, this);
		const FCollisionShape Ball = FCollisionShape::MakeSphere(12.f);
		if (GetWorld()->SweepSingleByChannel(Hit, Pivot + Back * 0.5f, Pivot + Back * 0.5f + Side * Reach, FQuat::Identity, ECC_Camera, Ball, Q))
		{
			Room = FMath::Max(6.f, Hit.Distance - 16.f);
		}
		CamSideRoom = FMath::FInterpTo(CamSideRoom, Room, DeltaSeconds, Room < CamSideRoom ? 14.f : 2.5f);
		Offset.Y = Sign * FMath::Min(Want, CamSideRoom);
	}
	ShoulderBoom->TargetArmLength = Arm;
	ShoulderBoom->SocketOffset = Offset;
	if (bRaid && Flashlight)
	{
		// The light rides on the camera; in the shoulder view that puts it behind his own head, which it lit up white.
		// Out past the body, at the rifle's height: it lights the room ahead, not him.
		// (Out from where the camera really is - the arm is shorter against a wall - and never through a wall in front:
		// lights here cast no shadows, so a light past the wall would light the next room instead.)
		const FVector CamAt = FirstPersonCamera->GetComponentLocation();
		const FVector Fwd = FirstPersonCamera->GetForwardVector();
		const FVector Pivot = ShoulderBoom->GetComponentLocation();
		const float RealArm = FMath::Clamp(FVector::DotProduct(Pivot - CamAt, Fwd), 0.f, Arm);
		float Ahead = 55.f;
		FHitResult Wall;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSFlashlight), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Wall, Pivot, Pivot + Fwd * 55.f, ECC_Visibility, Q))
		{
			Ahead = FMath::Max(Wall.Distance - 12.f, 0.f);
		}
		Flashlight->SetRelativeLocation(FVector(RealArm + Ahead, -Offset.Y * 0.75f, -Offset.Z - 22.f));
	}

	// Never look out from inside the body's own head (backed into a corner, or scoped).
	const float HeadDist = FVector::Dist(FirstPersonCamera->GetComponentLocation(), GetMesh()->GetSocketLocation(TEXT("head")));
	// (Not in the confirm's set shot: there the shoulder camera's folded arm is not what is seen, and One vanished from it.)
	// (46 cm, from 38: crowded against a wall in cover the lens sat inside the hood's cloth, and the hood showed
	// see-through, the wall behind it and the head inside.)
	// (With a margin: hidden inside 46 cm, shown again only past 58. In cover the camera's sway carried it back and
	// forth across one line, the body was drawn every other frame, and the frame blending made the hood see-through -
	// the window bars behind it showing through.)
	bool bHide = (bScopedFP || HeadDist < (bBodyHiddenForCamera ? 58.f : 46.f)) && !(bConfirmShot && ConfirmCam > 0.1f);
	// Down the iron sights: the body and the gun stay (the hands on it are the point), only the head and what is worn on
	// it go - the eye is where the head is.
	const bool bOnSights = WC && WC->GetSightAlpha() > 0.35f && !bScopedFP;
	if (bOnSights)
	{
		bHide = false;
	}
	if (bOnSights != bHeadHiddenForSights)
	{
		bHeadHiddenForSights = bOnSights;
		USkeletalMeshComponent* M = GetMesh();
		const FName HeadBone(TEXT("head"));
		if (M && M->GetBoneIndex(HeadBone) != INDEX_NONE)
		{
			if (bOnSights) { M->HideBoneByName(HeadBone, PBO_None); }
			else { M->UnHideBoneByName(HeadBone); }
		}
		for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(bOnSights || bBodyHiddenForCamera); } }
		SyncWarGearHide();
	}
#if !UE_BUILD_SHIPPING
	// Dev close-up of the hands on the gun: the camera only moves (the aim keeps coming from the control rotation).
	if (const int32 Mate = CVarZSCamInspect.GetValueOnGameThread(); Mate >= 10 && Mate <= 14)
	{
		// 10 / 11 / 12: the nearest living squad mate's hands, from his right / left / front; 13 / 14: the nearest guard's, right / left.
		const AZSRaidSoldier* Best = nullptr;
		float BestD = 1e12f;
		for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It)
		{
			const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (It->Team == (Mate >= 13 ? EZSRaidTeam::Hostile : EZSRaidTeam::Seal) && It->IsAlive() && D < BestD && It->GetMesh()->DoesSocketExist(TEXT("hand_r")))
			{
				Best = *It;
				BestD = D;
			}
		}
		if (Best)
		{
			const FVector Center = (Best->GetMesh()->GetSocketLocation(TEXT("hand_r")) + Best->GetMesh()->GetSocketLocation(TEXT("hand_l"))) * 0.5f;
			const FVector F = Best->GetActorForwardVector(), R = Best->GetActorRightVector(), U = FVector::UpVector;
			const FVector Dir = (Mate == 10 || Mate == 13) ? (R + F * 0.35f + U * 0.2f) : (Mate == 11 || Mate == 14) ? (-R + F * 0.3f + U * 0.15f) : (F + U * 0.3f - R * 0.2f);
			const FVector CamPos = Center + Dir.GetSafeNormal() * CVarZSCamInspectDist.GetValueOnGameThread();
			const FTransform Socket = ShoulderBoom->GetSocketTransform(USpringArmComponent::SocketName);
			FirstPersonCamera->bUsePawnControlRotation = false;
			FirstPersonCamera->SetRelativeTransform(FTransform((Center - CamPos).Rotation(), CamPos).GetRelativeTransform(Socket));
		}
	}
	else if (CVarZSCamInspect.GetValueOnGameThread() == 5)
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
	else if (const int32 Frozen = CVarZSCamInspect.GetValueOnGameThread(); Frozen >= 15 && Frozen <= 17)
	{
		// Round 5 (motion-r5), tests of the feet: a camera left where it was put - 15 above and behind, 16 from his left,
		// 17 from the front - aimed at his hips when the mode was set, so a turn in place, a strafe or a pivot is seen
		// against the ground (the other views turn with the body).
		static int32 FrozenMode = 0;
		static uint64 FrozenFrame = 0;
		static FVector FrozenDir = FVector::ZeroVector;
		// (Set again whenever the mode changes or comes back after another view. The direction stays put in the world;
		// the camera goes with him - the body and the legs turn in the frame, the frame does not turn with them.)
		const bool bFresh = FrozenMode != Frozen || GFrameCounter > FrozenFrame + 3;
		FrozenFrame = GFrameCounter;
		if (bFresh)
		{
			FrozenMode = Frozen;
			const FVector F = GetActorForwardVector(), R = GetActorRightVector(), U = FVector::UpVector;
			FrozenDir = (Frozen == 15 ? (U * 1.3f - F * 0.5f + R * 0.2f) : Frozen == 16 ? (-R + U * 0.22f + F * 0.1f) : (F + U * 0.2f - R * 0.25f)).GetSafeNormal();
		}
		const FVector FrozenAt = GetActorLocation() - FVector::UpVector * 25.f;
		const FVector FrozenPos = FrozenAt + FrozenDir * CVarZSCamInspectDist.GetValueOnGameThread();
		const FTransform Socket = ShoulderBoom->GetSocketTransform(USpringArmComponent::SocketName);
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetRelativeTransform(FTransform((FrozenAt - FrozenPos).Rotation(), FrozenPos).GetRelativeTransform(Socket));
		bHide = false;
	}
	else if (const int32 Round = CVarZSCamInspect.GetValueOnGameThread(); Round >= 20 && Round <= 29)
	{
		// Round 6 (main), the whole body: 20 from the front, then every 45 degrees round by his left (22 his left, 24 the
		// back, 26 his right), 28 from straight above, 29 the back from close. Aimed at the belly, so the head, the spine and
		// the feet are all in the frame (zs.CamInspectDist 230 or so): the close views of the hands above cut the head and
		// the back off, and a bent spine went by unseen.
		const FVector F = GetActorForwardVector(), R = GetActorRightVector(), U = FVector::UpVector;
		const float Turn = FMath::DegreesToRadians((Round - 20) * 45.f);
		const FVector Center = GetMesh()->GetSocketLocation(Round >= 28 ? TEXT("spine_03") : TEXT("spine_01"));
		const FVector Dir = Round == 28 ? (U - F * 0.02f) : Round == 29 ? (-F + U * 0.25f) : (F * FMath::Cos(Turn) - R * FMath::Sin(Turn) + U * 0.08f);
		const FVector CamPos = Center + Dir.GetSafeNormal() * CVarZSCamInspectDist.GetValueOnGameThread() * (Round == 29 ? 0.5f : 1.f);
		const FTransform Socket = ShoulderBoom->GetSocketTransform(USpringArmComponent::SocketName);
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetRelativeTransform(FTransform((Center - CamPos).Rotation(), CamPos).GetRelativeTransform(Socket));
		bHide = false;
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
	// (Back to 0: the camera back on the arm's end - it stayed where the close-up had left it, looking at his belt.)
	const bool bInspectNow = CVarZSCamInspect.GetValueOnGameThread() > 0;
	if (!bInspectNow && bDevInspecting && FirstPersonCamera->GetAttachParent() == ShoulderBoom)
	{
		FirstPersonCamera->SetRelativeTransform(FTransform::Identity);
	}
	bDevInspecting = bInspectNow;
#endif
	if (bHide != bBodyHiddenForCamera)
	{
		bBodyHiddenForCamera = bHide;
#if !UE_BUILD_SHIPPING
		// (Tests: how often the body flips between drawn and hidden - several times a second reads as see-through.)
		static double ToggleWindow = 0.0;
		static int32 Toggles = 0;
		const double TNow = GetWorld()->GetRealTimeSeconds();
		if (TNow - ToggleWindow > 1.0)
		{
			if (Toggles >= 4)
			{
				UE_LOG(LogZS, Log, TEXT("Body hide: flipped %d times in a second."), Toggles);
			}
			ToggleWindow = TNow;
			Toggles = 0;
		}
		++Toggles;
#endif
		GetMesh()->SetOwnerNoSee(bHide);
		for (UStaticMeshComponent* Part : GearParts) { if (Part) { Part->SetOwnerNoSee(bHide || bHeadHiddenForSights); } }
		SyncWarGearHide();
		if (BodyGloves) { BodyGloves->SetOwnerNoSee(bHide); }
		ViewModelRoot->SetHiddenInGame(bHide, true);   // (not SetVisibility: scoped-only parts keep their own visibility)
	}
	// (Last: the head and body hides above have had their say this frame.)
	UpdateScopeHide(WeaponComponent);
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

static TAutoConsoleVariable<float> CVarRaidPlayerFill(TEXT("zs.Raid.PlayerFill"), 0.3f,
	TEXT("Raid: a soft fill light from beside the camera that lights only Kestrel One and his kit (its own lighting channel), so he is not a black shape against the dusk sky. 0 = off."));

void AZSPlayerCharacter::TickRaidFill(float DeltaSeconds)
{
	const float Amount = FMath::Clamp(CVarRaidPlayerFill.GetValueOnGameThread(), 0.f, 4.f);
	if (!FillLight)
	{
		if (Amount <= 0.f || !FirstPersonCamera)
		{
			return;
		}
		FillLight = NewObject<UPointLightComponent>(this, TEXT("RaidFill"));
		FillLight->SetupAttachment(FirstPersonCamera);
		FillLight->SetRelativeLocation(FVector(20.f, -60.f, 40.f));   // (by the lens, a little up and to the open side)
		FillLight->SetIntensityUnits(ELightUnits::Candelas);
		FillLight->SetAttenuationRadius(600.f);
		FillLight->SetSourceRadius(40.f);
		FillLight->SetSoftSourceRadius(80.f);
		FillLight->SetLightColor(FLinearColor(0.9f, 0.93f, 1.f));   // (a little of the sky's cool, against the sun's warm key)
		FillLight->SetCastShadows(false);
		FillLight->SetVolumetricScatteringIntensity(0.f);
		FillLight->SetLightingChannels(false, true, false);
		FillLight->RegisterComponent();
	}
	// (6 turned him white: a lift, not a lamp. And out in the confirm's set shot: it stays at the shoulder, half a metre
	// from him, while the view stands three metres off in a dark room with the eye wide open - he glowed blue-white.)
	// (To 35%, not out: out altogether he was a black shape in the dim room.)
	const float ShotOut = bConfirmShot ? 0.65f * FMath::Clamp(ConfirmCam * 1.5f, 0.f, 1.f) : 0.f;
	// (In shade by a wall, with the eye opened up, it lit his hood brighter than the sun did - 120 against the wall's
	// 62, pasted on: 40% there, eased.)
	ShadeCheckIn -= DeltaSeconds;
	if (ShadeCheckIn <= 0.f)
	{
		ShadeCheckIn = 0.25f;
		bInShade = false;
		bIndoors = false;
		if (!AZSRaidTerrain::ToSunDir.IsZero())
		{
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSFillShade), false, this);
			const FVector Head = GetActorLocation() + FVector(0.f, 0.f, 60.f);
			bInShade = GetWorld()->LineTraceSingleByChannel(Hit, Head, Head + AZSRaidTerrain::ToSunDir * 5000.f, ECC_Visibility, Q);
			// (Under a roof, lower still: in the Broker's dim room, at 40%, his hood was nearly three times as bright as
			// the walls round him.)
			bIndoors = bInShade && GetWorld()->LineTraceSingleByChannel(Hit, Head, Head + FVector(0.f, 0.f, 600.f), ECC_Visibility, Q);
		}
	}
	ShadeFill = FMath::FInterpTo(ShadeFill, bIndoors ? 0.18f : bInShade ? 0.4f : 1.f, DeltaSeconds, 3.f);
	float FillShare = 1.f;
	if (bFirstPerson)
	{
		// (The arms are a hand's breadth from it instead of two metres: a small share is the same lift, and it goes as
		// the sights come up - round 6's pale sights were this light from behind the eye.)
		const float Share = AZSRaidTerrain::IsWarTheatre() && AZSRaidTerrain::GetWarWeather() == 3 ? CVarFPFillNight.GetValueOnGameThread() : CVarFPFill.GetValueOnGameThread();
		FillShare = FMath::Clamp(Share, 0.f, 60.f) * (1.f - FMath::Clamp(WeaponComponent ? WeaponComponent->GetSightAlpha() * 1.4f : 0.f, 0.f, 1.f));
	}
	FillLight->SetIntensity(0.9f * Amount * (1.f - ShotOut) * ShadeFill * FillShare);
	FillLight->SetVisibility(Amount > 0.f && !(HealthComponent && HealthComponent->IsDead()));
	if (bFirstPerson)
	{
		float K[4] = { 0.f, 0.f, 0.45f, 0.35f };
		TArray<FString> KeyParts;
		CVarFPKey.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(KeyParts);
		for (int32 i = 0; i < 4 && i < KeyParts.Num(); ++i) { K[i] = FMath::Clamp(FCString::Atof(*KeyParts[i]), 0.f, 200.f); }
		auto Make = [this](const TCHAR* Name, const FVector& At, const FLinearColor& Colour, float Specular)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this, Name);
			L->SetupAttachment(FirstPersonCamera);
			L->SetRelativeLocation(At);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetAttenuationRadius(260.f);
			L->SetSourceRadius(9.f);
			L->SetSoftSourceRadius(22.f);
			L->SetSpecularScale(Specular);
			L->SetLightColor(Colour);
			L->SetCastShadows(false);
			L->SetVolumetricScatteringIntensity(0.f);
			L->SetLightingChannels(false, true, false);
			L->RegisterComponent();
			return L;
		};
		if (!GunKey)
		{
			GunKey = Make(TEXT("GunKey"), FVector(38.f, -52.f, 46.f), FLinearColor(1.f, 0.93f, 0.82f), 0.55f);
			GunRim = Make(TEXT("GunRim"), FVector(62.f, 58.f, 26.f), FLinearColor(0.72f, 0.84f, 1.f), 0.8f);
		}
		const bool bUp = !(HealthComponent && HealthComponent->IsDead());
		const float Down = WeaponComponent ? FMath::Clamp(WeaponComponent->GetSightAlpha(), 0.f, 1.f) : 0.f;
		// (ShadeFill runs 1 in the sun, 0.4 in shade, 0.18 under a roof: that much of the way to the shade share.)
		const float Share = FMath::Lerp(1.f, K[2], Down) * FMath::Lerp(K[3], 1.f, FMath::Clamp((ShadeFill - 0.18f) / 0.82f, 0.f, 1.f));
		GunKey->SetIntensity(K[0] * Share);
		GunRim->SetIntensity(K[1] * Share);
		GunKey->SetVisibility(bUp && K[0] > 0.f);
		GunRim->SetVisibility(bUp && K[1] > 0.f);
	}
	else if (GunKey)
	{
		GunKey->SetVisibility(false);
		GunRim->SetVisibility(false);
	}
	// What he wears and carries joins the light's channel (gear and guns change: looked over twice a second).
	FillRefresh -= DeltaSeconds;
	if (FillRefresh > 0.f)
	{
		return;
	}
	FillRefresh = 0.5f;
	TArray<AActor*> Kit;
	GetAttachedActors(Kit, true, true);
	Kit.Add(this);
	for (AActor* A : Kit)
	{
		TArray<UPrimitiveComponent*> Parts;
		if (A) { A->GetComponents(Parts); }
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part && !Part->LightingChannels.bChannel1 && Part->IsVisible())
			{
				Part->SetLightingChannels(true, true, Part->LightingChannels.bChannel2);
			}
		}
	}
}

void AZSPlayerCharacter::Tick(float DeltaSeconds)
{
	const FZSCost CostHere(TEXT("the player"));
	Super::Tick(DeltaSeconds);
	TickInteractHold();
	if (bRaid)
	{
		TickRaidFill(DeltaSeconds);
	}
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
		// The shadow carries the gun up (the body itself is never seen in first person) - but filmed from outside (the drop,
		// the lift) he holds it at rest, as his squad does.
		const APlayerController* ViewPC = bRaid ? Cast<APlayerController>(GetController()) : nullptr;
		const AActor* Seen = ViewPC ? ViewPC->GetViewTarget() : nullptr;
		const bool bFilmed = Seen && Seen != this;
		const bool bRunning = bRaid && GetZSMovement() && GetZSMovement()->IsSprinting();
		const float AimWant = WeaponComponent && WeaponComponent->GetCurrentWeapon() && !bFilmed && !bRunning ? 1.f : 0.f;
		AimAlpha = bFilmed || !bRaid ? AimWant : FMath::FInterpTo(AimAlpha, AimWant, DeltaSeconds, 9.f);
	}
	UpdateProne();
	UpdateBodyAnim();
	if (bFirstPerson && bRaid)
	{
		UpdateLean(DeltaSeconds);   // (the missions lean in first person too: the eye goes out with the head, UpdateEyeHeight)
	}
	if (!bFirstPerson)
	{
		UpdateLean(DeltaSeconds);
		UpdateCameraRig(DeltaSeconds);
		FadeThinOccluders();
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
		// (Not for a dead man: the aim dropped because he died, not because the key went to sprinting - he ran on after his
		// checkpoint revive without the key. QA, 20 Dec.)
		if (!bSprintKeyToggle && !(HealthComponent && HealthComponent->IsDead())) { Move->SetSprintInput(true); }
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
	UpdateHeroFill(DeltaSeconds);
	UpdateSceneGun();
	UpdateSlideDust(DeltaSeconds);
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
		// Under fire (the mission): rounds going past hold it up; a moment after the last it lets go.
		if (Suppression > 0.f && GetWorld()->GetTimeSeconds() - SuppressedAt > 1.1)
		{
			Suppression = FMath::Max(0.f, Suppression - DeltaSeconds * 0.5f);
		}
		const float DreadTarget = HC->IsDead() ? 0.f : FMath::Max(Pack ? Pack->GetDread() : 0.f, Suppression * 0.85f);
		DreadAlpha = FMath::FInterpTo(DreadAlpha, DreadTarget, DeltaSeconds, DreadTarget > DreadAlpha ? 3.f : 0.9f);
		const float Sat = LowHealthSaturation * (1.f - 0.25f * DreadAlpha);
		PP.bOverride_ColorSaturation = Sat < 0.995f;
		PP.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);
		PP.bOverride_SceneFringeIntensity = DreadAlpha > 0.02f;
		// (Was 1.8 per unit. Under fire - most of a war mission - that split every edge at the frame's sides into
		// rainbow copies ten pixels apart, and reviews kept calling it a broken render. A trace now; the vignette and
		// the bled colour carry it.)
		PP.SceneFringeIntensity = 0.22f * DreadAlpha;
		// Aiming down the sights narrows the world a little: the edges darken as the sight comes up.
		const float Ads = WeaponComponent ? WeaponComponent->GetADSAlpha() : 0.f;
		const float AdsVignette = FMath::Lerp(0.4f, 0.75f, Ads);
		PP.bOverride_VignetteIntensity = LowHealthSaturation < 0.995f || Ads > 0.01f || DreadAlpha > 0.02f;
		PP.VignetteIntensity = FMath::Max3(FMath::Lerp(0.9f, 0.4f, LowHealthSaturation), AdsVignette, FMath::Lerp(0.4f, 0.88f, DreadAlpha));
		if (AZSRaidTerrain::IsSealTheatre())
		{
			// (The raid's picture is clear: under fire and hurt the corners still close, less. With the war's numbers the whole fight was seen down a tube.)
			PP.VignetteIntensity = 0.22f + 0.5f * (PP.VignetteIntensity - 0.4f);
		}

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
					if (HeartbeatComp) { HeartbeatComp->bIsUISound = false; }      // (it beat on all through the pause menu)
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

static TAutoConsoleVariable<float> CVarZSSlideDust(TEXT("zs.Slide.Dust"), 1.f,
	TEXT("Third person: the dust and grit a slide throws up from under the knees (1 = as made, 0 = none). Live."));

void AZSPlayerCharacter::UpdateSlideDust(float DeltaSeconds)
{
	// (A review of the slide: "a man kneeling still" - nothing on the ground said he was moving. A bullet strike's dirt,
	// small, every sixth of a second from just behind the knees, thrown back and up.)
	SlideDustIn -= DeltaSeconds;
	const float Amount = FMath::Clamp(CVarZSSlideDust.GetValueOnGameThread(), 0.f, 3.f);
	const UZSMovementComponent* Move = GetZSMovement();
	if (bFirstPerson || Amount <= 0.f || !Move || !Move->IsSliding() || SlideDustIn > 0.f)
	{
		return;
	}
	SlideDustIn = 0.16f;
	static TWeakObjectPtr<UNiagaraSystem> Dust;
	if (!Dust.IsValid())
	{
		Dust = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_Low.NS_Impact_Dirt_Low"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	const FVector Vel = GetVelocity();
	if (!Dust.IsValid() || Vel.Size2D() < 150.f)
	{
		return;
	}
	const FVector Fwd = Vel.GetSafeNormal2D();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 4.f);
	const FVector At = Feet - Fwd * 10.f + FVector(FMath::FRandRange(-10.f, 10.f), FMath::FRandRange(-10.f, 10.f), 0.f);
	const float Scale = 0.7f * Amount * FMath::Clamp(Vel.Size2D() / 500.f, 0.4f, 1.2f);   // (a bullet strike's puff of dirt: the trucks' wheel dust buried him in a brown cloud at any size)
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Dust.Get(), At, (-Fwd + FVector(0.f, 0.f, 0.7f)).Rotation(), FVector(Scale), true, true, ENCPoolMethod::AutoRelease);
}

static TAutoConsoleVariable<float> CVarZSHeroFillIntoSun(TEXT("zs.War.HeroFillIntoSun"), 8.f,   // (12 until 20 Dec 20:10: round 4's cover-to-cover pictures had his back pale grey-white facing the sun)
	TEXT("1947: extra fill on the hero when the camera looks toward the sun (his back in shadow against the glare): 1 + this x how squarely it faces the sun (to the power 1.5). 0 = off; 1.4 and 4 left him black against the glare, 8 to 14 shows the suit - 20 Dec. Only with the sun itself in view (a trace toward it, 150 m): behind a street's roofs the full boost turned his suit chalk white."));
static TAutoConsoleVariable<float> CVarZSHeroFill(TEXT("zs.War.HeroFill"), 1.f,
	TEXT("1947, third person: a faint light from the camera that lights only the player (and what he carries), so he is not a black cut-out against the low sun (1 = 5 candela, a tenth of the dusk sun on him; 0 = off). Live."));

static TAutoConsoleVariable<float> CVarZSHeroFillNight(TEXT("zs.War.HeroFillNight"), 2.f,   // (0.35, 0.7 and 1 differed little; at 2 his suit reads at night and it is still night)
	TEXT("1947, at night: the hero's fill light this much of the day's (0.35 left him near black against the ground). Live."));

static TAutoConsoleVariable<int32> CVarZSFPShadowGun(TEXT("zs.FP.ShadowGun"), 1,
	TEXT("First person, missions: his shadow holds his gun, both hands on it (0 = arms up with nothing in them, as it was)."));

/** First person: his own gun is drawn for his eye alone, so a scene that films him from outside (the drop) showed him
 *  holding nothing. A copy of the gun's parts lies in his hands, both of them on it: seen by any other camera, and by
 *  the light for his shadow. */
void AZSPlayerCharacter::UpdateSceneGun()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const AZSWeaponBase* W = WeaponComponent ? WeaponComponent->GetCurrentWeapon() : nullptr;
	const AActor* View = PC ? PC->GetViewTarget() : nullptr;
	// (Through his own eyes too, unseen, for the shadow: it had arms up and no gun in them.)
	const bool bFilmed = View && View != this;
	const bool bWant = bFirstPerson && bRaid && W && !W->IsHidden() && View && (bFilmed || CVarZSFPShadowGun.GetValueOnGameThread() != 0) && !(HealthComponent && HealthComponent->IsDead());
	if (!bWant)
	{
		if (SceneGunOf.IsValid() || SceneGun.Num() > 0)
		{
			for (UStaticMeshComponent* C : SceneGun) { if (C) { C->DestroyComponent(); } }
			SceneGun.Reset();
			SceneGunRel.Reset();
			SceneGunOf.Reset();
			if (UZSPlayerBodyAnimInstance* BodyAnim = GetBodyAnim()) { BodyAnim->SetHandIK(FZSBodyHandIK()); }
		}
		return;
	}
	if (SceneGunOf.Get() != W)
	{
		for (UStaticMeshComponent* C : SceneGun) { if (C) { C->DestroyComponent(); } }
		SceneGun.Reset();
		SceneGunRel.Reset();
		SceneGunOf = W;
		const FTransform Space = W->GetWeaponSpaceToWorld();
		for (const TObjectPtr<UStaticMeshComponent>& Part : W->GetPartComponents())
		{
			if (!Part || !Part->GetStaticMesh() || !Part->IsVisible())
			{
				continue;
			}
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			C->SetStaticMesh(Part->GetStaticMesh());
			for (int32 m = 0; m < Part->GetNumMaterials(); ++m) { C->SetMaterial(m, Part->GetMaterial(m)); }
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			C->SetOwnerNoSee(true);          // (seen by any camera but his own eyes; the shadow falls either way)
			C->bCastHiddenShadow = true;
			C->SetupAttachment(GetMesh());
			C->RegisterComponent();
			SceneGun.Add(C);
			SceneGunRel.Add(Part->GetComponentTransform().GetRelativeTransform(Space));
		}
	}
	// The third-person hold, the hands put on the gun with it (round 7: the gun was fitted between the palms of a man
	// aiming at nothing - it pointed at the sky and his elbows stuck out, through the whole drop).
	FTransform Held;
	if (WeaponComponent->HoldOnBody(AimAlpha, Held))
	{
		// (On the body itself, not a bone: the hands are placed in its space too, so they move as one.)
		const FTransform Root = GetMesh()->GetComponentTransform();
		for (int32 i = 0; i < SceneGun.Num(); ++i)
		{
			if (SceneGun[i]) { SceneGun[i]->SetRelativeTransform((SceneGunRel[i] * Held).GetRelativeTransform(Root)); }
		}
		return;
	}
	// The middle of each palm: half way from the wrist to the middle finger's root.
	const USkeletalMeshComponent* Body = GetMesh();
	const FVector R = (Body->GetSocketLocation(TEXT("hand_r")) + Body->GetSocketLocation(TEXT("middle_01_r"))) * 0.5f;
	const FVector L = (Body->GetSocketLocation(TEXT("hand_l")) + Body->GetSocketLocation(TEXT("middle_01_l"))) * 0.5f;
	const FVector GripR = W->Stats.RightHand.Location, GripL = W->Stats.LeftHand.Location;
	const FVector Along = (GripL - GripR).GetSafeNormal(), Reach = (L - R).GetSafeNormal();
	if (Along.IsNearlyZero() || Reach.IsNearlyZero())
	{
		return;
	}
	// (Two frames made alike - along the hands, up as near as can be - and one laid on the other.)
	const FQuat Gun = FRotationMatrix::MakeFromXZ(Along, FVector::UpVector).ToQuat();
	const FQuat Hands = FRotationMatrix::MakeFromXZ(Reach, FMath::Abs(Reach.Z) > 0.95f ? GetActorForwardVector() : FVector::UpVector).ToQuat();
	const FQuat Q = Hands * Gun.Inverse();
	const FTransform Space(Q, R - Q.RotateVector(GripR));
	// (Laid out against the body, which carries it: set in the world it was a frame behind him - a hand's breadth and more
	// while the aircraft moved him.)
	const FTransform Hand = Body->GetComponentTransform();
	for (int32 i = 0; i < SceneGun.Num(); ++i)
	{
		if (SceneGun[i]) { SceneGun[i]->SetRelativeTransform((SceneGunRel[i] * Space).GetRelativeTransform(Hand)); }
	}
}

void AZSPlayerCharacter::UpdateHeroFill(float DeltaSeconds)
{
	// Round 6 (main): down the sights the fill goes out. It rides on the shoulder camera, which stays a metre and more
	// behind while the view moves to the eye, and from there it lit the camera's side of the sights - in shade against
	// the sky, as real sights are - as bright as the sun: the rear ring and the posts drew a pale grey a hand from the
	// eye. Every frame, so it is out by the time the sights are up (the strength itself is worked out 5 times a second).
	if (HeroFill && HeroFill->IsVisible())
	{
		const float Sight = WeaponComponent ? FMath::Clamp(WeaponComponent->GetSightAlpha(), 0.f, 1.f) : 0.f;
		HeroFill->SetIntensity(HeroFillBase * (1.f - Sight));
	}
	HeroFillCheckIn -= DeltaSeconds;
	if (HeroFillCheckIn > 0.f)
	{
		return;
	}
	HeroFillCheckIn = 0.2f;
	const float Amount = FMath::Clamp(CVarZSHeroFill.GetValueOnGameThread(), 0.f, 4.f);
	const bool bOn = Amount > 0.f && AZSRaidTerrain::IsWarTheatre() && !bFirstPerson && FirstPersonCamera && !(HealthComponent && HealthComponent->IsDead());
	if (!bOn)
	{
		if (HeroFill) { HeroFill->SetVisibility(false); }
		return;
	}
	if (!HeroFill)
	{
		HeroFill = NewObject<UPointLightComponent>(this, TEXT("HeroFill"));
		HeroFill->SetupAttachment(FirstPersonCamera);
		HeroFill->SetRelativeLocation(FVector(0.f, -45.f, 35.f));   // (above and left of the lens: the right shoulder in the frame is lit from its front)
		HeroFill->SetIntensityUnits(ELightUnits::Candelas);
		HeroFill->SetAttenuationRadius(650.f);
		HeroFill->SetCastShadows(false);
		HeroFill->SetVolumetricScatteringIntensity(0.f);
		HeroFill->SetAffectTranslucentLighting(false);
		HeroFill->SetLightingChannels(false, true, false);   // (him alone: the street keeps its own light)
		HeroFill->SetLightColor(FLinearColor(0.82f, 0.86f, 1.f));   // (a cool sky fill against the warm sun)
		HeroFill->RegisterComponent();
	}
	// (Night: much less - the moon is a fifteenth of the dusk sun.)
	// (The same light on him whatever the camera's distance: it rides on the camera, and with the camera close - an
	// inspection camera at 60 cm, or the camera pulled in against a wall - his face blew out to white.)
	const float CamDist = FVector::Dist(HeroFill->GetComponentLocation(), GetActorLocation() + FVector(0.f, 0.f, 60.f));
	const float Near = FMath::Square(FMath::Clamp(CamDist / 260.f, 0.2f, 1.2f));
	// Looking into the sun his back is all the camera sees of him, and it is in shadow: the A pictures, 20 Dec, had him a
	// black shape against the glare. More fill the more the camera faces the sun (zs.War.HeroFillIntoSun).
	float IntoSun = AZSRaidTerrain::ToSunDir.IsZero() ? 0.f : FMath::Max(0.f, FVector::DotProduct(FirstPersonCamera->GetForwardVector(), AZSRaidTerrain::ToSunDir.GetSafeNormal()));
	TArray<AActor*> Mine;
	GetAttachedActors(Mine, true, true);
	Mine.Add(this);
	// (Only with the sun itself in view: behind the roofs of a street there is no glare to lose him in, and the full
	// boost turned his olive suit chalk white - the whole-mission test's pictures, 20 Dec, up a north street at dusk.)
	if (IntoSun > 0.01f)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSHeroFillSun), false);
		Q.AddIgnoredActors(Mine);
		const FVector From = FirstPersonCamera->GetComponentLocation();
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + AZSRaidTerrain::ToSunDir.GetSafeNormal() * 15000.f, ECC_Visibility, Q))   // (150 m: the roofs that hide a low sun; not the sky's dome)
		{
			IntoSun = 0.f;
		}
	}
	const float SunBoost = 1.f + FMath::Clamp(CVarZSHeroFillIntoSun.GetValueOnGameThread(), 0.f, 16.f) * FMath::Pow(IntoSun, 1.5f);
	// (0.35 at night left him and the ground near black, a silhouette lost against it: a review, 06:05.)
	const float Target = 5.f * Amount * Near * SunBoost * (AZSRaidTerrain::GetWarWeather() == 3 ? FMath::Clamp(CVarZSHeroFillNight.GetValueOnGameThread(), 0.f, 2.f) : 1.f);
	// (Eased over about a second, so walking out from under a roof into the sun's line does not pop the light on him.)
	HeroFillBase = HeroFill->IsVisible() ? FMath::FInterpTo(HeroFillBase, Target, 0.2f, 4.f) : Target;
	{
		const float Sight = WeaponComponent ? FMath::Clamp(WeaponComponent->GetSightAlpha(), 0.f, 1.f) : 0.f;
		HeroFill->SetIntensity(HeroFillBase * (1.f - Sight));
	}
	HeroFill->SetVisibility(true);
	// Everything he wears and carries on channel 1 too (kept on 0: the sun and the fires still light him).
	for (AActor* A : Mine)
	{
		TInlineComponentArray<UPrimitiveComponent*> Prims(A);
		for (UPrimitiveComponent* P : Prims)
		{
			if (P && (P->IsA<UMeshComponent>()) && !P->LightingChannels.bChannel1)
			{
				P->SetLightingChannels(P->LightingChannels.bChannel0, true, P->LightingChannels.bChannel2);
			}
		}
	}
}

static TAutoConsoleVariable<float> CVarZSRollCamDrop(TEXT("zs.Roll.CamDrop"), 50.f,
	TEXT("Third person: how far the camera drops with the body during a dodge roll (cm; a slide takes 40% of it on top of the crouch; 35 before round 4; at 20, 30 and 35 the rolling body left the bottom of the frame from the round-4 longer lens)."));

void AZSPlayerCharacter::UpdateEyeHeight(float DeltaSeconds)
{
	// A critically damped spring (no snap at the start, no long tail): quick going down into a crouch or slide, a
	// touch slower rising back up so the get-up reads as a smooth push off the floor.
	{
		// (Third person, the view goes down with him in a roll and a slide: rolling he is a ball half a metre high, and
		// from a standing shoulder the camera lost him under the frame's bottom edge.)
		float Target = BaseEyeHeight;
		bool bLowMove = false;
		if (!bFirstPerson)
		{
			const UZSPlayerBodyAnimInstance* Body = GetBodyAnim();
			const UZSMovementComponent* Move = GetZSMovement();
			// (Round 4: by the roll pose's weight - through its blend out - so the view rises with him as he gets up; at the
			// roll's end it used to rise first and leave him under the frame's bottom edge.)
			const float LowW = FMath::Max(Body ? Body->GetRollWeight() : 0.f, (Move && Move->IsSliding()) ? 0.4f : 0.f);
			bLowMove = LowW > 0.f;
			Target -= LowW * CVarZSRollCamDrop.GetValueOnGameThread();
		}
		else if (const UZSMovementComponent* Move = GetZSMovement(); Move && Move->IsRollScripted())
		{
			// (First person: the mission's dodge is a low lunge - the eye goes down with it and comes up again, never over.)
			Target -= FMath::Sin(PI * Move->GetRollProgress()) * FMath::Clamp(CVarFPDodgeDip.GetValueOnGameThread(), 0.f, 80.f);
			bLowMove = true;
		}
		// (Slower going down into a roll or a slide: at 16 the drop read as a jump cut between two frames a quarter second apart.)
		const float Omega = bLowMove ? 8.f : (CurrentEyeHeight < Target - 0.5f ? 11.f : 16.f);   // roll or slide : rising : dropping
		// (In steps of at most 1/20 s, so a long frame - a hitch - still covers its whole time instead of lagging behind.)
		for (float Left = FMath::Min(DeltaSeconds, 0.5f); Left > KINDA_SMALL_NUMBER; Left -= 1.f / 20.f)
		{
			const float Dt = FMath::Min(Left, 1.f / 20.f);
			const float X = CurrentEyeHeight - Target;
			const float Exp = FMath::Exp(-Omega * Dt);
			const float Tmp = (EyeHeightVel + Omega * X) * Dt;
			EyeHeightVel = (EyeHeightVel - Omega * Tmp) * Exp;
			CurrentEyeHeight = Target + (X + Tmp) * Exp;
		}
	}
	if (bFirstPerson)
	{
		FVector Eye(0.f, 0.f, CurrentEyeHeight);
		const bool bDown = bRaid && HealthComponent && HealthComponent->IsDead();
		if (bRaid && LeanAlpha != 0.f)
		{
			// Leaning: the head goes out to the side and down a touch, never into a wall.
			const float Side = LeanAlpha > 0.f ? 1.f : -1.f;
			float Out = FMath::Abs(LeanAlpha) * FMath::Clamp(CVarRaidLeanCam.GetValueOnGameThread(), 0.f, 90.f);
			const FVector From = GetCapsuleComponent()->GetComponentTransform().TransformPosition(Eye);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSLeanEye), false, this);
			if (GetWorld()->SweepSingleByChannel(Hit, From, From + GetActorRightVector() * Side * (Out + 4.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Q))
			{
				Out = FMath::Min(Out, FMath::Max(0.f, Hit.Distance - 4.f));
			}
			Eye.Y += Side * Out;
			Eye.Z -= FMath::Abs(LeanAlpha) * 4.f;
		}
		// Down: the view drops to the ground with him and lies over on its side (the picture then goes dark as before).
		DeathCam = bDown ? FMath::Min(1.f, DeathCam + DeltaSeconds / 0.75f) : 0.f;
		if (DeathCam > 0.f)
		{
			const float E = DeathCam * DeathCam * (3.f - 2.f * DeathCam);
			const float Ground = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 22.f;
			Eye = FMath::Lerp(Eye, FVector(-12.f, 22.f, Ground), E);
		}
		FirstPersonCamera->SetRelativeLocation(Eye);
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

static TAutoConsoleVariable<int32> CVarZSProne(TEXT("zs.Prone"), 1,
	TEXT("1: Z lies you flat on the ground (the rifle set's prone) and gets you up again. 0: off."));
static TAutoConsoleVariable<float> CVarZSProneSpeed(TEXT("zs.Prone.Speed"), 60.f,
	TEXT("Prone crawl speed (cm/s)."));
static TAutoConsoleVariable<float> CVarZSProneEye(TEXT("zs.Prone.EyeHeight"), -14.f,
	TEXT("Prone eye height from the (crouched) capsule's centre, cm: -14 puts the eye 38 cm off the ground."));

void AZSPlayerCharacter::RecalculateBaseEyeHeight()
{
	Super::RecalculateBaseEyeHeight();
	if (bProne)
	{
		BaseEyeHeight = CVarZSProneEye.GetValueOnGameThread();
	}
}

void AZSPlayerCharacter::SetProne(bool bOn, bool bToCrouch)
{
	UZSMovementComponent* Move = GetZSMovement();
	const UZSPlayerBodyAnimInstance* Body = GetBodyAnim();
	if (!Move || bOn == bProne)
	{
		return;
	}
	if (bOn)
	{
		// (On the ground and free: not in the air, a slide, a climb, cover, a zombie's arms or dead.)
		if (CVarZSProne.GetValueOnGameThread() == 0 || !Body || !Body->HasProne() || !Move->IsMovingOnGround() || Move->IsSliding() || Move->IsMantling()
			|| (Cover && (Cover->IsInCover() || Cover->IsVaulting())) || Grabber.IsValid() || (HealthComponent && HealthComponent->IsDead()))
		{
			return;
		}
		Move->SetSprintInput(false);
		bSprintToggled = false;
		Crouch();   // (the crouched capsule: low enough to crawl under what a crouch goes under)
		bProne = true;
		bProneUpToCrouch = false;
		Move->SetProne(true, true);   // (held where he is until he is down)
	}
	else
	{
		bProne = false;
		bProneUpToCrouch = bToCrouch;
		Move->SetProne(true, true);   // (held again while he gets up; UpdateProne lets go once he is up)
	}
	RecalculateBaseEyeHeight();
}

void AZSPlayerCharacter::Input_Prone(const FInputActionValue& Value)
{
	SetProne(!bProne);
}

void AZSPlayerCharacter::Input_ProneHold(const FInputActionValue& Value)
{
	// (Only down: a press of crouch while flat gets him up to a crouch, and holding it on must not put him back.)
	// (Nor when the press went into cover or out of it: B is the cover button by a wall.)
	if (!bProne && !bCrouchPressWasCover && !(GetZSMovement() && GetZSMovement()->IsProneMove()))
	{
		SetProne(true);
	}
}

void AZSPlayerCharacter::UpdateProne()
{
	UZSMovementComponent* Move = GetZSMovement();
	const UZSPlayerBodyAnimInstance* Body = GetBodyAnim();
	if (!Move || !Body)
	{
		return;
	}
	if (bProne)
	{
		// Pushed off the ground (a blast, a ledge), grabbed, dead or put in cover: up again at once.
		const bool bLost = !Move->IsMovingOnGround() || Grabber.IsValid() || (HealthComponent && HealthComponent->IsDead()) || (Cover && Cover->IsInCover());
		if (bLost)
		{
			bProne = false;
			Move->SetProne(false, false);
			if (!Move->IsMovingOnGround() || (HealthComponent && HealthComponent->IsDead()))
			{
				UnCrouch();
			}
			RecalculateBaseEyeHeight();
			return;
		}
		Move->SetProne(true, !Body->IsProneSettled());   // (still while he goes down)
		if (!bIsCrouched)
		{
			Crouch();
		}
		// (A man flat on his front looks up and down only so far: the view is held to what the prone aim can reach.)
		if (Controller)
		{
			const FRotator R = Controller->GetControlRotation();
			const float P = FRotator::NormalizeAxis(R.Pitch);
			if (P > 40.f || P < -30.f)
			{
				Controller->SetControlRotation(FRotator(FMath::Clamp(P, -30.f, 40.f), R.Yaw, R.Roll));
			}
		}
	}
	else if (Move->IsProneMove() && !Body->IsProneMoving() && Body->GetProneAlpha() < 0.5f)
	{
		// Up: the crawl's hold lets go, and he stands - or stays in the crouch he asked for.
		Move->SetProne(false, false);
		if (!bProneUpToCrouch)
		{
			UnCrouch();
		}
		RecalculateBaseEyeHeight();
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
	static TArray<USoundBase*> Sets[6];   // Concrete, Metal, Wood, Dirt, Landing, the kit he wears
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		auto Load = [](TArray<USoundBase*>& Into, const TCHAR* Base, int32 Count)
		{
			for (int32 i = 1; i <= Count; ++i)
			{
				if (USoundBase* S = UZSVoices::Sound(*FString::Printf(TEXT("%s_%d"), Base, i), TEXT("/Game/ZS/Audio/Footsteps"))) { S->AddToRoot(); Into.Add(S); }
			}
		};
		Load(Sets[0], TEXT("fs_concrete"), 4);
		Load(Sets[1], TEXT("fs_metal"), 4);
		Load(Sets[2], TEXT("fs_wood"), 3);
		Load(Sets[3], TEXT("fs_dirt"), 4);
		Load(Sets[5], TEXT("gear"), 4);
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
	if (Sets[5].Num() > 0 && (bLanding || Strength > 0.9f || FMath::FRand() < 0.35f))      // (the webbing and buckles on him, more when he runs)
	{
		UGameplayStatics::PlaySound2D(this, Sets[5][FMath::RandRange(0, Sets[5].Num() - 1)], 0.5f * FMath::Min(1.f, Strength + 0.2f), FMath::FRandRange(0.92f, 1.08f));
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
	EIC->BindAction(Set->Prone, ETriggerEvent::Started, this, &ThisClass::Input_Prone);
	EIC->BindAction(Set->ProneHold, ETriggerEvent::Triggered, this, &ThisClass::Input_ProneHold);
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
	EIC->BindAction(Set->Interact, ETriggerEvent::Completed, this, &ThisClass::Input_InteractCompleted);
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
	if (!Cover || (bRaid && bFirstPerson))      // (F pinned him to the nearest wall)
	{
		return;
	}
	if (Cover->IsInCover())
	{
		// (Round 4: looking at another cover in reach, the button runs him to it; otherwise he leaves.)
		if (!Cover->TryCoverToCover())
		{
			Cover->ExitCover();
		}
	}
	else
	{
		Cover->TryEnterCover(GetWorldMoveInput());
	}
}

void AZSPlayerCharacter::Input_ShoulderSwap(const FInputActionValue& Value)
{
	if (bFirstPerson && !bRaid)
	{
		// First person has no shoulder: the same button (X / D-pad right) inspects the gun.
		if (WeaponComponent) { WeaponComponent->Inspect(); }
		return;
	}
	if (bRaid)
	{
		// The SEAL mission: a click leans him right, and there he stays until the next one.
		ClickLean(1);
		return;
	}
	SwapShoulder();
}

void AZSPlayerCharacter::Input_ShoulderSwapReleased(const FInputActionValue& Value)
{
}

void AZSPlayerCharacter::ClickLean(int32 Side)
{
	// (31 Dec, the owner: "they should stay there until we click the left D-pad again". The same side again stands him up; the
	// other side takes him straight across. Sprinting, sliding and climbing hold it off and it comes back after.)
	const int32 Now = (bLeanRightHeld || bLeanRightKeyHeld ? 1 : 0) - (bLeanLeftHeld ? 1 : 0);
	SetLeanHeld(Now == Side ? 0 : Side);
}

void AZSPlayerCharacter::DisableInput(APlayerController* PlayerController)
{
	Super::DisableInput(PlayerController);
	// Death, menus: a lean key let go while the pawn is not listening would never be seen to come up.
	// (In the SEAL mission a lean is clicked on and off, so a pause keeps it; only going down ends it.)
	if (!bRaid || (HealthComponent && HealthComponent->IsDead())) { bLeanLeftHeld = bLeanRightHeld = bLeanRightKeyHeld = false; }
	// (Nor would a held Interact: a rifle half taken stays on the ground.)
	HoldTarget = nullptr;
	bReloadOnTap = false;
	PendingReloadFrame = 0;
	// (Nor fire, aim, sprint, a held crouch or a held breath: the pause menu takes the input, the button comes up while the
	// pawn is not listening, and on RESUME the rifle went on firing by itself. A QA review, 20 Dec.)
	if (WeaponComponent)
	{
		WeaponComponent->SetTriggerHeld(false);
		WeaponComponent->SetADSHeld(false);
		WeaponComponent->SetBreathInput(false);
	}
	bSprintKeyIsBreath = false;
	LastMoveInput = FVector2D::ZeroVector;
	if (UZSMovementComponent* Move = GetZSMovement())
	{
		bSprintToggled = false;
		Move->SetSprintInput(false);
		// (Only a crouch key really held down: low cover and prone crouch through Crouch() without it, and letting that go
		// stood him up for a frame over his wall on RESUME. A review, 20 Dec.)
		if (!bCrouchByPress && Move->bCrouchHeld)
		{
			Move->HandleCrouchReleased(false);
		}
	}
}

void AZSPlayerCharacter::Input_LeanLeftStarted(const FInputActionValue& Value)
{
	if (bRaid)
	{
		ClickLean(-1);
	}
}

void AZSPlayerCharacter::Input_LeanLeftCompleted(const FInputActionValue& Value)
{
}

/** The mission is asking for this very button (the power box, the bomb): it does not lean him, or reload, as well. */
static bool AskedForAButton(const UWorld* World)
{
	const AZSGameState_Raid* GS = World ? World->GetGameState<AZSGameState_Raid>() : nullptr;
	return GS && (GS->bProgressAsk || GS->Defuse.bOn);
}

void AZSPlayerCharacter::Input_LeanRightKeyStarted(const FInputActionValue& Value)
{
	// E is also "interact": with something to use in front of you the key does that and nothing else (the interact
	// handler runs first and stamps the frame when it used the press).
	if (bRaid && !(Interaction && Interaction->GetFocused()) && InteractUsedFrame != GFrameCounter && !AskedForAButton(GetWorld()))
	{
		ClickLean(1);
	}
}

void AZSPlayerCharacter::Input_LeanRightKeyCompleted(const FInputActionValue& Value)
{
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

float AZSPlayerCharacter::GetDeathViewRoll() const
{
	return bFirstPerson && DeathCam > 0.f ? 38.f * DeathCam * DeathCam * (3.f - 2.f * DeathCam) : 0.f;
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
		// held by something, or dead. (A scope keeps the lean since 31 Dec: it stays until it is clicked off.)
		const UZSMovementComponent* Move = GetZSMovement();
		const bool bCan = Move && Move->IsMovingOnGround() && !Move->IsSprinting() && !Move->IsSliding() &&
			!(Cover && (Cover->IsInCover() || Cover->IsVaulting())) && !(HealthComponent && HealthComponent->IsDead());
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
	// In cover the shoulder presses into the wall (eased in and out, so settling and popping out stay smooth).
	CoverLean = FMath::FInterpTo(CoverLean, Cover ? Cover->GetWallLean() : 0.f, DeltaSeconds, 6.f);
	if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim())
	{
		Body->SetLean(GetLeanBodyDegrees() + CoverLean);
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
	// (His own hand's time, as the mouse has it: in the breach's slow moment the stick turned at less than half its speed.)
	const float DeltaSeconds = World->GetDeltaSeconds() / FMath::Max(UGameplayStatics::GetGlobalTimeDilation(this), 0.1f);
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
	if (bProne)
	{
		SetProne(false);   // (jump from flat on the ground: up on your feet)
		return;
	}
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
			if (bRaid) { Jump(); }   // (and up or over it, if it can be climbed)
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
	NextGrenadeTime = Now + 0.8;
	const float After = WeaponComponent ? WeaponComponent->PlayGrenadeThrow() : 0.f;
	if (After <= 0.f && bRaid && GrenadeWaits < 8 && WeaponComponent && WeaponComponent->GetCurrentWeapon())
	{
		// (His hands are full, a rifle on its way up or the knife out: as soon as they are free. It left without a hand on it.)
		++GrenadeWaits;
		NextGrenadeTime = Now;
		GetWorldTimerManager().SetTimer(GrenadeRelease, this, &AZSPlayerCharacter::ThrowGrenade, 0.15f, false);
		return;
	}
	GrenadeWaits = 0;
	if (After > 0.f)
	{
		NextGrenadeTime = Now + 1.1;
		GetWorldTimerManager().SetTimer(GrenadeRelease, this, &AZSPlayerCharacter::ReleaseGrenade, After, false);
		return;
	}
	ReleaseGrenade();
}

void AZSPlayerCharacter::ReleaseGrenade()
{
	if (Grenades <= 0 || !Controller || (HealthComponent && HealthComponent->IsDead()))
	{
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

/** Does this press of crouch stay (true) or last as long as it is held? On a controller it always stays: holding B lies him down, and with
 *  CROUCH set to HOLD nobody with a controller could keep a crouch at all. */
static bool CrouchByPress(const AZSPlayerCharacter* Who)
{
	const APlayerController* PC = Cast<APlayerController>(Who->GetController());
	return UZSGameUserSettings::Get()->bToggleCrouch || (PC && PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right));
}

void AZSPlayerCharacter::Input_CrouchStarted(const FInputActionValue& Value)
{
	// B / C is the cover button when there's cover in reach (a sprint slides you into it), otherwise crouch / slide.
	bCrouchPressWasCover = false;
	if (bProne)
	{
		SetProne(false, true);   // (up from flat to a crouch)
		bCrouchPressWasCover = true;   // (and the release does nothing more)
		return;
	}
	if (Cover && Cover->IsInCover())
	{
		if (!Cover->TryCoverToCover())   // (round 4: cover to cover when looking at the next one)
		{
			Cover->ExitCover();
		}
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
		bCrouchByPress = CrouchByPress(this);
		Move->HandleCrouchPressed(bCrouchByPress);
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
		Move->HandleCrouchReleased(bCrouchByPress);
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
	if (bProne)
	{
		SetProne(false);   // (up first; the sprint starts once he is on his feet)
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
	// (The roll and the cover are moves of the camera over the shoulder. In first person Left Alt, LB and a side button of the mouse threw
	// him three and a half metres across the ground, and no page of the keys said so. 2 Jan 2027.)
	if (bRaid && bFirstPerson) { return; }
	if (Grabber.IsValid())
	{
		if (const UZSMovementComponent* Held = GetZSMovement(); !Held || Held->GetDashCooldownRemaining() > 0.f)
		{
			return;   // no dash left in you: it still has you
		}
		EndGrab(true);   // tear out of its arms
	}
	if ((Cover && Cover->IsVaulting()) || bProne)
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
	if (bRaid) { return; }      // (F3 wrote the workshop's figures over the picture)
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
void AZSPlayerCharacter::Input_ADSStarted(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->SetADSHeld(true, true); } }
void AZSPlayerCharacter::Input_ADSCompleted(const FInputActionValue& Value) { if (WeaponComponent) { WeaponComponent->SetADSHeld(false, true); } }
void AZSPlayerCharacter::Input_Reload(const FInputActionValue& Value)
{
	// X is both Reload and Interact on the controller: looking at an interactable means interact, not reload - except
	// a hold-to-use one (a rifle on the ground): a tap still reloads, a hold takes it.
	if (const APlayerController* By = Cast<APlayerController>(GetController()); By && AskedForAButton(GetWorld()) && By->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left)) { return; }
	if (Interaction && Interaction->GetFocused())
	{
		const IZSInteractable* I = Cast<IZSInteractable>(Interaction->GetFocused());
		if (!I || I->GetHoldTime() <= 0.f)
		{
			return;
		}
		// Hold on: if this same press is also interact (the pad's X), a tap reloads when it is let go and a hold takes
		// the rifle; on the keyboard (R alone) it reloads a frame later.
		PendingReloadFrame = GFrameCounter;
		return;
	}
	if (WeaponComponent) { WeaponComponent->RequestReload(); }
}

void AZSPlayerCharacter::Input_InteractCompleted(const FInputActionValue& Value)
{
	if (HoldTarget.IsValid() && bReloadOnTap && WeaponComponent)
	{
		WeaponComponent->RequestReload();   // (let go before it was taken: that was a reload)
	}
	HoldTarget = nullptr;
	bReloadOnTap = false;
}

void AZSPlayerCharacter::TickInteractHold()
{
	if (PendingReloadFrame != 0 && GFrameCounter > PendingReloadFrame)
	{
		PendingReloadFrame = 0;   // (no interact came with it: the keyboard's R)
		if (WeaponComponent) { WeaponComponent->RequestReload(); }
	}
	AActor* Target = HoldTarget.Get();
	if (!Target)
	{
		return;
	}
	if (HealthComponent && HealthComponent->IsDead())
	{
		HoldTarget = nullptr;
		bReloadOnTap = false;
		return;
	}
	const IZSInteractable* I = Cast<IZSInteractable>(Target);
	if (!I || !Interaction || Interaction->GetFocused() != Target)
	{
		HoldTarget = nullptr;   // (looked away: start again)
		return;
	}
	if (GetWorld()->GetTimeSeconds() - HoldStart >= I->GetHoldTime())
	{
		HoldTarget = nullptr;
		bReloadOnTap = false;
		if (Interaction->TryInteract())
		{
			if (UZSPlayerBodyAnimInstance* Body = GetBodyAnim(); Body && !(Cover && Cover->IsVaulting()))
			{
				Body->PlayAction(UZSPlayerBodyAnimInstance::EAction::Interact, 0.85f);
			}
		}
	}
}

float AZSPlayerCharacter::GetInteractHoldProgress() const
{
	const IZSInteractable* I = Cast<IZSInteractable>(HoldTarget.Get());
	return I && I->GetHoldTime() > 0.f ? FMath::Clamp(float(GetWorld()->GetTimeSeconds() - HoldStart) / I->GetHoldTime(), 0.f, 1.f) : 0.f;
}

void AZSPlayerCharacter::Input_Interact(const FInputActionValue& Value)
{
	// A hold-to-use thing starts the count; Tick finishes it if the key is still down.
	if (Interaction && Interaction->GetFocused())
	{
		if (const IZSInteractable* I = Cast<IZSInteractable>(Interaction->GetFocused()); I && I->GetHoldTime() > 0.f)
		{
			HoldTarget = Interaction->GetFocused();
			HoldStart = GetWorld()->GetTimeSeconds();
			InteractUsedFrame = GFrameCounter;
			bReloadOnTap = PendingReloadFrame == GFrameCounter;
			if (bReloadOnTap) { PendingReloadFrame = 0; }
			return;
		}
	}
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
void AZSPlayerCharacter::Input_SwitchWeapon(const FInputActionValue& Value) { if (WeaponComponent && !WeaponComponent->TurnScope() && !WeaponComponent->CanTurnScope()) { WeaponComponent->RequestSwitchWeapon(); } }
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
		WeaponComponent->DropSightView();   // (the death camera would stay pinned at the sights' eye, the head hidden)
		FirstPersonCamera->SetADSFOVMultiplier(1.f, 0.f);   // (and zoomed: the gun stops ticking here, so nothing else lets the zoom go)
		ShowScopeHidden();
	}
	if (bHandledByMode)
	{
		if (bRaid)
		{
			// No death clip: the body goes to physics where it stood, and the rifle falls beside it.
			Suppression = 0.f;
			{
				// (Kept, so a checkpoint can stand him up again: AZSPlayerCharacter::RaidRevive.)
				USkeletalMeshComponent* Was = GetMesh();
				bHavePreDeath = true;
				PreDeathCollision = Was->GetCollisionEnabled();
				PreDeathObjectType = Was->GetCollisionObjectType();
				PreDeathResponses = Was->GetCollisionResponseToChannels();
				PreDeathTick = Was->VisibilityBasedAnimTickOption;
				DroppedGun.Reset();
				// (The capsule stood on over the body until the retry, an invisible post the team walked into.)
				PreDeathCapsulePawn = GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn);
				GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			}
			if (WeaponComponent)
			{
				WeaponComponent->SetComponentTickEnabled(false);
				if (bFirstPerson)
				{
					// (First person: the arms and the gun fall out of the picture as the view goes down; ReviveHold brings them back.)
					if (AZSWeaponBase* Held = WeaponComponent->GetCurrentWeapon()) { Held->SetWeaponVisible(false); }
					AnimatedArms->SetVisibility(false);
					FirstPersonArms->SetHiddenInGame(true, true);
				}
				else if (AZSWeaponBase* Gun = WeaponComponent->GetCurrentWeapon())
				{
					if (USceneComponent* GunRoot = Gun->GetRootComponent())
					{
						DroppedGun = Gun;
						DroppedGunParent = GunRoot->GetAttachParent();
						DroppedGunSocket = GunRoot->GetAttachSocketName();
						DroppedGunRelative = GunRoot->GetRelativeTransform();
					}
					FHitResult Ground;
					const FVector From = GetActorLocation() + GetActorRightVector() * 45.f;
					FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSPlayerGunDrop), false, this);
					Q.AddIgnoredActor(Gun);
					if (GetWorld()->LineTraceSingleByChannel(Ground, From, From - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q))
					{
						Gun->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
						Gun->SetActorLocationAndRotation(Ground.ImpactPoint + FVector(0.f, 0.f, 4.f), FRotator(0.f, GetActorRotation().Yaw + 70.f, 90.f));
					}
				}
			}
			if (UCharacterMovementComponent* CM = GetCharacterMovement())
			{
				CM->StopMovementImmediately();
				CM->DisableMovement();
			}
			// You fall as a shot man does (a death clip, away from whoever fired), and go limp once down: no shove.
			USkeletalMeshComponent* Body = GetMesh();
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			auto GoLimp = [](USkeletalMeshComponent* Limp)
			{
				if (!Limp || Limp->IsAnySimulatingPhysics())
				{
					return;
				}
				Limp->SetCollisionProfileName(FName(TEXT("Ragdoll")));
				Limp->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
				Limp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
				Limp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
				Limp->SetEnableGravity(true);
				Limp->SetAllBodiesSimulatePhysics(true);
				Limp->SetSimulatePhysics(true);
				Limp->SetAllBodiesPhysicsBlendWeight(1.f);
				Limp->bBlendPhysics = true;
				// (Damped like dead weight, and from a collapse at the speed the clip had him falling - capped as the
				// soldiers' are: from rest, his own collapse stopped dead mid-fall under the death camera.)
				for (FBodyInstance* BI : Limp->Bodies)
				{
					if (BI)
					{
						BI->LinearDamping = 0.5f;
						BI->AngularDamping = 3.f;
						BI->UpdateDampingProperties();
					}
				}
				FVector V = FVector::ZeroVector;
				if (const UZSPlayerBodyAnimInstance* LimpAnim = Cast<UZSPlayerBodyAnimInstance>(Limp->GetAnimInstance()); LimpAnim && LimpAnim->IsDeathCollapse())
				{
					V = LimpAnim->GetDeathPelvisVelocity();
					const FVector Across = FVector(V.X, V.Y, 0.f).GetClampedToMaxSize(120.f);
					V = FVector(Across.X, Across.Y, FMath::Clamp(V.Z, -220.f, 30.f));
				}
				Limp->SetAllPhysicsLinearVelocity(V);
			};
			const FVector From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 1000.f;
			const FVector ShotDir = (GetActorLocation() - From).GetSafeNormal2D();
			const float Fall = GetBodyAnim() ? GetBodyAnim()->PlayDeath(GetActorTransform().InverseTransformVectorNoScale(ShotDir), false) : 0.f;
			if (Fall > 0.f)
			{
				TWeakObjectPtr<USkeletalMeshComponent> WeakBody(Body);
				TWeakObjectPtr<AZSPlayerCharacter> WeakMe(this);
				GetWorldTimerManager().SetTimer(LimpTimer, FTimerDelegate::CreateLambda([WeakBody, WeakMe, GoLimp]()
				{
					// (Only if he is still down: a checkpoint may have stood him up before the fall's end.)
					if (WeakMe.IsValid() && WeakMe->GetHealthComponent() && WeakMe->GetHealthComponent()->IsDead())
					{
						GoLimp(WeakBody.Get());
					}
				}), FMath::Max(Fall - 0.1f, 0.2f), false);
			}
			else
			{
				GoLimp(Body);
				Body->AddImpulse(ShotDir * 400.f, TEXT("spine_02"));   // (a light, level push: no clip to fall through)
			}
		}
		return;
	}
	FTimerHandle Respawn;
	GetWorldTimerManager().SetTimer(Respawn, FTimerDelegate::CreateUObject(this, &ThisClass::SandboxRespawn), SandboxRespawnDelay, false);
}

void AZSPlayerCharacter::AddSuppression(float Amount)
{
	const float Scale = CVarRaidSuppression.GetValueOnGameThread();
	if (!bRaid || Scale <= 0.f || (HealthComponent && HealthComponent->IsDead()))
	{
		return;
	}
	Suppression = FMath::Min(1.f, Suppression + Amount * Scale);
	SuppressedAt = GetWorld()->GetTimeSeconds();
	if (FirstPersonCamera)
	{
		FirstPersonCamera->AddBodyCamJolt((0.15f + Amount) * Scale);
	}
}

void AZSPlayerCharacter::RaidRevive(const FVector& Feet, const FRotator& View, float GraceSeconds)
{
	USkeletalMeshComponent* Body = GetMesh();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	GetWorldTimerManager().ClearTimer(LimpTimer);
	if (UZSPlayerBodyAnimInstance* Anim = GetBodyAnim())
	{
		Anim->ClearDeath();
	}
	// The body back from physics to the animation, as it was before he fell.
	Body->SetAllBodiesSimulatePhysics(false);
	Body->SetSimulatePhysics(false);
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	Body->bBlendPhysics = false;
	if (bHavePreDeath)
	{
		Body->SetCollisionEnabled(PreDeathCollision);
		Body->SetCollisionObjectType(PreDeathObjectType);
		Body->SetCollisionResponseToChannels(PreDeathResponses);
		Body->VisibilityBasedAnimTickOption = PreDeathTick;
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, PreDeathCapsulePawn);
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half + 4.f), FRotator(0.f, View.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Body->AttachToComponent(Capsule, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Body->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset(), false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* CM = GetCharacterMovement())
	{
		CM->StopMovementImmediately();
		CM->SetMovementMode(MOVE_Walking);
	}
	// The rifle back where it was held.
	if (AActor* Gun = DroppedGun.Get(); Gun && DroppedGunParent.IsValid())
	{
		Gun->AttachToComponent(DroppedGunParent.Get(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, DroppedGunSocket);
		Gun->GetRootComponent()->SetRelativeTransform(DroppedGunRelative);
	}
	DroppedGun.Reset();
	if (bFirstPerson)
	{
		FirstPersonArms->SetHiddenInGame(false, true);
	}
	HealthComponent->Revive();
	// (The picture is black for another 0.8 s and fades in over 0.8 more: the grace runs from when he can see.)
	constexpr float Unseen = 0.8f;
	HealthComponent->ShieldUntil = GetWorld()->GetTimeSeconds() + Unseen * 2.f + FMath::Max(GraceSeconds, 0.f);
	DeathCam = 0.f;
	Suppression = 0.f;
	LastDamageTime = -10.f;
	if (Cover)
	{
		Cover->ForceReset();
	}
	if (UZSMovementComponent* Lungs = GetZSMovement()) { Lungs->ResetStamina(); }
	if (WeaponComponent)
	{
		WeaponComponent->ReviveHold();
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetControlRotation(FRotator(FMath::ClampAngle(View.Pitch, -20.f, 15.f), View.Yaw, 0.f));
		// Hands back on the controls as the picture comes up, not while it is still black.
		TWeakObjectPtr<AZSPlayerCharacter> WeakMe(this);
		TWeakObjectPtr<APlayerController> WeakPC(PC);
		GetWorldTimerManager().SetTimer(ReviveInputTimer, FTimerDelegate::CreateLambda([WeakMe, WeakPC]()
		{
			if (WeakMe.IsValid() && WeakPC.IsValid() && WeakMe->GetHealthComponent() && !WeakMe->GetHealthComponent()->IsDead() && !WeakPC->IsPaused())
			{
				WeakMe->EnableInput(WeakPC.Get());
			}
		}), Unseen, false);
	}
	UE_LOG(LogZS, Log, TEXT("Raid: Kestrel One back at the checkpoint, %s."), *Feet.ToCompactString());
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
