#include "Zombies/ZSZombieBase.h"
#include "Zombies/ZSPackSubsystem.h"
#include "Missions/ZSMissionSubsystem.h"
#include "Weapons/ZSWeaponBase.h"
#include "Combat/ZSForgedRounds.h"
#include "Movement/ZSMovementComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Zombies/ZSZombieAnimInstance.h"
#include "Zombies/ZSZombieAIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSAimAssistSubsystem.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "Combat/ZSGoreSubsystem.h"
#include "World/ZSBarricade.h"
#include "Zombies/ZSSpitProjectile.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/DamageType.h"
#include "EngineUtils.h"
#include "Zombieshooter.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "Rounds/ZSRoundManagerComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "UObject/ObjectKey.h"
#include "NavigationSystem.h"
#include "UI/ZSHUD.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

int32 AZSZombieBase::LiveCount = 0;

namespace
{
	// The owner's mocap pack (Mocap_Zombie, UE4 mannequin skeleton), shared by every body on that skeleton (ZombieCity01,
	// ZombieDoctor): loaded once and rooted. The in-place clips are used where the pack has them; the hit reactions and
	// headshot falls only exist with root motion, which the zombie anim proxy pins (FZSLayeredAnimProxy::LockRoot).
	struct FZSMocapSet
	{
		bool bLoaded = false;
		bool bAvailable = false;
		USkeleton* Skeleton = nullptr;
		TArray<UAnimSequence*> SlowWalks, Walks, FastWalks, Jogs, Runs, Sprints, Attacks;
		TArray<UAnimSequence*> HitFront, HitBack, HitBelly, HitLeft, HitRight, HitHeadFront, ShoulderFrontL, ShoulderFrontR, ShoulderBackL, ShoulderBackR,
			PelvisL, PelvisR, LegL, LegR, HeavyFront, HeavyBack, HeavyLeft, HeavyRight, KnockBacks;
		TArray<UAnimSequence*> DieBack, DieForward, DieLeft, DieRight, HeadshotForward, HeadshotBack, HeadshotLeft, HeadshotRight;
		UAnimSequence* WalkAttack = nullptr;

		static UAnimSequence* Load(const TCHAR* Folder, const FString& Name)
		{
			const FString Path = FString::Printf(TEXT("/Game/Mocap_Zombie/Animation/UE4/%s/%s.%s"), Folder, *Name, *Name);
			UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (A) { A->AddToRoot(); }
			return A;
		}
		static void Fill(TArray<UAnimSequence*>& Out, const TCHAR* Folder, const TCHAR* Base, int32 From, int32 To)
		{
			for (int32 i = From; i <= To; ++i)
			{
				if (UAnimSequence* A = Load(Folder, FString::Printf(TEXT("%s_%02d"), Base, i))) { Out.Add(A); }
			}
		}
		static void One(TArray<UAnimSequence*>& Out, const TCHAR* Folder, const TCHAR* Name)
		{
			if (UAnimSequence* A = Load(Folder, Name)) { Out.Add(A); }
		}
		void LoadAll()
		{
			bLoaded = true;
			const TCHAR* IP = TEXT("InPlace");
			const TCHAR* IPH = TEXT("InPlace/HitReactions");
			const TCHAR* RMH = TEXT("RootMotion/HitReactions");
			Fill(SlowWalks, IP, TEXT("AS_UE4_IP_ZombieSlowWalkLoop"), 1, 5);
			Fill(Walks, IP, TEXT("AS_UE4_IP_ZombieWalk"), 1, 2);
			Fill(FastWalks, IP, TEXT("AS_UE4_IP_ZombieWalkFast"), 1, 2);
			Fill(Jogs, IP, TEXT("AS_UE4_IP_ZombieJog"), 1, 3);
			Fill(Runs, IP, TEXT("AS_UE4_IP_ZombieRun"), 1, 7);
			Fill(Sprints, IP, TEXT("AS_UE4_IP_ZombieSprint"), 1, 3);
			Fill(Attacks, IP, TEXT("AS_UE4_IP_ZombieAttack"), 1, 10);
			WalkAttack = Load(IP, TEXT("AS_UE4_IP_ZombieWalkAttack_01"));
			Fill(HitFront, RMH, TEXT("AS_UE4_HitFront"), 1, 4);
			Fill(HitBack, RMH, TEXT("AS_UE4_HitBack"), 1, 2);
			Fill(HitBelly, RMH, TEXT("AS_UE4_HitBelly"), 1, 2);
			Fill(HitLeft, RMH, TEXT("AS_UE4_HitLeft"), 1, 1);
			Fill(HitRight, RMH, TEXT("AS_UE4_HitRight"), 1, 1);
			Fill(HitHeadFront, RMH, TEXT("AS_UE4_HitHeadFront"), 1, 1);
			Fill(ShoulderFrontL, RMH, TEXT("AS_UE4_HitShoulderFrontLeft"), 1, 2);
			Fill(ShoulderFrontR, RMH, TEXT("AS_UE4_HitShoulderFrontRight"), 1, 1);
			Fill(ShoulderBackL, RMH, TEXT("AS_UE4_HitShoulderBackLeft"), 1, 1);
			Fill(ShoulderBackR, RMH, TEXT("AS_UE4_HitShoulderBackRight"), 1, 1);
			One(PelvisL, RMH, TEXT("AS_UE4_HitPelvisLeft"));
			One(PelvisR, RMH, TEXT("AS_UE4_HitPelvisRight"));
			Fill(LegL, RMH, TEXT("AS_UE4_HitLeftLeg"), 1, 1);
			Fill(LegR, RMH, TEXT("AS_UE4_HitRightLeg"), 1, 1);
			Fill(HeavyFront, RMH, TEXT("AS_UE4_HitHeavyFront"), 1, 1);
			Fill(HeavyBack, RMH, TEXT("AS_UE4_HitHeavyBack"), 1, 1);
			Fill(HeavyLeft, RMH, TEXT("AS_UE4_HitHeavyLeft"), 1, 1);
			Fill(HeavyRight, RMH, TEXT("AS_UE4_HitHeavyRight"), 1, 1);
			Fill(KnockBacks, IPH, TEXT("AS_UE4_IP_KnockBack"), 1, 3);
			Fill(DieBack, IPH, TEXT("AS_UE4_IP_DieFallBack"), 1, 2);
			Fill(DieForward, IPH, TEXT("AS_UE4_IP_DieFallForward"), 1, 1);
			Fill(DieLeft, IPH, TEXT("AS_UE4_IP_DieFallLeft"), 1, 3);
			Fill(DieRight, IPH, TEXT("AS_UE4_IP_DieFallRight"), 1, 3);
			One(HeadshotForward, RMH, TEXT("AS_UE4_HeadshotFromForward"));
			One(HeadshotBack, RMH, TEXT("AS_UE4_HeadshotFromBack"));
			One(HeadshotLeft, RMH, TEXT("AS_UE4_HeadshotFromLeft"));
			One(HeadshotRight, RMH, TEXT("AS_UE4_HeadshotFromRight"));
			UAnimSequence* Any = Walks.Num() ? Walks[0] : (Runs.Num() ? Runs[0] : nullptr);
			Skeleton = Any ? Any->GetSkeleton() : nullptr;
			bAvailable = Skeleton != nullptr && Runs.Num() > 0 && HitFront.Num() > 0 && DieBack.Num() > 0;
			// Only these clips get their root pinned (the packs' own clips and the crawl set play as they always did).
			if (bAvailable) { FZSLayeredAnimProxy::RootLockSkeleton.store(Skeleton); }
			UE_LOG(LogZS, Log, TEXT("Mocap zombie set: %s (%d walks, %d runs, %d sprints, %d attacks, %d front hits, %d falls)"),
				bAvailable ? TEXT("loaded") : TEXT("not found"), Walks.Num() + SlowWalks.Num() + FastWalks.Num(), Runs.Num(), Sprints.Num(), Attacks.Num(), HitFront.Num(),
				DieBack.Num() + DieForward.Num() + DieLeft.Num() + DieRight.Num());
		}
	};

	FZSMocapSet& Mocap()
	{
		static FZSMocapSet Set;
		if (!Set.bLoaded)
		{
			Set.LoadAll();
		}
		return Set;
	}

	/** Zombie footfalls and their falloff: rooted, loaded once (preloaded with the meshes so no step hitches a fight). */
	struct FZSZombieSteps
	{
		TArray<USoundBase*> Shuffles, Runs;
		USoundAttenuation* Atten = nullptr;
		bool bLoaded = false;
		void Load()
		{
			bLoaded = true;
			for (int32 i = 1; i <= 4; ++i)
			{
				const FString S = FString::Printf(TEXT("/Game/ZS/Audio/Footsteps/zfs_shuffle_%d.zfs_shuffle_%d"), i, i);
				const FString R = FString::Printf(TEXT("/Game/ZS/Audio/Footsteps/zfs_run_%d.zfs_run_%d"), i, i);
				if (USoundBase* A = LoadObject<USoundBase>(nullptr, *S, nullptr, LOAD_NoWarn | LOAD_Quiet)) { A->AddToRoot(); Shuffles.Add(A); }
				if (USoundBase* A = LoadObject<USoundBase>(nullptr, *R, nullptr, LOAD_NoWarn | LOAD_Quiet)) { A->AddToRoot(); Runs.Add(A); }
			}
			USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
			A->Attenuation.bAttenuate = true;
			A->Attenuation.bSpatialize = true;
			A->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
			A->Attenuation.AttenuationShapeExtents = FVector(140.f);
			A->Attenuation.FalloffDistance = 1900.f;
			A->AddToRoot();
			Atten = A;
		}
	};
	FZSZombieSteps& ZombieSteps()
	{
		static FZSZombieSteps Set;
		if (!Set.bLoaded)
		{
			Set.Load();
		}
		return Set;
	}

	UAnimSequence* PickFrom(const TArray<UAnimSequence*>& From)
	{
		return From.Num() > 0 ? From[FMath::RandRange(0, From.Num() - 1)] : nullptr;
	}
}

static TAutoConsoleVariable<FString> CVarEyeOffset(TEXT("zs.EyeOffset"), TEXT("3.3,11,8.5"),
	TEXT("Glowing zombie eyes, from the head bone in the mesh's own axes: half spread (X), forward (Y), up (Z), in cm."));
static TAutoConsoleVariable<float> CVarEyeUE4Extra(TEXT("zs.EyeUE4Extra"), 6.f, TEXT("Glowing zombie eyes: extra forward offset on UE4-mannequin heads (cm)."));
static TAutoConsoleVariable<float> CVarEyeGlow(TEXT("zs.EyeGlow"), 55.f, TEXT("Glowing zombie eyes: emissive strength (0 = off). Pinpricks, not headlights, under the map's bloom."));

static TAutoConsoleVariable<int32> CVarZSDeathBlend(TEXT("zs.DeathBlend"), 1,
	TEXT("1 = a zombie death plays its clip into the ragdoll over 0.4 s; 0 = straight to ragdoll."));
static TAutoConsoleVariable<int32> CVarDismemberBodies(TEXT("zs.DismemberBodies"), 0,
	TEXT("1 = the dismemberment pack's bodies join the horde (set before the first zombie spawns)."));

static TAutoConsoleVariable<int32> CVarForceIdle(TEXT("zs.ForceIdle"), -1,
	TEXT("Dev: every new zombie stands in this idle clip of its appearance (-1 = a random one)."));

static TAutoConsoleVariable<int32> CVarForceAppearance(TEXT("zs.ForceAppearance"), -1,
	TEXT("Dev: every new zombie uses this appearance index (-1 = the normal weighted pick)."));

namespace
{
	/** The owner's two zombie characters. Each ships its own clips on its own skeleton. */
	TArray<FZSZombieAppearance> BuildAppearances()
	{
		TArray<FZSZombieAppearance> Out;

		FZSZombieAppearance City;
		City.MeshPath = TEXT("/Game/ZombieCity01/Mesh/SK_ZombieCity01.SK_ZombieCity01");
		City.AnimPrefix = TEXT("/Game/ZombieCity01/Animations/Anim_ZombieCity01_");
		City.Idles = { TEXT("Idle1"), TEXT("Idle2"), TEXT("Idle3"), TEXT("Idle4") };
		City.Walks = { TEXT("Walk") };
		City.Run = TEXT("Run");
		City.Rage = TEXT("Rage");
		City.Attacks = { TEXT("Attack1"), TEXT("Attack2"), TEXT("Attack4"), TEXT("Attack5") };   // Attack3 lunges 1.4 m
		City.AttackHitFractions = { 0.45f, 0.45f, 0.5f, 0.45f };
		City.HitReacts = { TEXT("GetHit2"), TEXT("GetHit3"), TEXT("GetHit4") };
		City.Deaths = { TEXT("Death1"), TEXT("Death2"), TEXT("Death3") };
		City.WalkAnimSpeed = 120.f;
		City.RunAnimSpeed = 380.f;
		Out.Add(City);

		FZSZombieAppearance Doctor;
		Doctor.MeshPath = TEXT("/Game/ZombieDoctor/Mesh/SK_ZombieDoctor.SK_ZombieDoctor");
		Doctor.AnimPrefix = TEXT("/Game/ZombieDoctor/Animations/Anim_ZombieDoctor_");
		Doctor.Idles = { TEXT("Idle1"), TEXT("Idle2"), TEXT("Idle3"), TEXT("Idle4") };
		Doctor.Walks = { TEXT("Walk2") };
		Doctor.Run = TEXT("Run");
		Doctor.Rage = TEXT("Rage");
		Doctor.Attacks = { TEXT("Attack1"), TEXT("Attack2"), TEXT("Attack4"), TEXT("Attack5") };
		Doctor.AttackHitFractions = { 0.45f, 0.45f, 0.5f, 0.45f };
		Doctor.HitReacts = { TEXT("GetHit2"), TEXT("GetHit3"), TEXT("GetHit4") };
		Doctor.Deaths = { TEXT("Death1"), TEXT("Death2"), TEXT("Death3") };
		Doctor.WalkAnimSpeed = 80.f;
		Doctor.RunAnimSpeed = 320.f;
		Out.Add(Doctor);

		// The Modular Zombie Dismemberment Pack's bodies (import_dismember_zombies.py): UE5-mannequin skeleton, so they play
		// the UE5 zombie animation pack directly; normal / toxic / burned skins; separate skinned clothes.
		const FString D = TEXT("/Game/ZS_Imported/Zombies/Dismember/");
		auto Ue5 = [&Out, &D](const TCHAR* Body, const TArray<FString>& Outfits)
		{
			FZSZombieAppearance A;
			A.MeshPath = D + Body + TEXT(".") + Body;
			A.AnimPrefix = TEXT("/Game/Zombie_Anim/Animations/");
			A.Idles = { TEXT("A_Zombie_idle_1"), TEXT("A_Zombie_idle_2"), TEXT("A_Zombie_idle_3") };
			A.Walks = { TEXT("A_Zombie_walk_forward"), TEXT("A_Zombie_aggressive_walk_1") };
			A.Run = TEXT("A_Zombie_run_forward");
			A.Rage = TEXT("A_Zombie_Scream_1");
			A.Attacks = { TEXT("A_Zombie_Attack_1"), TEXT("A_Zombie_Attack_3"), TEXT("A_Zombie_Attack_4") };
			A.AttackHitFractions = { 0.4f, 0.4f, 0.45f };
			A.HitReacts = { TEXT("A_Zombie_Hit_reaction_2"), TEXT("A_Zombie_Hit_reaction_4"), TEXT("A_Zombie_Hit_reaction_6") };
			A.WalkAnimSpeed = 90.f;    // measured from the clips' foot travel (they're in place)
			A.RunAnimSpeed = 300.f;
			for (const FString& Outfit : Outfits)
			{
				TArray<FString> Parts;
				Outfit.ParseIntoArray(Parts, TEXT(";"));
				FString Paths;
				for (const FString& P : Parts)
				{
					Paths += D + TEXT("Clothing/SK_Zomb_") + P + TEXT(".SK_Zomb_") + P + TEXT(";");
				}
				A.Outfits.Add(Paths);
			}
			Out.Add(A);
		};
		// The dismemberment pack's bodies render as flat pale skin with glossy black patches (their UDIM skin material
		// doesn't come through), so they stay out of the horde unless zs.DismemberBodies is 1.
		if (IConsoleManager::Get().FindConsoleVariable(TEXT("zs.DismemberBodies")) && IConsoleManager::Get().FindConsoleVariable(TEXT("zs.DismemberBodies"))->GetInt() > 0)
		{
			Ue5(TEXT("SK_Zomb_01_a_full"), { TEXT("01_Tshirt_01;01_Jeans_01"), TEXT("01_Vest_01;01_Jeans_01") });
			Ue5(TEXT("SK_Zomb_01_var_01_full"), { TEXT("01_Vest_01;01_Jeans_01"), TEXT("01_Tshirt_01;01_Jeans_01") });
			Ue5(TEXT("SK_Zomb_01_var_02_full"), { TEXT("01_Jeans_01") });
			Ue5(TEXT("SK_Zomb_01_var_03_full"), { TEXT("01_Tshirt_01;01_Jeans_01") });
			Ue5(TEXT("SK_Zomb_02_a_full"), { TEXT("02_Hoodie_01;02_Pants_02"), TEXT("02_Tshirt_01;02_Shorts_01"), TEXT("02_Vest_01;02_Jeans_01") });
		}
		// The owner's original two characters keep a good share of the horde.
		Out[0].Weight = 3;
		Out[1].Weight = 3;

		return Out;
	}
}

AZSZombieBase::AZSZombieBase()
{
	PrimaryActorTick.bCanEverTick = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(34.f, 90.f);
	// Bullets hit the physics-asset bodies (for head / limb zones), not the capsule.
	Capsule->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	MeshComp->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	MeshComp->SetCollisionObjectType(ECC_PhysicsBody);
	MeshComp->SetCollisionResponseToAllChannels(ECR_Ignore);
	MeshComp->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	MeshComp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	MeshComp->SetGenerateOverlapEvents(false);
	MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
	MeshComp->bEnableUpdateRateOptimizations = true;   // far ones animate at a lower rate (a crowd of a hundred)
	MeshComp->bCastDynamicShadow = true;

	// Attached to the spine / head sockets once the mesh is chosen (ApplyAppearance).
	AimBody = CreateDefaultSubobject<USceneComponent>(TEXT("AimBody"));
	AimBody->SetupAttachment(GetCapsuleComponent());
	AimBody->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	AimHead = CreateDefaultSubobject<USceneComponent>(TEXT("AimHead"));
	AimHead->SetupAttachment(GetCapsuleComponent());
	AimHead->SetRelativeLocation(FVector(0.f, 0.f, 75.f));

	Health = CreateDefaultSubobject<UZSHealthComponent>(TEXT("Health"));

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 360.f, 0.f);
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 220.f;
	Move->MaxAcceleration = 1200.f;
	Move->BrakingDecelerationWalking = 1400.f;
	Move->SetWalkableFloorAngle(50.f);

	AIControllerClass = AZSZombieAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

// =============================================================================================
// Setup
// =============================================================================================

void AZSZombieBase::PreloadMeshes(TArray<TObjectPtr<UObject>>& Out)
{
	// The shared mocap set and the footfalls come in with the meshes (both root themselves): no hitch at the first
	// spawn or the first step.
	Mocap();
	ZombieSteps();
	for (const FZSZombieAppearance& A : BuildAppearances())
	{
		if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *A.MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Out.AddUnique(M);
		}
	}
}

void AZSZombieBase::BeginPlay()
{
	Super::BeginPlay();
	++LiveCount;
	ResetGroundHeight();   // a zombie spawned over a seam falls without ever standing: still rescue it

	ApplyAppearance();
	ApplyTypeDefaults();

	Health->OnDeath.AddDynamic(this, &ThisClass::HandleDeath);

	if (UZSAimAssistSubsystem* Registry = GetWorld()->GetSubsystem<UZSAimAssistSubsystem>())
	{
		Registry->RegisterTarget(this, AimBody, AimHead, 40.f);
	}

	State = EZSZombieState::Spawning;
	StateTime = 0.f;
	StateDuration = FMath::FRandRange(0.3f, 0.8f);
	if (bLurker && ZombieType != EZSZombieType::Boss)
	{
		State = EZSZombieState::Lurking;
		LurkMoveTimer = FMath::FRandRange(1.f, 6.f);
		SetActorRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
	}
}

