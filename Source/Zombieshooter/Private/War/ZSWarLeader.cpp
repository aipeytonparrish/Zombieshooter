#include "War/ZSWarLeader.h"
#include "War/ZSGameMode_War.h"
#include "Raid/ZSRaidSoldier.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Combat/ZSHealthComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Zombieshooter.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarWarLeaderHealth(TEXT("zs.War.LeaderHealth"), 2400.f,
	TEXT("1947: the Dread Commander's health (a rifle round is 30 to 60 of it before his plate)."));
static TAutoConsoleVariable<float> CVarWarLeaderPlate(TEXT("zs.War.LeaderPlate"), 0.6f,
	TEXT("1947: the share of each hit that gets through the Dread Commander's plate (explosions get through whole)."));
static TAutoConsoleVariable<float> CVarWarLeaderBlade(TEXT("zs.War.LeaderBlade"), 55.f,
	TEXT("1947: what one swing of the Dread Commander's blade does to whoever it reaches."));
static TAutoConsoleVariable<float> CVarWarLeaderSquadHit(TEXT("zs.War.LeaderSquadHit"), 0.2f,
	TEXT("1947: the share of a squad mate's or our tank's hit on the Dread Commander that counts (they wear him down; the kill is yours). 1 = full."));
static TAutoConsoleVariable<float> CVarWarLeaderSquadFloor(TEXT("zs.War.LeaderSquadFloor"), 0.12f, TEXT("1947: the squad and our tanks cannot take the Dread Commander below this share of his health - the killing blow is yours. 0 = they can kill him."));

namespace
{
	const TCHAR* const LeaderMovePath = TEXT("/Game/MovementAnimsetPro/Animations/InPlace/");
}

// ---- The body ---------------------------------------------------------------------------------------------------

UAnimSequence* UZSLeaderAnimInstance::Load(const TCHAR* Name) const
{
	UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s%s.%s"), LeaderMovePath, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	USkeleton* Theirs = Clip ? Clip->GetSkeleton() : nullptr;
	if (Mine && Theirs && Mine != Theirs && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
	{
		Mine->AddCompatibleSkeleton(Theirs);
	}
	return Clip;
}

void UZSLeaderAnimInstance::LoadClips()
{
	if (bTried)
	{
		return;
	}
	bTried = true;
	Idle = Load(TEXT("Idle4"));
	if (!Idle) { Idle = Load(TEXT("Idle")); }
	Walk = Load(TEXT("WalkFwdLoop"));
	Run = Load(TEXT("RunFwdLoop"));
	for (const TCHAR* N : { TEXT("Fists_Punch_R"), TEXT("Fists_Punch_Move_R") })
	{
		if (UAnimSequence* A = Load(N)) { Strikes.Add(A); }
	}
	for (const TCHAR* N : { TEXT("Idle_Hit_Strong_Left"), TEXT("Idle_Hit_Strong_Right") })
	{
		if (UAnimSequence* A = Load(N)) { Flinches.Add(A); }
	}
}

void UZSLeaderAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		ZSBodyProportions::Keep(Mesh->GetSkeletalMeshAsset()->GetSkeleton());
	}
	LoadClips();
}

float UZSLeaderAnimInstance::PlayStrike(int32 Which)
{
	LoadClips();
	if (Strikes.Num() == 0 || Death)
	{
		return 0.f;
	}
	Strike = Strikes[((Which % Strikes.Num()) + Strikes.Num()) % Strikes.Num()];
	StrikeT = 0.f;
	return Strike->GetPlayLength();
}

void UZSLeaderAnimInstance::PlayFlinch(bool bLeft)
{
	if (Flinches.Num() == 0 || Death || Strike)
	{
		return;
	}
	Flinch = Flinches[bLeft ? 0 : Flinches.Num() - 1];
	FlinchT = 0.f;
}

float UZSLeaderAnimInstance::PlayDeath(bool bForward)
{
	Death = Load(bForward ? TEXT("Death_1") : TEXT("Death_2"));
	DeathT = 0.f;
	Strike = nullptr;
	Flinch = nullptr;
	return Death ? Death->GetPlayLength() : 0.f;
}

void UZSLeaderAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	LoadClips();
	if (Death)
	{
		DeathT = FMath::Min(DeathT + DeltaSeconds, Death->GetPlayLength() - 0.01f);
		DeathW = FMath::FInterpTo(DeathW, 1.f, DeltaSeconds, 10.f);
		return;
	}
	if (Strike)
	{
		StrikeT += DeltaSeconds;
		StrikeW = FMath::FInterpTo(StrikeW, StrikeT < Strike->GetPlayLength() - 0.2f ? 1.f : 0.f, DeltaSeconds, 14.f);
		if (StrikeT >= Strike->GetPlayLength())
		{
			Strike = nullptr;
			StrikeW = 0.f;
		}
	}
	if (Flinch)
	{
		FlinchT += DeltaSeconds;
		FlinchW = FMath::FInterpTo(FlinchW, FlinchT < Flinch->GetPlayLength() - 0.25f ? 0.8f : 0.f, DeltaSeconds, 12.f);
		if (FlinchT >= Flinch->GetPlayLength())
		{
			Flinch = nullptr;
			FlinchW = 0.f;
		}
	}
	// A long, heavy stride: the clips slowed to his speed (he is a head taller than any man).
	const float WantRun = FMath::SmoothStep(240.f, 360.f, Speed);
	const float WantWalk = FMath::SmoothStep(10.f, 80.f, Speed) * (1.f - WantRun);
	const float WantIdle = FMath::Max(0.f, 1.f - WantRun - WantWalk);
	IdleW = FMath::FInterpTo(IdleW, WantIdle, DeltaSeconds, 6.f);
	WalkW = FMath::FInterpTo(WalkW, WantWalk, DeltaSeconds, 6.f);
	RunW = FMath::FInterpTo(RunW, WantRun, DeltaSeconds, 6.f);
	IdleT += DeltaSeconds;
	WalkT += DeltaSeconds * FMath::Clamp(Speed / 160.f, 0.6f, 1.3f);
	RunT += DeltaSeconds * FMath::Clamp(Speed / 420.f, 0.7f, 1.1f);
}

void UZSLeaderAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	if (Death)
	{
		if (DeathW < 0.999f)
		{
			AddLayer(Out, Idle, IdleT, 1.f - DeathW, true);
		}
		AddLayer(Out, Death, DeathT, FMath::Max(DeathW, 0.001f), false);
		return;
	}
	const float Base = 1.f - FMath::Max(StrikeW, FlinchW * 0.7f);
	AddLayer(Out, Idle, IdleT, IdleW * Base, true);
	AddLayer(Out, Walk, WalkT, WalkW * Base, true);
	AddLayer(Out, Run, RunT, RunW * Base, true);
	if (Strike) { AddLayer(Out, Strike, StrikeT, FMath::Max(StrikeW, 0.001f), false); }
	if (Flinch) { AddLayer(Out, Flinch, FlinchT, FMath::Max(FlinchW * 0.7f, 0.001f), false, true); }
}

// ---- The man ----------------------------------------------------------------------------------------------------

AZSWarLeader::AZSWarLeader()
{
	PrimaryActorTick.bCanEverTick = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(42.f, 100.f);
	Capsule->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -100.f), FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCastShadow(true);

	Health = CreateDefaultSubobject<UZSHealthComponent>(TEXT("Health"));

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 220.f, 0.f);
	Move->MaxWalkSpeed = 200.f;
	Move->MaxAcceleration = 700.f;
	Move->BrakingDecelerationWalking = 1400.f;
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 220.f;
}

void AZSWarLeader::BeginPlay()
{
	Health->MaxHealth = FMath::Max(100.f, CVarWarLeaderHealth.GetValueOnGameThread());
	Health->MaxArmor = 0.f;
	Health->StartingArmor = 0.f;
	Super::BeginPlay();
	War = GetWorld()->GetAuthGameMode<AZSGameMode_War>();
	USkeletalMeshComponent* Body = GetMesh();
	if (USkeletalMesh* LeaderMesh = ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::WarLeaderBody))
	{
		Body->SetSkeletalMeshAsset(LeaderMesh);
	}
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UZSLeaderAnimInstance::StaticClass());
	BodyAnim = Cast<UZSLeaderAnimInstance>(Body->GetAnimInstance());
	// His eyes: a low red glow (shadowless, like every small light in the game).
	EyeGlow = NewObject<UPointLightComponent>(this, TEXT("EyeGlow"));
	EyeGlow->SetupAttachment(Body, TEXT("head"));
	EyeGlow->SetRelativeLocation(FVector(0.f, 14.f, 8.f));
	EyeGlow->SetIntensityUnits(ELightUnits::Candelas);
	EyeGlow->SetIntensity(2.5f);
	EyeGlow->SetLightColor(FLinearColor(1.f, 0.08f, 0.04f));
	EyeGlow->SetAttenuationRadius(55.f);
	EyeGlow->SetCastShadows(false);
	EyeGlow->RegisterComponent();
	Health->OnDamaged.AddDynamic(this, &AZSWarLeader::HandleDamaged);
	Health->OnDeath.AddDynamic(this, &AZSWarLeader::HandleDeath);
	NextTaunt = GetWorld()->GetTimeSeconds() + 8.0;
	UE_LOG(LogZS, Log, TEXT("War: the Dread Commander is on the field (%.0f health, %.0f%% through his plate)."), Health->MaxHealth, 100.f * CVarWarLeaderPlate.GetValueOnGameThread());
}

