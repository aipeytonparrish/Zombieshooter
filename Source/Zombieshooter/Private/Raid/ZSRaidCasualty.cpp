// Men down and up again, your own rounds and your own men, and grenades in both directions.
// (Parts of AZSRaidSoldier and AZSGameMode_Raid.)

#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidCompound.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "World/ZSGrenade.h"
#include "War/ZSWarTank.h"
#include "Seal/ZSSealTruck.h"
#include "Seal/ZSSealRocket.h"
#include "EngineUtils.h"
#include "UI/ZSHUD.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "TimerManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<int32> CVarRaidBreachFlash(TEXT("zs.Raid.BreachFlash"), 1,
	TEXT("Raid: the team throws a flashbang in ahead of the breach (guards who see it are blind for a few seconds). 0 = off."));
static TAutoConsoleVariable<float> CVarRaidBrokerSlowMo(TEXT("zs.Raid.BrokerSlowMo"), 0.4f,
	TEXT("Raid: the world's speed for the beat as the Broker drops with you within 30 m (1 = none). About 0.7 s of real time, then it eases back. Live."));
static TAutoConsoleVariable<float> CVarRaidBreachSlowMo(TEXT("zs.Raid.BreachSlowMo"), 0.45f,
	TEXT("Raid: how fast the world runs for a moment as the breach flashbang goes off with you at the door (0.45 = a little under half speed; 1 = no slow motion)."));
static TAutoConsoleVariable<float> CVarRaidBreachSlowMoTime(TEXT("zs.Raid.BreachSlowMoTime"), 1.8f,
	TEXT("Raid: how long (seconds you sit through) the breach slow motion lasts before the world eases back to speed."));