void AZSZombieBase::UpdateLurk(float DeltaSeconds)
{
	const APawn* Target = GetTarget();
	if (!Target)
	{
		return;
	}
	// Notice: within 4.5 m always; within 16 m if the player is in front of it and in sight; within 9 m in sight
	// anywhere (it hears you).
	LurkCheckTimer -= DeltaSeconds;
	if (LurkCheckTimer <= 0.f)
	{
		LurkCheckTimer = FMath::FRandRange(0.2f, 0.35f);
		const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 60.f);
		const FVector ToPlayer = Target->GetActorLocation() - GetActorLocation();
		const float Dist = ToPlayer.Size2D();
		const float Facing = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToPlayer.GetSafeNormal2D());
		bool bNotice = Dist < 450.f;
		// (Looking for what made a noise, it is harder to creep past: it hears and sees a little further.)
		const float Hear = bInvestigating ? 1100.f : 900.f, See = bInvestigating ? 1900.f : 1600.f;
		if (!bNotice && (Dist < Hear || (Dist < See && Facing > 0.2f)))
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLurkSight), false, this);
			Params.AddIgnoredActor(Target);
			bNotice = !GetWorld()->LineTraceTestByChannel(Eye, Target->GetActorLocation() + FVector(0.f, 0.f, 50.f), ECC_Visibility, Params);
		}
		if (bNotice)
		{
			WakeUp(true);
			return;
		}
	}
	if (bInvestigating)
	{
		// Walk to the noise, stand there a few seconds, give up.
		const double Now = GetWorld()->GetTimeSeconds();
		if (!bInvestigateArrived && FVector::DistSquared2D(GetActorLocation(), InvestigateLoc) < FMath::Square(240.f))
		{
			bInvestigateArrived = true;
			InvestigateUntil = FMath::Min(InvestigateUntil, Now + FMath::FRandRange(3.f, 6.f));
		}
		if (Now > InvestigateUntil)
		{
			bInvestigating = false;
			if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController())) { AI->StopMovement(); }
			LurkMoveTimer = FMath::FRandRange(2.f, 6.f);
			GetCharacterMovement()->MaxWalkSpeed = 55.f * ZSGamePace();
		}
		return;
	}
	// Shuffle about: a few steps somewhere near every so often, at a stagger.
	LurkMoveTimer -= DeltaSeconds;
	if (LurkMoveTimer <= 0.f)
	{
		LurkMoveTimer = FMath::FRandRange(4.f, 10.f);
		if (FMath::FRand() < 0.6f)
		{
			if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
			{
				GetCharacterMovement()->MaxWalkSpeed = 55.f * ZSGamePace();
				const FVector To = GetActorLocation() + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(150.f, 450.f);
				AI->MoveToLocation(To, 40.f, true, true, true, false);
			}
		}
	}
}

void AZSZombieBase::SetDormant(bool bSleep)
{
	if (bSleep == bDormant || (bSleep && State != EZSZombieState::Lurking))
	{
		return;
	}
	bDormant = bSleep;
	SetActorTickEnabled(!bSleep);
	// The body still poses now and then (a frozen never-posed mesh would stand in its bind pose), a few times a
	// second at most; awake it's every frame again.
	GetMesh()->SetComponentTickInterval(bSleep ? FMath::FRandRange(0.2f, 0.35f) : 0.f);
	// Out of the physics scene while asleep (hundreds of posed bodies are what the physics step was waiting on); shots
	// still find it through the skeleton test (TraceZombieBodies), and a hit wakes it.
	GetMesh()->SetCollisionEnabled(bSleep ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	for (USkeletalMeshComponent* C : Clothes)
	{
		if (C) { C->SetComponentTickEnabled(!bSleep); }
	}
	GetCharacterMovement()->SetComponentTickEnabled(!bSleep);
	if (Health) { Health->SetComponentTickEnabled(!bSleep); }
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (bSleep) { AI->StopMovement(); }
		AI->SetActorTickEnabled(!bSleep);
		if (UPathFollowingComponent* PF = AI->GetPathFollowingComponent()) { PF->SetComponentTickEnabled(!bSleep); }
	}
}

void AZSZombieBase::ReturnToLurk()
{
	if (State != EZSZombieState::Chasing || IsBoss() || bAlpha)
	{
		return;
	}
	if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
	{
		AI->StopMovement();
	}
	State = EZSZombieState::Lurking;
	bInvestigating = false;
	StateTime = 0.f;
	LurkCheckTimer = 0.5f;
	LurkMoveTimer = FMath::FRandRange(2.f, 8.f);
	GetCharacterMovement()->MaxWalkSpeed = 55.f * ZSGamePace();
	PickLocomotion(true);
}

void AZSZombieBase::WakeUp(bool bAlertPack)
{
	if (State != EZSZombieState::Lurking)
	{
		return;
	}
	SetDormant(false);
	bInvestigating = false;
	if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
	{
		AI->StopMovement();
	}
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	StateTime = 0.f;
	RepathTimer = 0.f;
	PickLocomotion(false);   // the shamble gives way to its real gait
	if (ZombieType == EZSZombieType::Runner && RageAnim && GetZombieAnim())
	{
		State = EZSZombieState::Enraging;
		StateDuration = GetZombieAnim()->PlayAction(RageAnim, 1.3f, 0.2f, 0.25f) * 0.85f;
		Vocalize(2);
	}
	else
	{
		State = EZSZombieState::Chasing;
		Vocalize(1);
	}
	if (bAlertPack)
	{
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			if (*It != this && It->IsLurking() && FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) < FMath::Square(1100.f))
			{
				It->WakeUp(false);
			}
		}
	}
}

static TAutoConsoleVariable<int32> CVarZSInvestigate(TEXT("zs.Investigate"), 1,
	TEXT("1: lurkers in the outer part of a noise's reach walk over to look instead of knowing where you are. 0: every lurker in reach wakes."));
static TAutoConsoleVariable<int32> CVarZSBloodTrails(TEXT("zs.BloodTrails"), 1,
	TEXT("1: badly wounded zombies drip and leave a trail of blood as they move. 0: off."));

void AZSZombieBase::AlertNoise(UWorld* World, const FVector& Where, float Radius, float WakeFraction)
{
	if (!World)
	{
		return;
	}
	const float WakeSq = FMath::Square(Radius * (CVarZSInvestigate.GetValueOnGameThread() != 0 ? FMath::Clamp(WakeFraction, 0.f, 1.f) : 1.f));
	const float AllSq = FMath::Square(Radius);
	for (TActorIterator<AZSZombieBase> It(World); It; ++It)
	{
		if (!It->IsLurking())
		{
			continue;
		}
		const float D2 = FVector::DistSquared(It->GetActorLocation(), Where);
		if (D2 < WakeSq || (D2 < AllSq && (It->IsCrawling() || It->IsBoss())))
		{
			It->WakeUp(false);   // (the ones that cannot go and look wake as they always did)
		}
		else if (D2 < AllSq)
		{
			It->Investigate(Where);
		}
	}
}

void AZSZombieBase::Investigate(const FVector& Where)
{
	if (State != EZSZombieState::Lurking || IsBoss() || bCrawling)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	// Already on its way to a noise: more noise from the same fight turns it at most every two seconds.
	if (bInvestigating && Now < InvestigateRedirectAt)
	{
		return;
	}
	SetDormant(false);
	const bool bFirst = !bInvestigating;
	bInvestigating = true;
	bInvestigateArrived = false;
	InvestigateRedirectAt = Now + FMath::FRandRange(1.6f, 2.8f);   // (not the whole street re-pathing on one shot)
	InvestigateUntil = Now + FMath::FRandRange(14.f, 20.f);
	InvestigateLoc = Where + FVector(FMath::FRandRange(-220.f, 220.f), FMath::FRandRange(-220.f, 220.f), 0.f);
	// Quicker than the idle shuffle, slower than the hunt: it does not know what it heard.
	GetCharacterMovement()->MaxWalkSpeed = FMath::Clamp(MoveSpeed * 0.6f, 90.f * ZSGamePace(), 170.f * ZSGamePace());
	if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
	{
		AI->MoveToLocation(InvestigateLoc, 110.f, true, true, true, false);
	}
	if (bFirst && FMath::FRand() < 0.2f) { Vocalize(0); }
}

void AZSZombieBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (State != EZSZombieState::Dead)
	{
		--LiveCount;
	}
	if (UWorld* World = GetWorld())
	{
		if (UZSAimAssistSubsystem* Registry = World->GetSubsystem<UZSAimAssistSubsystem>())
		{
			Registry->UnregisterTarget(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

UAnimSequence* AZSZombieBase::LoadAnim(const FString& Name) const
{
	if (Name.IsEmpty())
	{
		return nullptr;
	}
	const FString Package = Appearance.AnimPrefix + Name;
	const FString Path = Package + TEXT(".") + FPaths::GetBaseFilename(Package);
	return LoadObject<UAnimSequence>(nullptr, *Path);
}

UAnimSequence* AZSZombieBase::RandomAnim(const TArray<TObjectPtr<UAnimSequence>>& From) const
{
	return From.Num() > 0 ? From[FMath::RandRange(0, From.Num() - 1)].Get() : nullptr;
}

void AZSZombieBase::ApplyAppearance()
{
	static const TArray<FZSZombieAppearance> Appearances = BuildAppearances();

	// Pick a character that is actually present on this PC (weighted pick first, the rest in random order as fallbacks).
	TArray<int32> Order;
	for (int32 i = 0; i < Appearances.Num(); ++i)
	{
		Order.Insert(i, FMath::RandRange(0, Order.Num()));
	}
	{
		int32 Total = 0;
		for (const FZSZombieAppearance& A : Appearances) { Total += FMath::Max(1, A.Weight); }
		int32 Roll = FMath::RandRange(0, FMath::Max(0, Total - 1));
		for (int32 i = 0; i < Appearances.Num(); ++i)
		{
			Roll -= FMath::Max(1, Appearances[i].Weight);
			if (Roll < 0)
			{
				Order.Remove(i);
				Order.Insert(i, 0);
				break;
			}
		}
		const int32 Forced = CVarForceAppearance.GetValueOnGameThread();
		if (Appearances.IsValidIndex(Forced))
		{
			Order.Remove(Forced);
			Order.Insert(Forced, 0);
		}
	}

	USkeletalMesh* ChosenMesh = nullptr;
	for (const int32 i : Order)
	{
		ChosenMesh = LoadObject<USkeletalMesh>(nullptr, *Appearances[i].MeshPath);
		if (ChosenMesh)
		{
			Appearance = Appearances[i];
			break;
		}
	}
	if (!ChosenMesh)
	{
		UE_LOG(LogZS, Warning, TEXT("No zombie meshes found (ZombieCity01 / ZombieDoctor packs missing) - zombie will be invisible."));
		return;
	}

	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->SetSkeletalMeshAsset(ChosenMesh);
	// Full-resolution skin and clothes from the moment it spawns: the horde is only two bodies' worth of textures, and a
	// zombie that lunges into your face shouldn't still be streaming in blurry mips.
	MeshComp->bForceMipStreaming = true;
	// Without a physics asset a body can't ragdoll: it froze standing when it died. The dismemberment pack's bodies came
	// in without one; they share the UE5 mannequin skeleton, so they use its physics asset.
	if (!MeshComp->GetPhysicsAsset())
	{
		if (UPhysicsAsset* PA = LoadObject<UPhysicsAsset>(nullptr, TEXT("/Game/Zombie_Anim/demo/Characters/Mannequins/Rigs/PA_Mannequin.PA_Mannequin"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			MeshComp->SetPhysicsAsset(PA, true);
		}
		else
		{
			UE_LOG(LogZS, Warning, TEXT("%s has no physics asset - its corpses can't ragdoll"), *ChosenMesh->GetName());
		}
	}
	MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	MeshComp->SetAnimInstanceClass(UZSZombieAnimInstance::StaticClass());
	AimBody->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("spine_03"));
	AimHead->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
	AddGlowingEyes();

	// Random skin (Skin1..3): every material ends in _Skin1, swap the number.
	const int32 Skin = FMath::RandRange(1, 3);
	if (Skin != 1)
	{
		for (int32 Slot = 0; Slot < MeshComp->GetNumMaterials(); ++Slot)
		{
			if (const UMaterialInterface* Current = MeshComp->GetMaterial(Slot))
			{
				const FString CurrentPath = Current->GetPathName();
				const FString NewPath = CurrentPath.Replace(TEXT("_Skin1"), *FString::Printf(TEXT("_Skin%d"), Skin));
				if (NewPath != CurrentPath)
				{
					if (UMaterialInterface* Variant = LoadObject<UMaterialInterface>(nullptr, *NewPath))
					{
						MeshComp->SetMaterial(Slot, Variant);
					}
				}
			}
		}
	}

	// Clothes: one of the character's outfits, each piece following the body's pose.
	if (Appearance.Outfits.Num() > 0)
	{
		TArray<FString> Pieces;
		Appearance.Outfits[FMath::RandRange(0, Appearance.Outfits.Num() - 1)].ParseIntoArray(Pieces, TEXT(";"));
		for (const FString& Path : Pieces)
		{
			USkeletalMesh* Cloth = LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Cloth)
			{
				continue;
			}
			USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
			C->SetupAttachment(MeshComp);
			C->SetSkeletalMeshAsset(Cloth);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			C->SetGenerateOverlapEvents(false);
			C->SetCastShadow(false);                       // the body's shadow covers it; 30 zombies x 2 garments of shadow cost
			C->bUseBoundsFromLeaderPoseComponent = true;   // no per-garment bounds update
			C->bForceMipStreaming = true;
			C->RegisterComponent();
			C->SetLeaderPoseComponent(MeshComp);
			Clothes.Add(C);
		}
	}

	for (const FString& Name : Appearance.Attacks) { if (UAnimSequence* A = LoadAnim(Name)) { AttackAnims.Add(A); } }
	for (const FString& Name : Appearance.HitReacts) { if (UAnimSequence* A = LoadAnim(Name)) { HitAnims.Add(A); } }
	for (const FString& Name : Appearance.Deaths) { if (UAnimSequence* A = LoadAnim(Name)) { DeathAnims.Add(A); } }
	RageAnim = LoadAnim(Appearance.Rage);
	PackAttackCount = AttackAnims.Num();   // the pack's own swings; the mocap ones go after them

	// Bodies on the UE4 mannequin skeleton (the owner's two character packs) get the shared mocap set on top: the
	// skeletons share bone names, so the clips play once the mocap skeleton is registered as compatible.
	if (Appearance.AnimPrefix.Contains(TEXT("ZombieCity01")) || Appearance.AnimPrefix.Contains(TEXT("ZombieDoctor")))
	{
		const FZSMocapSet& M = Mocap();
		USkeleton* Mine = ChosenMesh->GetSkeleton();
		if (M.bAvailable && Mine && M.Skeleton)
		{
			if (Mine != M.Skeleton && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(M.Skeleton)))
			{
				Mine->AddCompatibleSkeleton(M.Skeleton);
			}
			bMocap = true;
			// Ten more swings, cut to the same length as the pack's own (StartAttack caps the duration).
			for (UAnimSequence* A : M.Attacks)
			{
				AttackAnims.Add(A);
				Appearance.AttackHitFractions.Add(0.45f);
			}
		}
	}

	if (UZSZombieAnimInstance* Anim = GetZombieAnim())
	{
		const int32 ForcedIdle = CVarForceIdle.GetValueOnGameThread();
		const FString& IdleName = Appearance.Idles.Num()
			? Appearance.Idles[Appearance.Idles.IsValidIndex(ForcedIdle) ? ForcedIdle : FMath::RandRange(0, Appearance.Idles.Num() - 1)] : FString();
		const FString& WalkName = Appearance.Walks.Num() ? Appearance.Walks[FMath::RandRange(0, Appearance.Walks.Num() - 1)] : FString();
		IdleAnim = LoadAnim(IdleName);
		Anim->SetLocomotion(IdleAnim, LoadAnim(WalkName), LoadAnim(Appearance.Run), Appearance.WalkAnimSpeed, Appearance.RunAnimSpeed);
	}
}

void AZSZombieBase::PickLocomotion(bool bLurk)
{
	UZSZombieAnimInstance* Anim = GetZombieAnim();
	const FZSMocapSet& M = Mocap();
	if (!Anim || !bMocap || !M.bAvailable || bCrawling || IsBoss())
	{
		return;
	}
	const FString& PackWalkName = Appearance.Walks.Num() ? Appearance.Walks[FMath::RandRange(0, Appearance.Walks.Num() - 1)] : FString();
	UAnimSequence* PackWalk = LoadAnim(PackWalkName);
	UAnimSequence* PackRun = LoadAnim(Appearance.Run);
	UAnimSequence* WalkClip = PackWalk;
	UAnimSequence* RunClip = PackRun;
	float WalkSpd = Appearance.WalkAnimSpeed, RunSpd = Appearance.RunAnimSpeed;
	// Authored ground speeds of the mocap clips (rough, from their stride; the play rate is matched to the real speed).
	const float SlowWalkSpd = 60.f, WalkSpdM = 105.f, FastWalkSpd = 160.f, JogSpd = 240.f, RunSpdM = 380.f, SprintSpd = 470.f;
	if (bLurk)
	{
		// Standing about and shuffling a few steps: the slow shamble, whatever the zombie will do once it wakes.
		if (UAnimSequence* S = PickFrom(M.SlowWalks)) { WalkClip = S; WalkSpd = SlowWalkSpd; }
	}
	else if (ZombieType == EZSZombieType::Runner)
	{
		if (UAnimSequence* W = PickFrom(M.FastWalks)) { WalkClip = W; WalkSpd = FastWalkSpd; }   // for when it's slowed
		const bool bSprint = M.Sprints.Num() > 0 && (bAlpha || FMath::FRand() < 0.3f);
		if (bSprint) { RunClip = PickFrom(M.Sprints); RunSpd = SprintSpd; }
		else if (FMath::FRand() < 0.65f) { if (UAnimSequence* R = PickFrom(M.Runs)) { RunClip = R; RunSpd = RunSpdM; } }
	}
	else if (bJogger)
	{
		if (UAnimSequence* J = PickFrom(M.Jogs)) { WalkClip = J; WalkSpd = JogSpd; }
		if (UAnimSequence* R = PickFrom(M.Runs)) { RunClip = R; RunSpd = RunSpdM; }
	}
	else
	{
		// Walkers: the pack's own walk a third of the time, else a mocap walk that suits the pace they were dealt.
		const float R = FMath::FRand();
		if (R >= 0.33f)
		{
			if (MoveSpeed >= 150.f) { if (UAnimSequence* W = PickFrom(M.FastWalks)) { WalkClip = W; WalkSpd = FastWalkSpd; } }
			else if (UAnimSequence* W = PickFrom(M.Walks)) { WalkClip = W; WalkSpd = WalkSpdM; }
		}
		if (UAnimSequence* Run = PickFrom(M.Runs)) { RunClip = Run; RunSpd = RunSpdM; }
	}
	Anim->SetLocomotion(IdleAnim, WalkClip, RunClip, WalkSpd, RunSpd);
}

UAnimSequence* AZSZombieBase::PickHitReact(float Damage, bool& bOutKnockBack) const
{
	bOutKnockBack = false;
	const FZSMocapSet& M = Mocap();
	if (!bMocap || !M.bAvailable || LastHitBone == NAME_None)
	{
		return RandomAnim(HitAnims);
	}
	// The shot's travel in the body's frame: X > 0 means it travelled the way the zombie faces (hit from behind);
	// Y > 0 means it travelled to the zombie's right, so it came in through the left side.
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(LastHitDirection.GetSafeNormal());
	const bool bFromFront = Local.X < -0.5f, bFromBack = Local.X > 0.5f;
	const bool bFromLeft = !bFromFront && !bFromBack && Local.Y > 0.f;
	const bool bFromRight = !bFromFront && !bFromBack && Local.Y <= 0.f;
	if (Damage >= 85.f && bFromFront && M.KnockBacks.Num() > 0)
	{
		bOutKnockBack = true;   // a point-blank blast takes it off its feet
		return PickFrom(M.KnockBacks);
	}
	if (Damage >= 45.f)
	{
		UAnimSequence* Heavy = bFromBack ? PickFrom(M.HeavyBack) : (bFromLeft ? PickFrom(M.HeavyLeft) : (bFromRight ? PickFrom(M.HeavyRight) : PickFrom(M.HeavyFront)));
		if (Heavy) { return Heavy; }
	}
	const FString B = LastHitBone.ToString().ToLower();
	const bool bLeftBone = B.EndsWith(TEXT("_l"));
	UAnimSequence* Pick = nullptr;
	if (B.Contains(TEXT("head")) || B.Contains(TEXT("neck")))
	{
		Pick = bFromFront || bFromLeft || bFromRight ? PickFrom(M.HitHeadFront) : PickFrom(M.HitBack);
	}
	else if (B.StartsWith(TEXT("thigh")) || B.StartsWith(TEXT("calf")) || B.StartsWith(TEXT("foot")))
	{
		Pick = bLeftBone ? PickFrom(M.LegL) : PickFrom(M.LegR);
	}
	else if (B.StartsWith(TEXT("pelvis")))
	{
		Pick = bFromLeft ? PickFrom(M.PelvisL) : (bFromRight ? PickFrom(M.PelvisR) : PickFrom(Local.Y > 0.f ? M.PelvisL : M.PelvisR));
	}
	else if (B.StartsWith(TEXT("clavicle")) || B.StartsWith(TEXT("upperarm")))
	{
		Pick = bLeftBone ? (bFromBack ? PickFrom(M.ShoulderBackL) : PickFrom(M.ShoulderFrontL)) : (bFromBack ? PickFrom(M.ShoulderBackR) : PickFrom(M.ShoulderFrontR));
	}
	else if (B == TEXT("spine_01") && bFromFront && M.HitBelly.Num() > 0)
	{
		Pick = PickFrom(M.HitBelly);
	}
	if (!Pick)
	{
		Pick = bFromBack ? PickFrom(M.HitBack) : (bFromLeft ? PickFrom(M.HitLeft) : (bFromRight ? PickFrom(M.HitRight) : PickFrom(M.HitFront)));
	}
	return Pick ? Pick : RandomAnim(HitAnims);
}

UAnimSequence* AZSZombieBase::PickDeathClip() const
{
	const FZSMocapSet& M = Mocap();
	// The pack's own deaths stay in the mix a quarter of the time.
	if (!bMocap || !M.bAvailable || FMath::FRand() < 0.25f || LastHitDirection.IsNearlyZero())
	{
		return RandomAnim(DeathAnims);
	}
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(LastHitDirection.GetSafeNormal());
	const bool bFromFront = Local.X < -0.5f, bFromBack = Local.X > 0.5f;
	const bool bFromLeft = !bFromFront && !bFromBack && Local.Y > 0.f;
	UAnimSequence* Pick = nullptr;
	if (bLastHitHead)
	{
		Pick = bFromFront ? PickFrom(M.HeadshotForward) : (bFromBack ? PickFrom(M.HeadshotBack) : (bFromLeft ? PickFrom(M.HeadshotLeft) : PickFrom(M.HeadshotRight)));
	}
	if (!Pick)
	{
		// Falls away from the shot: hit from the front it goes over backwards, hit through the left side it falls right.
		Pick = bFromFront ? PickFrom(M.DieBack) : (bFromBack ? PickFrom(M.DieForward) : (bFromLeft ? PickFrom(M.DieRight) : PickFrom(M.DieLeft)));
	}
	return Pick ? Pick : RandomAnim(DeathAnims);
}

void AZSZombieBase::TickFootsteps(float DeltaSeconds)
{
	if (State == EZSZombieState::Dead || bCrawling || IsBoss() || VaultTime >= 0.f)
	{
		return;
	}
	const float Speed = GetVelocity().Size2D();
	if (Speed < 30.f || !GetCharacterMovement()->IsMovingOnGround())
	{
		StepTimer = FMath::Min(StepTimer, 0.12f);
		return;
	}
	const APawn* Player = GetTarget();
	const float Dist2 = Player ? FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation()) : 1.e12f;
	if (Dist2 > FMath::Square(2050.f))   // past the falloff (140 + 1900): silent, and it would only eat the budget
	{
		return;
	}
	StepTimer -= DeltaSeconds;
	if (StepTimer > 0.f)
	{
		return;
	}
	const bool bRunning = Speed > 240.f;
	StepTimer = FMath::Clamp((bRunning ? 115.f : 72.f) / Speed, 0.2f, 0.9f);
	// A crowd shares a budget: at most six footfalls a quarter second, the nearest first by luck.
	static double Window = 0.0;
	static int32 InWindow = 0;
	const double Now = FPlatformTime::Seconds();
	if (Now - Window > 0.25) { Window = Now; InWindow = 0; }
	if (++InWindow > 6)
	{
		return;
	}
	const FZSZombieSteps& Steps = ZombieSteps();
	USoundAttenuation* Atten = Steps.Atten;
	const TArray<USoundBase*>& Pool = bRunning ? Steps.Runs : Steps.Shuffles;
	if (Pool.Num() == 0)
	{
		return;
	}
	const float Volume = (bRunning ? 0.7f : 0.42f) * (ZombieType == EZSZombieType::Brute ? 1.5f : 1.f) * (bAlpha ? 1.2f : 1.f);
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.f);
	UGameplayStatics::PlaySoundAtLocation(this, Pool[FMath::RandRange(0, Pool.Num() - 1)], Feet, Volume, FMath::FRandRange(0.9f, 1.1f), 0.f, Atten);
}

