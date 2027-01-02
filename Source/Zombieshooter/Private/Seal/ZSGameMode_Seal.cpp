#include "Seal/ZSGameMode_Seal.h"
#include "Core/ZSCost.h"
#include "Raid/ZSVoices.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealKit.h"
#include "Seal/ZSSealMenus.h"
#include "Seal/ZSSealGuns.h"
#include "Seal/ZSSealProgress.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealTruck.h"
#include "Animation/ZSMotionMatch.h"
#include "Containers/Ticker.h"
#include "Seal/ZSSealAnimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Seal/ZSSealRocket.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidGunFX.h"
#include "Core/ZSCharacterCatalog.h"
#include "Engine/SkeletalMesh.h"
#include "Raid/ZSRaidCivilian.h"
#include "Combat/ZSBlast.h"
#include "NiagaraSystem.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Combat/ZSHealthComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Components/BrushComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UI/ZSHUD.h"
#include "Components/PointLightComponent.h"
#include "Core/ZSGameUserSettings.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSSeal"

static TAutoConsoleVariable<float> CVarSealMen(TEXT("zs.Seal.Men"), 0.95f, TEXT("SEAL raid: the share of the posts that need not be held that have a man at them tonight (others are empty: never quite the same raid twice)."));
static TAutoConsoleVariable<float> CVarSealToughness(TEXT("zs.Seal.Toughness"), 1.f, TEXT("SEAL raid: the fighters' health, times the garrison's (zs.Raid.EnemyHealth)."));
static TAutoConsoleVariable<float> CVarSealAim(TEXT("zs.Seal.Aim"), 0.46f, TEXT("SEAL raid: the chance that a fighter's aimed shot at 15 m is on target."));
static TAutoConsoleVariable<float> CVarSealShot(TEXT("zs.Seal.Shot"), 34.f, TEXT("SEAL raid: what one of their rounds does to you (100 is all you have)."));
static TAutoConsoleVariable<int32> CVarSealHardcore(TEXT("zs.Seal.Hardcore"), -1, TEXT("SEAL raid: 1 = hardcore opposition, 0 = standard, -1 = as chosen at the briefing. Read as they spawn."));
static bool Hardcore()
{
	const int32 V = CVarSealHardcore.GetValueOnGameThread();
	return V >= 0 ? V != 0 : UZSGameUserSettings::Get()->bHardcoreRaid;
}
static TAutoConsoleVariable<int32> CVarSealAimed(TEXT("zs.Seal.AimedShooters"), 5, TEXT("SEAL raid: how many of them at once shoot to hit any one man."));
static TAutoConsoleVariable<float> CVarSealRegenDelay(TEXT("zs.Seal.RegenDelay"), 10.f, TEXT("SEAL raid: seconds out of the fire before your health starts to come back."));
static TAutoConsoleVariable<float> CVarSealRegenRate(TEXT("zs.Seal.RegenRate"), 5.f, TEXT("SEAL raid: health a second once it does."));
static TAutoConsoleVariable<float> CVarSealHeloEta(TEXT("zs.Seal.HeloEta"), 95.f, TEXT("SEAL raid: seconds from marking the pad to the helicopter's wheels touching."));

namespace
{
	const TCHAR* GIntelNames[] = { TEXT("PHONE"), TEXT("HARD DRIVE"), TEXT("ROUTE MAPS") };
	float FlatDist(const FVector& A, const FVector& B) { return float(FVector::Dist2D(A, B)); }

	// Where the Quartermaster sleeps, with his records beside him: another house every raid. The study's own places come with the valley
	// (its desk is built there); the other two rooms get a low table with his things on it.
	struct FHideout { const TCHAR* Label; const TCHAR* Spoken; FVector2D Room, Half; float Z; FVector2D Table, Stand, Boss; float BossYaw; FVector GuardA, GuardB; };
	const FHideout GHideouts[] = {
		{ TEXT("MAIN HOUSE"), TEXT("the main house, upstairs"), { 11860.f, -314.f }, { 420.f, 310.f }, 1442.f, {}, {}, {}, 0.f, FVector::ZeroVector, FVector::ZeroVector },
		{ TEXT("GUEST HOUSE"), TEXT("the guest house, north-west corner"), { 12200.f, -2225.f }, { 250.f, 255.f }, 1112.f, { 12150.f, -2135.f }, { 12240.f, -2210.f }, { 12080.f, -2055.f }, -45.f,
			FVector(12150.f, -1700.f, 1142.f), FVector(12640.f, -2340.f, 1142.f) },
		{ TEXT("BARRACKS"), TEXT("the barracks, back room"), { 9200.f, -2405.f }, { 220.f, 270.f }, 1112.f, { 9200.f, -2405.f }, { 9265.f, -2320.f }, { 9245.f, -2570.f }, 80.f,
			FVector(9300.f, -1650.f, 1142.f), FVector(8760.f, -1700.f, 1142.f) } };
	constexpr int32 Hideouts = UE_ARRAY_COUNT(GHideouts);
}

static TAutoConsoleVariable<int32> CVarSealHideout(TEXT("zs.Seal.Hideout"), -1, TEXT("SEAL raid: where the Quartermaster and his records are: 0 the main house, 1 the guest house, 2 the barracks, -1 drawn anew each raid."));

static TAutoConsoleVariable<int32> CVarSealOperation(TEXT("zs.Seal.Operation"), -1, TEXT("SEAL raid: 0 COLD LANTERN (the records), 1 NIGHT HERON (bring the doctor home), -1 as chosen at the briefing."));
int32 AZSGameMode_Seal::Operation = 0;
bool AZSGameMode_Seal::IsRescue()
{
	const int32 V = CVarSealOperation.GetValueOnGameThread();
	return (V >= 0 ? V : Operation) == 1;
}

int32 AZSGameMode_Seal::GetOperation() { const int32 V = CVarSealOperation.GetValueOnGameThread(); return FMath::Clamp(V >= 0 ? V : Operation, 0, Operations - 1); }
const TCHAR* AZSGameMode_Seal::OperationTitle()
{
	static const TCHAR* T[] = { TEXT("COLD LANTERN"), TEXT("NIGHT HERON"), TEXT("PAPER KITE"), TEXT("LONG DUSK"), TEXT("STILL WATER"), TEXT("AMBER WARD") };
	return T[GetOperation()];
}
const TCHAR* AZSGameMode_Seal::OperationPlace() { const int32 O = GetOperation(); return O == 5 ? TEXT("KUWAIT, 1991") : O == 4 ? TEXT("NORTHERN RUSSIA") : O == 3 ? TEXT("THE GULF COAST") : O == 2 ? TEXT("NORTHERN AFGHANISTAN") : TEXT("EASTERN AFGHANISTAN"); }
const TCHAR* AZSGameMode_Seal::OperationClock() { const int32 O = GetOperation(); return O == 5 ? TEXT("11:30") : O == 4 ? TEXT("01:50") : O == 3 ? TEXT("18:52") : O == 2 ? TEXT("10:40") : AZSRaidTerrain::SealClockText(); }
const TCHAR* AZSGameMode_Seal::OperationWon()
{
	static const TCHAR* T[] = { TEXT("INTEL SECURED"), TEXT("THE DOCTOR IS SAFE"), TEXT("THE CITY IS SAFE"), TEXT("BOTH RIFLES DOWN"), TEXT("THE COLONEL IS DEAD"), TEXT("THE WARDS ARE SAFE") };
	return T[GetOperation()];
}
const TCHAR* AZSGameMode_Seal::OperationLevel() { const int32 O = GetOperation(); return O == 5 ? TEXT("game=Hosp") : O == 4 ? TEXT("game=Lake") : O == 3 ? TEXT("game=Roof") : O == 2 ? TEXT("game=City") : TEXT("game=Seal"); }

// In the corner of the room furthest from the man himself and from the door side: on the floor, his back to the wall.
void AZSGameMode_Seal::SpawnDoctor()
{
	if (!IsRescue() || Doctor) { return; }
	const FHideout& H = GHideouts[Hideout()];
	const FVector Boss = IsValid(Broker) ? Broker->GetActorLocation() : FVector(H.Room, H.Z);
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	FVector Best(H.Room, H.Z);
	double BestD = -1.0;
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector At(H.Room.X + H.Half.X * (i & 1 ? 0.62 : -0.62), H.Room.Y + H.Half.Y * (i & 2 ? 0.62 : -0.62), H.Z);
		FNavLocation On;
		if (!Nav || !Nav->ProjectPointToNavigation(At, On, FVector(90.f, 90.f, 90.f))) { continue; }
		const double D = FVector::Dist2D(On.Location, Boss) + 0.4 * FVector::Dist2D(On.Location, FVector(H.Stand, H.Z));
		if (D > BestD) { BestD = D; Best = On.Location; }
	}
	const float Yaw = (FVector(H.Room, H.Z) - Best).Rotation().Yaw;
	Doctor = SpawnCivilian(FVector2D(Best), Yaw, FVector2D(Best), true, TArray<FVector2D>(), 2, float(Best.Z), 0);   // (the old man of the five)
	if (Doctor) { Doctor->Hold(); }
	UE_LOG(LogZS, Log, TEXT("Seal: the doctor is held in the %s, at %s."), H.Label, *Best.ToCompactString());
}

bool AZSGameMode_Seal::DoctorAt(const FVector& Where, float Within) const
{
	return !IsRescue() || (IsValid(Doctor) && Doctor->IsAlive() && FVector::Dist2D(Doctor->GetActorLocation(), Where) < Within);
}

void AZSGameMode_Seal::TickDoctor(AZSPlayerCharacter* Me, bool bAlive)
{
	if (!IsRescue() || Stage >= EZSSealStage::Outro) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	if (!IsValid(Doctor) || !Doctor->IsAlive())
	{
		if (!Doctor) { return; }
		Radio(SquadVoice(), TEXT("Anchor, Kestrel. The doctor is dead. We lost him."));
		Finish(false, LOCTEXT("FailDoctor", "The doctor is dead. He was the only one this valley had."));
		return;
	}
	if (Stage < EZSSealStage::Exfil) { return; }
	if (DoctorBeat == 0 && Now - StageTime > 2.4 && Stage == EZSSealStage::Exfil)
	{
		DoctorBeat = 1;
		Radio(TEXT("THE DOCTOR"), TEXT("I can walk. I will stay behind you. Please, go."));
	}
	// (Left behind by a wall or a gap he cannot take: he turns up again close behind, out of your sight. At the helicopter
	// nearer than that, or it waited for ever for a man ten metres off who could not get to it.)
	const FVector P = Me->GetActorLocation();
	if (DoctorAt(P, Stage == EZSSealStage::Board ? 850.f : 1400.f)) { DoctorNear = Now; return; }
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation On;
	if (bAlive && Nav && Now - DoctorNear > 7.0 && Nav->ProjectPointToNavigation(P - Me->GetControlRotation().Vector().GetSafeNormal2D() * 650.0, On, FVector(300.f, 300.f, 400.f)))
	{
		Doctor->SetActorLocation(On.Location + FVector(0.f, 0.f, 94.f), false, nullptr, ETeleportType::TeleportPhysics);
		DoctorNear = Now;
		UE_LOG(LogZS, Log, TEXT("Seal: the doctor had fallen behind; he is with you again."));
	}
}

int32 AZSGameMode_Seal::Hideout()
{
	if (HideoutIdx < 0)
	{
		const int32 V = CVarSealHideout.GetValueOnGameThread();
		HideoutIdx = V >= 0 ? FMath::Min(V, Hideouts - 1) : FMath::RandRange(0, Hideouts - 1);
		UE_LOG(LogZS, Log, TEXT("Seal: the Quartermaster is in the %s tonight."), GHideouts[HideoutIdx].Label);
	}
	return HideoutIdx;
}

FVector AZSGameMode_Seal::IntelAt()
{
	const FHideout& H = GHideouts[Hideout()];
	if (IsValid(Doctor)) { return Doctor->GetActorLocation() - FVector(0.f, 0.f, 32.f); }
	return HideoutIdx == 0 ? AZSSealMap::Layout().Point(TEXT("intel")) : FVector(H.Table, H.Z + 60.f);
}

FVector AZSGameMode_Seal::IntelStandAt()
{
	const FHideout& H = GHideouts[Hideout()];
	if (IsValid(Doctor)) { return Doctor->GetActorLocation() - FVector(0.f, 0.f, 90.f); }
	return HideoutIdx == 0 ? AZSSealMap::Layout().Point(TEXT("intel_stand")) : FVector(H.Stand, H.Z);
}

FVector AZSGameMode_Seal::SearchGoal()
{
	if (bHideoutKnown || SearchIdx < 0) { return IntelStandAt(); }
	return FVector(GHideouts[SearchIdx].Room, GHideouts[SearchIdx].Z);
}

// Which house to look in: the nearest one nobody has looked in yet, until his is found.
void AZSGameMode_Seal::PointAtHideout(const FVector& From)
{
	if (bHideoutKnown)
	{
		const FHideout& H = GHideouts[Hideout()];
		SetObjective(FText::Format(IsRescue() ? LOCTEXT("ObjFree", "Free the doctor in {0}") : LOCTEXT("ObjTake", "Take the records from {0}"), FText::FromString(H.Spoken)), FText::FromString(H.Label), IntelAt() + FVector(0.f, 0.f, 60.f));
		return;
	}
	int32 Best = -1;
	double BestD = 1e18;
	for (int32 i = 0; i < Hideouts; ++i)
	{
		const double D = FVector::DistSquared(From, FVector(GHideouts[i].Room, GHideouts[i].Z));
		if (!(Searched & (1 << i)) && D < BestD) { BestD = D; Best = i; }
	}
	SearchIdx = Best < 0 ? Hideout() : Best;
	const FHideout& H = GHideouts[SearchIdx];
	SetObjective(IsRescue() ? LOCTEXT("ObjSearch2", "Find the Quartermaster and the doctor he holds") : LOCTEXT("ObjSearch", "Find the Quartermaster and his records"), FText::FromString(H.Label), FVector(H.Room, H.Z + 120.f));
}

