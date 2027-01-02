#include "Seal/ZSGameMode_Lake.h"
#include "Input/ZSInputSet.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/ZSHealthComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGameUserSettings.h"
#include "UI/ZSHUD.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSLakeLamps.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealMap.h"
#include "Weapons/ZSBallistics.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSLake"

static TAutoConsoleVariable<float> CVarLakeCall(TEXT("zs.Lake.Call"), 5.f, TEXT("STILL WATER: seconds a man who has seen them needs to call it in (HARDCORE; STANDARD has half as much again)."));
static constexpr float FindersPause = 2.5f;      // (and this much longer for a man who has only found one of his own dead)
static TAutoConsoleVariable<int32> CVarLakeChief(TEXT("zs.Lake.Chief"), -1, TEXT("STILL WATER, tests: which of the five buildings he is in (-1 = drawn anew each time)."));
static TAutoConsoleVariable<FString> CVarLakeSight(TEXT("zs.Lake.Sight"), TEXT("0.3:2.6"), TEXT("STILL WATER: how far a guard sees him before the alarm, in the dark and under a lamp, as a share of how far he sees by night."));

namespace
{
	const TCHAR* const HouseName[] = { TEXT("HEADQUARTERS"), TEXT("BARRACKS"), TEXT("RADIO HUT"), TEXT("GARAGE"), TEXT("COTTAGE") };
	const TCHAR* const HouseWord[] = { TEXT("the headquarters"), TEXT("the barracks"), TEXT("the radio hut"), TEXT("the garage yard"), TEXT("the cottage") };
	constexpr int32 Houses = UE_ARRAY_COUNT(HouseName);
	bool LakeHard() { static IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.Hardcore")); const int32 K = V ? V->GetInt() : -1; return K < 0 ? UZSGameUserSettings::Get()->bHardcoreRaid : K != 0; }
	FVector House(int32 i) { return AZSSealMap::Layout().Point(*FString::Printf(TEXT("where%d"), i)); }
	double HouseReach(int32 i) { const TArray<double>* P = AZSSealMap::Layout().Points.Find(FString::Printf(TEXT("where%d"), i)); return P && P->Num() > 3 ? (*P)[3] * 100.0 : 1000.0; }
}

void AZSGameMode_Lake::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	SetOperation(4);
	FZSBallistics::Get() = FZSBallistics();
	Super::InitGame(MapName, Options, ErrorMessage);
	FMath::RandInit(int32(FPlatformTime::Cycles()));
}

void AZSGameMode_Lake::InitGameState()
{
	Super::InitGameState();
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->InsertionPlace = OperationPlace(); GS->InsertionClock = FString(AZSRaidTerrain::SealClockText()) + TEXT(" LOCAL"); }
}

TArray<FZSInventoryWeapon> AZSGameMode_Lake::GetLoadoutWeapons() const
{
	// (Nobody swims ashore in a garrison without a suppressor: one goes on every gun that takes it, over whatever was there.)
	TArray<FZSInventoryWeapon> Out = Super::GetLoadoutWeapons();
	for (FZSInventoryWeapon& W : Out)
	{
		if (W.Attachments.Contains(FName(TEXT("MUZ_SUPPRESSOR")))) { continue; }
		if (ZSSealGuns::PartsFor(W.ItemId, ZSSealGuns::EPlace::Muzzle).ContainsByPredicate([](const ZSSealGuns::FPart* P) { return P && FCString::Strcmp(P->Id, TEXT("MUZ_SUPPRESSOR")) == 0; }))
		{
			W.Attachments = ZSSealGuns::FittedWith(this, W.ItemId, ZSSealGuns::EPlace::Muzzle, FName(TEXT("MUZ_SUPPRESSOR")));
		}
	}
	return Out;
}

int32 AZSGameMode_Lake::PickFighterBody(const FZSSealPost& Post, bool bPatrol)
{
	using namespace ZSCharacterCatalog;
	if (Post.Gun == TEXT("pkm")) { return LakeHeavy; }
	if (Post.Is(TEXT('l'))) { return LakeGuard; }
	if (bPatrol) { return FMath::FRand() < 0.6f ? LakePatrol : LakeRifleman; }
	if (Post.Is(TEXT('i'))) { return FMath::FRand() < 0.35f ? LakeTech : LakeRifleman; }
	const int32 Any[] = { LakeGuard, LakeRifleman, LakePatrol, LakeTech };
	return Any[FMath::RandHelper(UE_ARRAY_COUNT(Any))];
}

void AZSGameMode_Lake::Populate()
{
	const FZSSealLayout& L = AZSSealMap::Layout();
	Lamps = GetWorld()->SpawnActor<AZSLakeLamps>();
	if (Lamps)
	{
		Lamps->Begin();
		Lamps->OnBroken = [this](const FVector& At)
		{
			// Glass breaking: whoever is near turns to look, and one or two come over.
			if (IsMissionOver()) { return; }
			ReportNoise(At, At, 1300.f, EZSRaidTeam::Seal, false);
			Cue(*FString::Printf(TEXT("ZS_BulbBreak_%d"), FMath::RandHelper(3)), 0.9f, &At, FMath::FRandRange(0.94f, 1.06f));
			DarkWordAt = GetWorld()->GetTimeSeconds() + 2.2;
		};
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty"))) { return; }
	auto Name = [](AZSRaidSoldier* S) { if (S) { S->CallSign = LOCTEXT("Guard", "Guard"); } };
	for (const FZSSealPost& P : L.Posts) { if (AZSRaidSoldier* S = SpawnFighter(P, false)) { Name(S); Garrison.Add(S); } }
	for (const FZSSealPatrol& R : L.Patrols)
	{
		const int32 From = FMath::RandRange(0, R.Points.Num() - 1);
		for (int32 m = 0; m < R.Men; ++m)
		{
			TArray<FVector> Route;
			for (int32 k = 0; k < R.Points.Num(); ++k) { Route.Add(R.Points[(k + From) % R.Points.Num()]); }
			FZSSealPost P;
			P.At = Route[0] + FVector(m * 150.0, m * 110.0, 40.0);
			P.Gun = TEXT("ak");
			if (AZSRaidSoldier* S = SpawnFighter(P, true)) { Name(S); S->SetGuardPost(S->GetFeetLocation(), 0.f); S->SetPatrol(Route); Garrison.Add(S); }
		}
	}
	// ---- The colonel: in one of five places ----
	const int32 Want = CVarLakeChief.GetValueOnGameThread();
	Chief = Want >= 0 ? Want % Houses : FMath::RandHelper(Houses);
	const FString Key = FString::Printf(TEXT("chief%d"), Chief);
	const FVector At = L.Point(*Key) + FVector(0.0, 0.0, 40.0);
	const float Yaw = L.PointYaw(*Key);
	Broker = SpawnSoldier(EZSRaidTeam::Hostile, At, Yaw, ZSCharacterCatalog::LakeLeader, TEXT("SF_AK"), LOCTEXT("Colonel", "The Colonel"), true, 1.3f);
	if (Broker) { Broker->SetGuardPost(Broker->GetFeetLocation(), Yaw); Broker->bHoldsPost = true; Broker->BaseHitChance = 0.45f; BrokerLastSpot = Broker->GetActorLocation(); }
	else { BrokerLastSpot = At; UE_LOG(LogZS, Error, TEXT("STILL WATER: the colonel could not be placed.")); }
	OutPoint = 1 + FMath::RandHelper(2);
	// The boat that waits for them, in the reeds.
	if (UStaticMesh* Boat = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Seal/Props/SM_lk_dinghy.SM_lk_dinghy"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		const FVector O = OutAt();
		if (AStaticMeshActor* B = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(O.X - 420.0, O.Y + 90.0, -14.0), FRotator(0.f, 25.f, 0.f)))
		{
			B->SetMobility(EComponentMobility::Movable);
			B->GetStaticMeshComponent()->SetStaticMesh(Boat);
		}
	}
	UE_LOG(LogZS, Log, TEXT("STILL WATER: %d men; the colonel is in %s; the boat is at out%d."), Garrison.Num(), HouseWord[Chief], OutPoint);
}

