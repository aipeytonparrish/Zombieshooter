#include "War/ZSWarTank.h"
#include "War/ZSGameMode_War.h"
#include "Combat/ZSBlast.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Combat/ZSBloodSubsystem.h"
#include "TimerManager.h"
#include "Combat/ZSHealthComponent.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidTerrain.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/PlayerCameraManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarTankReload(TEXT("zs.Tank.Reload"), 1.f,
	TEXT("Tanks: time between their shots (1 = as tuned: about 8 s for theirs, 6.5 for ours)."));
static TAutoConsoleVariable<float> CVarTankRange(TEXT("zs.Tank.Range"), 1.f,
	TEXT("Tanks: how far they look for something to shoot (1 = as tuned: 75 m for theirs, 95 for ours)."));
static TAutoConsoleVariable<float> CVarTankSpread(TEXT("zs.Tank.Spread"), 1.f,
	TEXT("Tanks: how wide their shells fall round what they aim at (1 = as tuned; the first at a new target falls 7 m short)."));
static TAutoConsoleVariable<float> CVarTankGlow(TEXT("zs.Tank.Glow"), 0.4f,
	TEXT("How strongly a tank's blue or red strips glow, against the strength the Meshy material was made with (1). At\n")
	TEXT("full strength they lit half the screen cyan beside the hull."));
static TAutoConsoleVariable<int32> CVarTankDebug(TEXT("zs.Tank.Debug"), 0,
	TEXT("Tanks: 1 = log where each one is and what it is doing every few seconds."));
static TAutoConsoleVariable<float> CVarTankDuelRange(TEXT("zs.Tank.DuelRange"), 1.45f,
	TEXT("1947: how much further a tank engages another tank than a man (times its range; 1.45 = the length of the street to the square)."));
static TAutoConsoleVariable<float> CVarTankFlash(TEXT("zs.War.TankFlash"), 3.f,
	TEXT("1947: the size of a tank gun's flash, in its side's colour (1 = a rifle's; 0 = the gun pack's own flash, which came out green)."));
static TAutoConsoleVariable<int32> CVarTankFireLine(TEXT("zs.Tank.FireLine"), 1,
	TEXT("1947: 1 = a tank only takes a target its gun has a clear line to (no shells into the house between); 0 = sight from the turret top is enough."));
static TAutoConsoleVariable<int32> CVarTankCookOff(TEXT("zs.Tank.CookOff"), 2,
	TEXT("1947: blasts after a tank is killed, its ammunition going up (a beat apart); 0 = none."));
static TAutoConsoleVariable<float> CVarTankWreckSmoke(TEXT("zs.Tank.WreckSmoke"), 1.f,
	TEXT("1947: the black smoke pouring off a burning tank (1 = as made, 0 = none)."));
static TAutoConsoleVariable<float> CVarTankArmour(TEXT("zs.Tank.Armour"), 1.f,
	TEXT("Tanks: how much punishment they take (1 = as tuned: two close grenades, or about 50 rifle rounds into the engine deck)."));
static TAutoConsoleVariable<int32> CVarTankMarks(TEXT("zs.Tank.Marks"), 40,
	TEXT("1947: marks a tank keeps of what struck it - a round's bright scuff, a blast's black scorch (the oldest reused); 0 = none."));
static TAutoConsoleVariable<float> CVarTankScuffSize(TEXT("zs.Tank.ScuffSize"), 1.f,
	TEXT("1947: the size of a round's mark on a tank's armour (1 = as made: a straight-on gouge some 12-18 cm across, a skimming round's streak up to three times as long)."));
static TAutoConsoleVariable<float> CVarTankWear(TEXT("zs.Tank.Wear"), 1.f,
	TEXT("1947: how far a tank's paint dulls and darkens as its armour goes (1 = as tuned, 0 = it stays new to the end)."));
static TAutoConsoleVariable<float> CVarTankWearSmoke(TEXT("zs.Tank.WearSmoke"), 1.f,
	TEXT("1947: the smoke off a hurt tank's engine deck - thin at two thirds of its armour, black at a third (1 = as made, 0 = none)."));
static TAutoConsoleVariable<float> CVarTankLimp(TEXT("zs.Tank.Limp"), 0.5f,
	TEXT("1947: a tank's speed at a third of its armour, against its whole (it limps; 0.85 of it at two thirds)."));
static TAutoConsoleVariable<int32> CVarTankScratch(TEXT("zs.Tank.Scratch"), 1,
	TEXT("1947: a round's mark on a tank - 1 = a scratch, paint scraped back to bright steel along its path (M_ZS_TankScratch); 0 = the old bullet hole (MI_ZS_BulletHole). For marks laid from now on."));
static TAutoConsoleVariable<FString> CVarTankScratchLook(TEXT("zs.Tank.ScratchLook"), TEXT(""),
	TEXT("Tests: the scratch's look as \"TileU TileV Contrast Invert Tint Metal\", spaces or _ between (empty = as made: 2.4 0.45 1.6 0 1.3 0.45). For marks laid from now on."));
static TAutoConsoleVariable<int32> CVarTankMarkDebug(TEXT("zs.Tank.MarkDebug"), 0,
	TEXT("Tests: 1 = log every mark laid on a tank; 2 = and lay a loose copy of it in the world at the same place."));
static TAutoConsoleVariable<int32> CVarTankTurretThrow(TEXT("zs.Tank.TurretThrow"), 1,
	TEXT("1947: 1 = a killed tank's turret is thrown off its ring and lands behind it; 0 = it lifts and drops back askew."));
// ---- Round 4 (20 Dec): small arms chip it, the war between the tanks ----
static TAutoConsoleVariable<float> CVarTankMagChip(TEXT("zs.Tank.MagChip"), 0.04f,
	TEXT("1947: what a full magazine of a rifle or sub-machine gun takes off a tank's front or side, as a share of its whole armour (0.04 = 4 % if every round strikes - from the hip at 20-30 m about half do, 2-3 %; spread over the magazine's rounds, so any gun's magazine is the same)."));
static TAutoConsoleVariable<float> CVarTankMGChip(TEXT("zs.Tank.MGChip"), 0.09f,
	TEXT("1947: the same for a machine gun's (the MG 42's) whole belt (0.09 = 9 % if every round strikes: its climb puts about four in ten on a tank at 20 m, some 3.5-4 % a belt against a magazine's 3.3 %)."));
static TAutoConsoleVariable<float> CVarTankDeckChip(TEXT("zs.Tank.DeckChip"), 8.f,
	TEXT("1947: rounds into the engine deck behind the turret take this many times as much (8: a magazine all on it some 30 %)."));
static TAutoConsoleVariable<float> CVarTankShellReach(TEXT("zs.Tank.ShellReach"), 1.2f,
	TEXT("1947: a tank shell's burst - how far it hurts, against the 4.8 m it had (1.2 = 5.8 m). Its look is zs.Tank.BlastSize."));
static TAutoConsoleVariable<float> CVarTankPlayerGap(TEXT("zs.Tank.PlayerGap"), 14.f,
	TEXT("1947: seconds between their tanks' rounds at you - all of them together (they duel our tanks first; 0 = no limit)."));
static TAutoConsoleVariable<float> CVarTankDuelSpread(TEXT("zs.Tank.DuelSpread"), 1.f,
	TEXT("1947: how wide a tank's rounds fall round another tank (1 = as tuned: the first a ranging round 2-3 m off, then 1-2 m, wider with distance - some miss, burst past it)."));
static TAutoConsoleVariable<float> CVarTankWreckBurn(TEXT("zs.Tank.WreckBurn"), 100.f,
	TEXT("1947: seconds a wreck burns (its fires and their light); then thin smoke for a minute, then nothing. 0 = to the end."));
static TAutoConsoleVariable<float> CVarTankFXRange(TEXT("zs.Tank.FXRange"), 9000.f,
	TEXT("1947: beyond this (cm) from the camera a tank throws no track dust and a wreck smokes half as often (frame rate with many tanks)."));

namespace
{
	const TCHAR* GScuffMat = TEXT("/Game/ZS/Materials/MI_ZS_BulletHole.MI_ZS_BulletHole");
	const TCHAR* GScorchMat = TEXT("/Game/ZS/Materials/M_ZS_Scorch.M_ZS_Scorch");
	// A round's scratch: paint scraped back to bright steel, streaked along its path (Tools/Import/create_tank_scratch.py).
	const TCHAR* GScratchMat = TEXT("/Game/ZS_Imported/Materials/M_ZS_TankScratch.M_ZS_TankScratch");
	// Its look: the streak texture tiled across the path (U) and along it (V; few, so it is drawn out into streaks), its
	// contrast, whether it is read inverted, the steel's brightness and how metallic.
	constexpr float GScratchTileU = 2.4f, GScratchTileV = 0.45f, GScratchContrast = 1.6f, GScratchInvert = 0.f, GScratchTint = 1.3f, GScratchMetal = 0.45f;
	const TCHAR* GTankFire = TEXT("/Game/PyroVFX/Niagara_FX/Fire/NS_Fire_FX_System_01.NS_Fire_FX_System_01");
	const TCHAR* GTankMuzzle = TEXT("/Game/GunFX/NiagaraSystem/MuzzleFlashes/Sniper/NS_Muzzle_Sniper_01.NS_Muzzle_Sniper_01");
	const TCHAR* GTankBlastDust = TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_High.NS_Impact_Dirt_High");
	const TCHAR* GTrackDust = TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Sand/NS_Impact_Sand_Med.NS_Impact_Sand_Med");
	const TCHAR* GWallHit = TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Brickwall/NS_Impact_Brickwall_High.NS_Impact_Brickwall_High");

	UNiagaraSystem* TankFX(const TCHAR* Path)
	{
		return LoadObject<UNiagaraSystem>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	constexpr float ShellSpeed = 11000.f;   // cm/s: fast, but a streak you can follow
	/** Tests: marks laid on the armour's own face, and on the box round it (its face not found). */
	int32 GFaceFound = 0, GFaceMissed = 0;
	/** When one of theirs last fired at you (world seconds, this world): zs.Tank.PlayerGap is kept between their rounds. */
	TWeakObjectPtr<UWorld> GPlayerShotWorld;
	double GPlayerShotAt = -1000.0;
	double LastShotAtPlayer(const UWorld* World)
	{
		return GPlayerShotWorld.Get() == World ? GPlayerShotAt : -1000.0;
	}
	/** Wrecks still burning (the oldest burn out first past a few: their fires and smoke cost frames). */
	TArray<TWeakObjectPtr<AZSWarTank>> GBurning;
}

AZSWarTank::AZSWarTank()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Root->SetMobility(EComponentMobility::Movable);

	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	Hull->SetupAttachment(Root);
	Hull->SetMobility(EComponentMobility::Movable);
	Turret = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Turret"));
	Turret->SetupAttachment(Hull);
	Turret->SetMobility(EComponentMobility::Movable);
	// The meshes block nothing (the boxes below do that), but they keep their shape for one thing: finding the armour's
	// own face where a round or a blast struck the box, for the mark it leaves (traced against them alone, never by a
	// channel - an object type nothing asks for, every channel ignored).
	for (UStaticMeshComponent* C : { Hull.Get(), Turret.Get() })
	{
		C->SetCollisionObjectType(ECC_Vehicle);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
	}

	HullBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HullBox"));
	HullBox->SetupAttachment(Root);
	HullBox->SetCollisionProfileName(TEXT("BlockAll"));
	HullBox->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);   // (the dead are not bulldozed into the air)
	HullBox->SetCanEverAffectNavigation(false);
	TurretBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TurretBox"));
	TurretBox->SetupAttachment(Turret);
	TurretBox->SetCollisionProfileName(TEXT("BlockAll"));
	TurretBox->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	TurretBox->SetCanEverAffectNavigation(false);

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(Turret);
	MuzzleLight->SetCastShadows(false);   // (local lights stay shadowless)
	MuzzleLight->SetIntensityUnits(ELightUnits::Candelas);
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetVolumetricScatteringIntensity(0.35f);
	MuzzleLight->SetAttenuationRadius(1800.f);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.6f, 0.3f));
	SetCanBeDamaged(true);
	// Your rounds reach it (the weapon only hurts what has health, or this tag): each one scratches it and chips a little
	// off its armour (TakeDamage). Before 20 Dec they struck sparks off it and did nothing.
	Tags.Add(TEXT("ZSShootable"));
}

void AZSWarTank::Preload(TArray<TObjectPtr<UObject>>& Out)
{
	for (const TCHAR* P : { GTankFire, GTankMuzzle, GTankBlastDust, GTrackDust, GWallHit, GScuffMat, GScratchMat, GScorchMat })
	{
		if (UObject* O = LoadObject<UObject>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Out.AddUnique(O);
		}
	}
}

