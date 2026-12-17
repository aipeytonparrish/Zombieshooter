// Men down and up again, your own rounds and your own men, and grenades in both directions.
// (Parts of AZSRaidSoldier and AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidCompound.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "World/ZSGrenade.h"
#include "UI/ZSHUD.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarRaidRevive(TEXT("zs.Raid.Revive"), 1,
	TEXT("Raid: 1 = a partner who is shot down lies wounded and can be helped up (twice; the third time he is lost); 0 = down is dead."));
static TAutoConsoleVariable<float> CVarRaidBleedOut(TEXT("zs.Raid.BleedOut"), 90.f,
	TEXT("Raid: seconds a downed partner has before he is lost (the second time down: 60% of it)."));
static TAutoConsoleVariable<float> CVarRaidFriendlyFire(TEXT("zs.Raid.FriendlyFire"), 0.35f,
	TEXT("Raid: how much of your own rounds' and grenades' damage your partners take (0 = none, 1 = all of it). Partners never hurt you or each other."));
static TAutoConsoleVariable<int32> CVarRaidEnemyGrenades(TEXT("zs.Raid.EnemyGrenades"), 3,
	TEXT("Raid: how many grenades the garrison has between them to throw at a man who stays put behind cover (0 = none)."));

float AZSGameMode_Raid::FriendlyFireScale()
{
	return FMath::Clamp(CVarRaidFriendlyFire.GetValueOnGameThread(), 0.f, 1.f);
}

// ---- The soldier: down, and up again ----------------------------------------------------------------------------

bool AZSRaidSoldier::CanGoDown() const
{
	return Team == EZSRaidTeam::Seal && !bRiding && TimesDown < 2 && CVarRaidRevive.GetValueOnGameThread() != 0 && Raid.IsValid() && !Raid->IsMissionOver();
}

float AZSRaidSoldier::GetBleedLeft() const
{
	return State == EZSRaidState::Down ? FMath::Max(static_cast<float>(BleedOutAt - GetWorld()->GetTimeSeconds()), 0.f) : 0.f;
}

FVector AZSRaidSoldier::GetDownLocation() const
{
	const USkeletalMeshComponent* Body = GetMesh();
	static const FName Pelvis(TEXT("pelvis"));
	return State == EZSRaidState::Down && Body && Body->GetBoneIndex(Pelvis) != INDEX_NONE ? Body->GetSocketLocation(Pelvis) : GetActorLocation();
}

void AZSRaidSoldier::SetHelping(AZSRaidSoldier* Mate)
{
	HelpMate = Mate;
	HelpTime = 0.f;
	HelpTravel = 0.f;
	HelpPinned = 0.f;
}

void AZSRaidSoldier::GoDown(AController* By)
{
	if (!IsFit())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	++TimesDown;
	State = EZSRaidState::Down;
	StateTime = 0.f;
	DownAt = Now;
	BleedOutAt = Now + FMath::Max(CVarRaidBleedOut.GetValueOnGameThread(), 5.f) * (TimesDown >= 2 ? 0.6f : 1.f);
	bTargetVisible = false;
	Target = nullptr;
	HelpMate = nullptr;
	HelpTime = 0.f;
	bGoingToCover = bInCover = bDucked = bChasing = bRejoining = false;
	BurstLeft = 0;
	StopMoving();
	Health->SetComponentTickEnabled(false);
	SetGunAwake(false);
	if (LastHitLocation.IsNearlyZero())
	{
		LastHitLocation = GetChestLocation();
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();

	// He falls where he was hit, as a dead man does: but he keeps his radio, and can be got back on his feet.
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetCollisionProfileName(FName(TEXT("Ragdoll")));
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetEnableGravity(true);
	Body->SetAllBodiesSimulatePhysics(true);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->bBlendPhysics = true;
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	const FName Bone = LastHitBone.IsNone() || Body->GetBoneIndex(LastHitBone) == INDEX_NONE ? FName(TEXT("spine_02")) : LastHitBone;
	Body->AddImpulseAtLocation(LastHitDirection * 4000.f + FVector(0.f, 0.f, 600.f), LastHitLocation, Bone);
	if (Gun)
	{
		FHitResult Ground;
		const FVector From = Gun->GetActorLocation();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidGunDown), false, this);
		Q.AddIgnoredActor(Gun);
		if (GetWorld()->LineTraceSingleByChannel(Ground, From, From - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q))
		{
			Gun->SetActorLocationAndRotation(Ground.ImpactPoint + FVector(0.f, 0.f, 4.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 90.f));
		}
	}
	if (Raid.IsValid())
	{
		Raid->NotifySoldierDown(this);
	}
}