void AZSZombieBase::ApplyTypeDefaults()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (ZombieType == EZSZombieType::Runner)
	{
		Health->MaxHealth = RunnerHealth * HealthMultiplier;
		MoveSpeed = FMath::FRandRange(RunnerSpeedRange.X, RunnerSpeedRange.Y) * SpeedMultiplier;
		Move->RotationRate = FRotator(0.f, 620.f, 0.f);
		Move->MaxAcceleration = 2400.f;
	}
	else
	{
		Health->MaxHealth = WalkerHealth * HealthMultiplier;
		MoveSpeed = (bJogger ? FMath::FRandRange(205.f, 255.f) : FMath::FRandRange(WalkerSpeedRange.X, WalkerSpeedRange.Y)) * SpeedMultiplier;
	}
	switch (ZombieType)
	{
	case EZSZombieType::Crawler:
		Health->MaxHealth = 55.f * HealthMultiplier;
		break;
	case EZSZombieType::Exploder:
		Health->MaxHealth = 70.f * HealthMultiplier;
		MoveSpeed *= 1.15f;
		break;
	case EZSZombieType::Spitter:
		Health->MaxHealth = 65.f * HealthMultiplier;
		SpecialCooldown = 2.f;
		break;
	case EZSZombieType::Brute:
		Health->MaxHealth = 700.f * HealthMultiplier;
		MoveSpeed = FMath::FRandRange(130.f, 160.f) * SpeedMultiplier;
		AttackDamage = 55.f;
		AttackRange = 175.f;
		FlinchChance = 0.f;
		DeathImpulse = 3000.f;
		SpecialCooldown = 4.f;
		break;
	case EZSZombieType::Screamer:
		Health->MaxHealth = 80.f * HealthMultiplier;
		SpecialCooldown = 3.f;
		break;
	case EZSZombieType::Boss:
		ApplyBossDefaults();
		break;
	default:
		break;
	}
	if (bAlpha)
	{
		bArmored = true;
		Health->MaxHealth *= 2.2f;
		MoveSpeed *= 1.08f;
		AttackDamage *= 1.3f;
		FlinchChance *= 0.3f;
	}
	// Plated: as much armour again as health, and all of a body shot goes into it while it lasts.
	Health->MaxArmor = bArmored ? Health->MaxHealth : 0.f;
	Health->ArmorAbsorption = bArmored ? 1.f : Health->ArmorAbsorption;
	Health->Revive();   // apply the new max
	Move->MaxWalkSpeed = MoveSpeed;
	ApplySpecialLook();
	PickLocomotion(bLurker);   // now that the type and pace are known
}

UZSZombieAnimInstance* AZSZombieBase::GetZombieAnim() const
{
	return Cast<UZSZombieAnimInstance>(GetMesh()->GetAnimInstance());
}

APawn* AZSZombieBase::GetTarget() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

// =============================================================================================
// Behaviour
// =============================================================================================

void AZSZombieBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EZSZombieState::Dead)
	{
		UpdateRagdollBlend(DeltaSeconds);
		return;
	}

	StateTime += DeltaSeconds;
	FlinchTimer = FMath::Max(0.f, FlinchTimer - DeltaSeconds);
	UpdatePhysicalHit(DeltaSeconds);
	if (const float Now = GetWorld()->GetTimeSeconds(); Now >= NextVocalTime)
	{
		if (NextVocalTime > 0.f)
		{
			Vocalize(ZombieType == EZSZombieType::Runner && !IsLurking() && FMath::FRand() < 0.5f ? 2 : 0);
		}
		NextVocalTime = Now + FMath::FRandRange(3.f, 8.5f);
	}
	TickFootsteps(DeltaSeconds);
	TickBleed(DeltaSeconds);
	TickEyes(DeltaSeconds);

	// Fell out of the level (through a seam, or squeezed through a floor): put it back at a spawn point, or the round
	// waits forever for a zombie falling under the map.
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		GroundZ = GetActorLocation().Z;
		bHasGroundZ = true;
	}
	else if (bHasGroundZ && VaultTime < 0.f && GetActorLocation().Z < GroundZ - 2000.f)
	{
		bHasGroundZ = false;
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>();
		UE_LOG(LogZS, Warning, TEXT("Zombie %s fell out of the level at %s"), *GetName(), *GetActorLocation().ToCompactString());
		if (!GM || !GM->GetRoundManager() || !GM->GetRoundManager()->RelocateStraggler(this, true))
		{
			if (UZSHealthComponent* HC = UZSHealthComponent::FindOn(this)) { HC->Kill(nullptr, nullptr); }
		}
		return;
	}
	if (IsBoss())
	{
		UpdateBoss(DeltaSeconds);
		if (BossAction != EZSBossAction::None)
		{
			return;
		}
	}
	UpdateSpecial(DeltaSeconds);
	if (SpecialTime >= 0.f)
	{
		return;   // a special action (spit, scream, fuse) owns this frame
	}

	switch (State)
	{
	case EZSZombieState::Spawning:
		if (StateTime >= StateDuration)
		{
			if (ZombieType == EZSZombieType::Runner && RageAnim && FMath::FRand() < 0.7f)
			{
				State = EZSZombieState::Enraging;
				StateTime = 0.f;
				StateDuration = GetZombieAnim() ? GetZombieAnim()->PlayAction(RageAnim, 1.3f, 0.2f, 0.25f) * 0.85f : 0.f;
			}
			else
			{
				State = EZSZombieState::Chasing;
				StateTime = 0.f;
			}
		}
		break;

	case EZSZombieState::Enraging:
		FaceTarget(DeltaSeconds, 5.f);
		if (StateTime >= StateDuration)
		{
			State = EZSZombieState::Chasing;
			StateTime = 0.f;
		}
		break;

	case EZSZombieState::Chasing:
		UpdateChase(DeltaSeconds);
		break;

	case EZSZombieState::Attacking:
		UpdateAttack(DeltaSeconds);
		break;

	case EZSZombieState::Staggered:
		if (StateTime >= StateDuration)
		{
			State = EZSZombieState::Chasing;
			StateTime = 0.f;
			RepathTimer = 0.f;
			// The longer mocap reactions hand back to the stride here rather than playing out over moving legs.
			if (UZSZombieAnimInstance* Anim = GetZombieAnim()) { Anim->StopAction(0.22f); }
		}
		break;

	case EZSZombieState::Lurking:
		UpdateLurk(DeltaSeconds);
		break;

	default:
		break;
	}
}

void AZSZombieBase::UpdateChase(float DeltaSeconds)
{
	APawn* Target = GetTarget();
	if (!Target)
	{
		return;
	}

	if (UpdateBarricade(DeltaSeconds))
	{
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const float Dist2D = ToTarget.Size2D();
	if (TrySpecialAction(Dist2D, Target))
	{
		return;
	}
	const bool bInReach = Dist2D <= AttackRange && FMath::Abs(ToTarget.Z) < (bCrawling ? 160.f : 130.f);
	if (bInReach && CanReachTarget(Target))
	{
		WallBlockedTime = 0.f;
		StartAttack();
		return;
	}
	// Within reach but a wall between (the player just outside the start room): it used to stand and swing at the wall
	// forever and the round never ended. Keep pathing round; if that gets nowhere, the straggler rescue below moves it.
	WallBlockedTime = Dist2D < 700.f && GetVelocity().Size2D() < 60.f && !CanReachTarget(Target) ? WallBlockedTime + DeltaSeconds : 0.f;   // standing still, not walking round a corner

	// Stragglers: no real progress towards the player for a while (stuck on debris, lost behind a wall) -> the round
	// manager moves them to a fresh spawn point out of view.
	UZSPackSubsystem* Pack = (!bCrawling && !IsBoss()) ? GetWorld()->GetSubsystem<UZSPackSubsystem>() : nullptr;
	if (Pack && Pack->IsStalking(this))
	{
		// Hanging back on purpose is not "stuck": the straggler rescue must not move it. Standing, it watches you.
		ProgressTimer = 0.f;
		ProgressStartDist = Dist2D;
		WatchingUntil = GetWorld()->GetTimeSeconds() + 0.4;
		if (GetVelocity().SizeSquared2D() < FMath::Square(25.f))
		{
			FaceTarget(DeltaSeconds, 4.f);
		}
	}
	ProgressTimer += DeltaSeconds;
	if (ProgressTimer >= 8.f)
	{
		const bool bNoProgress = (Dist2D > 700.f && Dist2D > ProgressStartDist - 150.f) || WallBlockedTime > 7.f;
		ProgressTimer = 0.f;
		ProgressStartDist = Dist2D;
		NoProgressStrikes = bNoProgress ? NoProgressStrikes + 1 : 0;
		if (bNoProgress && IsBoss() && NoProgressStrikes >= 2)
		{
			// The Abomination is too big for the compound's doors and windows: after ~16 s getting nowhere it bursts in
			// somewhere it can reach you (a reachable spot 6-14 m from you), or the boss round never ends.
			if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
			{
				FCollisionObjectQueryParams Walls(ECC_WorldStatic);
				FCollisionQueryParams WQ(SCENE_QUERY_STAT(ZSBossBurst), false, this);
				WQ.AddIgnoredActor(Target);
				for (int32 Try = 0; Try < 32; ++Try)
				{
					FNavLocation Spot;
					// In the same space as you: in sight, not behind a wall (the NavMesh runs through the boarded windows,
					// so "reachable" alone put it in the street again).
					if (Nav->GetRandomReachablePointInRadius(Target->GetActorLocation(), 1400.f, Spot) &&
						FVector::Dist2D(Spot.Location, Target->GetActorLocation()) > 600.f &&
						!GetWorld()->LineTraceTestByObjectType(Spot.Location + FVector(0.f, 0.f, 120.f), Target->GetActorLocation() + FVector(0.f, 0.f, 40.f), Walls, WQ) &&
						TeleportTo(Spot.Location + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f), (Target->GetActorLocation() - Spot.Location).Rotation()))
					{
						NoProgressStrikes = 0;
						ProgressStartDist = 1.e9f;
						UE_LOG(LogZS, Log, TEXT("Boss stuck - burst in at %s"), *GetActorLocation().ToCompactString());
						if (APawn* P = Cast<APawn>(Target)) { AZSHUD::Toast(P, NSLOCTEXT("ZS", "BossBurst", "THE ABOMINATION BREAKS THROUGH!")); }
						return;
					}
				}
			}
		}
		if (bNoProgress && !IsBoss())
		{
			// Pressed against a boarded window from outside (the NavMesh runs through the windows, so a street zombie's
			// path can end at one): take that window and climb in like the window spawns do.
			for (TActorIterator<AZSBarricade> It(GetWorld()); It; ++It)
			{
				const FVector Rel = GetActorLocation() - It->GetActorLocation();
				if (Rel.Size2D() < 350.f && FVector::DotProduct(Rel.GetSafeNormal2D(), It->GetActorForwardVector()) > 0.2f)
				{
					Barricade = *It;
					BarricadeBestDist = 1.e9f;
					BarricadeStuck = 0.f;
					ProgressStartDist = 1.e9f;
					return;
				}
			}
			if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
			{
				// Out of view: move it right away. Stuck in plain sight for ~24 s (snagged on rubble you can see through a
				// window): move it anyway, or the round never ends.
				if (GM->GetRoundManager() && GM->GetRoundManager()->RelocateStraggler(this, NoProgressStrikes >= 3))
				{
					ProgressStartDist = 1.e9f;
					RepathTimer = 0.f;
					return;
				}
			}
		}
	}

	RepathTimer -= DeltaSeconds;
	if (RepathTimer <= 0.f)
	{
		RepathTimer = ZombieType == EZSZombieType::Runner ? 0.25f : 0.45f;
		AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController());
		// The pack may hand this one an approach slot beside the player (or a stalking spot) instead of the player's
		// feet; a slot the NavMesh cannot reach falls back to the plain chase.
		FVector PackGoal = FVector::ZeroVector;
		float PackAccept = 0.f;
		bPackGoal = Pack && Pack->GetChaseGoal(this, Target, PackGoal, PackAccept);
		bool bPathed = false;
		if (bPackGoal)
		{
			PackGoalLoc = PackGoal;
			bPathed = AI && AI->ChaseLocation(PackGoal, PackAccept);
			bPackGoal = bPathed;
		}
		if (!bPathed)
		{
			bPathed = AI && AI->ChaseActor(Target, AttackRange * 0.5f);
		}
		bDirectChase = !bPathed;   // no NavMesh here: steer straight at the player (bPackGoal is false by now)
	}

	// No NavMesh in this level (or no path): steer straight at the player, sliding along walls when blocked.
	if (bDirectChase)
	{
		const FVector Want = ToTarget.GetSafeNormal2D();
		if (SidestepTime > 0.f)
		{
			SidestepTime -= DeltaSeconds;
			AddMovementInput((SidestepDir + Want * 0.25f).GetSafeNormal2D());
		}
		else
		{
			AddMovementInput(Want);
			const float Speed = GetVelocity().Size2D();
			StuckTime = Speed < MoveSpeed * 0.3f ? StuckTime + DeltaSeconds : 0.f;
			if (StuckTime > 0.5f)
			{
				// Pick the side with more free space.
				StuckTime = 0.f;
				const FVector Right = FVector::CrossProduct(FVector::UpVector, Want);
				FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSZombieSidestep), false, this);
				const FVector Eye = GetActorLocation();
				FHitResult HitR, HitL;
				const bool bR = GetWorld()->LineTraceSingleByChannel(HitR, Eye, Eye + Right * 400.f, ECC_Visibility, Params);
				const bool bL = GetWorld()->LineTraceSingleByChannel(HitL, Eye, Eye - Right * 400.f, ECC_Visibility, Params);
				const float FreeR = bR ? HitR.Distance : 400.f;
				const float FreeL = bL ? HitL.Distance : 400.f;
				SidestepDir = (FreeR >= FreeL ? Right : -Right);
				SidestepTime = FMath::FRandRange(0.8f, 1.4f);
			}
		}
	}
}