bool AZSWarLeader::IsAlive() const
{
	return !bDead && Health && !Health->IsDead();
}

float AZSWarLeader::GetHealthFraction() const
{
	return Health && Health->MaxHealth > 0.f ? FMath::Clamp(Health->GetHealth() / Health->MaxHealth, 0.f, 1.f) : 0.f;
}

void AZSWarLeader::KillNow()
{
	if (IsAlive())
	{
		Health->Kill(nullptr, nullptr);
	}
}

AActor* AZSWarLeader::PickQuarry() const
{
	// You first, while you are anywhere near; else the nearest of your squad still on his feet.
	const FVector At = GetActorLocation();
	AActor* Best = nullptr;
	float BestD = 1.e12f;
	if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		if (Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead())
		{
			Best = Me;
			BestD = FVector::Dist(At, Me->GetActorLocation()) - 1500.f;
		}
	}
	if (War.IsValid())
	{
		for (AZSRaidSoldier* S : War->GetSquad())
		{
			if (S && S->IsFit())
			{
				const float D = FVector::Dist(At, S->GetActorLocation());
				if (D < BestD) { BestD = D; Best = S; }
			}
		}
	}
	return Best;
}

void AZSWarLeader::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsAlive())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (BodyAnim)
	{
		BodyAnim->Speed = GetVelocity().Size2D();
	}
	// Mid-swing: he stands, turns into it, and the blade lands.
	if (SwingAt > 0.0)
	{
		if (const AActor* Q = Quarry.Get())
		{
			const FRotator Want((Q->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Want.Yaw, 0.f), DeltaSeconds, 6.f));
		}
		if (Now >= SwingAt)
		{
			SwingAt = -1.0;
			Land();
		}
		return;
	}
	if (Now < SwingEnds)
	{
		return;
	}
	if (Now >= NextThink)
	{
		NextThink = Now + 0.35;
		Quarry = PickQuarry();
	}
	AActor* Q = Quarry.Get();
	AAIController* AI = Cast<AAIController>(GetController());
	if (!Q)
	{
		if (AI) { AI->StopMovement(); }
		return;
	}
	const float D = FVector::Dist2D(Q->GetActorLocation(), GetActorLocation());
	// (Or as near as he can get: with your back to cover, or off the ground he can walk on, he stood 2.4 m off with the blade
	// down and never swung - 50 seconds of it in a Berlin test, 22 Dec. Then he steps into the stroke.)
	StillFor = GetVelocity().Size2D() < 40.f ? StillFor + DeltaSeconds : 0.f;
	if ((D < 230.f || (D < 330.f && StillFor > 0.5f)) && Now >= NextSwing)
	{
		Swing(D);
		return;
	}
	// Walks you down; closes the last fifteen metres at a run.
	GetCharacterMovement()->MaxWalkSpeed = D < 1500.f ? 380.f : 210.f;
	if (AI && Now >= NextThink - 0.3)
	{
		const EPathFollowingRequestResult::Type R = AI->MoveToActor(Q, 140.f, true, true, false, nullptr, true);
		if (R == EPathFollowingRequestResult::Failed)
		{
			AddMovementInput((Q->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 1.f);
		}
	}
}

