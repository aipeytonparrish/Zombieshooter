#include "Seal/ZSGameMode_Ops.h"
#include "Core/ZSCost.h"
#include "Raid/ZSVoices.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/ZSBlast.h"
#include "Combat/ZSHealthComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGameUserSettings.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidGunFX.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSStreetLife.h"
#include "Seal/ZSCityMan.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealTruck.h"
#include "Weapons/ZSBallistics.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSOps"

static TAutoConsoleVariable<int32> CVarOpsWhy(TEXT("zs.Ops.Why"), 0, TEXT("City, tests: 1 writes down where every man of the convoy stands and whether he has a way to you."));
static TAutoConsoleVariable<int32> CVarOpsAll(TEXT("zs.Ops.All"), 1, TEXT("1 = the menu offers PAPER KITE and LONG DUSK as well."));
static TAutoConsoleVariable<int32> CVarCityPeople(TEXT("zs.City.People"), 1300, TEXT("PAPER KITE: how many people are in the streets (read when the level starts)."));
static TAutoConsoleVariable<int32> CVarCityCars(TEXT("zs.City.Cars"), 60, TEXT("PAPER KITE: how many cars are moving (hundreds more stand at the kerbs)."));
static TAutoConsoleVariable<float> CVarCityClock(TEXT("zs.City.Clock"), 420.f, TEXT("PAPER KITE: seconds to find the man with the telephone."));
static TAutoConsoleVariable<float> CVarCityTrigger(TEXT("zs.City.Trigger"), 14.f, TEXT("PAPER KITE: seconds he needs to set it off once he knows they are there."));
static TAutoConsoleVariable<int32> CVarCityLookAlikes(TEXT("zs.City.LookAlikes"), 11, TEXT("PAPER KITE: other men with telephones who look something like him."));
static TAutoConsoleVariable<int32> CVarCityDen(TEXT("zs.City.Den"), -1, TEXT("PAPER KITE, tests: which of the four houses the planner is in (-1 = drawn anew each time)."));
static TAutoConsoleVariable<float> CVarRoofGlint(TEXT("zs.Roof.Glint"), 300.f, TEXT("LONG DUSK: how bright the sun is in an enemy scope, a second and a half before each shot."));
static TAutoConsoleVariable<float> CVarRoofClock(TEXT("zs.Roof.Clock"), 180.f, TEXT("LONG DUSK: seconds to stop both rifles (or, with zs.Roof.PerSniper 1, each of them)."));
static TAutoConsoleVariable<int32> CVarRoofPer(TEXT("zs.Roof.PerSniper"), 0, TEXT("LONG DUSK: 0 = the clock is for both together, 1 = it starts again for the second."));
static TAutoConsoleVariable<int32> CVarRoofMisses(TEXT("zs.Roof.Misses"), 3, TEXT("LONG DUSK: this many misses and they have found you."));
static TAutoConsoleVariable<float> CVarRoofWind(TEXT("zs.Roof.Wind"), -1.f, TEXT("LONG DUSK: the wind, metres a second (-1 = drawn anew each time, 2 to 7)."));
static TAutoConsoleVariable<float> CVarRoofDrop(TEXT("zs.Roof.Drop"), 1.f, TEXT("LONG DUSK: how much rounds fall (1 = as in life)."));
static TAutoConsoleVariable<float> CVarRoofNear(TEXT("zs.Roof.Near"), 200.f, TEXT("LONG DUSK: rifles are put at least this far from you while there are thirty such places, metres."));
static TAutoConsoleVariable<float> CVarRoofFar(TEXT("zs.Roof.Far"), 400.f, TEXT("LONG DUSK: the furthest from you that a rifle is put, metres."));

namespace
{
	bool HardcoreNow()
	{
		static IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.Hardcore"));
		const int32 K = V ? V->GetInt() : -1;
		return K < 0 ? UZSGameUserSettings::Get()->bHardcoreRaid : K != 0;
	}
	TArray<double> Nums(const TSharedPtr<FJsonValue>& V)
	{
		TArray<double> N;
		for (const TSharedPtr<FJsonValue>& X : V->AsArray()) { N.Add(X->AsNumber()); }
		return N;
	}
}

// ---- Both ---------------------------------------------------------------------------------------------------------

bool AZSGameMode_Ops::TickIntro(float DeltaSeconds)
{
	if (IntroStage == 1)
	{
		CardTime += DeltaSeconds;
		if (CardBeat == 0 && CardTime > 1.2f) { CardBeat = 1; if (!bPopulated) { bPopulated = true; Populate(); } }
		else if (CardBeat == 1 && CardTime > 2.f) { CardBeat = 2; SpawnSquad(); }
		else if (CardBeat == 2 && CardTime > 2.6f) { CardBeat = 4; if (GEngine) { GEngine->ForceGarbageCollection(true); } }
	}
	if (IntroStage == 2)
	{
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->InsertionOutTime = GetWorld()->GetTimeSeconds(); }
		EndIntro();
		return false;
	}
	return AZSGameMode_Raid::TickIntro(DeltaSeconds);
}

void AZSGameMode_Ops::BeginInsertion()
{
	IntroStage = 2;
	InsertionBeat = 5;      // (nobody to get out of anything)
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	GS->Phase = EZSRaidPhase::Insertion;
	GS->InsertionTime = GetWorld()->GetTimeSeconds();
	GS->SkipHold = 0.f;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black, false, false); }
}

bool AZSGameMode_Ops::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	if (bMissionOff) { return false; }
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver()) { return true; }
	if (SquadVoice() != FString(TEXT("ANCHOR"))) { Radio(SquadVoice(), TEXT("Anchor, Kestrel. One is down. I say again, Kestrel One is down.")); }      // (nobody of his left to say it: Anchor told himself)
	Finish(false, DeathReason());
	GS->OpsClockEnd = -1.0;
	GS->DeathCamTime = GetWorld()->GetTimeSeconds();
	GS->EndTime = GS->DeathCamTime + 2.8f;
	return true;
}

bool AZSGameMode_Ops::Clear(const FVector& From, const FVector& To, const AActor* A, const AActor* B) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSOpsSee), false);
	if (A) { Q.AddIgnoredActor(A); }
	if (B) { Q.AddIgnoredActor(B); }
	return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Q);
}

void AZSGameMode_Ops::Blast(const FVector& At, float Reach)
{
	ZSBlast::Explode(this, At, ZSBlast::EKind::Heavy);
	if (AZSStreetLife* Street = AZSStreetLife::Get(GetWorld())) { Street->Scare(At, Reach); }
}

static void Carry(FSoundAttenuationSettings& A, float Near, float Far)
{
	A.bAttenuate = A.bSpatialize = true;
	A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	A.dBAttenuationAtMax = -44.f;
	A.AttenuationShapeExtents = FVector(Near);
	A.FalloffDistance = Far;
	A.bAttenuateWithLPF = true;
	A.LPFRadiusMin = Near * 3.f;
	A.LPFRadiusMax = Far;
	A.LPFFrequencyAtMin = 16000.f;
	A.LPFFrequencyAtMax = 1100.f;
}

void AZSGameMode_Ops::Backdrop(const TCHAR* Name, float Loud, const FVector* At, float Near, float Far)
{
	TObjectPtr<UAudioComponent>* Had = Backdrops.Find(Name);
	if (!Had && Loud <= 0.f) { return; }
	if (!Had)
	{
		UAudioComponent* C = nullptr;
		if (USoundBase* S = UZSVoices::Sound(Name, TEXT("/Game/ZS/Audio/Expedition")))
		{
			C = NewObject<UAudioComponent>(this);
			C->SetSound(S);
			C->bAutoDestroy = false;
			C->bAllowSpatialization = At != nullptr;
			if (At) { C->bOverrideAttenuation = true; Carry(C->AttenuationOverrides, Near, Far); C->SetWorldLocation(*At); }
			C->RegisterComponent();
			C->SetVolumeMultiplier(0.001f);
			C->Play(FMath::FRandRange(0.f, 5.f));
		}
		UE_LOG(LogZS, Log, TEXT("Sound: %s %s."), Name, C ? TEXT("goes on in the background") : TEXT("IS MISSING"));
		Had = &Backdrops.Add(Name, C);
	}
	float& Now = BackdropLoud.FindOrAdd(Name);
	Now = FMath::FInterpTo(Now, Loud, GetWorld()->GetDeltaSeconds(), 1.6f);
	if (UAudioComponent* C = Had->Get()) { C->SetVolumeMultiplier(FMath::Max(0.001f, Now * UZSVoices::Ambience())); }
}

void AZSGameMode_Ops::Cue(const TCHAR* Name, float Loud, const FVector* At, float Pitch)
{
	USoundBase* S = UZSVoices::Sound(Name, TEXT("/Game/ZS/Audio/Expedition"));
	if (!S) { UE_LOG(LogZS, Warning, TEXT("Sound: %s IS MISSING."), Name); return; }
	if (!At) { UGameplayStatics::PlaySound2D(this, S, Loud, Pitch); return; }
	if (UAudioComponent* C = UGameplayStatics::SpawnSoundAtLocation(this, S, *At, FRotator::ZeroRotator, Loud, Pitch)) { C->bOverrideAttenuation = true; C->bAllowSpatialization = true; Carry(C->AttenuationOverrides, 300.f, 5000.f); C->Play(); }
}

void AZSGameMode_Ops::TickMission(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("mission"));
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (IsMissionOver())
	{
		GS->OpsClockEnd = -1.0;
		if (Backdrops.Contains(TEXT("ZS_SirenLoop"))) { Backdrop(TEXT("ZS_SirenLoop"), 0.f); }      // (it went on and on under the debrief)
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PC);
		if (PC && !(ZPC && ZPC->IsMenuOpen()) && (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) { LeaveEndScreen(true); }
		return;
	}
	if (!Me)
	{
		if (GetWorld()->GetTimeSeconds() > 2.0) { GS->bIntroPending = false; }
		return;
	}
	if (!bMissionStarted)
	{
		if (IntroStage < 2) { WarmNextGun(GetWorld()->GetTimeSeconds()); }
		if (!TickIntro(DeltaSeconds) && GetWorld()->GetTimeSeconds() > 0.4)
		{
			if (!bPopulated) { bPopulated = true; Populate(); }
			bMissionStarted = true;
			GS->MissionTime = 0.f;
			if (UZSHealthComponent* HC = Me->FindComponentByClass<UZSHealthComponent>())
			{
				static IConsoleVariable* Delay = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.RegenDelay"));
				static IConsoleVariable* Rate = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.RegenRate"));
				if (Delay) { HC->RegenDelay = Delay->GetFloat(); }
				if (Rate) { HC->RegenRate = Rate->GetFloat(); }
			}
#if !UE_BUILD_SHIPPING
			if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty"))) { bMissionOff = true; GS->Objective = FText::GetEmpty(); return; }
#endif
			SpawnSquad();
			for (AZSRaidSoldier* S : Squad) { if (S) { S->SetRiding(false); } }
			GS->SquadTotal = Squad.Num();
			GS->Phase = EZSRaidPhase::Approach;
			StartMission();
		}
		return;
	}
	if (bMissionOff || !Me->GetHealthComponent() || Me->GetHealthComponent()->IsDead()) { return; }
	if (Squad.Num() > 0)
	{
		GS->SquadUp = 0;
		for (const AZSRaidSoldier* S : Squad) { GS->SquadUp += IsValid(S) && S->IsFit() ? 1 : 0; }
	}
	TickOps(DeltaSeconds, Me);
}