void AZSWarTank::Setup(bool bInTiger, EZSRaidTeam InTeam, const TArray<FVector2D>& InRoute, const FLinearColor& InBolt, const FText& InName)
{
	bTiger = bInTiger;
	Team = InTeam;
	Bolt = InBolt;
	TankName = InName;
	Scale = bTiger ? 1.32f : 1.25f;
	// Where Blender put the turret ring and the muzzle (Saved/Blender/Meshy/Tanks/tanks.json), in the mesh's frame.
	Pivot = bTiger ? FVector(0.f, -26.f, 23.5f) : FVector(0.f, 2.f, 26.5f);
	MuzzleFromPivot = bTiger ? FVector(-13.46f, 345.97f, 50.96f) : FVector(-0.13f, 307.96f, 36.5f);
	const FString Name = bTiger ? TEXT("SM_ZS_Tiger") : TEXT("SM_ZS_Sherman");
	UStaticMesh* HullMesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Meshy/Tanks/%s_Hull.%s_Hull"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* TurretMesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Meshy/Tanks/%s_Turret.%s_Turret"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!HullMesh || !TurretMesh)
	{
		// (Not cut on this PC: the whole tank, its turret fixed.)
		HullMesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Meshy/Props/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		TurretMesh = nullptr;
	}
	if (!HullMesh)
	{
		UE_LOG(LogZS, Warning, TEXT("Tank: no %s mesh; nothing to show."), *Name);
		return;
	}
	Hull->SetStaticMesh(HullMesh);
	Turret->SetStaticMesh(TurretMesh);
	Turret->SetVisibility(TurretMesh != nullptr);
	// (The strips' glow, toned down: one instance of each material, shared by the hull and turret; Tick dims it more
	// with the camera close.)
	GlowMIDs.Reset();
	GlowBase.Reset();
	GlowShown = -1.f;
	{
		const float Glow = CVarTankGlow.GetValueOnGameThread();
		TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Made;
		for (UStaticMeshComponent* C : { Hull.Get(), Turret.Get() })
		{
			for (int32 i = 0; C && C->GetStaticMesh() && i < C->GetNumMaterials(); ++i)
			{
				UMaterialInterface* M = C->GetMaterial(i);
				float Was = 0.f;
				if (!M || !M->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("GlowStrength")), Was) || Was <= 0.f)
				{
					UE_LOG(LogZS, Log, TEXT("Tank: %s material %d (%s) has no glow to turn down."), *Name, i, M ? *M->GetName() : TEXT("none"));
					continue;
				}
				UE_LOG(LogZS, Log, TEXT("Tank: %s material %d (%s) glow %.1f -> %.1f."), *Name, i, *M->GetName(), Was, Was * FMath::Max(0.f, Glow));
				UMaterialInstanceDynamic*& D = Made.FindOrAdd(M);
				if (!D)
				{
					D = UMaterialInstanceDynamic::Create(M, this);
					D->SetScalarParameterValue(TEXT("GlowStrength"), Was * FMath::Max(0.f, Glow));
					GlowMIDs.Add(D);
					GlowBase.Add(Was);
				}
				C->SetMaterial(i, D);
			}
		}
	}
	const FBox HB = HullMesh->GetBoundingBox();
	// The barrel's side of the turret is forward (+Y as Meshy made them; turned to the actor's +X).
	if (TurretMesh)
	{
		const FBox TB = TurretMesh->GetBoundingBox();
		MeshYaw = TB.Max.Y >= -TB.Min.Y ? -90.f : 90.f;
		if (MeshYaw > 0.f)
		{
			MuzzleFromPivot.Y = -MuzzleFromPivot.Y;
		}
		// The turret's body (not its barrel) for the box rounds strike.
		const float Back = MeshYaw < 0.f ? TB.Min.Y : TB.Max.Y;
		TurretBox->SetRelativeLocation(FVector(0.f, 0.f, TB.Max.Z * 0.32f));
		TurretBox->SetBoxExtent(FVector(TB.GetExtent().X * 0.92f, FMath::Abs(Back) * 0.95f, TB.Max.Z * 0.34f));
	}
	else
	{
		TurretBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Hull->SetRelativeScale3D(FVector(Scale));
	Hull->SetRelativeRotation(FRotator(0.f, MeshYaw, 0.f));
	Hull->SetRelativeLocation(FVector(0.f, 0.f, -HB.Min.Z * Scale));
	Turret->SetRelativeLocation(Pivot);
	Turret->SetRelativeRotation(FRotator::ZeroRotator);
	MuzzleLight->SetRelativeLocation(MuzzleFromPivot + FVector(0.f, 0.f, 10.f));
	// The hull's box: from the bottom to the deck, its length and width (mesh Y is the actor's X).
	const float Sign = MeshYaw < 0.f ? 1.f : -1.f;
	const float FrontX = (Sign > 0.f ? HB.Max.Y : -HB.Min.Y) * Scale, BackX = (Sign > 0.f ? HB.Min.Y : -HB.Max.Y) * Scale;
	const float DeckZ = (Pivot.Z - HB.Min.Z) * Scale;
	HalfLength = 0.5f * (FrontX - BackX);
	HalfWidth = HB.GetExtent().X * Scale;
	HullBox->SetBoxExtent(FVector(HalfLength, HalfWidth * 0.96f, DeckZ * 0.5f));
	HullBox->SetRelativeLocation(FVector(0.5f * (FrontX + BackX), 0.f, DeckZ * 0.5f));
	Paint.Reset();
	PaintTint.Reset();
	PaintSat.Reset();
	PaintRough.Reset();
	PaintMetal.Reset();
	for (UStaticMeshComponent* C : { Hull.Get(), Turret.Get() })
	{
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance(i))
			{
				// (What it was made with, to wear from: the Meshy master's Tint, Saturation, RoughnessScale, MetalScale.)
				FLinearColor Tint = FLinearColor::White;
				float Sat = 1.08f, Rough = 1.f, Metal = 1.f;
				MID->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Tint")), Tint);
				MID->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Saturation")), Sat);
				MID->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("RoughnessScale")), Rough);
				MID->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("MetalScale")), Metal);
				Paint.Add(MID);
				PaintTint.Add(Tint);
				PaintSat.Add(Sat);
				PaintRough.Add(Rough);
				PaintMetal.Add(Metal);
			}
		}
	}
	MaxHealth = Health = (Team == EZSRaidTeam::Hostile ? 900.f : 1600.f) * FMath::Max(0.1f, CVarTankArmour.GetValueOnGameThread());
	Cruise = CruiseWhole = bTiger ? 230.f : 260.f;
	WearStage = 0;
	WearShown = -1.f;
	SetRoute(InRoute);
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); Raid && Team == EZSRaidTeam::Hostile)
	{
		Raid->MarkHostileBlaster(this);   // (its shells' blasts are the enemy's, under the mission's rules)
	}
	NextShot = GetWorld()->GetTimeSeconds() + 4.0;
	NextLook = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.0, 0.6);   // (several tanks: not all looking round in the same frame)
	UE_LOG(LogZS, Log, TEXT("Tank: %s (%s, %s) at %s; %.0f x %.0f cm, turret %s, %d route points."), *TankName.ToString(), *Name,
		Team == EZSRaidTeam::Hostile ? TEXT("theirs") : TEXT("ours"), *GetActorLocation().ToCompactString(), HalfLength * 2.f, HalfWidth * 2.f,
		TurretMesh ? TEXT("turning") : TEXT("fixed"), Route.Num());
}

void AZSWarTank::SetRoute(const TArray<FVector2D>& InRoute)
{
	Route = InRoute;
	Leg = 0;
	bArrived = false;
	// Round whatever stands across the way (walls, heaps, sandbags, wrecks): it drives through anything it is not told of.
	if (GetWorld() && GetWorld()->HasBegunPlay() && HalfWidth > 0.f)
	{
		ClearRoute();
	}
	// (zs.Tank.Debug: what of the town lies across each leg - it drives through walls it does not know of.)
	if (CVarTankDebug.GetValueOnGameThread() != 0 && GetWorld())
	{
		FVector2D From(GetActorLocation());
		for (const FVector2D& To : Route)
		{
			if (FVector2D::DistSquared(From, To) < 1.f)
			{
				continue;   // (a leg of no length has no way to face)
			}
			TArray<FHitResult> Hits;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankRoute), false, this);
			const float Z = GetActorLocation().Z + 160.f;
			const FVector Dir = FVector(To - From, 0.f).GetSafeNormal();
			GetWorld()->SweepMultiByObjectType(Hits, FVector(From, Z), FVector(To, Z), FRotationMatrix::MakeFromX(Dir).ToQuat(), FCollisionObjectQueryParams(ECC_WorldStatic),
				FCollisionShape::MakeBox(FVector(50.f, HalfWidth, 90.f)), Q);
			for (const FHitResult& H : Hits)
			{
				UE_LOG(LogZS, Log, TEXT("Tank debug: %s's leg %s -> %s crosses %s / %s at %s."), *TankName.ToString(), *From.ToString(), *To.ToString(),
					H.GetActor() ? *H.GetActor()->GetName() : TEXT("-"), H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"), *H.ImpactPoint.ToCompactString());
			}
			From = To;
		}
	}
}

bool AZSWarTank::LegBlocked(const FVector2D& From, const FVector2D& To, FVector* OutWhere) const
{
	const FVector2D D = To - From;
	if (D.SizeSquared() < 1.f || !GetWorld())
	{
		return false;
	}
	// A box as wide as the tank (and a little), from 70 cm to 2.5 m over the higher end's ground: walls, heaps, sandbags,
	// tank traps, wrecks and other tanks (their boxes block all) - not the street, the kerbs, men, crates or stones.
	const float Z = FMath::Max(AZSRaidTerrain::HeightAt(From.X, From.Y), AZSRaidTerrain::HeightAt(To.X, To.Y)) + 160.f;
	const FVector Dir(D.GetSafeNormal(), 0.f);
	TArray<FHitResult> Hits;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankLeg), false, this);
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_WorldStatic);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->SweepMultiByObjectType(Hits, FVector(From, Z), FVector(To, Z), FRotationMatrix::MakeFromX(Dir).ToQuat(), Types,
		FCollisionShape::MakeBox(FVector(60.f, HalfWidth + 50.f, 90.f)), Q);
	for (const FHitResult& H : Hits)
	{
		const AActor* A = H.GetActor();
		// (Already in it where the leg starts - it drives out; the ground; men and loose things.)
		if (H.bStartPenetrating || !A || A->IsA<AZSRaidTerrain>() || Cast<APawn>(A) || (H.GetComponent() && H.GetComponent()->IsSimulatingPhysics()))
		{
			continue;
		}
		if (OutWhere)
		{
			*OutWhere = H.ImpactPoint;
		}
		return true;
	}
	return false;
}

bool AZSWarTank::ClearRoute()
{
	FVector2D From(GetActorLocation());
	int32 Fixed = 0, Stuck = 0;
	for (int32 i = Leg; i < Route.Num() && i < Leg + 8; ++i)
	{
		const FVector2D To = Route[i];
		FVector Where;
		if (FVector2D::DistSquared(From, To) < FMath::Square(150.f) || !LegBlocked(From, To, &Where))
		{
			From = To;
			continue;
		}
		const FVector2D Dir = (To - From).GetSafeNormal();
		const FVector2D Perp(-Dir.Y, Dir.X);
		bool bFixed = false;
		// The leg's end slid sideways to the first clear one.
		for (const float Off : { 350.f, -350.f, 700.f, -700.f, 1000.f, -1000.f })
		{
			if (!LegBlocked(From, To + Perp * Off))
			{
				Route[i] = To + Perp * Off;
				bFixed = true;
				break;
			}
		}
		// Else a point put in beside what is in the way, and on from there.
		if (!bFixed)
		{
			const float Along = FMath::Max(0.f, FVector2D::DotProduct(FVector2D(Where) - From, Dir) - 200.f);
			for (const float Off : { 500.f, -500.f, 900.f, -900.f, 1300.f, -1300.f })
			{
				const FVector2D Mid = From + Dir * Along + Perp * Off;
				if (!LegBlocked(From, Mid) && !LegBlocked(Mid, To))
				{
					Route.Insert(Mid, i);
					bFixed = true;
					break;
				}
			}
		}
		++(bFixed ? Fixed : Stuck);
		From = Route[i];
	}
	if ((Fixed > 0 || Stuck > 0) && CVarTankDebug.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogZS, Log, TEXT("Tank: %s's route cleared round %d things in its way (%d left: it drives through them)."), *TankName.ToString(), Fixed, Stuck);
	}
	return Fixed > 0 && Stuck == 0;
}

FVector AZSWarTank::GetMuzzle() const
{
	return Turret && Turret->GetStaticMesh() ? Turret->GetComponentTransform().TransformPosition(MuzzleFromPivot)
		: GetActorLocation() + GetActorForwardVector() * HalfLength * 1.3f + FVector(0.f, 0.f, 220.f);
}

FVector AZSWarTank::GetCentre() const
{
	return HullBox ? HullBox->GetComponentLocation() : GetActorLocation();
}

float AZSWarTank::SinceFired() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds() - LastShot);
}

float AZSWarTank::DistanceTo(const FVector& At) const
{
	const FTransform X = HullBox->GetComponentTransform();
	const FVector L = X.InverseTransformPositionNoScale(At);
	const FVector E = HullBox->GetScaledBoxExtent() + FVector(0.f, 0.f, 80.f);
	const FVector C(FMath::Clamp(L.X, -E.X, E.X), FMath::Clamp(L.Y, -E.Y, E.Y), FMath::Clamp(L.Z, -E.Z, E.Z));
	return (L - C).Size();
}

void AZSWarTank::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The strips: full from 12 m, down to 30 % with the camera pressed to the hull (beside it in cover they lit two
	// thirds of the screen cyan).
	if (GlowMIDs.Num() && IsAlive())
	{
		const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
		const float D = Cam ? FVector::Dist(Cam->GetCameraLocation(), GetCentre()) : 1.e5f;
		float Shown = FMath::Max(0.f, CVarTankGlow.GetValueOnGameThread()) * FMath::Lerp(0.3f, 1.f, FMath::Clamp((D - 350.f) / 850.f, 0.f, 1.f));
		// (Badly hurt: its strips stutter, the power to them failing - mostly on, dropping out for a moment now and then.)
		if (WearStage >= 2)
		{
			const double W = GetWorld()->GetTimeSeconds();
			const float Gutter = FMath::Sin(W * 17.3) * FMath::Sin(W * 4.1 + 1.3) * FMath::Sin(W * 1.7);
			Shown *= Gutter > 0.35f ? 0.08f : (0.72f + 0.28f * FMath::Sin(W * 31.0));
		}
		if (FMath::Abs(Shown - GlowShown) > 0.01f)
		{
			GlowShown = Shown;
			for (int32 i = 0; i < GlowMIDs.Num(); ++i)
			{
				if (GlowMIDs[i]) { GlowMIDs[i]->SetScalarParameterValue(TEXT("GlowStrength"), GlowBase[i] * Shown); }
			}
		}
	}
	const double Now = GetWorld()->GetTimeSeconds();
	TickShells();
	if (Now >= NextFree)
	{
		NextFree = Now + 0.75;
		FreeWedged(Now);
	}
	if (!IsAlive())
	{
		TickWreck(Now, DeltaSeconds);
		return;
	}
	TickWear(Now);
	if (Now >= NextLook)
	{
		NextLook = Now + FMath::FRandRange(0.5, 0.7);
		PickTarget();
	}
	if (CVarTankDebug.GetValueOnGameThread() != 0 && FMath::FloorToInt(Now / 4.0) != FMath::FloorToInt((Now - DeltaSeconds) / 4.0))
	{
		UE_LOG(LogZS, Log, TEXT("Tank debug: %s at %s yaw %.0f, leg %d of %d, %.0f cm/s, turret %.0f, target %s, halted %.1f s, blocked %.1f s."), *TankName.ToString(),
			*GetActorLocation().ToCompactString(), GetActorRotation().Yaw, Leg, Route.Num(), Speed, TurretYaw, Target.IsValid() ? *Target->GetName() : TEXT("none"),
			FMath::Max(0.0, HaltUntil - Now), Blocked);
	}
	Drive(DeltaSeconds);
	Aim(DeltaSeconds);
	// The flash at the muzzle dies at once; the gun runs back out.
	const float Since = static_cast<float>(Now - LastShot);
	MuzzleLight->SetIntensity(Since < 0.18f ? 2400.f * FMath::Square(1.f - Since / 0.18f) : 0.f);
	Recoil = FMath::Max(0.f, Recoil - DeltaSeconds * 1.6f);
}

