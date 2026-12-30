#include "Seal/ZSGameMode_Seal.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealMenus.h"
#include "Seal/ZSSealHelo.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidGunFX.h"
#include "Core/ZSCharacterCatalog.h"
#include "Engine/SkeletalMesh.h"
#include "Raid/ZSRaidCivilian.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Combat/ZSHealthComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Components/BrushComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSSeal"

static TAutoConsoleVariable<float> CVarSealMen(TEXT("zs.Seal.Men"), 0.95f, TEXT("SEAL raid: the share of the posts that need not be held that have a man at them tonight (others are empty: never quite the same raid twice)."));
static TAutoConsoleVariable<float> CVarSealToughness(TEXT("zs.Seal.Toughness"), 1.f, TEXT("SEAL raid: the fighters' health, times the garrison's (zs.Raid.EnemyHealth)."));
static TAutoConsoleVariable<float> CVarSealAim(TEXT("zs.Seal.Aim"), 0.46f, TEXT("SEAL raid: the chance that a fighter's aimed shot at 15 m is on target."));
static TAutoConsoleVariable<float> CVarSealShot(TEXT("zs.Seal.Shot"), 34.f, TEXT("SEAL raid: what one of their rounds does to you (100 is all you have)."));
static TAutoConsoleVariable<int32> CVarSealAimed(TEXT("zs.Seal.AimedShooters"), 5, TEXT("SEAL raid: how many of them at once shoot to hit any one man."));
static TAutoConsoleVariable<float> CVarSealRegenDelay(TEXT("zs.Seal.RegenDelay"), 10.f, TEXT("SEAL raid: seconds out of the fire before your health starts to come back."));
static TAutoConsoleVariable<float> CVarSealRegenRate(TEXT("zs.Seal.RegenRate"), 5.f, TEXT("SEAL raid: health a second once it does."));
static TAutoConsoleVariable<float> CVarSealHeloEta(TEXT("zs.Seal.HeloEta"), 85.f, TEXT("SEAL raid: seconds from calling the helicopter to its wheels touching."));

namespace
{
	const TCHAR* GIntelNames[] = { TEXT("PHONE"), TEXT("HARD DRIVE"), TEXT("ROUTE MAPS") };
	float FlatDist(const FVector& A, const FVector& B) { return float(FVector::Dist2D(A, B)); }
}

AZSGameMode_Seal::AZSGameMode_Seal()
{
}

void AZSGameMode_Seal::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// (As 1947 does: the sandbox mode's own setup, not the desert raid's, then this raid's own ground.)
	AZSGameMode_Sandbox::InitGame(MapName, Options, ErrorMessage);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AZSRaidTerrain::SetWarTheatre(false);
	AZSRaidTerrain::SetSealTheatre(true);
	ZSRaidGunFX::StartEffects(this);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Terrain = World->SpawnActor<AZSRaidTerrain>(AZSRaidTerrain::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Terrain)
	{
		Terrain->Build();   // (the light)
	}
	Map = World->SpawnActor<AZSSealMap>(AZSSealMap::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Map)
	{
		Map->Build();
	}
	// The mud houses' steps climb 20 cm in 27: over two cells of the walking map that is more than its usual step, and it left
	// every stair out. (Put back in EndPlay: the default is every map's.)
	{
		ARecastNavMesh* Def = GetMutableDefault<ARecastNavMesh>();
		WasStep = Def->GetAgentMaxStepHeight(ENavigationDataResolution::Default);
		Def->SetAgentMaxStepHeight(ENavigationDataResolution::Default, 50.f);
		// (And two cells off a wall, not three: a house door is 1.16 m wide.)
		WasRadius = Def->AgentRadius;
		Def->AgentRadius = 34.f;
		for (TActorIterator<ARecastNavMesh> It(World); It; ++It) { It->SetAgentMaxStepHeight(ENavigationDataResolution::Default, 50.f); It->AgentRadius = 34.f; }
	}
	// The level's NavMesh box, over the valley floor.
	const FBox Want = AZSSealMap::PlayArea();
	for (TActorIterator<ANavMeshBoundsVolume> V(World); V; ++V)
	{
		const FBox Was = V->GetComponentsBoundingBox(true);
		const FVector Loc = V->GetActorLocation(), Sc = V->GetActorScale3D();
		if (!Was.IsValid || Sc.GetMin() <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		const FBox Local((Was.Min - Loc) / Sc, (Was.Max - Loc) / Sc);
		const FVector NewSc = Want.GetSize() / Local.GetSize().ComponentMax(FVector(1.f));
		if (UBrushComponent* Brush = V->GetBrushComponent()) { Brush->SetMobility(EComponentMobility::Movable); }
		V->SetActorScale3D(NewSc);
		V->SetActorLocation(Want.Min - Local.Min * NewSc);
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)) { Nav->OnNavigationBoundsUpdated(*V); }
		UE_LOG(LogZS, Log, TEXT("Seal: NavMesh box -> %s."), *V->GetComponentsBoundingBox(true).ToString());
		break;
	}
	// (The blood's decals and sprays first: the first man hit stopped the game for 0.8 s while they loaded.)
	if (UZSBloodSubsystem* Blood = World->GetSubsystem<UZSBloodSubsystem>()) { Blood->WarmPackBlood(); Blood->WarmRichBlood(); }
	ZSRaidGunFX::Warm(this);
	// (Everybody's body and gun off the disk now, not when he is first seen.)
	for (int32 i = ZSCharacterCatalog::SealBody; i < ZSCharacterCatalog::SealBodyEnd; ++i) { if (USkeletalMesh* M = ZSCharacterCatalog::LoadBody(i)) { KeptAssets.Add(M); } }
	const FZSSealLayout& L = AZSSealMap::Layout();
	const FVector Start = L.Point(TEXT("start")) + FVector(0.f, 0.f, 110.f);
	RaidStart = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Start, FRotator(0.f, L.PointYaw(TEXT("start")), 0.f), Params);
	UE_LOG(LogZS, Log, TEXT("Seal: Operation COLD LANTERN. Landing zone %s, %d posts, %d patrols; the valley %s."), *Start.ToCompactString(), L.Posts.Num(), L.Patrols.Num(),
		Map && Map->GetMissing() == 0 ? TEXT("complete") : TEXT("has pieces MISSING"));
}

void AZSGameMode_Seal::InitGameState()
{
	Super::InitGameState();
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
	{
		GS->OperationName = TEXT("OPERATION COLD LANTERN");
		GS->InsertionPlace = TEXT("EASTERN AFGHANISTAN");
		GS->InsertionClock = TEXT("05:52 LOCAL");
	}
}

void AZSGameMode_Seal::EndPlay(const EEndPlayReason::Type Reason)
{
	if (WasStep > 0.f) { GetMutableDefault<ARecastNavMesh>()->SetAgentMaxStepHeight(ENavigationDataResolution::Default, WasStep); GetMutableDefault<ARecastNavMesh>()->AgentRadius = WasRadius; }
	AZSRaidTerrain::SetSealTheatre(false);
	Super::EndPlay(Reason);
}