// ---- PAPER KITE ---------------------------------------------------------------------------------------------------

void AZSGameMode_City::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	SetOperation(2);
	FZSBallistics::Get() = FZSBallistics();
	Super::InitGame(MapName, Options, ErrorMessage);
	FMath::RandInit(int32(FPlatformTime::Cycles()));
}

void AZSGameMode_City::InitGameState()
{
	Super::InitGameState();
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->InsertionPlace = OperationPlace(); GS->InsertionClock = TEXT("10:40 LOCAL"); }
}

void AZSGameMode_City::Populate()
{
	Life = GetWorld()->SpawnActor<AZSStreetLife>();
	if (Life) { Life->Begin(FMath::Clamp(CVarCityPeople.GetValueOnGameThread(), 0, 2000), FMath::Clamp(CVarCityCars.GetValueOnGameThread(), 0, 200)); }
	if (!Life || FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty"))) { return; }
	// ---- He, and the men who look something like him: nobody has both his face and his pack but he ----
	const FVector From = AZSSealMap::Layout().Point(TEXT("start"));
	const int32 Face = FMath::RandHelper(3), Bag = FMath::RandHelper(AZSCityMan::Bags);
	const int32 Others = FMath::Clamp(CVarCityLookAlikes.GetValueOnGameThread(), 0, 40);
	for (int32 i = 0; i <= Others; ++i)
	{
		int32 F = Face, B = Bag;
		if (i > 0)
		{
			// (A third have his face, a third his pack, the rest neither.)
			if (i % 3 != 1) { F = (Face + 1 + FMath::RandHelper(2)) % 3; }
			if (i % 3 != 2) { B = (Bag + 1 + FMath::RandHelper(AZSCityMan::Bags - 1)) % AZSCityMan::Bags; }
		}
		FVector At;
		float Yaw = 0.f;
		// (Him there must be: nearer, if it cannot be far.)
		if (!Life->RandomSpot(At, Yaw, From, i == 0 ? 11000.f : 3000.f, 60000.f) && !(i == 0 && (Life->RandomSpot(At, Yaw, From, 6000.f, 60000.f) || Life->RandomSpot(At, Yaw, From, 1500.f, 60000.f)))) { continue; }
		const FTransform Where(FRotator(0.f, Yaw, 0.f), At + FVector(0.0, 0.0, 92.0));
		AZSCityMan* M = GetWorld()->SpawnActorDeferred<AZSCityMan>(AZSCityMan::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!M) { continue; }
		M->bHim = i == 0;
		M->Look = AZSCityMan::MenLooks[F];
		M->Bag = B;
		M->Home = At;
		M->HomeYaw = Yaw;
		M->FinishSpawning(Where);
		Men.Add(M);
		if (i == 0) { Him = M; HimStart = At; }
		else { Civilians.Add(M); }
	}
	const TArray<TSharedPtr<FJsonValue>>* Dens = nullptr;
	const int32 N = AZSSealMap::Layout().Json && AZSSealMap::Layout().Json->TryGetArrayField(TEXT("dens"), Dens) ? Dens->Num() : 0;
	const int32 Want = CVarCityDen.GetValueOnGameThread();
	Den = N > 0 ? (Want >= 0 ? Want % N : FMath::RandHelper(N)) : 0;
	UE_LOG(LogZS, Log, TEXT("PAPER KITE: he starts at %s (%.0f m from you), %s, %s; %d others with telephones; the planner is in house %d of %d."), *HimStart.ToCompactString(), FVector::Dist2D(HimStart, From) / 100.f,
		Him ? AZSCityMan::ClothesWord(Him->Look) : TEXT("NOBODY"), Him ? AZSCityMan::BagWord(Him->Bag) : TEXT("-"), Men.Num() - 1, Den + 1, N);
}

void AZSGameMode_City::StartMission()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || !Him) { UE_LOG(LogZS, Error, TEXT("PAPER KITE: nobody to find.")); return; }
	bWeaponsTight = true;
	for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(true); } }
	AimedShootersHere = HardcoreNow() ? 3 : 2;
	GS->OpsClockEnd = GetWorld()->GetTimeSeconds() + CVarCityClock.GetValueOnGameThread();
	GS->OpsClockLabel = TEXT("UNTIL HE SETS IT OFF");
	GS->OpsNotes = { AZSCityMan::ClothesWord(Him->Look), AZSCityMan::BagWord(Him->Bag), TEXT("a telephone in his hand") };
	SetStep(EStep::Find);
	Ping();
	Radio(TEXT("ANCHOR"), FString::Printf(TEXT("Kestrel, Anchor. %s, %s. He has the trigger on his telephone. He is somewhere in the marked streets. Weapons tight: those are families."), AZSCityMan::ClothesWord(Him->Look), AZSCityMan::BagWord(Him->Bag)));
}

void AZSGameMode_City::Ping()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || !Him) { return; }
	const float R = FMath::Max(3200.f, 9000.f - 1500.f * Pings);
	const FVector2D Off = FMath::RandPointInCircle(R * 0.65f);
	GS->OpsArea = Him->GetActorLocation() + FVector(Off, 0.0);
	GS->OpsAreaRadius = R;
	if (Pings > 0) { Radio(TEXT("ANCHOR"), FString::Printf(TEXT("He is on the telephone now. Within %d meters of the mark."), FMath::RoundToInt32(R / 1000.f) * 10)); }
	SetObjective(LOCTEXT("CityFind", "Find the man with the telephone"), LOCTEXT("CityFindL", "LAST CALL"), GS->OpsArea + FVector(0.f, 0.f, 250.f));
	++Pings;
}

void AZSGameMode_City::SetStep(EStep New)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Step = New;
	StepAt = GetWorld()->GetTimeSeconds();
	ConfirmHeld = 0.f;
	if (!GS) { return; }
	GS->ConfirmProgress = 0.f;
	if (New != EStep::Find) { GS->OpsClockEnd = -1.0; GS->OpsAreaRadius = 0.f; GS->OpsNotes.Reset(); }
	const TArray<TSharedPtr<FJsonValue>>* Dens = nullptr;
	if (AZSSealMap::Layout().Json) { AZSSealMap::Layout().Json->TryGetArrayField(TEXT("dens"), Dens); }
	const TSharedPtr<FJsonObject> D = Dens && Dens->IsValidIndex(Den) ? (*Dens)[Den]->AsObject() : nullptr;
	if (New == EStep::Phone)
	{
		SetObjective(LOCTEXT("CityPhone", "Take his telephone"), LOCTEXT("CityPhoneL", "TELEPHONE"), Body + FVector(0.f, 0.f, 90.f));
		Radio(TEXT("ANCHOR"), TEXT("Good hit. The bomb is dead without him. Get that telephone: whoever gave it to him is the last number he called."));
	}
	else if (New == EStep::Planner && D)
	{
		const TArray<double> Gate = Nums(D->TryGetField(TEXT("gate"))), Boss = Nums(D->TryGetField(TEXT("boss")));
		GS->Phase = EZSRaidPhase::Assault;
		SetObjective(LOCTEXT("CityPlanner", "Kill the man who planned it"), LOCTEXT("CityPlannerL", "HIS HOUSE"), FVector(Gate[0], Gate[1], 260.0));
		CodeWord(TEXT("TALLOW"), TEXT("the telephone is ours"));
		Radio(TEXT("ANCHOR"), TEXT("We have the number. It is ringing in a walled yard, marked now. A dozen rifles round him. Everyone in that yard is his. Everyone outside it is not."));
		Broker = SpawnSoldier(EZSRaidTeam::Hostile, FVector(Boss[0], Boss[1], Boss[2]), float(Boss[3]), ZSCharacterCatalog::CommanderBody, TEXT("SF_AK"), LOCTEXT("Planner", "The Planner"), true, 1.5f);
		if (Broker) { Broker->SetGuardPost(Broker->GetFeetLocation(), float(Boss[3])); Broker->bHoldsPost = true; Broker->BaseHitChance = 0.5f; BrokerLastSpot = Broker->GetActorLocation(); }
		MenOut = 0;
		NextMan = StepAt + 0.3;
		bWeaponsTight = false;
		for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(false); } }
	}
	else if (New == EStep::Out)
	{
		GS->Phase = EZSRaidPhase::Exfil;
		// (A car at one of the four corners of the quarter: not the nearest, not the furthest.)
		const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
		TArray<TPair<double, int32>> By;
		for (int32 i = 0; i < 4; ++i) { By.Emplace(FVector::Dist2D(AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), i)), Me ? Me->GetActorLocation() : FVector::ZeroVector), i); }
		By.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
		OutPoint = By[1].Value;
		SetObjective(LOCTEXT("CityOut", "Get to the pickup"), LOCTEXT("CityOutL", "PICKUP"), AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), OutPoint)) + FVector(0.f, 0.f, 200.f));
		CodeWord(TEXT("PAPER KITE"), TEXT("the planner is dead"));
		Radio(TEXT("ANCHOR"), TEXT("That is him. Car is on the corner, engine running. His friends are on their way, so do not stroll."));
		NextHunters = StepAt + 9.0;
		Hunters = 0;
		// (Word gets round faster than they do: by the time he is there the corner is empty. Nobody's family in a crossfire.)
		if (Life) { Life->Empty(Corner(), 9500.f, 17500.f); }
	}
	else if (New == EStep::Car)
	{
		CarAt = StepAt + 6.0;
		SetObjective(LOCTEXT("CityCar", "Get in the car"), LOCTEXT("CityOutL", "PICKUP"), Corner() + FVector(0.f, 0.f, 200.f));
		CodeWord(TEXT("BROKEN REED"), TEXT("the way out is open"));
		Radio(TEXT("ANCHOR"), TEXT("Convoy is finished. Your car is coming round to the corner. Get in it."));
	}
	UE_LOG(LogZS, Log, TEXT("PAPER KITE: step %d at %.0f s."), int32(New), GS->MissionTime);
}

