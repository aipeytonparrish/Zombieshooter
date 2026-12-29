// 1947: one mission of the war, start to finish. (The war's data is ZSWar; the map is AZSWarTown on the war terrain.)

#include "War/ZSGameMode_War.h"
#include "War/ZSWar.h"
#include "War/ZSWarCampaign.h"
#include "War/ZSWarProgress.h"
#include "War/ZSWarLayout.h"
#include "War/ZSWarTown.h"
#include "War/ZSWarOrb.h"
#include "War/ZSWarTank.h"
#include "War/ZSWarLeader.h"
#include "Combat/ZSBlast.h"
#include "EngineUtils.h"
#include "Raid/ZSRaidTerrain.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTruck.h"
#include "Raid/ZSRaidGunFX.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Combat/ZSHealthComponent.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileTypes.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Movement/ZSMovementComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Engine/OverlapResult.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Components/BrushComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "UObject/UObjectIterator.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "World/ZSRain.h"
#include "TimerManager.h"
#include "Zombieshooter.h"
#include "War/ZSWarLoot.h"
#include "War/ZSWarMarket.h"
#include "War/ZSWarAir.h"
#include "War/ZSWarPreload.h"
#include "Engine/StreamableManager.h"

#define LOCTEXT_NAMESPACE "ZSWar"

static TAutoConsoleVariable<int32> CVarWarTanks(TEXT("zs.War.Tanks"), 3,
	TEXT("War: tanks in the mission - 1 ours (rolls up behind you to the gate and shells what it sees), 2 theirs (onto the square when you go for the flak), 3 both, 0 none."));
static TAutoConsoleVariable<int32> CVarWarTankAdvance(TEXT("zs.War.TankAdvance"), 1,
	TEXT("1947: 1 = once the gate is taken our tanks drive through it and up the street to their posts, where they fight theirs; 0 = ours stay at the gate."));
static TAutoConsoleVariable<int32> CVarWarOurTanks(TEXT("zs.War.OurTanks"), 2,
	TEXT("1947: the armour battle - how many of our tanks fight up the street at once, from the gate taken on (0-6; zs.War.Tanks 0 or 2 = none)."));
static TAutoConsoleVariable<int32> CVarWarTheirTanks(TEXT("zs.War.TheirTanks"), 3,
	TEXT("1947: how many of theirs hold the square and the north of the street at once (0-6; zs.War.Tanks 0 or 1 = none)."));
static TAutoConsoleVariable<int32> CVarWarOurReserve(TEXT("zs.War.OurReserve"), 2,
	TEXT("1947: our tanks sent up to replace the lost, in the whole mission."));
static TAutoConsoleVariable<int32> CVarWarTheirReserve(TEXT("zs.War.TheirReserve"), 3,
	TEXT("1947: theirs, the same."));
static TAutoConsoleVariable<float> CVarWarTankRelief(TEXT("zs.War.TankRelief"), 35.f,
	TEXT("1947: seconds after a tank is lost before its replacement comes on (from its side's end of town)."));
static TAutoConsoleVariable<float> CVarWarTankShift(TEXT("zs.War.TankShift"), 28.f,
	TEXT("1947: seconds a tank holds its post before it moves to the next (forward mostly, now and then back): the fight moves up and down the street. 0 = they stay."));
static TAutoConsoleVariable<int32> CVarWarQuota(TEXT("zs.War.Quota"), 0,
	TEXT("1947: how many of theirs you and your squad must put down before their commander comes out (0 = a new number each mission, out of zs.War.QuotaRange)."));
static TAutoConsoleVariable<FString> CVarWarQuotaRange(TEXT("zs.War.QuotaRange"), TEXT("30 40"),
	TEXT("1947: that number is rolled between these two, each mission."));
static TAutoConsoleVariable<float> CVarWarHuntEvery(TEXT("zs.War.HuntEvery"), 40.f,
	TEXT("1947: seconds between their drops while you are hunting (sooner when few of them are left standing)."));
static TAutoConsoleVariable<FString> CVarWarHuntHealth(TEXT("zs.War.HuntHealth"), TEXT("35 10 5 14 0.65 2"),
	TEXT("1947, the hunting missions (not Paris): one hit never kills him from this much health or more, it leaves him this much; his health starts back after this many seconds without a hit, at this much a second (his implants on top); how much of each hit he takes; and how many of theirs at once shoot to hit any one man (0 = zs.Raid.AimedShooters). 0 first = one hit can kill."));
static TAutoConsoleVariable<float> CVarWarBossHealth(TEXT("zs.War.BossHealth"), 0.55f,
	TEXT("1947: a contract's commander - his health as a share of the Dread Commander's (zs.War.LeaderHealth), who is only in Berlin."));
static TAutoConsoleVariable<int32> CVarWarBossGuards(TEXT("zs.War.BossGuards"), 4,
	TEXT("1947: how many converted soldiers come with him."));
static TAutoConsoleVariable<int32> CVarWarOrbs(TEXT("zs.War.OrbsNeeded"), 0,
	TEXT("1947: how many codex orbs the mission asks to be brought out (0: none, each is a bonus)."));
static TAutoConsoleVariable<float> CVarWarOrbChance(TEXT("zs.War.OrbChance"), 0.12f,
	TEXT("1947: the chance a tier 1 or 2 soldier carries an orb (tier 3 and 4, the converted, always do)."));
static TAutoConsoleVariable<int32> CVarWarReinforcements(TEXT("zs.War.Reinforcements"), 0,
	TEXT("1947: how many times the player can be sent back in after going down. 0 (the campaign's rule since 20 December): one life - going down loses the mission. Raise it for tests."));
static TAutoConsoleVariable<float> CVarWarWaveEvery(TEXT("zs.War.WaveEvery"), 75.f,
	TEXT("1947: seconds between the other side's reinforcement drops (a little either way)."));
static TAutoConsoleVariable<int32> CVarWarWaveCap(TEXT("zs.War.WaveCap"), 24,
	TEXT("1947: no reinforcement drop while this many of the other side are still standing."));
static TAutoConsoleVariable<int32> CVarWarDropClear(TEXT("zs.War.DropClear"), 1,
	TEXT("1947 (QA round 5): their drop men land only under open sky with room to stand - up to 5 tries for each (0: wherever the circle puts them, roofs and walls included; one in Berlin stood stuck in the cathedral's stone the rest of the mission)."));

/** Open sky over the spot and room for a man on it (SendWave's landing spots). */
static bool ZSWarDropClear(const UWorld* World, const FVector2D& At, FString* Why = nullptr)
{
	const float Ground = AZSRaidTerrain::HeightAt(At.X, At.Y);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarDropClear), false);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, FVector(At.X, At.Y, Ground + 3000.f), FVector(At.X, At.Y, Ground + 60.f), ECC_Visibility, Q))
	{
		if (Why)   // (a roof, an arch, a wall top over it)
		{
			const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Hit.GetComponent());
			*Why = FString::Printf(TEXT("%s (%s) %.1f m over it"), *GetNameSafe(Hit.GetActor()),
				SMC && SMC->GetStaticMesh() ? *SMC->GetStaticMesh()->GetName() : *GetNameSafe(Hit.GetComponent()), (Hit.ImpactPoint.Z - Ground) / 100.f);
		}
		return false;
	}
	if (World->OverlapBlockingTestByChannel(FVector(At.X, At.Y, Ground + 125.f), FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(36.f, 88.f), Q))
	{
		if (Why) { *Why = TEXT("no room to stand"); }
		return false;
	}
	return true;
}
/** Round 6 (main): a man landing here can walk to where he is sent - the spot is on the walkable ground and the way is not
 *  cut off. (Open sky and room to stand are not enough: the yards between the ruins are islands on foot.) */
static bool ZSWarDropReaches(UWorld* World, const FVector2D& At, const FVector2D& To)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Nav)
	{
		return true;
	}
	FNavLocation A, B;
	if (!Nav->ProjectPointToNavigation(FVector(At, AZSRaidTerrain::HeightAt(At.X, At.Y)), A, FVector(70.f, 70.f, 160.f)))
	{
		return false;
	}
	if (!Nav->ProjectPointToNavigation(FVector(To, AZSRaidTerrain::HeightAt(To.X, To.Y)), B, FVector(400.f, 400.f, 300.f)))
	{
		return true;   // (he is off the walkable ground himself: nothing to measure against)
	}
	const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, A.Location, B.Location);
	return Path && Path->IsValid() && !Path->IsPartial();
}
static TAutoConsoleVariable<float> CVarWarHold(TEXT("zs.War.HoldTime"), 40.f,
	TEXT("1947: seconds the squad holds the landing zone before the ship is overhead."));
static TAutoConsoleVariable<float> CVarWarFlakCharge(TEXT("zs.War.FlakCharge"), 4.f,
	TEXT("1947: seconds standing at a flak gun to set the charge (it goes off 5 seconds later)."));
// 22 Dec, evening (the owner: "make it harder"). It was five drops of five, each in one bunch in the open in front of thirteen of
// ours and a tank, and shot out of the sky: the player was never hit in four whole runs.
static TAutoConsoleVariable<FString> CVarWarDefendMen(TEXT("zs.War.DefendMen"), TEXT("8 2 18"),
	TEXT("1947: defending the President - men in the first drop, how many more in each one after it, and the most in one."));
static TAutoConsoleVariable<float> CVarWarDefendEvery(TEXT("zs.War.DefendEvery"), 28.f,
	TEXT("1947: defending the President - seconds from one drop to the next (no drop while zs.War.WaveCap of them are standing)."));
static TAutoConsoleVariable<float> CVarWarDefendAir(TEXT("zs.War.DefendAir"), 0.35f,
	TEXT("1947: defending the President - the share of our soldiers' rounds that still hit a man coming down by jump pack (1 = as on foot; yours are your own aim)."));
static TAutoConsoleVariable<int32> CVarWarDefendBreakLeft(TEXT("zs.War.DefendBreakLeft"), 8,
	TEXT("1947: defending the President - with this many of the last drop left or fewer, and none falling, the squad calls out the nearest, and they break in the end (zs.War.DefendBreakAfter). It was three, of 25."));
static TAutoConsoleVariable<float> CVarWarDefendOurs(TEXT("zs.War.DefendOurs"), 0.7f,
	TEXT("1947: defending the President - the same once they are on their feet. At 1 each of them lived twelve seconds, fell where he had landed, and two in three were shot by ours: nothing hung on the player."));
static TAutoConsoleVariable<float> CVarWarDefendOut(TEXT("zs.War.DefendOut"), 42.f,
	TEXT("1947: defending the President - how far off him they come down (m)."));
static TAutoConsoleVariable<float> CVarWarDefendSkill(TEXT("zs.War.DefendSkill"), 2.5f,
	TEXT("1947: defending the President - how much better these men hit our soldiers and him from 30 m and more than the Reich's others do (1 = the same). At you they shoot like the rest."));
static TAutoConsoleVariable<float> CVarWarDefendClear(TEXT("zs.War.DefendClear"), 25.f,
	TEXT("1947: defending the President - none of them comes down nearer to you than this (m)."));
static TAutoConsoleVariable<float> CVarWarDefendElite(TEXT("zs.War.DefendElite"), 0.4f,
	TEXT("1947: defending the President - from the third drop on, the share of the men fresh from the line who come converted (tier 2) instead."));
static TAutoConsoleVariable<FString> CVarWarDefendAim(TEXT("zs.War.DefendAim"), TEXT("0.25 0.3 25"),
	TEXT("1947: defending the President - the share of them sent for you, the share sent for him, and how many metres nearer that makes the one they are after when they pick a target."));
static TAutoConsoleVariable<FString> CVarWarDefendPush(TEXT("zs.War.DefendPush"), TEXT("16 26"),
	TEXT("1947: defending the President - how near those sent for him push up to him, and those sent for you to you (m; 0 = they fight from where they land)."));
static TAutoConsoleVariable<int32> CVarWarDefendWaves(TEXT("zs.War.DefendWaves"), 6,
	TEXT("1947: defending the President, how many drops the Reich sends at him before it breaks."));
static TAutoConsoleVariable<float> CVarWarDefendBreakAfter(TEXT("zs.War.DefendBreakAfter"), 60.f,
	TEXT("1947, round 6: defending the President, with every drop down and only the last one to three of them left, seconds without another of them falling before those break and run and the mission is won (0 = never: every last one has to go down). A quarter of that in, the squad says where the nearest is and the marker goes on him."));
static TAutoConsoleVariable<float> CVarWarPresidentHeal(TEXT("zs.War.PresidentHeal"), 2.f,
	TEXT("1947: health a second the President gets back when nothing has hit him for six seconds (a soldier of ours: 20). At a soldier's rate he was whole again before the next drop, and nothing done to him counted."));
static TAutoConsoleVariable<float> CVarWarPresidentHealth(TEXT("zs.War.PresidentHealth"), 3.f,
	TEXT("1947: how many times a soldier's health the President has (his staff's plate and the car's armour)."));
// Round 4 (the owner: "we should have more allies on our side"): US infantry fighting in the town beside you.
static TAutoConsoleVariable<int32> CVarWarAllies(TEXT("zs.War.Allies"), 2,
	TEXT("1947, round 4: sections of our infantry fighting up the street beside you and your squad (0 = none). Read as the mission starts."));
static TAutoConsoleVariable<int32> CVarWarAllySize(TEXT("zs.War.AllySize"), 4,
	TEXT("1947, round 4: men in each of those sections."));
static TAutoConsoleVariable<int32> CVarWarAllyDrops(TEXT("zs.War.AllyDrops"), 4,
	TEXT("1947, round 4: fresh sections dropped in behind you, in all, to replace those lost."));
static TAutoConsoleVariable<float> CVarWarAllyEvery(TEXT("zs.War.AllyEvery"), 45.f,
	TEXT("1947, round 4: seconds after a section is lost before a fresh one drops in for it."));
static TAutoConsoleVariable<float> CVarWarAllyHealth(TEXT("zs.War.AllyHealth"), 96.f,
	TEXT("1947, round 4: one of those infantry's health, times his tier's toughness (your own squad has 320; theirs 64 times theirs)."));
static TAutoConsoleVariable<float> CVarWarAllyLead(TEXT("zs.War.AllyLead"), 1.f,
	TEXT("1947, round 4: how far ahead of you the sections push (1 = as tuned: the first 6 m ahead, the second level, the third behind)."));
static TAutoConsoleVariable<float> CVarWarLaunchers(TEXT("zs.War.Launchers"), 0.25f,
	TEXT("1947, round 4: the share of their tier 2 and 3 men with an anti-tank launcher slung across the back (a look; they fire their own guns)."));

static TAutoConsoleVariable<float> CVarWarPackNear(TEXT("zs.War.PackNear"), 20.f,
	TEXT("First person: a jump pack's flame nearer the eye than this many metres is drawn smaller, down to a sixth right beside it, and a man landing that near cuts his pack in the last metres (0 = never)."));

static TAutoConsoleVariable<FString> CVarWarPackFX(TEXT("zs.War.PackFX"), TEXT("/Game/RealisticFireFX/FX/Torch/NS_TorchFire_Standard_2.NS_TorchFire_Standard_2 3 180 -10"),
	TEXT("The jump packs' flame: the effect, its size, how far it is tipped over (degrees; 180 = burning downward) and its height on him (cm from his middle). The fire trail it was: /Game/PyroVFX/Niagara_FX/Explosions/NS_Fire_Trail.NS_Fire_Trail 1 0 -40 (four of them filled the drop's whole picture with fire, then went out 10 m up)."));

namespace
{
	/** The jump packs' flame, out of zs.War.PackFX. */
	struct FPackFX { FString Path; float Size = 1.f, Tip = 0.f, Up = -40.f; };
	FPackFX PackFX()
	{
		FPackFX P;
		TArray<FString> Parts;
		CVarWarPackFX.GetValueOnGameThread().Replace(TEXT("+"), TEXT(" ")).ParseIntoArrayWS(Parts);
		if (Parts.Num() > 0) { P.Path = Parts[0]; }
		if (Parts.Num() > 1) { P.Size = FMath::Clamp(FCString::Atof(*Parts[1]), 0.05f, 10.f); }
		if (Parts.Num() > 2) { P.Tip = FCString::Atof(*Parts[2]); }
		if (Parts.Num() > 3) { P.Up = FMath::Clamp(FCString::Atof(*Parts[3]), -100.f, 100.f); }
		return P;
	}

	/** How much of a jump pack's flame to draw at At: all of it from zs.War.PackNear metres off, a sixth right at the eye (a man landing beside him filled the first-person view with fire). */
	float PackFlameNear(const UObject* WorldContext, const FVector& At)
	{
		const float Reach = CVarWarPackNear.GetValueOnGameThread() * 100.f;
		const APlayerCameraManager* Cam = Reach > 1.f ? UGameplayStatics::GetPlayerCameraManager(WorldContext, 0) : nullptr;
		// (Through his own eyes only: the drop's own scene is filmed from 20 m off, and there they burn all the way down.)
		if (!Cam || Cam->GetViewTarget() != UGameplayStatics::GetPlayerPawn(WorldContext, 0))
		{
			return 1.f;
		}
		return FMath::Lerp(0.16f, 0.999f, FMath::Square(FMath::Clamp(float(FVector::Dist(Cam->GetCameraLocation(), At)) / Reach, 0.f, 1.f)));
	}

	/** "VANGUARD ONE" -> "Vanguard one" (as a man says it on the radio). */
	FString Spoken(const FString& Name)
	{
		const FString Low = Name.ToLower();
		return Low.Left(1).ToUpper() + Low.Mid(1);
	}

	const TCHAR* GLandingFX = TEXT("/Game/GunFX/NiagaraSystem/ImpactFX/Dirt/NS_Impact_Dirt_High.NS_Impact_Dirt_High");
	const TCHAR* GFlakBlastFX = TEXT("/Game/AllExplosions/Niagara/Big/NS_Explosion_Big_2.NS_Explosion_Big_2");
	const TCHAR* GWreckFireFX = TEXT("/Game/PyroVFX/Niagara_FX/Fire/NS_Fire_FX_System_01.NS_Fire_FX_System_01");