void AZSGameMode_Seal::TickSearch(const FVector& P, bool bAlive)
{
	if (bHideoutKnown || !bAlive) { return; }
	for (int32 i = 0; i < Hideouts; ++i)
	{
		const FHideout& H = GHideouts[i];
		if ((Searched & (1 << i)) || FMath::Abs(P.X - H.Room.X) > H.Half.X || FMath::Abs(P.Y - H.Room.Y) > H.Half.Y || FMath::Abs(P.Z - 90.f - H.Z) > 150.f) { continue; }
		Searched |= 1 << i;
		if (i == Hideout())
		{
			bHideoutKnown = true;
			Radio(SquadVoice(), IsRescue() ? TEXT("This is the room. The doctor is in the corner, alive.") : TEXT("This is his room. Records are on the table."));
		}
		else
		{
			// (With one left there is nothing more to look for: that is where he is.)
			int32 Left = 0;
			for (int32 k = 0; k < Hideouts; ++k) { Left += (Searched & (1 << k)) ? 0 : 1; }
			bHideoutKnown = Left == 1;
			Radio(SquadVoice(), FString::Printf(TEXT("%s is clear. He is not here.%s"), i == 0 ? TEXT("Main house") : i == 1 ? TEXT("Guest house") : TEXT("Barracks"),
				bHideoutKnown ? *FString::Printf(TEXT(" That leaves %s."), GHideouts[Hideout()].Spoken) : TEXT(" Next one.")));
		}
		UE_LOG(LogZS, Log, TEXT("Seal: looked in the %s: %s."), H.Label, i == HideoutIdx ? TEXT("his") : TEXT("empty"));
		PointAtHideout(P);
	}
}

// His things, in the rooms that are not the study: a low table, the laptop with the records and his papers.
void AZSGameMode_Seal::DressHideout()
{
	const FHideout& H = GHideouts[Hideout()];
	if (HideoutIdx == 0) { return; }
	struct FThing { const TCHAR* Mesh; FVector Off; float Yaw; bool bSolid; };
	const FThing Things[] = { { TEXT("SM_table_low"), FVector::ZeroVector, 4.f, true }, { TEXT("SM_laptop"), FVector(24.f, -22.f, 53.f), 200.f, false },
		{ TEXT("SM_documents"), FVector(-22.f, 12.f, 53.f), 30.f, false }, { TEXT("SM_documents"), FVector(95.f, -70.f, 3.f), 160.f, false } };
	for (const FThing& T : Things)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(H.Table, H.Z) + T.Off, FRotator(0.f, T.Yaw, 0.f), SP);
		if (!A) { continue; }
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		A->SetMobility(EComponentMobility::Movable);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Props/%s.%s"), T.Mesh, T.Mesh), nullptr, LOAD_NoWarn | LOAD_Quiet));
		C->SetCollisionEnabled(T.bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

AZSGameMode_Seal::AZSGameMode_Seal()
{
	// (More ground to go round on than a compound: they start sooner, from further off, and a second man need not wait long.)
	FlankAfterHere = 3.f;
	FlankGapHere = 9.f;
	FlankFarHere = 7000.f;
}

static TAutoConsoleVariable<float> CVarSealNavCell(TEXT("zs.Seal.NavCell"), 12.f, TEXT("SEALs: how fine the walking map is by the lake and in the hospital, cm a cell (0 = the usual 19)."));

void AZSGameMode_Seal::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// (As 1947 does: the sandbox mode's own setup, not the desert raid's, then this raid's own ground.)
	AZSGameMode_Sandbox::InitGame(MapName, Options, ErrorMessage);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AZSSealMap::SetPlace(GetPlace());
	UZSGameUserSettings::bCombatLoadNow = UZSGameUserSettings::Get()->bCombatLoad;
	AZSRaidTerrain::SetWarTheatre(false);
	AZSRaidTerrain::SetSealTheatre(true);
	AZSRaidTerrain::SetNightVision(false);
	AZSRaidTerrain::SetPortrait(false);
	ZSRaidGunFX::StartEffects(this);
	// The men's legs, read and ready before anyone sets foot on the ground: asked for only as the team jumped off, they
	// came ten seconds late, and those ten seconds were on the old set, whose feet slide.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Tries = 0](float) mutable { return !ZSMotionMatch::Prepare() && ++Tries < 20000; }));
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
		// (Real rooms, by the lake and in the hospital: on a 19 cm grid an ordinary door is open or shut according to how it lies on the grid.)
		WasCell = Def->GetCellSize(ENavigationDataResolution::Default);
		const float Cell = GetPlace() >= 3 && CVarSealNavCell.GetValueOnGameThread() > 1.f ? CVarSealNavCell.GetValueOnGameThread() : WasCell;
		Def->SetCellSize(ENavigationDataResolution::Default, Cell);
		for (TActorIterator<ARecastNavMesh> It(World); It; ++It) { It->SetAgentMaxStepHeight(ENavigationDataResolution::Default, 50.f); It->AgentRadius = 34.f; It->SetCellSize(ENavigationDataResolution::Default, Cell); }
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
	// (The rockets, the arms store: the first big blast loaded and compiled its fireball in the fight and stopped the game for
	// a second.)
	ZSBlast::Preload(KeptAssets);
	ZSSealKit::Preload(ZSSealKit::Current(this), KeptAssets);
#if WITH_EDITOR
	{
		TArray<UNiagaraSystem*> Fx;
		for (const TObjectPtr<UObject>& O : KeptAssets) { if (UNiagaraSystem* N = Cast<UNiagaraSystem>(O.Get())) { Fx.Add(N); N->PollForCompilationComplete(true); } }
		for (UNiagaraSystem* N : Fx) { N->WaitForCompilationComplete(false, false); }
		UE_LOG(LogZS, Log, TEXT("Seal: %d blast effects ready."), Fx.Num());
	}
#endif
	// (Everybody's body and gun off the disk now, not when he is first seen.)
	for (int32 i = ZSCharacterCatalog::SealBody; i < ZSCharacterCatalog::SealBodyEnd; ++i) { if (!ZSCharacterCatalog::BelongsIn(i, GetPlace())) { continue; } if (USkeletalMesh* M = ZSCharacterCatalog::LoadBody(i)) { KeptAssets.Add(M); } }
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
		GS->OperationName = FString(TEXT("OPERATION ")) + OperationTitle();
		GS->InsertionPlace = TEXT("EASTERN AFGHANISTAN");
		GS->InsertionClock = AZSRaidTerrain::IsSealDust() ? TEXT("15:06 LOCAL") : AZSRaidTerrain::IsSealNight() ? TEXT("04:18 LOCAL") : AZSRaidTerrain::GetSealHour() == 1 ? TEXT("17:24 LOCAL") : TEXT("05:52 LOCAL");
	}
}

void AZSGameMode_Seal::EndPlay(const EEndPlayReason::Type Reason)
{
	if (WasCell > 0.f) { GetMutableDefault<ARecastNavMesh>()->SetCellSize(ENavigationDataResolution::Default, WasCell); }
	if (WasStep > 0.f) { GetMutableDefault<ARecastNavMesh>()->SetAgentMaxStepHeight(ENavigationDataResolution::Default, WasStep); GetMutableDefault<ARecastNavMesh>()->AgentRadius = WasRadius; }
	AZSRaidTerrain::SetSealTheatre(false);
	// (Left from the pause page, or the window closed: what he learned is his all the same.)
	if (UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this)) { P->SaveEarned(); }
	Super::EndPlay(Reason);
}

static TAutoConsoleVariable<int32> CVarSealXPTest(TEXT("zs.Seal.XPTest"), 0, TEXT("SEAL raid, tests (with -ZSNoSave): every man down is worth this much XP instead of 40 (0 = off)."));

void AZSGameMode_Seal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CountXP();
}

void AZSGameMode_Seal::CountXP()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this);
	if (!GS || !P) { return; }
	if (GS->LevelBefore == 0) { GS->LevelBefore = P->GetLevel(); }
	if (GS->KillsByYou <= KillsPaid || IsMissionOver()) { return; }
	const int32 New = GS->KillsByYou - KillsPaid;
	KillsPaid = GS->KillsByYou;
	int32 Worth = FMath::RoundToInt32(New * ZSSealMenus::KillXP * ZSSealProgress::Multiplier(P->GetPrestige()));
	XPGiven += Worth;
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		// The gun in his hands learns too, and what it opens is said at once.
		const AZSWeaponBase* Gun = Me->GetWeaponComponent() ? Me->GetWeaponComponent()->GetCurrentWeapon() : nullptr;
		const FName Id = Gun && ZSSealGuns::FindGun(Gun->ItemId) ? Gun->ItemId : NAME_None;
		int32 Each = 100;
#if !UE_BUILD_SHIPPING
		if (CVarSealXPTest.GetValueOnGameThread() > 0 && FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave"))) { Each = CVarSealXPTest.GetValueOnGameThread(); }
#endif
		const int32 Before = P->GetWeaponLevel(Id);
		if (!Id.IsNone() && P->EarnGunXP(Id, FMath::RoundToInt32(New * Each * ZSSealProgress::Multiplier(P->GetPrestige()))) > 0)
		{
			const int32 GunNow = P->GetWeaponLevel(Id);
			FString Opens;
			for (int32 L = Before; L < GunNow; ) { FString One; const int32 At = ZSSealProgress::NextPart(Id, L, One); if (At <= 0 || At > GunNow) { break; } Opens += (Opens.IsEmpty() ? TEXT("") : TEXT(", ")) + One; L = At; }
			const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Id);
			const FString Name = E ? E->DisplayName.ToString().ToUpper() : Id.ToString();
			AZSHUD::Toast(Me, FText::FromString(Name + FString::Printf(TEXT("  GUN LEVEL %d"), GunNow) + (Opens.IsEmpty() ? FString() : TEXT("   OPEN: ") + Opens)));
			UE_LOG(LogZS, Log, TEXT("Seal: GUN LEVEL: %s is level %d. Opens: %s"), *Id.ToString(), GunNow, Opens.IsEmpty() ? TEXT("nothing") : *Opens);
		}
	}
#if !UE_BUILD_SHIPPING
	if (CVarSealXPTest.GetValueOnGameThread() > 0 && FParse::Param(FCommandLine::Get(), TEXT("ZSNoSave"))) { Worth = New * CVarSealXPTest.GetValueOnGameThread(); }
#endif
	const int32 Was = P->GetLevel();
	const double Now = GetWorld()->GetTimeSeconds();
	GS->XPPop = (Now - GS->XPPopTime < 1.6 ? GS->XPPop : 0) + Worth;
	GS->XPPopTime = Now;
	if (P->EarnXP(Worth) > 0)
	{
		GS->LevelMade = P->GetLevel();
		GS->LevelTime = Now + 0.5;      // (after the shot, not over it)
		GS->bNewRank = FCString::Strcmp(ZSSealMenus::RankName(Was), ZSSealMenus::RankName(GS->LevelMade)) != 0;
		if (USoundBase* S = UZSVoices::Sound(TEXT("ZS_LevelUp"), TEXT("/Game/ZS/Audio/UI")))
		{
			FTimerHandle H;
			TWeakObjectPtr<USoundBase> Keep(S);
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, Keep]() { if (Keep.IsValid()) { UGameplayStatics::PlaySound2D(this, Keep.Get(), 0.8f); } }), 0.5f, false);
		}
		UE_LOG(LogZS, Log, TEXT("Seal: LEVEL UP in the raid: level %d (%s), %d XP so far."), GS->LevelMade, ZSSealMenus::RankName(GS->LevelMade), XPGiven);
	}
}

TArray<FZSInventoryWeapon> AZSGameMode_Seal::GetLoadoutWeapons() const
{
	TArray<FZSInventoryWeapon> Out;
	auto Add = [&Out, this](const TCHAR* Id)
	{
		const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(FName(Id));
		if (!E) { return; }
		FZSInventoryWeapon W;
		W.ItemId = FName(Id);
		W.Attachments = ZSSealGuns::Fitted(this, W.ItemId);
		Out.Add(W);
	};
	Add(*ZSSealGuns::Primary(this).ToString());
	Add(*ZSSealGuns::Sidearm(this).ToString());
	return Out;
}

FName AZSGameMode_Seal::FighterGun(const FString& Kind) const
{
	if (Kind == TEXT("svd")) { return TEXT("SF_SVD"); }
	if (Kind == TEXT("pkm")) { return TEXT("SF_PKM"); }
	if (Kind == TEXT("rpg")) { return TEXT("SF_RPG"); }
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
	const FMate Mates[] = { { TEXT("Mako"), ZSCharacterCatalog::MarksmanBody, TEXT("SF_DMR"), FVector2D(-230.f, -270.f) }, { TEXT("Brick"), ZSCharacterCatalog::SealBody + 1, TEXT("SF_LMG"), FVector2D(-230.f, 270.f) },
		{ TEXT("Doc"), ZSCharacterCatalog::CorpsmanBody, TEXT("SF_SCAR"), FVector2D(-480.f, 0.f) } };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Mates); ++i)
	{
		const FMate& M = Mates[i];
		const FString On = MateWears(i);
		if (AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Seal, SquadStartPlace(i) + FVector(0.f, 0.f, 50.f), Me->GetActorRotation().Yaw, On.IsEmpty() ? M.Body : ZSCharacterCatalog::KitBody, M.Gun, FText::FromString(M.Name), false, 1.f, On))
		{
			S->SetFollow(Me, M.Offset);
			Me->GetCapsuleComponent()->IgnoreActorWhenMoving(S, true);
			S->GetCapsuleComponent()->IgnoreActorWhenMoving(Me, true);
			Squad.Add(S);
		}
	}
}

int32 AZSGameMode_Seal::PickFighterBody(const FZSSealPost& Post, bool bPatrol)
{
	// (Round 6: who stands where is drawn like cards, so the same man is not seen twice until all fourteen have been out.)
	if (FighterDeck.Num() == 0)
	{
		for (int32 i = 0; i < ZSCharacterCatalog::FighterBodies; ++i) { FighterDeck.Insert(i, FMath::RandRange(0, FighterDeck.Num())); }
	}
	return ZSCharacterCatalog::Fighter(FighterDeck.Pop());
}