void AZSWarTank::FreeWedged(double Now)
{
	// (Round 6: in Paris a man ran on the spot against our parked tank for 23 seconds, caught between its
	// hull and what stood behind him.)
	if (!HullBox)
	{
		return;
	}
	LetThrough.RemoveAll([this](const TWeakObjectPtr<AZSRaidSoldier>& Man)
	{
		AZSRaidSoldier* S = Man.Get();
		UCapsuleComponent* Cap = S ? S->GetCapsuleComponent() : nullptr;
		if (!Cap)
		{
			return true;
		}
		if (S->IsFit() && HullBox->OverlapComponent(Cap->GetComponentLocation(), FQuat::Identity, Cap->GetCollisionShape(5.f)))
		{
			return false;   // (still on his way out)
		}
		Cap->IgnoreActorWhenMoving(this, false);
		return true;
	});
	TMap<TWeakObjectPtr<AZSRaidSoldier>, FVector> Seen;
	for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It)
	{
		AZSRaidSoldier* S = *It;
		UCapsuleComponent* Cap = S->GetCapsuleComponent();
		if (!S->IsFit() || !Cap || LetThrough.Contains(S) || FVector::DistSquared(S->GetActorLocation(), GetCentre()) > FMath::Square(900.f)
			|| !HullBox->OverlapComponent(Cap->GetComponentLocation(), FQuat::Identity, Cap->GetCollisionShape(-0.2f)))
		{
			continue;
		}
		const FVector P = S->GetActorLocation();
		const FVector* Was = WedgedAt.Find(S);
		if (!Was || FVector::DistSquared(*Was, P) > FMath::Square(5.f))
		{
			Seen.Add(S, P);
			continue;
		}
		// Clear ground beside the hull, the nearest first: straight out from the side he is on, then along to either end.
		const FTransform X = HullBox->GetComponentTransform();
		const FVector E = HullBox->GetScaledBoxExtent(), L = X.InverseTransformPositionNoScale(P);
		const float Off = Cap->GetScaledCapsuleRadius() + 45.f, SX = L.X < 0.f ? -1.f : 1.f, SY = L.Y < 0.f ? -1.f : 1.f;
		TArray<FVector, TInlineAllocator<6>> Spots = { FVector(L.X, SY * (E.Y + Off), L.Z), FVector(SX * (E.X + Off), L.Y, L.Z), FVector(SX * (E.X + Off), SY * (E.Y + Off), L.Z),
			FVector(-SX * (E.X + Off), SY * (E.Y + Off), L.Z), FVector(SX * (E.X + Off), -SY * (E.Y + Off), L.Z), FVector(L.X, -SY * (E.Y + Off), L.Z) };
		Spots.Sort([&L](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, L) < FVector::DistSquared2D(B, L); });
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankWedged), false, S);
		Q.AddIgnoredActor(this);
		for (const FVector& Spot : Spots)
		{
			FVector To = X.TransformPositionNoScale(Spot);
			To.Z = P.Z;
			const FVector Up(0.f, 0.f, 20.f);   // (over what lies about on the ground)
			FHitResult H;
			if (GetWorld()->OverlapBlockingTestByChannel(To + Up, FQuat::Identity, ECC_Pawn, Cap->GetCollisionShape(), Q)
				|| GetWorld()->SweepSingleByChannel(H, P + Up, To + Up, FQuat::Identity, ECC_Pawn, Cap->GetCollisionShape(-6.f), Q))
			{
				continue;
			}
			Cap->IgnoreActorWhenMoving(this, true);
			LetThrough.Add(S);
			S->ClearRoadFor(To, Now + 2.0);
			UE_LOG(LogZS, Log, TEXT("Tank: a man wedged against %s at (%.1f, %.1f) m let past its edge to clear ground %.1f m off."), *TankName.ToString(), P.X / 100.f, P.Y / 100.f, FVector::Dist2D(P, To) / 100.f);
			break;
		}
	}
	WedgedAt = MoveTemp(Seen);
}

void AZSWarTank::Drive(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	FVector P = GetActorLocation();
	float Yaw = GetActorRotation().Yaw;
	float Want = 0.f;
	float YawErr = 0.f;
	if (Route.IsValidIndex(Leg))
	{
		const FVector2D To = Route[Leg] - FVector2D(P);
		const float Dist = To.Size();
		const bool bLast = Leg == Route.Num() - 1;
		if (Dist < (bLast ? 120.f : 260.f))
		{
			++Leg;
			if (bLast && !bArrived)
			{
				bArrived = true;
				ArrivedAt = Now;
				UE_LOG(LogZS, Log, TEXT("Tank: %s in position at %s."), *TankName.ToString(), *P.ToCompactString());
			}
		}
		else
		{
			// Now and then: has something come across its way since the route was laid (a wreck, a tank parked)?
			if (Now >= NextRouteCheck)
			{
				NextRouteCheck = Now + 1.5;
				const FVector2D Ahead = FVector2D(P) + To.GetSafeNormal() * FMath::Min(Dist, 2500.f);
				// (Still in its way after that - up to 19 long sweeps a time: looked at again in 6.5 s, not 1.5.)
				if (LegBlocked(FVector2D(P), Ahead) && !ClearRoute())
				{
					NextRouteCheck = Now + 6.5;
				}
			}
			const float Bearing = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			YawErr = FMath::FindDeltaAngleDegrees(Yaw, Bearing);
			// A short way back (a post behind it, round a wreck): it backs up rather than turn its tail to the enemy (once
			// backing, it keeps on backing for that leg).
			const bool bBack = Speed < -10.f ? FMath::Abs(YawErr) > 90.f : (FMath::Abs(YawErr) > 130.f && Dist < 2200.f);
			if (bBack)
			{
				YawErr = FMath::FindDeltaAngleDegrees(Yaw, Bearing + 180.f);
			}
			// Pivots on its tracks for a hard turn; drives on round a gentle one; brakes in time to stop at the end.
			Want = FMath::Abs(YawErr) > 25.f ? 0.f : Cruise * (1.f - FMath::Abs(YawErr) / 40.f) * (bBack ? 0.55f : 1.f);
			if (bLast)
			{
				Want = FMath::Min(Want, FMath::Sqrt(2.f * 160.f * FMath::Max(0.f, Dist - 100.f)));
			}
			Want *= bBack ? -1.f : 1.f;
			const float TurnRate = 15.f * DeltaSeconds;
			Yaw += FMath::Clamp(YawErr, -TurnRate, TurnRate);
		}
	}
	// Firing from the halt; and it will not drive over a man in its way.
	if (Now < HaltUntil)
	{
		Want = 0.f;
	}
	if (Want != 0.f)
	{
		bool bPawnAhead = false;
		// (Which way it is going: ahead, or backing.)
		const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector() * (Want < 0.f ? -1.f : 1.f);
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			// (The dead are not in its way: its boxes pass through bodies rather than throw them. A wounded man is.)
			AZSRaidSoldier* Man = Cast<AZSRaidSoldier>(*It);
			if (Man ? !Man->IsAlive() : (Cast<AZSPlayerCharacter>(*It) && Cast<AZSPlayerCharacter>(*It)->GetHealthComponent()
				&& Cast<AZSPlayerCharacter>(*It)->GetHealthComponent()->IsDead()))
			{
				continue;
			}
			const FVector D = It->GetActorLocation() - P;
			const float Ahead = FVector::DotProduct(D, Fwd);
			const FVector Rt = FVector::CrossProduct(FVector::UpVector, Fwd);
			const float Across = FVector::DotProduct(D, Rt);
			const float Aside = FMath::Abs(Across);
			if (Ahead > 0.f && Ahead < HalfLength + 320.f && Aside < HalfWidth + 140.f && FMath::Abs(D.Z) < 400.f)
			{
				// One of its own on his feet in the road: he is told to get out of it, to the nearer side, for a
				// few seconds (asked again each time while he is still there).
				if (Man && Man->Team == Team && Man->IsFit())
				{
					const float SideSign = Across >= 0.f ? 1.f : -1.f;
					Man->ClearRoadFor(It->GetActorLocation() + Rt * SideSign * (HalfWidth + 420.f - Aside) + Fwd * 150.f, Now + 4.0);
				}
				// (It waits for him: it does not push through a living man.)
				bPawnAhead = true;
				Want = 0.f;
				Blocked += DeltaSeconds;
				break;
			}
		}
		if (!bPawnAhead)
		{
			Blocked = 0.f;
		}
	}
	// (Gathering way slowly, either way; braking harder.)
	const float Accel = FMath::Abs(Want) > FMath::Abs(Speed) && Want * Speed >= 0.f ? 90.f : 200.f;
	Speed = FMath::FInterpConstantTo(Speed, Want, DeltaSeconds, Accel);
	const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector();
	P += Fwd * Speed * DeltaSeconds;
	// On the ground: its height, and its nose and sides following the lie of it (slowly: it is heavy).
	const FVector Rt = FVector::CrossProduct(FVector::UpVector, Fwd);
	const float HF = AZSRaidTerrain::HeightAt(P.X + Fwd.X * HalfLength * 0.8f, P.Y + Fwd.Y * HalfLength * 0.8f);
	const float HB = AZSRaidTerrain::HeightAt(P.X - Fwd.X * HalfLength * 0.8f, P.Y - Fwd.Y * HalfLength * 0.8f);
	const float HL = AZSRaidTerrain::HeightAt(P.X - Rt.X * HalfWidth, P.Y - Rt.Y * HalfWidth);
	const float HR = AZSRaidTerrain::HeightAt(P.X + Rt.X * HalfWidth, P.Y + Rt.Y * HalfWidth);
	P.Z = FMath::Max(0.5f * (HF + HB), 0.5f * (HL + HR));
	const float WantPitch = FMath::RadiansToDegrees(FMath::Atan2(HF - HB, HalfLength * 1.6f));
	const float WantRoll = FMath::RadiansToDegrees(FMath::Atan2(HL - HR, HalfWidth * 2.f));
	Pitch = FMath::FInterpTo(Pitch, WantPitch, DeltaSeconds, 3.f);
	Roll = FMath::FInterpTo(Roll, WantRoll, DeltaSeconds, 3.f);
	// The kick of its own gun: the hull rocks back away from the shot.
	const float Kick = Recoil * Recoil * 2.2f;
	const float TY = FMath::DegreesToRadians(TurretYaw);
	// A little bounce on its suspension as it rolls.
	const float Moving = FMath::Abs(Speed);
	float Bob = Moving > 20.f ? 0.35f * FMath::Sin(GetWorld()->GetTimeSeconds() * 5.1) * (Moving / Cruise) : 0.f;
	// Limping (a third of its armour left): a lurch every turn of a broken track, and it lists to the side it was hit on.
	float List = 0.f;
	if (WearStage >= 2)
	{
		List = 1.4f * ListSide;
		if (Moving > 20.f)
		{
			Bob += 1.1f * FMath::Pow(FMath::Max(0.f, static_cast<float>(FMath::Sin(GetWorld()->GetTimeSeconds() * 2.6))), 12.f) * FMath::Min(1.f, Moving / 80.f);
		}
	}
	SetActorLocationAndRotation(P, FRotator(Pitch + Bob - Kick * FMath::Cos(TY), Yaw, Roll + List + Kick * FMath::Sin(TY)));
	// The dust its tracks throw up behind it.
	if (Moving > 60.f && Now >= NextDust)
	{
		NextDust = Now + 0.3;
		// (Not for one far off: with six or eight tanks about, their dust was a hundred effects a second nobody saw.)
		const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
		const bool bFar = Cam && FVector::DistSquared(Cam->GetCameraLocation(), P) > FMath::Square(CVarTankFXRange.GetValueOnGameThread());
		if (UNiagaraSystem* Dust = bFar ? nullptr : TankFX(GTrackDust))
		{
			for (const float Side : { -1.f, 1.f })
			{
				const FVector At = P - Fwd * HalfLength * 0.85f + Rt * Side * HalfWidth * 0.75f + FVector(0.f, 0.f, 15.f);
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Dust, At, (-Fwd + FVector(0.f, 0.f, 0.5f)).Rotation(), FVector(1.4f), true, true, ENCPoolMethod::AutoRelease);
			}
		}
	}
}

bool AZSWarTank::CanSee(const FVector& From, const AActor* Who, const FVector& Point) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankSight), false, this);
	Q.AddIgnoredActor(Who);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, Point, ECC_Visibility, Q))
	{
		return true;
	}
	return Cast<APawn>(Hit.GetActor()) != nullptr;
}

bool AZSWarTank::LineOfFire(const AActor* Who, const FVector& Point) const
{
	if (!Turret || CVarTankFireLine.GetValueOnGameThread() == 0)
	{
		return true;
	}
	// Where the muzzle would be with the turret round toward it: the ring, out along the barrel's reach, at its height.
	const FVector Ring = Turret->GetComponentLocation();
	const FVector Now = GetMuzzle();
	const float Reach = FVector::Dist2D(Now, Ring);
	const FVector Toward = FVector(Point.X - Ring.X, Point.Y - Ring.Y, 0.f).GetSafeNormal();
	const FVector From = FVector(Ring.X, Ring.Y, Now.Z) + Toward * Reach;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankFireLine), false, this);
	Q.AddIgnoredActor(Who);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, Point, ECC_Visibility, Q))
	{
		return true;
	}
	// (A man in the way is in the way of the shot too, but that is a target, not a wall; and a hit within a few metres
	// of the point is the same burst - a man at a window, a tank behind a heap.)
	// A tank in the way only if it is a living one of the other side's (a burning wreck or one of ours is a wall).
	if (const AZSWarTank* InWay = Cast<AZSWarTank>(Hit.GetActor()))
	{
		if (InWay->Team == Team && InWay->IsAlive())
		{
			return false;   // (never through one of our own)
		}
		return InWay->IsAlive() || FVector::Dist(Hit.ImpactPoint, Point) < 380.f;
	}
	return Cast<APawn>(Hit.GetActor()) != nullptr || FVector::Dist(Hit.ImpactPoint, Point) < 380.f;
}

void AZSWarTank::PickTarget()
{
	const float Range = (Team == EZSRaidTeam::Hostile ? 7500.f : 9500.f) * FMath::Max(0.1f, CVarTankRange.GetValueOnGameThread());
	const FVector Eye = Turret && Turret->GetStaticMesh() ? Turret->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, 90.f)) : GetActorLocation() + FVector(0.f, 0.f, 250.f);
	struct FCand { AActor* Who; FVector Point; float Dist; };
	TArray<FCand> Cands;
	// Ours (for theirs to shoot at): you, and the squad. Theirs (for ours): their soldiers.
	TArray<FVector> Friends;
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const bool bMeAlive = Me && !(Me->GetHealthComponent() && Me->GetHealthComponent()->IsDead());
	if (bMeAlive)
	{
		if (Team == EZSRaidTeam::Hostile)
		{
			Cands.Add({ Me, Me->GetActorLocation() + FVector(0.f, 0.f, 30.f), 0.f });
		}
		else
		{
			Friends.Add(Me->GetActorLocation());
		}
	}
	for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It)
	{
		if (!It->IsFit())
		{
			continue;
		}
		if (It->Team != Team)
		{
			Cands.Add({ *It, It->GetChestLocation(), 0.f });
		}
		else
		{
			Friends.Add(It->GetActorLocation());
		}
	}
	for (TActorIterator<AZSWarTank> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->IsAlive() && It->Team != Team)
		{
			Cands.Add({ *It, It->GetCentre() + FVector(0.f, 0.f, 60.f), 0.f });
		}
	}
	AActor* Best = nullptr;
	const AActor* Current = Target.Get();
	// (Another tank it engages from further off - the length of the street: a tank is a tank's first business.)
	const float TankRange = Range * FMath::Max(1.f, CVarTankDuelRange.GetValueOnGameThread());
	// You: not while one of theirs has just fired at you (zs.Tank.PlayerGap, all their tanks together).
	const float Gap = FMath::Max(0.f, CVarTankPlayerGap.GetValueOnGameThread());
	const bool bMeResting = Team == EZSRaidTeam::Hostile && Gap > 0.f && GetWorld()->GetTimeSeconds() - LastShotAtPlayer(GetWorld()) < Gap;
	// Ranked first, then looked at best-first: the traces only until one is in sight (with eight tanks and sixty men,
	// tracing every one that ranked better was hundreds of traces a second).
	struct FRanked { int32 Index; float Rank; };
	TArray<FRanked, TInlineAllocator<64>> Ranked;
	for (int32 i = 0; i < Cands.Num(); ++i)
	{
		FCand& C = Cands[i];
		C.Dist = FVector::Dist(C.Point, Eye);
		const bool bTankCand = Cast<AZSWarTank>(C.Who) != nullptr;
		// (Too near for its gun - it will not fire under nine metres - or one it just could not safely fire on.)
		if (C.Dist > (bTankCand ? TankRange : Range) || C.Dist < 950.f || (C.Who == Refused.Get() && GetWorld()->GetTimeSeconds() < RefusedUntil)
			|| (bMeResting && C.Who == Me))
		{
			continue;
		}
		// Ours never shells close to our own (twelve metres).
		if (Team != EZSRaidTeam::Hostile && !bTankCand)
		{
			bool bClose = false;
			for (const FVector& F : Friends)
			{
				bClose |= FVector::DistSquared2D(F, C.Point) < FMath::Square(1200.f);
			}
			if (bClose)
			{
				continue;
			}
		}
		// (What it is already on it keeps, unless something is much nearer; a tank before a man.)
		// (0.45 was not enough: the Bulldog kept shelling riflemen at 15 m while the Tiger shot it to pieces from 100.)
		Ranked.Add({ i, (C.Who == Current ? C.Dist * 0.7f : C.Dist) * (bTankCand ? 0.1f : 1.f) });
	}
	Ranked.Sort([](const FRanked& A, const FRanked& B) { return A.Rank < B.Rank; });
	for (int32 k = 0; k < Ranked.Num() && k < 6; ++k)
	{
		const FCand& C = Cands[Ranked[k].Index];
		if (CanSee(Eye, C.Who, C.Point) && LineOfFire(C.Who, C.Point))
		{
			Best = C.Who;
			break;
		}
	}
	if (Best != Current)
	{
		Target = Best;
		ShotsAtTarget = 0;
		bLastRefused = false;
		if (Best)
		{
			// (Time to lay the gun on a new one.)
			NextShot = FMath::Max(NextShot, GetWorld()->GetTimeSeconds() + 2.5);
		}
	}
}