void AZSGameMode_City::CivilianHurt(AZSRaidCivilian* Civilian, AController* By, bool bKilled)
{
	if (Him && Civilian == Him)
	{
		if (bKilled) { HeDown(); }
		else { Him->Bolt(Him->GetActorLocation() - Him->GetActorForwardVector() * 1000.0); }
		return;
	}
	Super::CivilianHurt(Civilian, By, bKilled);
}

bool AZSGameMode_City::IsQuarry(const AActor* Who) const { return Who && (Who == Him || IsNamedTarget(Who)); }

void AZSGameMode_City::HeDown()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || Step != EStep::Find || IsMissionOver()) { return; }
	Body = Him->GetActorLocation() - FVector(0.0, 0.0, 88.0);
	++GS->KillsByYou;
	UE_LOG(LogZS, Log, TEXT("PAPER KITE: he is down at %s after %.0f s, %.0f m from where he began, with %.0f s on the clock."), *Body.ToCompactString(), GS->MissionTime, FVector::Dist2D(Body, HimStart) / 100.f, GS->OpsClockEnd - GetWorld()->GetTimeSeconds());
	SetStep(EStep::Phone);
}

void AZSGameMode_City::Detonate()
{
	// At the place he meant it for: the busiest corner near the player, close enough to see and far enough to live.
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	FVector At;
	float Yaw = 0.f;
	if (!Life || !Me || !Life->RandomSpot(At, Yaw, Me->GetActorLocation(), 4500.f, 11000.f)) { At = Him ? Him->GetActorLocation() : FVector::ZeroVector; }
	Blast(At + FVector(0.0, 0.0, 60.0), 30000.f);
	if (AZSGameState_Raid* Lost = GetGameState<AZSGameState_Raid>()) { Lost->bFolkLost = true; }
	Finish(false, LOCTEXT("CityBoom", "He set it off. The street was full."));
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->EndTime = GetWorld()->GetTimeSeconds() + 4.f; }
}

void AZSGameMode_City::TickFind(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Him || !Him->IsAlive()) { return; }
	// ---- His calls: each one brings the circle in ----
	if (Him->IsCalling() && Him->LastCall != PingedCall) { PingedCall = Him->LastCall; if (Now - StepAt > 12.0) { Ping(); } }
	// ---- Does he know? A shot near him; a rifle up and pointed his way, close, for longer than a glance ----
	const FVector Eye = Me->GetPawnViewLocation(), Chest = Him->GetChestLocation();
	const float D = FVector::Dist(Eye, Chest);
	const UZSWeaponComponent* Gun = Me->GetWeaponComponent();
	const float Up = Gun ? Gun->GetADSAlpha() : 0.f;
	if (!Him->IsBolting())
	{
		if (LastShotTime > 0.0 && Now - LastShotTime < 0.6 && FVector::Dist(LastShotFrom, Chest) < 7000.f) { Him->Bolt(LastShotFrom); }
		const bool bSeesMe = D < (Up > 0.5f ? 1500.f : 500.f) && ((Eye - Chest).GetSafeNormal() | Him->GetActorForwardVector()) > 0.25 && Clear(Chest + FVector(0.0, 0.0, 30.0), Eye, Me, Him);
		Stared = bSeesMe ? Stared + Dt : FMath::Max(0.f, Stared - Dt * 0.5f);
		if (Stared > (HardcoreNow() ? 1.6f : 2.6f)) { Him->Bolt(Me->GetActorLocation()); }
	}
	else if (!bWarned)
	{
		bWarned = true;
		GS->OpsClockEnd = FMath::Min(GS->OpsClockEnd, Now + CVarCityTrigger.GetValueOnGameThread());
		GS->OpsClockLabel = TEXT("HE IS SETTING IT OFF");
		Radio(SquadVoice(), TEXT("He has seen us! He is running, telephone in his hand! Stop him!"));
		UE_LOG(LogZS, Log, TEXT("PAPER KITE: he knows, %.0f m away, %.0f s in."), D / 100.f, GS->MissionTime);
	}
	// ---- The man in the sights: a second on him, and somebody says whether he fits ----
	AZSCityMan* On = nullptr;
	if (const APlayerController* PC = Cast<APlayerController>(Me->GetController()); PC && PC->PlayerCameraManager && Up > 0.6f)
	{
		const FVector Cam = PC->PlayerCameraManager->GetCameraLocation(), LookDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
		double Best = 90.0;
		for (AZSCityMan* M : Men)
		{
			if (!M || !M->IsAlive()) { continue; }
			const FVector C = M->GetChestLocation();
			const double Along = (C - Cam) | LookDir, Off = FVector::Dist(Cam + LookDir * Along, C);
			if (Along > 100.0 && Along < 16000.0 && Off < FMath::Min(Best, 45.0 + Along * 0.012) && Clear(Cam, C, Me, M)) { Best = Off; On = M; }
		}
	}
	SightTime = On && On == InSights.Get() ? SightTime + Dt : 0.f;
	InSights = On;
	if (On && SightTime > 1.1f && (On == Him || !Judged.Contains(On)))
	{
		if (!Judged.Contains(On))
		{
			Judged.Add(On);
			const bool bFace = On->Look == Him->Look, bBag = On->Bag == Him->Bag;
			GS->OpsVerdictKind = On == Him ? 1 : -1;
			GS->OpsVerdict = On == Him ? TEXT("THAT IS HIM") : bBag ? TEXT("RIGHT PACK, WRONG MAN") : bFace ? TEXT("LOOKS LIKE HIM, WRONG PACK") : TEXT("NOT HIM");
			GS->OpsVerdictTime = Now;
			Radio(SquadVoice(), On == Him ? TEXT("That is him. That is him. Take him when nobody is behind him.") : bBag ? TEXT("The pack is right. The face is not. Leave him.") : bFace ? TEXT("Could be his brother. Wrong pack. Keep looking.") : TEXT("Not him."));
			UE_LOG(LogZS, Log, TEXT("PAPER KITE: looked at %s: %s."), *On->GetName(), *GS->OpsVerdict);
		}
		if (On == Him) { KnownUntil = Now + 4.0; GS->OpsNamed = Him; }
	}
	if (Now < KnownUntil) { GS->ObjectivePoint = Him->GetActorLocation() + FVector(0.0, 0.0, 130.0); GS->ObjectiveLabel = LOCTEXT("CityHim", "HIM"); GS->OpsAreaRadius = 0.f; }
	else if (GS->OpsAreaRadius <= 0.f && KnownUntil > 0.0) { GS->OpsArea = GS->ObjectivePoint - FVector(0.0, 0.0, 130.0); GS->OpsAreaRadius = 2500.f; GS->ObjectiveLabel = LOCTEXT("CityLost", "LAST SEEN"); }
	if (GS->OpsClockEnd > 0.0 && Now > GS->OpsClockEnd) { Detonate(); }
}

void AZSGameMode_City::TickOps(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation();
	if (Step == EStep::Find) { TickFind(Dt, Me); return; }
	if (Step == EStep::Phone)
	{
		if (Hold(Dt, FVector::Dist2D(P, Body) < 210.f, 2.2f, TEXT("TAKING THE TELEPHONE"))) { SetStep(EStep::Planner); }
		return;
	}
	if (Step == EStep::Planner)
	{
		const TArray<TSharedPtr<FJsonValue>>* Dens = nullptr;
		if (!AZSSealMap::Layout().Json->TryGetArrayField(TEXT("dens"), Dens) || !Dens->IsValidIndex(Den)) { return; }
		// (His men, one at a time: eleven at once stopped the picture.)
		const TArray<TSharedPtr<FJsonValue>>& List = (*Dens)[Den]->AsObject()->GetArrayField(TEXT("men"));
		if (MenOut < List.Num() && Now > NextMan)
		{
			NextMan = Now + 0.18;
			const TSharedPtr<FJsonObject> O = List[MenOut++]->AsObject();
			FZSSealPost Post;
			const TArray<double> At = Nums(O->TryGetField(TEXT("p")));
			Post.At = FVector(At[0], At[1], At[2]);
			Post.Yaw = float(O->GetNumberField(TEXT("yaw")));
			Post.Kind = O->GetStringField(TEXT("kind"));
			Post.Gun = O->GetStringField(TEXT("gun"));
			if (AZSRaidSoldier* S = SpawnFighter(Post, false)) { Garrison.Add(S); }
			GS->GuardsTotal = Garrison.Num();
		}
		if (Broker && Broker->IsAlive()) { BrokerLastSpot = Broker->GetActorLocation(); }
		// (Nobody walks round that last corner without a word from the man beside him.)
		if (!bYardWord && MenOut > 0 && FVector::Dist2D(P, BrokerLastSpot) < 6500.f) { bYardWord = true; Radio(SquadVoice(), TEXT("Eyes up, One.")); }
		if (MenOut > 0 && (!Broker || !Broker->IsFit())) { GS->bBrokerDown = true; SetStep(EStep::Out); }
		return;
	}
	// ---- Out: a party comes after him through the streets; then, at the corner, the rest of them ----
	if (Step == EStep::Out && !bEmptyWord && FVector::Dist2D(P, Corner()) < 12500.f)
	{
		bEmptyWord = true;
		Radio(SquadVoice(), TEXT("Street ahead just emptied. Shutters down, nobody about. I do not like it."));
	}
	if (Step == EStep::Out && FVector::Dist2D(P, Corner()) < 7800.f) { SendConvoy(); return; }
	if (Step == EStep::Convoy) { TickConvoy(Dt, Me); return; }
	if (Step == EStep::Out && Hunters < 1 && Now > NextHunters)
	{
		FVector At;
		const FVector Goal = AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), OutPoint));
		if (HiddenSpot(P + (Goal - P).GetSafeNormal2D() * -5500.0, 2500.f, At))
		{
			for (int32 i = 0; i < (HardcoreNow() ? 4 : 3); ++i)
			{
				FZSSealPost Post;
				Post.At = At + FVector(FMath::RandPointInCircle(220.f), 40.0);
				Post.Gun = TEXT("ak");
				if (AZSRaidSoldier* S = SpawnFighter(Post, true)) { S->SetHunter(true); S->AlertTo(P, Me); Pursuit.Add(S); }
			}
			Radio(SquadVoice(), TEXT("Behind us! Rifles, coming through the crowd. Watch what is behind them."));
			++Hunters;
		}
		else { NextHunters = Now + 1.5; }
	}
	if (Step == EStep::Car && Hold(Dt, Now > CarAt && FVector::Dist2D(P, Corner()) < 520.f, 1.6f, TEXT("GETTING IN")))
	{
		Radio(TEXT("ANCHOR"), TEXT("Kestrel is clear. Nobody in that street will ever know."));
		Finish(true, LOCTEXT("CityWon", "The bomb never went off, and the man who planned it is dead."));
	}
}

