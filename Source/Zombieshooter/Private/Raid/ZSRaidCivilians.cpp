// The people who live beside the target: the village outside the south-west corner and the few men who work inside
// the walls. Where they are, what the team says about them, and the rules of engagement.

#include "Raid/ZSGameMode_Raid.h"
#include "Core/ZSCost.h"
#include "Raid/ZSRaidCivilian.h"
#include "Seal/ZSStreetLife.h"
#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Raid/ZSRaidSoldier.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Camera/PlayerCameraManager.h"

static TAutoConsoleVariable<float> CVarRaidMuzzleWarn(TEXT("zs.Raid.MuzzleWarn"), 1.f,
	TEXT("Seconds your sights may rest on a partner or a civilian (within 30 m) before the team tells you to get your muzzle off him. 0 = never."));

#define LOCTEXT_NAMESPACE "ZSRaid"

static TAutoConsoleVariable<int32> CVarRaidCivilians(TEXT("zs.Raid.Civilians"), 1,
	TEXT("Raid: the village outside the wall and the compound's workers (civilians). 0 = nobody but fighters."));
static TAutoConsoleVariable<int32> CVarRaidCheckFires(TEXT("zs.Raid.CheckFires"), -1,
	TEXT("Raid: how many of your rounds may wound a civilian (each one a 'check fire!') before the next ends the operation. -1 = by the difficulty: 2 on HARDCORE, 3 on STANDARD. A civilian killed by you always ends it."));

static TAutoConsoleVariable<int32> CVarRaidBotCareless(TEXT("zs.Raid.BotCareless"), 0,
	TEXT("Tests: 1 = the test player shoots at whoever he fights without a thought for the people round him."));

void AZSGameMode_Raid::SpawnCivilians()
{
	if (bCiviliansSpawned || CVarRaidCivilians.GetValueOnGameThread() == 0)
	{
		return;
	}
	bCiviliansSpawned = true;
	using namespace ZSRaidLayout;
	const TArray<FZSRaidHouse>& H = AZSRaidCompound::HamletHouses();
	if (H.Num() < 5)
	{
		return;
	}
	const FVector2D C = Hamlet;
	auto At = [&](float DX, float DY) { return C + FVector2D(DX, DY); };
	auto Facing = [](const FVector2D& From, const FVector2D& To) { return FMath::RadiansToDegrees(FMath::Atan2(To.Y - From.Y, To.X - From.X)); };
	auto OutOfDoor = [&](int32 i) { return Facing(H[i].Centre, H[i].Door); };

	// ---- The village: two round the fire, people between the houses, one at his door, the goatherd, a man at his truck ----
	SpawnCivilian(At(110.f, 80.f), Facing(At(110.f, 80.f), C), H[0].Centre, true, {}, 0, HamletZ);
	SpawnCivilian(At(-140.f, -110.f), Facing(At(-140.f, -110.f), C), H[2].Centre, true, {}, 3, HamletZ);
	SpawnCivilian(H[0].Door, OutOfDoor(0), H[0].Centre, false, { H[1].Door, H[3].Door, At(250.f, 300.f) }, 1, HamletZ);
	SpawnCivilian(H[2].Door, OutOfDoor(2), H[2].Centre, false, { At(-200.f, 350.f), H[4].Door, H[1].Door }, 2, HamletZ);
	SpawnCivilian(H[3].Door, OutOfDoor(3), H[3].Centre, true, {}, 0, HamletZ);
	SpawnCivilian(At(-300.f, -1750.f), 180.f, H[2].Centre, false, { At(-1000.f, -1700.f), At(300.f, -1800.f) }, 1, HamletZ);
	SpawnCivilian(At(-200.f, 1700.f), 70.f, H[3].Centre, false, { At(400.f, 2250.f), At(-500.f, 1300.f) }, 3, HamletZ);
	SpawnCivilian(H[1].Door, OutOfDoor(1), H[1].Centre, false, { At(300.f, -300.f), H[0].Door }, 2, HamletZ);
	SpawnCivilian(H[4].Door, OutOfDoor(4), H[4].Centre, true, {}, 1, HamletZ);

	// ---- Inside the walls: the cook, a man at the van's engine, the water carrier ----
	SpawnCivilian(FVector2D(-500.f, 470.f), -90.f, FVector2D(-500.f, 950.f), false, { FVector2D(-890.f, -560.f), FVector2D(-500.f, 470.f) }, 0, 0.f);
	SpawnCivilian(FVector2D(1480.f, -1260.f), -60.f, FVector2D(2600.f, -1900.f), true, {}, 3, 0.f);
	SpawnCivilian(FVector2D(-2100.f, 1400.f), 20.f, FVector2D(-1700.f, 2150.f), false, { FVector2D(-1300.f, 1250.f), FVector2D(-890.f, -560.f) }, 2, 0.f);
	UE_LOG(LogZS, Log, TEXT("Raid: %d civilians (the village and the compound's workers)."), Civilians.Num());
}