	UNiagaraSystem* LoadFX(const TCHAR* Path)
	{
		return LoadObject<UNiagaraSystem>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Where the other side's men stand when the squad lands (+X north). Yaw is where they look. */
	struct FPost
	{
		float X, Y, Yaw;
		/** Holds his post whatever he hears (the machine gun, the pillboxes). */
		bool bHolds;
	};
	const FPost GPosts[] = {
		// The gate: behind the sandbags across the street, the bunkers either side, two behind it.
		{ -11050.f, -650.f, 180.f, true }, { -11050.f, 900.f, 180.f, true }, { -10700.f, -3000.f, 180.f, true }, { -10600.f, 2900.f, 180.f, true },
		{ -9000.f, 600.f, 180.f, false }, { -9000.f, -650.f, 180.f, false },
		// In the ruins of the outskirts, either side of the way up to the gate.
		{ -12300.f, -5000.f, 160.f, false }, { -12600.f, 5100.f, 200.f, false },
		// Up the street: the gun at the south cross street, down the cross street both ways, behind the tank.
		{ -3700.f, 350.f, 180.f, true }, { -4700.f, -2500.f, 180.f, false }, { -4700.f, 2600.f, 180.f, false }, { -2850.f, 1000.f, 190.f, false },
		{ -6200.f, -900.f, 180.f, false },
		// The flak guns' crews on the square.
		{ 1100.f, -2000.f, 200.f, false }, { 100.f, -2100.f, 160.f, false }, { 700.f, -3000.f, 180.f, false },
		{ 2200.f, 2200.f, 190.f, false }, { 1200.f, 2100.f, 170.f, false }, { 1700.f, 3000.f, 180.f, false },
		// The square, and the foot of the town hall's tower.
		{ -600.f, 300.f, 180.f, false }, { 800.f, -400.f, 200.f, false }, { -900.f, -1200.f, 190.f, false }, { 1400.f, 800.f, 170.f, false },
		{ 700.f, 3700.f, 180.f, false },
		// The north cross street: behind its sandbags, down it both ways.
		{ 8100.f, -500.f, 180.f, true }, { 6700.f, -2600.f, 180.f, false }, { 6700.f, 2700.f, 180.f, false }, { 7600.f, 650.f, 180.f, false },
		{ 9650.f, -200.f, 180.f, false },
		// The end of the street, the plaza and the cathedral's door.
		{ 11300.f, -300.f, 180.f, true }, { 12800.f, 1700.f, 200.f, false }, { 14500.f, -1900.f, 170.f, false },
		{ 15300.f, 450.f, 180.f, false }, { 15300.f, -550.f, 180.f, false },
	};
	/** Two walking the main street, two the north cross street. */
	const FVector2D GStreetRoute[] = { FVector2D(-8200.f, 300.f), FVector2D(-5500.f, -400.f), FVector2D(-2400.f, -500.f), FVector2D(300.f, -300.f), FVector2D(2600.f, 500.f),
		FVector2D(5200.f, 200.f), FVector2D(8600.f, 300.f) };
	const FVector2D GLaneRoute[] = { FVector2D(6700.f, -5800.f), FVector2D(6700.f, -2000.f), FVector2D(7200.f, 0.f), FVector2D(6700.f, 2000.f), FVector2D(6700.f, 5800.f) };
}

AZSGameMode_War::AZSGameMode_War()
{
}

void AZSGameMode_War::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// (Not the SEAL mission's desert and compound: straight to the sandbox mode's own setup, then the war's map.)
	AZSGameMode_Sandbox::InitGame(MapName, Options, ErrorMessage);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	Side = ZSWar::PlayerSide(this);
	Territory = ZSWar::MissionTerritory(this);
	Kind = static_cast<uint8>(ZSWarCampaign::MissionKind(this));
	// (First, so it loads while the town is built: the loot, the blood and the bodies, each a half-second freeze in the
	// fight when it was loaded on the frame it was first wanted - QA round 5.)
	if (UZSWarFilesSubsystem* Files = GetGameInstance() ? GetGameInstance()->GetSubsystem<UZSWarFilesSubsystem>() : nullptr) { Files->StopReading(); }
	PreloadHandle = ZSWarPreload::Start(Kind == uint8(ZSWarCampaign::EKind::Final));
	AZSRaidTerrain::SetWarTheatre(true);
	ZSRaidGunFX::StartEffects(this);   // (their compiles run on the other cores while the town goes up)
	{
		// The hour and the weather, by where the fighting is: rain off the sea and over the Low Countries, a misty dawn
		// in Paris and the forests, night in the capital and the east, the low amber dusk everywhere else.
		static const TMap<FName, int32> Weather = {
			{ TEXT("Normandy"), 1 }, { TEXT("Flanders"), 1 }, { TEXT("Holland"), 1 }, { TEXT("Jutland"), 1 }, { TEXT("Hamburg"), 1 }, { TEXT("LowerSaxony"), 1 }, { TEXT("Ruhr"), 1 },
			{ TEXT("Paris"), 2 }, { TEXT("Ardennes"), 2 }, { TEXT("Champagne"), 2 }, { TEXT("Tyrol"), 2 }, { TEXT("Bavaria"), 2 },
			{ TEXT("Berlin"), 3 }, { TEXT("Saxony"), 3 }, { TEXT("Silesia"), 3 }, { TEXT("Bohemia"), 3 }, { TEXT("Vienna"), 3 } };
		const int32* W = Weather.Find(Territory);
		AZSRaidTerrain::SetWarWeather(W ? *W : 0);
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Terrain = World->SpawnActor<AZSRaidTerrain>(AZSRaidTerrain::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Terrain)
	{
		Terrain->Build();
	}
	if (AZSRaidTerrain::GetWarWeather() == 1)
	{
		// Rain round the camera (no lightning: the terrain's own light would fight it).
		if (AZSRain* Rain = World->SpawnActorDeferred<AZSRain>(AZSRain::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Rain->bLightning = false;
			Rain->Opacity = 0.32f;   // (0.22: the streaks were hard to find in the grey)
			Rain->DropCount = 3500;
			Rain->StreakSize = FVector2D(75.f, 1.1f);   // (2.2 wide: drops passing the lens showed as big grey slabs)
			Rain->FinishSpawning(FTransform::Identity);
		}
	}
	Town = World->SpawnActor<AZSWarTown>(AZSWarTown::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Town)
	{
		// (Each territory its own town: the same streets, but other houses standing, other wrecks, another skyline.
		// Alsace keeps the town as it was first laid out.)
		Town->Seed = Territory == FName(TEXT("Alsace")) ? 0 : int32(GetTypeHash(Territory.ToString()) % 9973u) * 7;
		UE_LOG(LogZS, Log, TEXT("War: the town for %s, seed %d."), *Territory.ToString(), Town->Seed);
		Town->Build();
	}
	ZSBlast::Preload(WarmFX);
	AZSWarTank::Preload(WarmFX);
	AZSWarAir::Start(this, WarmFX);   // (the air war overhead: ZSWarAir.cpp)
	UE_LOG(LogZS, Log, TEXT("War: %d blast and tank effects loaded ahead."), WarmFX.Num());
	// The level's NavMesh box was made for the desert raid and stops 105 m up the street: the plaza, the landing
	// zone, the cathedral and the drop behind it had no NavMesh, so nobody could find a way there. Stretched over
	// the whole old town and its outskirts.
	{
		const FBox Want(FVector(ZSWarLayout::DropZone.X - 2500.f, -ZSWarLayout::CityHalfY, -3000.f),
			FVector(ZSWarLayout::CityHalfX, ZSWarLayout::CityHalfY, 6000.f));
		int32 Stretched = 0;
		for (TActorIterator<ANavMeshBoundsVolume> V(World); V; ++V)
		{
			const FBox Was = V->GetComponentsBoundingBox(true);
			const FVector Loc = V->GetActorLocation();
			const FVector Sc = V->GetActorScale3D();
			if (!Was.IsValid || Sc.GetMin() <= KINDA_SMALL_NUMBER || !V->GetActorRotation().IsNearlyZero(1.f))
			{
				continue;
			}
			// (Its brush's own box, then the scale and place that put that box over the town.)
			const FBox Local((Was.Min - Loc) / Sc, (Was.Max - Loc) / Sc);
			const FVector NewSc = Want.GetSize() / Local.GetSize().ComponentMax(FVector(1.f));
			const FVector NewLoc = Want.Min - Local.Min * NewSc;
			if (UBrushComponent* Brush = V->GetBrushComponent()) { Brush->SetMobility(EComponentMobility::Movable); }
			V->SetActorScale3D(NewSc);
			V->SetActorLocation(NewLoc);
			if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
			{
				Nav->OnNavigationBoundsUpdated(*V ? *V : nullptr);
			}
			UE_LOG(LogZS, Log, TEXT("War: NavMesh box %s -> %s."), *Was.ToString(), *V->GetComponentsBoundingBox(true).ToString());
			++Stretched;
			break;
		}
		if (Stretched == 0) { UE_LOG(LogZS, Warning, TEXT("War: no NavMesh box to stretch over the town.")); }
	}
	// The firefight's sounds, strikes, blood and the drop's fire off the disk now, behind the loading card.
	ZSRaidGunFX::Warm(this);
	if (UZSBloodSubsystem* Blood = World->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->WarmPackBlood();
	}
	const FString PackPath = PackFX().Path;
	for (const TCHAR* Path : { *PackPath, GLandingFX, GFlakBlastFX, GWreckFireFX })
	{
		if (UNiagaraSystem* FX = LoadFX(Path)) { KeptAssets.Add(FX); }
	}
	// The drop zone: the bombed-out ground south of the old town, facing north up the street to the gate.
	const FVector Start = AZSRaidTerrain::OnGround(ZSWarLayout::DropZone, 110.f);
	RaidStart = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Start, FRotator(0.f, 5.f, 0.f), Params);
	UE_LOG(LogZS, Log, TEXT("War: %s's mission into %s. Drop zone %s; the old town %s."), *ZSWar::SideName(Side), *Territory.ToString(), *Start.ToCompactString(),
		Town && Town->GetBuiltCount() > 0 ? TEXT("built") : TEXT("MISSING (the KitBash3D World War 2 kit)"));
	UE_LOG(LogZS, Log, TEXT("War: the mission is %s."), Kind == uint8(ZSWarCampaign::EKind::Defend) ? TEXT("to defend the President") : Kind == uint8(ZSWarCampaign::EKind::Final) ? TEXT("the last one: the Dread Commander") : TEXT("a contract"));
}

void AZSGameMode_War::InitGameState()
{
	Super::InitGameState();
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	const FZSWarState* War = ZSWar::State(this);
	const ZSWar::FTerritory* Where = ZSWar::FindTerritory(Territory);
	GS->bWar = true;
	GS->WarSide = uint8(Side);
	GS->WarTerritory = Territory;
	GS->WarTerritoryName = Where ? Where->Name : Territory.ToString();
	GS->WarStrengthStart = GS->WarStrength = War ? ZSWar::StrengthOf(*War, Territory) : 100.f;
	GS->WarQuota = CVarWarQuota.GetValueOnGameThread();
	if (GS->WarQuota <= 0)
	{
		TArray<FString> R;
		CVarWarQuotaRange.GetValueOnGameThread().Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(R);
		const int32 Lo = R.Num() > 0 ? FMath::Max(1, FCString::Atoi(*R[0])) : 30;
		GS->WarQuota = FMath::RandRange(Lo, R.Num() > 1 ? FMath::Max(Lo, FCString::Atoi(*R[1])) : Lo);
	}
	GS->WarOrbsWanted = FMath::Max(0, CVarWarOrbs.GetValueOnGameThread());
	GS->WarReinforcements = FMath::Max(0, CVarWarReinforcements.GetValueOnGameThread());
	GS->WarFlakTotal = 2;
	{
		static const TCHAR* const Names[] = { TEXT("Brandt"), TEXT("Harrow"), TEXT("Kessler"), TEXT("Drachen"), TEXT("Steiner"), TEXT("Morgen"), TEXT("Rask"), TEXT("Eisen"), TEXT("Falk"), TEXT("Grimm") };
		BossSurname = Names[FMath::RandRange(0, int32(UE_ARRAY_COUNT(Names)) - 1)];
	}
	GS->OperationName = FString::Printf(TEXT("THE ROAD THROUGH %s"), *GS->WarTerritoryName.ToUpper());
	GS->LeaderName = ZSWar::LeaderName(Side);
	GS->TeamName = ZSWar::SquadName(Side);
	GS->HQName = ZSWar::HQName(Side);
	GS->InsertionPlace = Where ? FString::Printf(TEXT("%s, %s"), Where->Name, Where->Country).ToUpper() : GS->WarTerritoryName.ToUpper();
	GS->InsertionClock = TEXT("OCTOBER 1947   07:12");
	for (const ZSWar::FBriefPage& Page : ZSWar::Briefing(Side, Territory, GS->WarStrengthStart, GS->WarQuota, GS->WarOrbsWanted, GS->WarReinforcements))
	{
		GS->WarBriefHeads.Add(Page.Head);
		GS->WarBriefParas.Add(Page.Paras);
		GS->WarBriefCaptions.Add(Page.Caption);
	}
	// The campaign's two missions that are not contracts: their own first page, their own name.
	if (Kind == uint8(ZSWarCampaign::EKind::Defend))
	{
		// (The panel shows the Reich's hold on the town: here, how far it has pushed into Paris.)
		GS->WarStrengthStart = GS->WarStrength = FMath::Clamp(100.f - GS->WarStrengthStart, 40.f, 100.f);
		GS->OperationName = TEXT("THE LAST STAND AT PARIS");
		GS->WarBriefHeads.Insert(TEXT("DEFEND THE PRESIDENT"), 0);
		GS->WarBriefParas.Insert(TArray<FString>{ FString::Printf(TEXT("The Reich has bled Paris white. %s would not leave his men, and his staff car is dug in on the bombed ground south of the old town."), *ZSWarCampaign::PresidentName()),
			TEXT("They know he is there. They are coming down on him by jump pack, wave after wave, with armour behind them."),
			TEXT("Keep him alive until they break. If he dies, the war is lost."),
			// (The squad page, where the one life is told, is not reached on these missions: three pages are read.)
			GS->WarReinforcements > 0 ? FString::Printf(TEXT("If you go down, the next man drops in beside the squad - %d times."), GS->WarReinforcements)
				: FString(TEXT("You have one life. If you go down, he is alone - and the war is lost with him.")) }, 0);
		GS->WarBriefCaptions.Insert(TEXT("PARIS, OCTOBER 1947"), 0);
	}
	else if (Kind == uint8(ZSWarCampaign::EKind::Final))
	{
		GS->OperationName = TEXT("THE LAST MISSION: BERLIN");
		GS->WarBriefHeads.Insert(TEXT("THE DREAD COMMANDER"), 0);
		GS->WarBriefParas.Insert(TArray<FString>{ FString::Printf(TEXT("This is the heart of the Reich. %s is here, in the old town. Break enough of his men and he comes out himself."), *ZSWarCampaign::CommanderName()),
			TEXT("He is two metres of steel under a black coat, and he carries a red blade. Rifle rounds turn on his plate: put everything you have into him, and keep out of his reach."),
			TEXT("Kill him, take his war plans off the body, and get out with them. Then the war is won."),
			GS->WarReinforcements > 0 ? FString::Printf(TEXT("If you go down, the next man drops in beside the squad - %d times."), GS->WarReinforcements)
				: FString::Printf(TEXT("You have one life. If you go down, the mission is lost and they win %d%% back here - or, at full strength, they hit the nearest ground we hold."),
					FMath::RoundToInt32(ZSWar::LossGive())) }, 0);
		GS->WarBriefCaptions.Insert(TEXT("BERLIN, OCTOBER 1947"), 0);
	}
}

// ---- Soldiers ----------------------------------------------------------------------------------------------------

namespace
{
	// Round 4: an anti-tank launcher (the owner's Meshy one) slung across a man's back, barrel up over his right shoulder.
	// Only a look: he fights with his own gun.
	void SlingLauncher(AZSRaidSoldier* S)
	{
		// (Rooted: a raw static nothing else held - garbage collection between missions in a standalone game freed it and
		// the next mission's first launcher man set a dangling mesh. A review, 20 Dec 20:49.)
		static UStaticMesh* Launcher = []()
		{
			UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Weapons/Collection/DERocket/SM_DERocket_Body.SM_DERocket_Body"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (M) { M->AddToRoot(); }
			return M;
		}();
		USkeletalMeshComponent* Body = S ? S->GetMesh() : nullptr;
		if (!Launcher || !Body || !Body->DoesSocketExist(TEXT("spine_03")))
		{
			return;
		}
		UStaticMeshComponent* L = NewObject<UStaticMeshComponent>(S, TEXT("ZSSlungLauncher"));
		L->SetStaticMesh(Launcher);
		L->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		L->SetGenerateOverlapEvents(false);
		L->SetMobility(EComponentMobility::Movable);
		L->RegisterComponent();
		const FBoxSphereBounds B = Launcher->GetBounds();
		const float Long = 2.f * FMath::Max3(B.BoxExtent.X, B.BoxExtent.Y, B.BoxExtent.Z);
		const float Size = Body->GetComponentScale().Z;
		const float Scale = Long > 1.f ? 115.f * Size / Long : 1.f;   // (about 1.15 m long on him)
		const FVector Fwd = S->GetActorForwardVector();
		// (The blast shield is at the mesh's +Y end; pointed up, it stood over his head like a sign. So +Y points down and to
		// his left: the shield sits by his hip, the tube's mouth over his right shoulder.)
		const FVector Dir = -(S->GetActorUpVector() * 0.75f + S->GetActorRightVector() * 0.66f).GetSafeNormal();
		const FQuat Rot = FRotationMatrix::MakeFromYZ(Dir, -Fwd).ToQuat();   // (the mesh lies along +Y)
		const FVector At = Body->GetSocketLocation(TEXT("spine_03")) - Fwd * 22.f * Size;
		L->SetWorldScale3D(FVector(Scale));
		L->SetWorldLocationAndRotation(At - Rot.RotateVector(B.Origin * Scale), Rot);
		L->AttachToComponent(Body, FAttachmentTransformRules::KeepWorldTransform, TEXT("spine_03"));
	}
}

AZSRaidSoldier* AZSGameMode_War::SpawnWarSoldier(EZSRaidTeam Team, const FVector& Where, float Yaw, int32 Tier, int32 GunRole, const FText& CallSign)
{
	const EZSWarSide Of = Team == EZSRaidTeam::Seal ? Side : ZSWar::Enemy(Side);
	Tier = FMath::Clamp(Tier, 1, ZSWar::MaxTier);
	FVector Ground(Where.X, Where.Y, AZSRaidTerrain::HeightAt(Where.X, Where.Y));
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(Where.X, Where.Y, Where.Z + 150.f), FVector(Where.X, Where.Y, Where.Z - 300.f), ECC_Visibility))
	{
		Ground = Hit.ImpactPoint;
	}
	const float Scale = ZSWar::ScaleFor(Of, Tier);
	const FTransform At(FRotator(0.f, Yaw, 0.f), Ground + FVector(0.f, 0.f, 96.f * Scale + 2.f));
	AZSRaidSoldier* S = GetWorld()->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!S)
	{
		return nullptr;
	}
	S->Team = Team;
	S->BodyIndex = ZSWar::BodyFor(Of, Tier);
	S->GunId = ZSWar::GunFor(Of, GunRole);
	S->CallSign = CallSign;
	S->Toughness = ZSWar::ToughnessFor(Tier);
	S->BodyScale = Scale;
	S->BoltColor = ZSWar::BoltColor(Of);
	// Round 4: each tier of theirs takes more killing (ZSWar::ToughnessFor), hits harder (zs.War.TierDamage), sees further
	// and shoots straighter; a man fresh from the line does none of it.
	static IConsoleVariable* EnemyHealth = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.EnemyHealth"));
	static IConsoleVariable* EnemyDamage = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.EnemyDamage"));
	if (Team == EZSRaidTeam::Hostile)
	{
		S->bCustomTuning = true;
		S->MaxHealth = FMath::Max((EnemyHealth ? EnemyHealth->GetFloat() : 64.f) * S->Toughness, 1.f);
		S->ShotDamage = (EnemyDamage ? EnemyDamage->GetFloat() : 26.f) * ZSWar::DamageFor(Tier);
		S->BaseHitChance = ZSWar::HitChanceFor(true, Tier);
		S->SightRange = 5500.f + 600.f * (Tier - 1);
	}
	else if (bSpawningAlly)
	{
		// The infantry beside you (not your squad, who are harder to put down): a man of ours goes down like one of theirs
		// of his tier, a little harder (zs.War.AllyHealth), and shoots like a soldier.
		S->bCustomTuning = true;
		S->MaxHealth = FMath::Max(CVarWarAllyHealth.GetValueOnGameThread() * S->Toughness, 1.f);
		S->ShotDamage = 32.f * (1.f + 0.1f * (Tier - 1));
		S->BaseHitChance = ZSWar::HitChanceFor(false, Tier);
		S->SightRange = S->AlertSightRange = 8000.f;
		S->SightHalfAngle = 100.f;
		S->RunSpeed = 480.f;
		S->WalkSpeed = 180.f;
	}
	S->FinishSpawning(At);
	if (Team == EZSRaidTeam::Hostile)
	{
		Tiers.Add(S, Tier);
		++TheirTiers[Tier];
		if ((Tier == 2 || Tier == 3) && FMath::FRand() < CVarWarLaunchers.GetValueOnGameThread())
		{
			SlingLauncher(S);
		}
	}
	else if (bSpawningAlly)
	{
		++OurTiers[Tier];
	}
	return S;
}

int32 AZSGameMode_War::PickWarTier(bool bTheirs, FRandomStream& Rng)
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const EZSWarSide Of = bTheirs ? ZSWar::Enemy(Side) : Side;
	// (The mix kept close over the mission, not one independent roll a man: a garrison of 38 came out 47 % tier 2.)
	const float Hold = (GS ? GS->WarStrength : 100.f) / 100.f;
	const int32 Top = bTheirs && TheirTiers[4] >= ZSWar::KnightsMax() ? 3 : ZSWar::MaxTier;
	int32 Tier = bTheirs ? ZSWar::PickTierEven(Of, Rng, Hold, TheirTiers, Top) : ZSWar::PickTierEven(Of, Rng, Hold, OurTiers);
	// (The big cyborg is a feared few a mission, not the garrison.)
	if (bTheirs && Tier >= 4 && TheirTiers[4] >= ZSWar::KnightsMax())
	{
		Tier = 3;
	}
	return Tier;
}

void AZSGameMode_War::LogUnits(const TCHAR* When) const
{
	int32 TheirsUp = 0, OursUp = 0, AlliesUp = 0;
	int32 UpByTier[5] = { 0, 0, 0, 0, 0 };
	for (const AZSRaidSoldier* S : GetSoldiers())
	{
		if (!S || !S->IsFit())
		{
			continue;
		}
		if (S->Team == EZSRaidTeam::Hostile)
		{
			++TheirsUp;
			if (const int32* T = Tiers.Find(TWeakObjectPtr<AZSRaidSoldier>(const_cast<AZSRaidSoldier*>(S)))) { ++UpByTier[FMath::Clamp(*T, 1, 4)]; }
		}
		else
		{
			++OursUp;
			AlliesUp += IsAlly(S) ? 1 : 0;
		}
	}
	const int32 Sent = TheirTiers[1] + TheirTiers[2] + TheirTiers[3] + TheirTiers[4];
	UE_LOG(LogZS, Log, TEXT("War units (%s): theirs sent T1 %d (%.0f%%) T2 %d (%.0f%%) T3 %d (%.0f%%) T4 %d (%.0f%%) = %d; standing %d (T1 %d T2 %d T3 %d T4 %d). Ours: infantry sent T1 %d T2 %d T3 %d T4 %d in %d sections, %d standing, %d lost, %d kills; with the squad and you %d standing."),
		When, TheirTiers[1], 100.f * TheirTiers[1] / FMath::Max(1, Sent), TheirTiers[2], 100.f * TheirTiers[2] / FMath::Max(1, Sent), TheirTiers[3], 100.f * TheirTiers[3] / FMath::Max(1, Sent),
		TheirTiers[4], 100.f * TheirTiers[4] / FMath::Max(1, Sent), Sent, TheirsUp, UpByTier[1], UpByTier[2], UpByTier[3], UpByTier[4],
		OurTiers[1], OurTiers[2], OurTiers[3], OurTiers[4], AllySectionsSent, AlliesUp, AlliesLost, AllyKills, OursUp + 1);
}

void AZSGameMode_War::SpawnSquad()
{
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me || Squad.Num() > 0)
	{
		return;
	}
	const FZSWarState* War = ZSWar::State(this);
	static const FVector2D Offsets[] = { FVector2D(-230.f, -270.f), FVector2D(-230.f, 270.f), FVector2D(-480.f, 0.f) };
	static const int32 Roles[] = { 0, 1, 2 };
	for (int32 i = 0; i < 3; ++i)
	{
		const int32 Tier = War ? ZSWar::RosterTier(*War, i) : 1;
		AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Seal, SquadStartPlace(i) + FVector(0.f, 0.f, 50.f), Me->GetActorRotation().Yaw, Tier, Roles[i],
			FText::FromString(ZSWar::MateName(Side, i)));
		if (S)
		{
			S->SetFollow(Me, Offsets[i]);
			Me->GetCapsuleComponent()->IgnoreActorWhenMoving(S, true);
			S->GetCapsuleComponent()->IgnoreActorWhenMoving(Me, true);
			Squad.Add(S);
		}
	}
}

void AZSGameMode_War::SpawnGarrison()
{
	if (bGarrisonSpawned)
	{
		return;
	}
	bGarrisonSpawned = true;
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	// The stronger the other side holds the territory, the more of its converted soldiers stand in the village.
	const float Strength = GS ? GS->WarStrength : 100.f;
	FRandomStream Rng(FMath::Rand());   // (28 Dec: "at random" - another mix of men in other places every time)
	UNavigationSystemV1* PostNav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// Round 4: by the Reich's mix (zs.War.ReichMix: most of them men, a few in plate, a machine knight or two), the plate
	// thinner where they hold weakly; each tier with its own guns.
	const EZSWarSide Theirs = ZSWar::Enemy(Side);
	auto PickTier = [&]() { return PickWarTier(true, Rng); };
	auto PickRole = [&](int32 Tier) { return ZSWar::PickRole(Theirs, Tier, Rng); };
	int32 Placed = 0, Heavies = 0;
	for (const FPost& Post : GPosts)
	{
		const int32 Tier = PickTier();
		FVector At(Post.X, Post.Y, AZSRaidTerrain::HeightAt(Post.X, Post.Y) + 40.f);
		// (Half of those who do not hold a gun or a gate stand somewhere else within 16 m of the post, where they can walk from.)
		if (FNavLocation Spot; !Post.bHolds && PostNav && Rng.FRand() < 0.5f && PostNav->GetRandomReachablePointInRadius(At, 1600.f, Spot))
		{
			At = Spot.Location + FVector(0.f, 0.f, 40.f);
		}
		AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Hostile, At, Post.Yaw, Tier, PickRole(Tier), FText::FromString(ZSWar::TierName(Theirs, Tier)));
		if (!S)
		{
			continue;
		}
		S->SetGuardPost(S->GetFeetLocation(), Post.Yaw);
		S->bHoldsPost = Post.bHolds;
		Garrison.Add(S);
		++Placed;
		Heavies += Tier >= 3 ? 1 : 0;
	}
	auto Walk = [&](const FVector2D* Route, int32 Count, int32 StartAt)
	{
		TArray<FVector> Points;
		for (int32 k = 0; k < Count * 2 - 2; ++k)
		{
			// (Up and back: the route is walked out and then home again.)
			const int32 Idx = k < Count ? k : Count * 2 - 2 - k;
			Points.Add(FVector(Route[Idx], AZSRaidTerrain::HeightAt(Route[Idx].X, Route[Idx].Y)));
		}
		TArray<FVector> From;
		for (int32 k = 0; k < Points.Num(); ++k)
		{
			From.Add(Points[(k + StartAt) % Points.Num()]);
		}
		const int32 Tier = PickTier();
		if (AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Hostile, From[0] + FVector(0.f, 0.f, 40.f), 0.f, Tier, PickRole(Tier), FText::FromString(ZSWar::TierName(Theirs, Tier))))
		{
			S->SetGuardPost(S->GetFeetLocation(), 0.f);
			S->SetPatrol(From);
			Garrison.Add(S);
			++Placed;
		}
	};
	Walk(GStreetRoute, UE_ARRAY_COUNT(GStreetRoute), 0);
	Walk(GStreetRoute, UE_ARRAY_COUNT(GStreetRoute), 5);
	Walk(GLaneRoute, UE_ARRAY_COUNT(GLaneRoute), 0);
	Walk(GLaneRoute, UE_ARRAY_COUNT(GLaneRoute), 3);
	if (GS)
	{
		GS->GuardsTotal = GS->WarQuota;
	}
	UE_LOG(LogZS, Log, TEXT("War garrison: %d of %s in the old town (%d in plate, tier 3 and up); strength %.0f%%."), Placed, *ZSWar::ArmyName(ZSWar::Enemy(Side)), Heavies, Strength);
	LogUnits(TEXT("the garrison"));
}

void AZSGameMode_War::SendWave(bool bToLandingZone)
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!Me || !GS)
	{
		return;
	}
	if (CountFit(EZSRaidTeam::Hostile) >= CVarWarWaveCap.GetValueOnGameThread())
	{
		NextWave = GetWorld()->GetTimeSeconds() + 15.0;   // (the town is full of them already)
		return;
	}
	if (Stage == 6 && President)
	{
		SendAtPresident();
		return;
	}
	bWaveFromEast = !bWaveFromEast;
	const FVector2D Entry = bWaveFromEast ? ZSWarLayout::ReinforceEast : ZSWarLayout::ReinforceNorth;
	// They come down short of the fight, between where they come in from and where he is.
	const FVector2D Target = bToLandingZone ? ZSWarLayout::LandingZone : FVector2D(Me->GetActorLocation());
	const FVector2D Dir = (Target - Entry).GetSafeNormal();
	const float Out = FMath::Max(0.f, float(FVector2D::Distance(Entry, Target)) - 6500.f);
	const FVector2D Centre = Entry + Dir * FMath::Min(Out, 9000.f);
	const int32 Count = 4 + (GS->WarStrength > 60.f ? 2 : 1);
	FRandomStream Rng(WavesSent * 7919 + 13);
	int32 Sent = 0, Moved = 0;
	const bool bClear = CVarWarDropClear.GetValueOnGameThread() != 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const float Ang = (i / float(Count)) * UE_TWO_PI + Rng.FRandRange(-0.3f, 0.3f);
		FVector2D At = Centre + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rng.FRandRange(250.f, 520.f);
		// (Not under a roof or into a wall: no collision on the way down, so he stood where he landed, stuck. QA round 5.)
		FString Why;
		const bool bOpen = !bClear || ZSWarDropClear(GetWorld(), At, &Why);
		if (bClear && (!bOpen || !ZSWarDropReaches(GetWorld(), At, Target)))
		{
			if (bOpen) { Why = TEXT("no way on foot from it"); }
			UE_LOG(LogZS, Log, TEXT("War drop: the spot at (%.0f, %.0f) is not clear - %s."), At.X, At.Y, *Why);
			for (int32 Try = 1; Try <= 5; ++Try)
			{
				const float A2 = Ang + Try * 1.3f;
				const FVector2D Alt = Centre + FVector2D(FMath::Cos(A2), FMath::Sin(A2)) * (250.f + 220.f * Try);
				if (ZSWarDropClear(GetWorld(), Alt) && ZSWarDropReaches(GetWorld(), Alt, Target))
				{
					At = Alt;
					++Moved;
					break;
				}
			}
		}
		// (Round 4: the Reich's mix, as the garrison's - was one in six tier 3 or 4, a third of those knights.)
		const int32 Tier = PickWarTier(true, Rng);
		const FVector Feet(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y));
		AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Hostile, Feet + FVector(0.f, 0.f, 40.f), FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), Tier,
			ZSWar::PickRole(ZSWar::Enemy(Side), Tier, Rng), FText::FromString(ZSWar::TierName(ZSWar::Enemy(Side), Tier)));
		if (!S)
		{
			continue;
		}
		S->SetGuardPost(FVector(Target, AZSRaidTerrain::HeightAt(Target.X, Target.Y)), S->GetActorRotation().Yaw);
		S->SetHunter(true);
		Garrison.Add(S);
		StartDrop(S, Feet, 0.25f * i, 3200.f + 300.f * i, 4.2f);
		++Sent;
	}
	++WavesSent;
	UE_LOG(LogZS, Log, TEXT("War: reinforcement drop %d, %d men from the %s (%d of theirs standing; %d landing spots moved off a roof or a wall)."), WavesSent, Sent,
		bWaveFromEast ? TEXT("east, down the cross street") : TEXT("north, behind the cathedral"), CountFit(EZSRaidTeam::Hostile), Moved);
	LogUnits(TEXT("a drop"));
	if (Sent > 0 && !IsMissionOver())
	{
		Radio(*GS->HQName, FString::Printf(TEXT("%s, %s. Enemy drop coming in from the %s. %d of them."), *GS->TeamName, *GS->HQName,
			bWaveFromEast ? TEXT("east, down the north cross street") : TEXT("north, behind the cathedral"), Sent));
	}
}