TArray<FZSInventoryWeapon> AZSGameMode_Seal::GetLoadoutWeapons() const
{
	TArray<FZSInventoryWeapon> Out;
	auto Add = [&Out](const TCHAR* Id)
	{
		const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(FName(Id));
		if (!E) { return; }
		FZSInventoryWeapon W;
		W.ItemId = FName(Id);
		Out.Add(W);
	};
	Add(*ZSSealMenus::Primary(this).ToString());
	Add(TEXT("PST_P9"));
	return Out;
}

FName AZSGameMode_Seal::FighterGun(const FString& Kind) const
{
	if (Kind == TEXT("svd")) { return TEXT("SF_SVD"); }
	if (Kind == TEXT("pkm")) { return TEXT("SF_PKM"); }
	return TEXT("SF_AK");
}

void AZSGameMode_Seal::SpawnSquad()
{
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me || Squad.Num() > 0)
	{
		return;
	}
	struct FMate { const TCHAR* Name; int32 Body; FName Gun; FVector2D Offset; };
	const FMate Mates[] = { { TEXT("Mako"), ZSCharacterCatalog::SealBody + 2, TEXT("SF_DMR"), FVector2D(-230.f, -270.f) }, { TEXT("Brick"), ZSCharacterCatalog::SealBody + 1, TEXT("SF_LMG"), FVector2D(-230.f, 270.f) },
		{ TEXT("Doc"), ZSCharacterCatalog::SealBody + 3, TEXT("SF_SCAR"), FVector2D(-480.f, 0.f) } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Mates); ++i)
	{
		const FMate& M = Mates[i];
		if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, SquadStartPlace(i) + FVector(0.f, 0.f, 50.f), Me->GetActorRotation().Yaw, M.Body, M.Gun, FText::FromString(M.Name)))
		{
			S->SetFollow(Me, M.Offset);
			Me->GetCapsuleComponent()->IgnoreActorWhenMoving(S, true);
			S->GetCapsuleComponent()->IgnoreActorWhenMoving(Me, true);
			Squad.Add(S);
		}
	}
}

AZSRaidSoldier* AZSGameMode_Seal::SpawnFighter(const FZSSealPost& Post, bool bPatrol)
{
	const bool bInner = Post.Is(TEXT('i'));
	AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Hostile, Post.At, Post.Yaw, ZSCharacterCatalog::FighterBody + Post.Body % 4, FighterGun(Post.Gun), LOCTEXT("Fighter", "Fighter"), false,
		CVarSealToughness.GetValueOnGameThread() * (bInner ? 1.25f : 1.f));
	if (!S)
	{
		return nullptr;
	}
	S->BaseHitChance = CVarSealAim.GetValueOnGameThread() * (bInner ? 1.2f : 1.f);
	S->ShotDamage = CVarSealShot.GetValueOnGameThread() * (Post.Gun == TEXT("svd") ? 1.6f : 1.f);
	if (!bPatrol)
	{
		S->SetGuardPost(S->GetFeetLocation(), Post.Yaw);
		S->bHoldsPost = Post.Is(TEXT('h'));
	}
	if (Post.Is(TEXT('l')))
	{
		S->SightRange = 9000.f;
		S->SightHalfAngle = 80.f;
		S->bLookout = true;
	}
	else if (Post.Is(TEXT('r')))
	{
		S->SightRange = 7500.f;
	}
	return S;
}

void AZSGameMode_Seal::SpawnGarrison()
{
	if (bGarrisonSpawned)
	{
		return;
	}
	bGarrisonSpawned = true;
	const FZSSealLayout& L = AZSSealMap::Layout();
	const float Share = FMath::Clamp(CVarSealMen.GetValueOnGameThread(), 0.f, 1.f);
	for (const FZSSealPost& P : L.Posts)
	{
		if (!P.Is(TEXT('h')) && !P.Is(TEXT('i')) && FMath::FRand() > Share)
		{
			continue;
		}
		if (AZSRaidSoldier* S = SpawnFighter(P, false))
		{
			Garrison.Add(S);
			if (P.Is(TEXT('b'))) { Reserve.Add(S); }
			if (P.Is(TEXT('g'))) { GateGuards.Add(S); }
		}
	}
	for (const FZSSealPatrol& R : L.Patrols)
	{
		const int32 Start = FMath::RandRange(0, R.Points.Num() - 1);
		for (int32 m = 0; m < R.Men; ++m)
		{
			TArray<FVector> Route;
			for (int32 k = 0; k < R.Points.Num(); ++k) { Route.Add(R.Points[(k + Start) % R.Points.Num()]); }
			FZSSealPost P;
			P.At = Route[0] + FVector(m * 160.f, m * 120.f, 40.f);
			P.Gun = TEXT("ak");
			P.Body = FMath::RandRange(0, 3);
			if (AZSRaidSoldier* S = SpawnFighter(P, true))
			{
				S->SetGuardPost(S->GetFeetLocation(), 0.f);
				S->SetPatrol(Route);
				Garrison.Add(S);
			}
		}
	}
	const FVector At = L.Point(TEXT("boss")) + FVector(0.f, 0.f, 40.f);
	Broker = SpawnSoldier(EZSRaidTeam::Hostile, At, L.PointYaw(TEXT("boss")), ZSCharacterCatalog::CommanderBody, TEXT("SF_AK"), LOCTEXT("Commander", "The Quartermaster"), true, 1.6f);
	if (Broker)
	{
		Broker->SetGuardPost(Broker->GetFeetLocation(), L.PointYaw(TEXT("boss")));
		Broker->bHoldsPost = true;
		Broker->BaseHitChance = 0.5f;
		BrokerLastSpot = Broker->GetActorLocation();
	}
	else
	{
		BrokerLastSpot = At;
		UE_LOG(LogZS, Error, TEXT("Seal: the Quartermaster could not be placed."));
	}
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->GuardsTotal = Garrison.Num(); }
	UE_LOG(LogZS, Log, TEXT("Seal garrison: %d men (%d in reserve, %d at the gate) and the Quartermaster."), Garrison.Num(), Reserve.Num(), GateGuards.Num());
}

void AZSGameMode_Seal::SpawnCivilians()
{
	if (bCiviliansSpawned)
	{
		return;
	}
	bCiviliansSpawned = true;
	for (const FZSSealCivilian& C : AZSSealMap::Layout().Civilians)
	{
		if (AZSRaidCivilian* A = SpawnCivilian(C.Home, C.Yaw, C.Shelter, C.bStays, TArray<FVector2D>(), C.Look, AZSSealMap::HeightAt(C.Home.X, C.Home.Y)))
		{
			Civilians.AddUnique(A);
		}
	}
	UE_LOG(LogZS, Log, TEXT("Seal: %d civilians in the village."), Civilians.Num());
}

void AZSGameMode_Seal::StartMission()
{
	bMissionStarted = true;
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me)
	{
		return;
	}
	GS->MissionTime = 0.f;
	if (UZSHealthComponent* HC = Me->FindComponentByClass<UZSHealthComponent>())
	{
		// (Slower than the other missions': a hit costs you the next half minute, not the next ten seconds.)
		HC->RegenDelay = CVarSealRegenDelay.GetValueOnGameThread();
		HC->RegenRate = CVarSealRegenRate.GetValueOnGameThread();
	}
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty")))
	{
		bMissionOff = true;
		GS->Objective = FText::GetEmpty();
		UE_LOG(LogZS, Log, TEXT("Seal: empty valley (no garrison, no squad, no mission)."));
		return;
	}
