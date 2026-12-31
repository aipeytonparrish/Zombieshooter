#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Zombieshooter.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGearCatalog.h"
#include "Profile/ZSProfileTypes.h"
#include "Weapons/ZSWeaponTypes.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarRaidCivilianHealth(TEXT("zs.Raid.CivilianHealth"), 60.f,
	TEXT("Raid: a civilian's health (a rifle round is 30 to 40 of it)."));

namespace
{
	const TCHAR* const MovePath = TEXT("/Game/MovementAnimsetPro/Animations/InPlace/");

	float Pace()
	{
		static IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.Pace"));
		return FMath::Clamp(Var ? Var->GetFloat() : 1.f, 0.5f, 1.5f);
	}
}

// ---- The body ---------------------------------------------------------------------------------------------------

UAnimSequence* UZSCivilianAnimInstance::Load(const TCHAR* Path) const
{
	UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	// (Each pack ships its own copy of the mannequin skeleton: same bone names, so its clips play on this body.)
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	USkeleton* Theirs = Clip ? Clip->GetSkeleton() : nullptr;
	if (Mine && Theirs && Mine != Theirs && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
	{
		Mine->AddCompatibleSkeleton(Theirs);
	}
	return Clip;
}

void UZSCivilianAnimInstance::LoadClips()
{
	if (Walk || bClipsTried)
	{
		return;
	}
	bClipsTried = true;
	auto Move = [this](const TCHAR* Name) { return Load(*FString::Printf(TEXT("%s%s.%s"), MovePath, Name, Name)); };
	for (const TCHAR* N : { TEXT("Idle"), TEXT("Idle2"), TEXT("Idle3"), TEXT("Idle5") })
	{
		if (UAnimSequence* A = Move(N))
		{
			Idles.Add(A);
		}
	}
	Walk = Move(TEXT("WalkFwdLoop"));
	Run = Move(TEXT("RunFwdLoop"));
	Cower = Move(TEXT("Crouch_Idle"));
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (Filmed for the SEAL raid: crouched, both hands over the head, shaking.)
		if (UAnimSequence* A = Load(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_CivCower.A_ZS_Seal_CivCower"))) { Cower = A; }
		// (Every other one stands with his hands up instead.)
		if (FMath::RandBool())
		{
			if (UAnimSequence* A = Load(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_CivHandsUp.A_ZS_Seal_CivHandsUp"))) { Cower = A; bHandsUp = true; }
		}
	}
	IdleT = FMath::FRandRange(0.f, 4.f);
}

void UZSCivilianAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		ZSBodyProportions::Keep(Mesh->GetSkeletalMeshAsset()->GetSkeleton());
	}
	LoadClips();
}

float UZSCivilianAnimInstance::PlayDeath(bool bForward)
{
	// (Measured from the pelvis at each clip's end: Death_1 ends face down and Death_2 on his back - they were the other
	// way round here, so a civilian shot from the front fell toward the shooter.)
	static const TCHAR* Back[] = {
		TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Death_2.Death_2"),
		TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_01.AS_UE4_IP_DieFallBack_01"),
		TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_02.AS_UE4_IP_DieFallBack_02") };
	static const TCHAR* Front[] = {
		TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Death_1.Death_1"),
		TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallForward_01.AS_UE4_IP_DieFallForward_01") };
	const int32 N = bForward ? UE_ARRAY_COUNT(Front) : UE_ARRAY_COUNT(Back);
	const int32 First = FMath::RandRange(0, N - 1);
	for (int32 k = 0; k < N; ++k)
	{
		UAnimSequence* Clip = Load(bForward ? Front[(First + k) % N] : Back[(First + k) % N]);
		if (Clip && Clip->GetPlayLength() > 0.f)
		{
			Death = Clip;
			DeathT = 0.f;
			return Clip->GetPlayLength();
		}
	}
	return 0.f;
}

void UZSCivilianAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	LoadClips();
	if (Death)
	{
		DeathT = FMath::Min(DeathT + DeltaSeconds, Death->GetPlayLength() - 0.01f);
		DeathW = FMath::FInterpTo(DeathW, 1.f, DeltaSeconds, 12.f);
		return;
	}
	// Walking at a stroll, running when there is shooting: the clips' own pace, stretched a little to the speed.
	const float WantRun = FMath::SmoothStep(210.f, 320.f, Speed);
	const float WantWalk = FMath::SmoothStep(8.f, 70.f, Speed) * (1.f - WantRun);
	const float WantCower = bCower && Speed < 60.f ? 1.f : 0.f;
	const float WantIdle = FMath::Max(0.f, 1.f - WantRun - WantWalk) * (1.f - WantCower);
	const float Rate = 6.f;
	IdleW = FMath::FInterpTo(IdleW, WantIdle, DeltaSeconds, Rate);
	WalkW = FMath::FInterpTo(WalkW, WantWalk, DeltaSeconds, Rate);
	RunW = FMath::FInterpTo(RunW, WantRun, DeltaSeconds, Rate);
	CowerW = FMath::FInterpTo(CowerW, WantCower, DeltaSeconds, 4.f);
	IdleT += DeltaSeconds;
	if (bHandsUp && Cower)
	{
		// (Up once, then held: the middle of the clip there and back, so the hands never drop at a loop's seam.)
		const float Len = Cower->GetPlayLength(), From = Len * 0.45f, To = Len * 0.8f;
		CowerT = WantCower > 0.f ? CowerT + DeltaSeconds * CowerDir : 0.f;
		if (CowerT > To) { CowerDir = -1.f; }
		else if (CowerT < From) { CowerDir = 1.f; }
	}
	else
	{
		CowerT += DeltaSeconds;
	}
	WalkT += DeltaSeconds * FMath::Clamp(Speed / 140.f, 0.6f, 1.4f);
	RunT += DeltaSeconds * FMath::Clamp(Speed / 360.f, 0.75f, 1.25f);
}

void UZSCivilianAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	if (Death)
	{
		// (The last living pose under the fall's first moment, so he does not snap into it.)
		if (DeathW < 0.999f && Idles.Num() > 0)
		{
			AddLayer(Out, Idles[0], IdleT, 1.f - DeathW, true);
		}
		AddLayer(Out, Death, DeathT, FMath::Max(DeathW, 0.001f), false);
		return;
	}
	if (Idles.Num() > 0)
	{
		AddLayer(Out, Idles[((IdleVariant % Idles.Num()) + Idles.Num()) % Idles.Num()], IdleT, IdleW, true);
	}
	AddLayer(Out, Walk, WalkT, WalkW, true);
	AddLayer(Out, Run, RunT, RunW, true);
	AddLayer(Out, Cower, CowerT, CowerW, true);
}

// ---- The man ----------------------------------------------------------------------------------------------------

AZSRaidCivilian::AZSRaidCivilian()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;

	// Bullets meet the body, not the capsule (the fighters' recipe).
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(34.f, 90.f);
	Capsule->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	Body->SetGenerateOverlapEvents(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	Health = CreateDefaultSubobject<UZSHealthComponent>(TEXT("Health"));

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->MaxWalkSpeed = 120.f;
	Move->MaxAcceleration = 900.f;
	Move->BrakingDecelerationWalking = 1200.f;
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 200.f;
	Move->AvoidanceWeight = 0.6f;
}

void AZSRaidCivilian::BeginPlay()
{
	Health->MaxHealth = FMath::Max(1.f, CVarRaidCivilianHealth.GetValueOnGameThread());
	Super::BeginPlay();
	Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
	Dress();
	Health->OnDamaged.AddDynamic(this, &AZSRaidCivilian::HandleDamaged);
	Health->OnDeath.AddDynamic(this, &AZSRaidCivilian::HandleDeath);
	if (Home.IsNearlyZero())
	{
		Home = GetActorLocation();
	}
	WantYaw = HomeYaw;
	NextStroll = FMath::FRandRange(3.f, 12.f);
	StateTime = GetWorld()->GetTimeSeconds();
	if (BodyAnim)
	{
		BodyAnim->IdleVariant = FMath::RandRange(0, 3);
	}
}

void AZSRaidCivilian::Dress()
{
	USkeletalMeshComponent* Body = GetMesh();
	USkeletalMesh* Plain = AZSRaidTerrain::IsSealTheatre() ? nullptr : ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::ModularBody);
	if (!Plain && !AZSRaidTerrain::IsSealTheatre())
	{
		return;
	}
	if (AZSRaidTerrain::IsSealTheatre())
	{
		// (The Afghan village's own people, made for it: nothing to put on them.)
		if (USkeletalMesh* Villager = ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::VillagerBody + (Look & 1)))
		{
			Body->SetSkeletalMeshAsset(Villager);
			Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			Body->SetAnimInstanceClass(UZSCivilianAnimInstance::StaticClass());
			BodyAnim = Cast<UZSCivilianAnimInstance>(Body->GetAnimInstance());
			return;
		}
	}
	Body->SetSkeletalMeshAsset(Plain);
	// Plain clothes, no pouches, no rifle, no radio: rust and drab work clothes, head cloths.
	FZSCharacterLook L;
	L.Body = ZSCharacterCatalog::ModularBody;
	switch (((Look % 4) + 4) % 4)
	{
	case 0:  L.Top = TEXT("TOP_HOODIE_2"); L.Legs = TEXT("LEGS_PANTS_2"); L.Face = TEXT("FACE_SHEMAGH"); break;
	case 1:  L.Top = TEXT("TOP_HOODIE_2"); L.Legs = TEXT("LEGS_PANTS_3"); L.Head = TEXT("HEAD_HOOD_OLIVE"); break;
	case 2:  L.Legs = TEXT("LEGS_PANTS_2"); L.Face = TEXT("FACE_WRAP_SAND"); break;
	default: L.Top = TEXT("TOP_HOODIE_2"); L.Legs = TEXT("LEGS_PANTS_2"); break;
	}
	ZSGearCatalog::ApplyOutfit(Body, L);
	auto BoltOn = [](FName Id) { const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id); return G && !G->bModularOnly ? Id : NAME_None; };
	ZSGearCatalog::ApplyToBody(this, Body, BoltOn(L.Face), BoltOn(L.Head), Clothes);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UZSCivilianAnimInstance::StaticClass());
	BodyAnim = Cast<UZSCivilianAnimInstance>(Body->GetAnimInstance());
	for (UStaticMeshComponent* C : Clothes)
	{
		if (C)
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

FVector AZSRaidCivilian::GetChestLocation() const
{
	const bool bLow = State == EZSCivState::Cower && !(BodyAnim && BodyAnim->HandsUp());
	return GetActorLocation() + FVector(0.f, 0.f, bLow ? -10.f : 40.f);
}

void AZSRaidCivilian::SetState(EZSCivState NewState)
{
	if (State == NewState || State == EZSCivState::Dead)
	{
		return;
	}
	State = NewState;
	StateTime = GetWorld()->GetTimeSeconds();
	if (BodyAnim)
	{
		BodyAnim->bCower = NewState == EZSCivState::Cower;
	}
}

bool AZSRaidCivilian::MoveTo(const FVector& Where, float Speed)
{
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return false;
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const EPathFollowingRequestResult::Type R = AI->MoveToLocation(Where, 45.f, false, true, true, false, nullptr, true);
	bMoving = R == EPathFollowingRequestResult::RequestSuccessful;
	MoveGoal = Where;
	return R != EPathFollowingRequestResult::Failed;
}

void AZSRaidCivilian::StopMoving()
{
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	bMoving = false;
}

void AZSRaidCivilian::HearShooting(const FVector& Where)
{
	if (State == EZSCivState::Dead || State == EZSCivState::Cower || State == EZSCivState::Flee)
	{
		return;
	}
	const float D = FVector::Dist(Where, GetActorLocation());
	if (D > 9000.f)
	{
		return;
	}
	FearFrom = Where;
	// Close by: he drops where he stands. Further off: he runs for the door.
	if (D < 900.f || Shelter.IsNearlyZero() || !MoveTo(Shelter, 330.f * Pace()))
	{
		StopMoving();
		SetState(EZSCivState::Cower);
		return;
	}
	SetState(EZSCivState::Flee);
}

void AZSRaidCivilian::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == EZSCivState::Dead)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float Since = float(Now - StateTime);
	const AAIController* AI = Cast<AAIController>(GetController());
	const bool bArrived = !AI || AI->GetMoveStatus() == EPathFollowingStatus::Idle;
	if (BodyAnim)
	{
		BodyAnim->Speed = GetVelocity().Size2D();
	}
	switch (State)
	{
	case EZSCivState::Idle:
	{
		// Standing about: back to his own spot and his own way of facing, then off for a walk now and then.
		const FRotator R = GetActorRotation();
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(R.Yaw, WantYaw)) > 2.f && GetVelocity().Size2D() < 10.f)
		{
			SetActorRotation(FRotator(0.f, FMath::FixedTurn(R.Yaw, WantYaw, 90.f * DeltaSeconds), 0.f));
		}
		if (!bStays && StrollPoints.Num() > 0 && Since > NextStroll)
		{
			const FVector To = StrollPoints[FMath::RandRange(0, StrollPoints.Num() - 1)];
			if (MoveTo(To, 115.f * Pace()))
			{
				SetState(EZSCivState::Stroll);
			}
			else
			{
				NextStroll = Since + 6.f;
			}
		}
		break;
	}
	case EZSCivState::Stroll:
		if (bArrived || Since > 40.f)
		{
			StopMoving();
			SetState(EZSCivState::Idle);
			WantYaw = GetActorRotation().Yaw + FMath::FRandRange(-60.f, 60.f);
			NextStroll = FMath::FRandRange(5.f, 16.f);
			if (BodyAnim)
			{
				BodyAnim->IdleVariant = FMath::RandRange(0, 3);
			}
		}
		break;
	case EZSCivState::Flee:
		if (bArrived || Since > 25.f)
		{
			StopMoving();
			SetState(EZSCivState::Cower);
			// (Back to the shooting.)
			WantYaw = (GetActorLocation() - FearFrom).Rotation().Yaw;
		}
		break;
	case EZSCivState::Cower:
	{
		const FRotator R = GetActorRotation();
		SetActorRotation(FRotator(0.f, FMath::FixedTurn(R.Yaw, WantYaw, 120.f * DeltaSeconds), 0.f));
		break;
	}
	default:
		break;
	}
}