AZSRaidCivilian* AZSGameMode_Raid::SpawnCivilian(const FVector2D& Home, float Yaw, const FVector2D& Shelter, bool bStays, TArray<FVector2D> Walk, int32 Look, float FloorZ, uint8 Job)
{
	FVector Ground(Home.X, Home.Y, FloorZ);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Ground + FVector(0.f, 0.f, 150.f), Ground - FVector(0.f, 0.f, 300.f), ECC_Visibility))
	{
		Ground = Hit.ImpactPoint;
	}
	Ground = BesideLoose(Hit, Ground, TEXT("a villager"));
	const FTransform Where(FRotator(0.f, Yaw, 0.f), Ground + FVector(0.f, 0.f, 92.f));
	AZSRaidCivilian* Civ = GetWorld()->SpawnActorDeferred<AZSRaidCivilian>(AZSRaidCivilian::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Civ)
	{
		return nullptr;
	}
	Civ->Home = Ground;
	Civ->HomeYaw = Yaw;
	Civ->Shelter = FVector(Shelter, FloorZ);
	Civ->bStays = bStays;
	Civ->Look = Look;
	if (AZSRaidTerrain::IsSealTheatre() && (Look < 100 || Look >= 200)) { Civ->Cloth = AZSRaidCivilian::ShadeOf(Civilians.Num()); }      // (not the doctors' white)
	Civ->Job = static_cast<EZSCivJob>(Job);
	for (const FVector2D& P : Walk)
	{
		Civ->StrollPoints.Add(FVector(P, FloorZ));
	}
	Civ->FinishSpawning(Where);
	Civilians.Add(Civ);
	return Civ;
}

void AZSGameMode_Raid::TickMuzzleDiscipline(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("muzzles"));
	const float Limit = CVarRaidMuzzleWarn.GetValueOnGameThread();
	if (Limit <= 0.f || IsMissionOver() || IsOutro())
	{
		return;
	}
	MuzzleCheck -= DeltaSeconds;
	if (MuzzleCheck > 0.f)
	{
		return;
	}
	const float Step = 0.1f;
	MuzzleCheck = Step;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AZSPlayerCharacter* Me = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!Me || !PC->PlayerCameraManager)
	{
		return;
	}
	// (Only with the rifle up: at the low ready the camera is not where the muzzle points, and looking at your own
	//  men is half of moving as a team.)
	const UZSWeaponComponent* Guns = Me->GetWeaponComponent();
	if (!Guns || Guns->GetADSAlpha() < 0.5f)
	{
		MuzzleOn = nullptr;
		MuzzleOnTime = 0.f;
		return;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Look = PC->PlayerCameraManager->GetCameraRotation().Vector();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidMuzzle), false, Me);
	TArray<AActor*> Held;
	Me->GetAttachedActors(Held, true, true);
	Q.AddIgnoredActors(Held);
	FHitResult Hit;
	AActor* On = nullptr;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look * 3000.f, ZS_TRACE_WEAPON, Q))
	{
		AActor* A = Hit.GetActor();
		const AZSRaidSoldier* Mate = Cast<AZSRaidSoldier>(A);
		const AZSRaidCivilian* Civ = Cast<AZSRaidCivilian>(A);
		if ((Mate && Mate->Team == EZSRaidTeam::Seal && Mate->IsFit()) || (Civ && Civ->IsAlive() && !IsNamedTarget(Civ)))      // (not the man they have just told him to shoot)
		{
			On = A;
		}
	}
	if (!On || On != MuzzleOn.Get())
	{
		MuzzleOn = On;
		MuzzleOnTime = 0.f;
		return;
	}
	MuzzleOnTime += Step;
	const double Now = GetWorld()->GetTimeSeconds();
	if (MuzzleOnTime < Limit || Now - LastMuzzleWarning < 25.0)
	{
		return;
	}
	LastMuzzleWarning = Now;
	MuzzleOnTime = 0.f;
	if (const AZSRaidSoldier* Mate = Cast<AZSRaidSoldier>(On))
	{
		static const TCHAR* Lines[] = { TEXT("Muzzle, One! I'm on your side."), TEXT("Off me, One. Watch your muzzle."), TEXT("Friendly! Get your barrel off me.") };
		Callout(Mate, Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)], 4);
	}
	else if (const AZSRaidSoldier* Near = NearestOfSquad(On->GetActorLocation()))
	{
		static const TCHAR* Lines[] = { TEXT("That's a civilian, One. Muzzle off him."), TEXT("Civilian! Lower it, One."), TEXT("He's not a threat. Watch your muzzle.") };
		const AZSRaidCivilian* Whom = Cast<AZSRaidCivilian>(On);      // (never "him" of a woman)
		UE_LOG(LogZS, Log, TEXT("Raid: the sights rest on %s."), Whom && Whom->IsWoman() ? TEXT("a woman") : TEXT("a man of the village"));
		Callout(Near, Whom && Whom->IsWoman() ? Lines[1] : Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)], 4);
	}
}