#endif
	AimedShootersHere = FMath::Max(1, CVarSealAimed.GetValueOnGameThread());
	SpawnGarrison();
	SpawnCivilians();
	SpawnSquad();
	bSquadHeadingSet = false;
	for (AZSRaidSoldier* S : Squad)
	{
		if (S) { S->SetRiding(false); }
	}
	GS->SquadTotal = Squad.Num();
	GS->Phase = EZSRaidPhase::Approach;
	// The three extra pieces of intel lying in the houses.
	const TCHAR* const Mesh[] = { TEXT("SM_laptop"), TEXT("SM_laptop"), TEXT("SM_documents") };
	const TArray<FZSSealLoot>& Loot = AZSSealMap::Layout().Loot;
	for (int32 i = 0; i < Loot.Num() && i < 3; ++i)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Loot[i].At + FVector(0.f, 0.f, 2.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), SP);
		if (!A) { continue; }
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Props/%s.%s"), Mesh[i], Mesh[i]), nullptr, LOAD_NoWarn | LOAD_Quiet));
		A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		LootActors.Add(A);
		LootKinds.Add(i);
	}
	// Quiet going in: the team shoots when you do, or when they have been seen.
	bWeaponsTight = true;
	for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(true); } }
	SetStage(EZSSealStage::Fields);
	if (GEngine) { GEngine->ForceGarbageCollection(true); }
}

void AZSGameMode_Seal::SetStage(EZSSealStage New)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const FZSSealLayout& L = AZSSealMap::Layout();
	Stage = New;
	StageTime = GetWorld()->GetTimeSeconds();
	Beat = 0;
	ConfirmHeld = 0.f;
	if (!GS) { return; }
	switch (New)
	{
	case EZSSealStage::Fields:
		SetObjective(LOCTEXT("ObjFields", "Move up through the fields to the village"), LOCTEXT("LblVillage", "VILLAGE"), L.Point(TEXT("village")) + FVector(0.f, 0.f, 150.f));
		Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. You're on the ground. Village is to your north, compound sits above it. Watch for civilians."));
		break;
	case EZSSealStage::Village:
		SetObjective(LOCTEXT("ObjVillage", "Push through the village to the compound gate"), LOCTEXT("LblGate", "GATE"), L.Point(TEXT("gate")) + FVector(0.f, 0.f, 180.f));
		CodeWord(TEXT("GRANITE"), TEXT("in the village"));
		break;
	case EZSSealStage::Compound:
		GS->Phase = EZSRaidPhase::Assault;
		if (GS->Tally.GateTime < 0.f) { GS->Tally.GateTime = GS->MissionTime; }
		SetObjective(LOCTEXT("ObjCompound", "Take the intel from the study upstairs"), LOCTEXT("LblHouse", "MAIN HOUSE"), L.Point(TEXT("intel")) + FVector(0.f, 0.f, 60.f));
		CodeWord(TEXT("COPPER"), TEXT("inside the wall"));
		Radio(TEXT("ANCHOR"), TEXT("Copy COPPER. The Quartermaster keeps his records upstairs in the main house. He won't give them up."));
		break;
	case EZSSealStage::Exfil:
		GS->Phase = EZSRaidPhase::Exfil;
		GS->bIntelTaken = true;
		if (GS->Tally.JackpotTime < 0.f) { GS->Tally.JackpotTime = GS->MissionTime; }
		HeloDue = StageTime + CVarSealHeloEta.GetValueOnGameThread();
		NextWave = StageTime + 6.0;
		SetObjective(LOCTEXT("ObjExfil", "Get to the pickup zone across the gully"), LOCTEXT("LblPz", "PICKUP"), L.Point(TEXT("extract")) + FVector(0.f, 0.f, 150.f));
		CodeWord(TEXT("JACKPOT"), TEXT("the intel is in hand"));
		Radio(TEXT("KESTREL ONE"), TEXT("Anchor, Kestrel. JACKPOT. We have the records. Coming out east."));
		break;
	case EZSSealStage::Board:
		GS->bMuleWaiting = true;
		GS->MuleEta = 0.f;
		SetObjective(LOCTEXT("ObjBoard", "Get aboard"), LOCTEXT("LblHelo", "LONGBOW"), BotExfilGoal() + FVector(0.f, 0.f, 150.f));
		GS->PrevObjective = FText::GetEmpty();
		break;
	default:
		break;
	}
	UE_LOG(LogZS, Log, TEXT("Seal stage %d, %.0f s in: %d of %d down (you %d, the squad %d), squad %d of %d up."), int32(New), GS->MissionTime, GS->GuardsDown, GS->GuardsTotal, GS->KillsByYou, GS->KillsBySquad, GS->SquadUp, GS->SquadTotal);
}

bool AZSGameMode_Seal::Hold(float DeltaSeconds, bool bThere, float Seconds, const TCHAR* Label)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	ConfirmHeld = bThere ? ConfirmHeld + DeltaSeconds : FMath::Max(0.f, ConfirmHeld - DeltaSeconds * 2.f);
	if (!GS) { return false; }
	GS->ConfirmProgress = FMath::Clamp(ConfirmHeld / Seconds, 0.f, 1.f);
	GS->ProgressLabel = Label;
	if (GS->ConfirmProgress < 1.f) { return false; }
	GS->ConfirmProgress = 0.f;
	GS->ProgressLabel.Empty();
	ConfirmHeld = 0.f;
	return true;
}

bool AZSGameMode_Seal::HiddenSpot(const FVector& Around, float Radius, FVector& Out) const
{
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Nav || !Me) { return false; }
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealHidden), false, Me);
	for (int32 i = 0; i < 14; ++i)
	{
		FNavLocation On;
		if (!Nav->GetRandomReachablePointInRadius(Around, Radius, On) && !Nav->ProjectPointToNavigation(Around, On, FVector(600.f, 600.f, 900.f))) { continue; }
		if (FVector::Dist(On.Location, Me->GetActorLocation()) < 4500.f) { continue; }
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Me->GetPawnViewLocation(), On.Location + FVector(0.f, 0.f, 140.f), ECC_Visibility, Q) || i > 10)
		{
			Out = On.Location;
			return true;
		}
	}
	return false;
}

void AZSGameMode_Seal::SendWave(int32 Index, const FVector& Toward)
{
	const TArray<FZSSealWave>& Waves = AZSSealMap::Layout().Waves;
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (Waves.Num() == 0 || !Me) { return; }
	const FZSSealWave& W = Waves[Index % Waves.Num()];
	int32 Made = 0;
	for (int32 i = 0; i < W.Men; ++i)
	{
		FVector At;
		if (!HiddenSpot(W.At, 900.f, At)) { continue; }
		FZSSealPost P;
		P.At = At + FVector(0.f, 0.f, 40.f);
		P.Yaw = (Toward - At).Rotation().Yaw;
		P.Gun = i == 0 ? TEXT("pkm") : TEXT("ak");
		P.Body = FMath::RandRange(0, 3);
		if (AZSRaidSoldier* S = SpawnFighter(P, true))
		{
			S->SetHunter(true);
			S->AlertTo(Toward, Me);
			Pursuit.Add(S);
			++Made;
		}
	}
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->Tally.PatrolTotal += Made; }
	UE_LOG(LogZS, Log, TEXT("Seal: %d reinforcements from %s."), Made, *W.At.ToCompactString());
}