/** The numbers out of a setting ("8 2 18"; a test's command line has _ for the spaces): those not given stay as they are. */
static void ZSWarNumbers(const FString& Text, float* Out, int32 Num)
{
	TArray<FString> Parts;
	Text.Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
	for (int32 i = 0; i < Num && i < Parts.Num(); ++i)
	{
		Out[i] = FCString::Atof(*Parts[i]);
	}
}

void AZSGameMode_War::SendAtPresident()
{
	float Men[3] = { 8.f, 2.f, 18.f };
	ZSWarNumbers(CVarWarDefendMen.GetValueOnGameThread(), Men, UE_ARRAY_COUNT(Men));
	const int32 Wave = DefendWavesSent++;
	const int32 Count = FMath::Clamp(FMath::RoundToInt32(Men[0] + Men[1] * Wave), 1, FMath::Clamp(FMath::RoundToInt32(Men[2]), 1, 24));
	// From the north-east, north-west, north... and from the second drop on, half of them on another side of him.
	static const float Bearings[] = { 35.f, -35.f, 0.f, 65.f, -65.f };
	const float Bearing = Bearings[Wave % UE_ARRAY_COUNT(Bearings)];
	DefendSecondMen = Wave >= 1 ? Count / 2 : 0;
	DefendSecondAt = GetWorld()->GetTimeSeconds() + 2.0;   // (two seconds on: not fourteen men made in one frame)
	DefendSecondBearing = FMath::Clamp(Bearing > 0.f ? Bearing - 75.f : Bearing + 75.f, -65.f, 65.f);
	DropAtPresident(Bearing, Count - DefendSecondMen, false);
}

void AZSGameMode_War::DropAtPresident(float Bearing, int32 Count, bool bOtherSide)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	UWorld* World = GetWorld();
	if (!President || !GS)
	{
		return;
	}
	const FVector2D Target(President->GetActorLocation());
	const FVector2D Way(FMath::Cos(FMath::DegreesToRadians(Bearing)), FMath::Sin(FMath::DegreesToRadians(Bearing)));
	FVector2D Centre = Target + Way * FMath::Clamp(CVarWarDefendOut.GetValueOnGameThread(), 20.f, 90.f) * 100.f;
	// (Not on top of you: out where you stand, the drop goes further out. One came down ten metres from a player who had gone
	// thirty from the car, and he was dead in three seconds.)
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector2D You = Me ? FVector2D(Me->GetActorLocation()) : FVector2D(1.e7, 1.e7);
	const float Clear = FMath::Clamp(CVarWarDefendClear.GetValueOnGameThread(), 0.f, 60.f) * 100.f;
	for (int32 k = 0; k < 8 && FVector2D::Distance(Centre, You) < Clear + 400.f; ++k)
	{
		Centre += Way * 500.f;
	}
	const FVector HisEyes = President->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	float Aim[3] = { 0.25f, 0.3f, 25.f };
	ZSWarNumbers(CVarWarDefendAim.GetValueOnGameThread(), Aim, UE_ARRAY_COUNT(Aim));
	float Push[2] = { 16.f, 26.f };
	ZSWarNumbers(CVarWarDefendPush.GetValueOnGameThread(), Push, UE_ARRAY_COUNT(Push));
	const bool bClear = CVarWarDropClear.GetValueOnGameThread() != 0;
	FRandomStream Rng(WavesSent * 7919 + 13);
	TArray<FVector2D> Taken;
	int32 Sent = 0, Hidden = 0, ForYou = 0, ForHim = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		// Down behind something if there is anything there: open sky, a way to him on foot, and out of the sight of the men
		// round him. Failing that, in the open.
		const float Ang = (i / float(Count)) * UE_TWO_PI + Rng.FRandRange(-0.3f, 0.3f);
		FVector2D At = Centre + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rng.FRandRange(250.f, 520.f);
		bool bFound = false;
		for (int32 Try = 0; bClear && Try < 12; ++Try)
		{
			const float A2 = Ang + Try * 1.3f;
			const FVector2D Spot = Try == 0 ? At : Centre + FVector2D(FMath::Cos(A2), FMath::Sin(A2)) * (250.f + 110.f * Try);
			if (Taken.ContainsByPredicate([&Spot](const FVector2D& T) { return FVector2D::DistSquared(T, Spot) < FMath::Square(130.f); }) || FVector2D::Distance(Spot, You) < Clear || !ZSWarDropClear(World, Spot))
			{
				continue;
			}
			const bool bBehind = World->LineTraceTestByObjectType(HisEyes, FVector(Spot, AZSRaidTerrain::HeightAt(Spot.X, Spot.Y) + 110.f), FCollisionObjectQueryParams(ECC_WorldStatic));
			if ((bFound && !bBehind) || !ZSWarDropReaches(World, Spot, Target))
			{
				continue;
			}
			At = Spot;
			bFound = true;
			if (bBehind)
			{
				++Hidden;
				break;
			}
		}
		Taken.Add(At);
		int32 Tier = PickWarTier(true, Rng);
		if (DefendWavesSent >= 3)
		{
			// (From the third drop on: a man in plate at the head of each half, and fewer fresh from the line.)
			Tier = i == 0 ? FMath::Max(Tier, 3) : (Tier == 1 && Rng.FRand() < CVarWarDefendElite.GetValueOnGameThread() ? 2 : Tier);
		}
		const FVector Feet(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y));
		AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Hostile, Feet + FVector(0.f, 0.f, 40.f), FMath::RadiansToDegrees(FMath::Atan2(-Way.Y, -Way.X)), Tier,
			ZSWar::PickRole(ZSWar::Enemy(Side), Tier, Rng), FText::FromString(ZSWar::TierName(ZSWar::Enemy(Side), Tier)));
		if (!S)
		{
			continue;
		}
		S->SetGuardPost(FVector(Target, AZSRaidTerrain::HeightAt(Target.X, Target.Y)), S->GetActorRotation().Yaw);
		S->SetHunter(true);
		S->SetPressTo(President);
		S->FarAim = FMath::Clamp(CVarWarDefendSkill.GetValueOnGameThread(), 0.1f, 4.f);
		S->InAirChance = FMath::Clamp(CVarWarDefendAir.GetValueOnGameThread(), 0.f, 1.f);
		S->OnFootChance = FMath::Clamp(CVarWarDefendOurs.GetValueOnGameThread(), 0.05f, 1.f);
		// Whom he is after: you, the President, or whoever is nearest (spread evenly over the drop, not a roll each: one drop had
		// five of nine after the player and none after the President).
		const float Roll = FMath::Frac((i + 0.5f) * 0.618034f + 0.3f * WavesSent);
		if (Roll < Aim[0])
		{
			S->SetPrize(UGameplayStatics::GetPlayerPawn(this, 0), Aim[2] * 100.f);
			S->AssaultTo = Push[1] * 100.f;
			++ForYou;
		}
		else if (Roll < Aim[0] + Aim[1])
		{
			S->SetPrize(President, Aim[2] * 100.f);
			S->AssaultTo = Push[0] * 100.f;
			++ForHim;
		}
		Garrison.Add(S);
		StartDrop(S, Feet, 0.15f * i, 3200.f + 200.f * i, 4.f);
		++Sent;
	}
	++WavesSent;
	UE_LOG(LogZS, Log, TEXT("War: drop %d at the President%s, %d men at bearing %.0f (%d behind cover; %d after you, %d after him; %d of theirs standing; the President at %.0f%%)."), DefendWavesSent,
		bOtherSide ? TEXT(", its other half") : TEXT(""), Sent, Bearing, Hidden, ForYou, ForHim, CountFit(EZSRaidTeam::Hostile), 100.f * GS->WarVipHealth);
	if (Sent > 0 && !IsMissionOver())
	{
		const FString Where = DescribeBearing(FVector(Centre, 0.f));
		Radio(*GS->HQName, bOtherSide ? FString::Printf(TEXT("And on his other side - %s. %d more."), *Where, Sent)
			: FString::Printf(TEXT("%s, %s. Drop coming down on the President - %s. %d of them."), *GS->TeamName, *GS->HQName, *Where, Sent));
	}
	if (!bOtherSide)
	{
		LogUnits(TEXT("a drop"));
	}
}

void AZSGameMode_War::NotifySoldierDied(AZSRaidSoldier* Soldier, AController* Killer)
{
	if (!Soldier)
	{
		return;
	}
	const bool bEnemy = Soldier->Team == EZSRaidTeam::Hostile;
	Super::NotifySoldierDied(Soldier, Killer);
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver() || !bMissionStarted)
	{
		return;
	}
	if (!bEnemy)
	{
		// One of his squad gone for good: the place comes back as a man fresh from the line.
		const int32 Place = Squad.IndexOfByKey(Soldier);
		if (Place != INDEX_NONE)
		{
			LostPlaces.AddUnique(Place);
		}
		AlliesLost += IsAlly(Soldier) ? 1 : 0;   // (round 4: the infantry beside you)
		return;
	}
	if (const AZSRaidSoldier* By = Killer ? Cast<AZSRaidSoldier>(Killer->GetPawn()) : nullptr; By && IsAlly(By))
	{
		++AllyKills;
	}
	const AZSRaidSoldier* ByMan = Killer ? Cast<AZSRaidSoldier>(Killer->GetPawn()) : nullptr;
	if (Kind == uint8(ZSWarCampaign::EKind::Defend) || !(ByMan && IsAlly(ByMan)))
	{
		++GS->WarKills;   // (yours and your squad's: the infantry's do not do the job for you)
	}
	// The HUD's bar: their hold as a win here would leave it, coming down as the garrison breaks (a win takes
	// zs.War.WinTake off; kills no longer move the map on their own - 20 December).
	GS->WarStrength = FMath::Max(0.f, GS->WarStrengthStart - ZSWar::WinTake() * FMath::Min(1.f, float(GS->WarKills) / float(FMath::Max(1, GS->WarQuota))));
	if (Killer && Killer->IsPlayerController())
	{
		// His own kill, and the gun in his hands when he made it (its experience).
		++YourKills;
		const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(Killer->GetPawn());
		const UZSWeaponComponent* Weapons = Me ? Me->GetWeaponComponent() : nullptr;
		if (const AZSWeaponBase* Gun = Weapons ? Weapons->GetCurrentWeapon() : nullptr; Gun && !Gun->ItemId.IsNone())
		{
			++GunKills.FindOrAdd(Gun->ItemId);
		}
	}
	const int32* Tier = Tiers.Find(TWeakObjectPtr<AZSRaidSoldier>(Soldier));
	// (Where what he carried falls: where he lies - or, shot still coming down on his pack, where he comes down; an orb
	// left 30 m up in the air could not be reached and held the garrison stage open. QA, 20 Dec.)
	FVector DropsAt = Soldier->GetActorLocation();
	for (const FDrop& D : Drops)
	{
		if (!D.bLanded && D.Who.Get() == Soldier)
		{
			DropsAt = D.Feet + FVector(0.f, 0.f, 60.f);
			break;
		}
	}
	// (The market: a fallen man drops a piece of loot now and then; a cyborg of tier 3 and up always does, and better.)
	{
		const FZSWarState* WarS = ZSWar::State(this);
		const int32 T = Tier ? *Tier : 1;
		if (T >= 3 || FMath::FRand() < ZSWarMarket::DropChance(WarS))
		{
			DropLoot(DropsAt, 0.25f * FMath::Max(0, T - 1), T >= 4 ? 2 : 0);
		}
	}
	const bool bOrb = (Tier && *Tier >= 3) || FMath::FRand() < CVarWarOrbChance.GetValueOnGameThread();
	if (bOrb)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AZSWarOrb* Orb = GetWorld()->SpawnActor<AZSWarOrb>(AZSWarOrb::StaticClass(), DropsAt, FRotator::ZeroRotator, P))
		{
			Orbs.Add(Orb);
			if (Tier && *Tier >= 3 && Killer && Killer->IsPlayerController())
			{
				Callout(NearestOfSquad(Soldier->GetActorLocation()), TEXT("He was carrying a core. Grab it."), 1);
			}
		}
	}
	if (!bCalledHalf && Stage == 2 && GS->WarKills * 2 >= GS->WarQuota)
	{
		bCalledHalf = true;
		Radio(*GS->HQName, FString::Printf(TEXT("%s, %s. Halfway: %d to go. %s is getting nervous."), *GS->TeamName, *GS->HQName, GS->WarQuota - GS->WarKills, *BossSpoken()));
	}
}

void AZSGameMode_War::OrbTaken(AZSWarOrb* Orb, bool bByYou)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver())
	{
		return;
	}
	if (Orb && Orb->bIntel)
	{
		bIntelTaken = true;
		Intel = nullptr;
		LootNotes.Add({ TEXT("+ THEIR WAR PLANS   INTEL"), FLinearColor(1.f, 0.72f, 0.2f), GetWorld()->GetTimeSeconds() });
		AudioGunshot(Orb->GetActorLocation(), false, true, 0.35f);
		UE_LOG(LogZS, Log, TEXT("War: the intel is taken (%.0f s in)."), GS->MissionTime);
		SetStage(3);
		return;
	}
	++GS->WarOrbs;
	Orbs.Remove(Orb);
	UE_LOG(LogZS, Log, TEXT("War: a codex orb taken by %s (%d taken, %d wanted)."), bByYou ? TEXT("you") : TEXT("the squad"), GS->WarOrbs, GS->WarOrbsWanted);
	AudioGunshot(Orb ? Orb->GetActorLocation() : FVector::ZeroVector, false, true, 0.2f);
	if (!bCalledOrbs && GS->WarOrbs >= GS->WarOrbsWanted && GS->WarOrbsWanted > 0)
	{
		bCalledOrbs = true;
		Radio(*GS->HQName, FString::Printf(TEXT("That's %d cores. All we asked for. Anything more is a bonus."), GS->WarOrbs));
	}
	else if (!bByYou)
	{
		Callout(NearestOfSquad(Orb ? Orb->GetActorLocation() : FVector::ZeroVector), TEXT("Got a core."), 1);
	}
}

// ---- The market (20 Dec, evening): loot ----------------------------------------------------------------------------

void AZSGameMode_War::DropLoot(const FVector& Where, float Luck, int32 MinRarity)
{
	// (The PROSPECTOR implant's luck on every drop: the fallen, the tanks, the flak.)
	const FZSWarState* WarS = ZSWar::State(this);
	const FZSValuable Item = ZSWarMarket::RollLoot(Luck + (WarS ? ZSWarMarket::LootLuck(*WarS) : 0.f), MinRarity);
	const FTransform T(FRotator::ZeroRotator, Where + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 0.f));
	if (AZSWarLoot* Loot = GetWorld()->SpawnActorDeferred<AZSWarLoot>(AZSWarLoot::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Loot->Item = Item;
		UGameplayStatics::FinishSpawningActor(Loot, T);
		LootOnGround.Add(Loot);
	}
}

void AZSGameMode_War::LootTaken(AZSWarLoot* Loot)
{
	if (!Loot || IsMissionOver())
	{
		return;
	}
	LootOnGround.Remove(Loot);
	const FZSValuable& Item = Loot->Item;
	CarriedLoot.Add(Item);
	const int32 Rarity = FMath::Clamp<int32>(Item.Tier, 0, ZSWarMarket::NumRarities - 1);
	LootNotes.Add({ FString::Printf(TEXT("+ %s   %s"), *Item.Name.ToUpper(), *ZSWarMarket::Money(Item.Value)), ZSWarMarket::RarityColor(Rarity), GetWorld()->GetTimeSeconds() });
	if (LootNotes.Num() > 6)
	{
		LootNotes.RemoveAt(0);
	}
	AudioGunshot(Loot->GetActorLocation(), false, true, 0.12f + 0.05f * Rarity);
	UE_LOG(LogZS, Log, TEXT("Loot: picked up %s (%s, %s); carrying %d pieces, %s."), *Item.Name, *ZSWarMarket::RarityName(Rarity), *ZSWarMarket::Money(Item.Value), CarriedLoot.Num(),
		*ZSWarMarket::Money(GetCarriedValue()));
	if (Rarity >= 3)
	{
		Callout(NearestOfSquad(Loot->GetActorLocation()), Rarity >= 4 ? TEXT("That's worth a fortune. Don't get killed carrying it.") : TEXT("Nice find. Get it home."), 1);
	}
}

int32 AZSGameMode_War::GetCarriedValue() const
{
	int32 Sum = 0;
	for (const FZSValuable& V : CarriedLoot) { Sum += V.Value; }
	return Sum;
}

bool AZSGameMode_War::NearestLoot(const FVector& From, float MaxDist, FVector& Out) const
{
	float Best = FMath::Square(MaxDist);
	bool bAny = false;
	for (const TObjectPtr<AZSWarLoot>& L : LootOnGround)
	{
		if (IsValid(L) && !L->IsTaken())
		{
			const float D = FVector::DistSquared(L->GetActorLocation(), From);
			if (D < Best)
			{
				Best = D;
				Out = L->GetActorLocation();
				bAny = true;
			}
		}
	}
	return bAny;
}

// ---- The drop ----------------------------------------------------------------------------------------------------

void AZSGameMode_War::StartDrop(ACharacter* Who, const FVector& Feet, float Delay, float Height, float Duration)
{
	if (!Who)
	{
		return;
	}
	UCharacterMovementComponent* CM = Who->GetCharacterMovement();
	CM->StopMovementImmediately();
	CM->DisableMovement();
	Who->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (AZSRaidSoldier* S = Cast<AZSRaidSoldier>(Who))
	{
		S->SetRiding(true);
	}
	FDrop D;
	D.Who = Who;
	D.Feet = Feet;
	// (In at a slant from the south-east, as off a plane's run: not straight down.)
	D.From = Feet + FVector(-0.35f * Height, 0.12f * Height, Height);
	D.Start = GetWorld()->GetTimeSeconds() + Delay;
	D.Duration = Duration;
	const float Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Who->SetActorLocation(D.From + FVector(0.f, 0.f, Half), false, nullptr, ETeleportType::TeleportPhysics);
	const FPackFX Pack = PackFX();
	if (UNiagaraSystem* FX = LoadFX(*Pack.Path))
	{
		// (On his back: 16 cm behind his middle.)
		UNiagaraComponent* N = UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Who->GetRootComponent(), NAME_None, FVector(-16.f, 0.f, Pack.Up), FRotator(Pack.Tip, 0.f, 0.f),
			EAttachLocation::KeepRelativeOffset, false);
		if (N)
		{
			N->SetWorldScale3D(FVector(0.6f * Pack.Size * PackFlameNear(this, N->GetComponentLocation())));
			N->SetOwnerNoSee(Who == UGameplayStatics::GetPlayerCharacter(this, 0));   // (his own, in first person: in front of his eye)
			D.Thruster = N;
			Thrusters.Add(N);
		}
	}
	Drops.Add(D);
}

/** A pack going out: no new fire, and what is left of it - its light most of all - gone half a second later. (The torch's own
 *  particles live on for many seconds: men walked about Paris with burning legs, 22 Dec.) */
static void PackOut(UNiagaraComponent* N)
{
	if (!N || !N->IsActive())
	{
		return;
	}
	N->Deactivate();
	if (UWorld* World = N->GetWorld())
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(N, [N]() { N->DestroyComponent(); }), 0.5f, false);
	}
}

void AZSGameMode_War::TickDrops()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const float PackSize = Drops.Num() > 0 ? PackFX().Size : 1.f;
	for (FDrop& D : Drops)
	{
		ACharacter* Who = D.Who.Get();
		if (D.bLanded || !Who)
		{
			D.bLanded = true;
			continue;
		}
		// (Shot on the way down - the squad fires at men still in the air: the pack cuts out and he falls the rest of the way
		// in under a second, and he does not "land" - Landed would stand his dead capsule up as an invisible wall. QA, 20 Dec.)
		const AZSRaidSoldier* Rider = Cast<AZSRaidSoldier>(Who);
		const bool bDeadRider = Rider && !Rider->IsFit();
		if (bDeadRider && D.Duration > 0.81f)
		{
			D.From = Who->GetActorLocation() - FVector(0.f, 0.f, Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());   // (from where he is now)
			D.Start = Now;
			D.Duration = 0.8f;
			if (UNiagaraComponent* N = D.Thruster.Get())
			{
				PackOut(N);
			}
		}
		const float U = FMath::Clamp(float(Now - D.Start) / D.Duration, 0.f, 1.f);
		// Fast from height, then the packs fire and he comes in slow over the last metres.
		const float Ease = 1.f - FMath::Pow(1.f - U, 2.6f);
		FVector At = FMath::Lerp(D.From, D.Feet, Ease);
		At.Z = FMath::Lerp(D.From.Z, D.Feet.Z, 1.f - FMath::Pow(1.f - U, 3.2f));
		const float Half = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Ahead = (D.Feet - D.From).GetSafeNormal2D();
		Who->SetActorLocationAndRotation(At + FVector(0.f, 0.f, Half), FRotator(0.f, Ahead.IsNearlyZero() ? Who->GetActorRotation().Yaw : Ahead.Rotation().Yaw, 0.f),
			false, nullptr, ETeleportType::TeleportPhysics);
		if (UNiagaraComponent* N = D.Thruster.Get())
		{
			N->SetWorldScale3D(FVector((0.45f + 0.6f * U) * PackSize * PackFlameNear(this, N->GetComponentLocation())));   // (the burn grows as he brakes)
			// (Landing near the eye: out for the last three metres. Its fire spreads up to 14 m whatever its size: eight men
			// down behind him in the mission's first seconds, and the whole view was fire.)
			if (U > 0.45f && N->IsActive() && PackFlameNear(this, D.Feet) < 0.99f)
			{
				PackOut(N);
			}
		}
		if (U >= 1.f)
		{
			D.bLanded = true;
			if (UNiagaraComponent* N = D.Thruster.Get())
			{
				PackOut(N);
			}
			if (!bDeadRider)
			{
				Landed(Who, D.Feet);
			}
		}
	}
	Drops.RemoveAll([](const FDrop& D) { return D.bLanded; });
}

void AZSGameMode_War::Landed(ACharacter* Who, const FVector& Feet)
{
	const float Yaw = Who->GetActorRotation().Yaw;
	AZSRaidTruck::Unseat(Who, Feet, Yaw);
	if (UNiagaraSystem* FX = LoadFX(GLandingFX))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, Feet + FVector(0.f, 0.f, 10.f), FRotator(90.f, 0.f, 0.f), FVector(2.4f));
	}
	AudioGunshot(Feet, false, true, 1.6f);
	if (AZSRaidSoldier* S = Cast<AZSRaidSoldier>(Who))
	{
		S->SetRiding(false);
		if (S->Team == EZSRaidTeam::Hostile)
		{
			// Down and looking for the squad (or for the one he was sent for).
			if (AActor* After = S->GetPrize() ? S->GetPrize() : UGameplayStatics::GetPlayerPawn(this, 0))
			{
				S->AlertTo(After->GetActorLocation(), After);
			}
		}
	}
	else if (Who == UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		YouLandedAt = GetWorld()->GetTimeSeconds();
	}
}

/** The background load begun in InitGame (ZSWarPreload), finished now if it is not done yet: a mission begun at once (a
 *  test, the briefing skipped) waits for the rest on the frame the men are placed - a frame that already stalls for them -
 *  not at the first blood a second later, in the fight. After a briefing it is long done and costs nothing. (QA round 5.) */
static void FinishWarPreload(const TSharedPtr<FStreamableHandle>& Handle, const TCHAR* Where)
{
	if (Handle.IsValid() && Handle->IsLoadingInProgress())
	{
		const double Began = FPlatformTime::Seconds();
		Handle->WaitUntilComplete(5.f);
		UE_LOG(LogZS, Log, TEXT("War preload: not done at %s - waited %.0f ms for the rest."), Where, (FPlatformTime::Seconds() - Began) * 1000.0);
	}
}