float AZSRaidCivilian::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (State == EZSCivState::Dead)
	{
		return 0.f;   // (a body: rounds into it count for nothing more)
	}
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		LastHitLocation = Point.HitInfo.ImpactPoint;
		LastHitDirection = Point.ShotDirection.GetSafeNormal();
	}
	else
	{
		LastHitLocation = GetChestLocation();
		LastHitDirection = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal() : -GetActorForwardVector();
	}
	return Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
}

void AZSRaidCivilian::HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->SpawnHitBlood(LastHitLocation, LastHitDirection, 0.8f);
	}
	if (HealthComp && (HealthComp->IsDead() || HealthComp->GetHealth() <= 0.f))
	{
		return;   // (HandleDeath has it: the health is told of the damage before it marks him dead)
	}
	// Hurt: down where he is, and the team leader hears about it.
	StopMoving();
	FearFrom = GetActorLocation() - LastHitDirection * 1000.f;
	WantYaw = LastHitDirection.Rotation().Yaw;
	SetState(EZSCivState::Cower);
	if (Raid.IsValid())
	{
		Raid->CivilianHurt(this, InstigatedBy, false);
	}
}

void AZSRaidCivilian::GoLimp()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetPhysicsAsset() || Body->IsAnySimulatingPhysics())
	{
		return;
	}
	Body->SetCollisionProfileName(FName(TEXT("Ragdoll")));
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetAllBodiesSimulatePhysics(true);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->bBlendPhysics = true;
	for (FBodyInstance* BI : Body->Bodies)
	{
		if (BI)
		{
			BI->LinearDamping = 0.5f;
			BI->AngularDamping = 3.f;
			BI->UpdateDampingProperties();
		}
	}
	Body->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
	StillFor = 0.f;
	GetWorldTimerManager().SetTimer(RestTimer, this, &AZSRaidCivilian::CheckRest, 0.5f, true, 2.f);
}