static TAutoConsoleVariable<int32> CVarRaidSearchlights(TEXT("zs.Raid.Searchlights"), 1,
	TEXT("Raid: searchlights on the compound's towers come on with the alarm and sweep the ground. 0 = off."));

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
	return Team == EZSRaidTeam::Seal && !bRiding && TimesDown < 2 && CVarRaidRevive.GetValueOnGameThread() != 0 && Raid.IsValid() && !Raid->IsMissionOver() && Raid->CanHelpMen();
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
	HelpClose = 0.f;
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

	// He falls where he was hit, as a dead man does (the death clip, then limp): but he keeps his radio, and can be got
	// back on his feet.
	USkeletalMeshComponent* Body = GetMesh();
	if (!FallThroughClip(false))
	{
		SettleBody();
		const FName Bone = Body->GetBoneIndex(TEXT("spine_02")) != INDEX_NONE ? FName(TEXT("spine_02")) : NAME_None;
		Body->AddImpulseAtLocation(FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal() * 300.f, Body->GetBoneLocation(Bone), Bone);
	}
	if (Gun)
	{
		DropGun(false);   // (out of his hands to the ground; he takes it up again when he is helped up)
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
	GetWorldTimerManager().ClearTimer(SettleTimer);
	GunDropT = -1.f;   // (his rifle is back in his hands from the next frame)
	HitDeathClip = -1;   // (round 6: the hit-and-fold fall is over)
	HitDeathT = -1.f;
	bHitDeathHeavy = false;
	DeathPelvisPrev = DeathPelvisVel = FVector::ZeroVector;
	if (BodyAnim)
	{
		BodyAnim->ClearDeath();
	}
	Body->bPauseAnims = false;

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
	// Not with a guard in his sights, or rounds coming in: the fight first. (Unless the man has been down 15 s: in a long
	// fight Mako lay 50 s with nobody going to him, a red diamond the team walked past. Then the helper goes anyway.)
	const bool bUrgent = Now - Mate->GetDownTime() > 15.0;
	if ((bTargetVisible || Now < SuppressedUntil) && !bUrgent)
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
	// (The last step: right up to him, so the hands that treat him are on him.)
	if (HelpTime <= 0.f && HelpClose < 1.6f && FVector::DistSquared2D(GetActorLocation(), There) > FMath::Square(85.f))
	{
		HelpClose += Dt;
		if (MoveToward(There, false, 45.f) || bMoving) { return true; }
	}
	StopMoving();
	LookYaw = (There - GetActorLocation()).Rotation().Yaw;
	if (HelpTime <= 0.f && !bIsCrouched && PlayFilm(TEXT("MedicTreat"), 2, 0.f, true)) { bHelpFilm = true; }   // (on his knees, both hands at work)
	if (!bIsCrouched && !bHelpFilm)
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
				// (Doc first: the team's medic goes to a man down unless he is much further off than the others.)
				const bool bMedic = S->CallSign.ToString().Equals(TEXT("Doc"), ESearchCase::IgnoreCase);
				const float D2 = FVector::DistSquared(S->GetActorLocation(), Down->GetActorLocation()) * (bMedic ? 0.25f : 1.f);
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
					Callout(Helper, Helper->CallSign.ToString().Equals(TEXT("Doc"), ESearchCase::IgnoreCase)
						? FString::Printf(TEXT("Doc moving to %s. Cover me!"), *Down->CallSign.ToString())
						: FString::Printf(TEXT("Moving to %s."), *Down->CallSign.ToString()), 3);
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
	EnemyShout(Thrower, EShout::Grenade);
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
	// (A rocket is theirs whoever is left to answer for it: with the man who fired it dead while it flew, it did you no harm
	// and went down as your own grenade.)
	if (Grenade && (TheirGrenades.Contains(Grenade) || Grenade->IsA<AZSSealRocket>()))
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
		Ev.ShotDirection = ((Chest - From).GetSafeNormal2D() + FVector(0.f, 0.f, 0.1f)).GetSafeNormal();   // (out, not up: nobody thrown into the air)
		Ev.HitInfo.ImpactPoint = Chest;
		Ev.HitInfo.Location = Chest;
		S->TakeDamage(Ev.Damage, Ev, By, Grenade);
		(S->Team == EZSRaidTeam::Hostile ? HurtHostile : HurtSquad) += 1;
	}
	// Civilians in the blast: hurt like anyone (and, for the team's own grenade, held against the rules of engagement).
	const TArray<TObjectPtr<AZSRaidCivilian>> Folk = Civilians;
	for (AZSRaidCivilian* C : Folk)
	{
		if (!C || !C->IsAlive())
		{
			continue;
		}
		const FVector Chest = C->GetChestLocation();
		const float D = FVector::Dist(Chest, From);
		if (D > Reach || Shielded(Chest))
		{
			continue;
		}
		const float Fall = 1.f - FMath::Square(D / Reach) * 0.85f;
		FPointDamageEvent Ev;
		Ev.Damage = 220.f * Fall;
		Ev.ShotDirection = ((Chest - From).GetSafeNormal2D() + FVector(0.f, 0.f, 0.1f)).GetSafeNormal();   // (out, not up: nobody thrown into the air)
		Ev.HitInfo.ImpactPoint = Chest;
		Ev.HitInfo.Location = Chest;
		C->TakeDamage(Ev.Damage, Ev, By, Grenade);
	}
	// Tanks: a blast against their armour hurts them badly (a shell less than a grenade under them); not their own side's.
	const bool bShell = Cast<AZSWarTank>(Grenade) != nullptr;
	for (TActorIterator<AZSWarTank> It(GetWorld()); It; ++It)
	{
		if (*It != Grenade && It->IsAlive() && It->Team != ByTeam)
		{
			// (Not through a wall: whatever is first between the blast and the tank's middle, if it is not the tank.)
			FHitResult Wall;
			const bool bWalled = GetWorld()->LineTraceSingleByChannel(Wall, From, It->GetCentre(), ECC_Visibility, Q) && Wall.GetActor() != *It
				&& !Cast<APawn>(Wall.GetActor());
			if (!bWalled)
			{
				It->TakeBlast(It->DistanceTo(Where), Reach, bShell);
			}
		}
	}
	for (TActorIterator<AZSSealTruck> It(GetWorld()); It && ByTeam == EZSRaidTeam::Seal; ++It)
	{
		// (The fighters' pickup: under it or against it a grenade does for the engine; a few metres off, its glass and tyres.)
		const float D = FMath::Max(0.f, FVector::Dist(It->GetActorLocation() + FVector(0.f, 0.f, 80.f), From) - 170.f);
		if (D < Reach) { It->TakeDamage(1500.f * FMath::Square(1.f - D / Reach), FDamageEvent(), By, Grenade); }
	}
	float Mine = 0.f;
	if (Me && ByTeam == EZSRaidTeam::Hostile && !(Me->GetHealthComponent() && Me->GetHealthComponent()->IsDead()))
	{
		// Theirs, at you: at your feet it kills; three metres off it is a bad fright. (Your own: the grenade itself
		// already stings its thrower.)
		const float D = FVector::Dist(Me->GetActorLocation(), From);
		if (D < Reach && !Shielded(Me->GetActorLocation()))
		{
			Mine = 130.f * FMath::Pow(1.f - D / Reach, 1.5f) * LeaderHurt();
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
	if (AZSGameState_Raid* TallyGS = GetGameState<AZSGameState_Raid>(); TallyGS && ByTeam == EZSRaidTeam::Seal && !bShell && (Grenade || !AZSRaidTerrain::IsSealTheatre()) && !IsMissionOver())      // (a charge on a mast is not a grenade)
	{
		++TallyGS->Tally.YourGrenades;
	}
	UE_LOG(LogZS, Log, TEXT("Raid grenade: %s, at %s: %d guards and %d of the squad caught in it; %.0f to you."), ByTeam == EZSRaidTeam::Hostile ? TEXT("theirs") : TEXT("yours"),
		*Where.ToCompactString(), HurtHostile, HurtSquad, Mine);
}

// ---- The breach's flashbang ----------------------------------------------------------------------------------

void AZSGameMode_Raid::BreachFlash(const FVector& Where, float Fuse)
{
	if (CVarRaidBreachFlash.GetValueOnGameThread() == 0)
	{
		return;
	}
	FTimerHandle Bang;
	GetWorldTimerManager().SetTimer(Bang, FTimerDelegate::CreateWeakLambda(this, [this, Where]()
	{
		if (!IsMissionOver())
		{
			// (With you at the door: a bang you were braced for. Its light is a hard flash through the doorway, not a
			//  screen gone white through the slow motion that follows.)
			const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
			const bool bAtDoor = Me && FVector::Dist2D(Me->GetActorLocation(), Where) < 1100.f;
			FlashBang(Where, bAtDoor ? 0.2f : 1.f);
			SlowForBreach(Where);
		}
	}), FMath::Max(Fuse, 0.05f), false);
}

void AZSGameMode_Raid::SlowForBreach(const FVector& Where)
{
	// The moment the team goes through the door behind the bang: the world slows for under two seconds, for you to
	// pick your first man, and eases back. Only with you at the door, not watching from across the yard.
	const float Speed = FMath::Clamp(CVarRaidBreachSlowMo.GetValueOnGameThread(), 0.1f, 1.f);
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	const UZSHealthComponent* Life = Me ? Me->FindComponentByClass<UZSHealthComponent>() : nullptr;
	if (Speed > 0.99f || !Me || (Life && Life->IsDead()) || FVector::Dist2D(Me->GetActorLocation(), Where) > 1100.f)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(SlowEaseTimer);
	GetWorldTimerManager().ClearTimer(SlowBackTimer);
	UGameplayStatics::SetGlobalTimeDilation(this, Speed);
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->FlashGlare = 0.3f;   // (your own team's bang: you knew it was coming and looked off it; a glare, not a white screen)
	}
	// (World timers run on the slowed clock: so many real seconds is that many times Speed of the world's.)
	const float Real = FMath::Clamp(CVarRaidBreachSlowMoTime.GetValueOnGameThread(), 0.3f, 5.f);
	GetWorldTimerManager().SetTimer(SlowEaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 0.75f);
		GetWorldTimerManager().SetTimer(SlowBackTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}), 0.3f * 0.75f, false);
	}), Real * Speed, false);
	UE_LOG(LogZS, Log, TEXT("Raid breach: slow motion (%.2f) for %.1f s."), Speed, Real);
}