FVector AZSGameMode_Lake::OutAt() const { return AZSSealMap::Layout().Point(*FString::Printf(TEXT("out%d"), OutPoint)); }

// The whole team is in black here, from the helicopter to the boat: the marksman in the wetsuit, the gunner in the
// armored suit, the corpsman in the dry one. (Round 11: they stood at the lake in desert tan.)
FString AZSGameMode_Lake::MateWears(int32 i) const
{
	static const TCHAR* On[] = {
		TEXT("FACE=FACE_F/HEAD=HELM_BUMP:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_GAITER:BLACK/TOP=TOP_NIGHT_WET:BLACK/VEST=PC_NIGHT_SLIM:BLACK/PACK=-/BELT=BELT_SLICK:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_WET:BLACK/HANDS=HANDS_NIGHT_WET:BLACK/FEET=FEET_NIGHT_WET:BLACK"),
		TEXT("FACE=FACE_D/HEAD=HELM_HIGHCUT:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=NECK_HALF:BLACK/TOP=TOP_NIGHT_ARMOR:BLACK/VEST=PC_HEAVY:BLACK/PACK=-/BELT=BELT_WAR:BLACK/HOLSTER=HOL_DROP:BLACK/LEGS=LEGS_NIGHT_ARMOR:BLACK/HANDS=HANDS_NIGHT_ARMOR:BLACK/FEET=FEET_NIGHT_ARMOR:BLACK"),
		TEXT("FACE=FACE_C/HEAD=HELM_CARBON:BLACK/NVG=NVG_TWIN:BLACK/EARS=EARS_RAIL:BLACK/EYES=-/NECK=-/TOP=TOP_NIGHT_DRY:BLACK/VEST=PC_MARITIME:BLACK/PACK=PACK_NIGHT_DRY:BLACK/BELT=-/HOLSTER=HOL_MAGLIGHT:BLACK/LEGS=LEGS_NIGHT_DRY:BLACK/HANDS=HANDS_NIGHT_DRY:BLACK/FEET=FEET_NIGHT_DRY:BLACK") };
	return i >= 0 && i < UE_ARRAY_COUNT(On) ? FString(On[i]) : FString();
}

void AZSGameMode_Lake::SpawnSquad()
{
	const int32 Was = Squad.Num();
	Super::SpawnSquad();
	if (Was > 0) { return; }
	for (AZSRaidSoldier* S : Squad) { if (S) { S->bSuppressedGun = true; } }
}

void AZSGameMode_Lake::StartMission()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	SleepValley(false);
	AimedShootersHere = LakeHard() ? 3 : 2;
	bWeaponsTight = true;
	for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(true); } }
	GS->GuardsTotal = Garrison.Num();
	GS->StealthLight = 0.f;
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)); Me && Me->GetWeaponComponent()) { RoundsBefore = Me->GetWeaponComponent()->RoundsOut; }
	if (!AZSRaidTerrain::IsNightVision()) { AZSRaidTerrain::SetNightVision(true); }
	if (const APawn* Him = UGameplayStatics::GetPlayerPawn(this, 0); Him && Lamps) { Lamps->Spare = Him->GetActorLocation(); Lamps->SpareUntil = GetWorld()->GetTimeSeconds() + 40.0; }
	SetStep(EStep::Find);
	Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. Fifty men and one colonel. He changes his bed every night, so look before you knock. Nobody knows you are there. Keep it that way."));
}

void AZSGameMode_Lake::SetStep(EStep New)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Step = New;
	StepAt = GetWorld()->GetTimeSeconds();
	ConfirmHeld = 0.f;
	if (!GS) { return; }
	GS->ConfirmProgress = 0.f;
	if (New == EStep::Find) { const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0); PointOn(Me ? Me->GetActorLocation() : FVector::ZeroVector); }
	else if (New == EStep::Confirm)
	{
		GS->Phase = EZSRaidPhase::Confirm;
		GS->SideJobs.Reset();
		SetObjective(LOCTEXT("LakeSure", "Make sure it is him"), LOCTEXT("LakeSureL", "THE COLONEL"), HisBody + FVector(0.0, 0.0, 60.0));
	}
	else
	{
		GS->Phase = EZSRaidPhase::Exfil;
		GS->bConfirmed = true;
		GS->SideJobs.Reset();
		SetObjective(LOCTEXT("LakeOut", "Get back to the water"), LOCTEXT("LakeOutL", "THE BOAT"), OutAt() + FVector(0.0, 0.0, 120.0));
		CodeWord(TEXT("STILL WATER"), TEXT("the colonel is dead"));
		Radio(TEXT("ANCHOR"), bAlarm ? TEXT("Good copy, STILL WATER. They are all awake now. The boat is in the reeds. Move.") : TEXT("Good copy, STILL WATER. And not a light on. Walk out the way you came. The boat is in the reeds."));
	}
	UE_LOG(LogZS, Log, TEXT("STILL WATER: step %d at %.0f s."), int32(New), GS->MissionTime);
}