void AZSGameMode_War::BeginInsertion()
{
	FinishWarPreload(PreloadHandle, TEXT("the drop"));
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const double Now = GetWorld()->GetTimeSeconds();
	IntroStage = 2;
	InsertionBeat = 0;
	DescentBeat = 0;
	YouLandedAt = -1.0;
	bInsertionSkipped = false;
	if (!GS || !Me || !PC)
	{
		return;
	}
	GS->Phase = EZSRaidPhase::Insertion;
	GS->InsertionTime = Now;
	GS->InsertionOutTime = -100.f;
	GS->WarJumpTime = Now;
	GS->bDismounted = false;
	UE_LOG(LogZS, Log, TEXT("War phase: the drop"));
	// The squad round him on the ground where they will land, then all four up into the sky above it.
	SpawnSquad();
	if (Kind != uint8(ZSWarCampaign::EKind::Defend))
	{
		SpawnGarrison();   // (not when defending the President: the town is ours, they come from the sky - a QA review, 20 Dec:
		                   // the drop spawned the whole garrison anyway, the wave cap was full and no drop ever came)
	}
	const FVector Feet = AZSRaidTerrain::OnGround(ZSWarLayout::DropZone, 0.f);
	StartDrop(Me, Feet, 0.6f, 5200.f, 7.5f);
	for (int32 i = 0; i < Squad.Num(); ++i)
	{
		if (AZSRaidSoldier* S = Squad[i])
		{
			const FVector At = SquadStartPlace(i);
			StartDrop(S, FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y)), 0.f + 0.45f * i, 5000.f + 250.f * i, 7.1f);
		}
	}
	// Watched from the ground: a man standing in the field the squad is coming down into, looking up.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector CamAt = Feet + FVector(1300.f, 1500.f, 170.f);
	DropCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamAt, (Feet + FVector(0.f, 0.f, 2500.f) - CamAt).Rotation(), Params);
	if (DropCam)
	{
		DropCam->GetCameraComponent()->SetConstraintAspectRatio(false);
		DropCam->GetCameraComponent()->SetFieldOfView(62.f);
		PC->SetViewTarget(DropCam);
	}
	Me->DisableInput(PC);
}

void AZSGameMode_War::SkipInsertion()
{
	if (IntroStage != 2 || bInsertionSkipped)
	{
		return;
	}
	bInsertionSkipped = true;
	// Everyone down at once.
	for (FDrop& D : Drops)
	{
		D.Start = GetWorld()->GetTimeSeconds() - D.Duration;
	}
	TickDrops();
}

bool AZSGameMode_War::TickIntro(float DeltaSeconds)
{
	if (IntroStage < 2)
	{
		return Super::TickIntro(DeltaSeconds);   // (the briefing, or straight to the mission)
	}
	if (IntroStage >= 3)
	{
		return false;
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC)
	{
		EndIntro();
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float T = Now - GS->InsertionTime;
	TickDrops();
	if (DescentBeat == 0 && T > 1.2f)
	{
		Radio(*GS->HQName, FString::Printf(TEXT("%s, %s. Packs hot. Smoke over the whole town, wind from the north-east. Ground in eight."), *GS->TeamName, *GS->HQName));
		DescentBeat = 1;
	}
	if (DropCam)
	{
		// The camera keeps him in the frame as he comes down, and drifts in toward the field.
		const FVector Him = Me->GetActorLocation();
		const FVector Want = (Him - DropCam->GetActorLocation()).Rotation().Vector();
		const FRotator Now3 = FMath::RInterpTo(DropCam->GetActorRotation(), Want.Rotation(), DeltaSeconds, 3.5f);
		DropCam->SetActorRotation(Now3);
		DropCam->SetActorLocation(DropCam->GetActorLocation() + (Him - DropCam->GetActorLocation()).GetSafeNormal2D() * 60.f * DeltaSeconds);
	}
	if (YouLandedAt > 0.0)
	{
		const double Since = Now - YouLandedAt;
		if (DescentBeat == 1)
		{
			DescentBeat = 2;
			GS->bDismounted = true;
			if (APlayerController* P = PC)
			{
				P->SetControlRotation(FRotator(0.f, 5.f, 0.f));   // (north, up the street to the gate)
			}
		}
		if (DescentBeat == 2 && Since > (bInsertionSkipped ? 0.05 : 0.9))
		{
			PC->SetViewTargetWithBlend(Me, bInsertionSkipped ? 0.f : 1.1f, VTBlend_EaseInOut, 2.f);
			if (bInsertionSkipped && PC->PlayerCameraManager)
			{
				PC->PlayerCameraManager->SetGameCameraCutThisFrame();
			}
			GS->InsertionOutTime = Now;
			DescentBeat = 3;
		}
		if (DescentBeat == 3 && Since > (bInsertionSkipped ? 0.2 : 2.3))
		{
			InsertionBeat = 5;   // (the raid's ending of the intro must not look for a truck to get out of)
			EndIntro();
			if (DropCam)
			{
				DropCam->Destroy();
				DropCam = nullptr;
			}
			return false;
		}
	}
	else if (T > 14.f)
	{
		// (Something went wrong with the drop: put him on the ground.)
		SkipInsertion();
	}
	return true;
}

// ---- The mission -------------------------------------------------------------------------------------------------

void AZSGameMode_War::StartMission()
{
	FinishWarPreload(PreloadHandle, TEXT("the start"));
	bMissionStarted = true;
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me)
	{
		return;
	}
	GS->MissionTime = 0.f;
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty")))
	{
		bMissionOff = true;
		GS->Objective = FText::GetEmpty();
		UE_LOG(LogZS, Log, TEXT("War: empty map (no garrison, no squad, no mission)."));
		return;
	}
#endif
	const bool bDefend = Kind == uint8(ZSWarCampaign::EKind::Defend);
	if (!bDefend)
	{
		SpawnGarrison();   // (defending the President, the town is ours: they come down on him from the sky)
	}
	SpawnSquad();
	if (bDefend)
	{
		SpawnPresident();
	}
	bSquadHeadingSet = false;
	for (AZSRaidSoldier* S : Squad)
	{
		if (S)
		{
			S->SetRiding(false);
		}
	}
	GS->SquadTotal = Squad.Num();
	SpawnAllies();   // (round 4: our infantry, fighting up the street beside you)
	if ((CVarWarTanks.GetValueOnGameThread() & 1) != 0)
	{
		// Ours: parked by the drop zone, it rolls up to the gate behind you and shells what it can see up the street.
		// (It stops on the right of the street, its left track 6 m off the middle: parked in the middle, 13 m short of the
		// gate, it stood square across the way in, and a whole-mission test walked into its side for minutes.)
		const FVector2D Start = ZSWarLayout::DropZone + FVector2D(1500.f, 1100.f);
		if (SpawnTank(false, Start, 8.f, bDefend ? TArray<FVector2D>{ FVector2D(ZSWarLayout::DropZone.X - 600.f, 900.f) } : TArray<FVector2D>{ FVector2D(-12500.f, 750.f), FVector2D(-11250.f, 780.f) }))
		{
			Radio(*GS->HQName, bDefend ? FString::Printf(TEXT("%s, our tank is with the President's car. It'll shell anything that comes down near him."), *GS->TeamName)
				: FString::Printf(TEXT("%s, you've got armour behind you. Our tank is coming up to the gate; it'll shell anything it can see up that street."), *GS->TeamName));
		}
	}
	DevFrames = 0;
	DevFrameTime = 0.0;
	DevWorstFrame = 0.f;
	UE_LOG(LogZS, Log, TEXT("War: the mission starts. %s is %d and you; %d of theirs in the old town."), *GS->TeamName, Squad.Num(), Garrison.Num());
	if (!bDefend)
	{
		// (28 December: one life and thirty to forty men between you and the pay. A grenade at your feet took 68 to nothing;
		// it is a bad fright now, and cover gives you your breath back sooner.)
		float N[6] = { 35.f, 10.f, 5.f, 14.f, 0.65f, 2.f };
		ZSWarNumbers(CVarWarHuntHealth.GetValueOnGameThread(), N, UE_ARRAY_COUNT(N));
		AimedShootersHere = FMath::Max(0, FMath::RoundToInt(N[5]));
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (UZSHealthComponent* Mine = PC ? UZSHealthComponent::FindOn(PC->GetPawn()) : nullptr)
		{
			static IConsoleVariable* Delay = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.RegenDelay"));
			static IConsoleVariable* Rate = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.RegenRate"));
			Mine->LastChanceFrom = FMath::Max(N[0], 0.f);
			Mine->LastChanceLeft = FMath::Max(N[1], 1.f);
			Mine->DamageShare = FMath::Clamp(N[4], 0.05f, 3.f);
			if (Delay && Delay->GetFloat() > 0.f) { Mine->RegenDelay *= FMath::Max(N[2], 0.f) / Delay->GetFloat(); }
			if (Rate && Rate->GetFloat() > 0.f) { Mine->RegenRate *= FMath::Max(N[3], 0.f) / Rate->GetFloat(); }
			UE_LOG(LogZS, Log, TEXT("War: the hunt - one hit from %.0f health or more leaves %.0f; healing after %.1f s, %.0f a second; %.2f of each hit."), Mine->LastChanceFrom, Mine->LastChanceLeft, Mine->RegenDelay, Mine->RegenRate, Mine->DamageShare);
		}
	}
	SetStage(bDefend ? 6 : 2);   // (28 Dec, the one loop: kills, their commander, his intel, out)
	// (What this mission had loaded, for the menu to read ahead of the next one.)
	if (UZSWarFilesSubsystem* Files = GetGameInstance() ? GetGameInstance()->GetSubsystem<UZSWarFilesSubsystem>() : nullptr) { Files->MissionStands(Kind); }
	// (The clean-up after the load now, behind the briefing: a minute into the fight it was a 64 ms frame.)
	if (GEngine) { GEngine->ForceGarbageCollection(true); }
}

FVector AZSGameMode_War::FlakPoint(int32 Index) const
{
	if (Town)
	{
		if (const AActor* F = Town->GetFlak(Index))
		{
			return F->GetActorLocation();
		}
	}
	const FVector2D At = Index == 0 ? ZSWarLayout::FlakA : ZSWarLayout::FlakB;
	return FVector(At, AZSRaidTerrain::HeightAt(At.X, At.Y));
}

void AZSGameMode_War::StartArmour()
{
	// The armour battle (tanks-r4, 20 Dec): ours through the gate to their posts up the street (more of ours rolling up behind
	// them), theirs onto the square and the north of the street; they duel, move post to post, and the lost are replaced from
	// each side's reserve (TickArmour).
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (bArmourBattle || !GS)
	{
		return;
	}
	bArmourBattle = true;
	const int32 Mask = CVarWarTanks.GetValueOnGameThread();
	const bool bAdvance = CVarWarTankAdvance.GetValueOnGameThread() != 0;
	ArmourReserve[0] = (Mask & 1) && bAdvance ? FMath::Clamp(CVarWarOurReserve.GetValueOnGameThread(), 0, 20) : 0;
	ArmourReserve[1] = (Mask & 2) ? FMath::Clamp(CVarWarTheirReserve.GetValueOnGameThread(), 0, 20) : 0;
	ArmourDueAt[0] = ArmourDueAt[1] = -1.0;
	int32 Ours = 0;
	for (AZSWarTank* T : Tanks)
	{
		if (T && T->IsAlive() && T->Team != EZSRaidTeam::Hostile && bAdvance)
		{
			T->Post = FreePost(false, nullptr);
			T->PostedAt = GetWorld()->GetTimeSeconds();
			if (T->Post >= 0)
			{
				T->SetRoute(ArmourRoute(false, FVector2D(T->GetActorLocation()), T->Post));
			}
			Radio(*T->GetTankName().ToString(), TEXT("Moving up through the gate. I'll take the street; keep your heads down when I fire."));
			++Ours;
		}
	}
	const int32 WantOurs = (Mask & 1) && bAdvance ? FMath::Clamp(CVarWarOurTanks.GetValueOnGameThread(), 0, 6) : 0;
	for (; Ours < WantOurs; ++Ours)
	{
		SendTank(false, true);
	}
	const int32 WantTheirs = (Mask & 2) ? FMath::Clamp(CVarWarTheirTanks.GetValueOnGameThread(), 0, 6) : 0;
	for (int32 i = 0; i < WantTheirs; ++i)
	{
		if (const AZSWarTank* T = SendTank(true, true); T && i == 0)
		{
			bEnemyArmour = true;
			Radio(*GS->HQName, FString::Printf(TEXT("Enemy armour! %s coming onto the square from the north. Rifle rounds only scratch them: hit the engine deck behind the turret, or get a grenade under one."),
				WantTheirs > 1 ? *FString::Printf(TEXT("%d %ss"), WantTheirs, T->IsTiger() ? TEXT("Tiger") : TEXT("Sherman")) : (T->IsTiger() ? TEXT("A Tiger") : TEXT("A Sherman"))));
		}
	}
	UE_LOG(LogZS, Log, TEXT("War armour: the battle starts - %d of ours, %d of theirs; reserves %d / %d."), Ours, WantTheirs, ArmourReserve[0], ArmourReserve[1]);
}

FString AZSGameMode_War::BossSpoken() const
{
	return Kind == uint8(ZSWarCampaign::EKind::Final) ? FString(TEXT("The Dread Commander")) : FString::Printf(TEXT("Colonel %s"), *BossSurname);
}

FString AZSGameMode_War::BossTitle() const
{
	return BossSpoken().ToUpper();
}

void AZSGameMode_War::SetStage(int32 NewStage)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || NewStage == Stage || IsMissionOver())   // (over is over: the last flak gun's blast can kill him, and the stage after it must not restart the mission)
	{
		return;
	}
	Stage = NewStage;
	LastProgress = GetWorld()->GetTimeSeconds();
	const FString HQ = GS->HQName, Team = GS->TeamName;
	switch (Stage)
	{
	case 0:
		GS->Phase = EZSRaidPhase::Approach;
		SetObjective(LOCTEXT("ObjCheckpoint", "Take the gate into the old town"), LOCTEXT("LblCheckpoint", "GATE"),
			AZSRaidTerrain::OnGround(ZSWarLayout::Checkpoint + FVector2D(-1500.f, 0.f), 180.f));
		Radio(*HQ, FString::Printf(TEXT("%s, %s. You're down. The gate first: clear it and the street into the old town is open."), *Team, *HQ));
		break;
	case 1:
		GS->Phase = EZSRaidPhase::Assault;
		GS->bWarCheckpointTaken = true;
		SetObjective(LOCTEXT("ObjFlak", "Destroy the flak guns: stand at each to set a charge"), LOCTEXT("LblFlak", "FLAK"), FlakPoint(0) + FVector(0.f, 0.f, 260.f));
		Radio(*HQ, TEXT("Gate's yours. Now the flak. Two guns on the market square, straight up the street. While they stand, nothing of ours can come down for you."));
		if (NextWave < 0.0)
		{
			NextWave = GetWorld()->GetTimeSeconds() + 40.0;
		}
		StartArmour();
		break;
	case 2:
		// 28 Dec (the owner: "you go in, you got to kill 30 to 40 units at random, then you kill the boss, grab your intel and get
		// out"): the hunt, from the moment his boots touch.
		GS->Phase = EZSRaidPhase::Assault;
		GS->bWarCheckpointTaken = true;
		SetObjective(FText::Format(LOCTEXT("ObjHunt", "Hunt them down: {0} of theirs, anywhere in the town"), FText::AsNumber(GS->WarQuota)), LOCTEXT("LblHunt", "ENEMY"), FVector::ZeroVector);
		Radio(*HQ, FString::Printf(TEXT("%s, %s. You're down. Put %d of them in the ground and %s will come out to see who's doing it. He carries the intel. Kill him, take it, get out."),
			*Team, *HQ, GS->WarQuota, *BossSpoken()));
		if (NextWave < 0.0)
		{
			NextWave = GetWorld()->GetTimeSeconds() + 35.0;
		}
		break;
	case 3:
		GS->Phase = EZSRaidPhase::Exfil;
		GS->WarExtractLeft = FMath::Max(5.f, CVarWarHold.GetValueOnGameThread());
		SetObjective(LOCTEXT("ObjHold", "Hold the landing zone until the ship is overhead"), LOCTEXT("LblLZ", "LANDING ZONE"),
			AZSRaidTerrain::OnGround(ZSWarLayout::LandingZone, 150.f));
		Radio(*HQ, FString::Printf(TEXT("That's what we came for, %s. Ship's coming down on the cathedral square, north end of the street. Get there, hold it, and you're rich."), *Team));
		SendWave(true);
		NextWave = GetWorld()->GetTimeSeconds() + 30.0;
		break;
	case 4:
		GS->WarExtractLeft = 0.f;
		SetObjective(LOCTEXT("ObjLift", "Lift out"), LOCTEXT("LblLift", "SHIP"), AZSRaidTerrain::OnGround(ZSWarLayout::LandingZone, 150.f));
		Radio(*HQ, TEXT("Ship's overhead. Packs on. Go, go, go."));
		StartLift();
		break;
	case 5:
		GS->Phase = EZSRaidPhase::Assault;
		SpawnLeader();
		SetObjective(FText::Format(LOCTEXT("ObjBoss", "Kill {0}"), FText::FromString(BossSpoken())), FText::FromString(BossTitle()),
			Leader ? Leader->GetActorLocation() + FVector(0.f, 0.f, 260.f) : FlakPoint(0));
		Radio(*HQ, FString::Printf(TEXT("That did it, %s. %s is out in the open - the big one in the black coat. Rounds turn on his plate: everything you've got, and stay out of reach of that blade."), *Team, *BossSpoken()));
		break;
	case 7:
		GS->Phase = EZSRaidPhase::Assault;
		SetObjective(LOCTEXT("ObjIntel", "Take the intel off his body"), LOCTEXT("LblIntel", "INTEL"),
			Intel ? Intel->GetActorLocation() + FVector(0.f, 0.f, 90.f) : AZSRaidTerrain::OnGround(ZSWarLayout::LandingZone, 90.f));
		break;
	case 6:
		GS->Phase = EZSRaidPhase::Assault;
		SetObjective(LOCTEXT("ObjDefend", "Keep the President alive until the Reich breaks"), LOCTEXT("LblPresident", "THE PRESIDENT"),
			President ? President->GetActorLocation() + FVector(0.f, 0.f, 230.f) : AZSRaidTerrain::OnGround(ZSWarLayout::DropZone, 200.f));
		Radio(*HQ, FString::Printf(TEXT("%s, %s. You're down beside the President's car. Their drops are on the way. Nobody gets near him."), *Team, *HQ));
		NextWave = GetWorld()->GetTimeSeconds() + 12.0;
		break;
	default:
		break;
	}
	UpdateChecklist();
	UE_LOG(LogZS, Log, TEXT("War stage %d (%.0f s in; %d of %d down; %d of %d orbs; %d drops left)."), Stage, GS->MissionTime, GS->WarKills, GS->WarQuota, GS->WarOrbs,
		GS->WarOrbsWanted, GS->WarReinforcements);
}

void AZSGameMode_War::UpdateChecklist()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	GS->WarFlakDown = int32(bFlakDown[0]) + int32(bFlakDown[1]);
	GS->WarChecklist.Reset();
	if (Kind == uint8(ZSWarCampaign::EKind::Defend))
	{
		const int32 Waves = FMath::Max(1, CVarWarDefendWaves.GetValueOnGameThread());
		GS->WarChecklist.Add({ TEXT("Keep the President alive"), IsMissionOver() && GS->Phase == EZSRaidPhase::Success });
		GS->WarChecklist.Add({ FString::Printf(TEXT("Their drops  %d / %d"), FMath::Min(DefendWavesSent, Waves), Waves), DefendWavesSent >= Waves });
		GS->WarChecklist.Add({ TEXT("Every last one of them down"), IsMissionOver() && GS->Phase == EZSRaidPhase::Success });
		return;
	}
	const bool bBossDown = Stage == 7 || Stage == 3 || Stage == 4;
	GS->WarChecklist.Add({ FString::Printf(TEXT("Put them down  %d / %d"), FMath::Min(GS->WarKills, GS->WarQuota), GS->WarQuota), GS->WarKills >= GS->WarQuota });
	GS->WarChecklist.Add({ FString::Printf(TEXT("Kill %s"), *BossSpoken()), bBossDown });
	GS->WarChecklist.Add({ TEXT("Take the intel"), bIntelTaken });
	GS->WarChecklist.Add({ TEXT("Get out"), Stage == 4 });
}

void AZSGameMode_War::TickFlak(float DeltaSeconds, const FVector& P, bool bAlive)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	GS->bWarSettingCharge = false;
	GS->ConfirmProgress = 0.f;
	GS->ProgressLabel.Empty();
	int32 Nearest = -1;
	float NearestD = 1.e12f;
	for (int32 i = 0; i < 2; ++i)
	{
		if (bFlakDown[i])
		{
			continue;
		}
		if (FlakFuseAt[i] > 0.0)
		{
			if (Now >= FlakFuseAt[i])
			{
				BlowFlak(i);
			}
			else if (bAlive && FVector::Dist(P, FlakPoint(i)) < 950.f)
			{
				// (Too close to it still: how long he has - in first person the charge is behind him as he runs.)
				GS->ProgressLabel = FString::Printf(TEXT("GET CLEAR  %d"), FMath::CeilToInt(FlakFuseAt[i] - Now));
				GS->ConfirmProgress = FMath::Clamp(float(FlakFuseAt[i] - Now) / 5.f, 0.01f, 1.f);
			}
			continue;
		}
		// Close enough to its frame to reach the breech (its box, not its middle: the big gun is eight metres long).
		const AActor* Gun = Town ? Town->GetFlak(i) : nullptr;
		float Reach;
		if (Gun)
		{
			FBox Box = Gun->GetComponentsBoundingBox();
			Box.Min.Z = Box.Max.Z = P.Z;
			Reach = FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(P));
		}
		else
		{
			Reach = FVector::Dist2D(P, FlakPoint(i)) - 200.f;
		}
		const float ToIt = FVector::Dist2D(P, FlakPoint(i));
		if (ToIt < NearestD)
		{
			NearestD = ToIt;
			Nearest = i;
		}
		const bool bThere = bAlive && Reach < 230.f;
		FlakHeld[i] = bThere ? FlakHeld[i] + DeltaSeconds : FMath::Max(0.f, FlakHeld[i] - DeltaSeconds * 2.f);
		if (bThere || FlakHeld[i] > 0.f)
		{
			GS->ConfirmProgress = FMath::Clamp(FlakHeld[i] / FMath::Max(0.5f, CVarWarFlakCharge.GetValueOnGameThread()), 0.f, 1.f);
			GS->bWarSettingCharge = bThere;
			GS->ProgressLabel = TEXT("SETTING THE CHARGE");
		}
		if (FlakHeld[i] >= CVarWarFlakCharge.GetValueOnGameThread())
		{
			FlakHeld[i] = 0.f;
			FlakFuseAt[i] = Now + 5.0;
			GS->ConfirmProgress = 0.f;
			GS->ProgressLabel.Empty();
			Radio(*GS->LeaderName, TEXT("Charge set! Five seconds - get clear!"));
			UE_LOG(LogZS, Log, TEXT("War: charge set on flak gun %d."), i);
		}
	}
	// The marker on the nearest gun still standing with no charge on it.
	if (Nearest >= 0)
	{
		GS->ObjectivePoint = FlakPoint(Nearest) + FVector(0.f, 0.f, 260.f);
		GS->bObjectivePoint = true;
	}
	else
	{
		GS->bObjectivePoint = false;   // (both charges set: get clear)
	}
	if (bFlakDown[0] && bFlakDown[1] && !IsMissionOver())
	{
		SetStage(2);
	}
}

void AZSGameMode_War::BlowFlak(int32 Index)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	bFlakDown[Index] = true;
	FlakFuseAt[Index] = 0.0;
	const FVector At = FlakPoint(Index);
	ZSBlast::Explode(this, At + FVector(0.f, 0.f, 120.f), ZSBlast::EKind::Heavy);
	if (UNiagaraSystem* FX = LoadFX(GWreckFireFX))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, At + FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator, FVector(1.4f));
	}
	AudioGunshot(At, false, false, 8.f);
	// The gun wrecked: knocked off its mount, tipped over and down.
	if (AActor* Gun = Town ? Town->GetFlak(Index) : nullptr)
	{
		Gun->SetActorLocationAndRotation(Gun->GetActorLocation() - FVector(0.f, 0.f, 35.f), Gun->GetActorRotation() + FRotator(-11.f, 14.f, 9.f));
	}
	DropLoot(At + FVector(450.f, 0.f, 0.f), 0.6f, 2);   // (the gun crew's kit: rare or better - after the gun is tipped, clear of its frame)
	// Whoever was standing by it.
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	GrenadeBlast(At, 950.f, PC, nullptr);
	if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		const float D = FVector::Dist(Me->GetActorLocation(), At);
		if (D < 700.f)
		{
			UGameplayStatics::ApplyDamage(Me, 140.f * (1.f - D / 700.f), nullptr, nullptr, UDamageType::StaticClass());
		}
	}
	UpdateChecklist();
	UE_LOG(LogZS, Log, TEXT("War: flak gun %d destroyed (%d of 2)."), Index, GS ? GS->WarFlakDown : -1);
	if (GS && GS->WarFlakDown < 2)
	{
		Radio(*GS->HQName, TEXT("Good kill on the flak. One more."));
	}
}

bool AZSGameMode_War::NearestOrb(const FVector& From, FVector& Out) const
{
	float Best = 1.e12f;
	for (const AZSWarOrb* O : Orbs)
	{
		if (IsValid(O) && !O->IsTaken())
		{
			const float D = FVector::DistSquared(From, O->GetActorLocation());
			if (D < Best) { Best = D; Out = O->GetActorLocation(); }
		}
	}
	return Best < 1.e12f;
}

bool AZSGameMode_War::NearestEnemy(const FVector& From, FVector& Out) const
{
	float Best = 1.e12f;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && !S->IsRiding())
		{
			const float D = FVector::DistSquared(From, S->GetActorLocation());
			if (D < Best) { Best = D; Out = S->GetActorLocation(); }
		}
	}
	return Best < 1.e12f;
}