void AZSGameMode_Raid::SlowForBroker(const FVector& Where)
{
	// The man the whole night is about goes down: the world holds for a breath as he drops, then comes back. Only with
	// One close enough to see it (within 30 m), alive, and not in the middle of the breach's own slow motion.
	const float Speed = FMath::Clamp(CVarRaidBrokerSlowMo.GetValueOnGameThread(), 0.1f, 1.f);
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	const UZSHealthComponent* Life = Me ? Me->FindComponentByClass<UZSHealthComponent>() : nullptr;
	if (Speed > 0.99f || !Me || (Life && Life->IsDead()) || FVector::Dist(Me->GetActorLocation(), Where) > 3000.f
		|| UGameplayStatics::GetGlobalTimeDilation(this) < 0.99f)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(SlowEaseTimer);
	GetWorldTimerManager().ClearTimer(SlowBackTimer);
	UGameplayStatics::SetGlobalTimeDilation(this, Speed);
	GetWorldTimerManager().SetTimer(SlowEaseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 0.7f);
		GetWorldTimerManager().SetTimer(SlowBackTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}), 0.3f * 0.7f, false);
	}), 0.7f * Speed, false);
	UE_LOG(LogZS, Log, TEXT("Raid: the Broker drops - slow motion (%.2f)."), Speed);
}