void AZSRaidSoldier::GetUp(float HealthShare)
{
	if (State != EZSRaidState::Down)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Lies = GetDownLocation();
	USkeletalMeshComponent* Body = GetMesh();
	UCapsuleComponent* Capsule = GetCapsuleComponent();

	// The body back from physics to the animation, as the constructor made it.
	Body->SetAllBodiesSimulatePhysics(false);
	Body->SetSimulatePhysics(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	Body->bBlendPhysics = false;
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);

	// On his feet where he lay (on the floor a man can walk on, if there is one within reach).
	FVector Feet = Lies;
	FNavLocation On;
	FHitResult Floor;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidGetUp), false, this);
	if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()); Nav && Nav->ProjectPointToNavigation(Lies, On, FVector(220.f, 220.f, 300.f)))
	{
		Feet = On.Location;
	}
	else if (GetWorld()->LineTraceSingleByChannel(Floor, Lies + FVector(0.f, 0.f, 120.f), Lies - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q))
	{
		Feet = Floor.ImpactPoint;
	}
	if (bIsCrouched)
	{
		UnCrouch();
	}
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Half + 4.f), FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Body->AttachToComponent(Capsule, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Body->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset(), false, nullptr, ETeleportType::TeleportPhysics);
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->SetMovementMode(MOVE_Walking);

	Health->Revive();
	Health->SetHealth(Health->MaxHealth * FMath::Clamp(HealthShare, 0.1f, 1.f));
	Health->SetComponentTickEnabled(true);
	SafeUntil = Now + 2.5;   // (nobody is shot down again in the act of standing up)
	BleedOutAt = 0.0;
	bHasLastKnown = false;
	State = EZSRaidState::Guard;   // (so that EnterState starts him clean)
	EnterState(StartState);
	LookYaw = GetActorRotation().Yaw;
	ThinkTimer = 0.3f;
	UE_LOG(LogZS, Log, TEXT("Raid: %s is back on his feet at %s with %.0f health (down %d time%s)."), *CallSign.ToString(), *GetFeetLocation().ToCompactString(), Health->GetHealth(), TimesDown,
		TimesDown == 1 ? TEXT("") : TEXT("s"));
}