bool AZSZombieBase::UpdateBarricade(float DeltaSeconds)
{
	AZSBarricade* B = Barricade.Get();
	if (!B)
	{
		return false;
	}
	UCharacterMovementComponent* Move = GetCharacterMovement();
	AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController());

	// Climbing through: a scripted arc over the sill with collision off.
	if (VaultTime >= 0.f)
	{
		const float Duration = ZombieType == EZSZombieType::Runner ? 0.55f : 0.9f;
		VaultTime += DeltaSeconds;
		const float A = FMath::Clamp(VaultTime / Duration, 0.f, 1.f);
		const FVector Sill = B->GetSillPoint();
		const FVector End = B->GetInsidePoint();
		const FVector P = FMath::Lerp(FMath::Lerp(VaultStart, Sill, A), FMath::Lerp(Sill, End, A), A);   // quadratic bezier
		// Head-first dive: a standing body can't fit a 1.5 m window (it used to clip through the wall above it), so the
		// zombie pitches forward almost flat over the sill and rights itself as it lands.
		const float Dive = FMath::Sin(A * PI);
		const float Yaw = (B->GetInsidePoint() - B->GetOutsidePoint()).Rotation().Yaw;
		SetActorLocationAndRotation(P, FRotator(-72.f * Dive, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (A >= 1.f)
		{
			SetActorRotation(FRotator(0.f, Yaw, 0.f));
			VaultTime = -1.f;
			Barricade = nullptr;
			GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			// Land clear of the sill, the jambs and anyone else who just came through: collision coming back on inside
			// them could push the body down through the floor.
			FVector Land = GetActorLocation();
			bool bLanded = GetWorld()->FindTeleportSpot(this, Land, GetActorRotation());
			const FVector In = (B->GetInsidePoint() - B->GetOutsidePoint()).GetSafeNormal2D();
			for (float Push = 60.f; !bLanded && Push <= 180.f; Push += 60.f)
			{
				Land = End + In * Push;   // further into the room, clear of whoever is in the way
				bLanded = GetWorld()->FindTeleportSpot(this, Land, GetActorRotation());
			}
			if (bLanded)
			{
				SetActorLocation(Land, false, nullptr, ETeleportType::TeleportPhysics);
			}
			ResetGroundHeight();
			Move->SetMovementMode(MOVE_Walking);
			RepathTimer = 0.f;
			ProgressStartDist = 1.e9f;
			ProgressTimer = 0.f;
		}
		return true;
	}

	const FVector Out = B->GetOutsidePoint();
	const FVector ToOut = Out - GetActorLocation();
	if (ToOut.Size2D() > 60.f)
	{
		// Snagged on the way to the window (rubble, a car, a lamp post outside): after a few seconds without getting
		// closer, snap to it. (This used to test speed, so a zombie sliding along a pole never counted as stuck.)
		const float D = ToOut.Size2D();
		if (D < BarricadeBestDist - 30.f)
		{
			BarricadeBestDist = D;
			BarricadeStuck = 0.f;
		}
		else
		{
			BarricadeStuck += DeltaSeconds;
		}
		if (BarricadeStuck > 4.f)
		{
			BarricadeStuck = 0.f;
			BarricadeBestDist = 1.e9f;
			const FRotator Face(0.f, (B->GetInsidePoint() - Out).Rotation().Yaw, 0.f);
			if (!TeleportTo(Out, Face))
			{
				// The swept teleport fails when the spot outside is in rubble: place it anyway - it rips the boards and
				// dives through with collision off, so a little overlap there doesn't matter (it used to wait forever).
				SetActorLocationAndRotation(Out, Face, false, nullptr, ETeleportType::TeleportPhysics);
			}
			return true;
		}
		RepathTimer -= DeltaSeconds;
		if (RepathTimer <= 0.f)
		{
			RepathTimer = 0.5f;
			bDirectChase = !(AI && AI->MoveToLocation(Out, 25.f, false, true, false, true) != EPathFollowingRequestResult::Failed);
		}
		if (bDirectChase)
		{
			AddMovementInput(ToOut.GetSafeNormal2D());
		}
		return true;
	}

	// At the window: face in, rip the boards off one at a time, then climb through.
	if (AI) { AI->StopMovement(); }
	const FRotator Want(0.f, (B->GetInsidePoint() - GetActorLocation()).Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, DeltaSeconds, 8.f));
	if (B->HasBoards())
	{
		TearTimer -= DeltaSeconds;
		if (TearTimer <= 0.f)
		{
			TearTimer = ZombieType == EZSZombieType::Runner ? 1.1f : (ZombieType == EZSZombieType::Brute ? 0.8f : 1.7f);
			if (UZSZombieAnimInstance* Anim = GetZombieAnim())
			{
				if (UAnimSequence* Swipe = RandomAnim(AttackAnims))
				{
					Anim->PlayAction(Swipe, 1.4f, 0.08f, 0.15f);
				}
			}
			B->TearBoard(this);
		}
		return true;
	}
	const double ClimbNow = GetWorld()->GetTimeSeconds();
	if (ClimbNow < B->ClimbFreeAt)
	{
		return true;   // someone is coming through: wait at the window
	}
	B->ClimbFreeAt = ClimbNow + (ZombieType == EZSZombieType::Runner ? 0.55 : 0.9) + 0.35;
	UE_LOG(LogZS, Log, TEXT("Zombie %s climbing in through %s"), *GetName(), *B->GetName());
	BarricadeBestDist = 1.e9f;
	BarricadeStuck = 0.f;
	VaultTime = 0.f;
	VaultStart = GetActorLocation();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	return true;
}

void AZSZombieBase::Vocalize(int32 Kind)
{
	static const TCHAR* Names[] = { TEXT("Groan"), TEXT("Snarl"), TEXT("Scream"), TEXT("Death") };
	static const int32 Counts[] = { 6, 4, 3, 3 };
	static TArray<USoundBase*> Sounds[4];   // rooted: a static strong pointer would be released after the object system shut down
	static USoundAttenuation* Atten = nullptr;
	static bool bLoaded = false;
	static double Slots[6] = { 0, 0, 0, 0, 0, 0 };
	if (!bLoaded)
	{
		bLoaded = true;
		for (int32 K = 0; K < 4; ++K)
		{
			for (int32 i = 1; i <= Counts[K]; ++i)
			{
				const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/ZombieVoices/ZV_%s_%d.ZV_%s_%d"), Names[K], i, Names[K], i);
				if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { S->AddToRoot(); Sounds[K].Add(S); }
			}
		}
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
		A->Attenuation.bAttenuate = true;
		A->Attenuation.bSpatialize = true;
		A->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		A->Attenuation.AttenuationShapeExtents = FVector(250.f);
		A->Attenuation.FalloffDistance = 2600.f;
		A->AddToRoot();
		Atten = A;
	}
	if (!Sounds[Kind].Num() || (Kind == 0 && FVector::DistSquared(GetActorLocation(), UGameplayStatics::GetPlayerPawn(this, 0) ? UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation() : GetActorLocation()) > FMath::Square(3200.f)))
	{
		return;
	}
	// Share a few voices across the horde; snarls and death rattles may take the oldest one.
	const double Now = FPlatformTime::Seconds();
	int32 Free = INDEX_NONE;
	for (int32 i = 0; i < 6; ++i) { if (Slots[i] <= Now) { Free = i; break; } }
	if (Free == INDEX_NONE)
	{
		if (Kind == 0 || Kind == 2) { return; }
		Free = 0;
		for (int32 i = 1; i < 6; ++i) { if (Slots[i] < Slots[Free]) { Free = i; } }
	}
	USoundBase* S = Sounds[Kind][FMath::RandRange(0, Sounds[Kind].Num() - 1)];
	float Pitch = FMath::FRandRange(0.88f, 1.12f);
	if (ZombieType == EZSZombieType::Brute) { Pitch *= 0.72f; }
	else if (ZombieType == EZSZombieType::Screamer || ZombieType == EZSZombieType::Spitter) { Pitch *= 1.18f; }
	Slots[Free] = Now + S->GetDuration() / Pitch;
	const float Volume = Kind == 0 ? 0.55f : (Kind == 3 ? 0.6f : 0.8f);
	UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation() + FVector(0.f, 0.f, 60.f), Volume, Pitch, 0.f, Atten);
}

void AZSZombieBase::StartAttack()
{
	if (FMath::FRand() < 0.7f) { Vocalize(1); }
	APawn* Target = GetTarget();
	const FZSMocapSet& M = Mocap();
	// A swing thrown mid-stride: when the player is backing away, a walker or runner on the mocap set keeps coming and
	// swings from the hips up, so backpedalling at arm's length is no longer safe.
	bool bWalking = false;
	if (bMocap && M.bAvailable && M.WalkAttack && Target && !bCrawling && !IsBoss() && ZombieType != EZSZombieType::Brute)
	{
		const FVector Away = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		bWalking = FVector::DotProduct(Target->GetVelocity(), Away) > 120.f && FMath::FRand() < 0.65f;
	}
	if (!bWalking)
	{
		if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
		{
			AI->StopMovement();
		}
		GetCharacterMovement()->StopMovementImmediately();
	}
	bWalkingAttack = bWalking;

	State = EZSZombieState::Attacking;
	StateTime = 0.f;
	bAttackLanded = false;

	float Rate = ZombieType == EZSZombieType::Runner ? 1.3f : ((ZombieType == EZSZombieType::Brute || IsBoss()) ? 0.8f : 1.05f);
	if (CrippledArms) { Rate *= 0.92f; }   // a shot-up arm swings a little slower
	float Duration = 1.2f;
	if (bWalking)
	{
		AttackIndex = INDEX_NONE;
		AttackHitFraction = 0.45f;
		Rate = FMath::Max(Rate, M.WalkAttack->GetPlayLength() / 1.2f);
		Duration = GetZombieAnim() ? GetZombieAnim()->PlayUpperAction(M.WalkAttack, Rate, 0.1f, 0.2f) : 1.2f;
	}
	else
	{
		// The brute and the boss keep to their pack's own heavy swings: the mocap ones are cut for a person, and their
		// slow 0.8 rate with no cap would stretch them past two seconds.
		const bool bHeavyBody = IsBoss() || ZombieType == EZSZombieType::Brute;
		const int32 Swings = bHeavyBody && PackAttackCount > 0 ? FMath::Min(PackAttackCount, AttackAnims.Num()) : AttackAnims.Num();
		AttackIndex = Swings > 0 ? FMath::RandRange(0, Swings - 1) : INDEX_NONE;
		AttackHitFraction = Appearance.AttackHitFractions.IsValidIndex(AttackIndex) ? Appearance.AttackHitFractions[AttackIndex] : 0.45f;
		if (AttackIndex != INDEX_NONE && GetZombieAnim())
		{
			// No swing takes longer than 1.3 s, whatever the clip's length (the mocap swings run long).
			if (!IsBoss() && ZombieType != EZSZombieType::Brute)
			{
				Rate = FMath::Max(Rate, AttackAnims[AttackIndex]->GetPlayLength() / 1.3f);
			}
			Duration = GetZombieAnim()->PlayAction(AttackAnims[AttackIndex], Rate, 0.12f, 0.2f);
		}
	}
	StateDuration = FMath::Max(Duration, 0.5f);
}

void AZSZombieBase::StartGrab()
{
	bGrabbing = true;
	StateTime = 0.f;
	StateDuration = 2.6f;
	GrabBiteTimer = 0.8f;
	bWalkingAttack = false;
	if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
	{
		AI->StopMovement();
	}
	Vocalize(1);
}

void AZSZombieBase::UpdateGrab(float DeltaSeconds)
{
	AZSPlayerCharacter* Player = Cast<AZSPlayerCharacter>(GetTarget());
	if (!Player || Player->GetGrabber() != this)
	{
		EndGrab();   // thrown off, or the player is gone
		return;
	}
	const FVector To = Player->GetActorLocation() - GetActorLocation();
	const float Dist = To.Size2D();
	if (Dist > 280.f || FMath::Abs(To.Z) > 160.f || CrippledArms != 0 || bCrawling)
	{
		Player->EndGrab(false);   // torn out of its hands (a blast, a ledge)
		EndGrab();
		return;
	}
	FaceTarget(DeltaSeconds, 12.f);
	if (Dist > 80.f)
	{
		AddMovementInput(To.GetSafeNormal2D());   // it hangs on as you drag it
	}
	GrabBiteTimer -= DeltaSeconds;
	if (GrabBiteTimer <= 0.f)
	{
		GrabBiteTimer = 0.8f;
		const float ArmScale = CrippledArms == 3 ? 0.5f : (CrippledArms ? 0.8f : 1.f);
		UGameplayStatics::ApplyDamage(Player, AttackDamage * 0.4f * ArmScale, GetController(), this, UDamageType::StaticClass());
		AZSHUD::AddScreenBlood(Player, 0.55f);   // teeth in you: it spatters the lens
		Vocalize(1);
		if (UZSZombieAnimInstance* Anim = GetZombieAnim(); Anim && AttackAnims.IsValidIndex(AttackIndex))
		{
			Anim->PlayAction(AttackAnims[AttackIndex], FMath::Max(1.5f, AttackAnims[AttackIndex]->GetPlayLength() / 0.75f), 0.08f, 0.15f);
		}
	}
	if (StateTime >= StateDuration)
	{
		Player->EndGrab(false);   // it lets go on its own in the end
		EndGrab();
	}
}

void AZSZombieBase::EndGrab()
{
	bGrabbing = false;
	if (State == EZSZombieState::Attacking)
	{
		State = EZSZombieState::Chasing;
		StateTime = 0.f;
		RepathTimer = 0.f;
	}
}

void AZSZombieBase::BreakGrab(const FVector& ShoveDir)
{
	if (!bGrabbing)
	{
		return;
	}
	EndGrab();
	Shove(ShoveDir, true);
}

bool AZSZombieBase::Shove(const FVector& Dir, bool bForce, float Push)
{
	if (State == EZSZombieState::Dead || IsBoss() || ZombieType == EZSZombieType::Brute || State == EZSZombieState::Spawning || VaultTime >= 0.f || SpecialTime >= 0.f)
	{
		return false;
	}
	const double ShoveNow = GetWorld()->GetTimeSeconds();
	if (!bForce && ShoveNow < ShoveImmuneUntil)
	{
		return false;   // it has its feet back under it: the next shove has to wait
	}
	ShoveImmuneUntil = ShoveNow + 2.0;
	ExposedUntil = ShoveNow + 1.25;
	if (bGrabbing)
	{
		if (AZSPlayerCharacter* Player = Cast<AZSPlayerCharacter>(GetTarget()); Player && Player->GetGrabber() == this)
		{
			Player->EndGrab(false);
		}
		EndGrab();
	}
	if (IsLurking())
	{
		WakeUp(false);
	}
	if (State == EZSZombieState::Attacking)
	{
		// Knocked out of its swing.
		State = EZSZombieState::Chasing;
		StateTime = 0.f;
		bWalkingAttack = false;
		bAttackLanded = true;
	}
	if (UZSPackSubsystem* Pack = GetWorld()->GetSubsystem<UZSPackSubsystem>()) { Pack->Commit(this); }
	const FVector PushDir = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	LastHitDirection = PushDir;
	FlinchTimer = 0.f;
	const bool bWound = State == EZSZombieState::Staggered && !bShoveStagger;   // already reeling from a wound
	PlayStagger();   // (a crawler or a roaring runner only slides back)
	// Off balance, not hurt: no finishing blow in this - unless it was reeling from a wound when the shove came.
	bShoveStagger = State == EZSZombieState::Staggered && !bWound;
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		LaunchCharacter(PushDir * Push + FVector(0.f, 0.f, 70.f), true, true);
	}
	return true;
}

int32 AZSZombieBase::TrailMarks = 0;
int32 AZSZombieBase::ExposedHits = 0;

void AZSZombieBase::TickEyes(float DeltaSeconds)
{
	const float Want = GetWorld()->GetTimeSeconds() < WatchingUntil && State == EZSZombieState::Chasing ? 1.f : 0.f;
	if (FMath::IsNearlyEqual(EyeWatch, Want) || Eyes.Num() == 0)
	{
		return;
	}
	EyeWatch = FMath::FInterpConstantTo(EyeWatch, Want, DeltaSeconds, Want > EyeWatch ? 1.2f : 3.f);
	const FVector Size(0.017f * (1.f + 0.75f * EyeWatch));
	for (UStaticMeshComponent* Eye : Eyes)
	{
		if (Eye) { Eye->SetRelativeScale3D(Size); }
	}
}

void AZSZombieBase::TickBleed(float DeltaSeconds)
{
	BleedTimer -= DeltaSeconds;
	if (BleedTimer > 0.f)
	{
		return;
	}
	BleedTimer = FMath::FRandRange(0.3f, 0.55f);
	if (!Health || bDormant || IsLurking() || CVarZSBloodTrails.GetValueOnGameThread() == 0 || !UZSGoreSubsystem::BloodEnabled())
	{
		BleedTimer = 1.5f;
		return;
	}
	// Badly hurt, or dragging itself: it drips as it comes, and the drops mark the ground behind it.
	const float Frac = Health->GetHealth() / FMath::Max(Health->MaxHealth, 1.f);
	if (Frac > 0.55f && !bCrawling)
	{
		BleedTimer = 0.8f;
		return;
	}
	const APawn* Target = GetTarget();
	if (GetVelocity().SizeSquared2D() < FMath::Square(25.f) || !Target || FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(2800.f))
	{
		return;
	}
	// The whole horde shares a few marks a second: the decal pool is the corpses' too, and they keep theirs.
	static TWeakObjectPtr<const UWorld> BudgetWorld;
	static double BudgetStart = 0.0;
	static int32 BudgetUsed = 0;
	const double Now = GetWorld()->GetTimeSeconds();
	if (BudgetWorld.Get() != GetWorld() || Now - BudgetStart > 1.0 || Now < BudgetStart)
	{
		BudgetWorld = GetWorld();
		BudgetStart = Now;
		BudgetUsed = 0;
	}
	UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>();
	if (!Blood)
	{
		return;
	}
	const FVector Wound = LastHitLocation.IsNearlyZero() || bCrawling ? GetActorLocation() + FVector(0.f, 0.f, bCrawling ? -10.f : 30.f)
		: FVector(GetActorLocation().X, GetActorLocation().Y, FMath::Clamp(LastHitLocation.Z, GetActorLocation().Z - 60.f, GetActorLocation().Z + 70.f));
	Blood->SpawnDrip(Wound, GetVelocity() * 0.3f, 1);
	if (BudgetUsed < 3)
	{
		FHitResult Floor;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSBleed), false, this);
		const FVector From = GetActorLocation() - GetVelocity().GetSafeNormal2D() * 20.f;
		if (GetWorld()->LineTraceSingleByChannel(Floor, From, From - FVector(0.f, 0.f, 160.f), ECC_Visibility, Q) && !Cast<APawn>(Floor.GetActor()))
		{
			++BudgetUsed;
			++TrailMarks;
			Blood->SpawnSplat(Floor.ImpactPoint, Floor.ImpactNormal, FMath::FRandRange(10.f, 20.f) * (bCrawling ? 1.6f : FMath::Lerp(1.5f, 1.f, Frac / 0.55f)));
		}
	}
}

void AZSZombieBase::UpdateAttack(float DeltaSeconds)
{
	if (bGrabbing)
	{
		UpdateGrab(DeltaSeconds);
		return;
	}
	const float Progress = StateTime / FMath::Max(StateDuration, 0.01f);
	if (Progress < AttackHitFraction)
	{
		FaceTarget(DeltaSeconds, 8.f);
	}
	if (bWalkingAttack)
	{
		// The legs keep coming while the arms swing.
		if (const APawn* Target = GetTarget())
		{
			AddMovementInput((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
		}
	}

	if (!bAttackLanded && Progress >= AttackHitFraction)
	{
		bAttackLanded = true;
		if (APawn* Target = GetTarget())
		{
			const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(GetActorForwardVector(), ToTarget.GetSafeNormal2D())));
			if (ToTarget.Size2D() <= AttackRange + AttackReachBonus && FMath::Abs(ToTarget.Z) < 140.f && Angle < 70.f && CanReachTarget(Target, true))
			{
				// Swipes share a short gate on the player, so a doorway of three zombies can't land three hits in one frame.
				AZSPlayerCharacter* HitPlayer = Cast<AZSPlayerCharacter>(Target);
				const double SwipeNow = GetWorld()->GetTimeSeconds();
				const bool bHeavy = ZombieType == EZSZombieType::Brute || IsBoss();
				if (bHeavy || !HitPlayer || SwipeNow - HitPlayer->LastZombieSwipeTime >= 0.35)
				{
					if (HitPlayer) { HitPlayer->LastZombieSwipeTime = SwipeNow; }
					// Shot-up arms hit softer: one crippled arm 80 %, both 50 % (aim for the arms to take the sting out of a pack).
					const float ArmScale = CrippledArms == 3 ? 0.5f : (CrippledArms ? 0.8f : 1.f);
					UGameplayStatics::ApplyDamage(Target, AttackDamage * ArmScale, GetController(), this, UDamageType::StaticClass());
					// The hand that landed can close: a walker with two good arms hangs on (more often from behind).
					if (HitPlayer && !bHeavy && !bCrawling && !bWalkingAttack && CrippledArms == 0 && ZombieType == EZSZombieType::Walker
						&& State == EZSZombieState::Attacking && HitPlayer->TryBeginGrab(this))
					{
						StartGrab();
						return;
					}
				}
				if (ZombieType == EZSZombieType::Brute || IsBoss())
				{
					if (ACharacter* Char = Cast<ACharacter>(Target))
					{
						Char->LaunchCharacter(ToTarget.GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 320.f), true, true);
					}
				}
			}
		}
	}

	// Leave a little early so attacks can chain into the chase smoothly.
	if (Progress >= 0.9f)
	{
		State = EZSZombieState::Chasing;
		StateTime = 0.f;
		RepathTimer = 0.f;
		bWalkingAttack = false;
	}
}

void AZSZombieBase::FaceTarget(float DeltaSeconds, float Rate)
{
	if (const APawn* Target = GetTarget())
	{
		const FVector To = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, Rate));
		}
	}
}

// =============================================================================================
// Damage / death
// =============================================================================================

