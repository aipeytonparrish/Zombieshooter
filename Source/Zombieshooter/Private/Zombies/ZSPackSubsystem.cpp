// Copyright Zombieshooter project.

#include "Zombies/ZSPackSubsystem.h"
#include "Zombies/ZSZombieBase.h"
#include "Combat/ZSHealthComponent.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Zombieshooter.h"
#include "World/ZSAtmosphereSubsystem.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "UI/ZSHUD.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"

static TAutoConsoleVariable<int32> CVarZSPack(TEXT("zs.Pack"), 1,
	TEXT("Zombie pack behaviour: 1 chasers spread into approach slots and a few stalk, 0 everyone paths straight at you."));
static TAutoConsoleVariable<float> CVarZSDreadAudio(TEXT("zs.Dread.Audio"), 1.f,
	TEXT("Volume of the dread sounds (the drone under a pack, the breath behind you, the runner sting). 0 = off."));
static TAutoConsoleVariable<int32> CVarZSPackDebug(TEXT("zs.Pack.Debug"), 0,
	TEXT("1: log every 2 s how many chasers hold a slot, how many slot goals were used / pulled in by a wall / refused, and how widely the pack is spread round you."));
static TAutoConsoleVariable<int32> CVarZSPackRush(TEXT("zs.Pack.Rush"), 1,
	TEXT("1: now and then the walkers on you hold in a ring for a few seconds, then rush together. 0: off. 2: gather as soon as six are on you (testing)."));
static TAutoConsoleVariable<float> CVarZSPackSpread(TEXT("zs.Pack.Spread"), 1.f,
	TEXT("Scales the approach slot angles (1 = up to about 110 degrees either side)."));

namespace
{
	// Slots in the order they are handed out: three straight in, then pairs fanning out. Runners keep to the narrow ones.
	const float GSlotAngles[] = { 0.f, 0.f, 0.f, 40.f, -40.f, 75.f, -75.f, 110.f, -110.f, 25.f, -25.f, 55.f, -55.f, 95.f, -95.f };
	const int32 GSlotCount = UE_ARRAY_COUNT(GSlotAngles);

	/** Only plain walkers and runners on their feet share the ground: specials, the boss and crawlers do their own thing. */
	bool TakesSlot(const AZSZombieBase* Z)
	{
		return (Z->ZombieType == EZSZombieType::Walker || Z->ZombieType == EZSZombieType::Runner) && !Z->IsCrawling();
	}
}

bool UZSPackSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

void UZSPackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	LoadSounds();   // six short sounds, now: not a synchronous load at first contact in a streamed city
	bDebugFlag = FParse::Param(FCommandLine::Get(), TEXT("ZSPackDebug"));
}

void UZSPackSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}
	ScanTimer -= DeltaTime;
	if (ScanTimer <= 0.f)
	{
		ScanTimer = 0.2f;
		Scan(*World);
	}
	TickSound(*World, DeltaTime);
}

void UZSPackSubsystem::LoadSounds()
{
	if (bSoundsTried)
	{
		return;
	}
	bSoundsTried = true;
	DroneSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/Dread/dread_drone.dread_drone"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (int32 i = 1; i <= 3; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/Dread/dread_behind_%d.dread_behind_%d"), i, i);
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { BreathSounds.Add(S); }
	}
	for (int32 i = 1; i <= 2; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/Dread/dread_runner_%d.dread_runner_%d"), i, i);
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { RunnerSounds.Add(S); }
	}
	BreathAttenuation = NewObject<USoundAttenuation>(this);
	BreathAttenuation->Attenuation.bAttenuate = true;
	BreathAttenuation->Attenuation.bSpatialize = true;
	BreathAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	BreathAttenuation->Attenuation.AttenuationShapeExtents = FVector(120.f);
	BreathAttenuation->Attenuation.FalloffDistance = 900.f;
}