FVector AZSGameMode_City::Corner() const { return AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), OutPoint)); }

void AZSGameMode_City::SendConvoy()
{
	// The corner is where two streets of the ring meet. He comes up one of them; they come down the other, round the crossing, and stop across his.
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const FVector C = Corner();
	if (!Me) { return; }
	const double Sx = C.X > 0.0 ? 1.0 : -1.0, Sy = C.Y > 0.0 ? 1.0 : -1.0;
	Crossing = FVector2D(Sx * 19000.0, Sy * 19000.0);
	const FVector2D P(Me->GetActorLocation()), AlongX(-Sx, 0.0), AlongY(0.0, -Sy);
	const bool bOnX = FMath::Abs(P.Y - Crossing.Y) < FMath::Abs(P.X - Crossing.X);      // (near the street that runs along X)
	HisWay = bOnX ? AlongX : AlongY;
	TheirWay = bOnX ? AlongY : AlongX;
	ConvoySent = 0;
	ConvoyTotal = 0;
	ConvoyMen.Reset();
	ConvoyLeft = -1;
	FewSince = -1.0;
	SetStep(EStep::Convoy);
	NextTruck = StepAt;
	if (Life) { Life->Scare(C, 11000.f); }
	Radio(SquadVoice(), TEXT("Engines! Pickups, coming round the corner. Get to cover, now!"));
	UE_LOG(LogZS, Log, TEXT("PAPER KITE: the convoy sets off for corner %d; you are %.0f m from it, %d people still there."), OutPoint, FVector::Dist2D(Me->GetActorLocation(), C) / 100.f, Life ? Life->CountInside() : 0);
}

void AZSGameMode_City::TickConvoy(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Trucks = HardcoreNow() ? 3 : 2, Aboard = HardcoreNow() ? 5 : 4;
	if (ConvoySent < Trucks && Now >= NextTruck)
	{
		// (A lane each: the first one furthest up his street, the next across it behind, the last on the crossing itself.)
		static const double Stop[] = { 3600.0, 2300.0, -900.0 }, Lane[] = { 60.0, -190.0, 60.0 };
		const int32 i = ConvoySent;
		const FVector2D A = HisWay, B = TheirWay, O = Crossing;
		TArray<FVector2D> Way = { O + B * 15500.0 + A * 150.0, O + B * 11000.0 + A * 150.0, O + B * 6500.0 + A * 150.0, O + B * 2600.0 + A * 150.0 };
		if (Stop[i] > 0.0) { Way.Append({ O + B * 900.0 + A * 230.0, O + B * (Lane[i] * 0.5 + 250.0) + A * 800.0, O + B * Lane[i] + A * FMath::Max(Stop[i], 1250.0) }); if (Stop[i] > 1300.0) { Way.Add(O + B * (Lane[i] + 60.0) + A * Stop[i]); } }
		else { Way.Append({ O + B * 1500.0 + A * 120.0, O + B * 750.0 - A * 60.0 }); }
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AZSSealTruck* T = GetWorld()->SpawnActor<AZSSealTruck>(AZSSealTruck::StaticClass(), FTransform(FVector(0.f, 0.f, -20000.f)), Params);
		const bool bDrives = T && T->DriveAlong(Way, 1500.f, true);
		if (T && !bDrives) { T->Destroy(); T = nullptr; }
		for (int32 m = 0; m < Aboard; ++m)
		{
			FZSSealPost Post;
			FVector At;
			Post.At = T ? T->GetActorLocation() + FVector(0.f, 0.f, 260.f) : FVector(O + B * (1500.0 + 300.0 * m), 40.0);
			if (!T && HiddenSpot(Post.At, 2500.f, At)) { Post.At = At + FVector(0.f, 0.f, 40.f); }
			Post.Yaw = T ? T->GetActorRotation().Yaw : 0.f;
			Post.Gun = m == AZSSealTruck::Gunner ? TEXT("pkm") : TEXT("ak");
			AZSRaidSoldier* S = SpawnFighter(Post, true);
			if (!S) { continue; }
			Pursuit.Add(S);
			ConvoyMen.Add(S);
			++ConvoyTotal;
			if (T) { T->Seat(S, m); }
			else { S->AlertTo(Me->GetActorLocation(), Me); }
		}
		if (T)
		{
			T->SetEnemy(Me);
			TWeakObjectPtr<AZSGameMode_City> Self(this);
			T->OnDown = [Self](AZSRaidSoldier* S, int32 Seat)
			{
				AZSGameMode_City* G = Self.Get();
				AZSPlayerCharacter* You = G ? Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(G, 0)) : nullptr;
				if (!You || !IsValid(S)) { return; }
				// (Two of the four come at him in bounds; the others shoot from behind the truck they came in.)
				S->SetHunter(true);
				if (Seat % 2 == 0) { S->SetPrize(You, 900.f); S->AssaultTo = FMath::FRandRange(1100.f, 1800.f); }
				++G->RolesSent[Seat % 2 == 0 ? 1 : 2];
				S->AlertTo(You->GetActorLocation(), You);
			};
			Convoy.Add(T);
		}
		++ConvoySent;
		// (One truck at a time: the next when two or fewer of them are left, the second after 24 s at the latest. Two at once put ten rifles
		// on him in fifteen seconds and a test player who can be hurt was dead in forty. 1 Jan.)
		NextTruck = ConvoySent == 1 ? Now + 24.0 : 1.e12;
	}
	int32 Left = 0;
	float Far = 0.f;
	for (const TWeakObjectPtr<AZSRaidSoldier>& S : ConvoyMen)
	{
		if (!S.IsValid() || !S->IsFit()) { continue; }
		++Left;
		Far = FMath::Max(Far, FVector::Dist2D(S->GetActorLocation(), Me->GetActorLocation()));
	}
	if (ConvoySent > 0 && ConvoySent < Trucks && NextTruck > Now && Left <= 2)
	{
		NextTruck = Now;
		Radio(SquadVoice(), TEXT("Another pickup! Same road!"));
	}
	const int32 Coming = Left + (Trucks - ConvoySent) * Aboard;
	if (Coming != ConvoyLeft)
	{
		ConvoyLeft = Coming;
		if (GS)
		{
			SetObjective(FText::Format(LOCTEXT("CityConvoy", "Break the convoy: {0} left"), FText::AsNumber(Coming)), LOCTEXT("CityConvoyL", "CONVOY"), FVector(Crossing + HisWay * 1200.0, 260.0), bCountShown);
			bCountShown = true;
		}
	}
	if (Now >= NextHuntTold) 
	{
		NextHuntTold = Now + 5.0;
		// (The last few do not sit it out at the far end of the street: they come for him.)
		if (Coming <= 4)
		{
			for (const TWeakObjectPtr<AZSRaidSoldier>& S : ConvoyMen)
			{
				if (S.IsValid() && S->IsFit() && !S->IsRiding() && S->AssaultTo <= 0.f) { S->SetHunter(true); S->SetPrize(Me, 900.f); S->AssaultTo = FMath::FRandRange(1100.f, 1800.f); S->AlertTo(Me->GetActorLocation(), Me); }
			}
		}
		FString Where;
		for (const TWeakObjectPtr<AZSRaidSoldier>& S : ConvoyMen)
		{
			if (!S.IsValid() || !S->IsFit()) { continue; }
			Where += FString::Printf(TEXT(" %.0f%s%s%s"), FVector::Dist2D(S->GetActorLocation(), Me->GetActorLocation()) / 100.f, S->AssaultTo > 0.f ? TEXT("a") : TEXT("s"), S->IsRiding() ? TEXT("r") : TEXT(""), S->SeesTarget() ? TEXT("!") : TEXT(""));
			if (CVarOpsWhy.GetValueOnGameThread() != 0 && !S->IsRiding())
			{
				const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), S->GetFeetLocation(), Me->GetActorLocation() - FVector(0.f, 0.f, 90.f), S.Get());
				FNavLocation On;
				const bool bOn = UNavigationSystemV1::GetCurrent(GetWorld())->ProjectPointToNavigation(S->GetFeetLocation(), On, FVector(30.f, 30.f, 120.f));
				Where += FString::Printf(TEXT("[%s %s; on nav %d, path %s %d, at %s]"), *S->GetName().Right(3), *S->Doing(), bOn ? 1 : 0, !Path || !Path->IsValid() ? TEXT("none") : Path->IsPartial() ? TEXT("part") : TEXT("whole"), Path ? Path->PathPoints.Num() : 0, *S->GetActorLocation().ToCompactString());
			}
		}
		UE_LOG(LogZS, Log, TEXT("PAPER KITE: convoy %.0f s in, metres from you (a comes on, s shoots, r aboard, ! sees you):%s"), Now - StepAt, *Where);
		for (const TWeakObjectPtr<AZSRaidSoldier>& S : ConvoyMen) { if (S.IsValid() && S->IsFit() && !S->IsRiding() && !S->SeesTarget()) { S->AlertTo(Me->GetActorLocation(), Me); } }
	}
	// (One man lost behind a wall must not hold the mission up: the last two, unseen for half a minute, have run.)
	bool bSeen = false;
	for (const TWeakObjectPtr<AZSRaidSoldier>& S : ConvoyMen) { bSeen |= S.IsValid() && S->IsFit() && (Coming > 2 || FVector::DistSquared2D(S->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(4500.f)) && (S->SeesTarget() || (S->WasRecentlyRendered(0.5f) && !S->IsRiding() && FVector::DistSquared2D(S->GetActorLocation(), Me->GetActorLocation()) < FMath::Square(4500.f))); }
	// (A gun with nobody in front of it for ten seconds: its man gets down and comes on with the others. 1 Jan: one sat on his for two minutes, 76 m off.)
	for (AZSSealTruck* T : Convoy) { if (IsValid(T)) { T->GunnerWaits = 10.f; } }
	FewSince = Coming > 0 && Coming <= 3 && !bSeen ? (FewSince < 0.0 ? Now : FewSince) : -1.0;
	if (Coming == 0 || (FewSince > 0.0 && Now - FewSince > 30.0))
	{
		UE_LOG(LogZS, Log, TEXT("PAPER KITE: the convoy is beaten after %.0f s: %d men in %d pickups, %d ran."), Now - StepAt, ConvoyTotal, Convoy.Num(), Coming);
		if (Coming > 0) { Radio(SquadVoice(), TEXT("The rest are running. Leave them.")); }
		for (const TWeakObjectPtr<AZSRaidSoldier>& S : ConvoyMen) { if (S.IsValid() && S->IsFit()) { S->Destroy(); } }
		SetStep(EStep::Car);
	}
}