void AZSWarTank::Aim(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	float WantRel = 0.f;
	const AActor* T = Target.Get();
	if (T)
	{
		const FVector PivotWorld = Turret->GetComponentLocation();
		const FVector To = (T->GetActorLocation() - PivotWorld);
		WantRel = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
	}
	const float Rate = (T ? 22.f : 9.f) * DeltaSeconds * (WearStage >= 2 ? 0.7f : 1.f);   // (hurt, its traverse drags)
	const float Err = FMath::FindDeltaAngleDegrees(TurretYaw, WantRel);
	TurretYaw = FRotator::NormalizeAxis(TurretYaw + FMath::Clamp(Err, -Rate, Rate));
	// (The mesh's frame is turned from the actor's, but a yaw about its own up is the same turn.)
	Turret->SetRelativeRotation(FRotator(0.f, TurretYaw, 0.f));
	Turret->SetRelativeLocation(Pivot - FVector(0.f, (MeshYaw < 0.f ? 1.f : -1.f) * 14.f * Recoil * Recoil, 0.f));
	if (!T)
	{
		return;
	}
	if (Now >= NextShot - 1.5 && Speed != 0.f && FMath::Abs(Err) < 30.f && !bLastRefused)
	{
		HaltUntil = Now + 3.f;   // (stops to shoot, once the gun is nearly on)
	}
	if (FMath::Abs(Err) < 1.5f && Now >= NextShot && FMath::Abs(Speed) < 30.f)
	{
		Fire();
	}
}

bool AZSWarTank::FireAt(const FVector& Point, bool bForce)
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const FVector Muzzle = GetMuzzle();
	FVector Dir = (Point - Muzzle).GetSafeNormal();
	// Where it strikes: the first thing in the way, or past the aim point onto the ground.
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankShell), false, this);
	const FVector End = Point + Dir * 1500.f;
	FShell S;
	S.From = Muzzle;
	if (World->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Visibility, Q))
	{
		S.To = Hit.ImpactPoint;
		S.Normal = Hit.ImpactNormal;
		S.bWall = Hit.ImpactNormal.Z < 0.6f && !Cast<APawn>(Hit.GetActor()) && !Cast<AZSWarTank>(Hit.GetActor());
		S.HitTank = Cast<AZSWarTank>(Hit.GetActor());
		S.bOnTank = S.HitTank.IsValid();
	}
	else
	{
		S.To = End;
		S.Normal = FVector::UpVector;
	}
	const float Dist = FVector::Dist(Muzzle, S.To);
	if (!bForce)
	{
		// Not into something right in front of its own gun.
		if (Dist < 900.f)
		{
			return false;
		}
		// Not into a house front well short of what it is aiming at (the turret turned while a wall came between).
		if (S.bWall && Dist < FVector::Dist(Muzzle, Point) - 450.f && CVarTankFireLine.GetValueOnGameThread() != 0)
		{
			UE_LOG(LogZS, Log, TEXT("Tank: %s holds fire - a wall %.0f m out, short of the target."), *TankName.ToString(), Dist / 100.f);
			return false;
		}
		// Ours: not through, on or near our own (the player and the squad): twelve metres from where it bursts, and
		// nobody within two of its path.
		if (Team != EZSRaidTeam::Hostile)
		{
			TArray<FVector> Ours;
			if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				Ours.Add(Me->GetActorLocation());
			}
			for (TActorIterator<AZSRaidSoldier> It(World); It; ++It)
			{
				if (It->Team == Team && It->IsFit())
				{
					Ours.Add(It->GetActorLocation());
				}
			}
			for (const FVector& F : Ours)
			{
				if (FVector::Dist(F, S.To) < 1200.f || FMath::PointDistToSegment(F, Muzzle, S.To) < 220.f)
				{
					return false;
				}
			}
		}
	}
	S.ArriveAt = Now + Dist / ShellSpeed;
	Shells.Add(S);
	if (UZSTracerSubsystem* Tracers = World->GetSubsystem<UZSTracerSubsystem>())
	{
		Tracers->Fire(Muzzle, S.To, false, ShellSpeed, 620.f, FLinearColor(Bolt.R, Bolt.G, Bolt.B, 1.f));
	}
	// The gun's blast: flame and smoke out of the muzzle, the dust it kicks up off the street, the flash and the noise.
	const FRotator GunRot = Dir.Rotation();
	// (Smaller beside the player's eye: five times a rifle's flash at two metres is a white screen.)
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const float Near = Cam ? FMath::Lerp(0.3f, 1.f, FMath::Clamp(float(FVector::Dist(Cam->GetCameraLocation(), Muzzle)) / 1200.f, 0.f, 1.f)) : 1.f;
	const float Coloured = CVarTankFlash.GetValueOnGameThread();
	if (UZSBloodSubsystem* FXs = Coloured > 0.f ? World->GetSubsystem<UZSBloodSubsystem>() : nullptr)
	{
		// (In its side's colour, as every rifle of the war: the pack's flash at five times its size was lime green.)
		FXs->SpawnBoltFlash(Muzzle, Dir, FLinearColor(Bolt.R, Bolt.G, Bolt.B, 1.f), FMath::Clamp(Coloured, 0.f, 20.f) * Near);
		FXs->SpawnBoltFlash(Muzzle + Dir * 40.f * Near, Dir, FLinearColor(1.f, 0.42f, 0.1f, 1.f), 0.7f * FMath::Clamp(Coloured, 0.f, 20.f) * Near);   // (and the powder's own fire in it)
	}
	else if (UNiagaraSystem* Flash = TankFX(GTankMuzzle))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Flash, Muzzle, GunRot, FVector(5.f * Near), true, true, ENCPoolMethod::AutoRelease);
	}
	if (UNiagaraSystem* Dust = TankFX(GTankBlastDust))
	{
		const FVector Under = AZSRaidTerrain::OnGround(Muzzle.X, Muzzle.Y, 10.f);
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Dust, Under, FRotator(90.f, 0.f, 0.f), FVector(2.6f), true, true, ENCPoolMethod::AutoRelease);
	}
	if (AZSGameMode_Raid* Raid = World->GetAuthGameMode<AZSGameMode_Raid>())
	{
		Raid->AudioGunshot(Muzzle, false, false, 4.2f);
		Raid->ReportNoise(Muzzle, Muzzle, 9000.f, Team, true);
	}
	// Whoever stands by it feels the gun go off.
	if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		const float D = FVector::Dist(Me->GetActorLocation(), Muzzle);
		if (D < 2500.f)
		{
			Me->AddSuppression(0.35f * (1.f - D / 2500.f));
		}
	}
	LastShot = Now;
	Recoil = 1.f;
	UE_LOG(LogZS, Log, TEXT("Tank: %s fires at %s (%.0f m%s)."), *TankName.ToString(), Target.IsValid() ? *Target->GetName() : TEXT("a point"), Dist / 100.f,
		S.bWall ? TEXT(", into a wall") : TEXT(""));
	return true;
}

void AZSWarTank::Fire()
{
	AActor* T = Target.Get();
	if (!T)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Muzzle = GetMuzzle();
	const bool bAtTank = Cast<AZSWarTank>(T) != nullptr;
	const bool bAtMe = T == UGameplayStatics::GetPlayerPawn(this, 0);
	const float Gap = FMath::Max(0.f, CVarTankPlayerGap.GetValueOnGameThread());
	if (bAtMe && Team == EZSRaidTeam::Hostile && Gap > 0.f && Now - LastShotAtPlayer(GetWorld()) < Gap)
	{
		// (Another of theirs fired at you a moment ago: this one holds, and looks for something else.)
		NextShot = Now + 1.0;
		NextLook = 0.0;
		HaltUntil = 0.0;
		return;
	}
	// (At you, its rounds creep in over the last few it fired at you - a new look at you is not a new warning round.)
	if (bAtMe && Now - LastAtMe > 40.0)
	{
		ShotsAtMe = 0;
	}
	const int32 Shots = bAtMe ? FMath::Max(ShotsAtMe, ShotsAtTarget) : ShotsAtTarget;
	FVector Aim = bAtTank ? Cast<AZSWarTank>(T)->GetCentre() : T->GetActorLocation();
	const float Dist = FVector::Dist2D(Aim, Muzzle);
	const float SpreadScale = FMath::Max(0.f, CVarTankSpread.GetValueOnGameThread());
	if (!bAtTank)
	{
		// At a man: at his feet. The first round short, the next bracketing him, then closing in.
		const FVector2D Toward = FVector2D(Muzzle - Aim).GetSafeNormal();
		FVector2D Off = FVector2D(FMath::VRand()).GetSafeNormal() * FMath::FRandRange(0.3f, 1.f);
		// (Aimed at his middle: a round that misses goes on past and bursts beyond him, not in the ground at the
		// tank's feet. The warning round falls short on the street, if he is far enough for that.)
		if (Shots == 0 && Dist > 2600.f)
		{
			// (11 m short now its burst is three times the size: 7 m short it whited out your screen and still hurt.)
			Off = Toward * 1100.f * SpreadScale + Off * 150.f;
			Aim = AZSRaidTerrain::OnGround(Aim.X + Off.X, Aim.Y + Off.Y, 15.f);
		}
		else
		{
			Off *= (Shots <= 1 ? 380.f : 170.f + 0.015f * Dist) * SpreadScale;
			Aim = AZSRaidTerrain::OnGround(Aim.X + Off.X, Aim.Y + Off.Y, 110.f);
		}
	}
	else
	{
		// At a tank: a hit or a miss by the odds. The first a ranging round (one in five strikes); then the nearer and
		// stiller it is the likelier (at 40 m about four in five, at 100 m three in five; driving, a fifth less). A miss
		// bursts in the street beside it or short of it, clear of its hull (4-9 m past its end): it only rocks it. (A
		// round 2-3 m off its middle was still on its hull: the first shot of every duel struck, and duels were over in
		// four seconds.)
		const AZSWarTank* Other = Cast<AZSWarTank>(T);
		const float Moving = Other ? FMath::Clamp(FMath::Abs(Other->GetSpeed()) / 200.f, 0.f, 1.f) : 0.f;
		const float Wide = FMath::Max(0.05f, CVarTankDuelSpread.GetValueOnGameThread() * SpreadScale);
		const int32 Ranged = RangedOn.Get() == T ? RangedShots : 0;
		const float PHit = Ranged == 0 ? 0.2f : FMath::Clamp((0.92f - 0.0033f * Dist / 100.f - 0.2f * Moving) / Wide, 0.12f, 0.92f);
		if (FMath::FRand() < PHit)
		{
			Aim += FVector(FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(-20.f, 70.f));
		}
		else
		{
			const FVector2D Line = FVector2D(Aim - Muzzle).GetSafeNormal();
			const FVector2D Across(-Line.Y, Line.X);
			const float Clear = (Other ? Other->HalfLength : 380.f) + FMath::FRandRange(400.f, 900.f) * FMath::Max(1.f, Wide);
			// Beside it (either side), or short in the street before it - the first of them its gun can reach without a
			// wall or wreck in the way (a miss aimed into a wreck was refused as "a wall short of the target", and the
			// tank turned to a man instead; short of it is on its line of sight, so always clear).
			const float Side = FMath::RandBool() ? 1.f : -1.f;
			const FVector2D Along = Line * FMath::FRandRange(-250.f, 250.f);
			const FVector2D Offs[] = { Across * Side * Clear + Along, Across * -Side * Clear + Along, -Line * Clear };
			FCollisionQueryParams MissQ(SCENE_QUERY_STAT(ZSTankMiss), false, this);
			MissQ.AddIgnoredActor(T);
			const FVector Centre = Aim;
			for (int32 i = FMath::FRand() < 0.6f ? 0 : 2; i < 3; ++i)
			{
				// (Into the ground there, not 40 cm over it: the shell flies on 15 m past its aim point, and a round short of a
				// tank skimmed on over the street into it - "a miss" that struck.)
				Aim = AZSRaidTerrain::OnGround(Centre.X + Offs[i].X, Centre.Y + Offs[i].Y, -40.f);
				FHitResult H;
				if (i == 2 || !GetWorld()->LineTraceSingleByChannel(H, Muzzle, Aim, ECC_Visibility, MissQ) || FVector::Dist(H.ImpactPoint, Aim) < 450.f)
				{
					break;
				}
			}
		}
		UE_LOG(LogZS, Log, TEXT("Tank: %s lays on %s at %.0f m - %s (odds %.0f%%)."), *TankName.ToString(), *Other->GetTankName().ToString(), Dist / 100.f,
			Aim.Equals(Other->GetCentre(), 200.f) ? TEXT("on its hull") : TEXT("a miss beside or short"), PHit * 100.f);
	}
	if (!FireAt(Aim))
	{
		// (No safe shot: it leaves that one alone for a while, looks for another, and drives on meanwhile.)
		Refused = T;
		RefusedUntil = Now + 4.0;
		bLastRefused = true;
		HaltUntil = 0.0;
		NextShot = Now + 1.2;
		NextLook = 0.0;
		return;
	}
	bLastRefused = false;
	++ShotsAtTarget;
	if (bAtTank)
	{
		RangedShots = RangedOn.Get() == T ? RangedShots + 1 : 1;
		RangedOn = T;
	}
	if (bAtMe)
	{
		++ShotsAtMe;
		LastAtMe = Now;
		GPlayerShotWorld = GetWorld();
		GPlayerShotAt = Now;
	}
	const float Reload = (Team == EZSRaidTeam::Hostile ? 8.f : 6.5f) * FMath::Max(0.2f, CVarTankReload.GetValueOnGameThread());
	NextShot = Now + Reload + FMath::FRandRange(-1.f, 1.5f);
	HaltUntil = Now + 1.6;
}