void AZSGameMode_Raid::FlashBang(const FVector& Where, float LightScale)
{
	AudioGunshot(Where, false, false, 1.4f);   // (a hard crack, a shorter roll than a grenade's)
	// The light: blinding for a moment, then gone. (No shadows: no local light casts them in this project.)
	if (AActor* Light = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Where + FVector(0.f, 0.f, 60.f))))
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(Light);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(90000.f * FMath::Clamp(LightScale, 0.05f, 1.f));
		L->SetAttenuationRadius(1800.f);
		L->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));
		L->SetVolumetricScatteringIntensity(0.02f);   // (a flash in the haze, not a white screen)
		Light->SetRootComponent(L);
		L->RegisterComponent();
		L->SetWorldLocation(Where + FVector(0.f, 0.f, 60.f));
		Light->SetLifeSpan(LightScale < 1.f ? 0.08f : 0.18f);
	}
	// Every guard who had it in view is blind for a few seconds; nearer, longer. (The team looked away.)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidFlash), false);
	int32 Blinded = 0;
	for (AZSRaidSoldier* S : Soldiers)
	{
		if (!S || S->Team != EZSRaidTeam::Hostile || !S->IsFit())
		{
			continue;
		}
		const FVector Eye = S->GetEyeLocation();
		const float D = FVector::Dist(Eye, Where);
		FHitResult Wall;
		Q.ClearIgnoredSourceObjects();
		Q.AddIgnoredActor(S);
		if (D < 1400.f && !(GetWorld()->LineTraceSingleByChannel(Wall, Where + FVector(0.f, 0.f, 40.f), Eye, ECC_Visibility, Q) && !Cast<APawn>(Wall.GetActor())))
		{
			S->Flash(FMath::Lerp(4.5f, 2.f, D / 1400.f));
			++Blinded;
		}
	}
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->FlashTime = GetWorld()->GetTimeSeconds();
		GS->FlashWhere = Where;
		GS->FlashGlare = 1.f;
	}
	ReportNoise(Where, Where, 5000.f, EZSRaidTeam::Seal, true);
	UE_LOG(LogZS, Log, TEXT("Raid breach: flashbang at %s, %d guards blinded."), *Where.ToCompactString(), Blinded);
}

// ---- The alarm's searchlights ------------------------------------------------------------------------------------