void AZSGameMode_Seal::TickLoot(float DeltaSeconds, AZSPlayerCharacter* Me, bool bAlive)
{
	for (int32 i = LootActors.Num() - 1; i >= 0; --i)
	{
		AActor* A = LootActors[i];
		if (!bAlive || !IsValid(A) || FVector::Dist(A->GetActorLocation(), Me->GetActorLocation()) > 190.f) { continue; }
		const int32 Kind = LootKinds[i];
		A->Destroy();
		LootActors.RemoveAt(i);
		LootKinds.RemoveAt(i);
		++LootTaken;
		CodeWord(GIntelNames[Kind], TEXT("extra intel, bagged"));
		UE_LOG(LogZS, Log, TEXT("Seal: extra intel %d taken."), Kind);
	}
}

void AZSGameMode_Seal::TickMission(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (Me && FVector::DistSquared2D(Me->GetActorLocation(), CampAnchor) > FMath::Square(300.f))
	{
		CampAnchor = Me->GetActorLocation();
		CampSince = Now;
	}
	if (IsMissionOver())
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PC);
		if (PC && !(ZPC && ZPC->IsMenuOpen()) && (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
		{
			LeaveEndScreen(true);
		}
		return;
	}
	if (!Me)
	{
		if (Now > 2.0) { GS->bIntroPending = false; }
		return;
	}
	if (!bMissionStarted)
	{
		if (!TickIntro(DeltaSeconds) && Now > 0.4)
		{
			StartMission();
		}
		return;
	}
	if (bMissionOff) { return; }
	if (Stage == EZSSealStage::Outro)
	{
		TickOutro();
		return;
	}
	const FVector P = Me->GetActorLocation();
	const bool bAlive = Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead();
	if (bAlive && P.Z < AZSSealMap::HeightAt(P.X, P.Y) - 3000.f)
	{
		Me->GetHealthComponent()->Kill(nullptr, nullptr);
		return;
	}
	// ---- Longbow leaves them to it ----
	if (Helo && DownAt > 0.0 && Now - DownAt > 5.8)
	{
		DownAt = -1.0;
		Helo->SetHideWhenDone(true);
		Helo->Fly(TEXT("away"));
	}
	if (bWeaponsTight && (bAlarm || GS->Tally.Rounds > 0))
	{
		bWeaponsTight = false;
		for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(false); } }
	}
	else if (bWeaponsTight && Beat == 0 && Stage == EZSSealStage::Fields && Now - StageTime > 7.0)
	{
		Beat = 1;
		Radio(SquadVoice(), TEXT("Weapons tight. We shoot when you shoot."));
	}
	// ---- The alarm goes round ----
	if (bAlarm && !bAlarmPassed && Now - AlarmTime > AlarmDelay)
	{
		bAlarmPassed = true;
		GS->bAlarm = true;
		GS->AlarmTime = Now;
		if (GS->Tally.AlarmAt < 0.f) { GS->Tally.AlarmAt = GS->MissionTime; }
		for (AZSRaidSoldier* S : Soldiers)
		{
			if (S && S->Team == EZSRaidTeam::Hostile) { S->StandTo(AlarmWhere, true); }
		}
		Radio(SquadVoice(), TEXT("They know we're here. Whole village is waking up."));
	}
	// ---- The count ----
	int32 Down = 0, Up = 0;
	for (const AZSRaidSoldier* S : Garrison) { Down += IsValid(S) && S->IsFit() ? 0 : 1; }
	for (const AZSRaidSoldier* S : Squad) { Up += IsValid(S) && S->IsFit() ? 1 : 0; }
	GS->GuardsDown = Down;
	GS->SquadUp = Up;
	if (IsValid(Broker) && Broker->IsAlive()) { BrokerLastSpot = Broker->GetActorLocation(); }
	else if (!GS->bBrokerDown)
	{
		GS->bBrokerDown = GS->bConfirmed = true;
		CodeWord(TEXT("LANTERN OUT"), TEXT("the Quartermaster is down"));
		Radio(SquadVoice(), TEXT("Quartermaster is down."));
	}
	TickLoot(DeltaSeconds, Me, bAlive);
	const FZSSealLayout& L = AZSSealMap::Layout();
	const TArray<double>* Wall = L.Points.Find(TEXT("compound"));
	const bool bInside = Wall && Wall->Num() >= 4 && P.X > (*Wall)[0] && P.X < (*Wall)[1] && P.Y > (*Wall)[2] && P.Y < (*Wall)[3];
	// No headway for a while: the team says where it is.
	if (bAlive && GS->bObjectivePoint && Stage <= EZSSealStage::Board && Now - LastNudge > (Nudges == 0 ? 60.0 : 75.0) && FVector::Dist(P, GS->ObjectivePoint) > 1500.f)
	{
		LastNudge = Now;
		NudgeTowardObjective();
	}
	switch (Stage)
	{
	case EZSSealStage::Fields:
		if (bInside) { SetStage(EZSSealStage::Compound); }
		else if (P.X > -7600.f) { SetStage(EZSSealStage::Village); }
		break;
	case EZSSealStage::Village:
		// (Loud in the village: a second squad comes in from behind, once.)
		if (bAlarmPassed && WavesSent == 0 && Now - AlarmTime > 40.0 && P.X > -4500.f)
		{
			++WavesSent;
			SendWave(1, P);
			Radio(SquadVoice(), TEXT("More of them coming in from the east side. Watch the flank."));
		}
		if (bInside) { SetStage(EZSSealStage::Compound); }
		break;
	case EZSSealStage::Compound:
	{
		const FVector Intel = L.Point(TEXT("intel")), Stand = L.Point(TEXT("intel_stand"));
		const float Reach = FlatDist(P, Stand);
		GS->bObjectivePoint = Reach > 260.f || FMath::Abs(P.Z - Stand.Z) > 260.f;
		const bool bThere = bAlive && FMath::Min(Reach, FlatDist(P, Intel)) < 190.f && FMath::Abs(P.Z - Stand.Z) < 230.f && GS->bBrokerDown;
		if (Hold(DeltaSeconds, bThere, 4.f, TEXT("TAKING THE INTEL"))) { SetStage(EZSSealStage::Exfil); }
		break;
	}
	case EZSSealStage::Exfil:
	{
		if (Beat == 0 && Now - StageTime > 4.5)
		{
			Beat = 1;
			Radio(TEXT("LONGBOW"), FString::Printf(TEXT("Longbow copies JACKPOT. Wheels down in %d seconds. Pickup is across the gully, east of you."), FMath::RoundToInt32((HeloDue - Now) / 5.0) * 5));
		}
		if (Beat == 1 && Now - StageTime > 13.0)
		{
			Beat = 2;
			Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. Trucks on the north track and men on foot behind you. Do not get fixed in that compound."));
		}
		GS->MuleEta = FMath::Max(0.f, float(HeloDue - Now));
		if (NextWave > 0.0 && Now > NextWave && WavesSent < 6)
		{
			SendWave(WavesSent % 2 == 0 ? 0 : 3, P);
			++WavesSent;
			NextWave = Now + 26.0;
		}
		if (Beat < 3 && HeloDue - Now < 32.2 && NeedHelo())
		{
			Beat = 3;
			Helo->SetActorTickEnabled(true);
			Helo->SetHideWhenDone(false);
			Helo->Fly(TEXT("pickup"));
			Helo->SetInside(false);
			Radio(TEXT("LONGBOW"), TEXT("Kestrel, Longbow. Coming up the river. Thirty seconds. Mark your side of the pad and keep it clear."));
		}
		if (Beat == 3 && HeloDue - Now < 9.0)
		{
			Beat = 4;
			Helo->SetGunner(true, this);
			Radio(TEXT("LONGBOW"), TEXT("Right gun is hot. Keep your heads down."));
		}
		if (Helo ? Beat >= 3 && Helo->IsDown() : Now >= HeloDue)
		{
			SetStage(EZSSealStage::Board);
			Radio(TEXT("LONGBOW"), TEXT("Longbow is on the deck. Move, Kestrel, move!"));
		}
		break;
	}
	case EZSSealStage::Board:
	{
		if (NextWave > 0.0 && Now > NextWave && WavesSent < 9)
		{
			SendWave(WavesSent % 2 == 0 ? 2 : 3, P);
			++WavesSent;
			NextWave = Now + 24.0;
		}
		if (Hold(DeltaSeconds, bAlive && FlatDist(P, BotExfilGoal()) < 300.f, 1.0f, TEXT("GETTING ABOARD")))
		{
			BeginOutro(Me);
		}
		break;
	}
	default:
		break;
	}
	// Whoever is after him is told where he is, as long as anyone can see him running.
	if (Stage >= EZSSealStage::Exfil && Now >= NextHuntUpdate)
	{
		NextHuntUpdate = Now + 4.0;
		for (AZSRaidSoldier* S : Pursuit)
		{
			if (S && S->IsFit() && !S->SeesTarget()) { S->AlertTo(P, Me); }
		}
	}
}