bool AZSRaidSoldier::ThinkHelp(float Dt)
{
	AZSRaidSoldier* Mate = HelpMate.Get();
	if (!Mate || !Mate->IsDown())
	{
		HelpMate = nullptr;
		HelpTime = 0.f;
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	// Not with a guard in his sights, or rounds coming in: the fight first.
	if (bTargetVisible || Now < SuppressedUntil)
	{
		// (Pinned for six seconds: the job goes back, for somebody who is not.)
		HelpTime = FMath::Max(HelpTime - Dt, 0.f);
		HelpPinned += Dt;
		if (HelpPinned > 6.f)
		{
			HelpMate = nullptr;
			HelpTravel = HelpPinned = 0.f;
			HelpGaveBackAt = Now;
		}
		return false;
	}
	HelpPinned = FMath::Max(HelpPinned - Dt * 0.5f, 0.f);
	const FVector There = Mate->GetDownLocation();
	// (From his feet to where the man lies: the same floor, not the roof over his head.)
	if (FVector::DistSquared2D(GetActorLocation(), There) > FMath::Square(200.f) || FMath::Abs(GetFeetLocation().Z - There.Z) > 190.f)
	{
		HelpTime = 0.f;
		HelpTravel += Dt;
		// (On his feet and out of his cover: he runs to him.)
		if (bIsCrouched)
		{
			UnCrouch();
		}
		bGoingToCover = bInCover = bDucked = false;
		if ((!MoveToward(There, true, 110.f) && !bMoving) || HelpTravel > 25.f)
		{
			// No way to him, or too long getting there: somebody else, or the leader.
			HelpMate = nullptr;
			HelpTravel = 0.f;
			return false;
		}
		return true;
	}
	HelpTravel = 0.f;
	StopMoving();
	LookYaw = (There - GetActorLocation()).Rotation().Yaw;
	if (!bIsCrouched)
	{
		Crouch();
	}
	HelpTime += Dt;
	if (HelpTime >= 4.f)
	{
		Mate->GetUp(0.4f);
		HelpMate = nullptr;
		HelpTime = 0.f;
		if (Raid.IsValid())
		{
			Raid->NoteHelped(false);
			Raid->Callout(this, FString::Printf(TEXT("%s is back up."), *Mate->CallSign.ToString()), 4);
		}
	}
	return true;
}

// ---- The game mode ----------------------------------------------------------------------------------------------

void AZSGameMode_Raid::NotifySoldierDown(AZSRaidSoldier* Soldier)
{
	if (!Soldier)
	{
		return;
	}
	if (AZSGameState_Raid* TallyGS = GetGameState<AZSGameState_Raid>(); TallyGS && !IsMissionOver())
	{
		++TallyGS->Tally.MenDown;
	}
	UE_LOG(LogZS, Log, TEXT("Raid: SEAL %s is down and can be helped up (%.0f s; time %d)."), *Soldier->CallSign.ToString(), Soldier->GetBleedLeft(), Soldier->GetTimesDown());
	if (const AZSRaidSoldier* Mate = NearestOfSquad(Soldier->GetActorLocation(), Soldier))
	{
		Callout(Mate, FString::Printf(TEXT("%s is down! Man down!"), *Soldier->CallSign.ToString()), 6);
	}
	else
	{
		// (Nobody else on his feet to say it.)
		Radio(*Soldier->CallSign.ToString().ToUpper(), TEXT("I'm hit. I'm down. One, I need you."));
	}
}

void AZSGameMode_Raid::TickCasualties(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me || !bMissionStarted || bMissionOff)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bLive = !IsMissionOver() && !IsOutro() && !(Me->GetHealthComponent() && Me->GetHealthComponent()->IsDead());
	const FVector P = Me->GetActorLocation();

	// ---- The leader helps a man up by staying with him for three seconds ----
	AZSRaidSoldier* Near = nullptr;
	float Best = FMath::Square(240.f);
	for (AZSRaidSoldier* S : Squad)
	{
		if (S && S->IsDown())
		{
			const FVector Lies = S->GetDownLocation();
			const float D2 = FVector::DistSquared2D(P, Lies);
			if (D2 < Best && FMath::Abs(P.Z - Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Lies.Z) < 190.f)
			{
				Best = D2;
				Near = S;
			}
		}
	}
	if (bLive && Near)
	{
		if (HelpWho.Get() != Near)
		{
			HelpWho = Near;
			HelpHeld = 0.f;
		}
		ResupplyHeld = 0.f;
		HelpHeld += DeltaSeconds;
		GS->HelpProgress = FMath::Clamp(HelpHeld / 3.f, 0.f, 1.f);
		GS->HelpLabel = FString::Printf(TEXT("HELPING %s UP"), *Near->CallSign.ToString().ToUpper());
		if (HelpHeld >= 3.f)
		{
			Near->GetUp(0.5f);
			NoteHelped(true);
			Callout(Near, TEXT("I'm up. Thanks, One."), 4);
			HelpHeld = 0.f;
			HelpWho = nullptr;
			GS->HelpProgress = 0.f;
		}
	}
	else
	{
		HelpHeld = 0.f;
		HelpWho = nullptr;
		GS->HelpProgress = 0.f;
		TickResupply(Me, GS, DeltaSeconds, bLive);
	}

	// ---- A partner goes to a downed man too, when nobody is shooting at him ----
	if (bLive)
	{
		for (AZSRaidSoldier* Down : Squad)
		{
			if (!Down || !Down->IsDown())
			{
				continue;
			}
			AZSRaidSoldier* Helper = nullptr;
			float Nearest = FMath::Square(3500.f);
			bool bHasOne = false;
			for (AZSRaidSoldier* S : Squad)
			{
				if (!S || !S->IsFit())
				{
					continue;
				}
				if (S->GetHelping() == Down)
				{
					bHasOne = true;
					break;
				}
				// (A man who has just given the job back because he was pinned is passed over for ten seconds: a
				// man further off who is free goes instead; with nobody free, the leader.)
				const float D2 = FVector::DistSquared(S->GetActorLocation(), Down->GetActorLocation());
				if (!S->GetHelping() && D2 < Nearest && Now - S->HelpGaveBackAt > 10.0)
				{
					Nearest = D2;
					Helper = S;
				}
			}
			if (!bHasOne && Helper && Now - Down->GetDownTime() > 1.5 && Now >= NextHelperPick)
			{
				NextHelperPick = Now + 3.0;
				Helper->SetHelping(Down);
				// (Said once each time a man goes down, not every time the job changes hands.)
				if (HelpCalledFor != Down || HelpCalledTime != Down->GetTimesDown())
				{
					HelpCalledFor = Down;
					HelpCalledTime = Down->GetTimesDown();
					Callout(Helper, FString::Printf(TEXT("Moving to %s."), *Down->CallSign.ToString()), 3);
				}
			}
		}
	}

	// ---- The garrison's grenades: for a man who stays put behind something ----
	if (EnemyGrenadesLeft < 0)
	{
		EnemyGrenadesLeft = FMath::Max(CVarRaidEnemyGrenades.GetValueOnGameThread(), 0);
		StillAnchor = P;
		StillSince = Now;
	}
	if (FVector::DistSquared2D(P, StillAnchor) > FMath::Square(380.f))
	{
		StillAnchor = P;
		StillSince = Now;
	}
	if (bLive && bAlarmPassed && EnemyGrenadesLeft > 0 && Now >= NextGrenadeCheck)
	{
		NextGrenadeCheck = Now + 1.0;
		if (Now - StillSince > 6.0 && Now - LastEnemyGrenade > 16.0)
		{
			AZSRaidSoldier* Thrower = nullptr;
			float Nearest = FMath::Square(2300.f);
			for (AZSRaidSoldier* S : Soldiers)
			{
				if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && !S->bLeader && S->IsFighting())
				{
					const float D2 = FVector::DistSquared2D(S->GetActorLocation(), P);
					if (D2 > FMath::Square(700.f) && D2 < Nearest && FMath::Abs(S->GetActorLocation().Z - P.Z) < 260.f)
					{
						Nearest = D2;
						Thrower = S;
					}
				}
			}
			if (Thrower)
			{
				const FVector At = Me->GetActorLocation() - FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 10.f)
					+ FVector(FMath::FRandRange(-110.f, 110.f), FMath::FRandRange(-110.f, 110.f), 0.f);
				ThrowEnemyGrenade(Thrower, At);
			}
		}
	}
}