void AZSWarTank::TickShells()
{
	if (Shells.IsEmpty())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = Shells.Num() - 1; i >= 0; --i)
	{
		if (Now < Shells[i].ArriveAt)
		{
			continue;
		}
		const FShell S = Shells[i];
		Shells.RemoveAt(i);
		// The burst: a tank's shell, its look made big (zs.Tank.BlastSize, in ZSBlast: this tank is the context it knows it
		// by); against armour the strike's sparks in the shell's colour thrown off it too.
		ZSBlast::Explode(this, S.To, ZSBlast::EKind::Shell, S.Normal);
		if (S.bOnTank)
		{
			if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
			{
				FX->SpawnBodySparks(S.To, (S.To - S.From).GetSafeNormal(), FLinearColor(Bolt.R, Bolt.G, Bolt.B, 1.f), 3.f);
			}
			// The round itself, through the plate (the burst below is the blast on top of it): three to a Tiger, five
			// to a Sherman, with the burst.
			if (AZSWarTank* Struck = S.HitTank.Get(); Struck && Struck != this && Struck->Team != Team)
			{
				Struck->bPendingBlast = true;   // (where it struck: the scorch goes there)
				Struck->PendingBlast = S.To - (S.To - S.From).GetSafeNormal() * 30.f;
				Struck->TakeBlast(0.f, 1.f, true);
			}
		}
		if (S.bWall)
		{
			// Into a house front: brick and plaster blown out of it, and the front itself breaks where it can.
			ZSBlast::Chunks(GetWorld(), S.To + S.Normal * 20.f, S.Normal, 16, 1050.f, 10.f, 38.f);
			if (UNiagaraSystem* Brick = TankFX(GWallHit))
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Brick, S.To, S.Normal.Rotation(), FVector(4.f), true, true, ENCPoolMethod::AutoRelease);
			}
			ZSBlast::BreakWall(GetWorld(), S.To, S.Normal, 1.f);
		}
		if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
		{
			// (Its own boom under the blast's: the big gun's shell is a heavier, longer roll than a grenade.)
			Raid->AudioGunshot(S.To, false, false, 4.f);
			Raid->GrenadeBlast(S.To, 480.f * FMath::Clamp(CVarTankShellReach.GetValueOnGameThread(), 0.5f, 2.f), nullptr, this);
		}
	}
}

float AZSWarTank::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!IsAlive() || Damage <= 0.f)
	{
		return 0.f;
	}
	// Your rounds do nothing to your own side's tank.
	if (Team != EZSRaidTeam::Hostile && EventInstigator && EventInstigator->IsPlayerController())
	{
		return 0.f;
	}
	float Mult = 0.03f;   // glancing off the front and sides
	bool bDeck = false;
	FVector At = GetCentre(), Dir = FVector::ZeroVector;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		const FVector Local = GetActorTransform().InverseTransformPositionNoScale(P.HitInfo.ImpactPoint);
		const float PivotX = (MeshYaw < 0.f ? Pivot.Y : -Pivot.Y) * Scale;
		if (Local.X < PivotX - 120.f * Scale)
		{
			Mult = 0.35f;   // the engine deck
			bDeck = true;
		}
		// Where it struck: a scuff of bright bare steel, the paint knocked off (longer for a round that glanced).
		At = P.HitInfo.ImpactPoint;
		Dir = P.ShotDirection.GetSafeNormal();
		if (Dir.IsNearlyZero() && !P.HitInfo.TraceStart.Equals(P.HitInfo.TraceEnd))
		{
			Dir = (P.HitInfo.TraceEnd - P.HitInfo.TraceStart).GetSafeNormal();
		}
		FVector N = P.HitInfo.ImpactNormal.GetSafeNormal();
		if (N.IsNearlyZero())
		{
			N = -Dir;
		}
		if (!At.IsNearlyZero() && !N.IsNearlyZero())
		{
			// (The round struck the box round the armour: on along its path to the armour's own face, for the mark.)
			const float Size = FMath::FRandRange(18.f, 28.f) * FMath::Max(0.f, CVarTankScuffSize.GetValueOnGameThread());
			const FVector Along = Dir.IsNearlyZero() ? -N : Dir;
			FHitResult Face;
			bool bFaceTurret = false;
			if (ArmourFace(At - Along * 120.f, At + Along * 260.f, Face, bFaceTurret))
			{
				AddMark(Face.ImpactPoint, Face.ImpactNormal, Along, false, Size, bFaceTurret, true);
			}
			else
			{
				AddMark(At, N, Along, false, Size, P.HitInfo.GetComponent() != nullptr && P.HitInfo.GetComponent() == TurretBox.Get(), false);
			}
		}
	}
	float Took = Damage * Mult / FMath::Max(0.1f, CVarTankArmour.GetValueOnGameThread());
	// A gun's round: a share of its whole armour, the same for any gun's magazine (zs.Tank.MagChip, a belt zs.Tank.MGChip),
	// so the bar visibly moves under a magazine and a rifle is not worth less than a sub-machine gun for being slow; the
	// engine deck many times that. (By damage alone a Garand's clip took 1.5 % and the MG 42's belt 8.)
	if (const AZSWeaponBase* Gun = Cast<AZSWeaponBase>(DamageCauser))
	{
		const bool bMG = Gun->Stats.WeaponClass == EZSWeaponClass::LMG;
		const float Share = FMath::Max(0.f, (bMG ? CVarTankMGChip : CVarTankMagChip).GetValueOnGameThread());
		const int32 Rounds = FMath::Max(1, Gun->Stats.MagSize) * FMath::Max(1, Gun->Stats.PelletCount);
		Took = MaxHealth * Share / Rounds * (bDeck ? FMath::Max(1.f, CVarTankDeckChip.GetValueOnGameThread()) : 1.f);
	}
	if (EventInstigator && EventInstigator->IsPlayerController())
	{
		PlayerHitAt = GetWorld()->GetTimeSeconds();
		bPlayerHitWeak = Mult > 0.1f;
	}
	Hurt(Took, At, Dir);
	return Took;
}

void AZSWarTank::TakeBlast(float Distance, float Reach, bool bShell)
{
	const bool bKnown = bPendingBlast;
	bPendingBlast = false;
	if (!IsAlive() || Distance > Reach)
	{
		return;
	}
	const float Fall = 1.f - FMath::Square(Distance / FMath::Max(Reach, 1.f)) * 0.85f;
	// Where it went off (a shell's strike, or the flash of the grenade's blast), for the scorch it leaves and the side
	// the pieces come off.
	FVector B = PendingBlast;
	if (!bKnown && !FindBlast(Distance, B))
	{
		B = FVector::ZeroVector;
	}
	ScorchFrom(B, (bShell ? FMath::FRandRange(70.f, 105.f) : FMath::FRandRange(80.f, 120.f)) * FMath::Lerp(0.6f, 1.f, Fall));
	const FVector Dir = B.IsZero() ? FVector::ZeroVector : (GetCentre() - B).GetSafeNormal();
	Hurt((bShell ? 170.f : 520.f) * Fall, B.IsZero() ? GetCentre() : B, Dir);
	UE_LOG(LogZS, Log, TEXT("Tank: %s caught in a %s %.0f m off: %.0f%% left."), *TankName.ToString(), bShell ? TEXT("shell burst") : TEXT("blast"), Distance / 100.f,
		GetHealth01() * 100.f);
}

void AZSWarTank::DevSetHealth01(float F)
{
	if (IsAlive())
	{
		const float Want = FMath::Clamp(F, 0.01f, 1.f) * MaxHealth;
		if (Want < Health)
		{
			Hurt(Health - Want, GetCentre(), FVector::ZeroVector);
		}
		else
		{
			Health = Want;
			HurtAt = GetWorld()->GetTimeSeconds();
			// Mended: back to the stage its armour now stands at - its speed, the deck fire out, the paint - so the stages
			// fire again as it is hurt.
			const float H = GetHealth01();
			const int32 Stage = H <= 0.33f ? 2 : (H <= 0.66f ? 1 : 0);
			if (Stage < WearStage)
			{
				WearStage = Stage;
				const float Limp = FMath::Clamp(CVarTankLimp.GetValueOnGameThread(), 0.1f, 1.f);
				Cruise = CruiseWhole * (Stage >= 2 ? Limp : (Stage == 1 ? FMath::Lerp(1.f, Limp, 0.3f) : 1.f));
				if (Stage < 2 && SmallFire)
				{
					SmallFire->Deactivate();
					SmallFire->DestroyComponent();
					SmallFire = nullptr;
				}
			}
			ApplyPaint(1.f - H, false);
		}
	}
}

void AZSWarTank::DevBlastAt(const FVector& Where, float Share)
{
	if (!IsAlive())
	{
		return;
	}
	ScorchFrom(Where, FMath::FRandRange(80.f, 120.f));
	Hurt(FMath::Clamp(Share, 0.f, 1.f) * MaxHealth, Where, (GetCentre() - Where).GetSafeNormal());
	UE_LOG(LogZS, Log, TEXT("Tank: %s test blast: %.0f%% left."), *TankName.ToString(), GetHealth01() * 100.f);
}

void AZSWarTank::DevClearMarks()
{
	for (TArray<TObjectPtr<UDecalComponent>>* Pool : { &Scuffs, &Scorches })
	{
		for (UDecalComponent* D : *Pool)
		{
			if (D)
			{
				D->DestroyComponent();
			}
		}
		Pool->Reset();
	}
	NextScuff = NextScorch = 0;
	UE_LOG(LogZS, Log, TEXT("Tank: %s's marks cleared."), *TankName.ToString());
}

void AZSWarTank::Hurt(float Amount, const FVector& At, const FVector& Dir)
{
	if (!IsAlive() || Amount <= 0.f)
	{
		return;
	}
	Health -= Amount;
	HurtAt = GetWorld()->GetTimeSeconds();
	if (Health <= 0.f)
	{
		// (The stages it went through on the way: pieces off it for each it skipped.)
		for (int32 S = WearStage + 1; S <= 2; ++S)
		{
			EnterStage(S, At, Dir);
		}
		Die();
		return;
	}
	const float H = GetHealth01();
	const int32 Want = H <= 0.33f ? 2 : (H <= 0.66f ? 1 : 0);
	for (int32 S = WearStage + 1; S <= Want; ++S)
	{
		EnterStage(S, At, Dir);
	}
	// The paint, as its armour goes (only when it has visibly changed).
	const float Wear = 1.f - H;
	if (FMath::Abs(Wear - WearShown) > 0.03f)
	{
		ApplyPaint(Wear, false);
	}
}

void AZSWarTank::ApplyPaint(float Wear, bool bDead)
{
	WearShown = Wear;
	const float K = FMath::Max(0.f, CVarTankWear.GetValueOnGameThread());
	// Hurt: duller, browner and dustier, a little rougher (the paint scoured off by fragments and dirt thrown up).
	// Dead: burnt black, the paint gone dull and rough, the bare metal not shining any more.
	const FLinearColor Worn(0.58f, 0.53f, 0.47f, 1.f);
	const FLinearColor Burnt(0.075f, 0.068f, 0.062f, 1.f);
	const float W = FMath::Clamp(Wear * K, 0.f, 1.f);
	for (int32 i = 0; i < Paint.Num(); ++i)
	{
		UMaterialInstanceDynamic* MID = Paint[i];
		if (!MID || !PaintTint.IsValidIndex(i))
		{
			continue;
		}
		const FLinearColor Mul = bDead ? Burnt : FMath::Lerp(FLinearColor::White, Worn, W);
		MID->SetVectorParameterValue(TEXT("Tint"), PaintTint[i] * Mul);
		MID->SetScalarParameterValue(TEXT("Saturation"), PaintSat[i] * (bDead ? 0.3f : FMath::Lerp(1.f, 0.68f, W)));
		MID->SetScalarParameterValue(TEXT("RoughnessScale"), PaintRough[i] * (bDead ? 1.9f : FMath::Lerp(1.f, 1.3f, W)));
		MID->SetScalarParameterValue(TEXT("MetalScale"), PaintMetal[i] * (bDead ? 0.2f : FMath::Lerp(1.f, 0.75f, W)));
		if (bDead)
		{
			MID->SetScalarParameterValue(TEXT("GlowStrength"), 0.f);   // (its strips dead with it)
		}
	}
}

void AZSWarTank::EnterStage(int32 Stage, const FVector& At, const FVector& Dir)
{
	if (Stage <= WearStage)
	{
		return;
	}
	WearStage = Stage;
	const float Limp = FMath::Clamp(CVarTankLimp.GetValueOnGameThread(), 0.1f, 1.f);
	Cruise = CruiseWhole * (Stage >= 2 ? Limp : FMath::Lerp(1.f, Limp, 0.3f));
	if (Stage == 2)
	{
		// It will list to the side it was struck on (its running gear there broken); either way if it was struck square.
		const float Across = At.IsNearlyZero() ? 0.f : FVector::DotProduct(At - GetCentre(), GetActorRightVector());
		ListSide = FMath::Abs(Across) > 20.f ? FMath::Sign(Across) : (FMath::RandBool() ? 1.f : -1.f);
	}
	// Pieces off the side it was struck on (out from the hull toward whatever struck it), sparks, a puff of smoke.
	FVector Out = Dir.IsNearlyZero() ? FVector(FVector2D(FMath::VRand()).GetSafeNormal(), 0.6f).GetSafeNormal() : (-Dir + FVector(0.f, 0.f, 0.5f)).GetSafeNormal();
	FVector From = At.IsNearlyZero() ? GetCentre() : At;
	// (From the armour's face, not the blast's middle.)
	const FTransform X = HullBox->GetComponentTransform();
	const FVector L = X.InverseTransformPositionNoScale(From);
	const FVector E = HullBox->GetScaledBoxExtent();
	From = X.TransformPositionNoScale(FVector(FMath::Clamp(L.X, -E.X, E.X), FMath::Clamp(L.Y, -E.Y, E.Y), FMath::Clamp(L.Z, -E.Z * 0.2f, E.Z))) + Out * 25.f;
	ZSBlast::Chunks(GetWorld(), From, Out, Stage >= 2 ? 9 : 6, Stage >= 2 ? 950.f : 750.f, 6.f, Stage >= 2 ? 26.f : 18.f);
	if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		FX->SpawnBodySparks(From, -Out, FLinearColor(1.f, 0.55f, 0.2f, 1.f), Stage >= 2 ? 3.f : 2.f);
	}
	NextWearSmoke = 0.0;
	if (Stage >= 2)
	{
		// A small fire takes hold on the engine deck.
		if (UNiagaraSystem* Fire = TankFX(GTankFire); Fire && !SmallFire)
		{
			const FVector Deck(-HalfLength * 0.5f, HalfWidth * 0.25f, HullBox->GetScaledBoxExtent().Z * 2.f);
			SmallFire = UNiagaraFunctionLibrary::SpawnSystemAttached(Fire, Root, NAME_None, Deck, FRotator::ZeroRotator, FVector(0.45f),
				EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
		}
	}
	UE_LOG(LogZS, Log, TEXT("Tank: %s damage stage %d (%.0f%% left): %s"), *TankName.ToString(), Stage, GetHealth01() * 100.f,
		Stage >= 2 ? TEXT("burning, black smoke, limping.") : TEXT("smoking from the engine deck."));
}