AZSRaidSoldier* AZSGameMode_Seal::SpawnFighter(const FZSSealPost& Post, bool bPatrol)
{
	const bool bInner = Post.Is(TEXT('i'));
	const int32 Who = PickFighterBody(Post, bPatrol);
	AZSRaidSoldier* S = SpawnSoldier(EZSRaidTeam::Hostile, Post.At, Post.Yaw, Who, FighterGun(Post.Gun), LOCTEXT("Fighter", "Fighter"), false,
		CVarSealToughness.GetValueOnGameThread() * (bInner ? 1.25f : 1.f));
	if (!S)
	{
		return nullptr;
	}
	S->BaseHitChance = CVarSealAim.GetValueOnGameThread() * (bInner ? 1.2f : 1.f) * (Hardcore() ? 1.f : 0.7f) * (AZSRaidTerrain::IsSealNight() ? 0.8f : AZSRaidTerrain::IsSealDust() ? 0.85f : 1.f);
	S->ShotDamage = CVarSealShot.GetValueOnGameThread() * (Hardcore() ? 1.f : 0.75f) * (Post.Gun == TEXT("svd") ? 1.6f : 1.f);
	if (!bPatrol)
	{
		S->SetGuardPost(S->GetFeetLocation(), Post.Yaw);
		S->bHoldsPost = Post.Is(TEXT('h')) || Post.Is(TEXT('l'));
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
	int32 OwnGuards = 0;
	for (FZSSealPost P : L.Posts)
	{
		// (The two who sleep upstairs in the main house go where he goes.)
		if (Hideout() != 0 && P.Is(TEXT('i')) && !P.Is(TEXT('r')) && P.At.Z > 1400.f && OwnGuards < 2)
		{
			P.At = OwnGuards++ == 0 ? GHideouts[HideoutIdx].GuardA : GHideouts[HideoutIdx].GuardB;
		}
		if (!P.Is(TEXT('h')) && !P.Is(TEXT('i')) && FMath::FRand() > Share)
		{
			continue;
		}
		if (AZSRaidSoldier* S = SpawnFighter(P, false))
		{
			Garrison.Add(S);
			if (P.Is(TEXT('b'))) { Reserve.Add(S); }
			if (P.Is(TEXT('g'))) { GateGuards.Add(S); }
			if (P.Is(TEXT('t'))) { TrackPost.Add(S); }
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
			P.Body = FMath::RandRange(0, 7);
			if (AZSRaidSoldier* S = SpawnFighter(P, true))
			{
				S->SetGuardPost(S->GetFeetLocation(), 0.f);
				S->SetPatrol(Route);
				Garrison.Add(S);
			}
		}
	}
	const bool bStudy = Hideout() == 0;
	const FVector At = (bStudy ? L.Point(TEXT("boss")) : FVector(GHideouts[HideoutIdx].Boss, GHideouts[HideoutIdx].Z)) + FVector(0.f, 0.f, 40.f);
	const float AtYaw = bStudy ? L.PointYaw(TEXT("boss")) : GHideouts[HideoutIdx].BossYaw;
	DressHideout();
	Broker = SpawnSoldier(EZSRaidTeam::Hostile, At, AtYaw, ZSCharacterCatalog::CommanderBody, TEXT("SF_AK"), LOCTEXT("Commander", "The Quartermaster"), true, 1.6f);
	if (Broker)
	{
		Broker->SetGuardPost(Broker->GetFeetLocation(), AtYaw);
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
	// (Busy when the team comes by, as filmed: two at their hoes, two over tea, a man talking to the elder on his stick, a woman at her dough and the shopkeeper.)
	static const uint8 Jobs[] = { 3, 1, 6, 2, 3, 5, 1, 4 };
	int32 n = -1;
	FVector2D Friend = FVector2D::ZeroVector;
	for (FZSSealCivilian C : AZSSealMap::Layout().Civilians)
	{
		++n;
		if (n == 2) { Friend = C.Home; C.Yaw = 90.f; }
		if (n == 3) { C.Home = Friend + FVector2D(15.f, 135.f); C.Yaw = -90.f; }
		if (AZSRaidCivilian* A = SpawnCivilian(C.Home, C.Yaw, C.Shelter, C.bStays, TArray<FVector2D>(), C.Look, AZSSealMap::HeightAt(C.Home.X, C.Home.Y), n < UE_ARRAY_COUNT(Jobs) ? Jobs[n] : 0))
		{
			Civilians.AddUnique(A);
		}
	}
	int32 Beasts = 0;
	for (const FZSSealBeast& B : AZSSealMap::Layout().Animals)
	{
		if (B.Kind == TEXT("hen") && AZSRaidTerrain::IsSealNight()) { continue; }   // (they roost)
		const FTransform Where(FRotator(0.f, B.Yaw, 0.f), B.At, FVector(B.Size));
		if (AZSSealAnimal* A = GetWorld()->SpawnActorDeferred<AZSSealAnimal>(AZSSealAnimal::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			A->Kind = FName(*B.Kind);
			A->Place = B.Place;
			A->Stray = B.Stray;
			A->FinishSpawning(Where);
			Beasts += IsValid(A) ? 1 : 0;
		}
	}
	// (Vultures want warm air under them: none in the dark, none in the dust wind.)
	if (!AZSRaidTerrain::IsSealNight() && !AZSRaidTerrain::IsSealDust()) { GetWorld()->SpawnActor<AZSSealBirds>(); }
	UE_LOG(LogZS, Log, TEXT("Seal: %d civilians in the village, %d animals."), Civilians.Num(), Beasts);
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
		if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidPeople"))) { SpawnCivilians(); }
		UE_LOG(LogZS, Log, TEXT("Seal: empty valley (no garrison, no squad, no mission)."));
		return;
	}
#endif
	AimedShootersHere = FMath::Max(1, CVarSealAimed.GetValueOnGameThread() - (Hardcore() ? 0 : 1));
	SpawnGarrison();
	SpawnCivilians();
	SpawnDoctor();
	SpawnSquad();
	bSquadHeadingSet = false;
	// (The door gun has been over the post at the ford: nobody is left standing 45 m from where a helicopter just put down.)
	// (Unless he told it to hold: then they are his, and they are coming.)
	for (AZSRaidSoldier* S : TrackPost)
	{
		if (DoorCall != 2 && IsValid(S) && S->IsFit()) { S->TakeDamage(5000.f, FDamageEvent(), nullptr, nullptr); }
	}
	for (AZSRaidSoldier* S : Squad)
	{
		if (S) { S->SetRiding(false); }
	}
	GS->SquadTotal = Squad.Num();
	GS->Phase = EZSRaidPhase::Approach;
	// The main house's front door, shut.
	if (const TArray<double>* D = AZSSealMap::Layout().Points.Find(TEXT("frontdoor")); D && D->Num() >= 5 && !FrontDoor)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		DoorShut = float((*D)[3]);
		DoorOpen = float((*D)[4]);
		FrontDoor = GetWorld()->SpawnActor<AStaticMeshActor>(FVector((*D)[0], (*D)[1], (*D)[2]), FRotator(0.f, DoorShut, 0.f), SP);
		if (FrontDoor)
		{
			UStaticMeshComponent* C = FrontDoor->GetStaticMeshComponent();
			FrontDoor->SetMobility(EComponentMobility::Movable);
			C->SetCanEverAffectNavigation(false);
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Seal/Arch/SM_door_leaf_big.SM_door_leaf_big"), nullptr, LOAD_NoWarn | LOAD_Quiet));
			// (Rounds and eyes stop at it; nobody is ever held up by it.)
			C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			C->SetCollisionResponseToAllChannels(ECR_Block);
			C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		}
	}
	// The three extra pieces of intel lying in the houses.
	const TCHAR* const Mesh[] = { TEXT("SM_laptop"), TEXT("SM_laptop"), TEXT("SM_documents") };
	const TArray<FZSSealLoot>& Loot = AZSSealMap::Layout().Loot;
	for (int32 i = 0; i < Loot.Num() && i < 3; ++i)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Loot[i].At + FVector(0.f, 0.f, i == 2 && Hideout() == 2 ? 55.f : 2.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), SP);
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
	// (With the orders read this was done behind the card: here it would stop the picture as his boots touch the ground.)
	if (GEngine && CardBeat < 4) { GEngine->ForceGarbageCollection(true); }
	SleepValley(false);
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
		if (AZSRaidTerrain::IsSealNight())
		{
			AZSRaidTerrain::SetNightVision(true);
			AZSHUD::Toast(UGameplayStatics::GetPlayerPawn(this, 0), LOCTEXT("NvgHint2", "[N] OR HOLD D-PAD DOWN: NIGHT VISION"));
		}
		SetObjective(LOCTEXT("ObjFields", "Move up through the fields to the village"), LOCTEXT("LblVillage", "VILLAGE"), L.Point(TEXT("village")) + FVector(0.f, 0.f, 150.f));
		Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. You're on the ground. Village is north. Up the track is quick and open. The orchard on your left is slow, and quiet."));
		break;
	case EZSSealStage::Village:
		SetObjective(LOCTEXT("ObjVillage", "Push through the village to the compound gate"), LOCTEXT("LblGate", "GATE"), L.Point(TEXT("gate")) + FVector(0.f, 0.f, 180.f));
		CodeWord(TEXT("GRANITE"), TEXT("in the village"));
		break;
	case EZSSealStage::Compound:
		GS->Phase = EZSRaidPhase::Assault;
		if (GS->Tally.GateTime < 0.f) { GS->Tally.GateTime = GS->MissionTime; }
		bQuietIn = !bAlarm;
		if (bQuietIn) { CodeWord(TEXT("COPPER"), TEXT("inside the wall, and nobody knows")); }
		else { CodeWord(TEXT("COPPER"), TEXT("inside the wall")); }
		PointAtHideout(UGameplayStatics::GetPlayerPawn(this, 0) ? UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation() : L.Point(TEXT("gate")));
		Radio(TEXT("ANCHOR"), bHideoutKnown ? FString::Printf(TEXT("Copy COPPER. He is in %s. Radio mast is in the north-west corner, arms store by the east gate. Your call, Kestrel."), GHideouts[Hideout()].Spoken)
			: FString(TEXT("Copy COPPER. He moves every night: main house, guest house or barracks. Check them all. Radio mast in the north-west corner, arms store by the east gate.")));
		break;
	case EZSSealStage::Exfil:
		GS->Phase = EZSRaidPhase::Exfil;
		GS->bIntelTaken = true;
		if (GS->Tally.JackpotTime < 0.f) { GS->Tally.JackpotTime = GS->MissionTime; }
		HeloDue = -1.0;
		GS->MuleEta = -1.f;
		WavesSent = 0;
		NextWave = StageTime + 6.0;
		if (IsValid(Doctor)) { Doctor->Free(UGameplayStatics::GetPlayerPawn(this, 0)); DoctorNear = GetWorld()->GetTimeSeconds(); }
		SetObjective(IsRescue() ? LOCTEXT("ObjExfil2", "Bring the doctor to the farm across the gully and mark the pad") : LOCTEXT("ObjExfil", "Get to the farm across the gully and mark the pad"), LOCTEXT("LblPz", "FARM"), L.Point(TEXT("mark")) + FVector(0.f, 0.f, 150.f));
		CodeWord(TEXT("JACKPOT"), IsRescue() ? TEXT("the doctor is with us") : TEXT("the intel is in hand"));
		Radio(TEXT("KESTREL ONE"), IsRescue() ? TEXT("Anchor, Kestrel. JACKPOT. We have the doctor and he can walk. Coming out east.") : TEXT("Anchor, Kestrel. JACKPOT. We have the records. Coming out east."));
		break;
	case EZSSealStage::Hold:
	{
		// Violet smoke on the pad for Longbow, and a man waving him in.
		const FVector Pad = L.Point(TEXT("mark"));
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		const FVector Can(Pad.X, Pad.Y, AZSSealMap::HeightAt(Pad.X, Pad.Y));
		Marker = AZSSealSmoke::Marker(GetWorld(), Can, FLinearColor(0.36f, 0.10f, 0.46f), CVarSealHeloEta.GetValueOnGameThread() + 14.f);
		if (AZSRaidTerrain::IsSealNight())
		{
			// (Smoke is no use in the dark: a strobe on the pad as well.)
			AActor* Holder = GetWorld()->SpawnActor<AActor>();   // (not on the game mode: the engine hides that one, and every light on it with it. 1 Jan 2027: neither was ever seen.)
			Strobe = NewObject<UPointLightComponent>(Holder ? Holder : static_cast<AActor*>(this));
			if (Holder) { Holder->SetRootComponent(Strobe); }
			Strobe->SetUsingAbsoluteLocation(true);
			Strobe->SetCastShadows(false);
			Strobe->SetAttenuationRadius(900.f);
			Strobe->SetLightColor(FLinearColor(0.75f, 0.85f, 1.f));
			Strobe->SetIntensity(0.f);
			Strobe->RegisterComponent();
			Strobe->SetWorldLocation(Can + FVector(0.f, 0.f, 25.f));
			// (The bulb itself: a light on the ground alone is lost at forty metres.)
			UStaticMeshComponent* Bulb = NewObject<UStaticMeshComponent>(Strobe->GetOwner());
			Bulb->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			Bulb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bulb->SetCastShadow(false);
			Bulb->SetupAttachment(Strobe);
			Bulb->SetRelativeScale3D(FVector(0.09f));
			Bulb->SetVisibility(false);
			Bulb->RegisterComponent();
			if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_LampGlow.M_ZS_LampGlow"))) { Bulb->SetMaterial(0, Glow); }
		}
		Film(TEXT("SignalUp"), 1, Pawn ? Pawn->GetActorLocation() : Pad, 3000.f);
		HeloDue = StageTime + CVarSealHeloEta.GetValueOnGameThread();
		NextWave = StageTime + 5.0;
		HoldAttacks = 0;
		SetObjective(LOCTEXT("ObjHold", "Hold the farm until Longbow is down"), LOCTEXT("LblHold", "PAD"), L.Point(TEXT("extract")) + FVector(0.f, 0.f, 150.f));
		CodeWord(TEXT("PORCHLIGHT"), TEXT("the pad is marked"));
		Radio(TEXT("LONGBOW"), FString(AZSRaidTerrain::IsSealNight() ? TEXT("Longbow has your strobe. ") : TEXT("Longbow sees violet smoke. ")) + FString::Printf(TEXT("%d seconds. They will come from every side, Kestrel. Use the walls."), FMath::RoundToInt32(CVarSealHeloEta.GetValueOnGameThread() / 5.f) * 5));
		break;
	}
	case EZSSealStage::Board:
		GS->bMuleWaiting = true;
		GS->MuleEta = 0.f;
		SetObjective(IsRescue() ? LOCTEXT("ObjBoard2", "Get the doctor aboard") : LOCTEXT("ObjBoard", "Get aboard"), LOCTEXT("LblHelo", "LONGBOW"), BotExfilGoal() + FVector(0.f, 0.f, 150.f));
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
	const FZSCost Cost(TEXT("hidden spot"));
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Nav || !Me) { return false; }
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSealHidden), false, Me);
	for (int32 i = 0; i < 14; ++i)
	{
		FNavLocation On;
		if (!Nav->GetRandomReachablePointInRadius(Around, Radius, On) && !Nav->ProjectPointToNavigation(Around, On, FVector(600.f, 600.f, 900.f))) { continue; }
		if (FVector::Dist(On.Location, Me->GetActorLocation()) < 4500.f) { continue; }
		// (On the ground, and somewhere a man can walk to him from: a city's roofs and shut houses have a floor too, and whoever began there looked for a way out of it for ever.)
		if (On.Location.Z > AZSRaidTerrain::HeightAt(On.Location.X, On.Location.Y) + 220.0) { continue; }
		if (const ANavigationData* Data = Nav->GetDefaultNavDataInstance())
		{
			const FPathFindingResult Way = Nav->FindPathSync(FPathFindingQuery(Me, *Data, On.Location, Me->GetActorLocation() - FVector(0.0, 0.0, 88.0)));
			if (!Way.IsSuccessful() || Way.IsPartial()) { continue; }
		}
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Me->GetPawnViewLocation(), On.Location + FVector(0.f, 0.f, 140.f), ECC_Visibility, Q) || i > 10)
		{
			Out = On.Location;
			return true;
		}
	}
	return false;
}