bool AZSGameMode_Raid::ThrowEnemyGrenade(AZSRaidSoldier* Thrower, const FVector& At)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!Thrower || !GS)
	{
		return false;
	}
	const FVector Eye = Thrower->GetEyeLocation();
	const FVector Start = Eye + (At - Eye).GetSafeNormal2D() * 70.f + FVector(0.f, 0.f, 25.f);
	const FVector D = At - Start;
	const float T = FMath::Clamp(D.Size2D() / 1000.f, 0.9f, 1.7f);
	const float G = GetWorld()->GetGravityZ();
	FVector V = D / T;
	V.Z = D.Z / T - 0.5f * G * T;
	// Only if the lob is clear: up to the top of its arc, and down again to where he is.
	const FVector Apex = Start + V * (T * 0.5f) + FVector(0.f, 0.f, 0.5f * G * FMath::Square(T * 0.5f));
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidLob), false, Thrower);
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Q.AddIgnoredActor(Pawn);
	}
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Apex, ECC_Visibility, Q) || GetWorld()->LineTraceSingleByChannel(Hit, Apex, At + FVector(0.f, 0.f, 40.f), ECC_Visibility, Q))
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.Owner = Thrower;
	Params.Instigator = Thrower;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSGrenade* Grenade = GetWorld()->SpawnActor<AZSGrenade>(AZSGrenade::StaticClass(), Start, V.Rotation(), Params);
	if (!Grenade)
	{
		return false;
	}
	Grenade->Launch(V, Thrower->GetController());
	GS->LiveGrenade = Grenade;
	TheirGrenades.RemoveAll([](const TWeakObjectPtr<AActor>& G) { return !G.IsValid(); });
	TheirGrenades.Add(Grenade);
	++GS->Tally.TheirGrenades;
	--EnemyGrenadesLeft;
	LastEnemyGrenade = GetWorld()->GetTimeSeconds();
	UE_LOG(LogZS, Log, TEXT("Raid: a guard throws a grenade from %.0f m (%d left in the garrison)."), D.Size2D() / 100.f, EnemyGrenadesLeft);
	if (const AZSRaidSoldier* Mate = NearestOfSquad(At))
	{
		Callout(Mate, FMath::RandBool() ? TEXT("Grenade! Move!") : TEXT("Grenade on us! Get clear!"), 6);
	}
	return true;
}