bool AZSGameMode_War::NearestEnemyForBot(const FVector& From, FVector& Out) const
{
	// (A whole-mission test stood for minutes 3 m from a soldier it could neither see nor walk to, 13 short of the quota.)
	const double Now = GetWorld()->GetTimeSeconds();
	BotGoalSkip.RemoveAll([Now](const TPair<TWeakObjectPtr<const AZSRaidSoldier>, double>& E) { return !E.Key.IsValid() || Now >= E.Value; });
	float Best = 1.e12f;
	const AZSRaidSoldier* Pick = nullptr;
	for (const AZSRaidSoldier* S : Soldiers)
	{
		if (!S || S->Team != EZSRaidTeam::Hostile || !S->IsFit() || S->IsRiding()
			|| BotGoalSkip.ContainsByPredicate([S](const TPair<TWeakObjectPtr<const AZSRaidSoldier>, double>& E) { return E.Key.Get() == S; }))
		{
			continue;
		}
		if (const float D = FVector::DistSquared(From, S->GetActorLocation()); D < Best) { Best = D; Pick = S; }
	}
	if (!Pick)
	{
		return NearestEnemy(From, Out);
	}
	Out = Pick->GetActorLocation();
	if (Pick != BotGoalSoldier.Get())
	{
		BotGoalSoldier = Pick;
		BotGoalNearSince = -1.0;
		BotGoalBest = 1.e12f;
		BotGoalBestSince = -1.0;
	}
	// (Or within 15 m and no nearer for 12 s: a whole-mission test stood a minute and more 6 m from a soldier behind a
	// crate stack, its path ending where it stood - just past the 5 m below, and never "stuck", as it had no step to take.)
	const float Gap = FVector::Dist2D(From, Out);
	if (Gap < BotGoalBest - 100.f || Gap >= 1500.f)
	{
		BotGoalBest = Gap;
		BotGoalBestSince = Gap < 1500.f ? Now : -1.0;
	}
	else if (BotGoalBestSince >= 0.0 && Now - BotGoalBestSince > 12.0)
	{
		BotGoalSkip.Emplace(Pick, Now + 60.0);
		BotGoalNearSince = -1.0;
		BotGoalBest = 1.e12f;
		BotGoalBestSince = -1.0;
		UE_LOG(LogZS, Log, TEXT("Raid bot: no nearer the soldier at %s in 12 s (%.0f m off); leaving him for a minute."), *Out.ToCompactString(), Gap / 100.f);
		return true;
	}
	if (Gap < 500.f)
	{
		if (BotGoalNearSince < 0.0)
		{
			BotGoalNearSince = Now;
		}
		else if (Now - BotGoalNearSince > 8.0)
		{
			BotGoalSkip.Emplace(Pick, Now + 60.0);
			BotGoalNearSince = -1.0;
			UE_LOG(LogZS, Log, TEXT("Raid bot: cannot get at the soldier at %s (%.0f m above the bot); leaving him for a minute."), *Out.ToCompactString(), (Out.Z - From.Z) / 100.f);
		}
	}
	else
	{
		BotGoalNearSince = -1.0;
	}
	return true;
}

void AZSGameMode_War::TickMission(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		if (FVector::DistSquared2D(Pawn->GetActorLocation(), CampAnchor) > FMath::Square(300.f))
		{
			CampAnchor = Pawn->GetActorLocation();
			CampSince = GetWorld()->GetTimeSeconds();
		}
	}
	if (CheckpointDueUntil > 0.f)
	{
		if (GetWorld()->GetTimeSeconds() > CheckpointDueUntil) { CheckpointDueUntil = -1.f; } else { TakeCheckpoint(); }
	}
	if (bMissionStarted)
	{
		TickDrops();   // (the other side's reinforcements coming down)
		TickArmour();   // (the tanks' battle: replacements, moving posts - tanks-r4)
		TickAllies();   // (round 4: our infantry's markers moved up with the fight; lost sections replaced)
	}
	if (IsMissionOver())
	{
		ApplyWarResult();
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PC);
		if (PC && !(ZPC && ZPC->IsMenuOpen()) && (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)))
		{
			LeaveEndScreen(true);
		}
		return;
	}
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me)
	{
		if (GetWorld()->GetTimeSeconds() > 2.f)
		{
			GS->bIntroPending = false;
		}
		return;
	}
	// His level, stats and guns on him (from the drop on: the gun's finish shows on the way down).
	TuneHero(Me);
	if (!bMissionStarted)
	{
		if (!TickIntro(DeltaSeconds) && GetWorld()->GetTimeSeconds() > 0.4f)
		{
			StartMission();
		}
		return;
	}
	if (bMissionOff)
	{
		return;
	}
	const FVector P = Me->GetActorLocation();
	const bool bAlive = Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead();
	if (bAlive && P.Z < AZSRaidTerrain::HeightAt(P.X, P.Y) - 3000.f)
	{
		Me->GetHealthComponent()->Kill(nullptr, nullptr);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	// The alarm goes round: every one of theirs stands to.
	if (bAlarm && !bAlarmPassed && Now - AlarmTime > AlarmDelay)
	{
		bAlarmPassed = true;
		GS->bAlarm = true;
		GS->AlarmTime = Now;
		if (GS->Tally.AlarmAt < 0.f) { GS->Tally.AlarmAt = GS->MissionTime; }
		for (AZSRaidSoldier* S : Soldiers)
		{
			if (S && S->Team == EZSRaidTeam::Hostile)
			{
				S->StandTo(AlarmWhere, true);
			}
		}
		Radio(SquadVoice(), TEXT("They know we're here. The whole street is waking up."));
		if (NextWave < 0.0)
		{
			NextWave = Now + 45.0;
		}
	}
	int32 Up = 0;
	for (const AZSRaidSoldier* S : Squad)
	{
		Up += IsValid(S) && S->IsFit() ? 1 : 0;
	}
	GS->SquadUp = Up;
	GS->GuardsDown = GS->WarKills;
	GS->GuardsTotal = GS->WarQuota;
	// The campaign's bars: the Dread Commander's plate, the President's life.
	// (Gone with him: dead, his empty bar stayed up over the run for the ship.)
	const bool bLeaderUp = Leader && Leader->GetHealthFraction() > 0.f;
	GS->WarBossHealth = bLeaderUp ? Leader->GetHealthFraction() : -1.f;
	GS->WarBossName = bLeaderUp ? BossTitle() : FString();
	if (President)
	{
		const UZSHealthComponent* PH = President->FindComponentByClass<UZSHealthComponent>();
		GS->WarVipHealth = PH && PH->MaxHealth > 0.f ? FMath::Clamp(PH->GetHealth() / PH->MaxHealth, 0.f, 1.f) : 0.f;
		PresidentLow = FMath::Min(PresidentLow, GS->WarVipHealth);
		GS->WarVipName = President->IsFit() ? TEXT("PRESIDENT WHITCOMB") : TEXT("PRESIDENT WHITCOMB  -  DOWN");
	}

	switch (Stage)
	{
	case 0:
	{
		// Taken when he is at it and nobody of theirs is still standing round it. (Twenty-six metres: the two
		// pillboxes thirty metres off either flank, out of sight of the gate, held it untaken for ever.)
		const FVector Post = AZSRaidTerrain::OnGround(ZSWarLayout::Checkpoint, 0.f);
		int32 Left = 0;
		const AZSRaidSoldier* Straggler = nullptr;
		float StragglerD = 1.e9f;
		for (const AZSRaidSoldier* S : Soldiers)
		{
			if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::Dist2D(S->GetActorLocation(), Post) < GateClearRadius)
			{
				++Left;
				if (const float D = FVector::Dist(S->GetActorLocation(), P); D < StragglerD) { StragglerD = D; Straggler = S; }
			}
		}
		const float ToIt = FVector::Dist2D(P, Post);
		if (bAlive && ((ToIt < 1800.f && Left == 0) || (ToIt < 700.f && Left <= 1)))
		{
			SetStage(1);
		}
		else if (bAlive && ToIt < 2200.f && Straggler && Now - LastGateCall > 20.0)
		{
			// At the gate and it is not his yet: the squad says where the last of them are.
			LastGateCall = Now;
			Callout(NearestOfSquad(P), Left == 1 ? FString::Printf(TEXT("One more holding the gate - %s."), *DescribeBearing(Straggler->GetActorLocation()))
				: FString::Printf(TEXT("%d still holding the gate. Nearest - %s."), Left, *DescribeBearing(Straggler->GetActorLocation())), 2);
		}
		break;
	}
	case 1:
		TickFlak(DeltaSeconds, P, bAlive);
		break;
	case 2:
	{
		// The hunt. The marker: the nearest of theirs, while he is far off (close, it is his own eyes).
		FVector At;
		if (NearestEnemy(P, At))
		{
			GS->ObjectivePoint = At + FVector(0.f, 0.f, 150.f);
			GS->bObjectivePoint = FVector::Dist(P, At) > 2500.f;
		}
		else
		{
			GS->bObjectivePoint = false;
		}
		// (The tanks join in once the squad is up at the gate, or a quarter of the way through.)
		if (!bArmourBattle && (P.X > ZSWarLayout::Checkpoint.X - 1500.f || GS->WarKills * 4 >= GS->WarQuota))
		{
			StartArmour();
		}
		// (Few of them left standing: the next drop comes now, so there is always somebody to hunt.)
		if (NextWave - Now > 8.0 && CountFit(EZSRaidTeam::Hostile) < 10)
		{
			NextWave = Now + 8.0;
		}
		if (GS->WarKills >= GS->WarQuota && GS->WarOrbs >= GS->WarOrbsWanted)
		{
			SetStage(5);
		}
		break;
	}
	case 3:
	{
		// Held while he is in the meadow; the clock stops if he leaves it.
		const float ToLZ = FVector::Dist2D(P, FVector(ZSWarLayout::LandingZone, 0.f));
		if (bAlive && ToLZ < 2200.f)
		{
			GS->WarExtractLeft = FMath::Max(0.f, GS->WarExtractLeft - DeltaSeconds);
			GS->ProgressLabel = FString::Printf(TEXT("SHIP OVERHEAD IN %d"), FMath::CeilToInt(GS->WarExtractLeft));
			GS->ConfirmProgress = 1.f - GS->WarExtractLeft / FMath::Max(5.f, CVarWarHold.GetValueOnGameThread());
			GS->bObjectivePoint = ToLZ > 900.f;
		}
		else
		{
			GS->ProgressLabel.Empty();
			GS->ConfirmProgress = 0.f;
			GS->bObjectivePoint = true;
		}
		if (GS->WarExtractLeft <= 0.f)
		{
			GS->ProgressLabel.Empty();
			GS->ConfirmProgress = 0.f;
			SetStage(4);
		}
		break;
	}
	case 4:
	{
		// Up and away: everyone near the meadow rises on his pack; then the debrief.
		const float T = Now - LiftStart;
		for (AZSRaidSoldier* S : Squad)
		{
			if (IsValid(S) && S->IsRiding())
			{
				S->SetActorLocation(S->GetActorLocation() + FVector(0.f, 0.f, (300.f + 900.f * T) * DeltaSeconds), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		if (Me->GetCharacterMovement()->MovementMode == MOVE_None)
		{
			Me->SetActorLocation(P + FVector(0.f, 0.f, (300.f + 900.f * T) * DeltaSeconds), false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (T > 4.5f)
		{
			Finish(true, Kind == uint8(ZSWarCampaign::EKind::Final)
				? LOCTEXT("WonFinal", "Konrad Vael, the Dread Commander, is dead in the ruins of Berlin, and his plans are ours. The war is won.")
				: FText::Format(LOCTEXT("WonReason2", "{0} is dead, his intel is yours, and {1} is out."), FText::FromString(BossSpoken()), FText::FromString(GS->TeamName)));
		}
		break;
	}
	case 5:
	{
		// The Dread Commander: the marker on him while he is far off; his bar on the HUD.
		if (Leader && Leader->IsAlive())
		{
			GS->ObjectivePoint = Leader->GetActorLocation() + FVector(0.f, 0.f, 260.f);
			GS->bObjectivePoint = FVector::Dist(P, Leader->GetActorLocation()) > 2200.f;
			if (!bCalledLeaderHalf && Leader->GetHealthFraction() < 0.5f)
			{
				bCalledLeaderHalf = true;
				Radio(*GS->HQName, TEXT("He's hurt! Half his plate is gone. Keep at him!"));
			}
		}
		else if (!Leader)
		{
			SpawnLeader();
		}
		// (The town still sends its men down on you while he walks.)
		if (Now >= NextWave && NextWave > 0.0)
		{
			SendWave(false);
			NextWave = Now + FMath::Max(20.f, CVarWarWaveEvery.GetValueOnGameThread());
		}
		break;
	}
	case 7:
	{
		// His intel, where he fell: only the hero picks it up.
		if (!IsValid(Intel) && !bIntelTaken)
		{
			DropIntel(Leader ? Leader->GetActorLocation() : P);
		}
		if (IsValid(Intel))
		{
			GS->ObjectivePoint = Intel->GetActorLocation() + FVector(0.f, 0.f, 90.f);
			GS->bObjectivePoint = true;
		}
		break;
	}
	case 6:
	{
		// Defending the President: drops sent at him every half minute or so; when the last has come down and every one
		// of them is down, the Reich has broken. Down for twenty seconds with nobody at him, or dead: lost.
		if (!President || President->GetState() == EZSRaidState::Dead)
		{
			Finish(false, FText::Format(LOCTEXT("LostPresident", "{0} is dead. The war is lost."), FText::FromString(ZSWarCampaign::PresidentName())));
			break;
		}
		if (!President->IsFit())
		{
			if (PresidentDownAt < 0.0)
			{
				PresidentDownAt = Now;
				Radio(*GS->HQName, TEXT("The President is down! Get to him, get him up!"));
			}
			else if (Now - PresidentDownAt > 20.0)
			{
				Finish(false, FText::Format(LOCTEXT("LostPresident2", "Nobody reached {0} in time. The war is lost."), FText::FromString(ZSWarCampaign::PresidentName())));
				break;
			}
		}
		else
		{
			PresidentDownAt = -1.0;
		}
		GS->ObjectivePoint = President->GetActorLocation() + FVector(0.f, 0.f, 230.f);
		GS->bObjectivePoint = FVector::Dist(P, President->GetActorLocation()) > 1800.f || !President->IsFit();
		const int32 Waves = FMath::Max(1, CVarWarDefendWaves.GetValueOnGameThread());
		if (DefendSecondMen > 0 && Now >= DefendSecondAt)
		{
			const int32 Men = DefendSecondMen;
			DefendSecondMen = 0;
			DropAtPresident(DefendSecondBearing, Men, true);
		}
		if (DefendWavesSent < Waves && Now >= NextWave && CountFit(EZSRaidTeam::Hostile) >= CVarWarWaveCap.GetValueOnGameThread())
		{
			NextWave = Now + 6.0;   // (the field is full of them already)
		}
		else if (DefendWavesSent < Waves && Now >= NextWave)
		{
			SendWave(false);
			NextWave = Now + FMath::Max(10.f, CVarWarDefendEvery.GetValueOnGameThread());
			const bool bArmourUp = Tanks.ContainsByPredicate([](const AZSWarTank* T) { return T && T->IsAlive() && T->IsTiger(); });
			if ((DefendWavesSent == 3 || (DefendWavesSent == 5 && !bArmourUp)) && (CVarWarTanks.GetValueOnGameThread() & 2) != 0)
			{
				// Their armour, out through the gate and down the road at him (the second one past the first one's wreck).
				const float Lane = DefendWavesSent == 3 ? 0.f : -700.f;
				if (const AZSWarTank* T = SpawnTank(true, FVector2D(ZSWarLayout::Checkpoint.X + 600.f, 150.f), 180.f,
					{ FVector2D(ZSWarLayout::Checkpoint.X - 2500.f, 250.f + Lane), FVector2D(ZSWarLayout::DropZone.X + 3500.f, Lane) }))
				{
					Radio(*GS->HQName, FString::Printf(TEXT("Enemy armour coming out of the gate! A %s, heading for the President. Hit it in the engine deck!"), T->IsTiger() ? TEXT("Tiger") : TEXT("Sherman")));
				}
			}
		}
		// (Round 6, main: in one whole Paris test the last man of 25 stood out of everyone's sight for eighteen minutes, and
		// "every last one of them down" never came. With only the last few left and nobody falling: the squad says where the
		// nearest is and the marker goes on him; and if they still hang back, they have broken.)
		const bool bAllSent = DefendWavesSent >= Waves && DefendSecondMen == 0 && !Drops.ContainsByPredicate([](const FDrop& D) { return !D.bLanded; });
		const int32 Left = CountFit(EZSRaidTeam::Hostile);
		bool bBroke = false;
		GS->ObjectiveLabel = LOCTEXT("LblPresident", "THE PRESIDENT");
		if (bAllSent && Left > 0 && Left <= FMath::Max(1, CVarWarDefendBreakLeft.GetValueOnGameThread()))
		{
			if (DefendStragglersSince < 0.0 || Left != DefendStragglersLeft)
			{
				DefendStragglersSince = Now;
				DefendStragglersLeft = Left;
			}
			const float BreakAfter = CVarWarDefendBreakAfter.GetValueOnGameThread();
			const double Hanging = Now - DefendStragglersSince;
			FVector At;
			if (Hanging > (BreakAfter > 0.f ? BreakAfter * 0.25f : 30.f) && President->IsFit() && NearestEnemy(P, At))
			{
				GS->ObjectivePoint = At + FVector(0.f, 0.f, 150.f);
				GS->ObjectiveLabel = LOCTEXT("LblLastOfThem", "THE LAST OF THEM");
				GS->bObjectivePoint = true;
				if (Now - LastStragglerCall > 30.0)
				{
					LastStragglerCall = Now;
					for (const AZSRaidSoldier* S : Soldiers)
					{
						if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit())
						{
							UE_LOG(LogZS, Log, TEXT("War: one of the last %d: %s, state %d, %s, %.0f m from the President, %.0f m from you, feet %.0f above the ground, speed %.0f, %d rounds, at %s"), Left,
								*S->CallSign.ToString(), int32(S->GetState()), S->SeesTarget() ? TEXT("sees somebody") : TEXT("sees nobody"),
								FVector::Dist2D(S->GetActorLocation(), President->GetActorLocation()) / 100.f, FVector::Dist2D(S->GetActorLocation(), P) / 100.f,
								S->GetFeetLocation().Z - AZSRaidTerrain::HeightAt(S->GetActorLocation().X, S->GetActorLocation().Y), S->GetVelocity().Size2D(), S->GetShotsFired(),
								*S->GetActorLocation().ToCompactString());
						}
					}
					Callout(NearestOfSquad(P), Left == 1 ? FString::Printf(TEXT("One more of them out there - %s."), *DescribeBearing(At))
						: FString::Printf(TEXT("%d of them still out there. Nearest - %s."), Left, *DescribeBearing(At)), 2);
				}
			}
			bBroke = BreakAfter > 0.f && Hanging > BreakAfter;
			if (bBroke)
			{
				UE_LOG(LogZS, Log, TEXT("War: the last %d of them broke and ran, %.0f s after the last one fell."), Left, Hanging);
			}
		}
		else
		{
			DefendStragglersSince = -1.0;
		}
		if (bAllSent && (Left == 0 || bBroke))
		{
			Finish(true, FText::Format(LOCTEXT("WonDefend", "The Reich broke at Paris. {0} is alive."), FText::FromString(ZSWarCampaign::PresidentName())));
		}
		break;
	}
	default:
		break;
	}
	UpdateChecklist();
	// No headway for a while and nowhere near it: the squad says where the objective is.
	if (bAlive && GS->bObjectivePoint && Stage != 4 && Stage != 6 && Now - LastNudge > (Nudges == 0 ? 45.0 : 60.0) && FVector::Dist(P, GS->ObjectivePoint) > 2500.f)
	{
		LastNudge = Now;
		++Nudges;
		Callout(NearestOfSquad(P), FString::Printf(TEXT("%s - %s."), *Spoken(GS->ObjectiveLabel.ToString()), *DescribeBearing(GS->ObjectivePoint)), 2);
	}
}

void AZSGameMode_War::StartLift()
{
	LiftStart = GetWorld()->GetTimeSeconds();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	const FPackFX Pack = PackFX();
	UNiagaraSystem* FX = LoadFX(*Pack.Path);
	auto Lift = [&](ACharacter* Who)
	{
		Who->GetCharacterMovement()->StopMovementImmediately();
		Who->GetCharacterMovement()->DisableMovement();
		Who->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (FX)
		{
			if (UNiagaraComponent* N = UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Who->GetRootComponent(), NAME_None, FVector(-16.f, 0.f, Pack.Up), FRotator(Pack.Tip, 0.f, 0.f),
				EAttachLocation::KeepRelativeOffset, false))
			{
				N->SetOwnerNoSee(Who == Me);   // (in first person his own pack's flame stood in front of his eye)
				N->SetWorldScale3D(FVector(Pack.Size * PackFlameNear(this, N->GetComponentLocation())));
				Thrusters.Add(N);
			}
		}
	};
	if (Me && Me->GetHealthComponent() && !Me->GetHealthComponent()->IsDead())
	{
		Lift(Me);
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			Me->DisableInput(PC);
		}
	}
	for (AZSRaidSoldier* S : Squad)
	{
		if (IsValid(S) && S->IsFit() && FVector::Dist2D(S->GetActorLocation(), FVector(ZSWarLayout::LandingZone, 0.f)) < 6000.f)
		{
			S->SetRiding(true);
			Lift(S);
		}
	}
}

void AZSGameMode_War::TickGarrison(float DeltaSeconds)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!GS || !Me || !bMissionStarted || bMissionOff || IsMissionOver())
	{
		return;
	}
	GS->AlarmStage = bAlarmPassed ? 3 : (bAlarm ? 2 : 0);
	const double Now = GetWorld()->GetTimeSeconds();
	// The other side's reinforcements, every minute or so once the fight is on (none while he lifts out).
	if (((Stage >= 1 && Stage < 4) || Stage == 7) && NextWave > 0.0 && Now >= NextWave)
	{
		SendWave(Stage == 3);
		const float Every = FMath::Max(20.f, Stage == 2 ? CVarWarHuntEvery.GetValueOnGameThread() : CVarWarWaveEvery.GetValueOnGameThread());
		NextWave = Now + FMath::FRandRange(Every * 0.8f, Every * 1.2f);
	}
}

// ---- Going down, and the end -------------------------------------------------------------------------------------

bool AZSGameMode_War::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	if (bMissionOff)
	{
		return false;
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver())
	{
		return true;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Stage == 4)
	{
		return true;   // (on his way up: he made it)
	}
	if (GS->WarReinforcements > 0)
	{
		// (Tests only since 20 December - zs.War.Reinforcements raised.) The next man comes down beside the squad a few
		// seconds later.
		--GS->WarReinforcements;
		++GS->WarReinforcementsUsed;
		++GS->Retries;
		GS->RetryDeathTime = Now;
		GS->WarRedeployTime = Now;
		Radio(SquadVoice(), FString::Printf(TEXT("%s, %s. %s is down. Send the next man."), *GS->HQName, *GS->TeamName, *Spoken(GS->LeaderName)));
		GetWorldTimerManager().SetTimer(RedeployTimer, this, &AZSGameMode_War::Redeploy, AZSGameState_Raid::RetryAt, false);
		UE_LOG(LogZS, Log, TEXT("War: you are down; %d reinforcements left. Redeploying in %.1f s."), GS->WarReinforcements, AZSGameState_Raid::RetryAt);
		return true;
	}
	// One life: he is down, and so is the mission (the death camera, then the debrief, as any mission lost).
	bYouWentDown = true;
	Radio(SquadVoice(), FString::Printf(TEXT("%s, %s. %s is down. We're pulling out."), *GS->HQName, *GS->TeamName, *Spoken(GS->LeaderName)));
	Finish(false, GS->WarReinforcementsUsed > 0
		? FText::Format(LOCTEXT("FailDead", "{0} is down and there is nobody left to send."), FText::FromString(GS->LeaderName))
		: FText::Format(LOCTEXT("FailOneLife", "{0} is down. One life, and it is spent: the mission is lost."), FText::FromString(GS->LeaderName)));
	GS->DeathCamTime = Now;
	GS->EndTime = Now + 2.8f;
	UE_LOG(LogZS, Log, TEXT("War: you are down (one life): the mission is lost."));
	return true;
}