FText AZSGameMode_City::DeathReason() const { return Step == EStep::Find ? LOCTEXT("CityDead1", "Kestrel One is down, and he is still out there with his thumb on it.") : LOCTEXT("CityDead2", "Kestrel One is down."); }

void AZSGameMode_City::WorkOutPay(bool bWon)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Pay.Reset();
	if (GS)
	{
		const bool bHim = Step != EStep::Find, bPlanner = Step >= EStep::Out, bConvoy = Step == EStep::Car;
		GS->OpsFacts.Reset();
		GS->OpsFacts.Add({ TEXT("THE MAN WITH THE PHONE"), bHim ? TEXT("DOWN") : TEXT("STILL OUT THERE"), bHim });
		GS->OpsFacts.Add({ TEXT("THE PLANNER"), bPlanner ? TEXT("DOWN") : TEXT("STILL OUT THERE"), bPlanner });
		GS->OpsFacts.Add({ TEXT("THE CONVOY"), bConvoy ? TEXT("BROKEN") : Step == EStep::Convoy ? TEXT("HELD YOU") : TEXT("NEVER MET"), bConvoy });
	}
	if (!GS || !bWon) { return; }
	Pay.Emplace(TEXT("THE BOMB STOPPED"), 7000);
	Pay.Emplace(TEXT("THE PLANNER"), 3000);
	Pay.Emplace(TEXT("THE CONVOY"), 2500);
	const int32 Men_ = FMath::Max(0, GS->KillsByYou - 1 - (bBrokerByYou ? 1 : 0));      // (the two with names are paid for by name; the planner may have been the team's)
	Pay.Emplace(FString::Printf(TEXT("FIGHTERS DOWN  %d"), Men_), Men_ * 60);
	if (!bWarned) { Pay.Emplace(TEXT("HE NEVER KNEW"), 1500); }
	if (GS->CiviliansHurt == 0 && GS->CiviliansKilled == 0) { Pay.Emplace(TEXT("NO CIVILIAN HARM"), 1500); }
	if (GS->SquadUp >= GS->SquadTotal) { Pay.Emplace(TEXT("EVERYONE HOME"), 1500); }
	if (HardcoreNow()) { Pay.Emplace(TEXT("HARDCORE"), 2000); }
	if (UZSGameUserSettings::bCombatLoadNow) { Pay.Emplace(TEXT("COMBAT LOAD"), 1000); }
}

FString AZSGameMode_City::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	// (The man with the telephone dead, and lost to his friends: nothing came too late.)
	if (!GS || GS->Phase != EZSRaidPhase::Success) { return Step != EStep::Find ? TEXT("The street is still standing. The man who paid for it still has to answer.") : TEXT("There will be another one. Next time, sooner."); }
	return bWarned ? TEXT("Closer than I like. Good work, Kestrel.") : TEXT("They went home for lunch and never knew. Good work, Kestrel.");
}

FVector AZSGameMode_City::BotExfilGoal() const { return Step == EStep::Convoy ? BotGoal() : AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), OutPoint)); }

FVector AZSGameMode_City::BotGoal() const
{
	// (The test player is told where he is: what is tested is the mission, not the looking.)
	if (Step == EStep::Find) { return Him ? Him->GetActorLocation() - FVector(0.0, 0.0, 90.0) : FVector::ZeroVector; }
	if (Step == EStep::Phone) { return Body; }
#if !UE_BUILD_SHIPPING
	if (FVector Off; Step == EStep::Planner && BotStandOff(BrokerLastSpot, 1200.f, 4200.f, 3, Off)) { return Off; }
	if (FVector Off; Step == EStep::Convoy && BotStandOff(FVector(Crossing, 20.0), 1500.f, 7000.f, 1, Off)) { return Off; }
#endif
	if (Step == EStep::Planner) { return BrokerLastSpot - FVector(0.0, 0.0, 90.0); }
	// (Not through them: he stays down his own street until they are beaten.)
	if (Step == EStep::Convoy) { const FVector2D Back = Crossing + HisWay * 7600.0 - TheirWay * -560.0; return FVector(Back, 20.0); }
	return AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), OutPoint));
}

bool AZSGameMode_City::BotMark(FVector& Out) const
{
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Step != EStep::Find || !Him || !Him->IsAlive() || !Me) { return false; }
	Out = Him->GetChestLocation();
	return FVector::Dist(Me->GetPawnViewLocation(), Out) < 3500.f && Clear(Me->GetPawnViewLocation(), Out, Me, Him);
}

bool AZSGameMode_City::DevExtra(const FString& What, float A)
{
#if !UE_BUILD_SHIPPING
	if (What == TEXT("life")) { UE_LOG(LogZS, Log, TEXT("City: %d people, %d cars, %.2f ms a frame to move them; %d people within 50 m, %d within 100."), Life ? Life->CountPeople() : 0, Life ? Life->CountCars() : 0, Life ? Life->GetCost() : 0.0, Life ? Life->CountNear(UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation(), 5000.f) : 0, Life ? Life->CountNear(UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation(), 10000.f) : 0); return true; }
	// "walker K": a camera beside the Kth nearest of the crowd, low enough to see his feet.
	if (What == TEXT("walker") && Life)
	{
		FVector At; float Yaw = 0.f;
		APlayerController* Who = GetWorld()->GetFirstPlayerController();
		if (Who && Who->GetPawn() && Life->Someone(Who->GetPawn()->GetActorLocation(), int32(A), At, Yaw))
		{
			const FVector Eye = At + FRotator(0.f, Yaw + 55.f, 0.f).Vector() * 300.0 + FVector(0.0, 0.0, 110.0);
			ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At + FVector(0.0, 0.0, 75.0) - Eye).Rotation());
			Cam->GetCameraComponent()->SetFieldOfView(50.f);
			Who->SetViewTarget(Cam);
		}
		return true;
	}
	// "him 0": beside him, looking at him. "him 1": he knows. "him 2": dead.
	if (What == TEXT("him") && Him)
	{
		AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
		if (A >= 3.f) { Him->TakeDamage(34.f, FDamageEvent(), nullptr, Me); }      // ("him 3": one round that does not kill him)
		else if (A >= 2.f) { Him->TakeDamage(1000.f, FDamageEvent(), nullptr, Me); }
		else if (A >= 1.f) { Him->Bolt(Him->GetActorLocation() + FVector(500.0, 0.0, 0.0)); }
		else if (Me)
		{
			const FVector Fwd = Him->GetActorForwardVector();
			Me->TeleportTo(Him->GetActorLocation() + Fwd * 420.0 + FVector(0.0, 0.0, 12.0), (-Fwd).Rotation(), false, true);
			if (AController* C = Me->GetController()) { C->SetControlRotation((-Fwd).Rotation()); }
		}
		return true;
	}
	// "step N": straight to that part of it.
	if (What == TEXT("step") && Him)
	{
		if (A >= 1.f && Step == EStep::Find) { Body = Him->GetActorLocation(); }
		SetStep(EStep(FMath::Clamp(int32(A), 0, 5)));
		return true;
	}
	// "convoycam H": a camera H metres up his street, over the trucks, for eight seconds.
	if (What == TEXT("convoycam"))
	{
		const FVector2D At = Crossing + HisWay * 5600.0;
		const FVector Eye(At, A * 100.0), To(Crossing + HisWay * 1800.0, 60.0);
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (To - Eye).Rotation());
		Cam->GetCameraComponent()->SetFieldOfView(70.f);
		if (APlayerController* Who = GetWorld()->GetFirstPlayerController()) { Who->SetViewTarget(Cam); }
		for (const AZSSealTruck* T : Convoy) { if (T) { UE_LOG(LogZS, Log, TEXT("PAPER KITE: a pickup at %s, %.0f m to go."), *T->GetActorLocation().ToCompactString(), T->GetDistanceLeft() / 100.f); } }
		return true;
	}
	if (What == TEXT("convoyeye")) { if (APlayerController* Who = GetWorld()->GetFirstPlayerController()) { Who->SetViewTarget(Who->GetPawn()); } return true; }
	// "corner N": his way out is corner N of the four, and he stands N metres short of it where the convoy comes ("corner 90").
	if (What == TEXT("corner"))
	{
		if (Step < EStep::Out) { GetGameState<AZSGameState_Raid>()->bBrokerDown = true; Body = Him ? Him->GetActorLocation() : Body; SetStep(EStep::Out); }
		const FVector C = Corner();
		const double Sx = C.X > 0.0 ? 1.0 : -1.0, Sy = C.Y > 0.0 ? 1.0 : -1.0;
		if (APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector To(C.X - Sx * A * 100.0, C.Y - Sy * 60.0, 120.0);
			Me->TeleportTo(To, FRotator(0.f, Sx > 0.0 ? 0.f : 180.f, 0.f), false, true);
			if (AController* Ctl = Me->GetController()) { Ctl->SetControlRotation(FRotator(0.f, Sx > 0.0 ? 0.f : 180.f, 0.f)); }
			for (int32 i = 0; i < Squad.Num(); ++i) { if (Squad[i]) { Squad[i]->TeleportTo(To + FVector(-Sx * (250.0 + 180.0 * i), -Sy * 60.0 * (i % 2), 0.0), FRotator::ZeroRotator, false, true); } }
		}
		return true;
	}
#endif
	return Super::DevExtra(What, A);
}

// ---- LONG DUSK ----------------------------------------------------------------------------------------------------