void UZSPackSubsystem::TickSound(UWorld& World, float DeltaTime)
{
	const float Master = FMath::Clamp(CVarZSDreadAudio.GetValueOnGameThread(), 0.f, 2.f);
	// The drone: silent with nobody about, a murmur with a handful hunting you, full when they are on your back. Never
	// over the debrief or a dead survivor.
	// While they gather it falls away to nothing - the quiet is the warning.
	const bool bHush = Phase == EPhase::Gather;
	const float Want = (!bRunOver && !bHush && Master > 0.f) ? FMath::Clamp(FMath::Max((ChasersNear - 3) / 14.f, Dread * 0.9f), 0.f, 1.f) : 0.f;
	DroneLevel = FMath::FInterpTo(DroneLevel, Want, DeltaTime, Want > DroneLevel ? (IsRushing() ? 2.5f : 0.6f) : ((bRunOver || bHush) ? 1.5f : 0.35f));
	if (DroneLevel > 0.02f)
	{
		if (!DroneComp && DroneSound)
		{
			DroneComp = UGameplayStatics::CreateSound2D(&World, DroneSound, 1.f, 1.f, 0.f, nullptr, false, false);
			if (DroneComp)
			{
				DroneComp->bIsUISound = false;   // a world sound: it stops with the game when you pause
			}
		}
		if (DroneComp)
		{
			if (!DroneComp->IsPlaying()) { DroneComp->Play(); }
			DroneComp->SetVolumeMultiplier(FMath::Max(0.001f, 0.5f * DroneLevel * Master));
			DroneComp->SetPitchMultiplier(1.f + 0.06f * Dread);
		}
	}
	else if (DroneComp && DroneComp->IsPlaying())
	{
		DroneComp->Stop();
	}
}

void UZSPackSubsystem::NotifyOpening()
{
	if (const UWorld* World = GetWorld())
	{
		LastOpening = World->GetTimeSeconds();
	}
}

void UZSPackSubsystem::Commit(const AZSZombieBase* Zombie)
{
	if (FSlot* S = Slots.Find(Zombie))
	{
		S->StalkUntil = -1.f;
		S->CommittedAt = Zombie->GetWorld() ? Zombie->GetWorld()->GetTimeSeconds() : 0.f;
	}
}

bool UZSPackSubsystem::IsStalking(const AZSZombieBase* Zombie) const
{
	if (CVarZSPack.GetValueOnGameThread() == 0)
	{
		return false;
	}
	const FSlot* S = Slots.Find(Zombie);
	return S && (S->StalkUntil > 0.f || (Phase == EPhase::Gather && S->bHolding));
}

float UZSPackSubsystem::GetRushAlpha() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Clamp(1.f - (World->GetTimeSeconds() - RushStart) / 2.f, 0.f, 1.f) : 0.f;
}