void AZSGameMode_Lake::PointOn(const FVector& From)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	double Best = 1.e18;
	Goal = -1;
	for (int32 i = 0; i < Houses; ++i)
	{
		const double D = FVector::DistSquared2D(House(i), From);
		if (!(Looked & (1 << i)) && D < Best) { Best = D; Goal = i; }
	}
	GS->SideJobs.Reset();
	for (int32 i = 0; i < Houses; ++i) { if (i != Goal && !(Looked & (1 << i))) { GS->SideJobs.Add({ House(i) + FVector(0.0, 0.0, 250.0), HouseName[i], true }); } }
	if (Lamps && Lamps->HasPower()) { GS->SideJobs.Add({ AZSSealMap::Layout().Point(TEXT("power")) + FVector(0.0, 0.0, 150.0), TEXT("POWER"), true }); }
	if (Goal >= 0) { SetObjective(LOCTEXT("LakeFind", "Find the colonel and kill him"), FText::FromString(HouseName[Goal]), House(Goal) + FVector(0.0, 0.0, 250.0), true); }
}

void AZSGameMode_Lake::TickSearch(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Broker || !Broker->IsFit() || !PC || !PC->PlayerCameraManager) { return; }
	const FVector P = Me->GetActorLocation(), Eye = PC->PlayerCameraManager->GetCameraLocation(), Him = Broker->GetChestLocation();
	if (!bSeenHim)
	{
		const double D = FVector::Dist(Eye, Him);
		if (D < (Me->GetWeaponComponent() && Me->GetWeaponComponent()->GetADSAlpha() > 0.6f ? 9000.0 : 4500.0) && ((Him - Eye).GetSafeNormal() | PC->PlayerCameraManager->GetCameraRotation().Vector()) > 0.94 && Clear(Eye, Him, Me, Broker))
		{
			InHouse += Dt;
			if (InHouse > 0.35f)
			{
				bSeenHim = true;
				GS->SideJobs.Reset();
				Radio(TEXT("MAKO"), TEXT("That is him. The long coat. That is the colonel."));
				UE_LOG(LogZS, Log, TEXT("STILL WATER: the colonel seen at %.0f m, %.0f s in."), D / 100.0, GS->MissionTime);
			}
			return;
		}
	}
	if (bSeenHim)
	{
		SetObjective(LOCTEXT("LakeKill", "Kill the colonel"), LOCTEXT("LakeSureL", "THE COLONEL"), Broker->GetActorLocation() + FVector(0.0, 0.0, 110.0), true);
		return;
	}
	// ---- In the right house, or looking into the wrong one ----
	int32 In = -1;
	for (int32 i = 0; i < Houses; ++i) { if (!(Looked & (1 << i)) && FVector::Dist2D(P, House(i)) < HouseReach(i)) { In = i; } }
	InHouse = In >= 0 ? InHouse + Dt : 0.f;
	if (In >= 0 && InHouse > 6.f && In != Chief)
	{
		Looked |= 1 << In;
		InHouse = 0.f;
		PointOn(P);
		Radio(TEXT("MAKO"), FString::Printf(TEXT("He is not in %s. Try %s."), HouseWord[In], HouseWord[FMath::Max(Goal, 0)]));
	}
}

// ---- Seen and heard -----------------------------------------------------------------------------------------------

float AZSGameMode_Lake::SightShare(const AZSRaidSoldier* Eyes, const AActor* Of) const
{
	if (Of != UGameplayStatics::GetPlayerPawn(this, 0)) { return bAlarm ? 1.f : Knows.Contains(Eyes) ? 0.5f : 0.f; }      // (his men keep out of sight by themselves; whoever has seen him sees them too, the others do not)
	// (The alarm wakes them, it does not light the lake: in the dark they still have to find him. At 0.85 he was seen, and hit, as by
	// day, out of a night in which he could see nobody, and no one who could be hurt ever got home from here. 1 Jan 2027.)
	if (bAlarm) { return FMath::Lerp(0.45f, 1.6f, Light); }
	FString A, B;
	CVarLakeSight.GetValueOnGameThread().Split(TEXT(":"), &A, &B);
	return FMath::Lerp(FCString::Atof(*A), FCString::Atof(*B), Light);
}

float AZSGameMode_Lake::QuietShotHeardAt() const
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const AZSWeaponBase* W = Me && Me->GetWeaponComponent() ? Me->GetWeaponComponent()->GetCurrentWeapon() : nullptr;
	return W && (W->ItemId == TEXT("SF_SMG") || W->ItemId == TEXT("SF_BLK")) ? 750.f : 1150.f;      // (slow, heavy rounds do not crack)
}

void AZSGameMode_Lake::ReportContact(AZSRaidSoldier* Spotter, AActor* Enemy, const FVector& Where)
{
	if (!Spotter || Spotter->Team != EZSRaidTeam::Hostile || bAlarm) { Super::ReportContact(Spotter, Enemy, Where); return; }
	// He has seen something. He has to understand it, and then tell somebody.
	Knows.FindOrAdd(Spotter);
	Spotter->SetHoldFire(true);
	Doubt.Add(Spotter, GetWorld()->GetTimeSeconds() + (FVector::Dist(Where, Spotter->GetActorLocation()) < 700.0 ? 0.7 : 1.9));
	// (Only if he lives to say it: one dropped with a round through the head shouted as it hit him, and all within nine metres
	// looked round, so that no kill was ever a quiet one. 1 Jan 2027.)
	TWeakObjectPtr<AZSRaidSoldier> Him = Spotter;
	TWeakObjectPtr<AActor> Seen = Enemy;
	FTimerHandle Soon;
	GetWorldTimerManager().SetTimer(Soon, FTimerDelegate::CreateWeakLambda(this, [this, Him, Seen, Where]()
	{
		if (!Him.IsValid() || !Him->IsFit() || bAlarm) { return; }
		EnemySays(Him.Get(), TEXT("There! In the dark!"), 60.f);
		const FVector At = Him->GetActorLocation();
		for (AZSRaidSoldier* S : Garrison) { if (S && S != Him.Get() && S->IsFit() && FVector::Dist(S->GetActorLocation(), At) < 900.0) { S->HearNoise(Where, false); } }
		UE_LOG(LogZS, Log, TEXT("STILL WATER: seen by %s at %.0f m, light %.2f%s."), *Him->GetName(), FVector::Dist(Where, At) / 100.0, Light, Seen.Get() == UGameplayStatics::GetPlayerPawn(this, 0) ? TEXT("") : TEXT(" (one of his men)"));
	}), 0.35f, false);
}