void AZSGameMode_Roof::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	SetOperation(3);
	Super::InitGame(MapName, Options, ErrorMessage);
	FMath::RandInit(int32(FPlatformTime::Cycles()));
	FZSBallistics& Air = FZSBallistics::Get();
	Air = FZSBallistics();
	Air.bFly = true;
	Air.Drop = CVarRoofDrop.GetValueOnGameThread();
	const float Set = CVarRoofWind.GetValueOnGameThread(), Speed = Set >= 0.f ? Set : FMath::FRandRange(2.f, 7.f);
	WindMean = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * Speed;
	Air.Wind = WindMean;
	// ---- The roof he lies on: nobody walks off it ----
	const TArray<double>* R = AZSSealMap::Layout().Points.Find(TEXT("roof"));
	const TArray<TSharedPtr<FJsonValue>>* Of = nullptr;
	if (R && AZSSealMap::Layout().Json && AZSSealMap::Layout().Json->TryGetArrayField(TEXT("roofbox"), Of) && Of->Num() >= 6)
	{
		const FVector C((*Of)[0]->AsNumber(), (*Of)[1]->AsNumber(), (*Of)[2]->AsNumber());
		const double W = (*Of)[3]->AsNumber() * 0.5, D = (*Of)[4]->AsNumber() * 0.5;
		const FRotator F(0.f, float((*Of)[5]->AsNumber()), 0.f);
		for (int32 i = 0; i < 4; ++i)
		{
			UBoxComponent* B = NewObject<UBoxComponent>(this);
			B->SetUsingAbsoluteLocation(true);
			B->SetUsingAbsoluteRotation(true);
			B->SetupAttachment(GetRootComponent());
			B->SetBoxExtent(i < 2 ? FVector(20.0, W + 40.0, 300.0) : FVector(D + 40.0, 20.0, 300.0));
			B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			B->SetCollisionObjectType(ECC_WorldStatic);
			B->SetCollisionResponseToAllChannels(ECR_Ignore);
			B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			B->SetCanEverAffectNavigation(false);
			B->RegisterComponent();
			const FVector Side = i == 0 ? FVector(D - 12.0, 0.0, 300.0) : i == 1 ? FVector(-D + 12.0, 0.0, 300.0) : i == 2 ? FVector(0.0, W - 12.0, 300.0) : FVector(0.0, -W + 12.0, 300.0);
			B->SetWorldLocationAndRotation(C + F.RotateVector(Side), F);
		}
	}
}

void AZSGameMode_Roof::InitGameState()
{
	Super::InitGameState();
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->InsertionPlace = OperationPlace(); GS->InsertionClock = TEXT("18:52 LOCAL"); }
}

void AZSGameMode_Roof::EndPlay(const EEndPlayReason::Type Reason)
{
	FZSBallistics::Get() = FZSBallistics();
	Super::EndPlay(Reason);
}

TArray<FZSInventoryWeapon> AZSGameMode_Roof::GetLoadoutWeapons() const
{
	// His own sniper rifle: the one he carries, else the best he has in the store room. (The briefing does not let him go without one;
	// a test that starts here with none has the bolt action, and loses nothing by it.) The pistol stays.
	TArray<FZSInventoryWeapon> Out = Super::GetLoadoutWeapons();
	FName Own = ZSSealGuns::Sniper(this);
	if (Own.IsNone()) { Own = TEXT("SF_BOLT"); }
	if (Out.Num() > 0 && Out[0].ItemId != Own && ZSWeaponCatalog::Find(Own))
	{
		Out[0].ItemId = Own;
		Out[0].Attachments = ZSSealGuns::Fitted(this, Own);
	}
	return Out;
}

void AZSGameMode_Roof::Populate()
{
	Life = GetWorld()->SpawnActor<AZSStreetLife>();
	if (Life) { Life->KeepRound(AZSSealMap::Layout().Point(TEXT("bomb"))); Life->Begin(FMath::Clamp(CVarCityPeople.GetValueOnGameThread() / 2, 0, 1000), FMath::Clamp(CVarCityCars.GetValueOnGameThread() / 2, 0, 100)); }
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty"))) { return; }
	FindNests();      // (before his men are there to be in the way)
	// ---- The three at the bomb: one on his knees over it, two watching the street ----
	const FVector Bomb = AZSSealMap::Layout().Point(TEXT("bomb"));
	struct FPlace { FVector2D Off; float Yaw; bool bLow; const TCHAR* Name; int32 Body; FName Gun; };
	const FPlace P[] = { { FVector2D(-75.0, 0.0), 0.f, true, TEXT("Doc"), ZSCharacterCatalog::CorpsmanBody, TEXT("SF_SCAR") }, { FVector2D(-560.0, 300.0), 120.f, true, TEXT("Brick"), ZSCharacterCatalog::SealBody + 1, TEXT("SF_LMG") },
		{ FVector2D(520.0, -260.0), 300.f, true, TEXT("Tanner"), ZSCharacterCatalog::SealBody, TEXT("SF_416") } };
	for (const FPlace& X : P)
	{
		if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, Bomb + FVector(X.Off, 40.0), X.Yaw, X.Body, X.Gun, FText::FromString(X.Name)))
		{
			S->SetHoldFire(true);
			S->HoldStill(X.Off.Y == 0.0 ? 0.f : 1.f, X.bLow);
			Team.Add(S);
		}
	}
}

void AZSGameMode_Roof::SpawnSquad()
{
	// (He is alone up there. Mako is a voice in his ear with a better glass.)
}

void AZSGameMode_Roof::FindNests()
{
	// Every roof edge and window from which both the bomb and his roof can be seen, far enough off to be a shot.
	Nests.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Of = nullptr;
	const FVector Me = AZSSealMap::Layout().Point(TEXT("start")) + FVector(0.0, 0.0, 160.0), Bomb = AZSSealMap::Layout().Point(TEXT("bomb")) + FVector(0.0, 0.0, 90.0);
	const double Began = FPlatformTime::Seconds();
	int32 Tried = 0;
	const AActor* Self = UGameplayStatics::GetPlayerPawn(this, 0);      // (he stands where the line begins)
	auto Try = [&](const FVector& Feet, double Yaw)
	{
		const FVector Eye = Feet + FVector(0.0, 0.0, 158.0);      // (on his feet: on his knees the parapet is as high as his eyes)
		const double D = FVector::Dist(Eye, Me) / 100.0, B = FVector::Dist(Eye, Bomb) / 100.0;
		if (D < 85.0 || D > CVarRoofFar.GetValueOnGameThread() || B < 60.0) { return; }
		++Tried;
		if (Tried == 1)
		{
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSOpsSee), false, Self);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Me, Eye, ECC_Visibility, Q)) { UE_LOG(LogZS, Log, TEXT("LONG DUSK: the first line stops %.1f m out on %s, %s."), Hit.Distance / 100.f, *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent())); }
		}
		if (Clear(Me, Eye, Self) && Clear(Eye, Bomb, Self)) { Nests.Add({ Feet, float(Yaw) }); }
	};
	if (AZSSealMap::Layout().Json->TryGetArrayField(TEXT("nests"), Of)) { for (const TSharedPtr<FJsonValue>& V : *Of) { const TArray<double> N = Nums(V); Try(FVector(N[0], N[1], N[2]), N[3]); } }
	// (Close to, a round neither falls nor drifts enough to matter: the far ones are the job.)
	const int32 All = Nests.Num();
	auto Off = [&Me](const auto& N) -> double { return FVector::Dist(N.At, Me) / 100.0; };
	Nests.Sort([&Off](const auto& X, const auto& Y) { return Off(X) > Off(Y); });
	int32 Keep = 0;
	while (Keep < All && (Keep < 30 || Off(Nests[Keep]) >= CVarRoofNear.GetValueOnGameThread())) { ++Keep; }
	if (Keep > 0) { UE_LOG(LogZS, Log, TEXT("LONG DUSK: %d of %d places kept, %.0f to %.0f m from him."), Keep, All, double(Off(Nests[Keep - 1])), double(Off(Nests[0]))); }
	Nests.SetNum(Keep);
	UE_LOG(LogZS, Log, TEXT("LONG DUSK: %d places for a rifle that see the bomb and the roof, of %d tried, in %.2f s."), Nests.Num(), Tried, FPlatformTime::Seconds() - Began);
}

void AZSGameMode_Roof::StartMission()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	GS->SquadTotal = Team.Num();
	GS->GuardsTotal = 2;
	GS->bOpsWind = true;
	GS->OpsClockEnd = Now + CVarRoofClock.GetValueOnGameThread();
	GS->OpsClockLabel = TEXT("UNTIL IT GOES OFF");      // (at nought the bomb goes: "until the bomb is safe" promised the opposite)
	SetObjective(LOCTEXT("RoofFind", "Find the two rifles before they find our men"), LOCTEXT("RoofBomb", "THE BOMB"), AZSSealMap::Layout().Point(TEXT("bomb")) + FVector(0.f, 0.f, 230.f));
	Radio(TEXT("MAKO"), TEXT("Doc is on the bomb. He needs three minutes. Intercepts say two rifles, somewhere they can see him. Watch roofs and open windows. Range and wind are in your glass: hold over, and hold into it."));
	Rifles[0].Since = Now + FMath::FRandRange(3.0, 16.0);
	SecondAt = Now + FMath::FRandRange(35.0, 85.0);
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)); Me && Me->GetWeaponComponent()) { RoundsBefore = Me->GetWeaponComponent()->RoundsOut; }
}

void AZSGameMode_Roof::BringIn(int32 Which)
{
	FRifle& R = Rifles[Which];
	if (Nests.Num() == 0) { UE_LOG(LogZS, Error, TEXT("LONG DUSK: nowhere to put a rifle.")); return; }
	// (Not where the other one is or was, and not where he happens to be looking this moment.)
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector, LookDir = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
	FNest N = Nests[FMath::RandHelper(Nests.Num())];
	for (int32 k = 0; k < 60; ++k)
	{
		const bool bNear = Which == 1 && FVector::Dist(N.At, Rifles[0].At) < 7000.0;
		const bool bSeen = ((N.At - Eye).GetSafeNormal() | LookDir) > 0.985;
		if (!bNear && !bSeen) { break; }
		N = Nests[FMath::RandHelper(Nests.Num())];
	}
	const FVector Bomb = AZSSealMap::Layout().Point(TEXT("bomb"));
	AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Hostile, N.At + FVector(0.0, 0.0, 30.0), float((Bomb - N.At).Rotation().Yaw), ZSCharacterCatalog::Fighter(FMath::RandHelper(ZSCharacterCatalog::FighterBodies)), TEXT("SF_SVD"), LOCTEXT("Rifle", "Rifle"), false, 0.4f);
	if (!S) { return; }
	S->SightRange = S->AlertSightRange = 0.f;
	S->SetHoldFire(true);
	S->HoldStill(1.f, false);
	Garrison.Add(S);
	R.Man = S;
	R.At = S->GetActorLocation();
	R.bOut = true;
	const double Now = GetWorld()->GetTimeSeconds();
	R.Since = Now;
	R.NextShot = Now + FMath::FRandRange(9.0, 20.0);
	while (Glint.Num() <= Which)
	{
		AActor* Holder = GetWorld()->SpawnActor<AActor>();   // (not on the game mode: the engine hides that one, and every light on it with it. 1 Jan 2027: neither was ever seen.)
		if (!Holder) { break; }
		UPointLightComponent* L = NewObject<UPointLightComponent>(Holder);
		Holder->SetRootComponent(L);
		L->SetUsingAbsoluteLocation(true);
		L->SetCastShadows(false);
		L->SetAttenuationRadius(260.f);
		L->SetLightColor(FLinearColor(1.f, 0.92f, 0.78f));
		L->SetIntensity(0.f);
		L->RegisterComponent();
		Glint.Add(L);
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(Holder);
		M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->SetUsingAbsoluteLocation(true);
		M->SetUsingAbsoluteScale(true);
		M->SetVisibility(false);
		M->RegisterComponent();
		if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_LampGlow.M_ZS_LampGlow")))
		{
			UMaterialInstanceDynamic* Sun = UMaterialInstanceDynamic::Create(Glow, M);
			Sun->SetVectorParameterValue(TEXT("Colour"), FLinearColor(1.f, 0.80f, 0.55f));
			Sun->SetScalarParameterValue(TEXT("Glow"), CVarRoofGlint.GetValueOnGameThread());
			M->SetMaterial(0, Sun);
		}
		Star.Add(M);
	}
	UE_LOG(LogZS, Log, TEXT("LONG DUSK: rifle %d is at %s, %.0f m from you and %.0f m from the bomb, %.0f s in."), Which + 1, *R.At.ToCompactString(), FVector::Dist(R.At, Eye) / 100.f, FVector::Dist(R.At, Bomb) / 100.f, GetGameState<AZSGameState_Raid>()->MissionTime);
}