void AZSGameMode_War::Redeploy()
{
	// (Going down loses what he carried, reinforcements or not - "go down and it is lost".)
	if (CarriedLoot.Num() > 0)
	{
		UE_LOG(LogZS, Log, TEXT("Loot: %d pieces (%s) lost with the man who went down."), CarriedLoot.Num(), *ZSWarMarket::Money(GetCarriedValue()));
		CarriedLoot.Reset();
	}
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !Me || !PC || IsMissionOver())
	{
		return;
	}
	// Beside the squad, on the side away from the fight; with nobody left of the squad, at the last checkpoint.
	FVector Feet = bHasCheckpoint ? CheckpointFeet : AZSRaidTerrain::OnGround(ZSWarLayout::DropZone, 0.f);
	FRotator View = bHasCheckpoint ? CheckpointView : FRotator(0.f, 5.f, 0.f);
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	for (const AZSRaidSoldier* S : Squad)
	{
		if (IsValid(S) && S->IsFit())
		{
			FVector Enemy;
			const FVector At = S->GetActorLocation();
			const FVector Away = NearestEnemy(At, Enemy) ? (At - Enemy).GetSafeNormal2D() : -S->GetActorForwardVector();
			FNavLocation On;
			const FVector Want = At + Away * 300.f;
			if (Nav && Nav->ProjectPointToNavigation(Want, On, FVector(250.f, 250.f, 200.f)))
			{
				Feet = On.Location;
				View = FRotator(0.f, (-Away).Rotation().Yaw, 0.f);
				break;
			}
		}
	}
	Me->RaidRevive(Feet, View, 3.f);
	GS->RadioLine.Empty();
	GS->DeathCamTime = -100.f;
	GS->WarRedeployTime = -100.f;
	if (UNiagaraSystem* FX = LoadFX(GLandingFX))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, Feet + FVector(0.f, 0.f, 10.f), FRotator(90.f, 0.f, 0.f), FVector(2.4f));
	}
	AudioGunshot(Feet, false, true, 1.6f);
	UE_LOG(LogZS, Log, TEXT("War: redeployed at %s (%d left)."), *Feet.ToCompactString(), GS->WarReinforcements);
}

void AZSGameMode_War::Finish(bool bWon, const FText& Reason)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver())
	{
		return;
	}
	GS->EndReason = Reason;
	SetPhase(bWon ? EZSRaidPhase::Success : EZSRaidPhase::Failed);
	ApplyWarResult();
	// (Hands off: the President's missions end with him still standing in the street - he could walk, shoot and be killed under
	// the debrief. The trigger and the aim come up with it. QA, 20 Dec.)
	if (APlayerController* EndPC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* EndPawn = EndPC->GetPawn())
		{
			EndPawn->DisableInput(EndPC);
		}
	}
	// (What still lies about is nobody's now: the pillars go out with the mission.)
	for (const TObjectPtr<AZSWarLoot>& L : LootOnGround)
	{
		if (IsValid(L))
		{
			L->Destroy();
		}
	}
	LootOnGround.Reset();
}

void AZSGameMode_War::ApplyWarResult()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	// (Over, or walked away from - EndPlay applies that as a loss with the mission still under way.)
	if (bResultApplied || !GS || (!IsMissionOver() && !bAbandoned) || bMissionOff)
	{
		return;
	}
	bResultApplied = true;
	UpdateChecklist();   // (the jobs as they stand now: "keep the President alive" is only done once it is over. QA, 20 Dec.)
	ZSWar::FResult R;
	R.Territory = Territory;
	R.bWon = !bAbandoned && GS->Phase == EZSRaidPhase::Success;
	R.bAbandoned = bAbandoned;
	R.Kills = GS->WarKills;
	R.Orbs = GS->WarOrbs;
	R.Lost = LostPlaces;
	R.YourKills = YourKills;
	R.GunKills = GunKills;
	for (const TPair<FString, bool>& Line : GS->WarChecklist)
	{
		R.Objectives += Line.Value ? 1 : 0;   // (the jobs done: the gate, the flak, the quota, the orbs, the landing zone)
	}
	if (const FZSWarState* War = ZSWar::State(this); War && War->Side == static_cast<uint8>(Side))
	{
		R.Carried = ZSWarGear::CarriedGun(*War);
	}
	// The market (20 Dec, evening): got out, the loot he carried is his (the stash) and the contract pays; went down or walked
	// away, it is all lost with him. Put on the profile before ApplyResult, which saves it (never in a test launch).
	int32 Pay = 0;
	bool bBanked = false;
	const int32 LootValue = GetCarriedValue();
	if (FZSWarState* War = ZSWar::State(this); War && War->Side == static_cast<uint8>(Side))
	{
		if (R.bWon)
		{
			const ZSWarMarket::FReward Reward = ZSWarMarket::MissionReward(R.YourKills, GS->WarKills, R.Orbs, bIntelTaken, Kind);
			Pay = Reward.Total();
			PayParts = Reward.Text();
			War->Credits += Pay;
			War->CreditsEarned += Pay;
			War->Stash.Append(CarriedLoot);
			War->LootBanked += LootValue;
			bBanked = true;
		}
	}
	LootLine = CarriedLoot.Num() == 0 ? FString(TEXT("NONE CARRIED"))
		: bBanked ? FString::Printf(TEXT("%d %s  %s  BANKED"), CarriedLoot.Num(), CarriedLoot.Num() == 1 ? TEXT("PIECE") : TEXT("PIECES"), *ZSWarMarket::Money(LootValue))
		: FString::Printf(TEXT("%d %s  %s  LOST WITH YOU"), CarriedLoot.Num(), CarriedLoot.Num() == 1 ? TEXT("PIECE") : TEXT("PIECES"), *ZSWarMarket::Money(LootValue));   // (not "1 PIECES"; QA round 5)
	const FZSWarState* WarAfter = ZSWar::State(this);
	PayLine = R.bWon ? FString::Printf(TEXT("%s   CREDITS %s"), *ZSWarMarket::Money(Pay), *ZSWarMarket::Money(WarAfter ? WarAfter->Credits : 0)) : FString(TEXT("NOTHING: YOU DID NOT GET OUT"));
	UE_LOG(LogZS, Log, TEXT("Market: the mission %s - pay %s (%s); loot: %s."), R.bWon ? TEXT("won") : TEXT("lost"), *ZSWarMarket::Money(Pay), *PayParts, *LootLine);
	ZSWar::ApplyResult(this, R);
	R.Credits = Pay;
	LastResult = R;
	// (Whoever held it going in: a contract won in Normandy, held by the United States, read "THE REICH IN NORMANDY:
	// 100% > 100%".)
	const FString Holder = ZSWar::SideName(R.bTheirs ? ZSWar::Enemy(Side) : Side);
	// (Your own ground: the front does not move, and "100% > 100%" said nothing.)
	GS->WarOutcome = R.bTaken
		? FString::Printf(TEXT("%s IS TAKEN. IT FLIES YOUR COLOURS NOW."), *GS->WarTerritoryName.ToUpper())
		: !R.bTheirs
		? FString::Printf(TEXT("%s STILL HOLDS %s:  %d%%"), *Holder, *GS->WarTerritoryName.ToUpper(), FMath::RoundToInt(R.StrengthAfter))
		: FString::Printf(TEXT("%s IN %s:  %d%%  >  %d%%"), *Holder, *GS->WarTerritoryName.ToUpper(), FMath::RoundToInt(R.StrengthBefore), FMath::RoundToInt(R.StrengthAfter));
	// Your own ground, when they answered a loss at full strength by hitting it.
	StrikeLine.Reset();
	if (!R.Struck.IsNone())
	{
		const ZSWar::FTerritory* Hit = ZSWar::FindTerritory(R.Struck);
		const FString HitName = Hit ? FString(Hit->Name) : R.Struck.ToString();
		const int32 Before = FMath::RoundToInt32(R.StruckBefore), After = FMath::RoundToInt32(R.StruckAfter), Took = FMath::RoundToInt32(R.StruckHit);
		StrikeLine = R.bPresidentHit
			? FString::Printf(TEXT("%s HIT %d%%:  %d%%  >  %d%%.  THE PRESIDENT IS IN DANGER"), *HitName.ToUpper(), Took, Before, After)
			: R.bStruckFell
			? FString::Printf(TEXT("%s HIT %d%%:  %d%%  >  0%%.  IT FELL TO %s"), *HitName.ToUpper(), Took, Before, *ZSWar::SideName(ZSWar::Enemy(Side)))
			: FString::Printf(TEXT("%s HIT %d%%:  %d%%  >  %d%%"), *HitName.ToUpper(), Took, Before, After);
		// (The HQ's line under the debrief says it too, so it is read even before the HUD has a row of its own for it.)
		if (!GS->Verdict.IsEmpty())
		{
			GS->Verdict += R.bPresidentHit
				? FString::Printf(TEXT(" They have hit back at %s: the President is in danger."), *HitName)
				: R.bStruckFell ? FString::Printf(TEXT(" They have hit back, and %s has fallen."), *HitName)
				: FString::Printf(TEXT(" They have hit back at %s: %d%% to %d%%."), *HitName, Before, After);
		}
	}
	// The soldier's experience, and his gun's.
	XPLine = R.LevelAfter > R.LevelBefore
		? FString::Printf(TEXT("+%s XP   LEVEL %d > %d"), *FText::AsNumber(R.XP).ToString(), R.LevelBefore, R.LevelAfter)
		: FString::Printf(TEXT("+%s XP   LEVEL %d"), *FText::AsNumber(R.XP).ToString(), R.LevelAfter);
	GunXPLine.Reset();
	if (!R.Carried.IsNone())
	{
		const FText GunName = ZSWeaponCatalog::DisplayName(R.Carried);
		GunXPLine = FString::Printf(TEXT("%s  +%s XP   LEVEL %d%s"), *(GunName.IsEmpty() ? R.Carried.ToString() : GunName.ToString()).ToUpper(),
			*FText::AsNumber(R.GunXP).ToString(), R.GunLevelAfter, R.GunLevelAfter > R.GunLevelBefore ? TEXT(" (UP)") : TEXT(""));
	}
	UE_LOG(LogZS, Log, TEXT("War result: %s%s; %d kills (%d yours), %d orbs%s; %s%s%s; %s; %s"), R.bWon ? TEXT("WON") : TEXT("LOST"), R.bAbandoned ? TEXT(" (walked away)") : TEXT(""),
		R.Kills, R.YourKills, R.bWon ? R.Orbs : 0, R.bWon ? TEXT("") : TEXT(" (lost with the mission)"), *GS->WarOutcome, StrikeLine.IsEmpty() ? TEXT("") : TEXT("; "), *StrikeLine,
		*XPLine, *GunXPLine);
	if (President)
	{
		UE_LOG(LogZS, Log, TEXT("War result: the President had %.0f%% left at the end, %.0f%% at the least; %d drops, %d of our infantry lost."), 100.f * GS->WarVipHealth, 100.f * PresidentLow,
			DefendWavesSent, AlliesLost);
	}
	if (UZSWarFilesSubsystem* Files = GetGameInstance() ? GetGameInstance()->GetSubsystem<UZSWarFilesSubsystem>() : nullptr) { Files->MissionOver(Kind); }
}

FString AZSGameMode_War::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return FString();
	}
	const FString Where = GS->WarTerritoryName;
	if (GS->Phase != EZSRaidPhase::Success)
	{
		if (Kind == uint8(ZSWarCampaign::EKind::Defend))
		{
			// (He may be alive and it was you who fell - a QA review, 20 Dec: this always said he was dead.)
			return bYouWentDown
				? FString::Printf(TEXT("You went down at %s's side. Nobody was left to hold them off him."), *ZSWarCampaign::PresidentName())
				: FString::Printf(TEXT("%s is dead. It is over."), *ZSWarCampaign::PresidentName());
		}
		if (bYouWentDown)
		{
			// (One life: he went down, and the mission with him.)
			return GS->WarKills > GS->WarQuota / 2
				? FString::Printf(TEXT("You hurt them in %s, but you went down. The squad carried you out; the intel stayed behind."), *Where)
				: FString::Printf(TEXT("You went down in %s, and the mission with you. %s holds."), *Where, *Where);
		}
		return GS->WarKills > GS->WarQuota / 2
			? FString::Printf(TEXT("You hurt them in %s, and it cost us the squad. The intel is lost. We go back."), *Where)
			: FString::Printf(TEXT("%s holds. We lost good men in those streets. We go back."), *Where);
	}
	int32 Lost = 0;
	for (const FZSRaidMate& Mate : GS->Mates)
	{
		Lost += Mate.Status == FZSRaidMate::Lost ? 1 : 0;
	}
	if (Kind == uint8(ZSWarCampaign::EKind::Defend))
	{
		// (Paris asks for no cores: "Every man and every core out of Paris" read wrong. QA round 5.)
		return Lost > 0
			? FString::Printf(TEXT("The Reich broke at %s and %s lives. We left %d of ours in its streets. Their places are filled by morning."), *Where, *ZSWarCampaign::PresidentName(), Lost)
			: FString::Printf(TEXT("The Reich broke at %s and %s lives. Every man of ours came through. The labs will have new soldiers for you by morning."), *Where, *ZSWarCampaign::PresidentName());
	}
	if (Lost > 0)
	{
		return FString::Printf(TEXT("Their commander is dead and his plans are on our table. We left %d of ours in %s. Their places are filled by morning."), Lost, *Where);
	}
	return GS->WarReinforcementsUsed == 0
		? FString::Printf(TEXT("Clean. Their commander dead, his plans on our table, every man out of %s. The pay is on its way."), *Where)
		: FString::Printf(TEXT("Their commander is dead and his plans are on our table. Good work in %s."), *Where);
}

void AZSGameMode_War::ForfeitMission()
{
	if (!bMissionStarted || bMissionOff || bResultApplied || IsMissionOver())
	{
		return;   // (before the drop, a test with the mission off, or already settled)
	}
	// (Already lifting out - stage 4 is the 4.5 s ride up - he is out: it is won, and what he carries is banked. Leaving by
	// the pause menu in those seconds used to count as walking away. A QA review, 20 Dec.)
	if (Stage == 4)
	{
		UE_LOG(LogZS, Log, TEXT("War: left during the lift - he was already out: it counts as won."));
		if (AZSGameState_Raid* LiftGS = GetGameState<AZSGameState_Raid>())
		{
			LiftGS->Phase = EZSRaidPhase::Success;   // (settled quietly: this also runs from EndPlay, mid-teardown - no Finish, no sounds)
			ApplyWarResult();
			return;
		}
	}
	bAbandoned = true;
	UE_LOG(LogZS, Log, TEXT("War: the mission was left before it was over: it counts as lost."));
	ApplyWarResult();
}

void AZSGameMode_War::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Walked away from a mission under way - back to base, or the same mission again, from the pause menu: it counts as
	// lost (one life; nothing is kept by leaving). Not counted here: quitting the game or stopping play in the editor
	// (nothing is written while the engine shuts down - the pause menu's QUIT GAME settles it first, ForfeitMission).
	if (EndPlayReason == EEndPlayReason::LevelTransition)
	{
		ForfeitMission();
	}
	Super::EndPlay(EndPlayReason);
}

void AZSGameMode_War::TuneHero(AZSPlayerCharacter* Me)
{
	if (!Me)
	{
		return;
	}
	const FZSWarState* War = ZSWar::State(this);
	if (!War || War->Side != static_cast<uint8>(Side))
	{
		return;   // (no profile, or not the profile's own side: nothing of his to put on)
	}
	if (TunedBody.Get() != Me)
	{
		TunedBody = Me;
		ZSWarProgress::TuneMovement(*War, Me->GetZSMovement());
	}
	// Each gun once, as it comes to hand (the one he carried in, and any he picks up out there).
	const UZSWeaponComponent* Weapons = Me->GetWeaponComponent();
	AZSWeaponBase* Gun = Weapons ? Weapons->GetCurrentWeapon() : nullptr;
	if (Gun && !TunedGuns.ContainsByPredicate([Gun](const TWeakObjectPtr<AZSWeaponBase>& W) { return W.Get() == Gun; }))
	{
		TunedGuns.Add(Gun);
		ZSWarProgress::TuneWeapon(*War, Gun);
	}
}

bool AZSGameMode_War::BotFlee(const FVector& From, FVector& Out) const
{
	const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector Gun = FlakPoint(i);
		if (FlakFuseAt[i] <= 0.0 || bFlakDown[i] || FVector::Dist2D(From, Gun) > 1200.f)
		{
			continue;
		}
		// The nearest walkable spot on a ring 14 m round it.
		float Best = 1.e12f;
		for (int32 k = 0; k < 12; ++k)
		{
			const FVector Try = Gun + FRotator(0.f, 30.f * k, 0.f).Vector() * 1400.f;
			FNavLocation On;
			const float D = FVector::Dist2D(From, Try);
			if (D < Best && (!Nav || Nav->ProjectPointToNavigation(Try, On, FVector(150.f, 150.f, 300.f))))
			{
				Best = D;
				Out = Nav ? On.Location : Try;
			}
		}
		return Best < 1.e12f;
	}
	return false;
}

FVector AZSGameMode_War::BotGoal() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return FVector::ZeroVector;
	}
	// (The market: loot lying within 12 m of the test bot is picked up on the way - not while the lift is waiting, and not
	// when the Dread Commander or the President is the job.)
	if (Stage != 4 && Stage != 5 && Stage != 6)
	{
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const double NowT = GetWorld()->GetTimeSeconds();
			AZSWarLoot* Best = nullptr;
			float BestD = FMath::Square(1200.f);
			for (const TObjectPtr<AZSWarLoot>& L : LootOnGround)
			{
				if (!IsValid(L) || L->IsTaken()) { continue; }
				const double* Since = BotLootSince.Find(L.Get());
				if (Since && NowT - *Since > 15.0) { continue; }   // (out of reach: given up)
				const float D = FVector::DistSquared(L->GetActorLocation(), Me->GetActorLocation());
				if (D < BestD) { BestD = D; Best = L.Get(); }
			}
			if (Best)
			{
				if (!BotLootSince.Contains(Best)) { BotLootSince.Add(Best, NowT); }
				return Best->GetActorLocation();
			}
		}
	}
	// (In the garrison stage with no marker up, the nearest of theirs.)
	FVector At = GS->ObjectivePoint;
	if (Stage == 5 && Leader && Leader->IsAlive())
	{
		return Leader->GetActorLocation();
	}
	if (Stage == 6 && President)
	{
		FVector Near;
		// (Round 6: and after the last of them once the marker is on him, as a player would.)
		const float Leash = GS->ObjectiveLabel.EqualTo(LOCTEXT("LblLastOfThem", "THE LAST OF THEM")) ? 1.e9f : 2500.f;   // (he stays by the car, as anyone guarding it would: their drops come down 42 m out)
		return NearestEnemy(President->GetActorLocation(), Near) && FVector::Dist(Near, President->GetActorLocation()) < Leash ? Near : President->GetActorLocation() + FVector(300.f, 0.f, 0.f);
	}
	// (And with the marker on one of theirs far off: not back to one it has given up on.)
	if (Stage == 2 && (!GS->bObjectivePoint || GS->ObjectiveLabel.EqualTo(LOCTEXT("LblHunt", "ENEMY"))))
	{
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			NearestEnemyForBot(Me->GetActorLocation(), At);
		}
	}
	// (The quota met and orbs still wanted: the nearest orb lying on the ground. The test bot picked orbs up only by
	// walking over them; a whole-mission test stood eight minutes at 81 of 60 down with 4 of 5 orbs.)
	if (Stage == 2 && GS->WarKills >= GS->WarQuota && GS->WarOrbs < GS->WarOrbsWanted)
	{
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			float Best = 1.e12f;
			for (const auto& O : Orbs)
			{
				if (const AActor* OrbActor = O.Get())
				{
					if (const float D = FVector::DistSquared(OrbActor->GetActorLocation(), Me->GetActorLocation()); D < Best)
					{
						Best = D;
						At = OrbActor->GetActorLocation();
					}
				}
			}
		}
	}
	// At the gate with some of them still holding it: the nearest of those.
	if (Stage == 0)
	{
		const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
		const FVector Post = AZSRaidTerrain::OnGround(ZSWarLayout::Checkpoint, 0.f);
		// (Near the marker, or already in among the gate's ground going after one: a whole-mission test ping-ponged for
		// seventeen minutes - at the marker its goal became the last man 33 m off, six metres toward him it was the marker
		// again.)
		if (Me && (FVector::Dist2D(Me->GetActorLocation(), At) < 600.f || FVector::Dist2D(Me->GetActorLocation(), Post) < GateClearRadius + 800.f))
		{
			float Best = 1.e9f;
			for (const AZSRaidSoldier* S : Soldiers)
			{
				if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit() && FVector::Dist2D(S->GetActorLocation(), Post) < GateClearRadius)
				{
					if (const float D = FVector::Dist(S->GetActorLocation(), Me->GetActorLocation()); D < Best) { Best = D; At = S->GetActorLocation(); }
				}
			}
		}
	}
	return At;
}

const TArray<FVector>& AZSGameMode_War::GetAmmoPoints() const
{
	static const TArray<FVector> None;
	return Town ? Town->GetAmmoPoints() : None;
}

TArray<FZSInventoryWeapon> AZSGameMode_War::GetLoadoutWeapons() const
{
	FName Gun = ZSWar::GunFor(Side, 0);
	const FZSWarState* War = ZSWar::State(this);
	if (War && War->Side == static_cast<uint8>(Side))
	{
		Gun = ZSWarGear::CarriedGun(*War);   // (the rifle, or a gun his level has unlocked and he has fitted)
	}
	else
	{
		War = nullptr;
	}
#if !UE_BUILD_SHIPPING
	FString Forced;
	if (FParse::Value(FCommandLine::Get(), TEXT("ZSWarGun="), Forced))
	{
		Gun = FName(*Forced);
	}
#endif
	FZSInventoryWeapon W;
	W.InstanceId = FGuid::NewGuid();
	W.ItemId = Gun;
	if (War)
	{
		// The gun's level: its long magazine, on before the first magazine is filled (the rest is put on in TuneHero).
		ZSWarProgress::LoadoutBonuses(*War, Gun, W.Bonuses);
	}
	return { W };
}

AZSWarTank* AZSGameMode_War::SpawnTank(bool bTheirs, const FVector2D& At, float Yaw, const TArray<FVector2D>& Route)
{
	const EZSWarSide TankSide = bTheirs ? ZSWar::Enemy(Side) : Side;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AZSWarTank* T = GetWorld()->SpawnActor<AZSWarTank>(AZSWarTank::StaticClass(), AZSRaidTerrain::OnGround(At), FRotator(0.f, Yaw, 0.f), P);
	if (!T)
	{
		return nullptr;
	}
	const bool bTiger = TankSide == EZSWarSide::Reich;
	// Call signs: ours by name, theirs numbered ("Tiger 2"); the first of each as it always was.
	const int32 Serial = ArmourSent[bTheirs ? 1 : 0]++;
	static const TCHAR* OurShermans[] = { TEXT("Bulldog"), TEXT("Hammer"), TEXT("Mule"), TEXT("Rattler"), TEXT("Brute"), TEXT("Ox"), TEXT("Hellcat"), TEXT("Badger") };
	static const TCHAR* OurTigers[] = { TEXT("Iron Wolf"), TEXT("Iron Boar"), TEXT("Iron Bear"), TEXT("Iron Hound"), TEXT("Iron Lynx"), TEXT("Iron Ram"), TEXT("Iron Elk"), TEXT("Iron Hawk") };
	const FString Call = bTheirs ? (Serial == 0 ? FString(bTiger ? TEXT("Tiger") : TEXT("Sherman")) : FString::Printf(TEXT("%s %d"), bTiger ? TEXT("Tiger") : TEXT("Sherman"), Serial + 1))
		: FString((bTiger ? OurTigers : OurShermans)[Serial % UE_ARRAY_COUNT(OurShermans)]);
	T->Setup(bTiger, bTheirs ? EZSRaidTeam::Hostile : EZSRaidTeam::Seal, Route, ZSWar::BoltColor(TankSide), FText::FromString(Call));
	Tanks.Add(T);
	return T;
}

void AZSGameMode_War::TankDestroyed(AZSWarTank* Tank)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!Tank || !GS || IsMissionOver())
	{
		return;
	}
	const int32 S = Tank->Team == EZSRaidTeam::Hostile ? 1 : 0;
	const bool bRelief = bArmourBattle && ArmourReserve[S] > 0;
	if (Tank->Team == EZSRaidTeam::Hostile)
	{
		// (The market: a tank crew's strongbox and spares, thrown clear - two prized or better when you had a hand in it,
		// one when our armour killed it alone: the armour battle kills many.)
		const bool bYours = Tank->PlayerHitAt >= 0.0 && GetWorld()->GetTimeSeconds() - Tank->PlayerHitAt < 60.0;
		for (int32 i = 0; i < (bYours || !bArmourBattle ? 2 : 1); ++i)
		{
			DropLoot(Tank->GetActorLocation() + Tank->GetActorRightVector() * (i == 0 ? 450.f : -450.f), 1.f, 3);
		}
		Radio(*GS->HQName, FString::Printf(TEXT("Their %s is burning. Good work, %s."), *Tank->GetTankName().ToString(), *GS->TeamName));
	}
	else
	{
		Radio(*GS->HQName, bRelief ? FString::Printf(TEXT("We've lost %s. Another one's coming up the street."), *Tank->GetTankName().ToString())
			: FString::Printf(TEXT("We've lost %s. You're on your own up that street."), *Tank->GetTankName().ToString()));
	}
	if (bRelief && ArmourDueAt[S] < 0.0)
	{
		ArmourDueAt[S] = GetWorld()->GetTimeSeconds() + FMath::Max(3.f, CVarWarTankRelief.GetValueOnGameThread()) * FMath::FRandRange(0.85f, 1.2f);
	}
}

// ---- The armour battle (tanks-r4, 20 Dec) ---------------------------------------------------------------------------