void AZSGameMode_Lake::NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer)
{
	Super::NotifySoldierDied(Soldier, Killer);
	if (!Soldier || Soldier->Team != EZSRaidTeam::Hostile) { return; }
	if (!bAlarm) { Fallen.Add({ Soldier->GetActorLocation() }); }
	Knows.Remove(Soldier);
	Doubt.Remove(Soldier);
	if (Soldier == Broker && Step == EStep::Find)
	{
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->bBrokerDown = true; }
		HisBody = BrokerLastSpot = Soldier->GetActorLocation();
		bQuietKill = !bAlarm;
		SetStep(EStep::Confirm);
	}
}

void AZSGameMode_Lake::TickStealth(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation();
	// ---- What falls on him, and what he lets be heard ----
	const float L = Lamps ? Lamps->LightAt(P + FVector(0.0, 0.0, 30.0), Me) : 0.f;
	Light = FMath::FInterpTo(Light, Me->IsFlashlightOn() ? 1.f : L, Dt, 6.f);
	const float Speed = Me->GetVelocity().Size2D();
	const float Step2 = Me->bIsCrouched ? 0.f : Speed > 480.f ? 0.75f : Speed > 250.f ? 0.3f : 0.f;
	Noise = FMath::Max(FMath::FInterpConstantTo(Noise, 0.f, Dt, 0.7f), Step2);
	const int32 Out = Me->GetWeaponComponent() ? Me->GetWeaponComponent()->RoundsOut : 0;
	if (Out != RoundsBefore) { Noise = 1.f; }
	GS->StealthLight = Light;
	GS->StealthNoise = Noise;
	if (bAlarm) { GS->StealthKnown = 1.f; return; }
	// (The light decides this mission, and only the briefing said so.)
	if (Step == EStep::Find && Lamps && Lamps->HasPower() && !IsMissionOver())
	{
		if (!bPowerWord && Now - StepAt > 13.0) { bPowerWord = true; LastLightWord = Now; Radio(TEXT("MAKO"), TEXT("It is lit up like a ball game. Cut the power, and the dark is ours.")); }
		InLight = Light > 0.6f ? InLight + Dt : 0.f;
		if (InLight > 1.2f && Now - LastLightWord > 40.0)
		{
			LastLightWord = Now;
			Radio(TEXT("MAKO"), FMath::RandBool() ? TEXT("You are standing in the light. Get out of it.") : TEXT("Too bright here. Shoot the lamp, or go round it."));
		}
	}
	StepNoiseIn -= Dt;
	if (Step2 > 0.f && StepNoiseIn <= 0.f) { StepNoiseIn = 0.45f; ReportNoise(P, P, Step2 > 0.5f ? 1000.f : 380.f, EZSRaidTeam::Seal, false); }
	// ---- Anybody who has seen him, and how near he is to having said so ----
	float Most = 0.f;
	AZSRaidSoldier* Who = nullptr;
	for (AZSRaidSoldier* S : Garrison)
	{
		if (!S || !S->IsFit()) { continue; }
		float* K = Knows.Find(S);
		if (S->GetState() == EZSRaidState::Combat) { K = K ? K : &Knows.Add(S); *K += Dt; }
		else if (K) { *K -= Dt * 0.5f; if (*K <= 0.f) { Knows.Remove(S); K = nullptr; } }
		if (K && *K > Most) { Most = *K; Who = S; }
	}
	if (Broker && Broker->IsFit() && Broker->GetState() == EZSRaidState::Combat) { float& K = Knows.FindOrAdd(Broker); K += Dt; if (K > Most) { Most = K; Who = Broker; } }
	for (auto It = Doubt.CreateIterator(); It; ++It) { if (!It.Key().IsValid() || Now > It.Value()) { if (It.Key().IsValid()) { It.Key()->SetHoldFire(false); } It.RemoveCurrent(); } }
	const float Needs = CVarLakeCall.GetValueOnGameThread() * (LakeHard() ? 1.f : 1.5f);
	GS->StealthKnown = FMath::Clamp(Most / Needs, 0.f, 1.f);
	GS->StealthCaller = Most > 0.f ? Who : nullptr;
	if (Most > 0.f && !bWasKnown && Now - LastSpotWord > 6.0) { LastSpotWord = Now; Callout(NearestOfSquad(P), TEXT("He sees us. Drop him before he calls it in."), 3); }
	if (Most <= 0.f && bWasKnown) { ++Stopped; Callout(NearestOfSquad(P), TEXT("He never got the word out."), 2); }
	bWasKnown = Most > 0.f;
	// His men do not stand and watch it happen: whoever has a line on the one who saw them takes it.
	if (Who && Most > 1.1f && Now > NextSnap)
	{
		NextSnap = Now + 0.55;
		for (AZSRaidSoldier* S : Squad)
		{
			if (S && S->IsFit() && FVector::Dist(S->GetActorLocation(), Who->GetActorLocation()) < 6000.0 && Clear(S->GetEyeLocation(), Who->GetChestLocation(), S, Who) && FMath::FRand() < 0.5f) { S->ShootNow(Who); break; }
		}
	}
	// (A rifle with nothing on its muzzle in the middle of the night: nobody needs telling.)
	if (ShotHeardAt < 0.0) { for (const AZSRaidSoldier* S : Garrison) { if (S && S->GetShotsFired() > 0) { ShotHeardAt = Now; break; } } }
	if (Most >= Needs || (ShotHeardAt > 0.0 && Now - ShotHeardAt > 3.0)) { RaiseAlarm(Who ? Who->GetActorLocation() : P, Who && Who->bLookout); return; }
	// ---- The dead are found ----
	if (Now > NextBodyCheck)
	{
		NextBodyCheck = Now + 0.3;
		for (FFallen& F : Fallen)
		{
			if (F.bFound) { continue; }
			const float Far = FMath::Lerp(900.f, 2600.f, Lamps ? Lamps->LightAt(F.At) : 0.f);
			for (AZSRaidSoldier* S : Garrison)
			{
				if (!S || !S->IsFit() || S->IsRiding()) { continue; }
				const FVector To = F.At - S->GetEyeLocation();
				if (To.SizeSquared() > FMath::Square(Far) || (To.GetSafeNormal2D() | S->GetActorForwardVector()) < 0.35 || !Clear(S->GetEyeLocation(), F.At, S)) { continue; }
				F.bFound = true;
				++Found;
				S->AlertTo(F.At, nullptr);
				if (!Knows.Contains(S)) { Knows.Add(S, -FindersPause); }      // (he has a dead man before him and nobody to point at: he goes and looks before he calls)
				EnemySays(S, TEXT("Hey! Here is a dead man!"), 50.f);
				Callout(NearestOfSquad(P), TEXT("They found one. Stop him, or we have company."), 3);
				UE_LOG(LogZS, Log, TEXT("STILL WATER: a body found."));
				break;
			}
		}
	}
	// ---- The word on the screen ----
	int32 Turned = 0;
	for (const AZSRaidSoldier* S : Garrison) { Turned += S && S->IsFit() && (S->GetState() == EZSRaidState::Investigate || S->GetNotice() > 0.35f) ? 1 : 0; }
	GS->AlarmStage = Most > 0.f ? 2 : Turned > 0 ? 1 : 0;
	// (What they say to themselves: it is how he learns that he was heard.)
	if (Now > NextMutter)
	{
		NextMutter = Now + 1.0;
		for (AZSRaidSoldier* S : Garrison)
		{
			if (!S || !S->IsFit()) { continue; }
			const bool bLooks = S->GetState() == EZSRaidState::Investigate;
			if (bLooks && !Looking.Contains(S))
			{
				Looking.Add(S);
				static const TCHAR* const Hears[] = { TEXT("What was that?"), TEXT("Who is there?"), TEXT("I heard something."), TEXT("I will go and look.") };
				EnemySays(S, DarkWordAt > 0.0 && Now < DarkWordAt + 6.0 ? TEXT("Who put the light out?") : Hears[FMath::RandHelper(4)], 30.f);
			}
			else if (!bLooks && Looking.Remove(S) > 0 && S->GetNotice() < 0.3f && Most <= 0.f) { EnemySays(S, FMath::RandBool() ? TEXT("It was nothing.") : TEXT("Must have been the wind."), 30.f); }
		}
	}
	if (Turned > 0 && Now - LastLookWord > 28.0) { LastLookWord = Now; Callout(NearestOfSquad(P), FMath::RandBool() ? TEXT("They heard something. Hold up.") : TEXT("One of them is coming to look. Stay low."), 2); }
}