static TAutoConsoleVariable<int32> CVarSealTruck(TEXT("zs.Seal.Truck"), 1, TEXT("SEAL raid: the men who come up the valley at the end drive up in the armed pickup (0 = on foot)."));

AZSSealTruck* AZSGameMode_Seal::SendTruck()
{
	if (CVarSealTruck.GetValueOnGameThread() == 0 || IsValid(Pickup)) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSSealTruck* T = GetWorld()->SpawnActor<AZSSealTruck>(AZSSealTruck::StaticClass(), FTransform(FVector(0.f, 0.f, -20000.f)), Params);
	if (!T || !T->Drive(TEXT("hold"), 1450.f))
	{
		if (T) { T->Destroy(); }
		return nullptr;
	}
	APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	T->SetEnemy(Me);
	TWeakObjectPtr<AZSGameMode_Seal> Self(this);
	T->OnDown = [Self](AZSRaidSoldier* S, int32 Seat)
	{
		AZSGameMode_Seal* G = Self.Get();
		AZSPlayerCharacter* P = G ? Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(G, 0)) : nullptr;
		if (!P || !IsValid(S)) { return; }
		S->SetHunter(true);
		if (Seat % 2 == 0)
		{
			S->SetPrize(P, 900.f);
			S->AssaultTo = FMath::FRandRange(900.f, 1500.f);
		}
		++G->RolesSent[Seat % 2 == 0 ? 1 : 2];
		S->AlertTo(P->GetActorLocation(), P);
	};
	Pickup = T;
	return T;
}

int32 AZSGameMode_Seal::SendWave(int32 Index, const FVector& Toward)
{
	const TArray<FZSSealWave>& Waves = AZSSealMap::Layout().Waves;
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (Waves.Num() == 0 || !Me) { return 0; }
	const FZSSealWave& W = Waves[Index % Waves.Num()];
	int32 Made = 0;
	const int32 Men = WaveMen(W.Men);
	// (The last of the four sides of the farm: they drive up. Five of the six are on the pickup, the sixth comes behind on foot.)
	AZSSealTruck* Ride = Index == 8 ? SendTruck() : nullptr;
	for (int32 i = 0; i < Men; ++i)
	{
		FVector At;
		if (Ride && i < AZSSealTruck::SeatNum)
		{
			FZSSealPost P;
			P.At = Ride->GetActorLocation() + FVector(0.f, 0.f, 260.f);
			P.Yaw = Ride->GetActorRotation().Yaw;
			P.Gun = i == AZSSealTruck::Gunner && !bCacheBlown ? TEXT("pkm") : TEXT("ak");
			if (AZSRaidSoldier* S = SpawnFighter(P, true))
			{
				Ride->Seat(S, i);
				Pursuit.Add(S);      // (from the start: the man on its gun never got down, and was never counted)
				++Made;
			}
			continue;
		}
		if (!HiddenSpot(W.At, 900.f, At)) { continue; }
		FZSSealPost P;
		P.At = At + FVector(0.f, 0.f, 40.f);
		P.Yaw = (Toward - At).Rotation().Yaw;
		P.Gun = bCacheBlown ? TEXT("ak") : (i == 0 ? TEXT("pkm") : (i == 1 && Stage == EZSSealStage::Hold && HoldAttacks % 2 == 1 ? TEXT("rpg") : TEXT("ak")));
		P.Body = FMath::RandRange(0, 7);
		if (AZSRaidSoldier* S = SpawnFighter(P, true))
		{
			S->SetHunter(true);
			// Each with something to do: the gun and the launcher stop short and work from there, every other rifle comes at you
			// in bounds under it, the rest shoot and look for a way round.
			const int32 Part = i == 0 ? 0 : (i % 2 == 0 ? 1 : 2);
			if (Part == 1)
			{
				S->SetPrize(Me, 900.f);
				S->AssaultTo = FMath::FRandRange(900.f, 1500.f);
			}
			++RolesSent[Part];
			S->AlertTo(Toward, Me);
			Pursuit.Add(S);
			++Made;
		}
	}
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->Tally.PatrolTotal += Made; }
	UE_LOG(LogZS, Log, TEXT("Seal: %d reinforcements from %s."), Made, *W.At.ToCompactString());
	return Made;
}

int32 AZSGameMode_Seal::WaveMen(int32 Full) const
{
	return bRadioCut ? FMath::Max(2, Full - 2) : Full;
}

void AZSGameMode_Seal::TickJobs(float DeltaSeconds, AZSPlayerCharacter* Me, bool bAlive)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const FZSSealLayout& L = AZSSealMap::Layout();
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation(), Mast = L.Point(TEXT("radio")), Store = L.Point(TEXT("cache"));
	if (!GS || Mast.IsNearlyZero() || Store.IsNearlyZero()) { return; }
	const bool bOpen = bAlive && Stage >= EZSSealStage::Compound && Stage <= EZSSealStage::Exfil && P.Y < 5500.f;
	GS->SideJobs.SetNum(2);
	GS->SideJobs[0] = { Mast + FVector(0.f, 0.f, 170.f), TEXT("RADIO MAST"), bOpen && !bRadioCut && RadioAt < 0.0 };
	GS->SideJobs[1] = { Store + FVector(0.f, 0.f, 150.f), TEXT("ARMS STORE"), bOpen && !bCacheSet };
	auto Near = [&P](const FVector& At, float R) { return FlatDist(P, At) < R && FMath::Abs(P.Z - At.Z) < 260.f; };
	const int32 Job = GS->SideJobs[0].bOn && Near(Mast, 230.f) ? 0 : (GS->SideJobs[1].bOn && Near(Store, 210.f) ? 1 : -1);
	if (Job >= 0)
	{
		JobHeld += DeltaSeconds;
		const float Need = Job == 0 ? 2.5f : 3.5f;
		GS->ConfirmProgress = FMath::Clamp(JobHeld / Need, 0.f, 1.f);
		GS->ProgressLabel = Job == 0 ? TEXT("CHARGE ON THE MAST") : TEXT("SETTING THE CHARGE");
		if (JobHeld >= Need)
		{
			JobHeld = 0.f;
			GS->ConfirmProgress = 0.f;
			GS->ProgressLabel.Empty();
			if (Job == 0)
			{
				RadioAt = Now + 7.0;
				Callout(NearestOfSquad(P), TEXT("Charge on the mast. Seven seconds. Move!"), 5);
			}
			else
			{
				bCacheSet = true;
				CacheAt = Now + 25.0;
				Callout(NearestOfSquad(P), TEXT("Fuse is lit. Twenty five seconds. Get out of here!"), 6);
			}
		}
	}
	else if (JobHeld > 0.f)
	{
		JobHeld = 0.f;
		GS->ConfirmProgress = 0.f;
		GS->ProgressLabel.Empty();
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (RadioAt > 0.0 && Now > RadioAt && !bRadioCut)
	{
		bRadioCut = true;
		ZSBlast::Explode(this, Mast + FVector(60.f, 0.f, 20.f), ZSBlast::EKind::Shell);
		GrenadeBlast(Mast + FVector(60.f, 0.f, 20.f), 420.f, PC, nullptr);
		// (And it comes down: it stood there as before, with its net "off the air", all the rest of the raid.)
		UStaticMesh* MastMesh = nullptr;
		if (const TArray<FTransform> Was = Map ? Map->TakeOut(TEXT("SM_antenna"), Mast, 400.f, &MastMesh) : TArray<FTransform>(); Was.Num() > 0 && MastMesh)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			MastFalling = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Was[0], Params);
			if (MastFalling)
			{
				MastFalling->SetMobility(EComponentMobility::Movable);
				MastFalling->GetStaticMeshComponent()->SetCanEverAffectNavigation(false);
				MastFalling->GetStaticMeshComponent()->SetStaticMesh(MastMesh);
				MastFalling->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				MastFalling->SetActorScale3D(Was[0].GetScale3D());
				MastAway = (Was[0].GetLocation() - P).GetSafeNormal2D();
				if (MastAway.IsNearlyZero()) { MastAway = FVector::ForwardVector; }
				MastUpright = Was[0].GetRotation();
				MastSince = Now;
			}
		}
		CodeWord(TEXT("TIN CAN"), TEXT("their radio is off the air"));
		Radio(TEXT("ANCHOR"), TEXT("Their net just went quiet. Fewer of them will know where to go."));
		UE_LOG(LogZS, Log, TEXT("Seal: the radio mast is down, %.0f s in."), GS->MissionTime);
	}
	if (MastSince > 0.0 && IsValid(MastFalling))
	{
		// (Slow to start and quick at the end, as a tall thing falls; it settles on whatever it meets a little short of flat.)
		const float K = FMath::Clamp(static_cast<float>(Now - MastSince) / 2.1f, 0.f, 1.f);
		const float Over = 84.f * K * K * K;
		const FQuat Lean(FVector::CrossProduct(FVector::UpVector, MastAway), FMath::DegreesToRadians(Over));
		MastFalling->SetActorRotation(Lean * MastUpright);
		if (K >= 1.f)
		{
			MastSince = -1.0;
			for (const float Along : { 300.f, 650.f, 1000.f })
			{
				const FVector Hits = MastFalling->GetActorLocation() + MastAway * Along;
				ZSBlast::Chunks(GetWorld(), Hits + FVector(0.f, 0.f, 20.f), FVector::UpVector, 4, 160.f, 2.f, 6.f, false);
			}
			ReportNoise(Mast, Mast, 3000.f, EZSRaidTeam::Seal, false);
			UE_LOG(LogZS, Log, TEXT("Seal: the mast is on the ground."));
		}
	}
	if (bCacheSet && !bCacheBlown && Now > CacheAt)
	{
		bCacheBlown = true;
		const FVector At = Store + FVector(0.f, 0.f, 60.f);
		ZSBlast::Explode(this, At, ZSBlast::EKind::Heavy);
		ZSBlast::Explode(this, Store + FVector(-420.f, 0.f, 40.f), ZSBlast::EKind::Heavy);
		GrenadeBlast(At, 900.f, PC, nullptr);
		if (AZSBlastFire* Fire = GetWorld()->SpawnActor<AZSBlastFire>(AZSBlastFire::StaticClass(), FTransform(Store))) { Fire->Light(2.2f, 150.f); }
		// (What was in it has gone up with it: every crate and rack stood there untouched in the fire.)
		if (Map)
		{
			int32 Went = 0;
			for (const TCHAR* Piece : { TEXT("SM_crate_ammo"), TEXT("SM_rockets_crate"), TEXT("SM_crate_stack"), TEXT("SM_weapon_rack"), TEXT("SM_jerrycans"), TEXT("SM_door_leaf"), TEXT("SM_lantern") }) 
			{
				UStaticMesh* Was = nullptr;
				const TArray<FTransform> There = Map->TakeOut(Piece, Store, 460.f, &Was);
				Went += There.Num();
				// (A few crates lie where they were thrown, burnt black.)
				if (!Was || FCString::Strcmp(Piece, TEXT("SM_crate_ammo")) != 0) { continue; }
				for (int32 i = 0; i < FMath::Min(There.Num(), 5); ++i)
				{
					const FVector Flat = (There[i].GetLocation() - Store).GetSafeNormal2D() * 60.0;
					AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(There[i].GetLocation().X + Flat.X, There[i].GetLocation().Y + Flat.Y, Store.Z + 12.0), FRotator(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(-24.f, 24.f)));
					if (!A) { continue; }
					A->SetMobility(EComponentMobility::Movable);
					UStaticMeshComponent* C = A->GetStaticMeshComponent();
					C->SetCanEverAffectNavigation(false);
					C->SetStaticMesh(Was);
					C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) { M->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.05f, 0.045f, 0.042f)); M->SetScalarParameterValue(TEXT("Saturation"), 0.1f); }
				}
			}
			// (And the room it stood in is black: clean walls round an empty floor looked as if somebody had tidied up.)
			UMaterialInterface* Soot = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Scorch.M_ZS_Scorch"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			FCollisionObjectQueryParams Walls(ECC_WorldStatic);
			for (int32 i = 0; Soot && i < 14; ++i)
			{
				const float Turn = 30.f * i;
				const FVector Dir = i < 12 ? FRotator(i % 2 ? 24.f : -4.f, Turn, 0.f).Vector() : i == 12 ? FVector(0.0, 0.0, -1.0) : FVector(0.0, 0.0, 1.0);
				FHitResult On;
				if (!GetWorld()->LineTraceSingleByObjectType(On, At, At + Dir * 700.f, Walls)) { continue; }
				const float Wide = i < 12 ? FMath::FRandRange(150.f, 230.f) : 330.f;
				const FRotator Into = FRotationMatrix::MakeFromX(-On.ImpactNormal).Rotator() + FRotator(0.f, 0.f, FMath::FRandRange(0.f, 360.f));
				if (UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(GetWorld(), Soot, FVector(45.f, Wide, Wide), On.ImpactPoint, Into, 0.f)) { D->SetFadeScreenSize(0.001f); D->SortOrder = 3; }
			}
			ZSBlast::Chunks(GetWorld(), At, FVector::UpVector, 14, 620.f, 4.f, 16.f, true);
			UE_LOG(LogZS, Log, TEXT("Seal: %d pieces of the arms store gone with it."), Went);
		}
		CodeWord(TEXT("HEARTH"), TEXT("the arms store is burning"));
		Radio(TEXT("ANCHOR"), TEXT("We can see that one from here. No heavy guns for whoever comes after you."));
		if (NextWave > 0.0) { NextWave = FMath::Max(NextWave, Now + 14.0); }   // (they run to the fire first)
		UE_LOG(LogZS, Log, TEXT("Seal: the arms store is blown, %.0f s in."), GS->MissionTime);
	}
}