bool AZSWarTank::FindBlast(float Distance, FVector& Out) const
{
	// The blast's flash (ZSBlast::Explode puts it 1.2 m above the point, this frame): the one whose point lies about
	// Distance from the armour.
	float Best = 1.e9f;
	for (TActorIterator<AZSBlastLight> It(GetWorld()); It; ++It)
	{
		if (It->GetGameTimeSinceCreation() > 0.1f)
		{
			continue;
		}
		const FVector P = It->GetActorLocation() - FVector(0.f, 0.f, 120.f);
		const float Err = FMath::Abs(DistanceTo(P) - Distance);
		if (Err < Best && Err < 400.f)
		{
			Best = Err;
			Out = P;
		}
	}
	return Best < 1.e8f;
}

void AZSWarTank::ScorchFrom(const FVector& InB, float Size)
{
	if (!HullBox)
	{
		return;
	}
	FVector B = InB;
	if (B.IsZero())
	{
		// (Unknown: low on the side toward you.)
		const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
		const FVector Toward = Me ? (Me->GetActorLocation() - GetCentre()).GetSafeNormal2D() : GetActorRightVector();
		const FVector Across(-Toward.Y, Toward.X, 0.f);
		B = GetCentre() + Toward * (HalfWidth + 150.f) + Across * FMath::FRandRange(-0.6f, 0.6f) * HalfLength - FVector(0.f, 0.f, 40.f);
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastScorchAt < 0.15 && FVector::Dist(B, LastScorch) < 150.f)
	{
		return;   // (one blast, one scorch: a shell into the armour is struck and burst in the same moment)
	}
	LastScorch = B;
	LastScorchAt = Now;
	// Onto the armour's face nearest the blast: the nearer of the hull's box and the turret's, its nearest point, into it.
	const bool bTurretUp = IsAlive() && Turret && Turret->GetStaticMesh() && TurretBox && TurretBox->IsCollisionEnabled();
	auto Near = [&B](const UBoxComponent* Box, FVector& OutL, FVector& OutC)
	{
		const FTransform X = Box->GetComponentTransform();
		const FVector E = Box->GetScaledBoxExtent();
		OutL = X.InverseTransformPositionNoScale(B);
		OutC = FVector(FMath::Clamp(OutL.X, -E.X, E.X), FMath::Clamp(OutL.Y, -E.Y, E.Y), FMath::Clamp(OutL.Z, -E.Z, E.Z));
		return FVector::Dist(OutL, OutC);
	};
	FVector L(0.f), C(0.f), LT(0.f), CT(0.f);
	const float DHull = Near(HullBox, L, C);
	const bool bOnTurret = bTurretUp && Near(TurretBox, LT, CT) < DHull;
	const UBoxComponent* Box = bOnTurret ? TurretBox.Get() : HullBox.Get();
	if (bOnTurret)
	{
		L = LT;
		C = CT;
	}
	const FTransform X = Box->GetComponentTransform();
	const FVector E = Box->GetScaledBoxExtent();
	FVector N;
	// The face it is on: the axis it lies furthest out along.
	const FVector Over(FMath::Abs(L.X) - E.X, FMath::Abs(L.Y) - E.Y, FMath::Abs(L.Z) - E.Z);
	if (L.Z > 0.f && Over.Z >= Over.X && Over.Z >= Over.Y)
	{
		N = FVector(0.f, 0.f, 1.f);   // the deck, the turret's roof
		C.Z = E.Z;
	}
	else if (Over.X >= Over.Y)
	{
		N = FVector(FMath::Sign(L.X), 0.f, 0.f);   // an end
		C.X = FMath::Sign(L.X) * E.X;
	}
	else
	{
		N = FVector(0.f, FMath::Sign(L.Y), 0.f);   // a side
		C.Y = FMath::Sign(L.Y) * E.Y;
	}
	if (N.Z < 0.5f && !bOnTurret)
	{
		// On a side or an end of the hull: lifted off the ground to the lower half of it (a grenade under it blackens
		// the running gear and the plate above it, not the street - the mark moves with the tank).
		C.Z = FMath::Max(C.Z, -E.Z * 0.1f);
	}
	const FVector At = X.TransformPositionNoScale(C);
	const FVector WorldN = X.TransformVectorNoScale(N).GetSafeNormal();
	// In from the box's face to the armour's own.
	FHitResult Face;
	bool bFaceTurret = false;
	if (ArmourFace(At + WorldN * 120.f, At - WorldN * 260.f, Face, bFaceTurret))
	{
		AddMark(Face.ImpactPoint, WorldN, -WorldN, true, bFaceTurret ? Size * 0.8f : Size, bFaceTurret, true);
	}
	else
	{
		AddMark(At, WorldN, -WorldN, true, bOnTurret ? Size * 0.8f : Size, bOnTurret, false);
	}
}

bool AZSWarTank::ArmourFace(const FVector& From, const FVector& To, FHitResult& Out, bool& bOnTurret)
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankArmourFace), true);
	bool bAny = false;
	for (UStaticMeshComponent* C : { Hull.Get(), Turret.Get() })
	{
		FHitResult H;
		if (C && C->GetStaticMesh() && C->IsCollisionEnabled() && C->LineTraceComponent(H, From, To, Q) && (!bAny || H.Distance < Out.Distance))
		{
			Out = H;
			bOnTurret = C == Turret.Get();
			bAny = true;
		}
	}
	++(bAny ? GFaceFound : GFaceMissed);
	return bAny;
}

void AZSWarTank::AddMark(const FVector& At, const FVector& Normal, const FVector& Dir, bool bScorch, float Size, bool bTurret, bool bOnFace)
{
	const int32 Max = FMath::Clamp(CVarTankMarks.GetValueOnGameThread(), 0, 200);
	const int32 MaxScorch = Max > 0 ? FMath::Max(1, Max / 4) : 0;
	const int32 MaxScuff = Max - MaxScorch;
	TArray<TObjectPtr<UDecalComponent>>& Pool = bScorch ? Scorches : Scuffs;
	int32& Next = bScorch ? NextScorch : NextScuff;
	const int32 Cap = bScorch ? MaxScorch : MaxScuff;
	if (Cap <= 0 || Size <= 0.f || !Hull || !Hull->GetStaticMesh())
	{
		return;
	}
	USceneComponent* Parent = bTurret && Turret && Turret->GetStaticMesh() ? static_cast<USceneComponent*>(Turret.Get()) : static_cast<USceneComponent*>(Hull.Get());
	// What a round's mark wears: the scratch (zs.Tank.Scratch 1, when it loads), else the old bullet hole.
	UMaterialInterface* Base = nullptr;
	bool bScratch = false;
	if (bScorch)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, GScorchMat, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	else
	{
		if (CVarTankScratch.GetValueOnGameThread() != 0)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, GScratchMat, nullptr, LOAD_NoWarn | LOAD_Quiet);
			bScratch = Base != nullptr;
		}
		if (!Base)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, GScuffMat, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
	}
	if (!Base)
	{
		return;
	}
	UDecalComponent* D = nullptr;
	if (Pool.Num() < Cap)
	{
		D = NewObject<UDecalComponent>(this);
		D->SetUsingAbsoluteScale(true);
		D->SetupAttachment(Parent);
		D->SetFadeScreenSize(bScorch ? 0.0006f : 0.0012f);
		D->RegisterComponent();
		Pool.Add(D);
		Next = Pool.Num() % Cap;
	}
	else
	{
		Next = Next % Pool.Num();
		D = Pool[Next];
		Next = (Next + 1) % Pool.Num();
		if (!D)
		{
			return;
		}
		if (D->GetAttachParent() != Parent)
		{
			D->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
		}
	}
	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(D->GetDecalMaterial());
	if (bScratch && MID && MID->Parent == Base)
	{
		MID = nullptr;   // (made afresh each time: its look may have been changed for a test)
	}
	if (!MID || MID->Parent != Base)
	{
		MID = UMaterialInstanceDynamic::Create(Base, D);
		if (bScorch)
		{
			MID->SetScalarParameterValue(TEXT("Darkness"), 0.95f);
			MID->SetScalarParameterValue(TEXT("Opacity"), 0.9f);
		}
		else if (bScratch)
		{
			// Paint scraped back to steel: light and metallic, streaked along the round's path, a bright broken lip.
			float L[6] = { GScratchTileU, GScratchTileV, GScratchContrast, GScratchInvert, GScratchTint, GScratchMetal };
			TArray<FString> Parts;
			CVarTankScratchLook.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
			for (int32 i = 0; i < Parts.Num() && i < 6; ++i)
			{
				L[i] = FCString::Atof(*Parts[i]);
			}
			MID->SetVectorParameterValue(TEXT("StreakTile"), FLinearColor(L[0], L[1], 0.f, 0.f));
			MID->SetScalarParameterValue(TEXT("StreakContrast"), L[2]);
			MID->SetScalarParameterValue(TEXT("StreakInvert"), L[3]);
			MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(L[4], L[4], L[4] * 0.97f, 1.f));
			MID->SetScalarParameterValue(TEXT("Metal"), L[5]);
			MID->SetScalarParameterValue(TEXT("Rough"), 0.36f);
			MID->SetScalarParameterValue(TEXT("Rim"), 0.6f);
		}
		else
		{
			// The old bullet hole: bright, metallic, a little rough; a dark pit in the middle.
			MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(7.5f, 7.2f, 6.6f, 1.f));
			MID->SetScalarParameterValue(TEXT("Metal"), 0.85f);
			MID->SetScalarParameterValue(TEXT("RoughThin"), 0.35f);
			MID->SetScalarParameterValue(TEXT("RoughThick"), 0.55f);
		}
		D->SetDecalMaterial(MID);
	}
	// Decals project along their X: into the face. A round that glanced is drawn out along its path over the face.
	const FVector N = Normal.GetSafeNormal();
	FVector Along = Dir - N * FVector::DotProduct(Dir, N);
	const float Cos = Dir.IsNearlyZero() ? 1.f : FMath::Clamp(FMath::Abs(FVector::DotProduct(Dir.GetSafeNormal(), N)), 0.f, 1.f);
	const float Glance = 1.f - Cos;
	const float Slant = FMath::Sqrt(FMath::Max(0.f, 1.f - Cos * Cos));   // (0 straight on, 1 skimming the face)
	FRotator Rot;
	if (Along.SizeSquared() > 0.01f && !bScorch)
	{
		Rot = FRotationMatrix::MakeFromXY(-N, Along.GetSafeNormal()).Rotator();
	}
	else
	{
		Rot = FRotationMatrix::MakeFromX(-N).Rotator();
		Rot.Roll = FMath::FRandRange(-180.f, 180.f);
		if (bScorch && N.Z < 0.5f)
		{
			Rot.Roll = FMath::FRandRange(-15.f, 15.f);   // (on a side: kept upright, so it stays off the street)
		}
	}
	// How deep it reaches: on the armour's own face, a little either side of it (round its curves); on the box rounds
	// strike, which stands off the face, deeper.
	const float Depth = bOnFace ? (bScorch ? 45.f : 12.f) : (bScorch ? 95.f : 40.f);
	const float Stretch = bScorch ? 1.f : 1.f + 1.6f * Glance * Glance;
	float SizeY = Size * 0.5f * Stretch, SizeZ = Size * 0.5f * (bScorch ? FMath::FRandRange(0.7f, 0.9f) : FMath::FRandRange(0.75f, 1.f));
	if (bScratch)
	{
		// A round that skimmed the face leaves a long narrow streak along its path; one straight on, a short gouge.
		SizeY = Size * 0.4f * (0.8f + 2.f * Slant * Slant * Slant);
		SizeZ = Size * 0.4f * FMath::Lerp(0.8f, 0.4f, Slant * Slant) * FMath::FRandRange(0.85f, 1.f);
		MID->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 16.f));
		// A dark pit at the very middle only for a round nearly straight on.
		const float Straight = Cos * Cos * Cos;
		MID->SetScalarParameterValue(TEXT("Pit"), Straight > 0.6f ? 0.8f * (Straight - 0.6f) / 0.4f : 0.f);
	}
	if (bScorch && N.Z < 0.5f)
	{
		// (Its foot no lower than the ground under it.)
		const float Up = At.Z - AZSRaidTerrain::HeightAt(At.X, At.Y) - 8.f;
		SizeZ = FMath::Clamp(Up, 15.f, SizeZ);
	}
	D->SetWorldLocationAndRotation(At, Rot);
	D->SetWorldScale3D(FVector::OneVector);
	D->DecalSize = FVector(Depth, SizeY, SizeZ);
	D->SortOrder = bScorch ? 1 : 2;   // (the scuffs over the scorch)
	if (!bScorch && !bScratch)
	{
		MID->SetScalarParameterValue(TEXT("Frame"), float(FMath::RandRange(0, 3)));
	}
	D->MarkRenderStateDirty();
	if (const int32 Dbg = CVarTankMarkDebug.GetValueOnGameThread(); Dbg != 0)
	{
		UE_LOG(LogZS, Log, TEXT("Tank mark: %s at %s, %s, size %s, on %s (%s), registered %d, visible %d, scale %s, material %s."), bScorch ? TEXT("scorch") : TEXT("scuff"),
			*D->GetComponentLocation().ToCompactString(), *D->GetComponentRotation().ToCompactString(), *D->DecalSize.ToCompactString(), *Parent->GetName(),
			bOnFace ? TEXT("its face") : TEXT("its box"), D->IsRegistered() ? 1 : 0, D->IsVisible() ? 1 : 0, *D->GetComponentScale().ToCompactString(), *GetNameSafe(D->GetDecalMaterial()));
		if (Dbg >= 2)
		{
			// (A loose copy in the world, not on the tank: whether the mark itself or its being on the tank is at fault.)
			UGameplayStatics::SpawnDecalAtLocation(GetWorld(), D->GetDecalMaterial(), D->DecalSize, At, Rot, 0.f);
		}
	}
}

void AZSWarTank::TickWear(double Now)
{
	if (WearStage <= 0 || !HullBox)
	{
		return;
	}
	const float Smoke = FMath::Max(0.f, CVarTankWearSmoke.GetValueOnGameThread());
	UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>();
	if (!FX)
	{
		return;
	}
	const float DeckZ = HullBox->GetScaledBoxExtent().Z * 2.f;
	// Smoke off the engine deck: a thin grey stream at two thirds, a thick black one at a third (it leans away from
	// the way it drives).
	if (Smoke > 0.f && Now >= NextWearSmoke)
	{
		const bool bBad = WearStage >= 2;
		NextWearSmoke = Now + (bBad ? 0.2 : 0.42) / Smoke * FMath::FRandRange(0.8f, 1.2f);
		const FVector Deck = GetActorTransform().TransformPosition(FVector(-HalfLength * FMath::FRandRange(0.4f, 0.65f), FMath::FRandRange(-0.35f, 0.35f) * HalfWidth, DeckZ + 10.f));
		const FVector Drift = -GetActorForwardVector() * Speed * 0.6f;
		const float Grey = bBad ? FMath::FRandRange(0.03f, 0.06f) : FMath::FRandRange(0.16f, 0.24f);
		FX->SpawnSmoke(Deck, Drift + FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(bBad ? 150.f : 90.f, bBad ? 230.f : 150.f)),
			bBad ? FMath::FRandRange(50.f, 80.f) : FMath::FRandRange(30.f, 50.f), bBad ? FMath::FRandRange(420.f, 650.f) : FMath::FRandRange(220.f, 360.f),
			bBad ? FMath::FRandRange(5.f, 7.f) : FMath::FRandRange(3.5f, 5.f), FLinearColor(Grey, Grey * 0.96f, Grey * 0.92f), bBad ? FMath::FRandRange(0.38f, 0.52f) : FMath::FRandRange(0.18f, 0.28f));
	}
	// At a third: sparks spitting off it now and then (torn wiring, the engine).
	if (WearStage >= 2 && Now >= NextSpark)
	{
		NextSpark = Now + FMath::FRandRange(0.5, 1.6);
		const FVector Where = GetActorTransform().TransformPosition(FVector(FMath::FRandRange(-0.7f, 0.3f) * HalfLength, (FMath::RandBool() ? 1.f : -1.f) * HalfWidth * 0.8f, DeckZ * FMath::FRandRange(0.6f, 1.f)));
		FX->SpawnBodySparks(Where, FVector(FVector2D(FMath::VRand()).GetSafeNormal(), -0.4f), FLinearColor(1.f, 0.6f, 0.25f, 1.f), FMath::FRandRange(0.8f, 1.6f));
	}
}