void UZSPackSubsystem::Scan(UWorld& World)
{
	Incoming.Reset();
	ChasersNear = 0;
	Dread = 0.f;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(&World, 0);
	const UZSHealthComponent* PlayerHealth = Player ? UZSHealthComponent::FindOn(Player) : nullptr;
	const AZSGameState_Survival* GS = World.GetGameState<AZSGameState_Survival>();
	bRunOver = !Player || (PlayerHealth && PlayerHealth->IsDead()) || (GS && (GS->bShowResults || GS->Phase == EZSRoundPhase::GameOver));
	if (!Player)
	{
		Slots.Reset();
		Phase = EPhase::Hunt;
		return;
	}
	const float Now = World.GetTimeSeconds();
	const FVector P = Player->GetActorLocation();
	FVector Look = Player->GetActorForwardVector();
	if (const APlayerController* PC = Cast<APlayerController>(Player->GetController()); PC && PC->PlayerCameraManager)
	{
		Look = PC->PlayerCameraManager->GetCameraRotation().Vector();
	}
	const FVector Look2D = Look.GetSafeNormal2D();

	// Everyone awake and after you within 60 m, nearest first.
	struct FChaser { AZSZombieBase* Z; float Dist; float Dot; float DZ; };
	TArray<FChaser> Chasers;
	Chasers.Reserve(64);
	float DreadSum = 0.f;
	for (TActorIterator<AZSZombieBase> It(&World); It; ++It)
	{
		AZSZombieBase* Z = *It;
		if (!Z || Z->IsDead() || Z->IsDormant() || Z->IsLurking())
		{
			continue;
		}
		const FVector To = Z->GetActorLocation() - P;
		const float Dist = To.Size2D();
		if (Dist > 6000.f)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(To.GetSafeNormal2D(), Look2D);
		Chasers.Add({ Z, Dist, Dot, float(FMath::Abs(To.Z)) });
		if (Dist < 3000.f) { ++ChasersNear; }
		// Dread: bodies within 5 m on your own floor that you are not looking at; right behind counts double.
		if (Dist < 500.f && Dot < 0.35f && FMath::Abs(To.Z) < 200.f)
		{
			DreadSum += (1.f - Dist / 500.f) * (Dot < -0.4f ? 1.f : 0.55f);
		}
		if (Z->ZombieType == EZSZombieType::Runner && Dist < 3500.f)
		{
			Incoming.Add({ Z, Dist, Dot > 0.6f });
		}
	}
	Dread = bRunOver ? 0.f : FMath::Clamp(DreadSum / 2.f, 0.f, 1.f);
	// The ones you cannot see first (they are what the warning is for), nearest first; four at most.
	Incoming.Sort([](const FIncoming& A, const FIncoming& B) { return A.bInView != B.bInView ? !A.bInView : A.Distance < B.Distance; });
	if (Incoming.Num() > 4) { Incoming.SetNum(4); }
	Chasers.Sort([](const FChaser& A, const FChaser& B) { return A.Dist < B.Dist; });

	const float Master = FMath::Clamp(CVarZSDreadAudio.GetValueOnGameThread(), 0.f, 2.f);
	if (Master > 0.f && !bRunOver && Chasers.Num() > 0)
	{
		// One got to your back without you seeing it: you hear it breathe before it swings.
		const FChaser& Near = Chasers[0];
		if (Near.Dist < 330.f && Near.DZ < 200.f && Near.Dot < -0.3f && Now - LastBreath > 9.f && BreathSounds.Num() > 0)
		{
			LastBreath = Now;
			const FVector Mouth = Near.Z->GetActorLocation() + FVector(0.f, 0.f, 60.f);
			UGameplayStatics::PlaySoundAtLocation(&World, BreathSounds[FMath::RandRange(0, BreathSounds.Num() - 1)], Mouth, 0.85f * Master,
				FMath::FRandRange(0.92f, 1.08f), 0.f, BreathAttenuation);
		}
		// A runner breaks toward you from outside your view: one sting per runner, never two inside seven seconds.
		for (const FIncoming& In : Incoming)
		{
			if (In.bInView || In.Distance > 2600.f || WarnedRunners.Contains(In.Zombie))
			{
				continue;
			}
			WarnedRunners.Add(In.Zombie);
			if (Now - LastRunnerSting > 7.f && RunnerSounds.Num() > 0)
			{
				LastRunnerSting = Now;
				UGameplayStatics::PlaySound2D(&World, RunnerSounds[FMath::RandRange(0, RunnerSounds.Num() - 1)], 0.45f * Master, FMath::FRandRange(0.95f, 1.05f));
			}
		}
	}
	for (auto It = WarnedRunners.CreateIterator(); It; ++It)
	{
		if (!It->IsValid() || It->Get()->IsDead()) { It.RemoveCurrent(); }
	}

	// Forget the ones that left (died, went dormant, wandered off, lost their legs).
	for (auto It = Slots.CreateIterator(); It; ++It)
	{
		const AZSZombieBase* Z = It.Key().Get();
		if (!Z || Z->IsDead() || Z->IsDormant() || Z->IsLurking() || !TakesSlot(Z) || FVector::Dist2D(Z->GetActorLocation(), P) > 7000.f)
		{
			It.RemoveCurrent();
		}
	}

	if ((CVarZSPackDebug.GetValueOnGameThread() != 0 || bDebugFlag) && Now - LastDebugLog > 2.f)
	{
		// How widely the chasers within 20 m stand round you: the circular spread of their bearings, in degrees
		// (0 = all on one line, ~80 = all round).
		FVector2D Sum(0.f, 0.f);
		int32 N = 0;
		float DistSum = 0.f;
		for (const FChaser& C : Chasers)
		{
			if (C.Dist > 300.f && C.Dist < 2000.f)
			{
				Sum += FVector2D((C.Z->GetActorLocation() - P).GetSafeNormal2D());
				DistSum += C.Dist;
				++N;
			}
		}
		const float R = N > 1 ? FMath::Clamp(float(Sum.Size()) / N, 0.0001f, 1.f) : 1.f;
		const float SpreadDeg = FMath::RadiansToDegrees(FMath::Sqrt(-2.f * FMath::Loge(R)));
		UE_LOG(LogZS, Log, TEXT("Pack: t=%.0f chasers=%d within20m=%d slots=%d stalkers=%d goals open=%d clipped=%d refused=%d spread=%.0f deg mean=%.0f m dread=%.2f"),
			Now, Chasers.Num(), N, Slots.Num(), Stalkers, DebugOpen, DebugClipped, DebugRefused, SpreadDeg, N > 0 ? DistSum / N / 100.f : 0.f, Dread);
		LastDebugLog = Now;
		DebugOpen = DebugClipped = DebugRefused = 0;
	}

	const float Spread = FMath::Clamp(CVarZSPackSpread.GetValueOnGameThread(), 0.f, 1.5f);
	int32 Used[GSlotCount] = {};
	Stalkers = 0;
	// The ones that already have a slot keep it (no hopping from side to side) and are counted.
	for (const FChaser& C : Chasers)
	{
		FSlot* S = Slots.Find(C.Z);
		if (!S)
		{
			continue;
		}
		++Used[FMath::Clamp(S->Index, 0, GSlotCount - 1)];
		// A walker on a wide slot, as it comes inside 16 m with fewer than two stalkers already: it may hang back a while.
		if (!S->bStalkRolled && C.Dist < 1600.f)
		{
			S->bStalkRolled = true;
			if (C.Z->ZombieType == EZSZombieType::Walker && FMath::Abs(GSlotAngles[FMath::Clamp(S->Index, 0, GSlotCount - 1)]) >= 70.f
				&& C.Dist > 800.f && Stalkers < 2 && FMath::FRand() < 0.6f)
			{
				S->StalkUntil = Now + FMath::FRandRange(5.f, 9.f);
				S->StalkSign = FMath::FRand() < 0.5f ? 1.f : -1.f;
				S->Assigned = Now;
				S->LookAway = 0.f;
			}
		}
		if (S->StalkUntil > 0.f)
		{
			// It commits when its time is up, when you start a reload, when you keep your back to it for over a second,
			// or when you close the distance yourself.
			S->LookAway = C.Dot < -0.2f ? S->LookAway + 0.2f : 0.f;
			if (Now > S->StalkUntil || LastOpening > S->Assigned || S->LookAway > 1.2f || C.Dist < 650.f)
			{
				S->StalkUntil = -1.f;
			}
			else
			{
				++Stalkers;
			}
		}
	}
	// New arrivals inside 30 m take the least used slot.
	for (const FChaser& C : Chasers)
	{
		if (C.Dist > 3000.f || !TakesSlot(C.Z) || Slots.Contains(C.Z))
		{
			continue;
		}
		const bool bRunner = C.Z->ZombieType == EZSZombieType::Runner;
		int32 Best = 0;
		for (int32 i = 0; i < GSlotCount; ++i)
		{
			if (bRunner && FMath::Abs(GSlotAngles[i]) > 45.f) { continue; }
			if (Used[i] < Used[Best]) { Best = i; }
		}
		++Used[Best];
		FSlot S;
		S.Index = Best;
		S.Angle = GSlotAngles[Best] * Spread;
		S.Assigned = Now;
		Slots.Add(C.Z, S);   // whether it stalks is decided when it comes inside 16 m (next scan, if it woke that close)
	}

	// ---- The gather and the rush.
	// Open streets only: in the bunker the walkers are at the windows, and a ring that cannot be seen is no warning.
	const AZSGameMode_Survival* Mode = World.GetAuthGameMode<AZSGameMode_Survival>();
	const int32 RushMode = (Mode && Mode->IsExpeditionMode()) ? CVarZSPackRush.GetValueOnGameThread() : 0;
	if (RushMode == 0 || bRunOver || CVarZSPack.GetValueOnGameThread() == 0)
	{
		if (Phase != EPhase::Hunt) { Phase = EPhase::Hunt; NextGatherAt = Now + 30.f; }
	}
	else
	{
		// The ring: walkers with a slot between 6 and 30 m out.
		int32 Ring = 0;
		for (const FChaser& C : Chasers)
		{
			if (C.Dist > 600.f && C.Dist < 3000.f && C.Z->ZombieType == EZSZombieType::Walker && Slots.Contains(C.Z)) { ++Ring; }
		}
		// They do not mass on someone already half dead (the ones on you are enough), and a rush is not sprung on a
		// reload at that point either: it waits out its time.
		const UZSHealthComponent* Health = Player->FindComponentByClass<UZSHealthComponent>();
		const bool bHurt = Health && Health->GetHealth() < 0.55f * Health->MaxHealth && RushMode != 2;
		switch (Phase)
		{
		case EPhase::Hunt:
			if ((Now >= NextGatherAt || RushMode == 2) && Ring >= 6 && Now - RushStart > 12.f && !bHurt)
			{
				Phase = EPhase::Gather;
				GatherStart = Now;
				PhaseUntil = Now + FMath::FRandRange(7.f, 10.f);
				if (UZSAtmosphereSubsystem* Atmo = World.GetSubsystem<UZSAtmosphereSubsystem>()) { Atmo->PulseFog(1.2f, PhaseUntil - Now + 3.f); }
				UE_LOG(LogZS, Log, TEXT("Pack: GATHER t=%.0f ring=%d (holding for %.0f s)"), Now, Ring, PhaseUntil - Now);
			}
			break;
		case EPhase::Gather:
			if (Ring < 3)
			{
				// You thinned them out before they came: no rush, and a shorter wait for the next try.
				Phase = EPhase::Hunt;
				NextGatherAt = Now + FMath::FRandRange(25.f, 35.f);
				UE_LOG(LogZS, Log, TEXT("Pack: gather broken t=%.0f ring=%d"), Now, Ring);
			}
			else if (Now >= PhaseUntil || (LastOpening > GatherStart && Now >= GatherStart + 4.f && !bHurt))
			{
				Phase = EPhase::Rush;
				RushStart = Now;
				PhaseUntil = Now + 7.f;
				int32 Howls = 0, Rushed = 0;
				for (const FChaser& C : Chasers)
				{
					FSlot* S = Slots.Find(C.Z);
					if (!S || C.Dist > 3000.f)
					{
						continue;
					}
					S->StalkUntil = -1.f;
					S->bHolding = false;
					// The nearest dozen come fast; the rest come at their own pace, a second wave behind the first.
					if (Rushed < 12)
					{
						C.Z->ApplySpeedBuff(C.Z->ZombieType == EZSZombieType::Runner ? 1.1f : 1.22f, 6.f);
					}
					if (Howls < 3 && C.Dist > 500.f) { C.Z->Howl(); ++Howls; }
					++Rushed;
				}
				if (Master > 0.f && RunnerSounds.Num() > 0)
				{
					UGameplayStatics::PlaySound2D(&World, RunnerSounds[FMath::RandRange(0, RunnerSounds.Num() - 1)], 0.6f * Master, 0.8f);
					LastRunnerSting = Now;
				}
				if (UZSAtmosphereSubsystem* Atmo = World.GetSubsystem<UZSAtmosphereSubsystem>()) { Atmo->PulseFog(1.35f, 12.f); }
				AZSHUD::Toast(Player, NSLOCTEXT("ZS", "PackRush", "THEY'RE RUSHING"));
				UE_LOG(LogZS, Log, TEXT("Pack: RUSH t=%.0f after %.1f s of gather (%s), %d rushed"), Now, Now - GatherStart,
					LastOpening > GatherStart ? TEXT("you reloaded") : TEXT("time"), Rushed);
			}
			break;
		case EPhase::Rush:
			if (Now >= PhaseUntil)
			{
				Phase = EPhase::Hunt;
				NextGatherAt = Now + FMath::FRandRange(45.f, 70.f);
			}
			break;
		}
	}
	// A rush breaking is a jolt of its own.
	Dread = FMath::Max(Dread, bRunOver ? 0.f : 0.75f * GetRushAlpha());
}