AZSRaidSoldier* AZSGameMode_Seal::Film(const TCHAR* Clip, int32 Hands, const FVector& Near, float Within, float From, const FVector* Face)
{
	TArray<AZSRaidSoldier*> Men;
	for (AZSRaidSoldier* S : Squad) { if (IsValid(S) && S->IsFit() && FVector::Dist(S->GetActorLocation(), Near) < Within) { Men.Add(S); } }
	Men.Sort([&Near](const AZSRaidSoldier& A, const AZSRaidSoldier& B) { return FVector::DistSquared(A.GetActorLocation(), Near) < FVector::DistSquared(B.GetActorLocation(), Near); });
	for (AZSRaidSoldier* S : Men)
	{
		if (!S->PlayFilm(Clip, Hands, From)) { continue; }
		if (Face) { S->SetActorRotation(FRotator(0.f, (*Face - S->GetActorLocation()).Rotation().Yaw, 0.f)); }
		return S;
	}
	return nullptr;
}

void AZSGameMode_Seal::TickDoor(AZSPlayerCharacter* Me, bool bAlive, float DeltaSeconds)
{
	if (!FrontDoor) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector At = FrontDoor->GetActorLocation(), Mid = At + FRotator(0.f, DoorShut, 0.f).RotateVector(FVector(0.f, 65.f, 0.f));
	if (DoorAt < 0.0)
	{
		// A man of the team at it first, if one is close: he kicks it. Otherwise it is whoever got there.
		auto Near = [&Mid](const FVector& P, float R) { return FlatDist(P, Mid) < R && FMath::Abs(P.Z - Mid.Z) < 260.f; };
		AZSRaidSoldier* Kicker = nullptr;
		bool bAnyone = bAlive && Near(Me->GetActorLocation(), 170.f);
		for (AZSRaidSoldier* S : Soldiers)
		{
			if (!IsValid(S) || !S->IsFit() || !Near(S->GetActorLocation(), S->Team == EZSRaidTeam::Seal ? 165.f : 130.f)) { continue; }
			// (One of theirs opens it only where you could see him walk through it.)
			if (S->Team != EZSRaidTeam::Seal && (!Me || FlatDist(Me->GetActorLocation(), Mid) > 4500.f)) { continue; }
			if (S->Team == EZSRaidTeam::Seal && !Kicker) { Kicker = S; }
			bAnyone = true;
		}
		// The leader is coming up to it from the yard: the nearest of his men goes to the door and kicks it in for him.
		const FVector Out = -FRotator(0.f, DoorShut, 0.f).Vector();
		const float Mine = bAlive ? FlatDist(Me->GetActorLocation(), Mid) : 1.e9f;
		if (!Kicker && Mine < 1000.f && FVector::DotProduct(Me->GetActorLocation() - Mid, Out) > 0.f && FMath::Abs(Me->GetActorLocation().Z - Mid.Z) < 260.f)
		{
			if (!DoorMan.IsValid())
			{
				float Best = 1600.f;
				for (AZSRaidSoldier* S : Squad)
				{
					const float D = IsValid(S) && S->IsFit() ? FlatDist(S->GetActorLocation(), Mid) : 1.e9f;
					if (D < Best) { Best = D; DoorMan = S; }
				}
				if (DoorMan.IsValid())
				{
					DoorManAt = Mid + Out * 105.f;
					DoorManYaw = (-Out).Rotation().Yaw;
					DoorManSince = Now;
					Callout(DoorMan.Get(), TEXT("Door's barred. Stand clear, I've got it."), 4);
				}
			}
			// (He gets six seconds; after that whoever is there puts his shoulder to it.)
			if (DoorMan.IsValid() && DoorMan->IsFit() && Now - DoorManSince < 6.0) { return; }
		}
		else if (!Kicker) { DoorMan.Reset(); }
		if (!bAnyone) { return; }
		const bool bFilm = Kicker && Kicker->PlayFilm(TEXT("KickDoor"), 0, 0.9f, true);
		if (bFilm) { Kicker->SetActorRotation(FRotator(0.f, (Mid - Kicker->GetActorLocation()).Rotation().Yaw, 0.f)); }
		DoorAt = Now + (bFilm ? 0.45 : 0.0);   // (the boot lands a moment into it)
		UE_LOG(LogZS, Log, TEXT("Seal: the main house's door goes in%s."), bFilm ? TEXT(", kicked by the team") : TEXT(""));
		return;
	}
	if (DoorMan.IsValid() && Now > DoorAt + 1.2) { DoorMan.Reset(); }   // (and he falls in again)
	if (Now < DoorAt || DoorTime >= 1.f) { return; }
	if (DoorTime < 0.f)
	{
		DoorTime = 0.f;
		FrontDoor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ZSBlast::Chunks(GetWorld(), Mid + FVector(0.f, 0.f, 100.f), FRotator(0.f, DoorShut + 180.f, 0.f).Vector(), 9, 420.f, 3.f, 11.f, true);
		// (Boot on planks, low and close: three of the wood hits on top of one another, slowed down.)
		if (USoundBase* Bang = LoadObject<USoundBase>(nullptr, TEXT("/Game/Gun_Sounds_Collection_SFX/Bullet_Hits/MS_Bullet_Hit_Wood.MS_Bullet_Hit_Wood"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			for (const float Pitch : { 0.42f, 0.55f, 0.8f }) { UGameplayStatics::PlaySoundAtLocation(this, Bang, Mid + FVector(0.f, 0.f, 100.f), 1.6f, Pitch); }
		}
		ReportNoise(Mid, Mid, 2200.f, EZSRaidTeam::Seal, false);
	}
	// Round on its hinges, hard, and back a little off the wall.
	DoorTime = FMath::Min(1.f, DoorTime + DeltaSeconds / 0.55f);
	const float K = DoorTime < 0.5f ? FMath::Square(DoorTime / 0.5f) : 1.f - 0.09f * FMath::Sin((DoorTime - 0.5f) / 0.5f * PI);
	FrontDoor->SetActorRotation(FRotator(0.f, DoorShut + DoorOpen * K, 0.f));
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
		// (The phone found in the village gives him away: no need to look in every house.)
		if (Kind == 0 && !bHideoutKnown && Stage <= EZSSealStage::Compound)
		{
			bHideoutKnown = true;
			Radio(TEXT("ANCHOR"), FString::Printf(TEXT("That phone called him an hour ago. He is in %s."), GHideouts[Hideout()].Spoken));
			if (Stage == EZSSealStage::Compound) { PointAtHideout(Me->GetActorLocation()); }
		}
		UE_LOG(LogZS, Log, TEXT("Seal: extra intel %d taken."), Kind);
	}
}

void AZSGameMode_Seal::WarmNextGun(double Now)
{
	const FName Guns[] = { TEXT("SF_AK"), TEXT("SF_PKM"), TEXT("SF_SVD"), TEXT("SF_RPG"), TEXT("SF_DMR"), TEXT("SF_LMG"), TEXT("SF_SCAR"), ZSSealGuns::Sidearm(this), ZSSealGuns::Primary(this) };
	if (Now < WarmGunAt || GunsWarmed > int32(UE_ARRAY_COUNT(Guns))) { return; }
	WarmGunAt = Now + 0.25;
	if (WarmGun) { WarmGun->Destroy(); WarmGun = nullptr; }
	if (GunsWarmed++ == int32(UE_ARRAY_COUNT(Guns))) { return; }
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(Guns[GunsWarmed - 1]);
	if (!E || !E->Class) { return; }
	const FTransform Below(FVector(0.f, 0.f, -60000.f));   // (under the valley, where nobody looks)
	if (AZSWeaponBase* W = GetWorld()->SpawnActorDeferred<AZSWeaponBase>(E->Class, Below, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		W->ItemId = E->ItemId;
		W->FinishSpawning(Below);
		W->SetActorEnableCollision(false);
		WarmGun = W;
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
		if (IntroStage < 2) { WarmNextGun(Now); }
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
		Film(TEXT("RadioCall"), 1, P, 2500.f, 0.4f);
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
		Radio(SquadVoice(), AZSRaidTerrain::GetSealHour() % 2 == 1 ? TEXT("They know we're here. The whole village heard that.") : TEXT("They know we're here. Whole village is waking up."));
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
	TickJobs(DeltaSeconds, Me, bAlive);
	TickDoor(Me, bAlive, DeltaSeconds);
	TickDoctor(Me, bAlive);
	if (IsMissionOver()) { return; }
	const FZSSealLayout& L = AZSSealMap::Layout();
	const TArray<double>* Wall = L.Points.Find(TEXT("compound"));
	const bool bInside = Wall && Wall->Num() >= 4 && P.X > (*Wall)[0] && P.X < (*Wall)[1] && P.Y > (*Wall)[2] && P.Y < (*Wall)[3];
	if (Strobe)
	{
		// (Two quick flashes a second and a half; only the goggles make anything of it.)
		const double T = FMath::Fmod(Now, 1.5);
		const bool bOn = AZSRaidTerrain::IsNightVision() && (T < 0.07 || (T > 0.2 && T < 0.27));
		Strobe->SetIntensity(bOn ? 60.f : 0.f);
		for (USceneComponent* Bulb : Strobe->GetAttachChildren()) { if (Bulb) { Bulb->SetVisibility(bOn); } }
	}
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
		TickSearch(P, bAlive);
		const FVector Intel = IntelAt(), Stand = IntelStandAt();
		const float Reach = FlatDist(P, Stand);
		GS->bObjectivePoint = !bHideoutKnown || Reach > 260.f || FMath::Abs(P.Z - Stand.Z) > 260.f;
		if (JobHeld > 0.f) { break; }
		const bool bThere = bAlive && FMath::Min(Reach, FlatDist(P, Intel)) < 190.f && FMath::Abs(P.Z - Stand.Z) < 230.f && GS->bBrokerDown;
		GS->bProgressSay = false;
		if (bHideoutKnown && bAlive && !GS->bBrokerDown && FMath::Min(Reach, FlatDist(P, Intel)) < 190.f && FMath::Abs(P.Z - Stand.Z) < 230.f)
		{
			// (He stood at the table, held the key, and nothing said why nothing happened.)
			GS->ProgressLabel = TEXT("THE QUARTERMASTER FIRST: HE IS STILL ALIVE");
			GS->ConfirmProgress = 0.f;
			GS->bProgressSay = true;
			break;
		}
		if (bThere && !bFilmedIntel && !IsRescue())
		{
			// (One of the team goes through the table while he takes the drive.)
			bFilmedIntel = Film(TEXT("TakeIntel"), 2, Stand, 500.f, 0.f, &Intel) != nullptr;
		}
		if (Hold(DeltaSeconds, bThere, 4.f, IsRescue() ? TEXT("CUTTING HIM LOOSE") : TEXT("TAKING THE INTEL"))) { SetStage(EZSSealStage::Exfil); }
		break;
	}
	case EZSSealStage::Exfil:
	{
		if (Beat == 0 && Now - StageTime > 4.5)
		{
			Beat = 1;
			Radio(TEXT("LONGBOW"), TEXT("Longbow copies JACKPOT. I am holding down the valley. Get to the farm across the gully and mark it for me."));
		}
		if (Beat == 1 && Now - StageTime > 13.0)
		{
			Beat = 2;
			Radio(TEXT("ANCHOR"), TEXT("East gate is the short way, and they know it. Men at the crossing. More on foot behind you."));
		}
		if (NextWave > 0.0 && Now > NextWave && WavesSent < 2)
		{
			SendWave(WavesSent % 2 == 0 ? 4 : 0, P);
			++WavesSent;
			NextWave = Now + 34.0;
		}
		// (Whatever is still standing round the mark is dealt with by standing on it: three seconds, in the open.)
		if (JobHeld > 0.f) { break; }      // (a charge being set has the bar: this one wiped it every frame)
		if (Hold(DeltaSeconds, bAlive && FlatDist(P, L.Point(TEXT("mark"))) < 420.f, 3.f, TEXT("MARKING THE PAD")))
		{
			SetStage(EZSSealStage::Hold);
		}
		break;
	}
	case EZSSealStage::Hold:
	{
		GS->MuleEta = FMath::Max(0.1f, float(HeloDue - Now));
		// Each side of the farm in turn, and called: they come over the gully, out of the orchard, from the open ground east, up the valley.
		static const TCHAR* const From[] = { TEXT("South! They're crossing the gully!"), TEXT("North side, in the trees!"), TEXT("East! Open ground, east!"), TEXT("Trucks up the valley. Far side of the pad!") };
		if (NextWave > 0.0 && Now > NextWave && HoldAttacks < (bRadioCut ? 3 : 4))
		{
			SendWave(5 + HoldAttacks, L.Point(TEXT("extract")));
			Callout(NearestOfSquad(P), From[HoldAttacks % 4], 6);
			++HoldAttacks;
			NextWave = Now + (bRadioCut ? 27.0 : 21.0);
		}
		if (Beat < 3 && HeloDue - Now < 32.2 && NeedHelo())
		{
			Beat = 3;
			Helo->SetActorTickEnabled(true);
			Helo->SetHideWhenDone(false);
			Helo->OnlyThese.Reset();
			Helo->Fly(TEXT("pickup"));
			Helo->SetInside(false);
			Radio(TEXT("LONGBOW"), TEXT("Kestrel, Longbow. Coming up the river. Thirty seconds. Keep that pad clear."));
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
		if (NextWave > 0.0 && Now > NextWave && HoldAttacks < 6)
		{
			SendWave(HoldAttacks % 2 == 0 ? 6 : 7, P);
			++HoldAttacks;
			NextWave = Now + 24.0;
		}
		if (Hold(DeltaSeconds, bAlive && (FlatDist(P, BotExfilGoal()) < 300.f || (Helo && FlatDist(P, Helo->GetActorLocation()) < 330.f)) && DoctorAt(P, 900.f), 1.0f, TEXT("GETTING ABOARD")))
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
			if (S && S->IsFit() && !S->IsRiding() && !S->SeesTarget()) { S->AlertTo(P, Me); }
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
	if (SquadVoice() != FString(TEXT("ANCHOR"))) { Radio(SquadVoice(), TEXT("Anchor, Kestrel. One is down. I say again, Kestrel One is down.")); }      // (nobody of his left to say it: Anchor told himself)
	Finish(false, IsRescue() ? LOCTEXT("FailRescue", "Kestrel One is down. The doctor is still theirs.") : GS->bIntelTaken ? LOCTEXT("FailIntel", "You went down with the intel on you. It is still in the valley.") : LOCTEXT("Fail", "Kestrel One is down. The team pulled out without the intel."));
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
	if (IsRescue()) { Pay.Emplace(TEXT("THE DOCTOR HOME"), 7500); }
	else { Pay.Emplace(TEXT("INTEL RECOVERED"), 6000); }
	if (GS->bBrokerDown) { Pay.Emplace(TEXT("THE QUARTERMASTER"), 2500); }
	Pay.Emplace(FString::Printf(TEXT("FIGHTERS DOWN  %d"), GS->KillsByYou), GS->KillsByYou * 60);
	if (bRadioCut) { Pay.Emplace(TEXT("RADIO MAST"), 800); }
	if (bCacheBlown) { Pay.Emplace(TEXT("ARMS STORE"), 1200); }
	if (bQuietIn) { Pay.Emplace(TEXT("QUIET TO THE GATE"), 1000); }
	if (DoorCall == 2) { Pay.Emplace(TEXT("DOOR GUN HELD"), 1500); }
	if (LootTaken > 0) { Pay.Emplace(FString::Printf(TEXT("EXTRA INTEL  %d OF 3"), LootTaken), LootTaken * 900); }
	if (GS->SquadUp >= GS->SquadTotal) { Pay.Emplace(TEXT("EVERYONE HOME"), 1500); }
	if (GS->CiviliansHurt + GS->CiviliansKilled == 0) { Pay.Emplace(TEXT("NO CIVILIAN HARM"), 1000); }
	if (Hardcore()) { Pay.Emplace(TEXT("HARDCORE"), 2000); }
	if (UZSGameUserSettings::bCombatLoadNow) { Pay.Emplace(TEXT("COMBAT LOAD"), 1000); }
}

void AZSGameMode_Seal::Finish(bool bWon, const FText& Reason)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver()) { return; }
	GS->EndReason = Reason;
	CountXP();      // (the last man may have fallen in this very frame)
	WorkOutPay(bWon);
	if (!bWon)
	{
		// (Nobody is left with nothing: the men he dropped are worth something whatever came after.)
		if (GS->KillsByYou > 0) { Pay.Emplace(FString::Printf(TEXT("HAZARD PAY  %d DOWN"), GS->KillsByYou), GS->KillsByYou * 40); }
		ZSSealMenus::Lose(this, GetLoadoutWeapons());
	}
	if (const UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this); P && P->GetPrestige() > 0 && GetPayTotal() > 0)
	{
		const float By = ZSSealProgress::Multiplier(P->GetPrestige());
		Pay.Emplace(FString::Printf(TEXT("PRESTIGE %d  x%.1f"), P->GetPrestige(), By), FMath::RoundToInt32(GetPayTotal() * (By - 1.f)));
	}
	ZSSealMenus::Bank(this, bWon, GetPayTotal(), GS->KillsByYou, LootTaken, GS->MissionTime, GS->SquadUp >= GS->SquadTotal, XPGiven);
	bHadIt = Stage >= EZSSealStage::Exfil && Stage < EZSSealStage::Over;
	Stage = EZSSealStage::Over;
	SetPhase(bWon ? EZSRaidPhase::Success : EZSRaidPhase::Failed);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn()) { Pawn->DisableInput(PC); }
	}
	int32 Pinned = 0;
	for (const AZSRaidSoldier* S : Soldiers) { Pinned += IsValid(S) ? S->GetPinRounds() : 0; }
	UE_LOG(LogZS, Log, TEXT("Seal: %s. Pay %d. Their side of it: %d went round the side; sent after you: %d guns, %d to rush, %d to shoot; %d rounds put on where you last were; %d fell back."), bWon ? TEXT("WON") : TEXT("LOST"), GetPayTotal(),
		FlanksRun, RolesSent[0], RolesSent[1], RolesSent[2], Pinned, FellBack);
}