void AZSWarTank::TickWreck(double Now, float DeltaSeconds)
{
	const float T = static_cast<float>(Now - DiedAt);
	if (bTurretThrown)
	{
		// Thrown off the ring: up, over, and down behind the hull, tumbling, where it stays.
		const float A = FMath::Clamp(T / TurretFlight, 0.f, 1.f);
		if (!bTurretLanded)
		{
			const FVector From = TurretFrom.GetLocation();
			FVector P = FMath::Lerp(From, TurretLand, A) + FVector(0.f, 0.f, TurretApex * 4.f * A * (1.f - A));
			const FQuat Tumble(TumbleAxis, FMath::Sin(PI * A) * 1.1f);
			const FQuat Q = Tumble * FQuat::Slerp(TurretFrom.GetRotation(), TurretLandRot, FMath::SmoothStep(0.f, 1.f, A));
			Turret->SetWorldLocationAndRotation(P, Q);
			if (A >= 1.f)
			{
				bTurretLanded = true;
				// It lands: dirt and stones thrown up, the street shaken.
				if (UNiagaraSystem* Dust = TankFX(GTankBlastDust))
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Dust, AZSRaidTerrain::OnGround(TurretLand.X, TurretLand.Y, 10.f), FRotator(90.f, 0.f, 0.f), FVector(3.4f),
						true, true, ENCPoolMethod::AutoRelease);
				}
				ZSBlast::Chunks(GetWorld(), AZSRaidTerrain::OnGround(TurretLand.X, TurretLand.Y, 30.f), FVector::UpVector, 8, 700.f, 8.f, 26.f);
				if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
				{
					Raid->AudioGunshot(TurretLand, false, false, 2.2f);
				}
				bTurretBoxPending = true;
				NextTurretBoxTry = 0.0;
				UE_LOG(LogZS, Log, TEXT("Tank: %s's turret down at %s, %.0f m from the hull."), *TankName.ToString(), *TurretLand.ToCompactString(),
					FVector::Dist2D(TurretLand, GetActorLocation()) / 100.f);
			}
		}
		// Its box blocks once it is down - not while a man stands where it lies (he would be shoved or stuck in it).
		if (bTurretLanded && bTurretBoxPending && Now >= NextTurretBoxTry)
		{
			NextTurretBoxTry = Now + 0.5;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankTurretBox), false, this);
			if (!GetWorld()->OverlapAnyTestByObjectType(TurretBox->GetComponentLocation(), TurretBox->GetComponentQuat(), FCollisionObjectQueryParams(ECC_Pawn),
				FCollisionShape::MakeBox(TurretBox->GetScaledBoxExtent() + FVector(15.f)), Q))
			{
				TurretBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				bTurretBoxPending = false;
			}
		}
	}
	else if (Turret && Turret->GetStaticMesh() && T < 1.2f)
	{
		// (zs.Tank.TurretThrow 0, or nowhere to throw it: lifted by the blast, dropped back askew - then left where it
		// lies, not set again every frame.)
		const float Pop = T < 1.1f ? FMath::Sin(PI * T / 1.1f) : 0.f;
		const float Settle = FMath::Clamp(T / 1.1f, 0.f, 1.f);
		Turret->SetRelativeLocation(Pivot + FVector(TurretPopDir.X * 30.f * Settle, TurretPopDir.Y * 30.f * Settle, 120.f * Pop + 7.f * Settle));
		Turret->SetRelativeRotation(FRotator(7.f * Settle + 20.f * Pop, TurretYaw + 24.f * Settle, -5.f * Settle - 12.f * Pop));
	}
	// The hull settles on its broken running gear, down a little and over to one side.
	if (T < 2.5f)
	{
		const float S = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((T - 0.15f) / 1.4f, 0.f, 1.f));
		SetActorLocationAndRotation(DeadAt - FVector(0.f, 0.f, 9.f * S), DeadRot + FRotator(-0.8f * S, 0.f, SettleRoll * S));
	}
	// Its fires burn out after a while (zs.Tank.WreckBurn), sooner for the oldest when more than four are burning: in a
	// long fight with tanks coming and going the wrecks' flames, light and smoke were what cost the frames.
	const float BurnFor = CVarTankWreckBurn.GetValueOnGameThread();
	if (!bBurntOut && BurnFor > 0.f && T > 20.f)
	{
		GBurning.RemoveAll([](const TWeakObjectPtr<AZSWarTank>& W) { return !W.IsValid() || W->bBurntOut; });
		if (T > BurnFor || (GBurning.Num() > 4 && GBurning[0].Get() == this))
		{
			bBurntOut = true;
			BurntOutAt = Now;
			GBurning.Remove(this);
			for (UNiagaraComponent* F : { Burning.Get(), RingFire.Get() })
			{
				if (F) { F->Deactivate(); }
			}
			UE_LOG(LogZS, Log, TEXT("Tank: %s's wreck has burnt out (%.0f s)."), *TankName.ToString(), T);
		}
	}
	const float OutFor = bBurntOut ? static_cast<float>(Now - BurntOutAt) : 0.f;
	const float Glow = bBurntOut ? FMath::Clamp(1.f - OutFor / 6.f, 0.f, 1.f) : 1.f;
	MuzzleLight->SetIntensity(T < 0.4f ? 0.f : 240.f * Glow * (0.75f + 0.25f * FMath::Sin(Now * 23.0) * FMath::Sin(Now * 7.3)));
	// Black smoke pouring up off it - off the engine deck, and out of the open ring - thick at first, thinning over a
	// couple of minutes; burnt out, a thin grey trickle for a minute more, then nothing.
	float Smoke = FMath::Max(0.f, CVarTankWreckSmoke.GetValueOnGameThread());
	if (bBurntOut)
	{
		Smoke *= OutFor < 60.f ? 0.35f : 0.f;
	}
	if (Smoke > 0.f && T > 0.6f && Now >= NextSmoke)
	{
		const float Thick = FMath::Lerp(1.f, 0.35f, FMath::Clamp(T / 150.f, 0.f, 1.f));
		NextSmoke = Now + 0.32 / FMath::Max(0.3f, Smoke * Thick);
		// (Far off: half as often - each puff is bigger than it looks from there.)
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
			Cam && FVector::DistSquared(Cam->GetCameraLocation(), GetActorLocation()) > FMath::Square(CVarTankFXRange.GetValueOnGameThread()))
		{
			NextSmoke = Now + 2.0 * (NextSmoke - Now);
		}
		if (UZSBloodSubsystem* FX = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
		{
			const bool bRing = bTurretThrown && FMath::RandBool();
			const FVector Deck = bRing ? GetActorTransform().TransformPosition(RingLocal + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), 40.f))
				: GetActorTransform().TransformPosition(FVector(-HalfLength * 0.4f, FMath::FRandRange(-40.f, 40.f), HullBox->GetScaledBoxExtent().Z * 2.2f));
			const float Dark = FMath::FRandRange(0.035f, 0.07f);
			FX->SpawnSmoke(Deck, FVector(FMath::FRandRange(-25.f, 25.f) + 30.f, FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(170.f, 260.f)),
				FMath::FRandRange(90.f, 140.f), FMath::FRandRange(650.f, 980.f), FMath::FRandRange(7.f, 10.f), FLinearColor(Dark, Dark * 0.95f, Dark * 0.9f),
				FMath::FRandRange(0.42f, 0.6f) * Thick);
		}
	}
	// Cold, settled and nothing in the air: it needs no more ticks (a long fight leaves a street of these).
	if (bBurntOut && OutFor > 61.f && Shells.IsEmpty() && !bTurretBoxPending && (!bTurretThrown || bTurretLanded))
	{
		MuzzleLight->SetVisibility(false);
		SetActorTickEnabled(false);
	}
}

void AZSWarTank::Die()
{
	if (DiedAt >= 0.0)
	{
		return;
	}
	GBurning.Add(this);
	Health = 0.f;
	DiedAt = GetWorld()->GetTimeSeconds();
	Speed = 0.f;
	Target = nullptr;
	TurretPopDir = FVector2D(FMath::VRand()).GetSafeNormal();
	WearStage = 3;
	const FVector C = GetCentre() + FVector(0.f, 0.f, 120.f);
	ZSBlast::Explode(this, C, ZSBlast::EKind::Heavy);
	ZSBlast::Chunks(GetWorld(), C + FVector(0.f, 0.f, 80.f), FVector::UpVector, 10, 1300.f, 12.f, 40.f);
	// Burnt black, its strips dead; a big scorch where the blast came out.
	ApplyPaint(1.f, true);
	DeadAt = GetActorLocation();
	DeadRot = GetActorRotation();
	SettleRoll = (FMath::RandBool() ? 1.f : -1.f) * FMath::FRandRange(1.5f, 3.f);
	// The turret ring, in the actor's frame (the ammunition goes up out of it; it burns out of it once the turret is gone).
	const bool bHasTurret = Turret && Turret->GetStaticMesh();
	RingLocal = bHasTurret ? GetActorTransform().InverseTransformPosition(Turret->GetComponentLocation()) : FVector(0.f, 0.f, HullBox->GetScaledBoxExtent().Z * 2.f);
	// The turret thrown off its ring: up and over, to land on the street behind the hull (behind: its length is the way
	// it came, so the wreck is no wider across the street than the tank was). Not if there is a wall in the way.
	bTurretThrown = false;
	bTurretLanded = false;
	if (bHasTurret && CVarTankTurretThrow.GetValueOnGameThread() != 0)
	{
		// The turret's own frame: X across it, Y along its gun (the gun on MuzzleFromPivot's side), Z up.
		const FVector TE = TurretBox->GetScaledBoxExtent();
		const FVector TS = Turret->GetComponentScale();
		const float Reach = FMath::Max(TE.X, TE.Y);
		const float GunSign = MuzzleFromPivot.Y >= 0.f ? 1.f : -1.f;
		const float GunLen = FMath::Abs(MuzzleFromPivot.Y) * FMath::Abs(TS.Y);
		const float GunUp = FMath::Max(0.f, MuzzleFromPivot.Z) * FMath::Abs(TS.Z);
		const float RearX = HullBox->GetRelativeLocation().X - HalfLength;
		const FVector Up = FVector::UpVector;
		const FVector Back = -GetActorForwardVector().GetSafeNormal2D();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankTurretThrow), false, this);
		// (In the way: anything but a man - he gets out of the way - and the street itself.)
		auto InTheWay = [](const AActor* A) { return A && !Cast<APawn>(A) && !A->IsA<AZSRaidTerrain>(); };
		for (int32 Try = 0; Try < 6 && !bTurretThrown; ++Try)
		{
			const float Side = (FMath::RandBool() ? 1.f : -1.f) * FMath::FRandRange(0.f, 0.3f) * HalfWidth;
			FVector Land = GetActorTransform().TransformPosition(FVector(RearX - Reach - FMath::FRandRange(40.f, 120.f), Side, 0.f));
			Land.Z = AZSRaidTerrain::HeightAt(Land.X, Land.Y);
			// Nothing in the way of its flight, ring to street.
			FHitResult Wall;
			const FVector From = Turret->GetComponentLocation() + FVector(0.f, 0.f, 150.f);
			if (GetWorld()->SweepSingleByChannel(Wall, From, Land + FVector(0.f, 0.f, 150.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Reach * 0.6f), Q)
				&& InTheWay(Wall.GetActor()))
			{
				continue;
			}
			// How it lies: its gun swung round, still pointing away from the hull (never back over it), its nose a little
			// up; the turret rolled over onto one side about the gun's line, the low edge dug into the street.
			const FVector Head = Back.RotateAngleAxis(FMath::FRandRange(15.f, 80.f) * (FMath::RandBool() ? 1.f : -1.f), Up).GetSafeNormal2D();
			const float Elev = FMath::FRandRange(3.f, 9.f);
			const float RollOver = FMath::FRandRange(14.f, 26.f) * (FMath::RandBool() ? 1.f : -1.f);
			const FVector Gun = (Head * FMath::Cos(FMath::DegreesToRadians(Elev)) + Up * FMath::Sin(FMath::DegreesToRadians(Elev))).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(Up, Gun).GetSafeNormal();
			const FVector TurretUp = FVector::CrossProduct(Gun, Across).GetSafeNormal().RotateAngleAxis(RollOver, Gun);
			const FQuat Rest = FRotationMatrix::MakeFromYZ(Gun * GunSign, TurretUp).ToQuat();
			// Lifted so the low side edge (half its width, rolled) and the low back edge (half its length, nose up) just
			// bite into the street.
			const FVector LandAt = Land + FVector(0.f, 0.f, 0.85f * (FMath::Sin(FMath::DegreesToRadians(FMath::Abs(RollOver))) * TE.X
				+ FMath::Sin(FMath::DegreesToRadians(Elev)) * TE.Y) - 4.f);
			// Its body where it will lie: nothing there but the street (the box a little shrunk and raised off it).
			const FVector BodyAt = LandAt + Rest.RotateVector(TurretBox->GetRelativeLocation() * TS) + FVector(0.f, 0.f, 12.f);
			TArray<FOverlapResult> Over;
			GetWorld()->OverlapMultiByChannel(Over, BodyAt, Rest, ECC_Visibility, FCollisionShape::MakeBox(TE * 0.85f), Q);
			bool bBodyClear = true;
			for (const FOverlapResult& O : Over)
			{
				bBodyClear &= !InTheWay(O.GetActor());
			}
			if (!bBodyClear)
			{
				continue;
			}
			// Its gun: clear of walls and above the street all along.
			const FVector GunFrom = LandAt + TurretUp * GunUp;
			const FVector GunTip = GunFrom + Gun * GunLen;
			FHitResult GunHit;
			if ((GetWorld()->LineTraceSingleByChannel(GunHit, GunFrom, GunTip, ECC_Visibility, Q) && InTheWay(GunHit.GetActor()))
				|| GunTip.Z < AZSRaidTerrain::HeightAt(GunTip.X, GunTip.Y) + 15.f
				|| (GunFrom + Gun * GunLen * 0.5f).Z < AZSRaidTerrain::HeightAt(GunFrom.X + Gun.X * GunLen * 0.5f, GunFrom.Y + Gun.Y * GunLen * 0.5f) + 15.f)
			{
				continue;
			}
			TurretFrom = Turret->GetComponentTransform();
			TurretLandRot = Rest;
			TurretLand = LandAt;
			TurretApex = FMath::FRandRange(380.f, 520.f);
			TurretFlight = FMath::FRandRange(1.35f, 1.6f);
			const FVector Flight = (TurretLand - TurretFrom.GetLocation()).GetSafeNormal2D();
			TumbleAxis = FVector::CrossProduct(FVector::UpVector, Flight).GetSafeNormal();
			if (TumbleAxis.IsNearlyZero())
			{
				TumbleAxis = FVector::RightVector;
			}
			Turret->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			TurretBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // (in the air: nothing to stand on or shoot)
			bTurretThrown = true;
			UE_LOG(LogZS, Log, TEXT("Tank: %s's turret thrown off its ring, to land %.0f m behind it (try %d; rolled %.0f deg onto its side, gun %.0f deg off dead astern)."),
				*TankName.ToString(), FVector::Dist2D(Land, GetActorLocation()) / 100.f, Try + 1, RollOver,
				FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Head, Back), -1.f, 1.f))));
		}
	}
	if (SmallFire)
	{
		SmallFire->Deactivate();   // (the deck's own fire takes over)
	}
	// Burning on its engine deck from now on, and (the turret gone) out of the open ring.
	if (UNiagaraSystem* Fire = TankFX(GTankFire))
	{
		const FVector Deck = GetActorTransform().TransformPosition(FVector(-HalfLength * 0.45f, 0.f, HullBox->GetScaledBoxExtent().Z * 2.f));
		Burning = UNiagaraFunctionLibrary::SpawnSystemAttached(Fire, Root, NAME_None, GetActorTransform().InverseTransformPosition(Deck), FRotator::ZeroRotator,
			FVector(1.3f), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
		if (bTurretThrown)
		{
			RingFire = UNiagaraFunctionLibrary::SpawnSystemAttached(Fire, Root, NAME_None, RingLocal + FVector(0.f, 0.f, 10.f), FRotator::ZeroRotator,
				FVector(1.1f), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
		}
	}
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.45f, 0.15f));
	MuzzleLight->SetAttenuationRadius(1600.f);
	MuzzleLight->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	MuzzleLight->SetRelativeLocation(RingLocal + FVector(0.f, 0.f, 170.f));   // (above the flames: it lights the wreck from over it, not along its plates)
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
	{
		Raid->AudioGunshot(C, false, false, 6.f);
		Raid->GrenadeBlast(C, 600.f, nullptr, this);
	}
	if (AZSGameMode_War* War = GetWorld()->GetAuthGameMode<AZSGameMode_War>())
	{
		War->TankDestroyed(this);
	}
	// Its ammunition goes up a beat later, and again (the reference: a tank that dies burns, and keeps blowing).
	if (CVarTankCookOff.GetValueOnGameThread() > 0)
	{
		CookOffs = CVarTankCookOff.GetValueOnGameThread();
		GetWorldTimerManager().SetTimer(CookOffTimer, this, &AZSWarTank::CookOff, FMath::FRandRange(1.4f, 2.2f), false);
	}
	UE_LOG(LogZS, Log, TEXT("Tank: %s destroyed."), *TankName.ToString());
}