void AZSGameMode_Raid::GrenadeBlast(const FVector& Where, float Radius, AController* By, AActor* Grenade)
{
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const APawn* ByPawn = By ? By->GetPawn() : nullptr;
	EZSRaidTeam ByTeam = EZSRaidTeam::Seal;
	if (ByPawn)
	{
		AZSRaidSoldier::GetTeamOf(ByPawn, ByTeam);
	}
	if (Grenade && TheirGrenades.Contains(Grenade))
	{
		ByTeam = EZSRaidTeam::Hostile;
	}
	const float Reach = Radius * 1.15f;
	const FVector From = Where + FVector(0.f, 0.f, 30.f);
	AudioGunshot(Where, false, false, 3.5f);   // (the blast's own sound, and under it a long low roll across the sand)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidBlast), false, Grenade);
	auto Shielded = [this, &From, &Q](const FVector& To)
	{
		FHitResult Wall;
		return GetWorld()->LineTraceSingleByChannel(Wall, From, To, ECC_Visibility, Q) && !Cast<APawn>(Wall.GetActor());
	};
	int32 HurtHostile = 0, HurtSquad = 0;
	// (A copy: a man the blast kills tells the game mode so, in the middle of this.)
	const TArray<TObjectPtr<AZSRaidSoldier>> Men = Soldiers;
	for (AZSRaidSoldier* S : Men)
	{
		if (!S || !S->IsFit())
		{
			continue;
		}
		const FVector Chest = S->GetChestLocation();
		const float D = FVector::Dist(Chest, From);
		if (D > Reach || (S->Team == EZSRaidTeam::Hostile && ByTeam == EZSRaidTeam::Hostile) || Shielded(Chest))
		{
			continue;
		}
		// Lethal to a guard inside about four metres; a partner in his plates is hurt, not killed, by one.
		const float Fall = 1.f - FMath::Square(D / Reach) * 0.85f;
		FPointDamageEvent Ev;
		Ev.Damage = (S->Team == EZSRaidTeam::Hostile ? 260.f : 150.f) * Fall;
		Ev.ShotDirection = ((Chest - From).GetSafeNormal() + FVector(0.f, 0.f, 0.5f)).GetSafeNormal();
		Ev.HitInfo.ImpactPoint = Chest;
		Ev.HitInfo.Location = Chest;
		S->TakeDamage(Ev.Damage, Ev, By, Grenade);
		(S->Team == EZSRaidTeam::Hostile ? HurtHostile : HurtSquad) += 1;
	}
	float Mine = 0.f;
	if (Me && ByTeam == EZSRaidTeam::Hostile && !(Me->GetHealthComponent() && Me->GetHealthComponent()->IsDead()))
	{
		// Theirs, at you: at your feet it kills; three metres off it is a bad fright. (Your own: the grenade itself
		// already stings its thrower.)
		const float D = FVector::Dist(Me->GetActorLocation(), From);
		if (D < Reach && !Shielded(Me->GetActorLocation()))
		{
			Mine = 130.f * FMath::Pow(1.f - D / Reach, 1.5f);
			UGameplayStatics::ApplyDamage(Me, Mine, By, Grenade, UDamageType::StaticClass());
			AZSHUD::AddScreenBlood(Me, 0.4f);
		}
	}
	// Everybody hears it; guards near it keep their heads down for a moment.
	ReportNoise(Where, Where, 7000.f, ByTeam, true);
	for (AZSRaidSoldier* S : Men)
	{
		if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::DistSquared(S->GetActorLocation(), Where) < FMath::Square(900.f))
		{
			S->Suppress(3.f);
		}
	}
	if (AZSGameState_Raid* TallyGS = GetGameState<AZSGameState_Raid>(); TallyGS && ByTeam == EZSRaidTeam::Seal && !IsMissionOver())
	{
		++TallyGS->Tally.YourGrenades;
	}
	UE_LOG(LogZS, Log, TEXT("Raid grenade: %s, at %s: %d guards and %d of the squad caught in it; %.0f to you."), ByTeam == EZSRaidTeam::Hostile ? TEXT("theirs") : TEXT("yours"),
		*Where.ToCompactString(), HurtHostile, HurtSquad, Mine);
}