float AZSZombieBase::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (State == EZSZombieState::Dead)
	{
		return 0.f;
	}
	bLastHitExposed = false;
	// Player power-ups.
	if (EventInstigator && EventInstigator->IsPlayerController())
	{
		LastInstigator = EventInstigator;
		// Off balance from a shove, a tackle or a slam: a bullet into it now counts half as much again.
		// (Bullets only: not a blast, a trap, or a forged round's own after-effect.)
		const bool bRoundProc = DamageEvent.DamageTypeClass && DamageEvent.DamageTypeClass->IsChildOf(UZSForgedDamageType::StaticClass());
		if (!bMeleeHit && DamageAmount > 0.f && !IsBoss() && IsExposed() && DamageEvent.IsOfType(FPointDamageEvent::ClassID) && !bRoundProc)
		{
			bLastHitExposed = true;
			++ExposedHits;
			DamageAmount *= 1.5f;
		}
		// Round-based economy: every hit pays a little (capped per zombie), the kill pays the rest.
		const bool bForgedProc = DamageEvent.DamageTypeClass && DamageEvent.DamageTypeClass->IsChildOf(UZSForgedDamageType::StaticClass());
		if (DamageAmount > 0.f && !IsBoss() && !bForgedProc)
		{
			if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
			{
				GM->RewardHit(this);
			}
		}
		if (GetWorld()->GetTimeSeconds() < LitUntil)
		{
			DamageAmount *= 1.1f;   // caught in a weapon light
		}
		if (const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
		{
			if (GS->IsPowerUpActive(EZSPowerUp::OneShot)) { DamageAmount = FMath::Max(DamageAmount, Health->GetHealth() + 1.f); }
			else if (GS->IsPowerUpActive(EZSPowerUp::Overkill)) { DamageAmount *= 2.f; }
		}
	}
	if (IsBoss())
	{
		// One Shot never one-shots the boss; weak points matter.
		DamageAmount = FMath::Min(DamageAmount, 400.f);
		if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
		{
			DamageAmount *= BossDamageScale(static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.BoneName);
		}
		if (BossAction == EZSBossAction::Roar && BossActionTime < 2.f) { DamageAmount *= 0.1f; }   // armoured while roaring
	}
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		LastHitLocation = Point.HitInfo.ImpactPoint;
		LastHitDirection = Point.ShotDirection.GetSafeNormal();
		LastHitBone = Point.HitInfo.BoneName;
		const FString Bone = LastHitBone.ToString().ToLower();
		bLastHitHead = Bone.Contains(TEXT("head")) || Bone.Contains(TEXT("neck"));

		const bool bBullet = !(DamageEvent.DamageTypeClass && DamageEvent.DamageTypeClass->IsChildOf(UZSForgedDamageType::StaticClass()));
		bPlateHit = bBullet && !bLastHitHead && HasArmorLeft();
		if (UZSBloodSubsystem* Blood = bBullet ? GetWorld()->GetSubsystem<UZSBloodSubsystem>() : nullptr)
		{
			if (bPlateHit)
			{
				Blood->SpawnArmorHit(LastHitLocation, LastHitDirection, false);
			}
			else
			{
				Blood->SpawnHitBlood(LastHitLocation, LastHitDirection, bLastHitHead ? 1.6f : 1.f);
			}
		}
		// Every bullet moves the body (the full flinch below is only now and then).
		if (UZSZombieAnimInstance* Anim = bBullet ? GetZombieAnim() : nullptr)
		{
			const float Punch = FMath::Clamp(DamageAmount / 35.f, 0.5f, 1.8f) * (bLastHitHead ? 13.f : 8.f) * (IsBoss() || ZombieType == EZSZombieType::Brute ? 0.4f : 1.f);
			Anim->AddHitPunch(LastHitDirection, Punch, bLastHitHead);
		}
		if (!bPlateHit && !(DamageEvent.DamageTypeClass && DamageEvent.DamageTypeClass->IsChildOf(UZSForgedDamageType::StaticClass())))
		{
			AddWound(LastHitLocation, LastHitBone, bLastHitHead ? 6.5f : FMath::Clamp(6.f + DamageAmount * 0.07f, 6.f, 11.f), LastHitDirection);
			// A solid hit on an arm cripples it for good: its swings get weaker and slower (see UpdateAttack / StartAttack).
			if (bBullet && DamageAmount >= 18.f && !IsBoss() && ZombieType != EZSZombieType::Brute &&
				(Bone.StartsWith(TEXT("upperarm")) || Bone.StartsWith(TEXT("lowerarm")) || Bone.StartsWith(TEXT("hand"))))
			{
				CrippledArms |= Bone.EndsWith(TEXT("_l")) ? 1 : 2;
			}
			// A leg shot trips a runner half the time (the leg reaction clip plays and it stalls for a moment).
			if (bBullet && ZombieType == EZSZombieType::Runner && DamageAmount >= 25.f && (Bone.StartsWith(TEXT("thigh")) || Bone.StartsWith(TEXT("calf"))) && FMath::FRand() < 0.5f)
			{
				bForceFlinch = true;
			}
		}
	}
	else
	{
		// Fire, blasts without a bone: not a headshot, whatever the last bullet was.
		bLastHitHead = false;
		LastHitBone = NAME_None;
	}
	LastHitDamage = DamageAmount;
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (UZSPackSubsystem* HurtPack = GetWorld()->GetSubsystem<UZSPackSubsystem>()) { HurtPack->Commit(this); }   // shot while hanging back: it comes
	// Ammo: armour-piercing rounds bite a plate harder, hollow points flatten on it.
	if (bPlateHit && !bMeleeHit)   // the knife ignores the gun's ammo
	{
		if (const AZSWeaponBase* Gun = Cast<AZSWeaponBase>(DamageCauser))
		{
			DamageAmount *= Gun->Stats.ArmorDamageScale;
		}
	}
	// Armour soaks (all of) a body shot first; a headshot ignores it. Blasts and fire are split: half into the plate,
	// half through (a grenade on a plated walker must visibly do something).
	const float ArmorBefore = Health->GetArmor();
	const bool bPointHit = DamageEvent.IsOfType(FPointDamageEvent::ClassID);
	const float Absorb = bLastHitHead ? 0.f : (bArmored && !bPointHit ? 0.5f : Health->ArmorAbsorption);
	const float Soaked = FMath::Min(ArmorBefore, DamageAmount * Absorb);
	const bool bLethal = DamageAmount - Soaked >= Health->GetHealth();
	WakeUp(true);   // a lurker that's hit comes for you (and so do the ones round it)

	// Dismemberment: limbs come off after enough damage, or from a heavy killing shot; heads pop on big headshot kills.
	if (!IsBoss() && !bPlateHit && UZSGoreSubsystem::DismemberEnabled() && LastHitBone != NAME_None && DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FName Cut = SeverBoneFor(LastHitBone);
		if (Cut != NAME_None && !Severed.Contains(Cut))
		{
			float& Taken = LimbDamage.FindOrAdd(Cut);
			Taken += DamageAmount;
			const bool bHead = Cut == TEXT("head");
			const bool bBigHit = DamageAmount >= 28.f;
			bool bCut = false;
			if (bHead)
			{
				bCut = bLethal;   // a killing headshot always pops the head
			}
			else
			{
				// Arms come off sooner than legs; heavy rounds can take a limb off a zombie that keeps coming.
				const bool bArm = Cut.ToString().Contains(TEXT("arm"));
				const float Chance = bLethal ? (bBigHit ? 0.6f : 0.f) : (DamageAmount >= 45.f ? 0.15f : 0.f);
				bCut = Taken >= Health->MaxHealth * (bArm ? 0.35f : 0.45f) || (Chance > 0.f && FMath::FRand() < Chance);
			}
			if (bCut)
			{
				Sever(Cut, LastHitDirection);
				const bool bLeg = Cut.ToString().StartsWith(TEXT("thigh")) || Cut.ToString().StartsWith(TEXT("calf"));
				if (bLeg && !bLethal && !bCrawling && ZombieType != EZSZombieType::Brute)
				{
					BecomeCrawler(false);
				}
			}
		}
	}

	const float SavedAbsorb = Health->ArmorAbsorption;
	if (ArmorBefore > 0.f)
	{
		Health->ArmorAbsorption = Absorb;   // through the face, or half of a blast
		if (bArmored && !bPointHit && DamageEvent.IsOfType(FRadialDamageEvent::ClassID))
		{
			if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
			{
				Blood->SpawnArmorHit(GetActorLocation() + FVector(0.f, 0.f, 60.f), FVector::UpVector, false);
			}
		}
	}
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health->ArmorAbsorption = SavedAbsorb;
	const bool bWasPlateHit = bPlateHit;
	bPlateHit = false;
	if (bArmored && ArmorBefore > 0.f && Health->GetArmor() <= 0.f && State != EZSZombieState::Dead)
	{
		// The plate gives: a burst of sparks, the rim goes, a call-out over its head, and it reels.
		if (UZSMissionSubsystem* Missions = UZSMissionSubsystem::Get(this)) { Missions->Record(EZSMissionStat::PlatesBroken); }
		if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			Blood->SpawnArmorHit(LastHitLocation.IsNearlyZero() ? GetActorLocation() + FVector(0.f, 0.f, 50.f) : LastHitLocation, LastHitDirection, true);
		}
		if (BloodMID)
		{
			BloodMID->SetScalarParameterValue(TEXT("GlowOpacity"), 0.f);   // wounds carry the rim: drop just the rim
		}
		else
		{
			SetOverlayOnBody(nullptr);
		}
		if (AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
		{
			GS->AddWorldPopup(GetActorLocation() + FVector(0.f, 0.f, 120.f), NSLOCTEXT("ZS", "ArmorBroken", "ARMOR BROKEN"), FLinearColor(0.7f, 0.85f, 1.f), 1.1f);
		}
		FlinchTimer = 0.f;
		bForceFlinch = true;
	}

	// Every bullet hits hard: a physical jolt on the body part, a stutter in the stride, a shove on heavy hits.
	if (State != EZSZombieState::Dead && !IsBoss() && DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		// The plate takes a bullet without the body giving way: half the jolt, no shove (the break stagger is the payoff).
		StartPhysicalHit(LastHitBone, LastHitDirection, DamageAmount * (bLastHitHead ? 1.4f : 1.f) * (bWasPlateHit ? 0.5f : 1.f));
		if (!bWasPlateHit && (DamageAmount >= 30.f || bLastHitHead) && !bCrawling && ZombieType != EZSZombieType::Brute && GetCharacterMovement()->IsMovingOnGround())
		{
			const FVector Push = FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal() * FMath::Clamp(DamageAmount * 2.5f, 60.f, 200.f);
			LaunchCharacter(Push, false, false);
		}
	}

	// Flinch (the health component already handled death if this was lethal).
	if (State != EZSZombieState::Dead && FlinchTimer <= 0.f && State != EZSZombieState::Attacking && SpecialTime < 0.f && !bCrawling &&
		ZombieType != EZSZombieType::Brute && !IsBoss() && (bLastHitHead || bForceFlinch || FMath::FRand() < FlinchChance))
	{
		PlayStagger();
	}
	bForceFlinch = false;
	return Applied;
}

void AZSZombieBase::PlayStagger()
{
	// Never over a swing, a special (an exploder's fuse), a vault, the climb out of the ground or a runner's roar.
	if (State == EZSZombieState::Dead || State == EZSZombieState::Attacking || State == EZSZombieState::Spawning || State == EZSZombieState::Enraging
		|| SpecialTime >= 0.f || VaultTime >= 0.f || bCrawling || IsBoss() || ZombieType == EZSZombieType::Brute || IsLurking())
	{
		return;
	}
	bShoveStagger = false;   // (Shove marks its own stagger after this)
	{
		UZSZombieAnimInstance* Anim = GetZombieAnim();
		// The reaction fits the shot: the bone it hit and the side it came from; big hits reel, point-blank blasts
		// knock it off its feet. (A stagger with no shot behind it - an alpha falling - takes the pack's own clip.)
		bool bKnockBack = false;
		const bool bFresh = GetWorld()->GetTimeSeconds() - LastHitTime < 0.1f;
		UAnimSequence* Hit = bFresh ? PickHitReact(LastHitDamage, bKnockBack) : RandomAnim(HitAnims);
		if (Anim && Hit)
		{
			if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController()))
			{
				AI->StopMovement();
			}
			const bool bHeavy = bFresh && LastHitDamage >= 45.f;
			// Reactions all land in the same beat: the mocap clips run long, so their rate rises to fit ~0.7 s of play.
			const bool bMocapHit = bMocap && Hit->GetSkeleton() == Mocap().Skeleton;   // the packs' own flinches keep their 1.5
			const float Rate = bMocapHit ? FMath::Max(1.5f, Hit->GetPlayLength() / (bKnockBack ? 1.4f : (bHeavy ? 1.0f : 0.75f))) : 1.5f;
			const float Duration = Anim->PlayAction(Hit, Rate, 0.06f, 0.2f);
			State = EZSZombieState::Staggered;
			StateTime = 0.f;
			if (bKnockBack)
			{
				StateDuration = FMath::Min(Duration * 0.9f, 1.25f);
				if (GetCharacterMovement()->IsMovingOnGround())
				{
					LaunchCharacter(FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal() * 380.f + FVector(0.f, 0.f, 120.f), true, true);
				}
			}
			else
			{
				const float Cap = bHeavy ? 1.f : (ZombieType == EZSZombieType::Runner ? 0.45f : 0.8f);
				StateDuration = FMath::Min(Duration * 0.75f, Cap);
			}
			FlinchTimer = FlinchCooldown;
		}
	}
}

bool AZSZombieBase::HasArmorLeft() const
{
	return bArmored && Health && Health->GetArmor() > 0.f;
}

void AZSZombieBase::HandleDeath(UZSHealthComponent* InHealth, AController* Killer, AActor* DamageCauser)
{
	SetDormant(false);   // the fall and ragdoll blend run in Tick (every path wakes it first today; this keeps it so)
	if (State == EZSZombieState::Dead)
	{
		return;
	}
	if (FMath::FRand() < 0.45f) { Vocalize(3); }
	if (bGrabbing)
	{
		bGrabbing = false;
		if (AZSPlayerCharacter* Held = Cast<AZSPlayerCharacter>(GetTarget()); Held && Held->GetGrabber() == this)
		{
			Held->EndGrab(false);   // killed off you
		}
	}
	if (VaultTime >= 0.f)
	{
		if (AZSBarricade* B = Barricade.Get()) { B->ClimbFreeAt = 0.0; }   // killed mid-climb: free the window
	}
	State = EZSZombieState::Dead;
	--LiveCount;
	if (bAlpha)
	{
		// The leader falls: the pack round it loses its nerve for a moment (and its pace).
		int32 Shaken = 0;
		for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
		{
			AZSZombieBase* Z = *It;
			if (Z != this && !Z->IsDead() && FVector::DistSquared(Z->GetActorLocation(), GetActorLocation()) < FMath::Square(1400.f))
			{
				if (FMath::IsNearlyEqual(Z->BuffMultiplier, 1.15f))
				{
					Z->BuffTime = 0.01f;   // the alpha's pace wears off next tick (a screamer's own buff is left alone)
				}
				Z->FlinchTimer = 0.f;
				Z->PlayStagger();
				++Shaken;
			}
		}
		if (AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
		{
			GS->AddWorldPopup(GetActorLocation() + FVector(0.f, 0.f, 150.f), NSLOCTEXT("ZS", "AlphaDown", "ALPHA DOWN"), FLinearColor(1.f, 0.35f, 0.08f), 1.5f);
		}
		UE_LOG(LogZS, Log, TEXT("Alpha down: %d staggered"), Shaken);
	}
	PutOutEyes();
	OnKilled.Broadcast(this, Killer, bLastHitHead);
	if (IsBoss())
	{
		if (Telegraph) { Telegraph->Destroy(); Telegraph = nullptr; }
		PublishBoss();
	}
	if (ZombieType == EZSZombieType::Exploder && !bExploded)
	{
		FTimerHandle Boom;
		GetWorldTimerManager().SetTimer(Boom, FTimerDelegate::CreateWeakLambda(this, [this]() { Explode(); }), 0.12f, false);
	}

	if (UZSAimAssistSubsystem* Registry = GetWorld()->GetSubsystem<UZSAimAssistSubsystem>())
	{
		Registry->UnregisterTarget(this);
	}

	if (bLastHitHead && Cast<APlayerController>(Killer))
	{
		// Hit-stop: a headshot kill freezes for a few frames before the body drops.
		GetMesh()->bPauseAnims = true;
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		FTimerHandle Drop;
		GetWorldTimerManager().SetTimer(Drop, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			GetMesh()->bPauseAnims = false;
			if (!GetMesh()->IsSimulatingPhysics()) { EnterRagdoll(); }
		}), 0.06f, false);
	}
	else
	{
		EnterRagdoll();
	}

	if (AController* C = GetController())
	{
		C->UnPossess();
		C->Destroy();
	}

	// Blood pool once the body has settled.
	FTimerHandle PoolTimer;
	GetWorldTimerManager().SetTimer(PoolTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			Blood->SpawnPool(GetMesh()->GetSocketLocation(TEXT("pelvis")));
		}
	}), 1.4f, false);

	SetLifeSpan(CorpseLifetime);

	// Corpses are full ragdolls: once settled they stop casting shadows, and only the newest 18 stay (late rounds piled up
	// 25+ shadowed ragdolls on top of 30 live zombies and the frame rate halved).
	FTimerHandle ShadowTimer;
	GetWorldTimerManager().SetTimer(ShadowTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GetMesh()->SetCastShadow(false);
		for (USkeletalMeshComponent* C : Clothes) { if (C) { C->SetCastShadow(false); } }
	}), 3.5f, false);
	DeathTime = GetWorld()->GetTimeSeconds();
	static TArray<TWeakObjectPtr<AZSZombieBase>> Corpses;
	Corpses.RemoveAll([](const TWeakObjectPtr<AZSZombieBase>& Z) { return !Z.IsValid(); });
	Corpses.Add(this);
	// Only bodies that have been down a couple of seconds go (a mass kill shouldn't pop out of existence), and never a
	// bloater still about to blow.
	for (int32 i = 0; i < Corpses.Num() && Corpses.Num() > 18; )
	{
		AZSZombieBase* Old = Corpses[i].Get();
		const bool bEvict = Old && DeathTime - Old->DeathTime > 2.f && !(Old->ZombieType == EZSZombieType::Exploder && !Old->bExploded);
		if (bEvict)
		{
			Old->SetLifeSpan(0.2f);
			Corpses.RemoveAt(i);
		}
		else
		{
			++i;
		}
	}
}

UMaterialInstanceDynamic* AZSZombieBase::EnsureBloodOverlay()
{
	if (BloodMID)
	{
		return BloodMID;
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_BloodOverlay.M_ZS_BloodOverlay"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		return nullptr;
	}
	BloodMID = UMaterialInstanceDynamic::Create(Base, this);
	BloodMID->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 100.f));
	// Specials / the boss wear a rim-glow overlay (M_ZS_Glow); the wound overlay carries it on so they keep their look.
	if (const UMaterialInstanceDynamic* Glow = Cast<UMaterialInstanceDynamic>(GetMesh()->GetOverlayMaterial()))
	{
		FLinearColor GlowColor = FLinearColor::Black;
		float GlowOpacity = 0.f;
		float Fresnel = 2.5f;
		Glow->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), GlowColor);
		Glow->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Opacity")), GlowOpacity);
		Glow->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Fresnel")), Fresnel);
		BloodMID->SetVectorParameterValue(TEXT("GlowColor"), GlowColor);
		BloodMID->SetScalarParameterValue(TEXT("GlowOpacity"), GlowOpacity);
		BloodMID->SetScalarParameterValue(TEXT("Fresnel"), Fresnel);
	}
	SetOverlayOnBody(BloodMID);
	return BloodMID;
}

void AZSZombieBase::SetOverlayOnBody(UMaterialInterface* Overlay)
{
	GetMesh()->SetOverlayMaterial(Overlay);
	for (USkeletalMeshComponent* C : Clothes)
	{
		if (C) { C->SetOverlayMaterial(Overlay); }   // wounds live in the shared bind-pose space: they show on the clothes too
	}
}