FString AZSGameMode_Roof::Whereabouts(const FVector& At, int32 HowWell) const
{
	const FVector Me = AZSSealMap::Layout().Point(TEXT("start")), Bomb = AZSSealMap::Layout().Point(TEXT("bomb"));
	const double Off = FMath::FindDeltaAngleDegrees((Bomb - Me).Rotation().Yaw, (At - Me).Rotation().Yaw);
	const FString Side = FMath::Abs(Off) < 9.0 ? FString(TEXT("Beyond the bomb")) : FString::Printf(TEXT("%s of the bomb"), Off > 0.0 ? TEXT("Right") : TEXT("Left"));
	if (HowWell <= 0) { return FString::Printf(TEXT("Shot! %s. Look for the flash."), *Side); }
	const int32 M = FMath::RoundToInt32(FVector::Dist(At, Me) / 2500.0) * 25;
	const int32 Deg = FMath::RoundToInt32(FMath::Abs(Off) / 5.0) * 5;
	return FString::Printf(TEXT("%s, %d degrees, about %d meters, %s."), *Side, Deg, M, At.Z > Me.Z + 250.0 ? TEXT("higher than you") : At.Z < Me.Z - 400.0 ? TEXT("well below you") : TEXT("about your height"));
}

void AZSGameMode_Roof::EnemyShot(FRifle& R, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSRaidSoldier* S = R.Man.Get();
	if (!S || !GS) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bAtMe = FoundAt > 0.0 && (R.Shots % 2 == 0 || TeamLost > 0);
	const FVector From = S->GetEyeLocation() + S->GetActorForwardVector() * 70.0;
	FVector To = Me->GetPawnViewLocation() - FVector(0.0, 0.0, 12.0);
	AZSRaidSoldier* Mark = nullptr;
	bool bHit = false;
	++R.Shots;
	if (bAtMe)
	{
		// (He has to be able to see him: behind the parapet is behind the parapet.)
		bHit = Clear(From, To, S, Me) && FMath::FRand() < (HardcoreNow() ? 0.72f : 0.5f) * (Me->bIsCrouched ? 0.7f : 1.f);
		if (!bHit) { To += FVector(FMath::FRandRange(-70.0, 70.0), FMath::FRandRange(-70.0, 70.0), FMath::FRandRange(-10.0, 60.0)); }
	}
	else
	{
		for (AZSRaidSoldier* T : { Team.IsValidIndex(1) ? Team[1].Get() : nullptr, Team.IsValidIndex(2) ? Team[2].Get() : nullptr, Team.IsValidIndex(0) ? Team[0].Get() : nullptr }) { if (T && T->IsFit()) { Mark = T; break; } }
		if (!Mark) { return; }
		To = Mark->GetChestLocation();
		// (The first is always wide: it is what gives him away. Each after that is better.)
		bHit = R.Shots > 1 && FMath::FRand() < 0.16f + 0.17f * R.Shots;
		if (!bHit) { To += FVector(FMath::FRandRange(-90.0, 90.0), FMath::FRandRange(-90.0, 90.0), -70.0); }
	}
	ZSRaidGunFX::Muzzle(this, EZSWeaponClass::Marksman, From, (To - From).GetSafeNormal(), nullptr, 1.6f);
	ZSRaidGunFX::PlayRecordedShot(this, EZSWeaponClass::Marksman, TEXT("SF_SVD"), From, false, false, 1.f, 3);
	R.GlintUntil = Now + 0.12;
	if (bAtMe) { NotifyNearMiss(From, To); }
	FHitResult Strike;
	if (!bHit && GetWorld()->LineTraceSingleByChannel(Strike, From, To + (To - From).GetSafeNormal() * 400.0, ECC_Visibility)) { ZSRaidGunFX::Impact(this, Strike, (To - From).GetSafeNormal(), 1.2f); }
	if (Life) { Life->Scare(To, 9000.f); }
	FPointDamageEvent E;
	E.ShotDirection = (To - From).GetSafeNormal();
	E.HitInfo.ImpactPoint = To;
	if (bHit && bAtMe) { E.Damage = HardcoreNow() ? 70.f : 48.f; Me->TakeDamage(E.Damage, E, S->GetController(), S); }
	else if (bHit && Mark)
	{
		E.Damage = 1000.f;
		const FString Name = Mark->CallSign.ToString();
		Mark->TakeDamage(1000.f, E, S->GetController(), S);
		const int32 Who = Team.IndexOfByKey(Mark);
		LostMen.Add(Who);
		TeamLost = LostMen.Num();
		if (GS->Mates.IsValidIndex(Who)) { GS->Mates[Who].bUp = false; GS->Mates[Who].Status = FZSRaidMate::Lost; }      // (the debrief may be this very moment)
		GS->SquadUp = FMath::Max(0, GS->SquadTotal - TeamLost);
		Radio(TEXT("MAKO"), FString::Printf(TEXT("%s is hit! %s is down! %s"), *Name, *Name, *Whereabouts(R.At, 1)));
	}
	if (!(bHit && Mark)) { Radio(TEXT("MAKO"), Whereabouts(R.At, R.Shots >= 2 || !HardcoreNow() ? 1 : 0)); }
	R.NextShot = Now + FMath::FRandRange(11.0, 17.0) * (FoundAt > 0.0 ? 0.62 : 1.0);
	UE_LOG(LogZS, Log, TEXT("LONG DUSK: their shot %d from %s at %s: %s."), R.Shots, *R.At.ToCompactString(), bAtMe ? TEXT("YOU") : *Mark->CallSign.ToString(), bHit ? TEXT("hit") : TEXT("missed"));
	if (TeamLost >= 2 && !IsMissionOver()) { Finish(false, LOCTEXT("RoofTeam", "Two of the men at the bomb are dead. The third had to leave it.")); }
}

void AZSGameMode_Roof::TickAir(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	// The wind comes and goes round its mean: a slow swell, and a little wander.
	FZSBallistics& Air = FZSBallistics::Get();
	const double Swell = 1.0 + 0.22 * FMath::Sin(Now * 0.21) + 0.13 * FMath::Sin(Now * 0.53 + 1.1);
	Air.Wind = WindMean.RotateAngleAxis(9.0 * FMath::Sin(Now * 0.13 + 0.4), FVector::UpVector) * Swell;
	GS->OpsWind = Air.Wind;
	const APlayerController* PC = Cast<APlayerController>(Me->GetController());
	const UZSWeaponComponent* Gun = Me->GetWeaponComponent();
	if (Now < NextRange || !PC || !PC->PlayerCameraManager || !Gun) { return; }
	NextRange = Now + 0.2;
	GS->OpsRange = 0.f;
	GS->bOpsHold = false;
	if (Gun->GetADSAlpha() < 0.6f) { return; }
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation(), LookDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSOpsRange), false, Me);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Cam, Cam + LookDir * 120000.0, ECC_Visibility, Q)) { return; }
	GS->OpsRange = float(FVector::Dist(Cam, Hit.ImpactPoint)) / 100.f;
	if (!HardcoreNow())
	{
		GS->bOpsHold = true;
		GS->OpsHold = FVector2D(Air.DropMils(GS->OpsRange, Gun->GetMuzzleSpeed()), Air.DriftMils(GS->OpsRange, Gun->GetMuzzleSpeed(), LookDir));
	}
}