void AZSWarTank::CookOff()
{
	if (CookOffs <= 0 || !GetWorld())
	{
		return;
	}
	--CookOffs;
	// Out of the turret ring: a column of fire up, the hatches blown, bits of it thrown about.
	const FVector Ring = GetActorTransform().TransformPosition(RingLocal) + FVector(0.f, 0.f, 60.f);
	// (The world as the context for the smaller ones: not a shell of the tank's own, not made big as its shells are. The
	// last, the heavy one, is the tank's - zs.Tank.DeathBlast.)
	ZSBlast::Explode(CookOffs > 0 ? static_cast<UObject*>(GetWorld()) : static_cast<UObject*>(this), Ring, CookOffs > 0 ? ZSBlast::EKind::Shell : ZSBlast::EKind::Heavy);
	ZSBlast::Chunks(GetWorld(), Ring + FVector(0.f, 0.f, 60.f), FVector::UpVector, 8, 1100.f, 8.f, 30.f);
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
	{
		Raid->AudioGunshot(Ring, false, false, 5.f);
		Raid->GrenadeBlast(Ring, 420.f, nullptr, this);
	}
	if (CookOffs > 0)
	{
		GetWorldTimerManager().SetTimer(CookOffTimer, this, &AZSWarTank::CookOff, FMath::FRandRange(1.6f, 3.2f), false);
	}
}

// ---- Tests: a tank hurt on demand, to see it wear -----------------------------------------------------------------

namespace
{
	/** The nearest of theirs (else of ours) to you: living, or (bWrecks) a wreck too. */
	AZSWarTank* NearestTank(UWorld* World, bool bWrecks = false)
	{
		const APawn* Me = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		AZSWarTank* Best = nullptr;
		float BestD = 1.e12f;
		for (TActorIterator<AZSWarTank> It(World); Me && It; ++It)
		{
			if (It->IsAlive() || bWrecks)
			{
				const float D = FVector::Dist(It->GetCentre(), Me->GetActorLocation()) + (It->Team == EZSRaidTeam::Hostile ? 0.f : 1.e6f);
				if (D < BestD)
				{
					Best = *It;
					BestD = D;
				}
			}
		}
		return Best;
	}

	void TankShoot(const TArray<FString>& Args, UWorld* World)
	{
		// "zs.Tank.Shoot N": N rifle rounds from where the camera is at the nearest living tank, spread over it.
		AZSWarTank* T = NearestTank(World);
		APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
		if (!T || !PC || !PC->PlayerCameraManager)
		{
			return;
		}
		// "zs.Tank.Shoot N Spread Side": with a Spread (cm), round the point the camera looks at on it; fired from Side cm
		// to the camera's right (or left, negative), so the rounds strike at a slant.
		const int32 N = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 500) : 20;
		const float Spread = Args.Num() > 1 ? FMath::Max(0.f, FCString::Atof(*Args[1])) : 0.f;
		const float Side = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.f;
		const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
		const FVector Fwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Fwd, Right).GetSafeNormal();
		const FVector From = Cam + Right * Side;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTankTestShoot), false, PC->GetPawn());
		FVector Looked = T->GetCentre();
		if (Spread > 0.f)
		{
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Cam, Cam + Fwd * 5000.f, ECC_Visibility, Q) && Hit.GetActor() == T)
			{
				Looked = Hit.ImpactPoint;
			}
		}
		int32 Struck = 0;
		// (As rounds of the gun in your hands: its magazine sets what each chips off.)
		const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(PC->GetPawn());
		AActor* Causer = Char && Char->GetWeaponComponent() && Char->GetWeaponComponent()->GetCurrentWeapon()
			? static_cast<AActor*>(Char->GetWeaponComponent()->GetCurrentWeapon()) : PC->GetPawn();
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D Disc = FMath::RandPointInCircle(1.f);
			const FVector Aim = Spread > 0.f ? Looked + (Right * Disc.X + Up * Disc.Y) * Spread
				: T->GetCentre() + FVector(FMath::FRandRange(-1.f, 1.f) * 260.f, FMath::FRandRange(-1.f, 1.f) * 260.f, FMath::FRandRange(-0.6f, 1.6f) * 110.f);
			const FVector Dir = (Aim - From).GetSafeNormal();
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, From, Aim + Dir * 600.f, ECC_Visibility, Q) && Hit.GetActor() == T)
			{
				FPointDamageEvent Ev(45.f, Hit, Dir, nullptr);
				T->TakeDamage(45.f, Ev, PC, Causer);
				if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
				{
					FX->SpawnImpact(Hit, Dir, false);
				}
				++Struck;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Tank test: %d of %d rounds struck %s: %.0f%% left, stage %d (marks on the armour's face so far %d, on its box %d)."), Struck, N,
			*T->GetTankName().ToString(), T->GetHealth01() * 100.f, T->GetWearStage(), GFaceFound, GFaceMissed);
	}

	void TankHurt(const TArray<FString>& Args, UWorld* World)
	{
		// "zs.Tank.Hurt P [K]": K blasts (default 1) beside the nearest living tank, on the side toward you, that take P
		// per cent of its whole armour between them.
		AZSWarTank* T = NearestTank(World);
		const APawn* Me = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		if (!T || !Me)
		{
			return;
		}
		const float P = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 34.f;
		const int32 K = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 20) : 1;
		for (int32 i = 0; i < K && T->IsAlive(); ++i)
		{
			const FVector Toward = (Me->GetActorLocation() - T->GetCentre()).GetSafeNormal2D();
			const FVector Across(-Toward.Y, Toward.X, 0.f);
			const FVector Where = AZSRaidTerrain::OnGround(FVector2D(T->GetCentre() + Toward * FMath::FRandRange(220.f, 300.f) + Across * FMath::FRandRange(-250.f, 250.f)),
				FMath::FRandRange(20.f, 140.f));
			T->DevBlastAt(Where, P / 100.f / K);
		}
	}

	void TankBurst(const TArray<FString>& Args, UWorld* World)
	{
		// "zs.Tank.Burst [D = 25] [Side m]": a tank shell's burst D m in front of you (Side m to the right), its look only -
		// as the nearest tank's own shell (the context the look is made big by), with its boom. For the before/after.
		const APawn* Me = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		AZSWarTank* T = NearestTank(World, true);
		if (!Me || !T)
		{
			UE_LOG(LogZS, Warning, TEXT("Tank test: zs.Tank.Burst needs a tank on the map (ZSWar tank / ourtank)."));
			return;
		}
		const float D = Args.Num() > 0 ? FMath::Max(3.f, FCString::Atof(*Args[0])) : 25.f;
		const float Side = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
		// (Along the camera, not the body: the body turns to where he walks; the first A/B burst went off to one side.)
		const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(World, 0);
		const FVector Fwd = (Cam ? Cam->GetCameraRotation().Vector() : Me->GetActorForwardVector()).GetSafeNormal2D();
		const FVector Rt = FVector::CrossProduct(FVector::UpVector, Fwd);
		const FVector At = AZSRaidTerrain::OnGround(FVector2D(Me->GetActorLocation() + Fwd * D * 100.f + Rt * Side * 100.f), 10.f);
		ZSBlast::Explode(T, At, ZSBlast::EKind::Shell);
		if (AZSGameMode_Raid* Raid = World->GetAuthGameMode<AZSGameMode_Raid>())
		{
			Raid->AudioGunshot(At, false, false, 3.5f);
			Raid->AudioGunshot(At, false, false, 4.f);
		}
		UE_LOG(LogZS, Log, TEXT("Tank test: a shell's burst at %s (zs.Tank.BlastSize %.2f)."), *At.ToCompactString(),
			IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Tank.BlastSize")) ? IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Tank.BlastSize"))->GetFloat() : -1.f);
	}

	void TankTrigger(const TArray<FString>& Args, UWorld* World)
	{
		// "zs.Tank.Trigger [S = 3]": your gun's trigger held S seconds (it fires where you aim, as you would).
		AZSPlayerCharacter* Char = World ? Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)) : nullptr;
		UZSWeaponComponent* Gun = Char ? Char->GetWeaponComponent() : nullptr;
		if (!Gun)
		{
			return;
		}
		const float S = Args.Num() > 0 ? FMath::Clamp(FCString::Atof(*Args[0]), 0.05f, 20.f) : 3.f;
		Gun->SetTriggerHeld(true);
		FTimerHandle Let;
		World->GetTimerManager().SetTimer(Let, FTimerDelegate::CreateWeakLambda(Gun, [Gun]() { Gun->SetTriggerHeld(false); }), S, false);
		if (const AZSWarTank* T = NearestTank(World))
		{
			UE_LOG(LogZS, Log, TEXT("Tank test: trigger held %.1f s; %s at %.1f%%."), S, *T->GetTankName().ToString(), T->GetHealth01() * 100.f);
		}
	}

	void TankState(const TArray<FString>& Args, UWorld* World)
	{
		// "zs.Tank.State": every tank - where, its armour, its stage, its post, alive or burning.
		for (TActorIterator<AZSWarTank> It(World); World && It; ++It)
		{
			UE_LOG(LogZS, Log, TEXT("Tank state: %s (%s, %s) at %s: %.1f%% armour, stage %d, post %d, %s, %.0f cm/s."), *It->GetTankName().ToString(), *It->GetKindName(),
				It->Team == EZSRaidTeam::Hostile ? TEXT("theirs") : TEXT("ours"), *It->GetActorLocation().ToCompactString(), It->GetHealth01() * 100.f, It->GetWearStage(),
				It->Post, It->IsAlive() ? (It->HasArrived() ? TEXT("at its post") : TEXT("moving")) : TEXT("destroyed"), It->GetSpeed());
		}
	}

	void TankLook(const TArray<FString>& Args, UWorld* World)
	{
		// "zs.Tank.Look": the camera turned onto the nearest of their tanks, living or a wreck (else ours).
		APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
		if (!PC || !PC->PlayerCameraManager)
		{
			return;
		}
		if (AZSWarTank* T = NearestTank(World, true))
		{
			PC->SetControlRotation((T->GetCentre() + FVector(0.f, 0.f, 80.f) - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
		}
	}
}

static FAutoConsoleCommandWithWorldAndArgs GZSTankClearCmd(TEXT("zs.Tank.ClearMarks"),
	TEXT("Tests: zs.Tank.ClearMarks - take every scuff and scorch off every tank."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		for (TActorIterator<AZSWarTank> It(World); World && It; ++It)
		{
			It->DevClearMarks();
		}
	}));
static FAutoConsoleCommandWithWorldAndArgs GZSTankShootCmd(TEXT("zs.Tank.Shoot"),
	TEXT("Tests: zs.Tank.Shoot [N = 20] [Spread cm] [Side cm] - N rifle rounds from the camera at the nearest living tank, spread over it; with a Spread, round the point the camera looks at, fired from Side cm to its right (scuffs, the damage they do)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TankShoot));
static FAutoConsoleCommandWithWorldAndArgs GZSTankHurtCmd(TEXT("zs.Tank.Hurt"),
	TEXT("Tests: zs.Tank.Hurt [P = 34] [K = 1] - K blasts beside the nearest living tank, on your side, taking P per cent of its whole armour (scorches, its stages)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TankHurt));
static FAutoConsoleCommandWithWorldAndArgs GZSTankBurstCmd(TEXT("zs.Tank.Burst"),
	TEXT("Tests: zs.Tank.Burst [D = 25] [Side m] - a tank shell's burst D m in front of you, its look and boom only (zs.Tank.BlastSize before/after)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TankBurst));
static FAutoConsoleCommandWithWorldAndArgs GZSTankTriggerCmd(TEXT("zs.Tank.Trigger"),
	TEXT("Tests: zs.Tank.Trigger [S = 3] - hold your gun's trigger S seconds (real rounds where you aim: a magazine into a tank)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TankTrigger));
static FAutoConsoleCommandWithWorldAndArgs GZSTankStateCmd(TEXT("zs.Tank.State"),
	TEXT("Tests: zs.Tank.State - log every tank: where, its armour, stage, post."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TankState));
static FAutoConsoleCommandWithWorldAndArgs GZSTankLookCmd(TEXT("zs.Tank.Look"),
	TEXT("Tests: zs.Tank.Look - turn the camera onto the nearest tank."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TankLook));