// ---- The garrison's ammunition ---------------------------------------------------------------------------------

void AZSGameMode_Raid::TickResupply(AZSPlayerCharacter* Me, AZSGameState_Raid* GS, float DeltaSeconds, bool bLive)
{
	// Two places in the compound hold the Sarab Network's own ammunition. Standing at one for two seconds fills the
	// leader's spare magazines and gives him back his two grenades, as often as he likes: getting there is the price.
	UZSWeaponComponent* Weapons = Me->GetWeaponComponent();
	if (GS->AmmoPoints.Num() == 0)
	{
		GS->AmmoPoints = AZSRaidCompound::AmmoPoints();
	}
	GS->bAmmoWanted = bLive && Weapons && (!Weapons->AreReservesFull() || Me->Grenades < 2);
	if (!GS->bAmmoWanted)
	{
		ResupplyHeld = 0.f;
		return;
	}
	const FVector P = Me->GetActorLocation();
	bool bAt = false;
	for (const FVector& A : GS->AmmoPoints)
	{
		bAt |= FVector::DistSquared2D(P, A) < FMath::Square(250.f) && FMath::Abs(P.Z - A.Z) < 260.f;
	}
	if (!bAt || Me->GetVelocity().SizeSquared2D() > FMath::Square(220.f))
	{
		ResupplyHeld = 0.f;
		return;
	}
	ResupplyHeld += DeltaSeconds;
	GS->HelpProgress = FMath::Clamp(ResupplyHeld / 2.f, 0.f, 1.f);
	GS->HelpLabel = TEXT("TAKING AMMUNITION");
	if (ResupplyHeld >= 2.f)
	{
		Weapons->RefillAllReserves();
		const int32 Back = FMath::Max(2 - Me->Grenades, 0);
		Me->AddGrenades(Back);
		ResupplyHeld = 0.f;
		GS->HelpProgress = 0.f;
		GS->bAmmoWanted = false;
		AZSHUD::Toast(Me, Back > 0 ? NSLOCTEXT("ZS", "RaidAmmoBoth", "Magazines and grenades topped up") : NSLOCTEXT("ZS", "RaidAmmo", "Magazines topped up"));
		UE_LOG(LogZS, Log, TEXT("Raid: the leader filled up at the garrison's ammunition (%d grenades back)."), Back);
	}
}