void AZSGameMode_Seal::WalkedAway()
{
	// (Out of a mission that has begun is a mission lost: else nobody would ever lose anything. In the first moments it costs nothing.)
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver() || bWalkedAway || GS->MissionTime < 15.f) { return; }
	bWalkedAway = true;
	CountXP();
	ZSSealMenus::Lose(this, GetLoadoutWeapons());
	ZSSealMenus::Bank(this, false, 0, GS->KillsByYou, 0, GS->MissionTime, false, XPGiven);
}

void AZSGameMode_Seal::EndCalledOff()
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Finish(false, GS ? GS->EndReason : FText::GetEmpty());
}

FString AZSGameMode_Seal::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return FString(); }
	// (Lost on the way to the helicopter with the drive in his pocket, or the doctor at his side.)
	if (GS->Phase != EZSRaidPhase::Success && bHadIt) { return TEXT("You had it in your hands. Next time, bring it home."); }
	if (GS->Phase != EZSRaidPhase::Success) { return IsRescue() ? TEXT("He is still in there. We go again.") : TEXT("The records are still in that compound. We go again."); }
	if (GS->SquadUp < GS->SquadTotal) { return TEXT("We have what we came for. It cost us."); }
	if (IsRescue()) { return TEXT("He is asking when he can go back to his clinic. Good work, Kestrel."); }
	return LootTaken >= 3 ? TEXT("Every scrap of it, and everyone home. That is how it is done.") : TEXT("Good work, Kestrel. Analysts already have the drive.");
}

FVector AZSGameMode_Seal::BotGoal() const
{
	const FZSSealLayout& L = AZSSealMap::Layout();
	// (The test player does both jobs nobody ordered on his way through, unless told not to.)
	if (Stage == EZSSealStage::Compound && !FParse::Param(FCommandLine::Get(), TEXT("ZSBotStraight")))
	{
		if (!bCacheSet && !bRadioCut) { return L.Point(TEXT("cache")); }
		if (!bRadioCut && RadioAt < 0.0) { return L.Point(TEXT("radio")); }
	}
	return Stage <= EZSSealStage::Fields ? L.Point(TEXT("village")) : (Stage == EZSSealStage::Village ? L.Point(TEXT("gate")) + FVector(500.f, 0.f, 0.f) : const_cast<AZSGameMode_Seal*>(this)->SearchGoal());
}

FVector AZSGameMode_Seal::BotExfilGoal() const
{
	return Helo && Stage == EZSSealStage::Board ? Helo->GetDoor() : AZSSealMap::Layout().Point(TEXT("mark"));
}

const TArray<FVector>& AZSGameMode_Seal::GetAmmoPoints() const
{
	return AZSSealMap::Layout().Ammo;
}

// ---- The helicopter: in, and out ---------------------------------------------------------------------------------

static TAutoConsoleVariable<float> CVarSealRideYaw(TEXT("zs.Seal.RideYaw"), 112.f, TEXT("SEAL raid: which way he looks at first in the helicopter (degrees from straight out of the door; below 0 = forward along the cabin, above 0 = back to his own men)."));
static TAutoConsoleVariable<float> CVarSealRidePitch(TEXT("zs.Seal.RidePitch"), -6.f, TEXT("SEAL raid: as zs.Seal.RideYaw, up and down."));
static TAutoConsoleVariable<FString> CVarSealDoorCam(TEXT("zs.Seal.DoorCam"), TEXT("300:470:235:80:480:225:0:40:165:54"), TEXT("SEAL raid: the shot into the open door, cm in the helicopter's own space: from X:Y:Z, to X:Y:Z, looking at X:Y:Z, field of view."));
/** He sits at the front of the open door: the man beside him, the one on the bench and the one in the far door are all behind his shoulder, where he can see them. */
static constexpr int32 PlayerSeat = AZSSealHelo::DoorFront;
static TAutoConsoleVariable<float> CVarSealRideFloor(TEXT("zs.Seal.RideFloor"), 0.9f, TEXT("SEAL raid: the darkest the eye adapts to in the helicopter's door (EV100)."));
static TAutoConsoleVariable<int32> CVarSealOutfit(TEXT("zs.Seal.Outfit"), -1, TEXT("SEAL raid: the outfit you wear (0..6); -1 = the one you chose in the menu."));

int32 AZSGameMode_Seal::GetPlayerBody() const
{
	const int32 K = CVarSealOutfit.GetValueOnGameThread();
	return K < 0 ? ZSCharacterCatalog::KitBody : ZSCharacterCatalog::SealBody + FMath::Clamp(K, 0, ZSCharacterCatalog::SealBodies - 1);
}

AZSSealHelo* AZSGameMode_Seal::NeedHelo()
{
	if (GetPlace() == 1 || GetPlace() == 2) { return nullptr; }   // (the city and the rooftop have none)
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

static TAutoConsoleVariable<int32> CVarSealWing(TEXT("zs.Seal.Wing"), 1, TEXT("SEAL raid: 1 = a second helicopter flies in formation on the way in and the way home; 0 = alone."));

void AZSGameMode_Seal::SendWing(const TCHAR* Flight)
{
	if (IsValid(Wing)) { Wing->Destroy(); }
	Wing = nullptr;
	if (!Flight || CVarSealWing.GetValueOnGameThread() == 0) { return; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Wing = GetWorld()->SpawnActor<AZSSealHelo>(AZSSealHelo::StaticClass(), FTransform(FVector(0.f, 0.f, 60000.f)), Params);
	if (Wing && !Wing->FlyWing(Flight)) { Wing->Destroy(); Wing = nullptr; }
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
			Helo->Seat(Double, PlayerSeat);
		}
	}
}

void AZSGameMode_Seal::ThroughHisEyes(bool bHisEyes)
{
	// His head is out of the way only while the camera is inside it. (It used to be gone for the whole ride: in every shot from
	// outside a man without a head sat in the door.)
	USkeletalMeshComponent* M = IsValid(Double) ? Double->GetMesh() : nullptr;
	if (!M) { return; }
	if (bHisEyes) { M->HideBoneByName(TEXT("neck_01"), PBO_None); }
	else { M->UnHideBoneByName(TEXT("neck_01")); }
}

void AZSGameMode_Seal::SeatCamera(float DeltaSeconds, bool bCut)
{
	ThroughHisEyes(true);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Helo || !IntroCam || !PC) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const float SeatYaw = Helo->GetSeatYaw(PlayerSeat);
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
	// First his own men, all three of them, then out: without them the ride was a drone's picture of a valley.
	const float Aboard = 1.f - FMath::SmoothStep(13.f, 17.f, Helo->GetFlightTime());
	Rest = FMath::Lerp(Rest, FRotator(CVarSealRidePitch.GetValueOnGameThread(), CVarSealRideYaw.GetValueOnGameThread() + FMath::Lerp(22.f, -14.f, FMath::SmoothStep(9.6f, 13.5f, Helo->GetFlightTime())), 0.f), Aboard);
	const float Late = FMath::SmoothStep(18.f, 21.f, Helo->GetFlightTime());
	Rest.Yaw += 16.f * Late;   // (a shoulder and the door's post stay in the corner of his eye)
	// On the ground: his eyes go with the man getting off beside him.
	const bool bDown = DownAt > 0.0;
	if (bDown) { Rest = FRotator(-20.f, 40.f, 0.f); }
	if (bCut) { Look = Rest; }
	Look.Yaw += TurnYaw;
	Look.Pitch += TurnPitch;
	if (Now - LookedAt > 4.0) { Look = FMath::RInterpTo(Look, Rest, DeltaSeconds, bDown ? 3.2f : 0.9f); }
	Look.Yaw = FMath::Clamp(Look.Yaw, -100.f, 140.f);
	Look.Pitch = FMath::Clamp(Look.Pitch, -62.f, 45.f);
	// (Most of the bank, not all of it: the horizon tips without tipping him.)
	FRotator Hull = Helo->GetActorRotation();
	Hull.Roll *= 0.7f;
	Hull.Pitch *= 0.7f;
	const FQuat Q = Hull.Quaternion() * FRotator(0.f, SeatYaw, 0.f).Quaternion() * FRotator(Look.Pitch, Look.Yaw, 0.f).Quaternion();
	IntroCam->SetActorLocationAndRotation(At.TransformPosition(Helo->GetSeatEye(PlayerSeat)), Q);
	IntroCam->GetCameraComponent()->SetFieldOfView(94.f);
	if (bCut && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
}