void AZSGameMode_Seal::TickGarrison(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!GS || !Me || !bMissionStarted || bMissionOff || IsMissionOver()) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bAlarm)
	{
		int32 Looking = 0;
		for (const AZSRaidSoldier* S : Garrison) { Looking += S && S->IsFit() && (S->GetState() == EZSRaidState::Investigate || S->IsChasing()) ? 1 : 0; }
		if (Looking > 0)
		{
			LastSuspicion = Now;
			if (GS->AlarmStage == 0 && Now - LastSuspicionCall > 25.0
				&& Callout(NearestOfSquad(Me->GetActorLocation()), FMath::RandBool() ? TEXT("They heard something. Hold up.") : TEXT("One of them is coming to look. Stay low."), 2))
			{
				LastSuspicionCall = Now;
			}
		}
		GS->AlarmStage = Now - LastSuspicion < 6.0 ? 1 : 0;
		return;
	}
	GS->AlarmStage = FMath::Max(GS->AlarmStage, bAlarmPassed ? 3 : 2);
	// The men resting in the barracks come down into the village a little after the alarm.
	if (bAlarmPassed && !bReserveSent && Now - AlarmTime > AlarmDelay + 14.0)
	{
		bReserveSent = true;
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		// (Half way from the gate to where the trouble is: they meet him, they do not run past him into the fields.)
		const FVector Gate = AZSSealMap::Layout().Point(TEXT("gate"));
		FVector To = FMath::Lerp(Gate, AlarmWhere, 0.45f);
		To.X = FMath::Max(To.X, -5000.0);
		To.Z = AZSSealMap::HeightAt(To.X, To.Y);
		int32 Sent = 0;
		for (AZSRaidSoldier* S : Reserve)
		{
			FNavLocation On;
			if (S && S->IsFit() && S->GetState() != EZSRaidState::Combat && Nav && Nav->GetRandomReachablePointInRadius(To, 900.f, On))
			{
				S->SetGuardPost(On.Location, (AlarmWhere - On.Location).Rotation().Yaw);
				S->bSentOut = true;
				S->HearNoise(On.Location, true);
				++Sent;
			}
		}
		if (Sent > 0) { Callout(NearestOfSquad(Me->GetActorLocation()), TEXT("Men coming down from the compound."), 2); }
		UE_LOG(LogZS, Log, TEXT("Seal garrison: %d of the reserve sent to %s."), Sent, *To.ToCompactString());
	}
}

void AZSGameMode_Seal::NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer)
{
	Super::NotifySoldierDied(Soldier, Killer);
}

bool AZSGameMode_Seal::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	if (bMissionOff) { return false; }
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver() || Stage >= EZSSealStage::Outro) { return true; }
	if (Helo) { Helo->SetGunner(false, nullptr); }
	Radio(SquadVoice(), TEXT("Anchor, Kestrel. One is down. I say again, Kestrel One is down."));
	Finish(false, GS->bIntelTaken ? LOCTEXT("FailIntel", "You went down with the intel on you. It is still in the valley.") : LOCTEXT("Fail", "Kestrel One is down. The team pulled out without the intel."));
	GS->DeathCamTime = GetWorld()->GetTimeSeconds();
	GS->EndTime = GS->DeathCamTime + 2.8f;
	return true;
}

int32 AZSGameMode_Seal::GetPayTotal() const
{
	int32 Sum = 0;
	for (const TPair<FString, int32>& P : Pay) { Sum += P.Value; }
	return Sum;
}

void AZSGameMode_Seal::WorkOutPay(bool bWon)
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Pay.Reset();
	if (!GS || !bWon) { return; }
	Pay.Emplace(TEXT("INTEL RECOVERED"), 6000);
	if (GS->bBrokerDown) { Pay.Emplace(TEXT("THE QUARTERMASTER"), 2500); }
	Pay.Emplace(FString::Printf(TEXT("FIGHTERS DOWN  %d"), GS->KillsByYou), GS->KillsByYou * 60);
	if (LootTaken > 0) { Pay.Emplace(FString::Printf(TEXT("EXTRA INTEL  %d OF 3"), LootTaken), LootTaken * 900); }
	if (GS->SquadUp >= GS->SquadTotal) { Pay.Emplace(TEXT("EVERYONE HOME"), 1500); }
	if (GS->CiviliansHurt == 0) { Pay.Emplace(TEXT("NO CIVILIAN HARM"), 1000); }
}

void AZSGameMode_Seal::Finish(bool bWon, const FText& Reason)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver()) { return; }
	GS->EndReason = Reason;
	WorkOutPay(bWon);
	ZSSealMenus::Bank(this, bWon, GetPayTotal(), GS->KillsByYou, LootTaken, GS->MissionTime, GS->SquadUp >= GS->SquadTotal);
	Stage = EZSSealStage::Over;
	SetPhase(bWon ? EZSRaidPhase::Success : EZSRaidPhase::Failed);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn()) { Pawn->DisableInput(PC); }
	}
	UE_LOG(LogZS, Log, TEXT("Seal: %s. Pay %d."), bWon ? TEXT("WON") : TEXT("LOST"), GetPayTotal());
}