namespace
{
	// Each side's posts, its rear first (cm, ZSWarLayout's frame): ours south of the square facing north, theirs north of it
	// facing south. On the main street's lanes (|Y| < 500, kept clear by the map: map-r4) and the square's (|Y| < 1000 -
	// the flak guns, their sandbags and the cover lie wider). Neighbouring posts of the two sides are 70-110 m apart down
	// the street; the front ones face each other across the square at 40 m.
	const FVector2D GArmourOurs[] = { FVector2D(-7600.f, -420.f), FVector2D(-6300.f, 420.f), FVector2D(-5200.f, -420.f), FVector2D(-3500.f, 420.f),
		FVector2D(-1500.f, -420.f), FVector2D(-1000.f, 750.f), FVector2D(-600.f, -800.f) };   // (not (-2300, -450): a Tiger wreck lies on the kerb at (-2200, -770), map-r4)
	const FVector2D GArmourTheirs[] = { FVector2D(10200.f, 420.f), FVector2D(8600.f, -420.f), FVector2D(7700.f, 420.f), FVector2D(4900.f, -300.f),
		FVector2D(3900.f, 600.f), FVector2D(2700.f, -800.f), FVector2D(2500.f, 800.f) };
	constexpr int32 GArmourPosts = UE_ARRAY_COUNT(GArmourOurs);
	static_assert(UE_ARRAY_COUNT(GArmourTheirs) == UE_ARRAY_COUNT(GArmourOurs), "both sides have as many posts");
	const FVector2D& ArmourPostAt(bool bTheirs, int32 i) { return (bTheirs ? GArmourTheirs : GArmourOurs)[FMath::Clamp(i, 0, GArmourPosts - 1)]; }
}

int32 AZSGameMode_War::FreePost(bool bTheirs, const AZSWarTank* For) const
{
	auto Taken = [this, bTheirs, For](int32 i)
	{
		for (const AZSWarTank* T : Tanks)
		{
			if (T && T != For && T->IsAlive() && (T->Team == EZSRaidTeam::Hostile) == bTheirs && T->Post == i)
			{
				return true;
			}
		}
		return false;
	};
	TArray<int32, TInlineAllocator<8>> Free;
	if (For && For->Post >= 0)
	{
		// Moving on: one post back, or one or two forward (forward twice as likely).
		for (const int32 d : { -1, 1, 1, 2 })
		{
			const int32 i = For->Post + d;
			if (i >= 0 && i < GArmourPosts && !Taken(i))
			{
				Free.Add(i);
			}
		}
	}
	else
	{
		// Coming on: the middle posts first (where the duel is), the rear and the front if they are full.
		for (const int32 i : { 2, 3, 1, 4, 0, 5, 6 })
		{
			if (!Taken(i))
			{
				return i;
			}
		}
	}
	return Free.Num() ? Free[FMath::RandRange(0, Free.Num() - 1)] : -1;
}

TArray<FVector2D> AZSGameMode_War::ArmourRoute(bool bTheirs, const FVector2D& From, int32 PostIndex) const
{
	using namespace ZSWarLayout;
	TArray<FVector2D> R;
	const FVector2D P = ArmourPostAt(bTheirs, PostIndex);
	const float Lane = P.Y >= 0.f ? 380.f : -380.f;   // (the main street's lane on the post's side)
	if (!bTheirs && From.X < Checkpoint.X - 400.f)
	{
		// Ours from the rubble field: through the gate's passage (its east half, Y 0..300 - map-r4), onto the street.
		R.Add(FVector2D(Checkpoint.X - 2300.f, 250.f));
		R.Add(FVector2D(Checkpoint.X - 900.f, 170.f));
		R.Add(FVector2D(Checkpoint.X + 900.f, 170.f));
	}
	else if (bTheirs && FMath::Abs(From.Y) > 1500.f && FMath::Abs(From.X - CrossNorthX) < 1200.f)
	{
		// Theirs from the north cross street: down its middle onto the main street.
		R.Add(FVector2D(CrossNorthX, FMath::Sign(From.Y) * 900.f));
	}
	else if (bTheirs && From.X > RowsNorth - 300.f)
	{
		// From the cathedral plaza: into the top of the street.
		R.Add(FVector2D(RowsNorth - 600.f, FMath::Clamp(From.Y, -380.f, 380.f)));
	}
	// Up (or down) the street in its lane, to just short of the post; then onto it.
	const float LastX = R.Num() ? R.Last().X : From.X;   // (the lane point on the side it comes from: a post behind it is backed onto, not overshot)
	const float Short = FMath::Abs(P.X - LastX) > 1500.f ? FMath::Sign(LastX - P.X) * 900.f : 0.f;
	if (Short != 0.f)
	{
		R.Add(FVector2D(P.X + Short, Lane));
	}
	R.Add(P);
	return R;
}

AZSWarTank* AZSGameMode_War::SendTank(bool bTheirs, bool bFirst)
{
	using namespace ZSWarLayout;
	const int32 S = bTheirs ? 1 : 0;
	const int32 N = ArmourSent[S];
	FVector2D From;
	float Yaw;
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bTheirs)
	{
		// South of the drop zone, out of the rubble field (out of sight of the gate).
		From = FVector2D(-17000.f + 900.f * (N % 2), N % 2 == 0 ? 650.f : -750.f);
		Yaw = 3.f;
	}
	else
	{
		// Down the north cross street from either end, or into the street from the cathedral plaza - not the plaza with you
		// on it (a tank put down in front of you).
		const bool bPlaza = N % 2 == 1 && !(Me && FVector2D::Distance(FVector2D(Me->GetActorLocation()), FVector2D(14200.f, 0.f)) < 6000.f);
		if (bPlaza)
		{
			From = FVector2D(14200.f, N % 4 == 1 ? 700.f : -700.f);
			Yaw = 180.f;
		}
		else
		{
			const float End = N % 4 < 2 ? 1.f : -1.f;
			From = FVector2D(CrossNorthX, End * 3600.f);
			Yaw = End > 0.f ? 270.f : 90.f;
		}
	}
	const int32 Post = FreePost(bTheirs, nullptr);
	if (Post < 0)
	{
		return nullptr;
	}
	AZSWarTank* T = SpawnTank(bTheirs, From, Yaw, {});
	if (!T)
	{
		return nullptr;
	}
	T->Post = Post;
	T->PostedAt = GetWorld()->GetTimeSeconds();
	T->SetRoute(ArmourRoute(bTheirs, From, Post));
	UE_LOG(LogZS, Log, TEXT("War armour: %s %s sent from %s to post %d at %s (%d of theirs, %d of ours left in reserve)."), bTheirs ? TEXT("their") : TEXT("our"),
		*T->GetTankName().ToString(), *From.ToString(), Post, *ArmourPostAt(bTheirs, Post).ToString(), ArmourReserve[1], ArmourReserve[0]);
	if (!bFirst)
	{
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
		{
			Radio(bTheirs ? *GS->HQName : *T->GetTankName().ToString(), bTheirs ? FString::Printf(TEXT("More armour, %s: another %s coming in from the north."), *GS->TeamName, *T->GetKindName().ToLower())
				: TEXT("Coming up the street to join the fight. Keep out of my line."));
		}
	}
	return T;
}

void AZSGameMode_War::TickArmour()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bArmourBattle || Now < NextArmourTick || IsMissionOver())
	{
		return;
	}
	NextArmourTick = Now + 1.0;
	const int32 Mask = CVarWarTanks.GetValueOnGameThread();
	const int32 Want[2] = { (Mask & 1) ? FMath::Clamp(CVarWarOurTanks.GetValueOnGameThread(), 0, 6) : 0, (Mask & 2) ? FMath::Clamp(CVarWarTheirTanks.GetValueOnGameThread(), 0, 6) : 0 };
	int32 Alive[2] = { 0, 0 };
	for (const AZSWarTank* T : Tanks)
	{
		if (T && T->IsAlive())
		{
			++Alive[T->Team == EZSRaidTeam::Hostile ? 1 : 0];
		}
	}
	// Replacements for the lost, one at a time.
	for (int32 S = 0; S < 2; ++S)
	{
		if (Alive[S] >= Want[S] || ArmourReserve[S] <= 0)
		{
			ArmourDueAt[S] = -1.0;
			continue;
		}
		if (ArmourDueAt[S] < 0.0)
		{
			ArmourDueAt[S] = Now + FMath::Max(3.f, CVarWarTankRelief.GetValueOnGameThread()) * FMath::FRandRange(0.85f, 1.2f);
		}
		else if (Now >= ArmourDueAt[S])
		{
			ArmourDueAt[S] = -1.0;
			if (SendTank(S == 1, false))
			{
				--ArmourReserve[S];
			}
		}
	}
	// A tank that has held its post a while (and not just fired) moves to another: the fight moves up and down the street.
	const float Shift = CVarWarTankShift.GetValueOnGameThread();
	for (AZSWarTank* T : Tanks)
	{
		if (Shift <= 0.f || !T || !T->IsAlive() || T->Post < 0 || !T->HasArrived() || T->SinceFired() < 2.f)
		{
			continue;
		}
		// (Each its own patience: 0.8-1.3 of it.)
		const float Patience = Shift * (0.8f + 0.5f * FMath::Frac(T->GetUniqueID() * 0.618f));
		if (Now - FMath::Max(T->GetArrivedAt(), T->PostedAt) < Patience)
		{
			continue;
		}
		const bool bTheirs = T->Team == EZSRaidTeam::Hostile;
		const int32 Next = FreePost(bTheirs, T);
		T->PostedAt = Now;   // (none free: it tries again after another while)
		if (Next >= 0 && Next != T->Post)
		{
			T->Post = Next;
			T->SetRoute(ArmourRoute(bTheirs, FVector2D(T->GetActorLocation()), Next));
			UE_LOG(LogZS, Log, TEXT("War armour: %s moves to post %d."), *T->GetTankName().ToString(), Next);
		}
	}
}

void AZSGameMode_War::WarCommand(const FString& What, float A)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS)
	{
		return;
	}
	// "ZSWar stage N": jump to a stage. "ZSWar kills N": count N kills. "ZSWar orbs N". "ZSWar wave". "ZSWar flak N": blow gun N.
	if (What == TEXT("loot"))
	{
		// "ZSWar loot N": N pieces of loot dropped 3 m in front of you (tests: the beams, the pick-up, the debrief).
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			for (int32 i = 0; i < FMath::Clamp(FMath::RoundToInt(A), 1, 20); ++i)
			{
				DropLoot(Me->GetActorLocation() + Me->GetActorForwardVector() * (300.f + 90.f * i), 1.f, 0);
			}
		}
		return;
	}
	if (What == TEXT("stage"))
	{
		if (A >= 1.f) { GS->bWarCheckpointTaken = true; }
		if (A >= 2.f) { bFlakDown[0] = bFlakDown[1] = true; }
		SetStage(FMath::Clamp(FMath::RoundToInt(A), 0, 7));
	}
	else if (What == TEXT("leader"))
	{
		// "ZSWar leader": the Dread Commander onto the square now; "ZSWar leader 1": dead; "ZSWar leader 2": 12 m in front of you.
		SpawnLeader();
		if (Leader && A >= 1.5f)
		{
			if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				const FVector Fwd = Me->GetActorForwardVector().GetSafeNormal2D();
				Leader->SetActorLocationAndRotation(AZSRaidTerrain::OnGround(FVector2D(Me->GetActorLocation() + Fwd * 1200.f), 104.f), (-Fwd).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		else if (Leader && A >= 0.5f)
		{
			Leader->KillNow();
		}
	}
	else if (What == TEXT("kills"))
	{
		GS->WarKills += FMath::RoundToInt(A);
	}
	else if (What == TEXT("orbs"))
	{
		GS->WarOrbs += FMath::RoundToInt(A);
	}
	else if (What == TEXT("wave"))
	{
		SendWave(Stage == 3);
	}
	else if (What == TEXT("flak"))
	{
		BlowFlak(FMath::Clamp(FMath::RoundToInt(A), 0, 1));
	}
	else if (What == TEXT("tank") || What == TEXT("ourtank"))
	{
		// "ZSWar tank D": their tank D m (default 40) in front of you, facing you; "ZSWar ourtank D": ours, beside you.
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector Fwd = Me->GetActorForwardVector().GetSafeNormal2D();
			const FVector At = Me->GetActorLocation() + Fwd * (A > 0.f ? FMath::Max(A, What == TEXT("ourtank") ? 5.f : 8.f) : 40.f) * 100.f;
			const float Yaw = What == TEXT("tank") ? Fwd.Rotation().Yaw + 180.f : Fwd.Rotation().Yaw;
			SpawnTank(What == TEXT("tank"), FVector2D(At), Yaw, {});
		}
	}
	else if (What == TEXT("duel"))
	{
		// "ZSWar duel D" (tanks-r4): one of ours and one of theirs, D m apart (default 60), on the line 30 m in front of you,
		// broadside to you, facing each other - they fight it out (watch the bars).
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector Fwd = Me->GetActorForwardVector().GetSafeNormal2D();
			const FVector Rt = FVector::CrossProduct(FVector::UpVector, Fwd);
			const float Half = (A > 0.f ? FMath::Clamp(A, 20.f, 150.f) : 60.f) * 50.f;
			const FVector Mid = Me->GetActorLocation() + Fwd * 3000.f;
			SpawnTank(false, FVector2D(Mid - Rt * Half), Rt.Rotation().Yaw, {});
			SpawnTank(true, FVector2D(Mid + Rt * Half), (-Rt).Rotation().Yaw, {});
		}
	}
	else if (What == TEXT("armour"))
	{
		// "ZSWar armour" (tanks-r4): the armour battle now, as it starts at stage 1 (its replacements, its moving posts).
		if (Stage < 1)
		{
			GS->bWarCheckpointTaken = true;
			SetStage(1);
		}
		UE_LOG(LogZS, Log, TEXT("War armour: battle %s (stage %d)."), bArmourBattle ? TEXT("on") : TEXT("not started - stage already past 1"), Stage);
	}
	else if (What == TEXT("tankfire"))
	{
		// Every tank fires now at the point D m (default 25) in front of you.
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector At = AZSRaidTerrain::OnGround(FVector2D(Me->GetActorLocation() + Me->GetActorForwardVector().GetSafeNormal2D()
				* (A > 0.f ? FMath::Max(A, 5.f) : 25.f) * 100.f), 20.f);
			for (AZSWarTank* T : Tanks)
			{
				if (T && T->IsAlive()) { T->FireAt(At, true); }
			}
		}
	}
	else if (What == TEXT("air"))
	{
		// "ZSWar air N": the air war (1 their strafing run on you, 2 their bombs, 3 ours strafing, 4 ours bombing, 5 a duel
		// overhead, 6 the nearest of theirs shot down, 7 the camera onto a plane; 0 its status). ZSWarAir.cpp.
		AZSWarAir::DevCommand(this, FString::FromInt(FMath::RoundToInt(A)), A);
	}
	else if (What == TEXT("blast"))
	{
		// "ZSWar blast K": an explosion 12 m in front of you (0 grenade, 1 shell, 2 heavy), the look only.
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector At = AZSRaidTerrain::OnGround(FVector2D(Me->GetActorLocation() + Me->GetActorForwardVector().GetSafeNormal2D() * 1200.f), 10.f);
			ZSBlast::Explode(this, At, A >= 1.5f ? ZSBlast::EKind::Heavy : (A >= 0.5f ? ZSBlast::EKind::Shell : ZSBlast::EKind::Grenade));
		}
	}
	else if (What == TEXT("blastnear"))
	{
		// "ZSWar blastnear K": the same, four metres in front of you.
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			const FVector At = AZSRaidTerrain::OnGround(FVector2D(Me->GetActorLocation() + Me->GetActorForwardVector().GetSafeNormal2D() * 400.f), 10.f);
			ZSBlast::Explode(this, At, A >= 1.5f ? ZSBlast::EKind::Heavy : (A >= 0.5f ? ZSBlast::EKind::Shell : ZSBlast::EKind::Grenade));
		}
	}
	else if (What == TEXT("ring"))
	{
		// "ZSWar ring 0": hide the ruins round the town (1 shows them) - to see what they cost.
		if (Town)
		{
			Town->ShowRing(A >= 0.5f);
			UE_LOG(LogZS, Log, TEXT("War: the ring of ruins %s."), A >= 0.5f ? TEXT("shown") : TEXT("hidden"));
		}
	}
	else if (What == TEXT("suns"))
	{
		// Every directional light and sky in the world: where each points, how bright, and whether it drives the sky.
		for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
		{
			if (*It && It->GetWorld() == GetWorld())
			{
				UE_LOG(LogZS, Log, TEXT("Sun: %s / %s, dir %s, %.1f lux, visible %d, atmosphere %d (index %d), shaft bloom %d, mobility %d"),
					It->GetOwner() ? *It->GetOwner()->GetName() : TEXT("-"), *It->GetName(), *It->GetComponentRotation().ToCompactString(), It->Intensity,
					int32(It->IsVisible()), int32(It->IsUsedAsAtmosphereSunLight()), It->GetAtmosphereSunLightIndex(), int32(It->bEnableLightShaftBloom), int32(It->Mobility.GetValue()));
			}
		}
		for (TObjectIterator<USkyAtmosphereComponent> It; It; ++It)
		{
			if (*It && It->GetWorld() == GetWorld()) { UE_LOG(LogZS, Log, TEXT("Sky: %s / %s, visible %d"), It->GetOwner() ? *It->GetOwner()->GetName() : TEXT("-"), *It->GetName(), int32(It->IsVisible())); }
		}
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			const FString N = It->GetClass()->GetName();
			if (N.Contains(TEXT("Sky")) || N.Contains(TEXT("Sun")) || N.Contains(TEXT("Fog")) || N.Contains(TEXT("Cloud")))
			{
				UE_LOG(LogZS, Log, TEXT("Sky actor: %s (%s)"), *It->GetName(), *N);
			}
		}
	}
	else if (What == TEXT("navprobe"))
	{
		// Up the street every 5 m (and 6 m either side of its middle): is there NavMesh, and a whole path to it from
		// the gate? The first point that fails says where the street is cut.
		UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
		if (Nav)
		{
			FNavLocation FromOn;
			const FVector From = Nav->ProjectPointToNavigation(AZSRaidTerrain::OnGround(ZSWarLayout::Checkpoint + FVector2D(600.f, 0.f), 0.f), FromOn,
				FVector(400.f, 400.f, 300.f)) ? FromOn.Location : AZSRaidTerrain::OnGround(ZSWarLayout::Checkpoint + FVector2D(600.f, 0.f), 0.f);
			FBox Bounds(ForceInit);
			for (const FNavigationBounds& NB : Nav->GetNavigationBounds()) { Bounds += NB.AreaBox; }
			UE_LOG(LogZS, Log, TEXT("Nav probe: bounds %s; from %s; building %d."), *Bounds.ToString(), *From.ToCompactString(), int32(Nav->IsNavigationBuildInProgress()));
			FString Line;
			for (float X = -9000.f; X <= 16000.f; X += 500.f)
			{
				for (const float Y : { -600.f, 0.f, 600.f })
				{
					FNavLocation On;
					const bool bOn = Nav->ProjectPointToNavigation(AZSRaidTerrain::OnGround(FVector2D(X, Y), 0.f), On, FVector(150.f, 150.f, 300.f));
					const UNavigationPath* Path = bOn ? Nav->FindPathToLocationSynchronously(GetWorld(), From, On.Location) : nullptr;
					const TCHAR C = !bOn ? TEXT('.') : (!Path || !Path->IsValid()) ? TEXT('x') : Path->IsPartial() ? TEXT('p') : TEXT('#');
					Line.AppendChar(C);
				}
				Line.AppendChar(TEXT(' '));
				if (FMath::IsNearlyZero(FMath::Fmod(X + 9000.f, 5000.f)) && X > -9000.f)
				{
					UE_LOG(LogZS, Log, TEXT("Nav probe up to X=%.0f: %s"), X, *Line);
					Line.Reset();
				}
			}
			if (!Line.IsEmpty()) { UE_LOG(LogZS, Log, TEXT("Nav probe end: %s"), *Line); }
		}
	}
	else if (What == TEXT("navat"))
	{
		// "ZSWar navat X": across the street at X metres, every 2 m: what stands there that blocks a man.
		TSet<FString> Seen;
		for (float Y = -1100.f; Y <= 1100.f; Y += 200.f)
		{
			const FVector At = AZSRaidTerrain::OnGround(FVector2D(A * 100.f, Y), 70.f);
			TArray<FOverlapResult> Over;
			GetWorld()->OverlapMultiByChannel(Over, At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(40.f, 60.f));
			for (const FOverlapResult& O : Over)
			{
				const UPrimitiveComponent* C = O.GetComponent();
				if (!C || C->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || Cast<APawn>(O.GetActor())) { continue; }
				const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(C);
				const FString What2 = FString::Printf(TEXT("%s/%s %s"), O.GetActor() ? *O.GetActor()->GetName() : TEXT("-"), *C->GetName(),
					SM && SM->GetStaticMesh() ? *SM->GetStaticMesh()->GetName() : TEXT(""));
				UE_LOG(LogZS, Log, TEXT("Nav at X=%.0f Y=%.0f: %s (nav %d)%s"), A * 100.f, Y, *What2, int32(C->CanEverAffectNavigation()), Seen.Contains(What2) ? TEXT(" (again)") : TEXT(""));
				Seen.Add(What2);
			}
		}
	}
	else if (What == TEXT("propview"))
	{
		// "ZSWar propview": stand eight metres from the nearest loose crate or barrel, looking at it.
		if (APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			AActor* Best = nullptr;
			float BestD = 1e12f;
			for (TActorIterator<AZSLooseProp> It(GetWorld()); It; ++It)
			{
				const float D = FVector::DistSquared2D(It->GetActorLocation(), Me->GetActorLocation());
				if (D < BestD) { BestD = D; Best = *It; }
			}
			if (Best)
			{
				const FVector P = Best->GetActorLocation();
				const FVector2D Away = FVector2D(P.Y > 0.f ? 0.f : 0.f, P.Y > 0.f ? -1.f : 1.f);
				const FVector From = AZSRaidTerrain::OnGround(FVector2D(P) + Away * 800.f, 100.f);
				const float Yaw = (P - From).Rotation().Yaw;
				Me->SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
				if (AController* C = Me->GetController()) { C->SetControlRotation(FRotator(-6.f, Yaw, 0.f)); }
				UE_LOG(LogZS, Log, TEXT("War command: looking at %s at %s."), *Best->GetName(), *P.ToCompactString());
			}
		}
	}
	else if (What == TEXT("blastprop"))
	{
		// "ZSWar blastprop K": that blast right beside the nearest loose crate or barrel.
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			AActor* Best = nullptr;
			float BestD = 1e12f;
			for (TActorIterator<AZSLooseProp> It(GetWorld()); It; ++It)
			{
				const float D = FVector::DistSquared2D(It->GetActorLocation(), Me->GetActorLocation());
				if (D < BestD) { BestD = D; Best = *It; }
			}
			if (Best)
			{
				const FVector At = AZSRaidTerrain::OnGround(FVector2D(Best->GetActorLocation()) + FVector2D(60.f, 40.f), 10.f);
				ZSBlast::Explode(this, At, A >= 1.5f ? ZSBlast::EKind::Heavy : (A >= 0.5f ? ZSBlast::EKind::Shell : ZSBlast::EKind::Grenade));
			}
		}
	}
	else if (What == TEXT("breach"))
	{
		// "ZSWar breach K": the wall the camera looks at (within 60 m, aimed 8 degrees above the view, clear of sandbags and
		// crates at its foot) is broken as a tank shell would (K power, 1).
		if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0); PC && PC->PlayerCameraManager)
		{
			const FVector From = PC->PlayerCameraManager->GetCameraLocation();
			const FVector To = From + (PC->PlayerCameraManager->GetCameraRotation() + FRotator(8.f, 0.f, 0.f)).Vector() * 6000.f;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarBreach), false, PC->GetPawn());
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, From, To, ECC_Visibility, Q) && FMath::Abs(H.ImpactNormal.Z) < 0.7f)
			{
				ZSBlast::Chunks(GetWorld(), H.ImpactPoint + H.ImpactNormal * 20.f, H.ImpactNormal, 16, 1050.f, 10.f, 38.f);
				ZSBlast::BreakWall(GetWorld(), H.ImpactPoint, H.ImpactNormal, A > 0.f ? A : 1.f);
				UE_LOG(LogZS, Log, TEXT("War: breach at %s on %s."), *H.ImpactPoint.ToCompactString(), *GetNameSafe(H.GetActor()));
			}
			else
			{
				UE_LOG(LogZS, Log, TEXT("War: breach - no wall in view."));
			}
		}
	}
	else if (What == TEXT("hurttank") || What == TEXT("hittank"))
	{
		// Tests: "ZSWar hurttank F" sets their tanks' armour to F of the whole; "ZSWar hittank W" shows a round of yours
		// striking the nearest of theirs (on the engine deck if W is 1) - the HUD's read-out only, no damage.
		const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
		AZSWarTank* Nearest = nullptr;
		for (AZSWarTank* T : Tanks)
		{
			if (T && T->IsAlive() && T->Team == EZSRaidTeam::Hostile)
			{
				if (What == TEXT("hurttank")) { T->DevSetHealth01(A); }
				if (Me && (!Nearest || FVector::Dist(T->GetCentre(), Me->GetActorLocation()) < FVector::Dist(Nearest->GetCentre(), Me->GetActorLocation()))) { Nearest = T; }
			}
		}
		if (What == TEXT("hittank") && Nearest)
		{
			Nearest->PlayerHitAt = Nearest->HurtAt = GetWorld()->GetTimeSeconds();
			Nearest->bPlayerHitWeak = A > 0.5f;
		}
	}
	else if (What == TEXT("flyover"))
	{
		// A flight of the US's fighters over the town now (tests: the planes and their roar).
		if (Town)
		{
			Town->FlyoverNow(A > 1.f ? A * 100.f : 70000.f);   // ("ZSWar flyover 800": the lead 800 m off)
		}
	}
	else if (What == TEXT("killtank"))
	{
		for (AZSWarTank* T : Tanks)
		{
			for (int32 i = 0; i < 20 && T && T->IsAlive() && T->Team == EZSRaidTeam::Hostile; ++i) { T->TakeBlast(0.f, 100.f, false); }
		}
	}
	else if (What == TEXT("orb"))
	{
		if (const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AZSWarOrb* Orb = GetWorld()->SpawnActor<AZSWarOrb>(AZSWarOrb::StaticClass(), Me->GetActorLocation() + Me->GetActorForwardVector() * FMath::Max(A, 200.f), FRotator::ZeroRotator, P))
			{
				Orbs.Add(Orb);
			}
		}
	}
	else if (What == TEXT("lineup") || What == TEXT("lineupde"))
	{
		// Round 4 (tests): "ZSWar lineup [m]": theirs, tier 1 to 4, then ours, posed side by side that far in front of the
		// camera (7 m); "lineupde": theirs only, closer (4 m).
		SpawnLineup(A > 0.5f ? A * 100.f : (What == TEXT("lineupde") ? 400.f : 700.f), What == TEXT("lineupde"));
	}
	else if (What == TEXT("units"))
	{
		LogUnits(TEXT("asked"));   // "ZSWar units": who is fighting, by tier
	}
	else if (What == TEXT("hideme"))
	{
		// "ZSWar hideme 1|0": you (and what you carry) out of the picture, for a clean lineup shot (tests).
		if (ACharacter* MeC = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			MeC->SetActorHiddenInGame(A > 0.5f);
			TArray<AActor*> Carried;
			MeC->GetAttachedActors(Carried, true, true);
			for (AActor* C : Carried)
			{
				if (C) { C->SetActorHiddenInGame(A > 0.5f); }
			}
		}
	}
	else if (What == TEXT("allies"))
	{
		// "ZSWar allies": a fresh section of our infantry dropped in now (tests).
		SpawnAllySection(Allies.Num(), true);
	}
	else if (What == TEXT("allycam"))
	{
		// "ZSWar allycam [n]": you stand a few metres behind section n's living men (the first with any), looking past them
		// at the nearest of theirs (tests: a picture of our infantry fighting).
		ACharacter* MeC = UGameplayStatics::GetPlayerCharacter(this, 0);
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		const int32 From = FMath::Clamp(FMath::RoundToInt32(A), 0, FMath::Max(Allies.Num() - 1, 0));
		for (int32 k = 0; MeC && PC && k < Allies.Num(); ++k)
		{
			const FAllySection& Sec = Allies[(From + k) % Allies.Num()];
			FVector Mid = FVector::ZeroVector;
			int32 Fit = 0;
			for (const TWeakObjectPtr<AZSRaidSoldier>& M : Sec.Men)
			{
				if (M.IsValid() && M->IsFit()) { Mid += M->GetActorLocation(); ++Fit; }
			}
			if (Fit == 0) { continue; }
			Mid /= Fit;
			FVector Look(1.f, 0.f, 0.f);   // (the way the war goes: north)
			float Best = FMath::Square(9000.f);
			for (const AZSRaidSoldier* S : GetSoldiers())
			{
				if (S && S->Team == EZSRaidTeam::Hostile && S->IsFit())
				{
					const float D = FVector::DistSquared2D(S->GetActorLocation(), Mid);
					if (D < Best) { Best = D; Look = (S->GetActorLocation() - Mid).GetSafeNormal2D(); }
				}
			}
			const FVector Right(-Look.Y, Look.X, 0.f);
			const FVector At = Mid - Look * 650.f + Right * 180.f;
			MeC->SetActorLocation(FVector(At.X, At.Y, AZSRaidTerrain::HeightAt(At.X, At.Y) + 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			const float Yaw = Look.Rotation().Yaw;
			PC->SetControlRotation(FRotator(-6.f, Yaw, 0.f));
			MeC->SetActorRotation(FRotator(0.f, Yaw, 0.f));
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetGameCameraCutThisFrame(); }
			UE_LOG(LogZS, Log, TEXT("War allycam: behind section %d (%d fit) at %s, looking %.0f (nearest of theirs %.0f m)."),
				Sec.Number, Fit, *At.ToCompactString(), Yaw, FMath::Sqrt(Best) / 100.f);
			break;
		}
	}
	UpdateChecklist();
	UE_LOG(LogZS, Log, TEXT("War command: %s %.0f (stage %d)."), *What, A, Stage);
}