void AZSGameMode_Lake::TickAlarm(AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bAlarm) { return; }
	if (!bAlarmTold)
	{
		bAlarmTold = true;
		bWeaponsTight = false;
		for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(false); S->SetPrize(nullptr, 0.f); } }
		for (AZSRaidSoldier* S : Garrison) { if (S) { S->SetHoldFire(false); } }
		Marks.Reset();
		Going.Reset();
		GS->StealthMarks.Reset();
		GS->AlarmStage = 2;
		NextWaveAt = Now + 22.0;
		if (Lamps) { Lamps->SetAlarm(Me); }
		Radio(TEXT("MAKO"), TEXT("That is the alarm. Weapons free. Everybody in this place is coming."));
	}
	if (!bAlarmPassed && Now - AlarmTime > AlarmDelay)
	{
		bAlarmPassed = true;
		GS->bAlarm = true;
		GS->AlarmTime = Now;
		GS->AlarmStage = 3;
		if (GS->Tally.AlarmAt < 0.f) { GS->Tally.AlarmAt = GS->MissionTime; }
		for (AZSRaidSoldier* S : Garrison) { if (S) { S->StandTo(AlarmWhere, true); } }
		ReportNoise(AlarmWhere, AlarmWhere, 20000.f, EZSRaidTeam::Hostile, true);
	}
	if (NextWaveAt > 0.0 && Now > NextWaveAt && Waves < (LakeHard() ? 4 : 3))
	{
		// (He stands at the gate they come through: nobody appears out of the air before his eyes. They come when he has gone.)
		if (SendWave(0, Me->GetActorLocation()) == 0) { NextWaveAt = Now + 6.0; return; }
		++Waves;
		NextWaveAt = Now + FMath::FRandRange(45.0, 60.0);
		Radio(TEXT("ANCHOR"), Waves == 1 ? TEXT("Trucks on the forest road, coming to the north gate. That is their relief.") : TEXT("More of them at the north gate."));
	}
}

// ---- Together -----------------------------------------------------------------------------------------------------

bool AZSGameMode_Lake::TakeMark()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AZSPlayerCharacter* Me = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	if (!GS || !Me || !PC->PlayerCameraManager || bAlarm) { return false; }
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(), Dir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	AZSRaidSoldier* Best = nullptr;
	double Most = FMath::Cos(FMath::DegreesToRadians(3.2));
	TArray<AZSRaidSoldier*> All(Garrison);
	All.Add(Broker);
	for (AZSRaidSoldier* S : All)
	{
		if (!S || !S->IsFit()) { continue; }
		const FVector To = S->GetChestLocation() - Eye;
		const double C = To.GetSafeNormal() | Dir;
		if (C > Most && To.SizeSquared() < FMath::Square(14000.0) && (Clear(Eye, S->GetChestLocation(), Me, S) || Clear(Eye, S->GetEyeLocation() + FVector(0.0, 0.0, 6.0), Me, S))) { Most = C; Best = S; }
	}
	if (!Best) { return false; }
	const int32 Had = Marks.IndexOfByPredicate([Best](const FMark& M) { return M.Man.Get() == Best; });
	if (Had != INDEX_NONE) { Marks.RemoveAt(Had); }
	else
	{
		int32 Up = 0;
		for (const AZSRaidSoldier* S : Squad) { Up += S && S->IsFit() ? 1 : 0; }
		if (Marks.Num() >= Up) { Callout(NearestOfSquad(Me->GetActorLocation()), TEXT("That is one each. Shoot when you like."), 2); return true; }
		FMark M;
		M.Man = Best;
		Marks.Add(M);
		if (Marks.Num() == 1) { Callout(NearestOfSquad(Me->GetActorLocation()), TEXT("On him. We shoot when you shoot."), 2); }
	}
	NextAssign = 0.0;
	return true;
}