void AZSGameMode_Roof::TickOps(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	TickAir(Dt, Me);
	GS->SquadUp = FMath::Max(0, GS->SquadTotal - TeamLost);
	// (The three at the bomb, on the list where his squad stands in the other missions.)
	GS->Mates.SetNum(Team.Num());
	for (int32 i = 0; i < Team.Num(); ++i)
	{
		const AZSRaidSoldier* T = Team[i];
		FZSRaidMate& M = GS->Mates[i];
		M.Man = T;
		M.bUp = IsValid(T) && T->IsFit();
		if (!M.bUp && !LostMen.Contains(i))
		{
			// (Whoever did it. And if it was he himself, that is the end of it.)
			LostMen.Add(i);
			TeamLost = LostMen.Num();
			GS->SquadUp = FMath::Max(0, GS->SquadTotal - TeamLost);
			if (!IsMissionOver()) { bShotOwn = true; Finish(false, LOCTEXT("RoofOwn", "You shot one of the men you were up there to protect.")); return; }
		}
		M.Health = M.bUp ? 1.f : 0.f;
		M.Status = M.bUp ? FZSRaidMate::Holding : FZSRaidMate::Lost;
		if (IsValid(T)) { M.Name = T->CallSign.ToString(); M.Where = T->GetActorLocation(); }
	}
	if (!Rifles[0].bOut && Now > Rifles[0].Since) { BringIn(0); }
	// (The second in his own time; at the latest a few seconds after the first is down.)
	if (!Rifles[1].bOut && Rifles[0].bOut && (Now > SecondAt || (Rifles[0].bDown && Now > Rifles[1].Since))) { BringIn(1); }
	// ---- His own shots: each that hits neither of them is a miss, and they can count ----
	const int32 Down = (Rifles[0].bDown ? 1 : 0) + (Rifles[1].bDown ? 1 : 0);
	if (const UZSWeaponComponent* Gun = Me->GetWeaponComponent())
	{
		const int32 Was = Misses;
		Misses = FMath::Max(Misses, Gun->RoundsOut - RoundsBefore - Down - Gun->RoundsInAir());      // (one still on its way is not a miss yet)
		if (Misses > Was && FoundAt < 0.0)
		{
			const int32 Left = FMath::Max(1, CVarRoofMisses.GetValueOnGameThread()) - Misses;
			if (Left <= 0)
			{
				FoundAt = Now;
				for (FRifle& R : Rifles) { if (R.bOut && !R.bDown) { R.NextShot = FMath::Min(R.NextShot, Now + 3.2); } }
				Radio(TEXT("MAKO"), TEXT("They have seen your flash. They are looking for you now. Get down behind the edge between shots!"));
				UE_LOG(LogZS, Log, TEXT("LONG DUSK: %d misses: they have found you, %.0f s in."), Misses, GS->MissionTime);
			}
			else if (Left == 1) { Radio(TEXT("MAKO"), TEXT("One more like that and they will know where you are.")); }
		}
	}
	// ---- Theirs ----
	for (int32 i = 0; i < 2; ++i)
	{
		FRifle& R = Rifles[i];
		if (!R.bOut || R.bDown || !R.Man.IsValid() || !R.Man->IsFit()) { continue; }
		// (The sun's last light in his glass: a second and a half before he shoots, if you are looking.)
		const bool bAbout = R.NextShot - Now < 1.5;
		if (Glint.IsValidIndex(i))
		{
			const float Blink = bAbout ? 0.55f + 0.45f * FMath::Sin(float(Now) * 11.f) : 0.f;
			Glint[i]->SetWorldLocation(R.Man->GetEyeLocation() + R.Man->GetActorForwardVector() * 42.0);
			Glint[i]->SetIntensity(Now < R.GlintUntil ? 60000.f : 5200.f * Blink);
			// (As large as it takes to be a spark to the eye at this distance, and no larger.)
			if (Star.IsValidIndex(i) && Me)
			{
				const FVector Eyes = Me->GetPawnViewLocation(), Glass = R.Man->GetEyeLocation() + (Eyes - R.Man->GetEyeLocation()).GetSafeNormal() * 45.0;
				Star[i]->SetWorldLocation(Glass);
				// (Four points of the screen across at 1080 lines, whether he looks through a scope or not.)
				const APlayerController* Mine = Cast<APlayerController>(Me->GetController());
				const double Half = FMath::Tan(FMath::DegreesToRadians((Mine && Mine->PlayerCameraManager ? Mine->PlayerCameraManager->GetFOVAngle() : 90.f) * 0.5f));
				Star[i]->SetWorldScale3D(FVector(FVector::Dist(Eyes, Glass) * 0.01 * Half * (4.5 / 960.0) * (0.35 + 0.65 * Blink)));
				Star[i]->SetVisibility(bAbout && Blink > 0.15f);
			}
		}
		if (Now > R.NextShot) { EnemyShot(R, Me); if (IsMissionOver()) { return; } }
	}
	// ---- Over ----
	if (Down == 2)
	{
		if (WonAt < 0.0)
		{
			WonAt = Now;
			GS->OpsClockEnd = -1.0;
			CodeWord(TEXT("LONG DUSK"), TEXT("both rifles are down"));
			Radio(TEXT("MAKO"), TEXT("Both down. Doc says the wire is cut. Nice shooting, One."));
		}
		if (Now - WonAt > 4.5) { Finish(true, TeamLost == 0 ? LOCTEXT("RoofWon", "Both rifles are down, the bomb is safe, and all three of them walk home.") : LOCTEXT("RoofWon2", "Both rifles are down and the bomb is safe. Two walk home.")); }
		return;
	}
	if (GS->OpsClockEnd > 0.0 && Now > GS->OpsClockEnd)
	{
		const AZSRaidSoldier* Doc = Team.IsValidIndex(0) ? Team[0].Get() : nullptr;
		if (Doc) { Blast(Doc->GetActorLocation(), 30000.f); }
		for (AZSRaidSoldier* T : Team) { if (T && T->IsAlive()) { T->TakeDamage(5000.f, FDamageEvent(), nullptr, nullptr); } }
		Finish(false, LOCTEXT("RoofLate", "Too slow. They shot the man over the bomb, and the bomb went with him."));
		GS->EndTime = Now + 4.f;
	}
}

void AZSGameMode_Roof::NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer)
{
	Super::NotifySoldierDied(Soldier, Killer);
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < 2; ++i)
	{
		FRifle& R = Rifles[i];
		if (!R.bOut || R.bDown || R.Man.Get() != Soldier) { continue; }
		R.bDown = true;
		if (Glint.IsValidIndex(i)) { Glint[i]->SetIntensity(0.f); }
		if (Star.IsValidIndex(i)) { Star[i]->SetVisibility(false); }
		UE_LOG(LogZS, Log, TEXT("LONG DUSK: rifle %d down %.0f s after he came, %d misses so far."), i + 1, Now - R.Since, Misses);
		if (!Rifles[1 - i].bDown)
		{
			Rifles[1].Since = Rifles[1].bOut ? Rifles[1].Since : Now + FMath::FRandRange(3.0, 11.0);
			if (GS && CVarRoofPer.GetValueOnGameThread() != 0) { GS->OpsClockEnd = Now + CVarRoofClock.GetValueOnGameThread(); }
			Radio(TEXT("MAKO"), TEXT("Good hit. He is down. One more out there."));
		}
	}
}

FText AZSGameMode_Roof::DeathReason() const { return LOCTEXT("RoofDead", "They found you first."); }

void AZSGameMode_Roof::WorkOutPay(bool bWon)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Pay.Reset();
	if (GS)
	{
		const int32 Down = (Rifles[0].bDown ? 1 : 0) + (Rifles[1].bDown ? 1 : 0);
		GS->OpsFacts.Reset();
		GS->OpsFacts.Add({ TEXT("THE TWO RIFLES"), Down == 2 ? FString(TEXT("BOTH DOWN")) : FString::Printf(TEXT("%d OF 2 DOWN"), Down), Down == 2 });
		GS->OpsFacts.Add({ TEXT("DID THEY FIND YOU"), FoundAt < 0.0 ? TEXT("NEVER") : TEXT("YES, YOUR MISSES DID IT"), FoundAt < 0.0 });
	}
	if (!GS || !bWon) { return; }
	Pay.Emplace(TEXT("THE BOMB IS SAFE"), 6000);
	Pay.Emplace(TEXT("TWO RIFLES DOWN"), 3000);
	if (TeamLost == 0) { Pay.Emplace(TEXT("EVERYONE HOME"), 2000); }
	if (Misses == 0) { Pay.Emplace(TEXT("TWO SHOTS, TWO MEN"), 3000); }
	else if (FoundAt < 0.0) { Pay.Emplace(TEXT("NEVER SEEN"), 1000); }
	if (HardcoreNow()) { Pay.Emplace(TEXT("HARDCORE"), 2000); }
	if (UZSGameUserSettings::bCombatLoadNow) { Pay.Emplace(TEXT("COMBAT LOAD"), 1000); }
}

FString AZSGameMode_Roof::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (GS && GS->Phase != EZSRaidPhase::Success && bShotOwn) { return TEXT("Those were the people we came for. Remember them next time."); }
	if (!GS || GS->Phase != EZSRaidPhase::Success) { return TEXT("They were good. Be better."); }
	return Misses == 0 ? TEXT("Two rounds. I am going to frame that.") : TEXT("Everybody down there owes you a drink, Kestrel.");
}

FVector AZSGameMode_Roof::BotGoal() const { return AZSSealMap::Layout().Point(TEXT("start")); }

bool AZSGameMode_Roof::BotMark(FVector& Out) const
{
	// (The test player is told where the rifle is a few seconds after it comes; he works out the hold himself, from the same sums as the HUD's.)
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Me || !Me->GetWeaponComponent()) { return false; }
	for (const FRifle& R : Rifles)
	{
		if (!R.bOut || R.bDown || !R.Man.IsValid() || Now - R.Since < 6.0) { continue; }
		const FVector Eye = Me->GetPawnViewLocation(), At = R.Man->GetChestLocation(), Dir = (At - Eye).GetSafeNormal();
		const double D = FVector::Dist(Eye, At);
		const float Speed = Me->GetWeaponComponent()->GetMuzzleSpeed();
		const FZSBallistics& Air = FZSBallistics::Get();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
		Out = At + FVector(0.0, 0.0, D * 0.001 * Air.DropMils(float(D) / 100.f, Speed)) - Right * (D * 0.001 * Air.DriftMils(float(D) / 100.f, Speed, Dir));
		return true;
	}
	return false;
}

bool AZSGameMode_Roof::DevExtra(const FString& What, float A)
{
#if !UE_BUILD_SHIPPING
	if (What == TEXT("life")) { UE_LOG(LogZS, Log, TEXT("Roof: %d people, %d cars, %.2f ms a frame to move them; %d people within 50 m, %d within 100."), Life ? Life->CountPeople() : 0, Life ? Life->CountCars() : 0, Life ? Life->GetCost() : 0.0, Life ? Life->CountNear(UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation(), 5000.f) : 0, Life ? Life->CountNear(UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation(), 10000.f) : 0); return true; }
	// "mate N": one of the three at the bomb is shot (what does he ask of a man on a roof?).
	if (What == TEXT("mate")) { const int32 N = FMath::RoundToInt32(A); if (Team.IsValidIndex(N) && Team[N]) { LostMen.Add(N); TeamLost = LostMen.Num(); UGameplayStatics::ApplyDamage(Team[N], 9999.f, nullptr, nullptr, nullptr); } return true; }
	// "rifle N": look at where that one is. "rifle 2": both brought in now.
	if (What == TEXT("rifle"))
	{
		if (A >= 2.f) { for (int32 i = 0; i < 2; ++i) { if (!Rifles[i].bOut) { BringIn(i); } } return true; }
		const FRifle& R = Rifles[A >= 1.f ? 1 : 0];
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (R.bOut && PC && PC->GetPawn()) { PC->SetControlRotation((R.At + FVector(0.0, 0.0, 20.0) - PC->GetPawn()->GetPawnViewLocation()).Rotation()); }
		return true;
	}
#endif
	return Super::DevExtra(What, A);
}

#undef LOCTEXT_NAMESPACE