// ---- Round 4: our infantry, fighting in the town beside you ------------------------------------------------------

bool AZSGameMode_War::IsAlly(const AZSRaidSoldier* S) const
{
	if (!S || S->Team != EZSRaidTeam::Seal)
	{
		return false;
	}
	for (const FAllySection& A : Allies)
	{
		for (const TWeakObjectPtr<AZSRaidSoldier>& M : A.Men)
		{
			if (M.Get() == S) { return true; }
		}
	}
	return false;
}

void AZSGameMode_War::SpawnAllies()
{
	const int32 N = FMath::Clamp(CVarWarAllies.GetValueOnGameThread(), 0, 6);
	for (int32 i = 0; i < N; ++i)
	{
		SpawnAllySection(i, false);
	}
	if (N > 0)
	{
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
		{
			Radio(*GS->HQName, FString::Printf(TEXT("%s, %s. %d sections of ours are down with you. They'll push up the street on your flanks."), *GS->TeamName, *GS->HQName, N));
		}
		LogUnits(TEXT("our infantry down"));
	}
}

void AZSGameMode_War::SpawnAllySection(int32 Index, bool bLate)
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me)
	{
		return;
	}
	// Sections take turns: west side ahead of you, east side level with you, the middle behind (zs.War.AllyLead).
	static const float Lanes[] = { -1.f, 1.f, 0.f, -1.f, 1.f, 0.f };
	static const float Leads[] = { 600.f, 150.f, -700.f, 300.f, -200.f, -1000.f };
	if (!Allies.IsValidIndex(Index))
	{
		Index = Allies.Num();   // (a new section goes on the end)
	}
	const int32 Slot = Index % UE_ARRAY_COUNT(Lanes);
	FAllySection* Sec = Allies.IsValidIndex(Index) ? &Allies[Index] : nullptr;
	if (!Sec)
	{
		Sec = &Allies.AddDefaulted_GetRef();
		Sec->Lane = Lanes[Slot];
		Sec->Lead = Leads[Slot] * FMath::Max(0.f, CVarWarAllyLead.GetValueOnGameThread());
	}
	Sec->Men.Reset();
	Sec->GoneSince = -1.0;
	Sec->Number = ++AllySectionsSent;
	// Its marker: what the section keeps round (the mission moves it up the street with the fight).
	if (!AllyMarkers.IsValidIndex(Index) || !AllyMarkers[Index])
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Marker = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
		if (Marker && !Marker->GetRootComponent())
		{
			USceneComponent* Root = NewObject<USceneComponent>(Marker, TEXT("Root"));
			Root->SetMobility(EComponentMobility::Movable);
			Marker->SetRootComponent(Root);
			Root->RegisterComponent();
		}
		if (AllyMarkers.Num() <= Index) { AllyMarkers.SetNum(Index + 1); }
		AllyMarkers[Index] = Marker;
	}
	AActor* Marker = AllyMarkers[Index];
	if (!Marker)
	{
		return;
	}
	FVector At;
	float Yaw = 0.f;
	if (!AllyMarkerPlace(*Sec, At, Yaw))
	{
		At = Me->GetActorLocation() + FVector(-600.f, Sec->Lane * 600.f, 0.f);
	}
	if (bLate)
	{
		// (A fresh section comes down behind you, not in front of the guns.)
		At = FVector(Me->GetActorLocation().X - 1400.f, ZSWarLayout::RoadMid(Me->GetActorLocation().X - 1400.f) + Sec->Lane * 650.f, At.Z);
		FNavLocation OnNav;
		if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()); Nav && Nav->ProjectPointToNavigation(At, OnNav, FVector(500.f, 500.f, 400.f)))
		{
			At = OnNav.Location;
		}
	}
	Marker->SetActorLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
	const int32 Size = FMath::Clamp(CVarWarAllySize.GetValueOnGameThread(), 1, 8);
	// (Ours: the US by its mix, zs.War.AllyMix. Callsigns by section: Able, Baker, Charlie...)
	static const TCHAR* UsNames[] = { TEXT("Able"), TEXT("Baker"), TEXT("Charlie"), TEXT("Dog"), TEXT("Easy"), TEXT("Fox"), TEXT("George"), TEXT("How") };
	static const TCHAR* DeNames[] = { TEXT("Anton"), TEXT("Berta"), TEXT("Caesar"), TEXT("Dora"), TEXT("Emil"), TEXT("Friedrich"), TEXT("Gustav"), TEXT("Heinrich") };
	const TCHAR* Name = (Side == EZSWarSide::Reich ? DeNames : UsNames)[(Sec->Number - 1) % 8];
	FRandomStream Rng(Sec->Number * 4099 + 17);
	int32 Made = 0;
	for (int32 m = 0; m < Size; ++m)
	{
		// In pairs, two abreast, a pair behind the other.
		const FVector2D Off(-260.f * (m / 2), (m % 2 == 0 ? -170.f : 170.f));
		const FVector Feet = At + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Off.X, Off.Y, 0.f));
		const int32 Tier = PickWarTier(false, Rng);
		bSpawningAlly = true;
		AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Seal, Feet + FVector(0.f, 0.f, 40.f), Yaw, Tier, ZSWar::PickRole(Side, Tier, Rng),
			FText::FromString(FString::Printf(TEXT("%s %d"), Name, m + 1)));
		bSpawningAlly = false;
		if (!S)
		{
			continue;
		}
		Sec->Men.Add(S);
		S->SetFollow(Marker, Off);
		++Made;
		// They come down by jump pack, as your squad did and theirs do.
		if (bLate || bMissionStarted)
		{
			// (Onto whatever is under that spot: the street, a heap of rubble.)
			FVector Down = AZSRaidTerrain::OnGround(FVector2D(Feet), 0.f);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarAllyDrop), false, S);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0.f, 0.f, 400.f), Feet - FVector(0.f, 0.f, 600.f), ECC_Visibility, Q))
			{
				Down = Hit.ImpactPoint;
			}
			StartDrop(S, Down, 0.3f * m, 2800.f + 250.f * m, 4.f);
		}
	}
	UE_LOG(LogZS, Log, TEXT("War allies: section %s (%d) of %d men down at %s, lane %.0f, lead %.0f m%s."), Name, Sec->Number, Made, *At.ToCompactString(), Sec->Lane, Sec->Lead / 100.f,
		bLate ? TEXT(" (a fresh section, for one lost)") : TEXT(""));
	if (bLate)
	{
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>(); GS && !IsMissionOver())
		{
			Radio(*GS->HQName, FString::Printf(TEXT("%s, %s. %s section is dropping in behind you."), *GS->TeamName, *GS->HQName, Name));
		}
	}
}

bool AZSGameMode_War::AllyMarkerPlace(const FAllySection& Section, FVector& OutAt, float& OutYaw) const
{
	const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me)
	{
		return false;
	}
	const FVector P = Me->GetActorLocation();
	FVector2D Want;
	OutYaw = 0.f;   // (up the street, north)
	if (Stage == 6 && President)
	{
		// Defending the President: round him, facing out (north-west, north-east, north).
		const float B = FMath::DegreesToRadians(Section.Lane * 40.f);
		Want = FVector2D(President->GetActorLocation()) + FVector2D(FMath::Cos(B), FMath::Sin(B)) * 1500.f;
		OutYaw = Section.Lane * 40.f;
	}
	else
	{
		// Up the street with you, its own side of it (a few metres in from the house fronts), no further than the fight
		// has got to: short of the gate until it is taken, of the square's far side until the flak is down, of the
		// cathedral plaza after that.
		float X = P.X + Section.Lead;
		const float MaxX = Stage <= 0 ? ZSWarLayout::Checkpoint.X - 300.f : (Stage == 1 ? ZSWarLayout::SquareNorthX : ZSWarLayout::LandingZone.X + 1500.f);
		X = FMath::Clamp(X, ZSWarLayout::DropZone.X, MaxX);
		const bool bOpen = X > ZSWarLayout::SquareSouthX && X < ZSWarLayout::SquareNorthX;
		const bool bOutside = X < ZSWarLayout::RowsSouth;
		const float Half = bOpen ? 1800.f : (bOutside ? 1400.f : 600.f);
		Want = FVector2D(X, ZSWarLayout::RoadMid(X) + Section.Lane * Half);
		if (Stage >= 3 && Stage <= 4)
		{
			// Holding the landing zone: round it, facing the way theirs come.
			Want = ZSWarLayout::LandingZone + FVector2D(-600.f + 400.f * Section.Lane, Section.Lane * 1600.f);
		}
	}
	FVector At(Want, AZSRaidTerrain::HeightAt(Want.X, Want.Y) + 90.f);
	FNavLocation OnNav;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav || !Nav->ProjectPointToNavigation(At, OnNav, FVector(400.f, 400.f, 500.f)))
	{
		return false;
	}
	OutAt = OnNav.Location;
	return true;
}

void AZSGameMode_War::TickAllies()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextUnitsLog)
	{
		if (NextUnitsLog > 0.0) { LogUnits(TEXT("a minute on")); }
		NextUnitsLog = Now + 60.0;
	}
	if (Now < NextAllyTick || IsMissionOver())
	{
		return;
	}
	NextAllyTick = Now + 1.5;
	for (int32 i = 0; i < Allies.Num(); ++i)
	{
		FAllySection& Sec = Allies[i];
		int32 Fit = 0;
		for (const TWeakObjectPtr<AZSRaidSoldier>& M : Sec.Men)
		{
			Fit += M.IsValid() && M->IsFit() ? 1 : 0;
		}
		if (Fit == 0)
		{
			// Gone: a fresh section drops in for it after a while (while there are any left to send).
			if (Sec.GoneSince < 0.0)
			{
				Sec.GoneSince = Now;
				UE_LOG(LogZS, Log, TEXT("War allies: section %d is gone."), Sec.Number);
			}
			else if (Now - Sec.GoneSince > CVarWarAllyEvery.GetValueOnGameThread() && AllySectionsSent - FMath::Clamp(CVarWarAllies.GetValueOnGameThread(), 0, 6) < CVarWarAllyDrops.GetValueOnGameThread()
				&& Stage < 4)
			{
				SpawnAllySection(i, true);
			}
			continue;
		}
		AActor* Marker = AllyMarkers.IsValidIndex(i) ? AllyMarkers[i].Get() : nullptr;
		FVector At;
		float Yaw = 0.f;
		if (Marker && AllyMarkerPlace(Sec, At, Yaw) && FVector::DistSquared2D(At, Marker->GetActorLocation()) > FMath::Square(250.f))
		{
			Marker->SetActorLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
		}
	}
}

void AZSGameMode_War::SpawnLineup(float Distance, bool bTheirsOnly)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	// (One lineup at a time: the last one goes.)
	for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It)
	{
		if (It->Tags.Contains(TEXT("ZSLineup")))
		{
			It->Destroy();
		}
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	FVector Fwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	const int32 N = bTheirsOnly ? 4 : 8;
	const float Gap = bTheirsOnly ? 120.f : 135.f;
	const EZSWarSide Theirs = ZSWar::Enemy(Side);
	for (int32 i = 0; i < N; ++i)
	{
		const EZSWarSide Of = i < 4 ? Theirs : Side;
		const int32 Tier = i % 4 + 1;
		const FVector2D XY = FVector2D(Cam + Fwd * Distance + Right * (i - (N - 1) * 0.5f) * Gap);
		const float Scale = ZSWar::ScaleFor(Of, Tier);
		const FTransform T(FRotator(0.f, (-Fwd).Rotation().Yaw, 0.f), AZSRaidTerrain::OnGround(XY, 96.f * Scale + 2.f));
		AZSRaidSoldier* S = GetWorld()->SpawnActorDeferred<AZSRaidSoldier>(AZSRaidSoldier::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!S)
		{
			continue;
		}
		// (Posed, on our side whatever they wear: nobody shoots at a lineup.)
		S->Team = EZSRaidTeam::Seal;
		S->BodyIndex = ZSWar::BodyFor(Of, Tier);
		S->GunId = ZSWar::GunFor(Of, Tier >= 3 ? 2 : (Tier == 2 ? 1 : 0));
		S->CallSign = FText::FromString(ZSWar::TierName(Of, Tier));
		S->BodyScale = Scale;
		S->BoltColor = ZSWar::BoltColor(Of);
		S->Tags.Add(TEXT("ZSLineup"));
		S->FinishSpawning(T);
		S->SetRiding(true);
		S->SetMenuPose(1, 0.37f * i);
		if (Of == Theirs && Tier == 3)
		{
			SlingLauncher(S);   // (as some of them carry one)
		}
		UE_LOG(LogZS, Log, TEXT("War lineup: %s tier %d, %s (body %d) with %s."), *ZSWar::SideName(Of), Tier, *ZSWar::TierName(Of, Tier), S->BodyIndex, *S->GunId.ToString());
	}
}

// ---- The campaign: the Dread Commander, the President -------------------------------------------------------------

void AZSGameMode_War::SpawnLeader()
{
	if (Leader)
	{
		return;
	}
	// Out in the open somewhere up or down the street from him: 30 m off at the least, 95 at the most if any place is (a new place
	// every time; the Dread Commander on the square, as ever).
	const bool bFinal = Kind == uint8(ZSWarCampaign::EKind::Final);
	FVector2D At = (ZSWarLayout::FlakA + ZSWarLayout::FlakB) * 0.5f + FVector2D(900.f, 0.f);
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Hero && !bFinal)
	{
		const FVector2D P(Hero->GetActorLocation());
		TArray<FVector2D> Near, Far;
		for (const FVector2D& C : { FVector2D(-7600.f, 0.f), FVector2D(ZSWarLayout::CrossSouthX, 0.f), At, FVector2D(4600.f, 0.f), FVector2D(ZSWarLayout::CrossNorthX, -2200.f), FVector2D(9800.f, 0.f),
			ZSWarLayout::LandingZone - FVector2D(700.f, 0.f) })
		{
			const float D = FVector2D::Distance(C, P);
			if (D > 3000.f) { (D < 9500.f ? Near : Far).Add(C); }
		}
		if (Near.Num() > 0) { At = Near[FMath::RandRange(0, Near.Num() - 1)]; }
		else if (Far.Num() > 0)
		{
			Far.Sort([&P](const FVector2D& A, const FVector2D& B) { return FVector2D::DistSquared(A, P) < FVector2D::DistSquared(B, P); });
			At = Far[0];
		}
	}
	FVector Feet = AZSRaidTerrain::OnGround(At, 0.f);
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation On;
		if (Nav->ProjectPointToNavigation(Feet, On, FVector(900.f, 900.f, 300.f))) { Feet = On.Location; }
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Leader = GetWorld()->SpawnActor<AZSWarLeader>(AZSWarLeader::StaticClass(), Feet + FVector(0.f, 0.f, 104.f), FRotator(0.f, 180.f, 0.f), P);
	if (Leader)
	{
		if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			Leader->GetCapsuleComponent()->IgnoreActorWhenMoving(Me, false);
		}
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
		{
			GS->WarBossName = BossTitle();
			GS->WarBossHealth = 1.f;
		}
		if (UZSHealthComponent* LH = Leader->GetHealth(); LH && !bFinal)
		{
			LH->MaxHealth *= FMath::Clamp(CVarWarBossHealth.GetValueOnGameThread(), 0.05f, 5.f);
			LH->SetHealth(LH->MaxHealth);
		}
		// His guard: converted men, round him.
		FRandomStream Rng(FMath::Rand());
		int32 Guards = 0;
		for (int32 i = 0; i < FMath::Clamp(CVarWarBossGuards.GetValueOnGameThread(), 0, 10); ++i)
		{
			const float Ang = i * 1.9f + Rng.FRandRange(-0.3f, 0.3f);
			const FVector2D G = FVector2D(Feet) + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rng.FRandRange(350.f, 700.f);
			if (!ZSWarDropClear(GetWorld(), G)) { continue; }
			const int32 Tier = i == 0 ? 3 : 2;
			if (AZSRaidSoldier* S = SpawnWarSoldier(EZSRaidTeam::Hostile, FVector(G, AZSRaidTerrain::HeightAt(G.X, G.Y) + 40.f), 180.f, Tier, ZSWar::PickRole(ZSWar::Enemy(Side), Tier, Rng),
				FText::FromString(ZSWar::TierName(ZSWar::Enemy(Side), Tier))))
			{
				S->SetGuardPost(S->GetFeetLocation(), 180.f);
				S->SetHunter(true);
				Garrison.Add(S);
				++Guards;
			}
		}
		UE_LOG(LogZS, Log, TEXT("War: %s comes out at %s (%.0f health, %d guards)."), *BossSpoken(), *Leader->GetActorLocation().ToCompactString(), Leader->GetHealth() ? Leader->GetHealth()->MaxHealth : 0.f, Guards);
	}
}

void AZSGameMode_War::SpawnPresident()
{
	if (President)
	{
		return;
	}
	// Behind the drop zone, by his staff car, facing the town; he holds there and fires back with his submachine gun.
	const FVector2D At = ZSWarLayout::DropZone + FVector2D(-1800.f, 700.f);
	President = SpawnWarSoldier(EZSRaidTeam::Seal, FVector(At, AZSRaidTerrain::HeightAt(At.X, At.Y) + 40.f), 0.f, 1, 1, FText::FromString(TEXT("The President")));
	if (President)
	{
		President->Toughness = FMath::Max(1.f, CVarWarPresidentHealth.GetValueOnGameThread());
		if (UZSHealthComponent* H = President->FindComponentByClass<UZSHealthComponent>())
		{
			H->MaxHealth *= President->Toughness;
			H->RegenRate = FMath::Max(0.f, CVarWarPresidentHeal.GetValueOnGameThread());
			H->SetHealth(H->MaxHealth);
		}
		President->SetGuardPost(President->GetFeetLocation(), 0.f);
		President->bHoldsPost = true;
		if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>())
		{
			GS->WarVipName = TEXT("PRESIDENT WHITCOMB");
			GS->WarVipHealth = 1.f;
		}
		UE_LOG(LogZS, Log, TEXT("War: %s is at %s."), *ZSWarCampaign::PresidentName(), *President->GetActorLocation().ToCompactString());
	}
}

void AZSGameMode_War::LeaderDown(AZSWarLeader* Dead, AController* Killer)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || IsMissionOver() || Dead != Leader)
	{
		return;
	}
	const bool bYou = Killer && Killer->IsPlayerController();
	Radio(*GS->HQName, FString::Printf(TEXT("%s is down! He was carrying their plans. Get to the body and take them."), *BossSpoken()));
	++GS->WarKills;
	(bYou ? GS->KillsByYou : GS->KillsBySquad) += 1;   // (the debrief's DOWN IN ALL counted 74 of 75 without him)
	if (bYou)
	{
		// (His kill, for his experience and his gun's.)
		++YourKills;
		const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(Killer->GetPawn());
		const UZSWeaponComponent* Weapons = Me ? Me->GetWeaponComponent() : nullptr;
		if (const AZSWeaponBase* Gun = Weapons ? Weapons->GetCurrentWeapon() : nullptr; Gun && !Gun->ItemId.IsNone())
		{
			++GunKills.FindOrAdd(Gun->ItemId);
		}
	}
	// What he had on him: the plans, and the best loot in the town (one piece of it legendary).
	const FVector Body = Dead->GetActorLocation();
	DropIntel(Body);
	DropLoot(Body + FVector(180.f, 60.f, 0.f), 2.f, 4);
	DropLoot(Body + FVector(-140.f, 150.f, 0.f), 1.f, 3);
	DropLoot(Body + FVector(-60.f, -190.f, 0.f), 1.f, 2);
	SetStage(7);
}

void AZSGameMode_War::DropIntel(const FVector& Where)
{
	if (IsValid(Intel) || bIntelTaken)
	{
		return;
	}
	const FTransform T(FRotator::ZeroRotator, Where);
	Intel = GetWorld()->SpawnActorDeferred<AZSWarOrb>(AZSWarOrb::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Intel)
	{
		Intel->bIntel = true;
		UGameplayStatics::FinishSpawningActor(Intel.Get(), T);
		UE_LOG(LogZS, Log, TEXT("War: the intel lies at %s."), *Intel->GetActorLocation().ToCompactString());
	}
}

AActor* AZSGameMode_War::GetExtraEnemy(EZSRaidTeam Team) const
{
	return Team == EZSRaidTeam::Seal && Leader && Leader->IsAlive() ? Leader.Get() : nullptr;
}

#undef LOCTEXT_NAMESPACE