void AZSZombieBase::OnCorpseShot(const FHitResult& Hit, const FVector& ShotDir, float Damage)
{
	USkeletalMeshComponent* M = GetMesh();
	if (!M || !M->IsSimulatingPhysics() || bBlendingToRagdoll || Hit.BoneName == NAME_None)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// The part takes the hit: a velocity change on that body alone (heavier rounds push more, capped), a little upward
	// so it twitches rather than slides. A pile under automatic fire doesn't build up into a launch: at most one push
	// every 60 ms per body, and fewer the more it has already taken.
	if (Now - LastCorpseShot > 0.06f)
	{
		LastCorpseShot = Now;
		++CorpseShots;
		const float Push = FMath::Clamp(Damage * 3.2f, 90.f, 260.f) / FMath::Sqrt(static_cast<float>(FMath::Min(CorpseShots, 9)));
		if (FBodyInstance* Body = M->GetBodyInstance(Hit.BoneName))
		{
			Body->AddImpulse((ShotDir.GetSafeNormal() + FVector(0.f, 0.f, 0.25f)).GetSafeNormal() * Push, true);
			Body->WakeInstance();
		}
	}
	AddWound(Hit.ImpactPoint, Hit.BoneName, 7.f, ShotDir);
}

void AZSZombieBase::AddWound(const FVector& WorldPoint, FName Bone, float Radius, const FVector& ShotDir)
{
	if (!UZSGoreSubsystem::BloodEnabled() || Bone == NAME_None)
	{
		return;
	}
	USkeletalMeshComponent* M = GetMesh();
	const USkeletalMesh* Asset = M ? M->GetSkeletalMeshAsset() : nullptr;
	const int32 BoneIndex = M ? M->GetBoneIndex(Bone) : INDEX_NONE;
	if (!Asset || BoneIndex == INDEX_NONE)
	{
		return;
	}
	UMaterialInstanceDynamic* MID = EnsureBloodOverlay();
	if (!MID)
	{
		return;
	}
	// World point -> the bone's space now -> the same spot in the reference (bind) pose = the material's pre-skinned space.
	// The wound is the bullet's path through the part: centred a little inside (the hit boxes sit under the clothes) and
	// long enough to come out the other side, so the stain shows where it went in and where it came out.
	const FString B = Bone.ToString().ToLower();
	const bool bTorso = B.Contains(TEXT("spine")) || B.Contains(TEXT("pelvis")) || B.Contains(TEXT("clavicle"));
	const bool bHeadPart = B.Contains(TEXT("head")) || B.Contains(TEXT("neck"));
	const float Depth = bTorso ? 11.f : (bHeadPart ? 7.f : 4.f);
	const float HalfLen = bTorso ? 21.f : (bHeadPart ? 13.f : 9.f);
	const FVector Dir = ShotDir.GetSafeNormal();
	const FTransform BoneNow = M->GetBoneTransform(BoneIndex);
	const FVector Scale3D = M->GetComponentScale();
	const float S = FMath::Max(Scale3D.X, KINDA_SMALL_NUMBER);
	const FVector InBone = BoneNow.InverseTransformPosition(WorldPoint + Dir * Depth * S);
	const FVector DirInBone = BoneNow.InverseTransformVectorNoScale(Dir);
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	FTransform RefCS = FTransform::Identity;
	for (int32 i = BoneIndex; i != INDEX_NONE; i = Ref.GetParentIndex(i))
	{
		RefCS = RefCS * Ref.GetRefBonePose()[i];
	}
	const FVector P = RefCS.TransformPosition(InBone);
	const FVector Axis = Dir.IsNearlyZero() ? FVector::ZeroVector : RefCS.TransformVectorNoScale(DirInBone) * HalfLen;

	// A hit close to an existing wound opens that one up instead of using a new slot.
	for (int32 i = 0; i < Wounds.Num(); ++i)
	{
		FVector4& W = Wounds[i];
		if (FVector::Dist(FVector(W.X, W.Y, W.Z), P) < W.W * 0.6f)
		{
			W.W = FMath::Max(W.W, FMath::Min(W.W + Radius * 0.15f, 12.f));
			MID->SetScalarParameterValue(*FString::Printf(TEXT("R%d"), i), W.W);
			return;
		}
	}
	int32 Slot = Wounds.Num();
	if (Slot >= 8)
	{
		Slot = NextWound;
		NextWound = (NextWound + 1) % 8;
	}
	else
	{
		Wounds.AddDefaulted();
	}
	Wounds[Slot] = FVector4(P.X, P.Y, P.Z, Radius);
	MID->SetVectorParameterValue(*FString::Printf(TEXT("W%d"), Slot), FLinearColor(P.X, P.Y, P.Z, 0.f));
	MID->SetVectorParameterValue(*FString::Printf(TEXT("D%d"), Slot), FLinearColor(Axis.X, Axis.Y, Axis.Z, 0.f));
	MID->SetScalarParameterValue(*FString::Printf(TEXT("R%d"), Slot), Radius);
}

void AZSZombieBase::BuildHitCapsules()
{
	bHitCapsulesBuilt = true;
	HitCapsules.Reset();
	const USkeletalMeshComponent* M = GetMesh();
	if (!M || !M->GetSkeletalMeshAsset())
	{
		return;
	}
	auto Idx = [M](const TCHAR* Name) { return M->GetBoneIndex(FName(Name)); };
	auto Seg = [&](const TCHAR* A, const TCHAR* B, float R)
	{
		FHitCapsule C;
		C.Bone = Idx(A);
		C.To = Idx(B);
		C.Radius = R;
		if (C.Bone != INDEX_NONE && C.To != INDEX_NONE) { HitCapsules.Add(C); }
	};
	auto Tip = [&](const TCHAR* From, const TCHAR* Bone, float Off0, float Off1, float R)
	{
		FHitCapsule C;
		C.From = Idx(From);
		C.Bone = Idx(Bone);
		C.Off0 = Off0;
		C.Off1 = Off1;
		C.Radius = R;
		if (C.Bone != INDEX_NONE && C.From != INDEX_NONE) { HitCapsules.Add(C); }
	};
	// Sized to the zombie meshes (UE4-mannequin skeletons), a touch under the drawn silhouette so a miss still misses.
	Seg(TEXT("pelvis"), TEXT("spine_01"), 15.f);
	Seg(TEXT("spine_01"), TEXT("spine_02"), 15.f);
	Seg(TEXT("spine_02"), TEXT("spine_03"), 16.f);
	Seg(TEXT("spine_03"), TEXT("neck_01"), 11.f);
	Seg(TEXT("neck_01"), TEXT("head"), 6.5f);
	Tip(TEXT("neck_01"), TEXT("head"), 3.f, 15.f, 10.f);
	for (const TCHAR* Side : { TEXT("_l"), TEXT("_r") })
	{
		const FString S(Side);
		Seg(*(TEXT("clavicle") + S), *(TEXT("upperarm") + S), 8.f);
		Seg(*(TEXT("upperarm") + S), *(TEXT("lowerarm") + S), 6.5f);
		Seg(*(TEXT("lowerarm") + S), *(TEXT("hand") + S), 5.f);
		Tip(*(TEXT("lowerarm") + S), *(TEXT("hand") + S), 0.f, 10.f, 4.5f);
		Seg(*(TEXT("thigh") + S), *(TEXT("calf") + S), 9.f);
		Seg(*(TEXT("calf") + S), *(TEXT("foot") + S), 6.5f);
		Seg(*(TEXT("foot") + S), *(TEXT("ball") + S), 5.f);
	}
}

namespace
{
	/**
	 * Per mesh asset and LOD, built once from the render data: the triangles grouped by body part (each triangle's part is
	 * its vertices' dominant skin weight, mapped up to a main bone), the bind-pose positions and the top four skin
	 * influences per vertex (so a zombie can be skinned on the CPU in well under a millisecond).
	 */
	struct FZSMeshHitData
	{
		bool bValid = false;
		bool bWarned = false;
		const void* RenderData = nullptr;   // rebuilt when the asset's render data changes (reimport)
		int32 NumVerts = 0;
		int32 NumIdx = 0;
		TArray<uint32> Indices;
		TArray<FVector3f> RefPos;
		TArray<uint16> InfBone;     // NumVerts * 4, ref-skeleton bone index
		TArray<float> InfWeight;    // NumVerts * 4, normalised; 0 = unused
		TArray<int32> PartBones;    // part slot -> bone index
		TArray<TArray<int32>> PartTris;    // part slot -> triangles
		TArray<TArray<int32>> PartVerts;   // part slot -> the vertices its triangles use
	};
	TMap<FObjectKey, TArray<FZSMeshHitData>> GMeshHitCache;

	const FZSMeshHitData* GetMeshHitData(USkeletalMeshComponent* M, int32 LOD)
	{
		USkeletalMesh* Asset = M->GetSkeletalMeshAsset();
		TArray<FZSMeshHitData>& PerLOD = GMeshHitCache.FindOrAdd(FObjectKey(Asset));
		if (PerLOD.Num() <= LOD)
		{
			PerLOD.SetNum(LOD + 1);
		}
		FZSMeshHitData& D = PerLOD[LOD];
		const FSkeletalMeshRenderData* RD = Asset->GetResourceForRendering();
		const FSkinWeightVertexBuffer* SW = M->GetSkinWeightBuffer(LOD);
		if (!RD || !RD->LODRenderData.IsValidIndex(LOD) || !SW)
		{
			return nullptr;
		}
		const FSkeletalMeshLODRenderData& L = RD->LODRenderData[LOD];
		const FRawStaticIndexBuffer16or32Interface* IB = L.MultiSizeIndexContainer.GetIndexBuffer();
		const int32 NumVerts = (int32)L.StaticVertexBuffers.PositionVertexBuffer.GetNumVertices();
		if (!IB || IB->Num() == 0 || !L.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() || NumVerts == 0 || (int32)SW->GetNumVertices() != NumVerts)
		{
			if (!D.bWarned)
			{
				D.bWarned = true;
				UE_LOG(LogZS, Warning, TEXT("%s LOD %d: no CPU mesh data - shots use the skeleton capsules"), *Asset->GetName(), LOD);
			}
			return nullptr;
		}
		if (D.bValid && D.RenderData == &L && D.NumVerts == NumVerts && D.NumIdx == IB->Num())
		{
			return &D;
		}
		D = FZSMeshHitData();
		D.RenderData = &L;
		D.NumVerts = NumVerts;
		D.NumIdx = IB->Num();

		// Every bone belongs to the nearest main body part above it (fingers -> hand, toes -> foot, jaw/eyes -> head,
		// twist bones -> arm). Parts are named the way the damage zones and dismemberment expect.
		static const TCHAR* MainParts[] = { TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("neck_01"), TEXT("head"),
			TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"),
			TEXT("clavicle_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") };
		const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
		TSet<int32> Main;
		for (const TCHAR* P : MainParts)
		{
			const int32 I = Ref.FindBoneIndex(FName(P));
			if (I != INDEX_NONE) { Main.Add(I); }
		}
		const int32 Pelvis = Ref.FindBoneIndex(TEXT("pelvis"));
		TArray<int32> Part;
		Part.SetNum(Ref.GetNum());
		for (int32 b = 0; b < Ref.GetNum(); ++b)
		{
			int32 P = b;
			while (P != INDEX_NONE && !Main.Contains(P)) { P = Ref.GetParentIndex(P); }
			Part[b] = P != INDEX_NONE ? P : (Pelvis != INDEX_NONE ? Pelvis : b);
		}

		// Bind pose and the four strongest influences per vertex (ref-skeleton bones, weights normalised).
		D.RefPos.SetNumUninitialized(NumVerts);
		D.InfBone.SetNumZeroed(NumVerts * 4);
		D.InfWeight.SetNumZeroed(NumVerts * 4);
		TArray<int32> VertPart;
		VertPart.Init(Pelvis != INDEX_NONE ? Pelvis : 0, NumVerts);
		for (int32 v = 0; v < NumVerts; ++v)
		{
			D.RefPos[v] = L.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(v);
			D.InfWeight[v * 4] = 1.f;   // unskinned fallback: the root
		}
		const uint32 MaxInf = SW->GetMaxBoneInfluences();
		for (const FSkelMeshRenderSection& S : L.RenderSections)
		{
			for (uint32 v = S.BaseVertexIndex; v < S.BaseVertexIndex + S.NumVertices && (int32)v < NumVerts; ++v)
			{
				int32 Bones[4] = { 0, 0, 0, 0 };
				float Weights[4] = { 0.f, 0.f, 0.f, 0.f };
				for (uint32 i = 0; i < MaxInf; ++i)
				{
					const float Wt = SW->GetBoneWeight(v, i);
					const int32 Local = (int32)SW->GetBoneIndex(v, i);
					if (Wt <= 0.f || !S.BoneMap.IsValidIndex(Local))
					{
						continue;
					}
					// Insert into the sorted top four.
					for (int32 k = 0; k < 4; ++k)
					{
						if (Wt > Weights[k])
						{
							for (int32 j = 3; j > k; --j) { Weights[j] = Weights[j - 1]; Bones[j] = Bones[j - 1]; }
							Weights[k] = Wt;
							Bones[k] = S.BoneMap[Local];
							break;
						}
					}
				}
				const float Sum = Weights[0] + Weights[1] + Weights[2] + Weights[3];
				if (Sum <= 0.f)
				{
					continue;
				}
				for (int32 k = 0; k < 4; ++k)
				{
					D.InfBone[v * 4 + k] = (uint16)Bones[k];
					D.InfWeight[v * 4 + k] = Weights[k] / Sum;
				}
				if (Part.IsValidIndex(Bones[0]))
				{
					VertPart[v] = Part[Bones[0]];
				}
			}
		}

		// Triangles, grouped by part.
		const int32 NumIdx = IB->Num() - IB->Num() % 3;
		D.Indices.SetNumUninitialized(NumIdx);
		for (int32 i = 0; i < NumIdx; ++i) { D.Indices[i] = IB->Get(i); }
		TMap<int32, int32> SlotOf;
		TArray<TSet<int32>> SlotVerts;
		for (int32 t = 0; t < NumIdx / 3; ++t)
		{
			const uint32 A = D.Indices[t * 3], B = D.Indices[t * 3 + 1], C = D.Indices[t * 3 + 2];
			if ((int32)A >= NumVerts || (int32)B >= NumVerts || (int32)C >= NumVerts)
			{
				continue;
			}
			const int32 PB = VertPart[B], PC = VertPart[C];
			const int32 TriPart = (PB == PC) ? PB : VertPart[A];
			int32* Slot = SlotOf.Find(TriPart);
			if (!Slot)
			{
				Slot = &SlotOf.Add(TriPart, D.PartBones.Add(TriPart));
				D.PartTris.AddDefaulted();
				SlotVerts.AddDefaulted();
			}
			D.PartTris[*Slot].Add(t);
			SlotVerts[*Slot].Add(A);
			SlotVerts[*Slot].Add(B);
			SlotVerts[*Slot].Add(C);
		}
		D.PartVerts.SetNum(SlotVerts.Num());
		for (int32 s = 0; s < SlotVerts.Num(); ++s)
		{
			D.PartVerts[s] = SlotVerts[s].Array();
		}
		D.bValid = true;
		UE_LOG(LogZS, Log, TEXT("%s LOD %d: %d triangles, %d vertices in %d body parts for exact bullet hits"), *Asset->GetName(), LOD, NumIdx / 3, NumVerts, D.PartBones.Num());
		return &D;
	}

	/** Ray O + t * Dir, t in [0, 1], against an axis-aligned box. */
	bool RayHitsBox(const FVector3f& O, const FVector3f& Dir, const FBox3f& Box)
	{
		float T0 = 0.f, T1 = 1.f;
		for (int32 i = 0; i < 3; ++i)
		{
			if (FMath::Abs(Dir[i]) < 1e-6f)
			{
				if (O[i] < Box.Min[i] || O[i] > Box.Max[i]) { return false; }
				continue;
			}
			const float Inv = 1.f / Dir[i];
			float A = (Box.Min[i] - O[i]) * Inv, B = (Box.Max[i] - O[i]) * Inv;
			if (A > B) { Swap(A, B); }
			T0 = FMath::Max(T0, A);
			T1 = FMath::Min(T1, B);
			if (T0 > T1) { return false; }
		}
		return true;
	}
}

bool AZSZombieBase::PassesBodyBounds(const FVector& Start, const FVector& End) const
{
	const USkeletalMeshComponent* M = GetMesh();
	return State != EZSZombieState::Dead && M && M->GetSkeletalMeshAsset() &&
		FMath::PointDistToSegment(M->Bounds.Origin, Start, End) <= M->Bounds.SphereRadius + 20.f;
}

bool AZSZombieBase::TraceBody(const FVector& Start, const FVector& End, FHitResult& OutHit)
{
	if (!PassesBodyBounds(Start, End))
	{
		return false;   // nowhere near
	}
	bool bMeshAvailable = false;
	if (TraceMesh(Start, End, OutHit, &bMeshAvailable))
	{
		return true;
	}
	return !bMeshAvailable && TraceCapsules(Start, End, OutHit);   // capsules only where the mesh can't be read
}

bool AZSZombieBase::TraceMesh(const FVector& Start, const FVector& End, FHitResult& OutHit, bool* bOutMeshAvailable)
{
	if (bOutMeshAvailable)
	{
		*bOutMeshAvailable = false;
	}
	USkeletalMeshComponent* M = GetMesh();
	if (State == EZSZombieState::Dead || !M || !M->GetSkeletalMeshAsset())
	{
		return false;
	}
	const FSkeletalMeshRenderData* RD = M->GetSkeletalMeshAsset()->GetResourceForRendering();
	if (!RD || RD->LODRenderData.Num() == 0)
	{
		return false;
	}
	const int32 LOD = FMath::Clamp(FMath::Max(M->GetPredictedLODLevel(), (int32)RD->CurrentFirstLODIdx), 0, RD->LODRenderData.Num() - 1);
	const FZSMeshHitData* D = GetMeshHitData(M, LOD);
	if (!D)
	{
		return false;
	}
	if (bOutMeshAvailable)
	{
		*bOutMeshAvailable = true;
	}
	if (!PassesBodyBounds(Start, End))
	{
		return false;
	}

	// Skin this frame's pose once (only zombies a shot passes near get here), then box each body part.
	if (SkinnedFrame != GFrameCounter || SkinnedLOD != LOD || SkinnedPositions.Num() != D->NumVerts)
	{
		M->CacheRefToLocalMatrices(SkinRefToLocal);
		const int32 NumBones = SkinRefToLocal.Num();
		SkinnedPositions.SetNumUninitialized(D->NumVerts);
		for (int32 v = 0; v < D->NumVerts; ++v)
		{
			const FVector3f& R = D->RefPos[v];
			FVector3f P(0.f);
			for (int32 k = 0; k < 4; ++k)
			{
				const float Wt = D->InfWeight[v * 4 + k];
				const int32 B = D->InfBone[v * 4 + k];
				if (Wt <= 0.f)
				{
					break;
				}
				if (B < NumBones)
				{
					P += FVector3f(SkinRefToLocal[B].TransformPosition(R)) * Wt;
				}
			}
			SkinnedPositions[v] = P;
		}
		PartBoxes.SetNum(D->PartVerts.Num());
		for (int32 s = 0; s < D->PartVerts.Num(); ++s)
		{
			FBox3f Box(ForceInit);
			for (const int32 V : D->PartVerts[s]) { Box += SkinnedPositions[V]; }
			PartBoxes[s] = Box.ExpandBy(1.f);
		}
		SkinnedFrame = GFrameCounter;
		SkinnedLOD = LOD;
	}

	const FReferenceSkeleton& Ref = M->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<int32, TInlineAllocator<4>> Cuts;
	for (const FName& Cut : Severed)
	{
		const int32 I = Ref.FindBoneIndex(Cut);
		if (I != INDEX_NONE) { Cuts.Add(I); }
	}

	const FTransform CT = M->GetComponentTransform();
	const FVector3f O(CT.InverseTransformPosition(Start));
	const FVector3f E(CT.InverseTransformPosition(End));
	const FVector3f Dir = E - O;
	float BestT = 2.f;
	int32 BestTri = INDEX_NONE;
	int32 BestPart = INDEX_NONE;
	for (int32 s = 0; s < D->PartTris.Num(); ++s)
	{
		const int32 PartBone = D->PartBones[s];
		bool bGone = false;
		for (const int32 Cut : Cuts)
		{
			if (PartBone == Cut || Ref.BoneIsChildOf(PartBone, Cut)) { bGone = true; break; }   // cut-off parts don't stop bullets
		}
		if (bGone || !PartBoxes.IsValidIndex(s) || !RayHitsBox(O, Dir, PartBoxes[s]))
		{
			continue;
		}
		for (const int32 t : D->PartTris[s])
		{
			// Moller-Trumbore, both faces.
			const FVector3f& V0 = SkinnedPositions[D->Indices[t * 3]];
			const FVector3f E1 = SkinnedPositions[D->Indices[t * 3 + 1]] - V0;
			const FVector3f E2 = SkinnedPositions[D->Indices[t * 3 + 2]] - V0;
			const FVector3f P = FVector3f::CrossProduct(Dir, E2);
			const float Det = FVector3f::DotProduct(E1, P);
			if (FMath::Abs(Det) < 1e-8f)
			{
				continue;
			}
			const float Inv = 1.f / Det;
			const FVector3f S = O - V0;
			const float U = FVector3f::DotProduct(S, P) * Inv;
			if (U < 0.f || U > 1.f)
			{
				continue;
			}
			const FVector3f Q = FVector3f::CrossProduct(S, E1);
			const float V = FVector3f::DotProduct(Dir, Q) * Inv;
			if (V < 0.f || U + V > 1.f)
			{
				continue;
			}
			const float T = FVector3f::DotProduct(E2, Q) * Inv;
			if (T >= 0.f && T < BestT)
			{
				BestT = T;
				BestTri = t;
				BestPart = PartBone;
			}
		}
	}
	if (BestTri == INDEX_NONE || BestT > 1.f)
	{
		return false;
	}
	const FVector3f& V0 = SkinnedPositions[D->Indices[BestTri * 3]];
	const FVector3f Cross = FVector3f::CrossProduct(SkinnedPositions[D->Indices[BestTri * 3 + 1]] - V0, SkinnedPositions[D->Indices[BestTri * 3 + 2]] - V0);
	FVector N = CT.TransformVectorNoScale(FVector(Cross)).GetSafeNormal();
	const FVector Ray = End - Start;
	if (FVector::DotProduct(N, Ray) > 0.f)
	{
		N = -N;
	}
	const FVector Where = Start + Ray * BestT;
	OutHit = FHitResult(this, M, Where, N);
	OutHit.ImpactPoint = Where;
	OutHit.ImpactNormal = N;
	OutHit.TraceStart = Start;
	OutHit.TraceEnd = End;
	OutHit.Distance = Ray.Size() * BestT;
	OutHit.Time = BestT;
	OutHit.bBlockingHit = true;
	OutHit.BoneName = Ref.GetBoneName(BestPart);
	return true;
}