void AZSGameMode_Raid::LightTowers()
{
	if (CVarRaidSearchlights.GetValueOnGameThread() == 0 || Searchlights.Num() > 0 || !Compound)
	{
		return;
	}
	// (The two towers of AZSRaidCompound::BuildCompound, at the corners; the lamp hangs under the roof.)
	for (const FVector2D& C : { FVector2D(-3150.f, 2650.f), FVector2D(3150.f, -2650.f) })
	{
		USpotLightComponent* L = NewObject<USpotLightComponent>(Compound);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);
		L->SetIntensityUnits(ELightUnits::Candelas);
		// (A real searchlight is millions of candela; this one has to read against the dusk sky - but at 70,000 its pool on
		//  the sand 20 m out was a hard white oval that blew out the frame as it crossed the way to the extraction point.
		//  A fifth of that, with a soft edge.)
		// (14,000, then 7,000, still blew the sand and One out white when it swept over him; at 2,500 and a 90 m reach its
		// pool still landed out in the open desert on the way to the extraction point, a cold white oval from nowhere.
		// Dimmer, warmer, and it stops at the compound's edge.)
		// (700 still laid a cold white oval on the sunlit sand in front of One on the way out, three reviews running:
		// 300, and a softer, wider edge - a sweep you notice, not a floodlight from nowhere.)
		// (300 and 45 m: still a pale oval on the sand on the way out, at 151 against 94 around it - half, and it stops
		// short of the open desert.)
		L->SetIntensity(150.f);
		L->SetAttenuationRadius(3200.f);
		L->SetInnerConeAngle(1.f);
		L->SetOuterConeAngle(16.f);
		L->SetLightColor(FLinearColor(1.f, 0.86f, 0.66f));
		// (Its beam shows in the volumetric haze. 0.15 whited the whole screen out when the beam swept over you: it is
		//  70,000 candela against the lamps' 15.)
		L->SetVolumetricScatteringIntensity(0.02f);   // (at a fifth of the light, a little more of the beam in the haze)
		L->RegisterComponent();
		L->SetWorldLocation(FVector(C.X, C.Y, 620.f));
		Searchlights.Add(L);
	}
	UE_LOG(LogZS, Log, TEXT("Raid alarm: %d searchlights on."), Searchlights.Num());
}

void AZSGameMode_Raid::TickSearchlights(float DeltaSeconds)
{
	const float T = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Searchlights.Num(); ++i)
	{
		if (USpotLightComponent* L = Searchlights[i])
		{
			// Each sweeps the ground outside its corner of the wall, back and forth, and dips now and then.
			const float Base = i == 0 ? 135.f : -45.f;
			const float Yaw = Base + 62.f * FMath::Sin(T * 0.37f + i * 1.9f);
			// (Steeper than it was: at -14 to -20 from 6 m up the pool was a long thin streak across the sand.)
			const float Pitch = -24.f - 8.f * (0.5f + 0.5f * FMath::Sin(T * 0.23f + i * 2.7f));
			L->SetWorldRotation(FRotator(Pitch, Yaw, 0.f));
		}
	}
}

// ---- The garrison's ammunition ---------------------------------------------------------------------------------

void AZSGameMode_Raid::TickResupply(AZSPlayerCharacter* Me, AZSGameState_Raid* GS, float DeltaSeconds, bool bLive)
{
	// Two places in the compound hold the Sarab Network's own ammunition. Standing at one for two seconds fills the
	// leader's spare magazines and gives him back his two grenades, as often as he likes: getting there is the price.
	UZSWeaponComponent* Weapons = Me->GetWeaponComponent();
	if (GS->AmmoPoints.Num() == 0)
	{
		GS->AmmoPoints = GetAmmoPoints();
	}
	GS->bAmmoWanted = bLive && Weapons && (!Weapons->AreReservesFull() || Me->Grenades < 2);
	// (Round 6: with unlimited spare ammunition, zs.Ammo.Unlimited, the points are where the grenades come back.)
	GS->bAmmoGrenadesOnly = Weapons && Weapons->AreReservesFull();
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
	GS->HelpLabel = GS->bAmmoGrenadesOnly ? TEXT("TAKING GRENADES") : TEXT("TAKING AMMUNITION");
	if (ResupplyHeld >= 2.f)
	{
		Weapons->RefillAllReserves();
		const int32 Back = FMath::Max(2 - Me->Grenades, 0);
		Me->AddGrenades(Back);
		ResupplyHeld = 0.f;
		GS->HelpProgress = 0.f;
		GS->bAmmoWanted = false;
		AZSHUD::Toast(Me, GS->bAmmoGrenadesOnly ? NSLOCTEXT("ZS", "RaidNades", "Grenades topped up") : Back > 0 ? NSLOCTEXT("ZS", "RaidAmmoBoth", "Magazines and grenades topped up") : NSLOCTEXT("ZS", "RaidAmmo", "Magazines topped up"));
		UE_LOG(LogZS, Log, TEXT("Raid: the leader filled up at the garrison's ammunition (%d grenades back)."), Back);
	}
}