bool AZSGameMode_Lake::BotMark(FVector& Out) const
{
	if (bAlarm || !bBotGo || !BotPrey.IsValid() || !BotPrey->IsFit()) { return false; }
	Out = BotPrey->GetEyeLocation();
	return true;
}

void AZSGameMode_Lake::TickBotPlan(AZSPlayerCharacter* Me)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < BotPlanNext) { return; }
	BotPlanNext = Now + 0.2;
	const FVector Eye = Me->GetPawnViewLocation();
	auto Sees = [&](const AZSRaidSoldier* S) { return Clear(Eye, S->GetChestLocation(), Me, S) || Clear(Eye, S->GetEyeLocation(), Me, S); };
	if (AZSRaidSoldier* P = BotPrey.Get())
	{
		if (Sees(P)) { BotPreySeen = Now; }
		if (P->IsFit() && Now - BotPreySeen < 2.0 && Now - BotPreyAt < 16.0)
		{
			bool bAll = true;
			for (const FMark& M : Marks) { bAll &= M.bReady; }
			bBotGo |= bAll && Now - BotPreyAt > 0.8 || Knows.Num() > 0 || Now - BotPreyAt > 7.0;
			return;
		}
		if (P->IsFit()) { BotPassed.Add(P, Now + 10.0); }
		BotPrey = nullptr;
	}
	bBotGo = false;
	Marks.Reset();
	TArray<AZSRaidSoldier*> All(Garrison), Near;
	All.Add(Broker);
	for (AZSRaidSoldier* S : All)
	{
		const double* Till = S ? BotPassed.Find(S) : nullptr;
		if (!S || !S->IsFit() || FVector::Dist(S->GetActorLocation(), Eye) > 4500.0 || (Till && Now < *Till && !Knows.Contains(S)) || !Sees(S)) { continue; }
		Near.Add(S);
	}
	Near.Sort([&](const AZSRaidSoldier& A, const AZSRaidSoldier& B)
	{
		const bool KA = Knows.Contains(const_cast<AZSRaidSoldier*>(&A)), KB = Knows.Contains(const_cast<AZSRaidSoldier*>(&B));
		return KA != KB ? KA : FVector::DistSquared(A.GetActorLocation(), Eye) < FVector::DistSquared(B.GetActorLocation(), Eye);
	});
	int32 Up = 0;
	for (const AZSRaidSoldier* S : Squad) { Up += S && S->IsFit() ? 1 : 0; }
	for (AZSRaidSoldier* P : Near)
	{
		// (Everybody who would see him fall.)
		TArray<AZSRaidSoldier*> With;
		for (AZSRaidSoldier* S : All) { if (S && S != P && S->IsFit() && FVector::Dist(S->GetActorLocation(), P->GetActorLocation()) < 1500.0 && Clear(S->GetEyeLocation(), P->GetChestLocation(), S, P)) { With.Add(S); } }
		if (With.Num() > Up && !Knows.Contains(P) && FVector::Dist(P->GetActorLocation(), Eye) > 900.0) { continue; }
		BotPrey = P;
		BotPreyAt = BotPreySeen = Now;
		for (int32 i = 0; i < With.Num() && i < Up; ++i) { FMark M; M.Man = With[i]; Marks.Add(M); }
		NextAssign = 0.0;
		UE_LOG(LogZS, Log, TEXT("STILL WATER: the test player picks one at %.0f m, %d for the team."), FVector::Dist(P->GetActorLocation(), Eye) / 100.0, Marks.Num());
		return;
	}
}

void AZSGameMode_Lake::TakeThem()
{
	const double Now = GetWorld()->GetTimeSeconds();
	double In = 0.06;
	for (const FMark& M : Marks) { if (M.bReady && M.By.IsValid()) { Going.Emplace(Now + In, M); In += FMath::FRandRange(0.07, 0.16); } }
	Marks.RemoveAll([](const FMark& M) { return M.bReady; });
}

void AZSGameMode_Lake::TickMarks(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerController* PC = Cast<AZSPlayerController>(Me->GetController());
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Out = Me->GetWeaponComponent() ? Me->GetWeaponComponent()->RoundsOut : 0;
	const bool bShot = Out != RoundsBefore;
	RoundsBefore = Out;
	if (bAlarm) { return; }
	// T: a tap puts a mark on the man he looks at (or takes it off), held it is the word to shoot.
	if (PC && !PC->IsMenuOpen())
	{
		const FKey MarkKey = UZSInputSet::KeyOf(TEXT("Mark"));
		if (PC->WasInputKeyJustPressed(MarkKey)) { MarkDown = Now; }
		else if (MarkDown > 0.0 && PC->IsInputKeyDown(MarkKey) && Now - MarkDown > 0.4) { MarkDown = -1.0; TakeThem(); }
		else if (MarkDown > 0.0 && !PC->IsInputKeyDown(MarkKey)) { MarkDown = -1.0; TakeMark(); }
	}
	if (BotMode == 2) { TickBotPlan(Me); }
	Marks.RemoveAll([](const FMark& M) { return !M.Man.IsValid() || !M.Man->IsFit(); });
	if (bShot && Marks.Num() > 0) { TakeThem(); }
	for (int32 i = Going.Num() - 1; i >= 0; --i)
	{
		if (Now < Going[i].Key) { continue; }
		const FMark M = Going[i].Value;
		Going.RemoveAt(i);
		if (M.By.IsValid() && M.Man.IsValid() && M.Man->IsFit() && M.By->ShootNow(M.Man.Get())) { ++Together; }
	}
	// ---- Which of them has whom: each the one he has a line to, and no two the same ----
	if (Now > NextAssign)
	{
		NextAssign = Now + 0.3;
		TSet<AZSRaidSoldier*> Busy;
		int32 Without = 0;
		for (FMark& M : Marks)
		{
			AZSRaidSoldier* Man = M.Man.Get();
			auto Has = [&](AZSRaidSoldier* S) { return S && S->IsFit() && !Busy.Contains(S) && FVector::Dist(S->GetActorLocation(), Man->GetActorLocation()) < 12000.0 && Clear(S->GetEyeLocation(), Man->GetChestLocation(), S, Man); };
			AZSRaidSoldier* By = Has(M.By.Get()) ? M.By.Get() : nullptr;
			if (!By) { for (AZSRaidSoldier* S : Squad) { if (Has(S)) { By = S; break; } } }
			M.By = By;
			M.bReady = By != nullptr;
			if (By) { Busy.Add(By); By->SetPrize(Man, 6000.f); }
			Without += By ? 0 : 1;
		}
		for (AZSRaidSoldier* S : Squad) { if (S && !Busy.Contains(S)) { S->SetPrize(nullptr, 0.f); } }
		if (Without > 0 && Now - LastNoShotWord > 14.0) { LastNoShotWord = Now; Callout(NearestOfSquad(Me->GetActorLocation()), TEXT("No shot from here. Move us up."), 1); }
	}
	GS->StealthMarks.Reset();
	for (const FMark& M : Marks) { GS->StealthMarks.Add({ M.Man.Get(), M.bReady }); }
}