bool AZSZombieBase::TraceCapsules(const FVector& Start, const FVector& End, FHitResult& OutHit)
{
	USkeletalMeshComponent* M = GetMesh();
	if (!PassesBodyBounds(Start, End))
	{
		return false;
	}
	if (!bHitCapsulesBuilt)
	{
		BuildHitCapsules();
	}
	const FVector Ray = End - Start;
	const float Len = Ray.Size();
	if (Len < 1.f)
	{
		return false;
	}
	const FVector Dir = Ray / Len;
	const float Scale = M->GetComponentScale().X;
	const FReferenceSkeleton& Ref = M->GetSkeletalMeshAsset()->GetRefSkeleton();

	float Best = Len;
	const FHitCapsule* BestCap = nullptr;
	FVector BestAxis = FVector::ZeroVector;
	for (const FHitCapsule& C : HitCapsules)
	{
		bool bGone = false;
		for (const FName& Cut : Severed)
		{
			const int32 CutIndex = Ref.FindBoneIndex(Cut);
			if (CutIndex != INDEX_NONE && (C.Bone == CutIndex || Ref.BoneIsChildOf(C.Bone, CutIndex)))
			{
				bGone = true;
				break;
			}
		}
		if (bGone)
		{
			continue;
		}
		const FVector PB = M->GetBoneTransform(C.Bone).GetLocation();
		FVector A = PB, B;
		if (C.To != INDEX_NONE)
		{
			B = UZSGoreSubsystem::JointTransform(M, C.To).GetLocation();   // the cut end of a stump, not the bone's stale spot
		}
		else
		{
			const FVector D = (PB - UZSGoreSubsystem::JointTransform(M, C.From).GetLocation()).GetSafeNormal();
			A = PB + D * C.Off0 * Scale;
			B = PB + D * C.Off1 * Scale;
		}
		const float R = C.Radius * Scale;
		FVector OnRay, OnAxis;
		FMath::SegmentDistToSegmentSafe(Start, End, A, B, OnRay, OnAxis);
		const float DistSq = FVector::DistSquared(OnRay, OnAxis);
		if (DistSq > R * R)
		{
			continue;
		}
		// Back up from the closest approach to roughly where the ray enters the capsule.
		const float SinT = FMath::Max(0.35f, FVector::CrossProduct(Dir, (B - A).GetSafeNormal()).Size());
		const float T = FMath::Max(0.f, FVector::Dist(Start, OnRay) - FMath::Min(FMath::Sqrt(R * R - DistSq) / SinT, R));
		if (T < Best)
		{
			Best = T;
			BestCap = &C;
			BestAxis = OnAxis;
		}
	}
	if (!BestCap)
	{
		return false;
	}
	const FVector Where = Start + Dir * Best;
	OutHit = FHitResult(this, M, Where, (Where - BestAxis).GetSafeNormal());
	OutHit.ImpactPoint = Where;
	OutHit.ImpactNormal = OutHit.Normal;
	OutHit.TraceStart = Start;
	OutHit.TraceEnd = End;
	OutHit.Distance = Best;
	OutHit.Time = Best / Len;
	OutHit.bBlockingHit = true;
	OutHit.BoneName = Ref.GetBoneName(BestCap->Bone);
	return true;
}

void AZSZombieBase::StartPhysicalHit(FName Bone, const FVector& Direction, float Damage)
{
	// Visual-only jolt: the mesh rocks back / twists around the hips and springs back. (This used to hand the upper
	// body to physics for a moment, which could pull the hit boxes off the drawn body so quick follow-up body shots
	// missed.) The physics bodies stay kinematic and always match what you see.
	if (bCrawling)
	{
		return;
	}
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Direction.GetSafeNormal());   // X forward, Y right
	const FString B = Bone.ToString().ToLower();
	const bool bHead = B.Contains(TEXT("head")) || B.Contains(TEXT("neck"));
	const bool bLeg = B.StartsWith(TEXT("thigh")) || B.StartsWith(TEXT("calf")) || B.StartsWith(TEXT("foot"));
	const float K = FMath::Clamp(Damage / 30.f, 0.6f, 2.2f) * (bHead ? 1.5f : 1.f);
	// Shot from the front (Local.X < 0) pitches the body back; from the side, rolls it away; always a little twist.
	// Gentler than it was: the per-bone jolt (UZSZombieAnimInstance::AddHitPunch) now carries most of the hit, this
	// only rocks the whole body a little so it reads as weight, not a wobble.
	JoltVel.Pitch += -Local.X * 95.f * K * (bLeg ? 0.4f : 1.f);
	JoltVel.Roll += Local.Y * 75.f * K;
	JoltVel.Yaw += FMath::FRandRange(-1.f, 1.f) * 45.f * K;
	HitReactAlpha = 1.f;
	// A leg shot buckles the knee: the stride stalls for longer (aim low to slow a rush down).
	if (bLeg && ZombieType != EZSZombieType::Brute)
	{
		LegBuckleTime = FMath::Max(LegBuckleTime, 0.55f * FMath::Min(K, 1.5f));
	}
}

void AZSZombieBase::UpdatePhysicalHit(float DeltaSeconds)
{
	if (State == EZSZombieState::Dead)
	{
		return;
	}
	// Jolt spring (stiff, quick: each hit is a sharp rock that's gone in ~0.3 s).
	const float Kp = 160.f, Kd = 16.f;
	auto Spring = [DeltaSeconds, Kp, Kd](double& X, double& V) { V += (-Kp * X - Kd * V) * DeltaSeconds; X += V * DeltaSeconds; };
	Spring(Jolt.Pitch, JoltVel.Pitch);
	Spring(Jolt.Roll, JoltVel.Roll);
	Spring(Jolt.Yaw, JoltVel.Yaw);
	Jolt.Pitch = FMath::Clamp(Jolt.Pitch, -25.0, 25.0);
	Jolt.Roll = FMath::Clamp(Jolt.Roll, -20.0, 20.0);
	Jolt.Yaw = FMath::Clamp(Jolt.Yaw, -20.0, 20.0);
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		// Rotate the mesh about the capsule centre (roughly the hips), not its feet.
		const FQuat J = Jolt.Quaternion();
		// Feet at the bottom of the capsule, whatever its height (crawlers shrink it: a fixed -90 sank them into the floor,
		// where bullets hit the floor instead - unkillable crawlers).
		const float Half = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		MeshComp->SetRelativeLocationAndRotation(J.RotateVector(FVector(0.f, 0.f, -Half)), J * FRotator(0.f, -90.f, 0.f).Quaternion());
	}
	if (HitReactAlpha > 0.f || LegBuckleTime > 0.f)
	{
		HitReactAlpha = FMath::Max(0.f, HitReactAlpha - DeltaSeconds / 0.35f);
		LegBuckleTime = FMath::Max(0.f, LegBuckleTime - DeltaSeconds);
		// Stopping power: the stride stutters while the hit plays out (more, and longer, from a leg shot).
		if (UCharacterMovementComponent* Move = GetCharacterMovement(); Move && !bCrawling)
		{
			const float Slow = FMath::Max(0.6f * HitReactAlpha, LegBuckleTime > 0.f ? 0.75f : 0.f);
			Move->MaxWalkSpeed = MoveSpeed * BuffMultiplier * (1.f - Slow);
		}
	}
}

void AZSZombieBase::StopPhysicalHit()
{
	HitReactAlpha = 0.f;
	Jolt = JoltVel = FRotator::ZeroRotator;
}

void AZSZombieBase::UpdateRagdollBlend(float DeltaSeconds)
{
	if (!bBlendingToRagdoll)
	{
		return;
	}
	USkeletalMeshComponent* MeshComp = GetMesh();
	RagdollBlend = FMath::Min(1.f, RagdollBlend + DeltaSeconds / FMath::Max(RagdollBlendTime, 0.05f));
	// Ease in: the death clip leads (the knees go, the body turns), then physics takes the weight.
	const float W = RagdollBlend * RagdollBlend * (3.f - 2.f * RagdollBlend);
	MeshComp->SetAllBodiesPhysicsBlendWeight(W);
	if (RagdollBlend >= 1.f)
	{
		bBlendingToRagdoll = false;
		MeshComp->bBlendPhysics = true;
		if (UZSZombieAnimInstance* Anim = GetZombieAnim())
		{
			Anim->Freeze();
		}
	}
}

void AZSZombieBase::EnterRagdoll()
{
	StopPhysicalHit();
	// Fluid deaths: the first part of a death clip plays while the ragdoll blends in over 0.35 s, instead of the body
	// going limp in one frame and being thrown. Crawlers and the boss drop straight to physics.
	UZSZombieAnimInstance* DyingAnim = GetZombieAnim();
	bool bBlend = false;
	if (CVarZSDeathBlend.GetValueOnGameThread() != 0 && DeathAnims.Num() > 0 && !bCrawling && !IsBoss() && DyingAnim
		&& !GetMesh()->IsSimulatingPhysics())
	{
		// Falls away from the shot (and a headshot snaps the head first): the mocap falls lead the ragdoll for longer, so
		// the body is seen to go down before physics takes the weight.
		UAnimSequence* Clip = PickDeathClip();
		const bool bMocapFall = Clip && !DeathAnims.Contains(Clip);
		RagdollBlendTime = bMocapFall ? 0.55f : 0.35f;
		bBlend = Clip && DyingAnim->PlayAction(Clip, bMocapFall ? 1.15f : 1.35f, 0.08f, 0.2f) > 0.f;
	}
	if (!bBlend && DyingAnim)
	{
		DyingAnim->Freeze();
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	Move->SetComponentTickEnabled(false);

	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->SetCollisionProfileName(FName(TEXT("Ragdoll")));
	MeshComp->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	MeshComp->SetEnableGravity(true);
	MeshComp->SetAllBodiesSimulatePhysics(true);
	MeshComp->SetSimulatePhysics(true);
	if (bBlend)
	{
		RagdollBlend = 0.f;
		bBlendingToRagdoll = true;
		MeshComp->bBlendPhysics = false;
		MeshComp->SetAllBodiesPhysicsBlendWeight(0.f);
	}
	else
	{
		MeshComp->SetAllBodiesPhysicsBlendWeight(1.f);
		MeshComp->bBlendPhysics = true;
	}
	// Limp, not a statue: some packs' physics assets lock joints or drive them, so the corpse tipped over in one stiff
	// piece over a second or more ("they just stand there"). Every joint gets a loose limit and no motor.
	for (FConstraintInstance* CI : MeshComp->Constraints)
	{
		if (!CI)
		{
			continue;
		}
		const float Swing = 40.f, Twist = 30.f;
		if (CI->GetAngularSwing1Motion() == EAngularConstraintMotion::ACM_Locked) { CI->SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Limited, Swing); }
		if (CI->GetAngularSwing2Motion() == EAngularConstraintMotion::ACM_Locked) { CI->SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Limited, Swing); }
		if (CI->GetAngularTwistMotion() == EAngularConstraintMotion::ACM_Locked) { CI->SetAngularTwistLimit(EAngularConstraintMotion::ACM_Limited, Twist); }
		CI->SetOrientationDriveTwistAndSwing(false, false);
		CI->SetAngularVelocityDriveTwistAndSwing(false, false);
		CI->SetOrientationDriveSLERP(false);
		CI->SetAngularVelocityDriveSLERP(false);
		CI->SetLinearPositionDrive(false, false, false);
		CI->SetLinearVelocityDrive(false, false, false);
	}
	for (FBodyInstance* BI : MeshComp->Bodies)
	{
		if (BI)
		{
			BI->LinearDamping = 0.05f;
			BI->AngularDamping = 0.6f;
			BI->UpdateDampingProperties();
		}
	}
	MeshComp->WakeAllRigidBodies();

	// Shove from the killing shot: the hit body gets most of it, the pelvis a little so the whole body reacts.
	const float Scale = FMath::Clamp(LastHitDamage / 35.f, 0.7f, 1.8f) * (bLastHitHead ? 1.2f : 1.f);
	// A push, not a launch (owner: "not that their bodies just fly away"): ~250 cm/s at the hit body.
	const FVector Push = LastHitDirection * DeathImpulse * 0.028f * Scale;
	if (LastHitBone != NAME_None && MeshComp->GetBodyInstance(LastHitBone))
	{
		MeshComp->AddImpulse(Push, LastHitBone, true);
	}
	MeshComp->AddImpulse(Push * 0.35f + FVector(0.f, 0.f, 60.f), TEXT("pelvis"), true);
	// Knees buckle: the shins kick forward a little and the hips drop, so the body folds instead of toppling like a plank.
	const FVector Fwd = GetActorForwardVector();
	for (const TCHAR* Shin : { TEXT("calf_l"), TEXT("calf_r") })
	{
		if (MeshComp->GetBodyInstance(Shin)) { MeshComp->AddImpulse(Fwd * 140.f, Shin, true); }
	}
	MeshComp->AddImpulse(FVector(0.f, 0.f, -220.f) - Fwd * 60.f, TEXT("pelvis"), true);
}

// =============================================================================================
// Specials (Milestone 11)
// =============================================================================================

namespace
{
	const TCHAR* MannequinSkeleton = TEXT("/Game/Zombie_deaths_crawls/demo/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin");
	const TCHAR* CrawlPath = TEXT("/Game/Zombie_deaths_crawls/Animations/");

	UAnimSequence* LoadCrawl(const TCHAR* Name)
	{
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s%s.%s"), CrawlPath, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

FText AZSZombieBase::TypeName(EZSZombieType Type)
{
	switch (Type)
	{
	case EZSZombieType::Runner:   return NSLOCTEXT("ZS", "ZRunner", "RUNNER");
	case EZSZombieType::Crawler:  return NSLOCTEXT("ZS", "ZCrawler", "CRAWLER");
	case EZSZombieType::Exploder: return NSLOCTEXT("ZS", "ZExploder", "BLOATER");
	case EZSZombieType::Spitter:  return NSLOCTEXT("ZS", "ZSpitter", "SPITTER");
	case EZSZombieType::Brute:    return NSLOCTEXT("ZS", "ZBrute", "BRUTE");
	case EZSZombieType::Screamer: return NSLOCTEXT("ZS", "ZScreamer", "SCREAMER");
	case EZSZombieType::Boss:     return NSLOCTEXT("ZS", "ZBoss", "THE ABOMINATION");
	default:                      return NSLOCTEXT("ZS", "ZWalker", "WALKER");
	}
}

void AZSZombieBase::AddGlowingEyes()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	const USkeletalMesh* Asset = MeshComp ? MeshComp->GetSkeletalMeshAsset() : nullptr;
	const float Glow = CVarEyeGlow.GetValueOnGameThread();
	static const FName HeadBone(TEXT("head"));
	const int32 HeadIdx = Asset ? Asset->GetRefSkeleton().FindBoneIndex(HeadBone) : INDEX_NONE;
	if (HeadIdx == INDEX_NONE || IsBoss() || Glow <= 0.f)
	{
		return;
	}
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Sphere || !Paint)
	{
		return;
	}
	// The head's reference pose in component space: eyes sit forward (+Y, the way the mannequin faces) and up from the
	// head bone; convert that spot into the head bone's own space so the eyes follow every animation.
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	auto RefCS = [&Ref](int32 Bone)
	{
		FTransform T = FTransform::Identity;
		for (int32 i = Bone; i != INDEX_NONE; i = Ref.GetParentIndex(i))
		{
			T = T * Ref.GetRefBonePose()[i];
		}
		return T;
	};
	const FTransform HeadCS = RefCS(HeadIdx);
	// Which way this body faces in its own space: heel to toe (meshes from different packs don't all face +Y).
	FVector Fwd(0.f, 1.f, 0.f);
	const int32 Foot = Ref.FindBoneIndex(TEXT("foot_l")), Ball = Ref.FindBoneIndex(TEXT("ball_l"));
	if (Foot != INDEX_NONE && Ball != INDEX_NONE)
	{
		const FVector Toe = (RefCS(Ball).GetLocation() - RefCS(Foot).GetLocation()).GetSafeNormal2D();
		if (!Toe.IsNearlyZero())
		{
			Fwd = Toe;
		}
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Fwd);
	TArray<FString> Parts;
	CVarEyeOffset.GetValueOnGameThread().ParseIntoArray(Parts, TEXT(","));
	const FVector Off = Parts.Num() == 3 ? FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])) : FVector(3.3f, 11.f, 8.5f);
	// Two shared materials (amber, red) for every zombie, so the eyes batch instead of one material each.
	static TWeakObjectPtr<UMaterialInstanceDynamic> Shared[2];
	TWeakObjectPtr<UMaterialInstanceDynamic>& Slot = Shared[IsSpecial() ? 1 : 0];
	if (!Slot.IsValid() || Slot->GetWorld() != GetWorld())
	{
		UMaterialInstanceDynamic* New = UMaterialInstanceDynamic::Create(Paint, GetWorld());
		New->SetVectorParameterValue(TEXT("Color"), IsSpecial() ? FLinearColor(1.f, 0.08f, 0.03f) : FLinearColor(1.f, 0.42f, 0.04f));
		New->SetScalarParameterValue(TEXT("Emissive"), Glow);
		Slot = New;
	}
	UMaterialInstanceDynamic* MID = Slot.Get();
	for (const float EyeSide : { -1.f, 1.f })
	{
		// UE4-mannequin heads (no neck_02) carry the face further in front of the head bone than UE5 ones.
		const bool bUE4Head = Ref.FindBoneIndex(TEXT("neck_02")) == INDEX_NONE;
		const float Forward = Off.Y + (bUE4Head ? CVarEyeUE4Extra.GetValueOnGameThread() : 0.f);
		const float Up = Off.Z - (bUE4Head ? 4.f : 0.f);
		const FVector CS = HeadCS.GetLocation() + Side * (Off.X * EyeSide) + Fwd * Forward + FVector(0.f, 0.f, Up);
		UStaticMeshComponent* Eye = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Eye->SetStaticMesh(Sphere);
		Eye->SetMaterial(0, MID);
		Eye->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Eye->SetCanEverAffectNavigation(false);
		Eye->SetGenerateOverlapEvents(false);
		Eye->SetCastShadow(false);
		Eye->SetCachedMaxDrawDistance(4500.f);
		Eye->bAffectDynamicIndirectLighting = false;
		Eye->bAffectDistanceFieldLighting = false;
		Eye->SetupAttachment(MeshComp, HeadBone);
		Eye->SetRelativeLocation(HeadCS.InverseTransformPosition(CS));
		Eye->SetRelativeScale3D(FVector(0.017f));
		Eye->RegisterComponent();
		Eyes.Add(Eye);
	}
}