void AZSGameMode_Seal::OutsideCamera(int32 Shot, float T)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Helo || !IntroCam || !PC) { return; }
	ThroughHisEyes(false);
	Helo->SetFill(Shot == 3 ? 1.5f : 0.5f, Shot == 3);
	if (Shot == 3)
	{
		// Close, flying along with it: four men in the door and behind it, and the whole operator as he was dressed.
		TArray<FString> N;
		CVarSealDoorCam.GetValueOnGameThread().ParseIntoArray(N, TEXT(":"));
		float V[10] = { 300.f, 470.f, 235.f, 80.f, 480.f, 225.f, 0.f, 40.f, 165.f, 54.f };
		for (int32 i = 0; i < 10 && i < N.Num(); ++i) { V[i] = FCString::Atof(*N[i]); }
		const FTransform Hull = Helo->GetActorTransform();
		const float Time = GetWorld()->GetTimeSeconds();
		const FVector Drift(3.f * FMath::Sin(Time * 1.1f), 4.f * FMath::Sin(Time * 0.7f + 1.f), 3.f * FMath::Sin(Time * 1.6f));
		const FVector Eye = Hull.TransformPosition(FMath::Lerp(FVector(V[0], V[1], V[2]), FVector(V[3], V[4], V[5]), FMath::Clamp(T, 0.f, 1.f)) + Drift);
		FRotator Turn = (Hull.TransformPosition(FVector(V[6], V[7], V[8])) - Eye).Rotation();
		Turn.Roll = Helo->GetActorRotation().Pitch * 0.4f;
		IntroCam->SetActorLocationAndRotation(Eye, Turn);
		IntroCam->GetCameraComponent()->SetFieldOfView(V[9]);
		if (Shot != CameraShot && PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
		return;
	}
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

void AZSGameMode_Seal::SleepValley(bool bSleep)
{
	auto Set = [bSleep](ACharacter* C)
	{
		if (!IsValid(C)) { return; }
		C->SetActorTickEnabled(!bSleep);
		C->GetCharacterMovement()->SetComponentTickEnabled(!bSleep);
	};
	for (AZSRaidSoldier* S : Squad) { Set(S); }      // (awake, they opened fire on the posts by the landing zone while the orders were still on the screen)
	for (AZSRaidSoldier* S : Garrison) { Set(S); }
	for (const auto& C : Civilians) { Set(C); }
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
	bSkipKeyFresh = bDoorKeysFresh = false;
	TalkBeat = DoorCall = 0;
	CameraShot = -1;
	DownAt = -1.0;
	if (!GS || !Me || !PC) { return; }
	GS->Phase = EZSRaidPhase::Insertion;
	GS->InsertionTime = Now;
	GS->InsertionOutTime = -100.f;
	GS->SkipHold = 0.f;
	GS->bDismounted = false;
	Me->DisableInput(PC);
	if (!NeedHelo() || !Helo->Fly(TEXT("in")))
	{
		UE_LOG(LogZS, Warning, TEXT("Seal: no helicopter on this PC: straight to the ground."));
		SleepValley(false);
		return;
	}
	UE_LOG(LogZS, Log, TEXT("Seal: the ride in, %.0f s."), Helo->GetFlightLength());
	SendWing(TEXT("in"));
	if (AZSRaidTerrain::IsSealNight()) { AZSRaidTerrain::SetNightVision(true); }   // (nobody rides in at that hour with his goggles up)
	SpawnSquad();
	SpawnGarrison();
	SpawnCivilians();
	SleepValley(false);
	const int32 Places[] = { AZSSealHelo::DoorBack, AZSSealHelo::FarDoor, AZSSealHelo::Bench };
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
		PP.AutoExposureMinBrightness = AZSRaidTerrain::IsSealNight() ? AZSRaidTerrain::NightFloor() : CVarSealRideFloor.GetValueOnGameThread();   // (by night the volume's own, or the ride was black)
		OutsideCamera(0, 0.f);
		PC->SetViewTarget(IntroCam);
	}
}

void AZSGameMode_Seal::SkipInsertion()
{
	if (IntroStage != 2 || bInsertionSkipped || DownAt > 0.0) { return; }
	bInsertionSkipped = true;
	SendWing(nullptr);
	if (Helo) { Helo->JumpTo(Helo->GetFlightLength() - 0.02f); }
}

bool AZSGameMode_Seal::DevExtra(const FString& What, float A)
{
#if !UE_BUILD_SHIPPING
	// "stage N": straight to that part of the valley's mission (EZSSealStage), to look at it.
	if (What == TEXT("stage")) { SetStage(static_cast<EZSSealStage>(FMath::Clamp(FMath::RoundToInt32(A), 0, static_cast<int32>(EZSSealStage::Board)))); return true; }
	if (What == TEXT("herd"))
	{
		// "herd N": four meters from the Nth animal, looking at it (0 goat, 1 donkey, 2 dog, 3 hen).
		static const TCHAR* Kinds[] = { TEXT("goat"), TEXT("donkey"), TEXT("dog"), TEXT("hen") };
		APlayerController* Mine = GetWorld()->GetFirstPlayerController();
		for (TActorIterator<AZSSealAnimal> It(GetWorld()); It && Mine && Mine->GetPawn(); ++It)
		{
			if (It->Kind != FName(Kinds[FMath::Clamp(FMath::RoundToInt32(A), 0, 3)]) || It->IsDown()) { continue; }
			const FVector At = It->GetActorLocation(), Side = It->GetActorRotation().Vector() * 400.f;      // (its X is its side)
			const FVector Feet(At.X + Side.X, At.Y + Side.Y, AZSSealMap::HeightAt(At.X + Side.X, At.Y + Side.Y));
			Mine->GetPawn()->SetActorLocation(Feet + FVector(0.f, 0.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics);
			Mine->SetControlRotation((At + FVector(0.f, 0.f, It->Kind == TEXT("donkey") ? 84.f : It->Kind == TEXT("hen") ? 17.f : 44.f) * It->GetActorScale3D().Z - (Feet + FVector(0.f, 0.f, 166.f))).Rotation());
			break;
		}
		return true;
	}
	if (What == TEXT("reach"))
	{
		// Every place the mission can send somebody to: is there a way there on foot?
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		if (!Nav) { return true; }
		UE_LOG(LogZS, Log, TEXT("REACH: %d tiles of the walking map still to do, %.0f s in."), Nav->GetNumRemainingBuildTasks(), GetWorld()->GetTimeSeconds());
		if (const APawn* Him = UGameplayStatics::GetPlayerPawn(this, 0); Him && A >= 2.f)
		{
			const FVector At = Him->GetActorLocation() - FVector(0.0, 0.0, 90.0);
			for (double X = 500.0; X >= -500.0; X -= 20.0)
			{
				FString Row;
				for (double Y = -700.0; Y <= 700.0; Y += 20.0)
				{
					FNavLocation Here;
					Row += Nav->ProjectPointToNavigation(FVector(At.X + X, At.Y + Y, At.Z + 180.0), Here, FVector(10.0, 10.0, 220.0)) ? FString::FromInt(FMath::Clamp(FMath::RoundToInt32((Here.Location.Z - At.Z + 40.0) / 45.0), 0, 9)) : FString(TEXT("."));
				}
				UE_LOG(LogZS, Log, TEXT("MAP here %s"), *Row);
			}
			return true;
		}
		const FVector From = AZSSealMap::Layout().Point(TEXT("start"));
		for (const TPair<FString, TArray<double>>& P : AZSSealMap::Layout().Points)
		{
			if (!Nav || P.Value.Num() < 3) { continue; }
			const FVector At(P.Value[0], P.Value[1], P.Value[2]);
			FNavLocation On;
			if (!Nav->ProjectPointToNavigation(At, On, FVector(200.0, 200.0, 150.0))) { UE_LOG(LogZS, Log, TEXT("REACH %s: nowhere to stand within 2 m."), *P.Key); continue; }
			const UNavigationPath* Path = Nav->FindPathToLocationSynchronously(GetWorld(), From, On.Location);
			const bool bOk = Path && Path->IsValid() && !Path->IsPartial();
			const FVector End = Path && Path->PathPoints.Num() > 0 ? Path->PathPoints.Last() : From;
			if (!bOk && A > 0.f)
			{
				// (The walking map round it, from above, 20 cm a letter: 0 to 9 = how high over the lowest of it, half a metre each.)
				for (double X = 800.0; X >= -800.0; X -= 20.0)
				{
					FString Row;
					for (double Y = -1000.0; Y <= 1000.0; Y += 20.0)
					{
						FNavLocation Here;
						Row += Nav->ProjectPointToNavigation(FVector(At.X + X, At.Y + Y, At.Z - 160.0), Here, FVector(10.0, 10.0, 230.0)) ? FString::FromInt(FMath::Clamp(FMath::RoundToInt32((Here.Location.Z - At.Z + 380.0) / 50.0), 0, 9)) : FString(TEXT("."));
					}
					UE_LOG(LogZS, Log, TEXT("MAP %s %s"), *P.Key, *Row);
				}
			}
			UE_LOG(LogZS, Log, TEXT("REACH %s: %s, %.0f m, ends %.1f m off at %s."), *P.Key, bOk ? TEXT("yes") : TEXT("NO WAY"), Path ? Path->GetPathLength() / 100.0 : 0.0, FVector::Dist(End, On.Location) / 100.0, *End.ToCompactString());
		}
		return true;
	}
	if (What == TEXT("hide"))
	{
		// "hide N": what a part of the picture costs, measured in one run with "fps": 1 our own plants, 2 the animals (and their
		// thinking), 4 every man's body drawn; added together. "hide 0" brings all of it back.
		const int32 Bits = FMath::RoundToInt32(A);
		for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
		{
			const FString N = It->GetWorld() == GetWorld() && It->GetStaticMesh() ? It->GetStaticMesh()->GetName() : FString();
			if (N.Contains(TEXT("tr_tussock")) || N.Contains(TEXT("tr_thorn")) || N.Contains(TEXT("tr_reed")) || N.Contains(TEXT("tr_wheat"))) { It->SetVisibility((Bits & 1) == 0); }
		}
		for (TActorIterator<AZSSealAnimal> It(GetWorld()); It; ++It) { It->SetActorHiddenInGame((Bits & 2) != 0); It->SetActorTickEnabled((Bits & 2) == 0); }
		for (TActorIterator<AZSSealBirds> It(GetWorld()); It; ++It) { It->SetActorHiddenInGame((Bits & 2) != 0); It->SetActorTickEnabled((Bits & 2) == 0); }
		for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It) { It->SetActorHiddenInGame((Bits & 4) != 0); }
		return true;
	}
	if (What == TEXT("ride"))
	{
		// "ZSRaid ride 34": the ride in from its 34th second on, not skipped (tests: the landing and the climb out).
		if (IntroStage == 2 && Helo && DownAt < 0.0) { Helo->JumpTo(A); if (IsValid(Wing)) { Wing->JumpTo(A); } }
		return true;
	}
	if (What == TEXT("doctorfar"))
	{
		// "ZSRaid doctorfar M": the doctor held fast M metres to your left (tests: does the helicopter still go?).
		if (const APawn* Mine = UGameplayStatics::GetPlayerPawn(this, 0); Mine && IsValid(Doctor))
		{
			Doctor->SetActorLocation(Mine->GetActorLocation() - Mine->GetActorRightVector() * A * 100.f, false, nullptr, ETeleportType::TeleportPhysics);
			Doctor->Hold();
			UE_LOG(LogZS, Log, TEXT("PROVE doctor: held %.1f m from you."), FVector::Dist2D(Doctor->GetActorLocation(), Mine->GetActorLocation()) / 100.0);
		}
		return true;
	}
	if (What == TEXT("intel"))
	{
		// "ZSRaid intel": where he stands to take the records, and it is known which house (tests: with the Quartermaster alive).
		if (APawn* Mine = UGameplayStatics::GetPlayerPawn(this, 0)) { bHideoutKnown = true; Mine->TeleportTo(IntelStandAt() + FVector(0.f, 0.f, 95.f), Mine->GetActorRotation(), false, true); }
		return true;
	}
	if (What == TEXT("dogyaw"))
	{
		// "ZSRaid dogyaw": a second of which way the dog looks, twenty times (tests: does it turn, or jump?).
		for (TActorIterator<AZSSealAnimal> It(GetWorld()); It; ++It)
		{
			if (It->Kind != FName(TEXT("dog")) || It->IsDown()) { continue; }
			for (int32 i = 0; i < 20; ++i)
			{
				FTimerHandle H;
				GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(*It, [Dog = *It, i]() { UE_LOG(LogZS, Log, TEXT("PROVE dog %d: looks %.1f."), i, Dog->GetActorRotation().Yaw); }), 0.05f + i * 0.05f, false);
			}
			break;
		}
		return true;
	}
	if (What == TEXT("doctor"))
	{
		// "ZSRaid doctor 1": a camera that goes along with the doctor; "doctor 0": back to your own eyes (tests: pictures of him).
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		if (!PC || !IsValid(Doctor)) { return true; }
		if (A < 0.5f) { PC->SetViewTarget(PC->GetPawn()); return true; }
		if (A > 1.5f) { if (PC->GetPawn()) { PC->GetPawn()->SetActorLocation(Doctor->GetActorLocation() + Doctor->GetActorForwardVector() * 110.f, false, nullptr, ETeleportType::TeleportPhysics); } return true; }      // (2: you, to him)
		const FVector At = Doctor->GetActorLocation();
		FVector Eye = At;
		float Far = 0.f;
		for (const float Turn : { 30.f, -30.f, 75.f, -75.f, 130.f, -130.f, 180.f })
		{
			const FVector To = At + FRotator(0.f, Doctor->GetActorRotation().Yaw + Turn, 0.f).RotateVector(FVector(330.f, 0.f, 35.f));
			FHitResult Hit;
			const bool bWall = GetWorld()->LineTraceSingleByObjectType(Hit, At, To, FCollisionObjectQueryParams(ECC_WorldStatic));
			const float D = bWall ? Hit.Distance - 25.f : 330.f;
			if (D > Far + 20.f) { Far = D; Eye = At + (To - At).GetSafeNormal() * D; }
		}
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
		Cam->GetCameraComponent()->SetFieldOfView(70.f);
		Cam->GetCameraComponent()->SetConstraintAspectRatio(false);
		Cam->SetLifeSpan(8.f);
		PC->SetViewTarget(Cam);
		UE_LOG(LogZS, Log, TEXT("Seal: the doctor is %.0f m from you, at %s."), FVector::Dist(At, PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : At) / 100.f, *At.ToCompactString());
		return true;
	}
	if (What == TEXT("doorcall"))
	{
		// "ZSRaid doorcall 1|2": his word to the door gunner, fire or hold (tests).
		DoorCall = FMath::Clamp(FMath::RoundToInt32(A), 0, 2);
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->RideAnswer = DoorCall; GS->RideAskTime = GetWorld()->GetTimeSeconds(); }
		return true;
	}
	if (What == TEXT("truck"))
	{
		// "ZSRaid truck 40": the pickup with its men, that many metres short of its stop (tests).
		if (IsValid(Pickup)) { Pickup->Destroy(); Pickup = nullptr; }
		SendWave(8, UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation());
		if (IsValid(Pickup) && A > 0.f) { Pickup->JumpTo(A); }
		return true;
	}
	if (What == TEXT("heloside"))
	{
		// "ZSRaid heloside M": beside the helicopter, M metres from its middle on the side with no door open to him, looking at it (tests: can he walk through it?). The log says how far he stands from its middle line.
		APawn* Mine = UGameplayStatics::GetPlayerPawn(this, 0);
		if (Mine && IsValid(Helo))
		{
			const FTransform Hull(FRotator(0.f, Helo->GetActorRotation().Yaw, 0.f), Helo->GetActorLocation());
			if (A != 0.f)
			{
				const FVector At = Hull.TransformPosition(FVector(-350.f, A * 100.f, 0.f));
				Mine->TeleportTo(FVector(At.X, At.Y, AZSSealMap::HeightAt(At.X, At.Y) + 95.f), FRotator::ZeroRotator, false, true);
				if (AController* C = Mine->GetController()) { C->SetControlRotation((Hull.TransformPosition(FVector(-350.f, 0.f, 0.f)) - At).GetSafeNormal2D().Rotation()); }
			}
			const FVector In = Hull.InverseTransformPosition(Mine->GetActorLocation());
			UE_LOG(LogZS, Log, TEXT("PROVE helicopter: %s, he stands %.1f m along and %.1f m to the side of its middle."), Helo->IsDown() ? TEXT("down") : TEXT("in the air"), In.X / 100.f, In.Y / 100.f);
		}
		return true;
	}
	if (What == TEXT("truckway"))
	{
		// "ZSRaid truckway": you stand fifteen metres ahead of the pickup, looking at it (tests: does it hit you?).
		if (APawn* Mine = UGameplayStatics::GetPlayerPawn(this, 0); Mine && IsValid(Pickup))
		{
			const FVector At = Pickup->GetActorLocation() + Pickup->GetActorForwardVector() * 1500.f;
			Mine->TeleportTo(FVector(At.X, At.Y, AZSSealMap::HeightAt(At.X, At.Y) + 95.f), FRotator::ZeroRotator, false, true);
			if (AController* C = Mine->GetController()) { C->SetControlRotation(FRotator(0.f, Pickup->GetActorRotation().Yaw + 180.f, 0.f)); }
		}
		return true;
	}
	if (What == TEXT("wreck"))
	{
		// "ZSRaid wreck": the pickup takes all it can take (tests).
		// (By his own hand, and who is down for it counted before and after.)
		const AZSGameState_Raid* Count = GetGameState<AZSGameState_Raid>();
		const int32 Was = Count ? Count->KillsByYou : 0;
		if (IsValid(Pickup)) { UGameplayStatics::ApplyDamage(Pickup, 99999.f, GetWorld()->GetFirstPlayerController(), nullptr, nullptr); }
		UE_LOG(LogZS, Log, TEXT("Seal: wreck test: kills of yours %d before, %d after."), Was, Count ? Count->KillsByYou : 0);
		return true;
	}
	if (What == TEXT("home"))
	{
		// "ZSRaid home": aboard, wherever he is, and the ride home (tests).
		AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
		if (Me && NeedHelo() && Stage != EZSSealStage::Outro) { Helo->SetActorTickEnabled(true); Helo->SetActorHiddenInGame(false); Helo->SetHideWhenDone(false); Helo->Fly(TEXT("pickup")); Helo->JumpTo(Helo->GetFlightLength() - 0.02f); BeginOutro(Me); }
		return true;
	}