FString AZSGameMode_Seal::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return FString(); }
	if (GS->Phase != EZSRaidPhase::Success) { return TEXT("The records are still in that house. We go again."); }
	if (GS->SquadUp < GS->SquadTotal) { return TEXT("We have what we came for. It cost us."); }
	return LootTaken >= 3 ? TEXT("Every scrap of it, and everyone home. That is how it is done.") : TEXT("Good work, Kestrel. Analysts already have the drive.");
}

FVector AZSGameMode_Seal::BotGoal() const
{
	const FZSSealLayout& L = AZSSealMap::Layout();
	return Stage <= EZSSealStage::Fields ? L.Point(TEXT("village")) : (Stage == EZSSealStage::Village ? L.Point(TEXT("gate")) + FVector(500.f, 0.f, 0.f) : L.Point(TEXT("intel_stand")));
}

FVector AZSGameMode_Seal::BotExfilGoal() const
{
	return Helo && Stage == EZSSealStage::Board ? Helo->GetDoor() : AZSSealMap::Layout().Point(TEXT("extract"));
}

const TArray<FVector>& AZSGameMode_Seal::GetAmmoPoints() const
{
	return AZSSealMap::Layout().Ammo;
}

// ---- The helicopter: in, and out ---------------------------------------------------------------------------------

static TAutoConsoleVariable<float> CVarSealRideYaw(TEXT("zs.Seal.RideYaw"), -56.f, TEXT("SEAL raid: which way he looks at first in the helicopter (degrees from straight out of the door; below 0 = forward along the cabin)."));
static TAutoConsoleVariable<float> CVarSealRidePitch(TEXT("zs.Seal.RidePitch"), -9.f, TEXT("SEAL raid: as zs.Seal.RideYaw, up and down."));
static TAutoConsoleVariable<float> CVarSealRideFloor(TEXT("zs.Seal.RideFloor"), 0.9f, TEXT("SEAL raid: the darkest the eye adapts to in the helicopter's door (EV100)."));
static TAutoConsoleVariable<int32> CVarSealOutfit(TEXT("zs.Seal.Outfit"), -1, TEXT("SEAL raid: the outfit you wear (0..6); -1 = the one you chose in the menu."));

int32 AZSGameMode_Seal::GetPlayerBody() const
{
	const int32 K = CVarSealOutfit.GetValueOnGameThread();
	return ZSCharacterCatalog::SealBody + FMath::Clamp(K < 0 ? ZSSealMenus::Outfit(this) : K, 0, ZSCharacterCatalog::SealBodies - 1);
}

AZSSealHelo* AZSGameMode_Seal::NeedHelo()
{
	if (!Helo)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Helo = GetWorld()->SpawnActor<AZSSealHelo>(AZSSealHelo::StaticClass(), FTransform(FVector(0.f, 0.f, 60000.f)), Params);
		if (Helo && !Helo->HasBody())
		{
			Helo->Destroy();
			Helo = nullptr;
		}
		if (Helo) { AddTickPrerequisiteActor(Helo); }   // (the camera in the door reads where it is this frame)
	}
	return Helo;
}

void AZSGameMode_Seal::RideAlong(AZSPlayerCharacter* Me, bool bRide)
{
	if (!Me) { return; }
	if (!bRide)
	{
		for (const TWeakObjectPtr<AActor>& A : HiddenWithHim) { if (A.IsValid()) { A->SetActorHiddenInGame(false); } }
		HiddenWithHim.Reset();
		if (Double)
		{
			Soldiers.Remove(Double);
			if (AZSWeaponBase* Gun = Double->GetGun()) { Gun->Destroy(); }
			Double->Destroy();
			Double = nullptr;
		}
		return;
	}
	TArray<AActor*> All;
	Me->GetAttachedActors(All, true, true);
	All.Add(Me);
	for (AActor* A : All)
	{
		if (A && !A->IsHidden()) { A->SetActorHiddenInGame(true); HiddenWithHim.Add(A); }
	}
	if (!Double && Helo)
	{
		Double = SpawnSoldier(EZSRaidTeam::Seal, Me->GetActorLocation(), 0.f, GetPlayerBody(), ZSSealMenus::Primary(this), FText::GetEmpty());
		if (Double)
		{
			Double->SetCanBeDamaged(false);
			// (Seen through his own eyes: no head in the way.)
			if (USkeletalMeshComponent* M = Double->GetMesh()) { M->HideBoneByName(TEXT("neck_01"), PBO_None); }
			Helo->Seat(Double, AZSSealHelo::DoorBack);
		}
	}
}