// ---- The mission --------------------------------------------------------------------------------------------------

void AZSGameMode_Lake::TickOps(float Dt, AZSPlayerCharacter* Me)
{
	{
		const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
		const FVector Ear = Cam ? Cam->GetCameraLocation() : FVector::ZeroVector, Siren = AZSSealMap::Layout().Point(TEXT("where2")) + FVector(0.0, 0.0, 900.0), Hut = AZSSealMap::Layout().Point(TEXT("power")) + FVector(0.0, 0.0, 120.0);
		Backdrop(TEXT("ZS_LakeNightLoop"), 0.55f);
		Backdrop(TEXT("ZS_LakeWaterLoop"), 0.75f * FMath::Clamp(1.f - float(Ear.X + 9200.0) / 4200.f, 0.f, 1.f));
		Backdrop(TEXT("ZS_GeneratorLoop"), Lamps && Lamps->HasPower() ? 0.55f : 0.f, &Hut, 350.f, 3600.f);
		Backdrop(TEXT("ZS_SirenLoop"), bAlarm && Lamps && Lamps->HasPower() && GetWorld()->GetTimeSeconds() - GetGameState<AZSGameState_Raid>()->AlarmTime < 45.0 ? 0.8f : 0.f, &Siren, 1500.f, 24000.f);
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector P = Me->GetActorLocation();
	int32 Down = 0;
	for (const AZSRaidSoldier* S : Garrison) { Down += IsValid(S) && S->IsFit() ? 0 : 1; }
	GS->GuardsDown = Down;
	TickStealth(Dt, Me);
	TickMarks(Dt, Me);
	TickAlarm(Me);
	if (IsMissionOver()) { return; }
	if (Broker && Broker->IsFit()) { BrokerLastSpot = Broker->GetActorLocation(); }
	// ---- The power ----
	const FVector Box = AZSSealMap::Layout().Point(TEXT("power"));
	const bool bAtBox = Lamps && Lamps->HasPower() && FVector::Dist2D(P, Box) < 260.0;
	if (bAtBox)
	{
		const bool bKey = BotMode == 2 || PC && (PC->IsInputKeyDown(UZSInputSet::KeyOf(TEXT("Use"))) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left));
		PowerHeld = bKey ? PowerHeld + Dt : 0.f;
		GS->ConfirmProgress = FMath::Clamp(PowerHeld / 2.5f, 0.f, 1.f);
		GS->bProgressAsk = true;
		GS->ProgressLabel = bKey ? FString(TEXT("CUTTING THE POWER")) : FString::Printf(TEXT("HOLD %s TO CUT THE POWER"), AZSHUD::PadInHand(PC) ? TEXT("X") : *UZSInputSet::KeyWord(TEXT("Use")));
		if (PowerHeld >= 2.5f)
		{
			Lamps->SetPower(false);
			GS->ConfirmProgress = 0.f;
			GS->ProgressLabel.Empty();
			GS->bProgressAsk = false;
			if (Step == EStep::Find && !bSeenHim) { PointOn(P); }
			Radio(TEXT("MAKO"), TEXT("Lights out. Somebody will come and see why. Do not be here."));
			ReportNoise(Box, Box, 3200.f, EZSRaidTeam::Seal, false);
			UE_LOG(LogZS, Log, TEXT("STILL WATER: the power is cut, %.0f s in."), GS->MissionTime);
		}
	}
	else if (GS->bProgressAsk) { PowerHeld = 0.f; GS->bProgressAsk = false; GS->ConfirmProgress = 0.f; GS->ProgressLabel.Empty(); }
	if (Step == EStep::Find) { TickSearch(Dt, Me); }
	else if (Step == EStep::Confirm) { if (!bAtBox && Hold(Dt, FVector::Dist2D(P, HisBody) < 320.0 && FMath::Abs(P.Z - HisBody.Z) < 260.0, 1.6f, TEXT("MAKING SURE"))) { SetStep(EStep::Out); } }
	else if (!bAtBox && Hold(Dt, FVector::Dist2D(P, OutAt()) < 650.0, 2.5f, TEXT("INTO THE WATER")))
	{
		Radio(TEXT("ANCHOR"), bAlarm ? TEXT("Kestrel is in the water. Let them shoot at the lake.") : TEXT("Kestrel is in the water. They will find out at breakfast."));
		Finish(true, bAlarm ? LOCTEXT("LakeWon", "The colonel is dead, and the lake has closed over you.") : LOCTEXT("LakeWonQ", "The colonel is dead, and nobody knows that you were there."));
	}
}

FText AZSGameMode_Lake::DeathReason() const { return bAlarm ? LOCTEXT("LakeDead", "Fifty of them, and all of them awake.") : LOCTEXT("LakeDeadQ", "One of them saw you first."); }