#endif
	return false;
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
	const FVector2D Spots[] = { FVector2D(-150.f, 430.f), FVector2D(40.f, -330.f), FVector2D(-330.f, 330.f) };   // (the far door's man drops on his own side and comes round: he used to stand up out of nowhere beside you)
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
	if (IntroStage < 2)
	{
		// While he reads the orders: everybody the valley needs is brought in now, a group at a time, and sleeps until the ride
		// begins. (All at once on the ride's first frame they stopped the picture for half a second.)
		if (IntroStage == 1)
		{
			CardTime += DeltaSeconds;
			if (CardBeat == 0 && CardTime > 1.2f) { CardBeat = 1; NeedHelo(); SpawnSquad(); SleepValley(true); }
			else if (CardBeat == 1 && CardTime > 1.7f) { CardBeat = 2; SpawnGarrison(); SleepValley(true); }
			else if (CardBeat == 2 && CardTime > 2.2f) { CardBeat = 3; SpawnCivilians(); SleepValley(true); LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Seal/Arch/SM_door_leaf_big.SM_door_leaf_big"), nullptr, LOAD_NoWarn | LOAD_Quiet); }
			else if (CardBeat == 3 && CardTime > 2.7f) { CardBeat = 4; if (GEngine) { GEngine->ForceGarbageCollection(true); } }
		}
		return Super::TickIntro(DeltaSeconds);
	}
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
		// Held for two thirds of a second, and only by a press that began after the ride did.
		const bool bKey = PC->IsInputKeyDown(EKeys::Enter) || PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
		bSkipKeyFresh |= !bKey;
		GS->SkipHold = bKey && bSkipKeyFresh ? FMath::Min(1.f, GS->SkipHold + DeltaSeconds / 0.67f) : 0.f;
		if (GS->SkipHold >= 1.f) { SkipInsertion(); }
		const int32 Shot = T < 4.2f ? 0 : (T < 9.2f ? 3 : 9);
		if (Shot < 9) { OutsideCamera(Shot, Shot == 0 ? T / 4.2f : (T - 4.2f) / 5.f); }
		else
		{
			if (CameraShot != 9) { Helo->SetInside(true); }
			SeatCamera(DeltaSeconds, CameraShot != 9);
		}
		CameraShot = Shot;
		struct FTalk { float At; const TCHAR* Who; const TCHAR* Line; };
		const FTalk Talk[] = {
			{ 5.4f, TEXT("LONGBOW"), TEXT("Kestrel, Longbow. Over the last ridge. One minute out.") },
			{ 11.5f, TEXT("ANCHOR"), IsRescue() ? TEXT("Kestrel, Anchor. The Quartermaster has the valley's doctor with him, to patch his wounded. Which house, we do not know. Bring him out alive.") : TEXT("Kestrel, Anchor. The Quartermaster is in the compound, and his records are with him. Which house, we do not know.") },
			{ 18.5f, TEXT("MAKO"), AZSRaidTerrain::IsSealDust() ? TEXT("Cannot see past the first wall. Families in there. Know what you shoot at.") : AZSRaidTerrain::IsSealNight() ? TEXT("Goggles down. Lamps on in the village, families in there. Watch your shots.") : AZSRaidTerrain::GetSealHour() == 1 ? TEXT("Cook fires going. Families in there. Watch your shots.") : TEXT("Village is waking up. Families in there. Watch your shots.") },
			{ 21.8f, TEXT("LONGBOW TWO"), TEXT("Two is breaking west. We hold behind the ridge until you call.") },
			{ 28.6f, TEXT("LONGBOW"), DoorCall == 2 ? TEXT("Gun is cold. River bed, right side. Three of them, forty meters, and they have seen us.") : TEXT("Post is down. River bed, right side. The village will have heard that.") },
			{ 32.2f, TEXT("LONGBOW"), TEXT("Dust coming up. Ten feet. Five.") } };
		if (TalkBeat < UE_ARRAY_COUNT(Talk) && T > Talk[TalkBeat].At && !bInsertionSkipped)
		{
			Radio(Talk[TalkBeat].Who, Talk[TalkBeat].Line);
			++TalkBeat;
		}
		TickDoorCall(PC, T);
		if (Beat == 0 && T > 25.4f && DoorCall == 2)
		{
			// (Held: they stay where they are until his boots are on the ground, or they would shoot at men still in their seats.)
			Beat = 1;
			for (AZSRaidSoldier* S : TrackPost) { if (IsValid(S)) { S->SetActorTickEnabled(false); } }
			Radio(TEXT("LONGBOW"), TEXT("Copy, gun is cold. They are all yours, Kestrel."));
		}
		if (Beat == 0 && T > 25.4f && !bInsertionSkipped && TrackPost.Num() > 0)
		{
			Beat = 1;
			Helo->OnlyThese.Reset();
			for (AZSRaidSoldier* S : TrackPost) { Helo->OnlyThese.Add(S); }
			Helo->SetGunner(true, this);
			Radio(TEXT("LONGBOW"), DoorCall == 1 ? TEXT("Your word. Right gun, clear to fire.") : TEXT("Three on the track post. Right gun, clear to fire."));
		}
		if (Helo->IsDown())
		{
			Helo->SetGunner(false, nullptr);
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
			if (Squad.IsValidIndex(0)) { Helo->ClimbOut(Squad[0], AZSSealHelo::DoorBack, float(Since) - 0.35f); }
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

void AZSGameMode_Seal::TickDoorCall(APlayerController* PC, float T)
{
	// The seat used to be a film. Now the man in it has a say: three fighters by the landing place, and a gun over them.
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || TrackPost.Num() == 0 || bInsertionSkipped) { if (GS) { GS->RideAsk.Reset(); } return; }
	if (T < 16.2f || T > 25.3f || DoorCall != 0)
	{
		if (T > 25.3f || (DoorCall != 0 && GetWorld()->GetTimeSeconds() - GS->RideAskTime > 1.6)) { GS->RideAsk.Reset(); }
		return;
	}
	if (GS->RideAsk.IsEmpty())
	{
		GS->RideAsk = TEXT("THREE MEN AT THE LANDING PLACE. YOUR CALL.");
		GS->RideAskTime = GetWorld()->GetTimeSeconds();
		GS->RideAnswer = 0;
	}
	const bool bFire = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_RightTrigger);
	const bool bHold = PC->IsInputKeyDown(EKeys::RightMouseButton) || PC->IsInputKeyDown(EKeys::Gamepad_LeftTrigger);
	if (!bFire && !bHold) { bDoorKeysFresh = true; return; }
	if (!bDoorKeysFresh || bFire == bHold) { return; }
	DoorCall = GS->RideAnswer = bFire ? 1 : 2;
	GS->RideAskTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogZS, Log, TEXT("Seal: the door gun is told to %s."), bFire ? TEXT("fire") : TEXT("hold"));
}

FText AZSGameMode_Seal::WonWords() const { return IsRescue() ? LOCTEXT("Won2", "The doctor is out of the valley, and so are you.") : LOCTEXT("Won", "The intel is out of the valley, and so are you."); }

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
		Finish(true, WonWords());
		return;
	}
	if (IsValid(Doctor)) { Doctor->RideIn(Helo, FVector(-92.f, 34.f, 102.f), 0.f); }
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
		PP.AutoExposureMinBrightness = AZSRaidTerrain::IsSealNight() ? AZSRaidTerrain::NightFloor() : CVarSealRideFloor.GetValueOnGameThread();   // (by night the volume's own, or the ride was black)
		SeatCamera(0.f, true);
		PC->SetViewTarget(IntroCam);
	}
	CodeWord(TEXT("EMBER"), TEXT("extracted"));
	Radio(TEXT("KESTREL ONE"), Home >= Squad.Num() ? (IsRescue() ? TEXT("Anchor, Kestrel. EMBER. All four of us and the doctor, coming home.") : TEXT("Anchor, Kestrel. EMBER. All four of us, coming home.")) : (Home > 0 ? TEXT("Anchor, Kestrel. EMBER. We are coming home short.") : TEXT("Anchor, Kestrel One. EMBER. I am the only one coming home.")));
	UE_LOG(LogZS, Log, TEXT("Seal: aboard with %d of %d of the squad."), Home, Squad.Num());
}

void AZSGameMode_Seal::TickOutro()
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	const double Since = GetWorld()->GetTimeSeconds() - StageTime;
	if (!Helo) { return; }
	// The others climb in beside him, a man at a time; then up and away, the gun still talking.
	// (Two are already in, on the far side and the bench; the last comes running and swings himself up beside you, as filmed.)
	if (SeatedHome == 0)
	{
		SeatedHome = 1;
		LastAboard = nullptr;
		int32 Place = 0;
		for (AZSRaidSoldier* S : Squad)
		{
			if (!IsValid(S) || !S->IsFit()) { continue; }
			if (!LastAboard) { LastAboard = S; }
			else { Helo->Seat(S, Place++ == 0 ? AZSSealHelo::FarDoor : AZSSealHelo::Bench); }
		}
	}
	if (LastAboard && Helo->ClimbIn(LastAboard, AZSSealHelo::DoorBack, float(Since) - 0.25f)) { LastAboard = nullptr; }
	if (OutroBeat == 0 && Since > 1.9 && !LastAboard)
	{
		OutroBeat = 1;
		Helo->SetHideWhenDone(false);
		Helo->Fly(TEXT("home"));
		SendWing(TEXT("home"));
		Radio(TEXT("LONGBOW"), TEXT("Everybody in. Longbow is lifting."));
	}
	if (OutroBeat == 1 && Since > 10.5)
	{
		OutroBeat = 2;
		Helo->SetGunner(false, nullptr);
		Radio(TEXT("ANCHOR"), TEXT("Copy EMBER. The whole room just stood up. Come on home, Kestrel."));
	}
	const int32 Shot = Since < 13.5 ? 9 : (Since < 17.5 ? 3 : 2);
	if (Shot == 9) { SeatCamera(Dt, false); }
	else
	{
		if (CameraShot == 9) { Helo->SetInside(false); }
		OutsideCamera(Shot, Shot == 3 ? float((Since - 13.5) / 4.0) : float((Since - 17.5) / 4.5));
	}
	CameraShot = Shot;
	if (OutroBeat == 2 && Since > 22.0)
	{
		OutroBeat = 3;
		Finish(true, WonWords());
	}
}

#undef LOCTEXT_NAMESPACE