void AZSZombieBase::PutOutEyes()
{
	for (UStaticMeshComponent* Eye : Eyes)
	{
		if (Eye)
		{
			Eye->DestroyComponent();
		}
	}
	Eyes.Reset();
}

void AZSZombieBase::ApplySpecialLook()
{
	FLinearColor Glow(0.f, 0.f, 0.f, 0.f);
	float Scale = 1.f;
	// With only two bodies, height varies the crowd (the drawn body only; the capsule keeps its size).
	GetMesh()->SetRelativeScale3D(FVector(FMath::FRandRange(0.94f, 1.06f)));
	switch (ZombieType)
	{
	case EZSZombieType::Exploder: Glow = FLinearColor(1.f, 0.25f, 0.02f, 0.35f); Scale = 1.12f; break;
	case EZSZombieType::Spitter:  Glow = FLinearColor(0.3f, 1.f, 0.05f, 0.3f); break;
	case EZSZombieType::Brute:    Glow = FLinearColor(0.5f, 0.02f, 0.02f, 0.18f); Scale = 1.4f; break;
	case EZSZombieType::Screamer: Glow = FLinearColor(0.7f, 0.5f, 1.f, 0.3f); Scale = 0.95f; break;
	default: break;
	}
	if (bAlpha)
	{
		Glow = FLinearColor(1.f, 0.18f, 0.02f, 0.14f);   // a faint ember rim: the one to find in the crowd
		Scale = 1.16f;
	}
	// (Plated ones wear no rim: under a torch it turned them into see-through ghosts. Their bar and sparks tell.)
	if (Glow.A > 0.f && GetWorld())
	{
		// Under a roof (a stash house) the rim, unlit, is all the eye adapts to: much fainter indoors.
		FHitResult Roof;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRoofCheck), false, this);
		const FVector From = GetActorLocation() + FVector(0.f, 0.f, 120.f);
		if (GetWorld()->LineTraceSingleByChannel(Roof, From, From + FVector(0.f, 0.f, 600.f), ECC_Visibility, Q))
		{
			Glow.A *= 0.3f;
		}
	}
	if (Scale != 1.f)
	{
		SetActorScale3D(FVector(Scale));
	}
	if (Glow.A > 0.f)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Glow.M_ZS_Glow"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(Glow.R, Glow.G, Glow.B));
			MID->SetScalarParameterValue(TEXT("Opacity"), Glow.A);
			MID->SetScalarParameterValue(TEXT("Fresnel"), 2.5f);
			SetOverlayOnBody(MID);
		}
	}
	// The dismemberment zombies come in toxic (_Skin2) and burned (_Skin3) skins: bloaters and spitters are toxic, brutes burned.
	if (ZombieType == EZSZombieType::Exploder || ZombieType == EZSZombieType::Spitter || ZombieType == EZSZombieType::Brute || bAlpha)
	{
		const TCHAR* Want = (ZombieType == EZSZombieType::Brute || bAlpha) ? TEXT("_Skin3") : TEXT("_Skin2");
		USkeletalMeshComponent* MeshComp = GetMesh();
		for (int32 Slot = 0; Slot < MeshComp->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Current = MeshComp->GetMaterial(Slot);
			const FString Path = Current ? Current->GetPathName() : FString();
			if (!Path.Contains(TEXT("/Dismember/")))
			{
				continue;
			}
			const FString NewPath = Path.Replace(TEXT("_Skin1"), Want).Replace(TEXT("_Skin2"), Want).Replace(TEXT("_Skin3"), Want);
			if (NewPath != Path)
			{
				if (UMaterialInterface* Variant = LoadObject<UMaterialInterface>(nullptr, *NewPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					MeshComp->SetMaterial(Slot, Variant);
				}
			}
		}
	}
	if (ZombieType == EZSZombieType::Crawler)
	{
		BecomeCrawler(true);
	}
}

void AZSZombieBase::BecomeCrawler(bool bHideLegs)
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	USkeleton* Mine = MeshComp->GetSkeletalMeshAsset() ? MeshComp->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	USkeleton* Manny = LoadObject<USkeleton>(nullptr, MannequinSkeleton, nullptr, LOAD_NoWarn | LOAD_Quiet);
	UAnimSequence* Crawl = LoadCrawl(TEXT("A_zombie_crawl_front"));
	UAnimSequence* Idle = LoadCrawl(TEXT("A_Zombie_Crawls_idle_1"));
	if (!Mine || !Manny || !Crawl)
	{
		// No crawl clips on this PC: losing the legs is fatal instead.
		if (!bHideLegs && Health) { Health->Kill(nullptr, nullptr); }
		return;
	}
	if (!Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Manny)))
	{
		Mine->AddCompatibleSkeleton(Manny);   // same bone names: the mannequin crawl clips play on the zombie skeleton
	}
	bCrawling = true;
	if (bHideLegs)
	{
		for (const TCHAR* Leg : { TEXT("calf_l"), TEXT("calf_r") })
		{
			MeshComp->HideBoneByName(Leg, PBO_Term);   // no invisible frozen calves stopping bullets
			Severed.Add(Leg);
		}
	}
	GetCapsuleComponent()->SetCapsuleHalfHeight(40.f);
	MeshComp->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
	MoveSpeed = FMath::FRandRange(85.f, 115.f) * SpeedMultiplier;
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	AttackRange = 110.f;
	AttackAnims.Reset();
	for (const TCHAR* A : { TEXT("A_Zombie_crawl_biting_1"), TEXT("A_Zombie_crawl_biting_2") })
	{
		if (UAnimSequence* Anim = LoadCrawl(A)) { AttackAnims.Add(Anim); }
	}
	Appearance.AttackHitFractions = { 0.5f, 0.5f };
	HitAnims.Reset();
	if (UZSZombieAnimInstance* Anim = GetZombieAnim())
	{
		Anim->StopAction(0.1f);
		Anim->StopUpperAction(0.1f);
		Anim->SetLocomotion(Idle ? Idle : Crawl, Crawl, Crawl, 75.f, 75.f);
	}
	if (bGrabbing)
	{
		// Its legs went from under it with you in its arms: it lets go.
		bGrabbing = false;
		if (AZSPlayerCharacter* Held = Cast<AZSPlayerCharacter>(GetTarget()); Held && Held->GetGrabber() == this)
		{
			Held->EndGrab(false);
		}
	}
	bShoveStagger = false;
	if (State == EZSZombieState::Attacking || State == EZSZombieState::Staggered)
	{
		State = EZSZombieState::Chasing;
		StateTime = 0.f;
	}
}

void AZSZombieBase::Hurry(float Speed)
{
	if (State == EZSZombieState::Dead || bCrawling || IsBoss() || MoveSpeed >= Speed)
	{
		return;
	}
	MoveSpeed = Speed;
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed * BuffMultiplier;
}

void AZSZombieBase::ApplySpeedBuff(float Multiplier, float Duration)
{
	if (State == EZSZombieState::Dead || ZombieType == EZSZombieType::Brute)
	{
		return;
	}
	// The stronger pace wins and runs its own time; an equal one tops the clock up; a weaker one (an alpha's aura
	// under a rush) waits until the stronger has worn off - it must not keep it alive.
	if (Multiplier > BuffMultiplier + 0.005f)
	{
		BuffMultiplier = Multiplier;
		BuffTime = Duration;
	}
	else if (Multiplier > BuffMultiplier - 0.005f)
	{
		BuffTime = FMath::Max(BuffTime, Duration);
	}
	else
	{
		return;
	}
	if (!IsLurking())
	{
		GetCharacterMovement()->MaxWalkSpeed = MoveSpeed * BuffMultiplier;
	}
}

bool AZSZombieBase::HasLineOfSight(const APawn* Target) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSZombieLOS), false, this);
	Params.AddIgnoredActor(Target);
	return !GetWorld()->LineTraceSingleByChannel(Hit, GetMesh()->GetSocketLocation(TEXT("head")), Target->GetActorLocation() + FVector(0, 0, 40.f), ECC_Visibility, Params);
}

void AZSZombieBase::UpdateSpecial(float DeltaSeconds)
{
	SpecialCooldown = FMath::Max(0.f, SpecialCooldown - DeltaSeconds);
	if (bAlpha && !IsLurking() && State != EZSZombieState::Dead)
	{
		// The pack runs at the alpha's pace while it lives (renewed each second, so it lapses once it's down).
		AlphaAuraTimer -= DeltaSeconds;
		if (AlphaAuraTimer <= 0.f)
		{
			AlphaAuraTimer = 1.f;
			for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
			{
				AZSZombieBase* Z = *It;
				if (Z != this && !Z->IsDead() && !Z->IsLurking() && FVector::DistSquared(Z->GetActorLocation(), GetActorLocation()) < FMath::Square(1000.f))
				{
					Z->ApplySpeedBuff(1.15f, 1.3f);
				}
			}
		}
	}
	if (BuffTime > 0.f)
	{
		BuffTime -= DeltaSeconds;
		if (BuffTime <= 0.f)
		{
			BuffMultiplier = 1.f;
			if (!IsLurking())   // a lurker keeps its shuffle (WakeUp restores the full pace)
			{
				GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
			}
		}
	}
	if (ChargeTime > 0.f)
	{
		ChargeTime -= DeltaSeconds;
		if (const APawn* T = GetTarget())
		{
			AddMovementInput((T->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
		}
		if (ChargeTime <= 0.f)
		{
			GetCharacterMovement()->MaxWalkSpeed = MoveSpeed * BuffMultiplier;
			if (UZSZombieAnimInstance* Anim = GetZombieAnim())
			{
				Anim->SetLocomotion(LoadAnim(Appearance.Idles.Num() ? Appearance.Idles[0] : FString()), LoadAnim(Appearance.Walks.Num() ? Appearance.Walks[0] : FString()), LoadAnim(Appearance.Run), Appearance.WalkAnimSpeed, Appearance.RunAnimSpeed);
			}
			PickLocomotion(false);   // a mocap body goes back to its own gait, not the pack's first walk
		}
	}

	if (SpecialTime < 0.f)
	{
		return;
	}
	// A running special action: spit, scream or exploder fuse.
	SpecialTime += DeltaSeconds;
	FaceTarget(DeltaSeconds, 6.f);
	switch (ZombieType)
	{
	case EZSZombieType::Spitter:
		if (!bSpecialFired && SpecialTime >= 0.55f) { bSpecialFired = true; FireSpit(); }
		if (SpecialTime >= 1.1f) { SpecialTime = -1.f; State = EZSZombieState::Chasing; StateTime = 0.f; RepathTimer = 0.f; }
		break;
	case EZSZombieType::Screamer:
		if (!bSpecialFired && SpecialTime >= 0.6f) { bSpecialFired = true; Scream(); }
		if (SpecialTime >= 1.8f) { SpecialTime = -1.f; State = EZSZombieState::Chasing; StateTime = 0.f; RepathTimer = 0.f; }
		break;
	case EZSZombieType::Exploder:
		// Fuse: swell and flash, then burst.
		SetActorScale3D(FVector(1.12f + SpecialTime * 0.25f + 0.04f * FMath::Sin(SpecialTime * 40.f)));
		if (SpecialTime >= 1.0f) { SpecialTime = -1.f; Health->Kill(nullptr, this); }
		break;
	default:
		SpecialTime = -1.f;
		break;
	}
}

bool AZSZombieBase::TrySpecialAction(float Dist2D, APawn* Target)
{
	auto Begin = [this](UAnimSequence* Anim, float Rate)
	{
		if (AZSZombieAIController* AI = Cast<AZSZombieAIController>(GetController())) { AI->StopMovement(); }
		GetCharacterMovement()->StopMovementImmediately();
		SpecialTime = 0.f;
		bSpecialFired = false;
		if (Anim && GetZombieAnim()) { GetZombieAnim()->PlayAction(Anim, Rate, 0.12f, 0.2f); }
	};
	switch (ZombieType)
	{
	case EZSZombieType::Exploder:
		if (Dist2D < 230.f)
		{
			Begin(RageAnim, 1.6f);
			return true;
		}
		break;
	case EZSZombieType::Spitter:
		if (SpecialCooldown <= 0.f && Dist2D > 450.f && Dist2D < 1800.f && HasLineOfSight(Target))
		{
			Begin(AttackAnims.Num() ? AttackAnims[0].Get() : nullptr, 1.2f);
			SpecialCooldown = FMath::FRandRange(3.f, 4.5f);
			return true;
		}
		break;
	case EZSZombieType::Screamer:
		if (SpecialCooldown <= 0.f && Dist2D < 2500.f && HasLineOfSight(Target))
		{
			Begin(RageAnim, 1.f);
			SpecialCooldown = FMath::FRandRange(9.f, 12.f);
			return true;
		}
		break;
	case EZSZombieType::Brute:
		if (SpecialCooldown <= 0.f && ChargeTime <= 0.f && Dist2D > 500.f && Dist2D < 1400.f && HasLineOfSight(Target))
		{
			// Charge: sprint straight at the player for a moment.
			ChargeTime = 1.7f;
			SpecialCooldown = FMath::FRandRange(7.f, 10.f);
			GetCharacterMovement()->MaxWalkSpeed = 560.f * ZSGamePace();
			if (UZSZombieAnimInstance* Anim = GetZombieAnim())
			{
				UAnimSequence* Run = LoadAnim(Appearance.Run);
				Anim->SetLocomotion(Run, Run, Run, Appearance.RunAnimSpeed, Appearance.RunAnimSpeed);
			}
		}
		break;
	default:
		break;
	}
	return false;
}

void AZSZombieBase::FireSpit()
{
	const APawn* Target = GetTarget();
	if (!Target)
	{
		return;
	}
	const FVector From = GetMesh()->GetSocketLocation(TEXT("head")) + GetActorForwardVector() * 40.f;
	// Lead the target a little.
	const FVector Aim = Target->GetActorLocation() + Target->GetVelocity() * 0.5f - FVector(0, 0, 60.f);
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AZSSpitProjectile* Spit = GetWorld()->SpawnActor<AZSSpitProjectile>(AZSSpitProjectile::StaticClass(), FTransform(From), Params))
	{
		Spit->Launch(AZSSpitProjectile::AimVelocity(From, Aim, 1400.f));
	}
}

void AZSZombieBase::Scream()
{
	int32 Buffed = 0;
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 1800.f)
		{
			It->ApplySpeedBuff(1.45f, 7.f);
			++Buffed;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Screamer enraged %d zombies."), Buffed);
}

void AZSZombieBase::Explode()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	const FVector Center = GetMesh()->GetSocketLocation(TEXT("spine_03"));
	const float Radius = 420.f;

	// Hurts the player (falloff) and other zombies; kills credit whoever killed the exploder.
	if (APawn* P = GetTarget())
	{
		const float D = FVector::Dist(P->GetActorLocation(), Center);
		if (D < Radius)
		{
			UGameplayStatics::ApplyDamage(P, 15.f + 50.f * (1.f - D / Radius), nullptr, this, UDamageType::StaticClass());
		}
	}
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead())
		{
			const float D = FVector::Dist(It->GetActorLocation(), Center);
			if (D < Radius)
			{
				FPointDamageEvent Ev;
				Ev.Damage = 120.f * (1.f - D / Radius) + 20.f;
				Ev.ShotDirection = (It->GetActorLocation() - Center).GetSafeNormal();
				Ev.HitInfo.ImpactPoint = It->GetActorLocation();
				It->TakeDamage(Ev.Damage, Ev, LastInstigator.Get(), this);
			}
		}
	}

	if (UZSGoreSubsystem* Gore = GetWorld()->GetSubsystem<UZSGoreSubsystem>())
	{
		Gore->SpawnGibs(Center, FVector::UpVector, 14, 1.4f);
		Gore->SplatterNearCamera(Center, 700.f, 1.f);
	}
	if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		for (int32 i = 0; i < 6; ++i)
		{
			Blood->SpawnHitBlood(Center, (FMath::VRand() + FVector(0, 0, 0.3f)).GetSafeNormal(), 2.f);
		}
		Blood->SpawnPool(Center - FVector(0, 0, 80.f));
	}
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Medium_1-1_Cue.Explosion_Medium_1-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Center);
	}
	// Nothing left of it.
	if (UZSGoreSubsystem::DismemberEnabled())
	{
		GetMesh()->SetVisibility(false, true);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetLifeSpan(1.f);
	}
}

bool AZSZombieBase::CanReachTarget(const AActor* Target, bool bForce)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Target || (!bForce && Now - LastReachCheck < 0.2f))
	{
		return bReachClear;
	}
	LastReachCheck = Now;
	// Static geometry that would stop a person (walls, the level): query-only shapes such as interaction boxes don't count.
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSZombieReach), false, this);
	Q.AddIgnoredActor(Target);
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const FVector To = Target->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	bReachClear = true;
	for (int32 Try = 0; Try < 4; ++Try)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, From, To, Objects, Q))
		{
			break;
		}
		const UPrimitiveComponent* C = Hit.GetComponent();
		if (C && C->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block && C->GetCollisionEnabled() != ECollisionEnabled::QueryOnly)
		{
			bReachClear = false;
			break;
		}
		Q.AddIgnoredComponent(C);
	}
	return bReachClear;
}

FName AZSZombieBase::SeverBoneFor(FName HitBone)
{
	const FString B = HitBone.ToString().ToLower();
	const TCHAR* Side = B.EndsWith(TEXT("_l")) ? TEXT("_l") : (B.EndsWith(TEXT("_r")) ? TEXT("_r") : nullptr);
	if (B.Contains(TEXT("head")) || B.Contains(TEXT("neck"))) { return TEXT("head"); }
	if (!Side) { return NAME_None; }
	if (B.Contains(TEXT("hand")) || B.Contains(TEXT("lowerarm"))) { return FName(*(FString(TEXT("lowerarm")) + Side)); }
	if (B.Contains(TEXT("upperarm"))) { return FName(*(FString(TEXT("upperarm")) + Side)); }
	if (B.Contains(TEXT("calf")) || B.Contains(TEXT("foot"))) { return FName(*(FString(TEXT("calf")) + Side)); }
	if (B.Contains(TEXT("thigh"))) { return FName(*(FString(TEXT("thigh")) + Side)); }
	return NAME_None;
}

void AZSZombieBase::Sever(FName Bone, const FVector& Direction)
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp->GetBoneIndex(Bone) == INDEX_NONE)
	{
		return;
	}
	Severed.Add(Bone);
	UE_LOG(LogZS, Log, TEXT("Severed %s on %s"), *Bone.ToString(), *GetName());
	const FVector Where = MeshComp->GetSocketLocation(Bone);
	if (UZSGoreSubsystem* Gore = GetWorld()->GetSubsystem<UZSGoreSubsystem>())
	{
		Gore->SpawnSeveredPart(MeshComp, Bone, Direction);   // before hiding it: the copy takes the current pose
	}
	MeshComp->HideBoneByName(Bone, PBO_Term);
	if (Bone == TEXT("head") || Bone == TEXT("neck_01") || Bone == TEXT("neck_02"))
	{
		PutOutEyes();
	}
	if (UZSGoreSubsystem* Gore = GetWorld()->GetSubsystem<UZSGoreSubsystem>())
	{
		const bool bHead = Bone == TEXT("head");
		Gore->SpawnGibs(Where, Direction, bHead ? 7 : 2, bHead ? 0.7f : 0.5f);   // bits of skull and flesh; the real part flies off
		if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			// A burst of blood out of the wound, mostly along the shot and up.
			for (int32 i = 0; i < (bHead ? 4 : 2); ++i)
			{
				Blood->SpawnHitBlood(Where, (Direction + FMath::VRand() * 0.5f + FVector(0.f, 0.f, 0.6f)).GetSafeNormal(), bHead ? 2.4f : 1.6f);
			}
		}
		Gore->AddStump(MeshComp, Bone, 3.5f);   // the stump pumps for a few seconds
		const int32 Parent = MeshComp->GetBoneIndex(MeshComp->GetParentBone(Bone));
		if (Parent != INDEX_NONE)
		{
			AddWound(Where, MeshComp->GetBoneName(Parent), bHead ? 13.f : 10.f);   // blood down the neck / around the stump
		}
		Gore->SplatterNearCamera(Where, 380.f, bHead ? 0.7f : 0.45f);
	}
}