void AZSRaidCivilian::CheckRest()
{
	// Asleep once the body has lain still for a second (one sliding down a slope keeps going), at the latest 15 s on;
	// then the pose is no longer worked out every frame.
	USkeletalMeshComponent* Body = GetMesh();
	const FName PB = Body && Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
	StillFor = Body && Body->GetPhysicsLinearVelocity(PB).SizeSquared() < FMath::Square(6.f) ? StillFor + 0.5f : 0.f;
	if (!Body || StillFor >= 1.f || GetWorld()->GetTimeSeconds() - StateTime > 15.0)
	{
		GetWorldTimerManager().ClearTimer(RestTimer);
		if (Body)
		{
			Body->PutAllRigidBodiesToSleep();
			Body->bPauseAnims = true;
		}
	}
}

void AZSRaidCivilian::HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser)
{
	if (State == EZSCivState::Dead)
	{
		return;
	}
	StopMoving();
	State = EZSCivState::Dead;
	StateTime = GetWorld()->GetTimeSeconds();
	if (AController* Brain = GetController())
	{
		Brain->UnPossess();
		Brain->Destroy();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);   // (rounds go on past a body)
	SetActorTickEnabled(false);
	// He falls the way the round was going: shot from behind, on his face.
	const bool bForward = FVector::DotProduct(LastHitDirection.GetSafeNormal2D(), GetActorForwardVector()) > 0.3f;
	float Fall = 0.f;
	if (BodyAnim)
	{
		BodyAnim->bCower = false;
		Fall = BodyAnim->PlayDeath(bForward);
	}
	// (Refreshing bones too: killed off screen, the body went limp from the last living pose drawn, not the fall's end.)
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// At the end of the fall the body goes limp and lies on the ground as it is (a held last frame floated over a slope
	// or sank into a doorstep), with no speed of its own; with no fall to play, at once.
	GetWorldTimerManager().SetTimer(LimpTimer, this, &AZSRaidCivilian::GoLimp, Fall > 0.f ? FMath::Max(Fall - 0.1f, 0.2f) : 0.05f, false);
	UE_LOG(LogZS, Log, TEXT("Raid: civilian %s killed (by %s)."), *GetName(), Killer ? *Killer->GetName() : TEXT("nobody"));
	if (Raid.IsValid())
	{
		Raid->CivilianHurt(this, Killer, true);
	}
}