bool UZSPackSubsystem::GetChaseGoal(const AZSZombieBase* Zombie, const APawn* Target, FVector& OutGoal, float& OutAcceptance)
{
	if (!Zombie || !Target || CVarZSPack.GetValueOnGameThread() == 0)
	{
		return false;
	}
	FSlot* S = Slots.Find(Zombie);
	if (!S)
	{
		return false;
	}
	const FVector P = Target->GetActorLocation();
	const FVector From = Zombie->GetActorLocation();
	const FVector ToZ = From - P;
	const float Dist = ToZ.Size2D();
	const FVector Radial = ToZ.GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Radial);
	// Gathering: a walker still out past 7.5 m holds in the ring like a stalker (it does not circle as far).
	S->bHolding = Phase == EPhase::Gather && Zombie->ZombieType == EZSZombieType::Walker && Dist > 750.f && S->CommittedAt < GatherStart;
	const bool bHold = S->bHolding && S->StalkUntil <= 0.f;
	const bool bStalk = S->StalkUntil > 0.f || bHold;
	// Inside 4.5 m it comes straight in, and stays straight until it is well outside again (no flip-flopping on the line).
	S->bStraightIn = !bStalk && (Dist < 450.f || (S->bStraightIn && Dist < 620.f));
	if (S->bStraightIn)
	{
		return false;
	}
	FVector Goal;
	if (bStalk)
	{
		// Circle at 9-11 m, never closer: a spot a few metres round you from where it is now.
		Goal = bHold ? P + Radial * FMath::Clamp(Dist, 850.f, 1300.f) + Side * ((Zombie->GetUniqueID() & 1) ? 110.f : -110.f)
			: P + Radial * FMath::Clamp(Dist, 900.f, 1100.f) + Side * (S->StalkSign * 260.f);
		OutAcceptance = 80.f;
	}
	else if (Zombie->ZombieType == EZSZombieType::Runner && Dist < 2600.f)
	{
		// A runner does not come down a rail: it weaves as it closes, wide far out and tightening, so the sights have to
		// follow it. The goal is a point a few metres ahead of it, swung side to side.
		const float WeavePhase = float(Zombie->GetUniqueID() % 628) * 0.01f;
		const float Weave = FMath::Sin(Zombie->GetWorld()->GetTimeSeconds() * 2.6f + WeavePhase) * FMath::Clamp(Dist * 0.3f, 0.f, 280.f);
		const FVector SlotDir = Radial.RotateAngleAxis(S->Angle * 0.5f, FVector::UpVector);
		Goal = P + SlotDir * FMath::Max(Dist - 600.f, 120.f) + Side * Weave;
		OutAcceptance = 50.f;
	}
	else if (!FMath::IsNearlyZero(S->Angle))
	{
		// Approach through a point beside you: the slot's angle off the line from you to it, at a reach that shrinks as it
		// closes, so the paths fan out far away and converge at your sides.
		const FVector Slot = Radial.RotateAngleAxis(S->Angle, FVector::UpVector);
		Goal = P + Slot * FMath::Clamp(Dist * 0.55f, 250.f, 700.f);
		OutAcceptance = 60.f;
	}
	else
	{
		return false;   // the point men: straight in
	}
	// Feet level, and only across open ground the NavMesh joins to you: a goal past a wall is pulled in to this side
	// of it (the fan is as wide as the street), and with no room at all (a corridor, or you well off the mesh on a
	// roof) it is no goal - the chaser takes the plain path to you instead. Standing on a kerb, a slab or a car bonnet
	// still counts: the ground under you is what the fan is measured from.
	const float HalfHeight = Target->GetSimpleCollisionHalfHeight();
	FVector Feet = P - FVector(0.f, 0.f, HalfHeight);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Zombie->GetWorld());
	FNavLocation NavFeet;
	if (!Nav || !Nav->ProjectPointToNavigation(Feet, NavFeet, FVector(160.f, 160.f, 320.f)))
	{
		++DebugRefused;
		return false;
	}
	const FVector Shift = NavFeet.Location - Feet;
	Feet = NavFeet.Location;
	Goal += FVector(Shift.X, Shift.Y, 0.f);
	Goal.Z = Feet.Z;
	FVector NavHit;
	if (UNavigationSystemV1::NavigationRaycast(Zombie->GetWorld(), Feet, Goal, NavHit))
	{
		const FVector Out = (Goal - Feet).GetSafeNormal2D();
		const float Room = FVector::Dist2D(NavHit, Feet) - 70.f;
		if (Room < (bStalk ? 700.f : 200.f))
		{
			if (bStalk) { S->StalkUntil = -1.f; S->bHolding = false; }   // nowhere to circle: it comes
			++DebugRefused;
			return false;
		}
		Goal = Feet + Out * Room;
		++DebugClipped;
	}
	else
	{
		++DebugOpen;
	}
	OutGoal = Goal;
	return true;
}