void AZSGameMode_Raid::TickCivilians(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("civilians"));
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || !bCiviliansSpawned || Civilians.IsEmpty() || IsMissionOver())
	{
		return;
	}
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation();
	// Walking past the village: somebody says what it is.
	if (!bVillageCalled && !AZSRaidTerrain::IsSealTheatre() && FVector2D::Distance(FVector2D(P), ZSRaidLayout::Hamlet) < 5200.f)
	{
		bVillageCalled = true;
		LastCivilianCall = Now;
		Radio(SquadVoice(), TEXT("Village off our left, people round a fire. They are not his. Watch your fire, Kestrel."));
	}
	// The alarm going round frightens the village as much as a shot does.
	if (GS->bAlarm && !bCiviliansScared)
	{
		bCiviliansScared = true;
		const FVector Corner(-ZSRaidLayout::CompoundHalfX, -ZSRaidLayout::CompoundHalfY, 0.f);
		for (AZSRaidCivilian* Civ : Civilians)
		{
			if (Civ)
			{
				Civ->HearShooting(Corner);
			}
		}
	}
	// Close to one who is down on the ground: the team tells him to stay there.
	if (Now - LastCivilianCall > 14.0)
	{
		for (AZSRaidCivilian* Civ : Civilians)
		{
			// (Each of them once: the same three lines every fourteen seconds, beside people who had long been lying there.)
			if (Civ && !Civ->bToldToStay && Civ->IsAlive() && Civ->GetState() == EZSCivState::Cower && FVector::DistSquared(Civ->GetActorLocation(), P) < FMath::Square(520.f))
			{
				LastCivilianCall = Now;
				Civ->bToldToStay = true;
				static const TCHAR* Lines[] = { TEXT("Civilian! Stay down! Stay down!"), TEXT("Hands where I can see them. Stay on the floor."), TEXT("Civilian here, he is clean. Moving past him.") };
				Radio(SquadVoice(), Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - (Civ->IsWoman() ? 2 : 1))]);
				break;
			}
		}
	}
}

bool AZSGameMode_Raid::BotFoul(const FVector& From, const FVector& At) const
{
	if (CVarRaidBotCareless.GetValueOnGameThread() != 0) { return false; }
	if (IsCivilianInLine(From, At, 90.f)) { return true; }
	const FVector Way = (At - From).GetSafeNormal();
	FVector End = At + Way * 7000.0;
	FHitResult Wall;
	FCollisionObjectQueryParams Still;
	Still.AddObjectTypesToQuery(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Wall, At, End, Still)) { End = Wall.ImpactPoint; }
	return IsCivilianInLine(At, End, 60.f);
}