void AZSGameMode_Lake::WorkOutPay(bool bWon)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Pay.Reset();
	if (!GS) { return; }
	const FString None = TEXT("NONE");
	GS->OpsFacts.Reset();
	GS->OpsFacts.Add({ TEXT("THE COLONEL"), GS->bBrokerDown ? FString::Printf(TEXT("DEAD, AT THE %s"), HouseName[Chief]) : FString(TEXT("STILL ALIVE")), GS->bBrokerDown });
	GS->OpsFacts.Add({ TEXT("THE ALARM"), bAlarm ? TEXT("RAISED") : TEXT("NEVER RAISED"), !bAlarm });
	GS->OpsFacts.Add({ TEXT("MEN WHO SAW YOU AND NEVER TOLD"), Stopped > 0 ? FString::FromInt(Stopped) : None, true });
	GS->OpsFacts.Add({ TEXT("BODIES FOUND"), Found > 0 ? FString::FromInt(Found) : None, Found == 0 });
	UE_LOG(LogZS, Log, TEXT("STILL WATER: alarm %d, stopped %d, bodies found %d, shot together %d, lamps out %d, power %d, waves %d."), bAlarm ? 1 : 0, Stopped, Found, Together, Lamps ? Lamps->CountBroken() : 0, Lamps && Lamps->HasPower() ? 1 : 0, Waves);
	if (!bWon) { return; }
	Pay.Emplace(TEXT("THE COLONEL"), 7000);
	if (!bAlarm) { Pay.Emplace(TEXT("NO ALARM"), 4000); }
	else if (bQuietKill) { Pay.Emplace(TEXT("A QUIET KILL"), 1500); }
	if (Found == 0 && !bAlarm) { Pay.Emplace(TEXT("NOBODY FOUND"), 1000); }
	if (GS->SquadUp >= GS->SquadTotal) { Pay.Emplace(TEXT("EVERYONE HOME"), 2000); }
	if (LakeHard()) { Pay.Emplace(TEXT("HARDCORE"), 2000); }
	if (UZSGameUserSettings::bCombatLoadNow) { Pay.Emplace(TEXT("COMBAT LOAD"), 1000); }
}

FString AZSGameMode_Lake::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || GS->Phase != EZSRaidPhase::Success) { return TEXT("The dark was yours. Use more of it."); }
	return bAlarm ? TEXT("Not quiet. But done.") : TEXT("Nobody heard a thing. I am not sure I did.");
}

FVector AZSGameMode_Lake::BotGoal() const
{
	// (The test player is told which house: it looks for him in the order anybody would, nearest first. The lamps go out before all else, if nobody
	// knows yet that he is there: whoever reads the briefing does that.)
	if (Step == EStep::Find && !bAlarm && !bSeenHim && Lamps && Lamps->HasPower() && GetGameState<AZSGameState_Raid>()->MissionTime < 240.f) { return AZSSealMap::Layout().Point(TEXT("power")); }
	return Step == EStep::Confirm ? HisBody : bSeenHim && Broker ? Broker->GetActorLocation() : Goal == Chief || Goal < 0 ? AZSSealMap::Layout().Point(*FString::Printf(TEXT("chief%d"), Chief)) : House(Goal);
}

FVector AZSGameMode_Lake::BotExfilGoal() const { return OutAt(); }

bool AZSGameMode_Lake::BotLeaves(const AZSRaidSoldier* S, float D) const
{
	// (Nobody until the alarm, except a man he would bump into: whom he shoots, and when, is TickBotPlan's.)
	return !bAlarm && S && D > 260.f;
}

bool AZSGameMode_Lake::DevExtra(const FString& What, float A)
{
#if !UE_BUILD_SHIPPING
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (What == TEXT("light")) { UE_LOG(LogZS, Log, TEXT("STILL WATER: light on him %.2f, noise %.2f, %d who know, alarm %d."), Light, Noise, Knows.Num(), bAlarm ? 1 : 0); return true; }
	if (What == TEXT("power") && Lamps) { Lamps->SetPower(A > 0.f); return true; }
	if (What == TEXT("box") && Me)
	{
		// At the power box, his eyes on it.
		const FVector Box = AZSSealMap::Layout().Point(TEXT("power"));
		const float Yaw = AZSSealMap::Layout().PointYaw(TEXT("power"));
		Me->TeleportTo(Box + FRotator(0.f, Yaw, 0.f).Vector() * 150.0 + FVector(0.0, 0.0, 100.0), FRotator(0.f, Yaw + 180.f, 0.f), false, true);
		if (AController* C = Me->GetController()) { C->SetControlRotation(FRotator(-5.f, Yaw + 180.f, 0.f)); }
		return true;
	}
	if (What == TEXT("alarm") && Me) { RaiseAlarm(Me->GetActorLocation()); return true; }
	if (What == TEXT("mark")) { if (A > 0.f) { TakeThem(); } else { UE_LOG(LogZS, Log, TEXT("STILL WATER: mark %d, %d marked."), TakeMark() ? 1 : 0, Marks.Num()); } return true; }
	if (What == TEXT("lamp") && Lamps && Me)
	{
		// Look at the Ath lamp.
		if (AController* C = Me->GetController()) { C->SetControlRotation((Lamps->Where(int32(A)) - Me->GetPawnViewLocation()).Rotation()); }
		return true;
	}
	if (What == TEXT("colonel") && Broker && Me)
	{
		if (A >= 1.f) { Broker->TakeDamage(5000.f, FDamageEvent(), Me->GetController(), Me); return true; }
		const FVector Fwd = Broker->GetActorForwardVector();
		Me->TeleportTo(Broker->GetActorLocation() + Fwd * 260.0 + FVector(0.0, 0.0, 12.0), (-Fwd).Rotation(), false, true);
		if (AController* C = Me->GetController()) { C->SetControlRotation((-Fwd).Rotation()); }
		return true;
	}
	if (What == TEXT("guard") && Me)
	{
		// Behind the Ath man of the garrison, an arm's length away.
		TArray<AZSRaidSoldier*> Fit;
		for (AZSRaidSoldier* S : Garrison) { if (S && S->IsFit()) { Fit.Add(S); } }
		if (Fit.Num() == 0) { return true; }
		AZSRaidSoldier* S = Fit[FMath::Abs(int32(A)) % Fit.Num()];
		const FVector Fwd = S->GetActorForwardVector();
		Me->TeleportTo(S->GetActorLocation() - Fwd * 110.0 + FVector(0.0, 0.0, 6.0), Fwd.Rotation(), false, true);
		if (AController* C = Me->GetController()) { C->SetControlRotation(Fwd.Rotation()); }
		return true;
	}
#endif
	return Super::DevExtra(What, A);
}

#undef LOCTEXT_NAMESPACE