void AZSGameMode_Seal::SeatCamera(float DeltaSeconds, bool bCut)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Helo || !IntroCam || !PC) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const float SeatYaw = Helo->GetSeatYaw(AZSSealHelo::DoorBack);
	float Dx = 0.f, Dy = 0.f;
	PC->GetInputMouseDelta(Dx, Dy);
	float Sx = 0.f, Sy = 0.f;
	PC->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick, Sx, Sy);
	if (FMath::Abs(Sx) < 0.2f) { Sx = 0.f; }
	if (FMath::Abs(Sy) < 0.2f) { Sy = 0.f; }
	const float TurnYaw = Dx * 1.6f + Sx * 90.f * DeltaSeconds, TurnPitch = Dy * 1.6f + Sy * 60.f * DeltaSeconds;
	if (FMath::Abs(TurnYaw) + FMath::Abs(TurnPitch) > 0.01f) { LookedAt = Now; }
	// Left alone: out over the valley, then the village and the house above it once they are near enough to matter.
	const FTransform At = Helo->GetActorTransform();
	const FVector House = AZSSealMap::Layout().Point(TEXT("house")) + FVector(0.f, 0.f, 300.f);
	FRotator Rest(-15.f, 4.f, 0.f);
	const FVector To = At.InverseTransformPosition(House);
	const float Far = To.Size();
	const float Mind = 1.f - FMath::SmoothStep(45000.f, 90000.f, Far);
	const FRotator Toward = FRotator(0.f, -SeatYaw, 0.f).RotateVector(To).Rotation();
	Rest = FMath::Lerp(Rest, FRotator(FMath::Clamp(Toward.Pitch, -22.f, 6.f), FMath::Clamp(Toward.Yaw, -34.f, 30.f), 0.f), Mind);
	// First the men beside him and the gunner in the door, then out: without them the ride was a drone's picture of a valley.
	const float Aboard = 1.f - FMath::SmoothStep(13.5f, 18.f, Helo->GetFlightTime());
	Rest = FMath::Lerp(Rest, FRotator(CVarSealRidePitch.GetValueOnGameThread(), CVarSealRideYaw.GetValueOnGameThread(), 0.f), Aboard);
	const float Late = FMath::SmoothStep(18.f, 21.f, Helo->GetFlightTime());
	Rest.Yaw -= 16.f * Late;   // (a shoulder and the door's post stay in the corner of his eye)
	// On the ground: his eyes go with the man getting off beside him.
	const bool bDown = DownAt > 0.0;
	if (bDown) { Rest = FRotator(-20.f, -40.f, 0.f); }
	if (bCut) { Look = Rest; }
	Look.Yaw += TurnYaw;
	Look.Pitch += TurnPitch;
	if (Now - LookedAt > 4.0) { Look = FMath::RInterpTo(Look, Rest, DeltaSeconds, bDown ? 3.2f : 0.9f); }
	Look.Yaw = FMath::Clamp(Look.Yaw, -100.f, 100.f);
	Look.Pitch = FMath::Clamp(Look.Pitch, -62.f, 45.f);
	// (Most of the bank, not all of it: the horizon tips without tipping him.)
	FRotator Hull = Helo->GetActorRotation();
	Hull.Roll *= 0.7f;
	Hull.Pitch *= 0.7f;
	const FQuat Q = Hull.Quaternion() * FRotator(0.f, SeatYaw, 0.f).Quaternion() * FRotator(Look.Pitch, Look.Yaw, 0.f).Quaternion();
	IntroCam->SetActorLocationAndRotation(At.TransformPosition(Helo->GetSeatEye(AZSSealHelo::DoorBack)), Q);
	IntroCam->GetCameraComponent()->SetFieldOfView(94.f);
	if (bCut && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

void AZSGameMode_Seal::OutsideCamera(int32 Shot, float T)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Helo || !IntroCam || !PC) { return; }
	const FVector P = Helo->GetActorLocation();
	const FRotator Yaw(0.f, Helo->GetActorRotation().Yaw, 0.f);
	struct FShot { FVector From, To, Look; float Fov; };
	// (Off its quarter, sliding; ahead of it, looking back at the mountains it came over; behind it, going home.)
	const FShot Shots[] = { { FVector(-2300.f, 1500.f, 420.f), FVector(-1700.f, 1900.f, 250.f), FVector(900.f, 0.f, 200.f), 58.f },
		{ FVector(2300.f, 1500.f, -120.f), FVector(1500.f, 1900.f, 60.f), FVector(0.f, 0.f, 260.f), 46.f },
		{ FVector(-2100.f, 900.f, 520.f), FVector(-3400.f, 1300.f, 900.f), FVector(900.f, 0.f, 200.f), 52.f } };
	const FShot& S = Shots[FMath::Clamp(Shot, 0, 2)];
	const float K = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f));
	FVector Cam = P + Yaw.RotateVector(FMath::Lerp(S.From, S.To, K));
	Cam.Z = FMath::Max(Cam.Z, AZSSealMap::HeightAt(Cam.X, Cam.Y) + 700.0);
	const FVector At = P + Yaw.RotateVector(S.Look);
	FRotator Rot = (At - Cam).Rotation();
	const float Time = GetWorld()->GetTimeSeconds();
	Rot.Pitch += 0.2f * FMath::Sin(Time * 1.3f);
	Rot.Yaw += 0.2f * FMath::Sin(Time * 0.9f + 2.f);
	IntroCam->SetActorLocationAndRotation(Cam, Rot);
	IntroCam->GetCameraComponent()->SetFieldOfView(S.Fov);
	if (Shot != CameraShot && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

void AZSGameMode_Seal::BeginInsertion()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const double Now = GetWorld()->GetTimeSeconds();
	IntroStage = 2;
	InsertionBeat = 5;   // (the raid's ending of the intro must not look for a truck to get out of)
	bInsertionSkipped = false;
	TalkBeat = 0;
	CameraShot = -1;
	DownAt = -1.0;
	if (!GS || !Me || !PC) { return; }
	GS->Phase = EZSRaidPhase::Insertion;
	GS->InsertionTime = Now;
	GS->InsertionOutTime = -100.f;
	GS->bDismounted = false;
	Me->DisableInput(PC);
	if (!NeedHelo() || !Helo->Fly(TEXT("in")))
	{
		UE_LOG(LogZS, Warning, TEXT("Seal: no helicopter on this PC: straight to the ground."));
		return;
	}
	UE_LOG(LogZS, Log, TEXT("Seal: the ride in, %.0f s."), Helo->GetFlightLength());
	SpawnSquad();
	SpawnGarrison();
	SpawnCivilians();
	const int32 Places[] = { AZSSealHelo::DoorFront, AZSSealHelo::FarDoor, AZSSealHelo::Bench };
	for (int32 i = 0; i < Squad.Num() && i < 3; ++i) { Helo->Seat(Squad[i], Places[i]); }
	RideAlong(Me, true);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Helo->GetActorTransform(), Params);
	if (IntroCam)
	{
		IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		// (A dark cabin on half the picture must not open the eye until the valley burns white.)
		FPostProcessSettings& PP = IntroCam->GetCameraComponent()->PostProcessSettings;
		PP.bOverride_AutoExposureMinBrightness = true;
		PP.AutoExposureMinBrightness = CVarSealRideFloor.GetValueOnGameThread();
		OutsideCamera(0, 0.f);
		PC->SetViewTarget(IntroCam);
	}
}

void AZSGameMode_Seal::SkipInsertion()
{
	if (IntroStage != 2 || bInsertionSkipped || DownAt > 0.0) { return; }
	bInsertionSkipped = true;
	if (Helo) { Helo->JumpTo(Helo->GetFlightLength() - 0.02f); }
}

void AZSGameMode_Seal::LeaveHelo(AZSPlayerCharacter* Me)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const FTransform At = Helo->GetActorTransform();
	const float Out = Helo->GetActorRotation().Yaw + 90.f;
	auto Ground = [&At](float Fwd, float Right)
	{
		FVector P = At.TransformPosition(FVector(Fwd, Right, 0.f));
		P.Z = AZSSealMap::HeightAt(P.X, P.Y);
		return P;
	};
	const FVector2D Spots[] = { FVector2D(-150.f, 430.f), FVector2D(330.f, 520.f), FVector2D(-330.f, 330.f) };
	for (int32 i = 0; i < Squad.Num() && i < 3; ++i)
	{
		// (Those already seen climbing out stay where they landed.)
		if (Squad[i] && Squad[i]->GetAttachParentActor()) { AZSSealHelo::Unseat(Squad[i], Ground(Spots[i].X, Spots[i].Y), Out); }
	}
	const FVector Feet = Ground(70.f, 330.f);
	Me->SetActorLocationAndRotation(Feet + FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), FRotator(0.f, Out, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (PC) { PC->SetControlRotation(FRotator(-2.f, Out, 0.f)); }
	// (He himself stays unseen until the camera has all but reached his eyes: his arms hung in the air in front of it.)
	if (Double)
	{
		Soldiers.Remove(Double);
		if (AZSWeaponBase* Gun = Double->GetGun()) { Gun->Destroy(); }
		Double->Destroy();
		Double = nullptr;
	}
	Helo->SetInside(false);
	if (GS) { GS->bDismounted = true; }
}