bool AZSGameMode_Raid::IsCivilianInLine(const FVector& From, const FVector& To, float Margin) const
{
	const FVector Seg = To - From;
	const float Len2 = Seg.SizeSquared();
	if (Len2 < 1.f)
	{
		return false;
	}
	if (const AZSStreetLife* Street = AZSStreetLife::Get(GetWorld()); Street && Street->InLine(From, To, Margin)) { return true; }
	for (const AZSRaidCivilian* Civ : Civilians)
	{
		if (!Civ || !Civ->IsAlive())
		{
			continue;
		}
		for (const FVector& Point : { Civ->GetChestLocation(), Civ->GetActorLocation() + FVector(0.f, 0.f, 70.f) })
		{
			const float T = FVector::DotProduct(Point - From, Seg) / Len2;
			if (T > 0.f && T < 1.02f && FMath::PointDistToSegment(Point, From, To) < Margin)
			{
				return true;
			}
		}
	}
	return false;
}

void AZSGameMode_Raid::CivilianHurt(AZSRaidCivilian* Civilian, AController* By, bool bKilled)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	// People, not rounds: a man wounded and then killed is one killed.
	if (bKilled)
	{
		GS->CiviliansKilled += 1;
		if (Civilian && Civilian->bWoundCounted)
		{
			GS->CiviliansHurt = FMath::Max(0, GS->CiviliansHurt - 1);
		}
	}
	else if (Civilian && !Civilian->bWoundCounted)
	{
		Civilian->bWoundCounted = true;
		GS->CiviliansHurt += 1;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bMine = By && By == PC;
	UE_LOG(LogZS, Log, TEXT("Raid: a civilian %s by %s."), bKilled ? TEXT("killed") : TEXT("hit"), bMine ? TEXT("Kestrel One") : (By ? *By->GetName() : TEXT("a stray round")));
	if (IsMissionOver() || IsOutro())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bMine)
	{
		if (bKilled && Now - LastCivilianCall > 6.0)
		{
			LastCivilianCall = Now;
			// (One of ours can do it as well, and then it is not their doing.)
			const AZSRaidSoldier* Whose = By ? Cast<AZSRaidSoldier>(By->GetPawn()) : nullptr;
			Radio(SquadVoice(), Whose && Whose->Team == EZSRaidTeam::Seal ? TEXT("Check fire! Check fire! That is a civilian!") : TEXT("Civilian down. They are firing through their own people."));
		}
		return;
	}
	// One trigger pull is one mistake: the pellets of a shotgun, or the rounds of one short burst, within half a second.
	const bool bSameBurst = Now - LastCivilianHitByYou < 1.0;      // (a second: nobody lets go of a trigger sooner after the shout)
	LastCivilianHitByYou = Now;
	if (!bKilled && bSameBurst)
	{
		return;
	}
	++GS->CivilianHitsByYou;
	if (bKilled || GS->CivilianHitsByYou > CheckFiresAllowed())
	{
		CallOffForCivilian(bKilled);
		return;
	}
	GS->CheckFireTime = float(Now);
	GS->CheckFiresLeft = CheckFiresAllowed() - GS->CivilianHitsByYou + 1;
	LastCivilianCall = Now;
	Radio(SquadVoice(), TEXT("Check fire! Check fire! That is a civilian!"));
}

void AZSGameMode_Raid::CallOffForCivilian(bool bKilled)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver())
	{
		return;
	}
	GS->bRulesBroken = true;
	GS->bCivilianKilled = bKilled;
	GS->EndReason = bKilled ? LOCTEXT("FailCivilian", "A civilian was killed by Kestrel One's fire. Anchor called the operation off.")
		: LOCTEXT("FailCivilianHits", "Kestrel One kept firing into civilians. Anchor called the operation off.");
	EndCalledOff();
	// (A few seconds to see what was done before the debrief comes up.)
	GS->EndTime = GetWorld()->GetTimeSeconds() + 3.f;
	Radio(TEXT("ANCHOR"), bKilled ? TEXT("Kestrel, Anchor. Cease fire, cease fire. You have killed a civilian. This operation is over.")
		: TEXT("Kestrel, Anchor. Cease fire. You keep hitting civilians. This operation is over."));
	if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		Me->SetCanBeDamaged(false);
		if (UZSWeaponComponent* W = Me->GetWeaponComponent())
		{
			W->SetTriggerHeld(false);
			W->SetADSHeld(false);
		}
		if (APlayerController* PC = Cast<APlayerController>(Me->GetController()))
		{
			Me->DisableInput(PC);
		}
	}
	UE_LOG(LogZS, Log, TEXT("Raid: rules of engagement broken (%s): the operation is called off."), bKilled ? TEXT("a civilian killed") : TEXT("civilians hit"));
}

#undef LOCTEXT_NAMESPACE