void AZSWarLeader::Swing(float Distance)
{
	if (AAIController* AI = Cast<AAIController>(GetController())) { AI->StopMovement(); }
	GetCharacterMovement()->StopMovementImmediately();
	static int32 Which = 0;
	const float Len = BodyAnim ? BodyAnim->PlayStrike(Which++) : 0.f;
	const float L = Len > 0.f ? Len : 1.0f;
	const double Now = GetWorld()->GetTimeSeconds();
	SwingAt = Now + L * 0.42f;
	SwingEnds = Now + L;
	NextSwing = Now + L + 0.9;
	StillFor = 0.f;
	StrikeReach = Distance < 230.f ? 280.f : 340.f;
	const AActor* Q = Quarry.Get();
	if (Q && Distance > 200.f)
	{
		// (The step in: as far as is wanted and the ground allows, over the wind-up.)
		const FVector To = (Q->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		GetCharacterMovement()->Velocity = To * FMath::Min(FMath::Sqrt(2.f * GetCharacterMovement()->BrakingDecelerationWalking * (Distance - 170.f)), 650.f);
	}
}

void AZSWarLeader::Land()
{
	// Everyone of yours in front of him and within the blade's reach.
	const FVector At = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();
	TArray<AActor*> Hit;
	if (APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0)) { Hit.Add(Me); }
	if (War.IsValid()) { for (AZSRaidSoldier* S : War->GetSquad()) { if (S && S->IsFit()) { Hit.Add(S); } } }
	for (AActor* A : Hit)
	{
		const FVector To = A->GetActorLocation() - At;
		if (To.Size2D() < StrikeReach && FMath::Abs(To.Z) < 200.f && FVector::DotProduct(To.GetSafeNormal2D(), Fwd) > 0.35f)
		{
			UE_LOG(LogZS, Log, TEXT("War: the Dread Commander's blade lands on %s, %.1f m off."), A == Hit[0] && A->IsA<AZSPlayerCharacter>() ? TEXT("you") : TEXT("one of the squad"), To.Size2D() / 100.f);
			UGameplayStatics::ApplyDamage(A, CVarWarLeaderBlade.GetValueOnGameThread(), GetController(), this, UDamageType::StaticClass());
		}
	}
}

void AZSWarLeader::HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (!IsAlive())
	{
		return;
	}
	FlinchBank += Damage;
	const double Now = GetWorld()->GetTimeSeconds();
	if (FlinchBank > 260.f && Now >= NextFlinch && BodyAnim)
	{
		FlinchBank = 0.f;
		NextFlinch = Now + 4.0;
		const FVector From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation();
		BodyAnim->PlayFlinch(FVector::DotProduct(From - GetActorLocation(), GetActorRightVector()) < 0.f);
	}
	// He turns on whoever hurts him most, if they are nearer than his quarry.
	if (DamageCauser && DamageCauser != this)
	{
		AActor* Who = DamageCauser->GetOwner() && DamageCauser->GetOwner()->IsA<APawn>() ? DamageCauser->GetOwner() : DamageCauser;
		if (Who->IsA<APawn>() && (!Quarry.IsValid() || FVector::Dist(Who->GetActorLocation(), GetActorLocation()) < FVector::Dist(Quarry->GetActorLocation(), GetActorLocation()) - 600.f))
		{
			Quarry = Who;
		}
	}
}

void AZSWarLeader::HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	if (AAIController* AI = Cast<AAIController>(GetController())) { AI->StopMovement(); }
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 100.f;
	if (BodyAnim)
	{
		BodyAnim->PlayDeath(FVector::DotProduct(From - GetActorLocation(), GetActorForwardVector()) < 0.f);
	}
	if (EyeGlow) { EyeGlow->SetIntensity(1.f); }
	UE_LOG(LogZS, Log, TEXT("War: the Dread Commander is dead (killed by %s)."), Killer ? *Killer->GetName() : TEXT("nobody"));
	if (War.IsValid())
	{
		War->LeaderDown(this, Killer);
	}
}

float AZSWarLeader::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!IsAlive())
	{
		return 0.f;
	}
	// (His own side's rounds pass him by.)
	EZSRaidTeam Theirs;
	if (DamageCauser && AZSRaidSoldier::GetTeamOf(DamageCauser, Theirs) && Theirs == EZSRaidTeam::Hostile)
	{
		return 0.f;
	}
	if (!DamageEvent.IsOfType(FRadialDamageEvent::ClassID))
	{
		Damage *= FMath::Clamp(CVarWarLeaderPlate.GetValueOnGameThread(), 0.05f, 1.f);
	}
	if (!(EventInstigator && EventInstigator->IsPlayerController()))
	{
		Damage *= FMath::Clamp(CVarWarLeaderSquadHit.GetValueOnGameThread(), 0.f, 1.f);
		// (They wear him down, but not past the last of his plate: the killing blow is yours - a run saw a squad mate
		// finish him.)
		const float Floor = Health ? Health->MaxHealth * FMath::Clamp(CVarWarLeaderSquadFloor.GetValueOnGameThread(), 0.f, 1.f) : 0.f;
		if (Health && Floor > 0.f)
		{
			Damage = FMath::Min(Damage, FMath::Max(0.f, Health->GetHealth() - Floor));
			if (Damage <= 0.f)
			{
				return 0.f;
			}
		}
	}
	return Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
}