bool AZSGameMode_Seal::TickIntro(float DeltaSeconds)
{
	if (IntroStage < 2) { return Super::TickIntro(DeltaSeconds); }
	if (IntroStage >= 3) { return false; }
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC || !Helo || !IntroCam)
	{
		RideAlong(Me, false);
		EndIntro();
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float T = Helo->GetFlightTime();
	if (DownAt < 0.0)
	{
		const int32 Shot = T < 4.2f ? 0 : (T < 8.6f ? 1 : 9);
		if (Shot < 9) { OutsideCamera(Shot, Shot == 0 ? T / 4.2f : (T - 4.2f) / 4.4f); }
		else
		{
			if (CameraShot != 9) { Helo->SetInside(true); }
			SeatCamera(DeltaSeconds, CameraShot != 9);
		}
		CameraShot = Shot;
		struct FTalk { float At; const TCHAR* Who; const TCHAR* Line; };
		static const FTalk Talk[] = {
			{ 5.4f, TEXT("LONGBOW"), TEXT("Kestrel, Longbow. Over the last ridge. One minute out.") },
			{ 11.5f, TEXT("ANCHOR"), TEXT("Kestrel, Anchor. The Quartermaster is still in the compound. The records are upstairs in the main house.") },
			{ 18.5f, TEXT("MAKO"), TEXT("Village is waking up. Families in there. Watch your shots.") },
			{ 25.0f, TEXT("LONGBOW"), TEXT("Thirty seconds. River bed, right side. They will have heard us, but they won't know where.") },
			{ 32.2f, TEXT("LONGBOW"), TEXT("Dust coming up. Ten feet. Five.") } };
		if (TalkBeat < UE_ARRAY_COUNT(Talk) && T > Talk[TalkBeat].At && !bInsertionSkipped)
		{
			Radio(Talk[TalkBeat].Who, Talk[TalkBeat].Line);
			++TalkBeat;
		}
		if (Helo->IsDown())
		{
			DownAt = Now;
			Beat = 0;
			UE_LOG(LogZS, Log, TEXT("Seal: wheels down, %.1f s after leaving%s."), Now - GS->InsertionTime, bInsertionSkipped ? TEXT(" (skipped)") : TEXT(""));
		}
		return true;
	}
	const double Since = Now - DownAt;
	const double LeaveAt = bInsertionSkipped ? 0.05 : 2.35;
	if (Beat == 0)
	{
		SeatCamera(DeltaSeconds, false);
		// The man at his shoulder goes first, then the one off the bench behind; he follows them. (The far door's man goes round the tail.)
		if (!bInsertionSkipped)
		{
			if (Squad.IsValidIndex(0)) { Helo->ClimbOut(Squad[0], AZSSealHelo::DoorFront, float(Since) - 0.35f); }
			if (Squad.IsValidIndex(2)) { Helo->ClimbOut(Squad[2], AZSSealHelo::Bench, float(Since) - 0.95f); }
		}
		if (Since > LeaveAt)
		{
			LeaveHelo(Me);
			PC->SetViewTargetWithBlend(Me, bInsertionSkipped ? 0.f : 0.95f, VTBlend_EaseInOut, 2.f);
			if (bInsertionSkipped && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
			GS->InsertionOutTime = Now;
			Beat = 1;
		}
		return true;
	}
	if (Since > (bInsertionSkipped ? 0.05 : LeaveAt + 0.83)) { RideAlong(Me, false); }
	if (Since > (bInsertionSkipped ? 0.2 : LeaveAt + 1.05))
	{
		EndIntro();
		return false;
	}
	return true;
}

void AZSGameMode_Seal::BeginOutro(AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Stage = EZSSealStage::Outro;
	StageTime = GetWorld()->GetTimeSeconds();
	OutroBeat = 0;
	SeatedHome = 0;
	CameraShot = -1;
	ExfilStage = 3;
	GS->ConfirmProgress = 0.f;
	GS->ProgressLabel.Empty();
	GS->bObjectivePoint = false;
	GS->OutroTime = StageTime;
	Me->SetCanBeDamaged(false);
	if (UZSWeaponComponent* W = Me->GetWeaponComponent())
	{
		W->SetTriggerHeld(false);
		W->SetADSHeld(false);
	}
	if (PC) { Me->DisableInput(PC); }
	int32 Home = 0;
	for (AZSRaidSoldier* S : Squad)
	{
		if (!IsValid(S)) { continue; }
		if (S->IsDown()) { S->GetUp(0.25f); }   // (a wounded man is carried aboard: nobody is left lying out there)
		if (S->IsFit()) { ++Home; S->SetCanBeDamaged(false); S->StandDown(); }
	}
	GS->SquadUp = Home;
	if (!Helo)
	{
		Finish(true, LOCTEXT("Won", "The intel is out of the valley, and so are you."));
		return;
	}
	RideAlong(Me, true);
	Helo->SetInside(true);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (!IntroCam) { IntroCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Helo->GetActorTransform(), Params); }
	if (IntroCam && PC)
	{
		IntroCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		// (A dark cabin on half the picture must not open the eye until the valley burns white.)
		FPostProcessSettings& PP = IntroCam->GetCameraComponent()->PostProcessSettings;
		PP.bOverride_AutoExposureMinBrightness = true;
		PP.AutoExposureMinBrightness = CVarSealRideFloor.GetValueOnGameThread();
		SeatCamera(0.f, true);
		PC->SetViewTarget(IntroCam);
	}
	CodeWord(TEXT("EMBER"), TEXT("extracted"));
	Radio(TEXT("KESTREL ONE"), Home >= Squad.Num() ? TEXT("Anchor, Kestrel. EMBER. All four of us, coming home.") : (Home > 0 ? TEXT("Anchor, Kestrel. EMBER. We are coming home short.") : TEXT("Anchor, Kestrel One. EMBER. I am the only one coming home.")));
	UE_LOG(LogZS, Log, TEXT("Seal: aboard with %d of %d of the squad."), Home, Squad.Num());
}

void AZSGameMode_Seal::TickOutro()
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	const double Since = GetWorld()->GetTimeSeconds() - StageTime;
	if (!Helo) { return; }
	// The others climb in beside him, a man at a time; then up and away, the gun still talking.
	const int32 Places[] = { AZSSealHelo::DoorFront, AZSSealHelo::FarDoor, AZSSealHelo::Bench };
	if (SeatedHome < Squad.Num() && Since > 0.35 + 0.45 * SeatedHome)
	{
		AZSRaidSoldier* S = Squad[SeatedHome];
		if (IsValid(S) && S->IsFit()) { Helo->Seat(S, Places[FMath::Min(SeatedHome, 2)]); }
		++SeatedHome;
	}
	if (OutroBeat == 0 && Since > 1.9)
	{
		OutroBeat = 1;
		Helo->SetHideWhenDone(false);
		Helo->Fly(TEXT("home"));
		Radio(TEXT("LONGBOW"), TEXT("Everybody in. Longbow is lifting."));
	}
	if (OutroBeat == 1 && Since > 9.5)
	{
		OutroBeat = 2;
		Helo->SetGunner(false, nullptr);
		Radio(TEXT("ANCHOR"), TEXT("Copy EMBER. The whole room just stood up. Come on home, Kestrel."));
	}
	const int32 Shot = Since < 14.5 ? 9 : 2;
	if (Shot == 9) { SeatCamera(Dt, false); }
	else
	{
		if (CameraShot != 2) { Helo->SetInside(false); }
		OutsideCamera(2, float((Since - 14.5) / 6.0));
	}
	CameraShot = Shot;
	if (OutroBeat == 2 && Since > 20.5)
	{
		OutroBeat = 3;
		Finish(true, LOCTEXT("Won", "The intel is out of the valley, and so are you."));
	}
}

#undef LOCTEXT_NAMESPACE
