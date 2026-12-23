#include "War/ZSWarTown.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "War/ZSWarLayout.h"
#include "War/ZSWarSmoke.h"
#include "Raid/ZSRaidTerrain.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Raid/ZSRaidCompound.h"
#include "Combat/ZSBlast.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "EngineUtils.h"
#include "Engine/Texture.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "Algo/Sort.h"
#include "AI/NavigationSystemBase.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Components/CapsuleComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/BoxComponent.h"
#include "NavAreas/NavArea_Null.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "UObject/UObjectIterator.h"
#include "War/ZSWarTank.h"
#include "Zombieshooter.h"
#include "Async/ParallelFor.h"

static TAutoConsoleVariable<float> CVarWarPropCamera(TEXT("zs.War.PropCamera"), 70.f,
	TEXT("The town's decorative props (no collision for men, bullets or sight) still stop the shoulder camera if they are at least this big (bounding radius, cm), so it does not slide inside rubble the hero hugs; 0 = off (as before 20 Dec). Read when the town is built."));
static TAutoConsoleVariable<float> CVarWarFires(TEXT("zs.War.Fires"), 1.f,
	TEXT("1947: how many fires burn in the city (0 = none). Read when the map is built."));
static TAutoConsoleVariable<float> CVarWarFireLight(TEXT("zs.War.FireLight"), 1.f,
	TEXT("1947: how bright the fires' light is on the walls and the wet street (1 = as made). Live."));
static TAutoConsoleVariable<float> CVarWarLoose(TEXT("zs.War.LooseProps"), 1.f,
	TEXT("War town: how many loose crates, ammunition boxes and barrels stand about (rigid bodies blasts throw and break; 1 = about forty, 0 = none). Read when the town is built."));
static TAutoConsoleVariable<float> CVarWarDebris(TEXT("zs.War.Debris"), 1.f,
	TEXT("1947: how much loose brick and stone lies about (0 = none). Read when the map is built."));
static TAutoConsoleVariable<float> CVarWarFarRing(TEXT("zs.War.FarRing"), 1.f,
	TEXT("1947: the ruins that close every view out of town (a gutted block behind each heap on the street, a ring of ruins round the town): 1 = as made, 2 = twice as close-set, 0 = none. Read when the map is built."));
static TAutoConsoleVariable<float> CVarWarDistantGuns(TEXT("zs.War.DistantGuns"), 7.f,
	TEXT("1947: about how many seconds between salvos of the distant guns - bursts over the skyline past the ruins, mostly toward their lines, their thunder arriving a second or two after the flash (give or take half; 0 = none). Live."));
static TAutoConsoleVariable<float> CVarWarFlyovers(TEXT("zs.War.Flyovers"), 70.f,
	TEXT("1947: about how many seconds between flights of the US's fighters low over the town (the owner's Meshy plane; give or take a third; the first comes half a minute in; 0 = none). Live."));
static TAutoConsoleVariable<float> CVarWarCars(TEXT("zs.War.Cars"), 1.f,
	TEXT("1947: how many cars stand abandoned or burnt out along the town's streets (the Bionic 47 pack's 1940s cars and its military vehicles; 1 = about twenty, 2 = twice as close-set, 0 = none). Read when the map is built."));
static TAutoConsoleVariable<float> CVarWarHouseScale(TEXT("zs.War.HouseScale"), 1.24f,
	TEXT("1947: how much larger than the kit's own the street's houses are built (1.24 = four and five storeys of a city street). Read when the map is built."));
static TAutoConsoleVariable<int32> CVarWarOpenMap(TEXT("zs.War.OpenMap"), 1,
	TEXT("1947, round 4 (the owner: 'a cutoff in the middle', 'I get caught and stuck'): 1 = the map opened up - the gate's road cleared of its dragon's teeth and barricades, two more ways through the gate's line either side, the cross streets open at their ends, the wrecks, carts and tank traps moved out of the middle of the street (a lane for the tanks), the cover kept 5 m off the middle; 0 = as before. Read when the map is built."));
static TAutoConsoleVariable<int32> CVarWarGhostFix(TEXT("zs.War.GhostFix"), 1,
	TEXT("1947, round 6 (the owner: 'I still keep getting hit by invisible barriers'): half a second after the town is built, the player's capsule is swept over it and every piece whose collision stops a man short of anything he can see (a box or hull bigger than its mesh, a hidden blocker) is fixed: its mesh collides with its own triangles from then on (in memory only), a small piece lets men through. Logged as 'War town: invisible walls'. 0 = as before. Read when the town is built."));
static TAutoConsoleVariable<float> CVarWarGhostGap(TEXT("zs.War.GhostGap"), 30.f,
	TEXT("1947, round 6: how far short (cm) of the nearest thing a man can see a sweep must be stopped to count as an invisible wall (zs.War.GhostFix and the zs.War.Ghosts probe)."));
static TAutoConsoleVariable<float> CVarWarGhostCell(TEXT("zs.War.GhostCell"), 150.f,
	TEXT("1947, round 6: the grid (cm) the invisible-wall sweep stands the player's capsule on when the town is built (zs.War.GhostFix). Smaller finds more and takes longer."));
static TAutoConsoleVariable<int32> CVarWarKnockedOut(TEXT("zs.War.KnockedOut"), 1,
	TEXT("1947, round 6 (the owner: 'a red tank in the front of us who doesn't fight ... make it look destroyed and on fire'): 1 = the Tiger 45 m ahead of the drop zone is a knocked-out wreck - burnt black, turret shoved off its ring, a track thrown, the hatch open, burning, black smoke, a scorch under it - and no wreck's strips glow; 0 = round 5's (the Tiger in one piece, not burning, its red strips lit). Read when the map is built."));
static TAutoConsoleVariable<float> CVarWarWreckNavCut(TEXT("zs.War.WreckNavCut"), 45.f,
	TEXT("1947, round 6: the knocked-out Tiger is cut out of the navigation mesh - a box of no-navigation round its hull this many cm wider each way (a man's capsule is 34), so the test bot and the guards path round it instead of into its side (main's test, 11:30: stuck against it 5 times in 40 s). 0 = not cut (its triangles stop men but the paths run through it). Read when the map is built."));
static TAutoConsoleVariable<int32> CVarWarShellHD(TEXT("zs.War.ShellHD"), 1,
	TEXT("1947, round 6: the gutted shells of the Post-Apocalyptic pack wear their sharper material (a fine concrete grain and bumps within a few metres, over the pack's own soft atlas; made by Tools/Import/create_shell_hd.py). 0 = the pack's own. Read when the map is built."));
static TAutoConsoleVariable<int32> CVarWarLetOut(TEXT("zs.War.LetOut"), 1,
	TEXT("1947 (round 6): 1 = a player boxed in on every side (four seconds of pushing, no way out on foot, by a step or by a jump) is put back where he last walked freely; 0 = never."));
static TAutoConsoleVariable<int32> CVarWarSmoothHeaps(TEXT("zs.War.SmoothHeaps"), 2,
	TEXT("1947: 2 (round 6) = men (and the navigation) meet a smooth shape read from each heap's own bricks; 1 = a smooth cone under each heap instead of its bricks, so boots do not catch on every brick: they walk up it where it is gentle and slide round it where it is steep (rounds, sight and the camera still meet the bricks); 0 = the bricks themselves, as before. Read when the map is built."));

namespace
{
	bool OpenMap() { return CVarWarOpenMap.GetValueOnGameThread() != 0; }
	using namespace ZSWarLayout;

	/** The KitBash3D houses: local bounds (their fronts are at +Y; they stand on 0). */
	struct FHouse { const TCHAR* Name; float MinX, MaxX, MinY, MaxY; };
	const FHouse GHouses[] = {
		{ TEXT("BldgMdResidential_A"), -1241.f, 1206.f, -795.f, 791.f },
		{ TEXT("BldgMdResidential_B"), -1326.f, 1032.f, -918.f, 876.f },
		{ TEXT("BldgMdResidential_C"), -988.f, 858.f, -885.f, 751.f },
		{ TEXT("BldgMdResidential_D"), -1286.f, 1158.f, -698.f, 944.f },
		{ TEXT("BldgMdResidential_E"), -1140.f, 1322.f, -776.f, 848.f },
	};
	/** The Post-Apocalyptic City pack's gutted buildings: what is left standing of a house (local bounds). */
	struct FShell { const TCHAR* Mesh; float MinX, MaxX, MinY, MaxY; };
	const FShell GShells[] = {
		{ TEXT("SM_building9-variation1"), -1805.f, 1767.f, -1928.f, 1595.f },   // a burnt-out block, five storeys of empty windows
		{ TEXT("SM_building2-variant1"), -1890.f, 1515.f, -1649.f, 1300.f },     // two storeys, the roof gone
		{ TEXT("SM_building1-variant3"), -1505.f, 1505.f, -748.f, 824.f },       // the ground floor and a broken wall
		{ TEXT("SM_building2-variant2"), -1684.f, 1288.f, -774.f, 1226.f },
		{ TEXT("SM_building1-variant2"), -1723.f, 1736.f, -918.f, 642.f },
	};
	/** Round 6 (zs.War.ShellHD): a gutted shell of the Post-Apocalyptic pack gets its material with a fine concrete layer
	 *  up close (Tools/Import/create_shell_hd.py: its own atlas is about 42 texels a metre). As it was if not imported. */
	void ShellHD(UStaticMeshComponent* C, const TCHAR* Path)
	{
		if (!C || !Path || CVarWarShellHD.GetValueOnGameThread() == 0 || !FCString::Strstr(Path, TEXT("/PostApocalypticPack/Models/Buildings/")))
		{
			return;
		}
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Was = C->GetMaterial(i);
			const UMaterial* Base = Was ? Was->GetMaterial() : nullptr;
			const FString Name = Base ? Base->GetName() : FString();
			if (!Name.StartsWith(TEXT("M_building")))
			{
				continue;
			}
			const FString HD = FString::Printf(TEXT("/Game/ZS_Imported/Materials/Shell/M_ZS_ShellHD_%s.M_ZS_ShellHD_%s"), *Name, *Name);
			if (UMaterialInterface* Sharper = LoadObject<UMaterialInterface>(nullptr, *HD, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				C->SetMaterial(i, Sharper);
			}
		}
	}
	FString PAPath(const TCHAR* Folder, const TCHAR* Mesh)
	{
		return FString::Printf(TEXT("/Game/PostApocalypticPack/Models/%s/%s.%s"), Folder, Mesh, Mesh);
	}
	FString KBDebris(const TCHAR* Piece)
	{
		return FString::Printf(TEXT("/Game/worldwartwo/Geometries/KB3D_WWT_BldgLgBrokenChurch_A_%s.KB3D_WWT_BldgLgBrokenChurch_A_%s"), Piece, Piece);
	}
	/** The church's brick heaps (pivots in their middles): name, half extents. */
	struct FDebris { const TCHAR* Piece; float HX, HY, HZ; };
	const FDebris GBigHeaps[] = { { TEXT("DebrisN"), 619.f, 626.f, 260.f }, { TEXT("DebrisI"), 589.f, 350.f, 202.f }, { TEXT("DebrisE"), 465.f, 324.f, 134.f } };
	const FDebris GSmallHeaps[] = { { TEXT("DebrisO"), 298.f, 284.f, 397.f }, { TEXT("DebrisA"), 251.f, 195.f, 258.f }, { TEXT("DebrisQ"), 178.f, 241.f, 278.f },
		{ TEXT("DebrisH"), 270.f, 208.f, 171.f } };
	const TCHAR* GFlames[] = { TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_01.NS_FireFloor_01"), TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_03.NS_FireFloor_03"),
		TEXT("/Game/RealisticFireFX/FX/Campfire/NS_CampFire_02.NS_CampFire_02"), TEXT("/Game/PyroVFX/Niagara_FX/Fire/NS_Fire_FX_System_02.NS_Fire_FX_System_02") };

	/** A mesh with no simple collision of its own (much of the kit) is made solid from its own triangles. In memory
	 *  only: the asset on disk is not touched. */
	void EnsureSolid(UStaticMeshComponent* C)
	{
		UStaticMesh* SM = C ? C->GetStaticMesh() : nullptr;
		if (!SM)
		{
			return;
		}
		if (!SM->GetBodySetup())
		{
			SM->CreateBodySetup();
		}
		UBodySetup* Body = SM->GetBodySetup();
		if (!Body)
		{
			return;
		}
		if (Body->AggGeom.GetElementCount() == 0 && Body->CollisionTraceFlag != CTF_UseComplexAsSimple)
		{
			Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
			Body->InvalidatePhysicsData();
			Body->CreatePhysicsMeshes();
			C->RecreatePhysicsState();
		}
	}
}

static TArray<FZSTownPrint> GTownPrints;

const TArray<FZSTownPrint>& AZSWarTown::GetPrints()
{
	return GTownPrints;
}

namespace
{
	void NotePrint(const FBox& B, uint8 Kind, const TCHAR* Name = nullptr)
	{
		if (!B.IsValid)
		{
			return;
		}
		FZSTownPrint P;
		P.Box = FBox2D(FVector2D(B.Min), FVector2D(B.Max));
		P.Kind = Kind;
		P.Name = Name ? Name : TEXT("");
		GTownPrints.Add(P);
	}
}

AZSWarTown::AZSWarTown()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;   // (the fires' light flickers twenty times a second)
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// (Static, like the town it holds: the static meshes and HISMs could not attach to a movable root - 223 "is not
	// static ... Aborting" warnings a run, and the pieces were left loose.)
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);
}

AActor* AZSWarTown::Place(const TCHAR* Name, float X, float Y, float Yaw, float Lift, float Scale)
{
	const FString Path = FString::Printf(TEXT("/Game/worldwartwo/Actors/KB3D_WWT_%s.KB3D_WWT_%s_C"), Name, Name);
	UClass* Class = LoadClass<AActor>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Class)
	{
		UE_LOG(LogZS, Warning, TEXT("War town: %s is missing (the KitBash3D World War 2 kit)."), Name);
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.Owner = this;
	const FVector At(X, Y, AZSRaidTerrain::HeightAt(X, Y) + Lift);
	AActor* A = GetWorld()->SpawnActor<AActor>(Class, FTransform(FRotator(0.f, Yaw, 0.f), At, FVector(Scale)), P);
	if (A)
	{
		Parts.Add(A);
		++Built;
		if (FCString::Strncmp(Name, TEXT("Bldg"), 4) == 0)
		{
			const TCHAR* Label = FCString::Strstr(Name, TEXT("Checkpoint")) ? TEXT("GATE") : FCString::Strstr(Name, TEXT("BrokenChurch")) ? TEXT("CATHEDRAL")
				: FCString::Strstr(Name, TEXT("SniperTower")) ? TEXT("TOWER") : nullptr;
			NotePrint(A->GetComponentsBoundingBox(true), 0, Label);
		}
		TArray<UStaticMeshComponent*> Comps;
		A->GetComponents(Comps);
		// (A lamp post is thin: the shoulder camera's arm does not snap in front of it - it is hidden while in the way.)
		const bool bThin = FCString::Strstr(Name, TEXT("LampPost")) != nullptr;
		for (UStaticMeshComponent* M : Comps)
		{
			M->SetCanEverAffectNavigation(true);
			M->bCastDynamicShadow = true;
			EnsureSolid(M);
			if (bThin)
			{
				M->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			}
		}
	}
	return A;
}

UStaticMeshComponent* AZSWarTown::PlaceMesh(const TCHAR* Path, const FVector& At, const FRotator& Rot, float Scale, bool bCollide, bool bGroundRelative)
{
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SM)
	{
		UE_LOG(LogZS, Warning, TEXT("War town: %s is missing."), Path);
		return nullptr;
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(SM);
	ZSBlast::KitRubble(C);
	ShellHD(C, Path);
	C->SetMobility(EComponentMobility::Static);
	FVector Where = At;
	if (bGroundRelative)
	{
		Where.Z += AZSRaidTerrain::HeightAt(At.X, At.Y);
	}
	C->SetWorldTransform(FTransform(Rot, Where, FVector(Scale)));
	if (bCollide)
	{
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetCanEverAffectNavigation(true);
	}
	else
	{
		C->SetCanEverAffectNavigation(false);
		// (Only the camera sees it: men walk through, bullets and sight lines pass, the navigation ignores it - but the
		// shoulder camera's probe (ECC_Camera) stops at it instead of ending up inside a slab the hero stands against.)
		const float CamMin = CVarWarPropCamera.GetValueOnGameThread();
		if (CamMin > 0.f && SM->GetBounds().SphereRadius * Scale >= CamMin)
		{
			C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			C->SetCollisionResponseToAllChannels(ECR_Ignore);
			C->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		}
		else
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	C->SetupAttachment(GetRootComponent());
	C->RegisterComponent();
	if (bCollide)
	{
		EnsureSolid(C);
		if (FCString::Strstr(Path, TEXT("/Buildings/")))
		{
			NotePrint(C->Bounds.GetBox(), 1);
		}
		else if (FCString::Strstr(Path, TEXT("BrokenChurch_A_Debris")))
		{
			NotePrint(C->Bounds.GetBox(), 2);
		}
	}
	else if (C->GetCollisionEnabled() == ECollisionEnabled::QueryOnly)
	{
		EnsureSolid(C);   // (a camera-only prop with no simple collision of its own: its triangles)
	}
	Meshes.Add(C);
	++Built;
	return C;
}

void AZSWarTown::Scatter(const TCHAR* Path, const FVector& At, const FRotator& Rot, float Scale)
{
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& H = Scattered.FindOrAdd(Path);
	if (!H)
	{
		UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!SM)
		{
			return;
		}
		H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		H->SetStaticMesh(SM);
		ZSBlast::KitRubble(H);
		H->SetMobility(EComponentMobility::Static);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCanEverAffectNavigation(false);
		H->SetCullDistances(0, 9000.f);
		H->SetupAttachment(GetRootComponent());
		H->RegisterComponent();
	}
	H->AddInstance(FTransform(Rot, At + FVector(0.f, 0.f, AZSRaidTerrain::HeightAt(At.X, At.Y)), FVector(Scale)), true);
}

void AZSWarTown::Fire(const FVector& At, float Size, bool bSmoke, float SmokeHeight, const TCHAR* Effect)
{
	const float Amount = FMath::Clamp(CVarWarFires.GetValueOnGameThread(), 0.f, 2.f);
	if (Amount <= 0.f)
	{
		return;
	}
	const FVector Ground(At.X, At.Y, At.Z + AZSRaidTerrain::HeightAt(At.X, At.Y));
	// (A small fire on the ground takes one of the floor and debris fires: the Pyro pack's is a big rolling ball of
	// flame, and on the bare street it was a glowing orb with nothing burning under it, its bloom turning the player's
	// head pink as he passed. It stays for the big ones - a burning wreck, a heap.)
	const int32 NumFlames = Size < 1.2f ? UE_ARRAY_COUNT(GFlames) - 1 : UE_ARRAY_COUNT(GFlames);
	const int32 Pick = FMath::Abs(int32(At.X * 0.37f + At.Y * 0.11f)) % NumFlames;
	if (UNiagaraSystem* FX = LoadObject<UNiagaraSystem>(nullptr, Effect ? Effect : GFlames[Pick], nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		if (UNiagaraComponent* N = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, Ground, FRotator::ZeroRotator, FVector(Size), false, true, ENCPoolMethod::None))
		{
			Fires.Add(N);
		}
	}
	// The light it throws on the walls and the wet street, flickering (no shadows: see Docs/EditorSetup.md, GPU hangs).
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(GetRootComponent());
	L->SetWorldLocation(Ground + FVector(0.f, 0.f, 90.f * Size));
	L->SetMobility(EComponentMobility::Movable);
	L->SetCastShadows(false);
	L->SetLightColor(FLinearColor(1.f, 0.48f, 0.16f));
	L->SetAttenuationRadius(1100.f + 800.f * Size);   // (900 + 650: at night the house fronts beside a fire stayed black)
	L->SetSourceRadius(40.f * Size);
	L->SetUseInverseSquaredFalloff(true);
	L->SetIntensityUnits(ELightUnits::Candelas);
	const float Base = 90.f * Size;
	L->SetIntensity(Base);
	L->RegisterComponent();
	FireLights.Add(L);
	FireLightBase.Add(Base);
	if (bSmoke && Smoke)
	{
		Smoke->AddPlume(Ground + FVector(0.f, 0.f, 60.f * Size), SmokeHeight, 260.f + 220.f * Size, FMath::Clamp(0.35f + 0.2f * Size, 0.f, 1.f), true, FMath::RoundToInt32(14 + 6 * Size));
	}
}

void AZSWarTown::PathsRound(const TCHAR* What, const FBox& Box, const FTransform& Xf, float Yaw)
{
	const float NavPad = CVarWarWreckNavCut.GetValueOnGameThread();
	if (NavPad <= 0.f || !Box.IsValid)
	{
		return;
	}
	const FVector2D At(Xf.GetLocation());
	const FVector Mid = Xf.TransformPosition(Box.GetCenter());
	const FVector Scale = Xf.GetScale3D();
	const FVector Half(Box.GetExtent().X * Scale.X + NavPad, Box.GetExtent().Y * Scale.Y + NavPad, 260.f);
	UBoxComponent* Cut = NewObject<UBoxComponent>(this);
	Cut->SetMobility(EComponentMobility::Static);
	Cut->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cut->SetGenerateOverlapEvents(false);
	Cut->SetHiddenInGame(true);
	Cut->SetCanEverAffectNavigation(true);
	Cut->bDynamicObstacle = true;
	Cut->SetAreaClassOverride(UNavArea_Null::StaticClass());
	Cut->SetBoxExtent(Half, false);
	Cut->SetWorldTransform(FTransform(FRotator(0.f, Yaw, 0.f), FVector(Mid.X, Mid.Y, AZSRaidTerrain::HeightAt(At.X, At.Y) + 100.f)));
	Cut->SetupAttachment(GetRootComponent());
	Cut->RegisterComponent();
	UE_LOG(LogZS, Log, TEXT("War town: %s cut out of the navigation - %.1f x %.1f m round (%.0f, %.0f) m, yaw %.0f."), What,
		Half.X * 0.02f, Half.Y * 0.02f, Mid.X * 0.01f, Mid.Y * 0.01f, Yaw);
}

void AZSWarTown::Wreck(const TCHAR* Path, const FVector2D& At, float Yaw, float Scale, bool bBurning)
{
	// (Meshy's tanks have their middles at the pivot: lifted by half their height. Burnt dark: M_ZS_MeshyPBR's Tint.)
	if (UStaticMeshComponent* C = PlaceMesh(Path, FVector(At.X, At.Y, 150.f * Scale), FRotator(0.f, Yaw, 0.f), Scale, true))
	{
		// (22 Dec: paths go round it, as round the knocked-out Tiger. The Sherman in the field was not on the navigation mesh:
		// in Paris the drops from the north-east ran at the President straight through it, on a two-point path, and stood
		// against its hull for good - seven of 87 in one test, and before that, most likely, the "last attacker" nobody found.)
		if (const UStaticMesh* SM = C->GetStaticMesh())
		{
			PathsRound(TEXT("a wreck"), SM->GetBoundingBox(), C->GetComponentTransform(), Yaw);
		}
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance(i))
			{
				MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.32f, 0.29f, 0.26f, 1.f));
				// (Round 6: a dead tank's strips are dark - the Tiger's red glow made a wreck read as a live enemy tank.)
				if (CVarWarKnockedOut.GetValueOnGameThread() != 0)
				{
					MID->SetScalarParameterValue(TEXT("GlowStrength"), 0.f);
				}
			}
		}
		if (bBurning)
		{
			Fire(FVector(At.X, At.Y, 220.f * Scale), 1.3f, true, 9000.f);
		}
	}
}

void AZSWarTown::KnockedOutTank(const FVector2D& At, float Yaw, float Scale)
{
	// (Round 6, the owner: "there's like a red tank in the front of us who doesn't fight ... make it look destroyed and on
	// fire." It was this Tiger, a wreck in one piece with its strips still glowing red. Now the cut hull and turret
	// (split_tanks.py), the Blender wreck pieces when they are imported (tank_wreck.py: a track thrown off its wheels, the
	// cupola's hatch open), burnt black, the turret knocked off its ring askew, burning out of the engine deck, the ring
	// and the hatch, black smoke, a scorch under it. Static: it never shoots, moves or counts as theirs.)
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Meshy/Tanks/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UStaticMesh* HullM = Load(TEXT("SM_ZS_Tiger_HullWreck"));
	UStaticMesh* TurretM = Load(TEXT("SM_ZS_Tiger_TurretOpen"));
	UStaticMesh* LidM = TurretM ? Load(TEXT("SM_ZS_Tiger_HatchLid")) : nullptr;
	UStaticMesh* TrackM = HullM ? Load(TEXT("SM_ZS_Tiger_TrackThrown")) : nullptr;
	const bool bBlender = HullM && TurretM;
	HullM = HullM ? HullM : Load(TEXT("SM_ZS_Tiger_Hull"));
	TurretM = TurretM ? TurretM : Load(TEXT("SM_ZS_Tiger_Turret"));
	if (!HullM || !TurretM)
	{
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Tiger.SM_ZS_Tiger"), At, Yaw, Scale, true);
		return;
	}
	// Lying as round 5's one-piece wreck lay (its gun along +Y, so at Yaw + 90; B1 turned it 90 degrees, across the gap
	// between it and the checkpoint house, and the test bot was stuck there 38 times): the cut mesh's gun side (+Y as
	// Meshy made it, or -Y) turned to match. The turret ring where Blender put it (tanks.json).
	const FBox TB = TurretM->GetBoundingBox(), HB = HullM->GetBoundingBox();
	const float MeshYaw = TB.Max.Y >= -TB.Min.Y ? -90.f : 90.f;
	const float GunSign = MeshYaw < 0.f ? 1.f : -1.f;
	const FVector Pivot(0.f, -26.f, 23.5f);
	const float G = AZSRaidTerrain::HeightAt(At.X, At.Y);
	// Settled on its broken running gear: sunk a little, listing toward the side its track came off.
	const float RotYaw = Yaw + MeshYaw + 90.f;
	const FTransform HullXf(FRotator(-2.6f, RotYaw, 0.8f), FVector(At.X, At.Y, G - HB.Min.Z * Scale - 7.f), FVector(Scale));
	// The turret knocked off its ring: swung round, shoved over and tipped.
	const FTransform TurretRel(FRotator(4.5f, 31.f, -6.f), Pivot + FVector(16.f, -10.f, 7.f));
	const FTransform TurretXf = TurretRel * HullXf;
	WreckXf = HullXf;
	WreckBox = HB;
	TArray<UStaticMeshComponent*> Parts3;
	if (UStaticMeshComponent* H = PlaceMesh(*HullM->GetPathName(), HullXf.GetLocation(), HullXf.Rotator(), Scale, true, false))
	{
		Parts3.Add(H);
	}
	if (UStaticMeshComponent* T = PlaceMesh(*TurretM->GetPathName(), TurretXf.GetLocation(), TurretXf.Rotator(), Scale, true, false))
	{
		Parts3.Add(T);
	}
	// Paths go round it. The cut hull collides with its own triangles (EnsureSolid), but that never reached the navigation
	// mesh, and round 5's sandbags under it that did are gone (ClearUnderWreck): main's test bot (11:30) walked into its
	// side five times in 40 s on a two-point path straight through it. A box of no-navigation round the hull, a capsule
	// and a little wider than it, standing on the street.
	PathsRound(TEXT("the knocked-out Tiger"), HB, HullXf, RotYaw);
	FVector HatchAt = TurretXf.TransformPosition(FVector(0.f, -GunSign * 40.f, 60.f));
	if (LidM)
	{
		// The cupola's lid (made in the turret's own frame) thrown open about its back edge.
		const FBox LB = LidM->GetBoundingBox();
		const FVector Hinge(LB.GetCenter().X, GunSign > 0.f ? LB.Min.Y : LB.Max.Y, LB.Min.Z);
		const FTransform Open = FTransform(-Hinge) * FTransform(FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(GunSign * 115.f)), Hinge);
		const FTransform LidXf = Open * TurretXf;
		if (UStaticMeshComponent* L = PlaceMesh(*LidM->GetPathName(), LidXf.GetLocation(), LidXf.Rotator(), Scale, false, false))
		{
			Parts3.Add(L);
		}
		HatchAt = TurretXf.TransformPosition(FVector(LB.GetCenter().X, LB.GetCenter().Y, LB.Min.Z));
	}
	if (TrackM)
	{
		// The track lying off its wheels on the side the hull lists to, half unrolled behind it.
		const FBox KB = TrackM->GetBoundingBox();
		const FVector Side = HullXf.GetRotation().RotateVector(FVector(1.f, 0.f, 0.f)).GetSafeNormal2D();
		const FVector Back = -HullXf.GetRotation().RotateVector(FVector(0.f, GunSign, 0.f)).GetSafeNormal2D();
		const FVector P = FVector(At, 0.f) + Side * (HB.GetExtent().X * Scale + 70.f) + Back * 160.f;
		if (UStaticMeshComponent* K = PlaceMesh(*TrackM->GetPathName(), FVector(P.X, P.Y, -KB.Min.Z * Scale - 3.f), FRotator(0.f, RotYaw + 9.f, 0.f), Scale, false))
		{
			Parts3.Add(K);
		}
	}
	// Burnt black, the paint gone dull and grey-brown, its strips dead.
	for (UStaticMeshComponent* C : Parts3)
	{
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance(i))
			{
				FLinearColor Tint = FLinearColor::White;
				MID->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Tint")), Tint);
				MID->SetVectorParameterValue(TEXT("Tint"), Tint * FLinearColor(0.085f, 0.075f, 0.068f, 1.f));
				MID->SetScalarParameterValue(TEXT("GlowStrength"), 0.f);
				MID->SetScalarParameterValue(TEXT("Saturation"), 0.25f);
				MID->SetScalarParameterValue(TEXT("RoughnessScale"), 1.5f);
				MID->SetScalarParameterValue(TEXT("MetalScale"), 0.35f);
			}
		}
	}
	// The scorch it burnt into the street.
	if (UMaterialInterface* Scorch = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Scorch.M_ZS_Scorch"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		for (int32 k = 0; k < 2; ++k)
		{
			UDecalComponent* D = NewObject<UDecalComponent>(this);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Scorch, D);
			MID->SetScalarParameterValue(TEXT("Darkness"), k == 0 ? 0.95f : 0.8f);
			MID->SetScalarParameterValue(TEXT("Opacity"), k == 0 ? 0.92f : 0.7f);
			D->SetDecalMaterial(MID);
			D->SetupAttachment(GetRootComponent());
			D->SetUsingAbsoluteScale(true);
			const float R = (k == 0 ? 330.f : 210.f) * Scale;
			D->DecalSize = FVector(160.f, R, R);
			const FVector Off = k == 0 ? FVector::ZeroVector : -HullXf.GetRotation().RotateVector(FVector(0.f, GunSign, 0.f)).GetSafeNormal2D() * 260.f * Scale;
			D->SetWorldLocationAndRotation(FVector(At.X + Off.X, At.Y + Off.Y, G + 20.f), FRotator(-90.f, Yaw + 37.f * k, 0.f));
			D->SetFadeScreenSize(0.0004f);
			D->RegisterComponent();
		}
	}
	// Burning: out of the engine deck (the big fire and the smoke), out of the gap round the knocked ring, out of the hatch.
	auto Rel = [G](const FVector& W) { return FVector(W.X, W.Y, W.Z - G); };
	const float Rear = -GunSign * HB.GetExtent().Y * 0.62f;
	// (B1: the Pyro ball at 1.5 and three lights a metre off the black steel blew out to a white lamp up close. The ball
	// smaller, tongues of flame over the deck, and one light, the deck's.)
	Fire(Rel(HullXf.TransformPosition(FVector(0.f, Rear, Pivot.Z + 25.f))), 1.15f, true, 12000.f, TEXT("/Game/PyroVFX/Niagara_FX/Fire/NS_Fire_FX_System_01.NS_Fire_FX_System_01"));
	auto NoLight = [this]()
	{
		if (FireLights.Num() > 0)
		{
			if (UPointLightComponent* L = FireLights.Pop())
			{
				L->DestroyComponent();
			}
			FireLightBase.Pop();
		}
	};
	Fire(Rel(HullXf.TransformPosition(FVector(0.f, Rear * 0.55f, Pivot.Z + 15.f))), 1.25f, false, 0.f, TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_03.NS_FireFloor_03"));
	NoLight();
	Fire(Rel(HullXf.TransformPosition(Pivot + FVector(-60.f, 30.f, 8.f))), 0.75f, false, 0.f, TEXT("/Game/RealisticFireFX/FX/Floor/NS_FireFloor_01.NS_FireFloor_01"));
	NoLight();
	Fire(Rel(HatchAt), 0.55f, false, 0.f, TEXT("/Game/RealisticFireFX/FX/Campfire/NS_CampFire_02.NS_CampFire_02"));
	NoLight();
	if (Smoke)
	{
		// (And a second column, black, out of the ring: a tank burns dirtier than a house.)
		Smoke->AddPlume(HullXf.TransformPosition(Pivot) + FVector(0.f, 0.f, 120.f), 9000.f, 380.f, 0.95f, true, 18);
	}
	UE_LOG(LogZS, Log, TEXT("War town: the Tiger knocked out at (%.0f, %.0f) m - burnt black, turret off its ring, %s, burning, scorched."), At.X / 100.f, At.Y / 100.f,
		bBlender ? (LidM && TrackM ? TEXT("track thrown and the hatch open") : TEXT("Blender hull and turret, some pieces missing")) : TEXT("no Blender wreck pieces (tank_wreck.py not imported)"));
}

void AZSWarTown::ClearUnderWreck()
{
	// (B1: the checkpoint's sandbags were laid where the Tiger stands and showed through its hull and wheels. Anything
	// small whose middle is inside its footprint goes: hidden, no collision - a loose crate taken away whole, so no box
	// of it is left behind as an invisible wall.)
	UWorld* World = GetWorld();
	if (!World || !WreckBox.IsValid)
	{
		return;
	}
	const float Pad = 25.f / FMath::Max(float(WreckXf.GetScale3D().X), 0.1f);
	TArray<FString> Gone;
	TSet<AActor*> Props;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		UStaticMeshComponent* C = *It;
		if (!C || C->GetWorld() != World || !C->IsRegistered() || !C->IsVisible() || !C->GetStaticMesh() || C->IsA<UInstancedStaticMeshComponent>())
		{
			continue;
		}
		AActor* CompOwner = C->GetOwner();
		if (CompOwner && (CompOwner->IsA<APawn>() || CompOwner->IsA<AZSWarTank>() || CompOwner->IsA<AZSRaidTerrain>()))
		{
			continue;
		}
		if (C->GetStaticMesh()->GetName().StartsWith(TEXT("SM_ZS_Tiger")))
		{
			continue;   // (the wreck itself)
		}
		const FBoxSphereBounds& B = C->Bounds;
		if (B.BoxExtent.X > 400.f || B.BoxExtent.Y > 400.f || B.BoxExtent.Z > 250.f)
		{
			continue;   // (houses, the checkpoint's platforms, the ground)
		}
		const FVector L = WreckXf.InverseTransformPosition(B.Origin);
		if (L.X < WreckBox.Min.X - Pad || L.X > WreckBox.Max.X + Pad || L.Y < WreckBox.Min.Y - Pad || L.Y > WreckBox.Max.Y + Pad || L.Z > WreckBox.Max.Z)
		{
			continue;
		}
		if (CompOwner && CompOwner->IsA<AZSLooseProp>())
		{
			Props.Add(CompOwner);
			continue;
		}
		C->SetVisibility(false);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Gone.Add(C->GetStaticMesh()->GetName());
	}
	for (AActor* P : Props)
	{
		Gone.Add(P->GetName());
		P->Destroy();
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d things taken from under the knocked-out Tiger (%s)."), Gone.Num(), *FString::Join(Gone, TEXT(", ")));
}

void AZSWarTown::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	GTownPrints.Reset();
	FActorSpawnParameters SP;
	SP.Owner = this;
	Smoke = GetWorld()->SpawnActor<AZSWarSmoke>(AZSWarSmoke::StaticClass(), FTransform::Identity, SP);

	BuildRows();
	BuildSquareAndPlaza();
	BuildCrossStreets();
	BuildBackBlocks();
	BuildOutskirts();
	BuildSkyline();
	BuildFarRing();
	BuildDefences();
	BuildStreetLife();
	BuildStreetCover();
	Vehicles();
	if (OpenMap())
	{
		OpenWays();
		QuietClutter();
	}
	BuildSearchlights();
	CleanFlags();
	if (CVarWarFlyovers.GetValueOnGameThread() > 0.f)
	{
		// (Loaded with the town, not at the first flight: a mesh still being readied stalls the game when it is first put in.)
		PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_PlaneUS.SM_ZS_PlaneUS"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (CVarWarDistantGuns.GetValueOnGameThread() > 0.f)
	{
		SalvoFX = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/AllExplosions/Niagara/Big/NS_Explosion_Big_2.NS_Explosion_Big_2"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		RumbleSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/GunSoundsPackVol1/Bonus/cue/Explosion_Large_3-1_Cue.Explosion_Large_3-1_Cue"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	LooseProps();
	Wires();
	Water();
	ScatterDebris();
	PlazaClutter();
	GroundScars();
	ClearUnderWreck();
	Air();
	int32 Scraps = 0;
	for (const TPair<FString, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& S : Scattered)
	{
		Scraps += S.Value ? S.Value->GetInstanceCount() : 0;
	}
	UE_LOG(LogZS, Log, TEXT("War town (the old town): %d pieces - %d houses, %d gutted shells, %d heaps - %d fires, %d scraps of rubble."),
		Built, Houses, Shells, Heaps, FireLights.Num(), Scraps);
	UE_LOG(LogZS, Log, TEXT("War town: %d heaps of brick give men a smooth shape instead of their bricks, %d of them read from the bricks in %.2f s (%d squares left open under or between them) (zs.War.SmoothHeaps %d); the map %s (zs.War.OpenMap)."), SmoothedHeaps, FittedHeaps, FitSeconds, FitPassed,
		CVarWarSmoothHeaps.GetValueOnGameThread(), OpenMap() ? TEXT("opened up") : TEXT("as before round 4"));
	// (Round 6: the invisible walls are found and fixed a moment later - the physics scene has every piece in it by then.
	// Only where someone walks: the menu's backdrop town spent 1.1 s on it behind the main menu - round 6 review.)
	GhostsIn = CVarWarGhostFix.GetValueOnGameThread() != 0 && !Cast<AZSFrontEndGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr) ? 0.5f : -1.f;
}

// ---- The street ---------------------------------------------------------------------------------------------------

void AZSWarTown::BuildRows()
{
	// Lots down both sides of the main street from the gate to the plaza, broken by the two cross streets and the
	// square. Each lot a house (most), a gutted shell or a heap where a house was. Seeded: the same town every time.
	FRandomStream Rng(19470412 + Seed);
	for (const float Side : { -1.f, 1.f })
	{
		// The stretches of row between the gaps.
		const FVector2D Stretches[] = {
			FVector2D(RowsSouth, CrossSouthX - CrossHalfWidth), FVector2D(CrossSouthX + CrossHalfWidth, SquareSouthX),
			FVector2D(SquareNorthX, CrossNorthX - CrossHalfWidth), FVector2D(CrossNorthX + CrossHalfWidth, RowsNorth) };
		int32 LastKind = -1;
		for (const FVector2D& S : Stretches)
		{
			float X = S.X;
			while (S.Y - X > 900.f)
			{
				// Two in three a house; the rest gutted or gone. Never two heaps side by side.
				float Roll = Rng.FRand();
				int32 Kind = Roll < 0.68f ? 0 : (Roll < 0.88f ? 1 : 2);
				if (Kind == 2 && LastKind == 2) { Kind = 0; }
				const float Used = BuildLot(X, Side, Kind, S.Y - X, Rng);
				LastKind = Kind;
				X += Used + Rng.FRandRange(10.f, 90.f);
			}
		}
	}
}

float AZSWarTown::BuildLot(float X, float Side, int32 Kind, float Room, FRandomStream& Rng)
{
	const float Yaw = Side < 0.f ? 0.f : 180.f;   // (the front to the street)
	if (Kind == 0)
	{
		// A house, scaled up a little either way round the city size, set back a hand's breadth or two.
		const FHouse* Pick = nullptr;
		for (int32 Try = 0; Try < 6 && !Pick; ++Try)
		{
			const FHouse& H = GHouses[Rng.RandRange(0, UE_ARRAY_COUNT(GHouses) - 1)];
			const float S = FMath::Clamp(CVarWarHouseScale.GetValueOnGameThread(), 0.8f, 1.6f);
			if ((H.MaxX - H.MinX) * S <= Room)
			{
				Pick = &H;
			}
		}
		if (!Pick)
		{
			Kind = Room > 1400.f ? 2 : 3;
		}
		else
		{
			const float S = FMath::Clamp(CVarWarHouseScale.GetValueOnGameThread(), 0.8f, 1.6f) * Rng.FRandRange(0.95f, 1.07f);
			const float Len = FMath::Min((Pick->MaxX - Pick->MinX) * S, Room);
			const float CX = Side < 0.f ? X - Pick->MinX * S : X + Pick->MaxX * S;
			const float CY = Side * (StreetHalfWidth + Rng.FRandRange(0.f, 120.f) + Pick->MaxY * S);
			Place(Pick->Name, CX, CY, Yaw, 0.f, S);
			++Houses;
			// Now and then fire in the house: flames at its door, smoke pouring up its front.
			if (Rng.FRand() < 0.3f)
			{
				Fire(FVector(X + Len * Rng.FRandRange(0.3f, 0.7f), Side * (StreetHalfWidth - 120.f), 0.f), 0.9f, true, 5200.f);
			}
			return Len;
		}
	}
	if (Kind == 1)
	{
		const FShell* Pick = nullptr;
		for (int32 Try = 0; Try < 6 && !Pick; ++Try)
		{
			const FShell& H = GShells[Rng.RandRange(0, UE_ARRAY_COUNT(GShells) - 1)];
			if (H.MaxX - H.MinX <= Room)
			{
				Pick = &H;
			}
		}
		if (Pick)
		{
			const float Len = Pick->MaxX - Pick->MinX;
			const float CX = Side < 0.f ? X - Pick->MinX : X + Pick->MaxX;
			const float CY = Side * (StreetHalfWidth + 60.f + Pick->MaxY);
			PlaceMesh(*PAPath(TEXT("Buildings"), Pick->Mesh), FVector(CX, CY, 0.f), FRotator(0.f, Yaw, 0.f), 1.f, true);
			++Shells;
			// Its fallen front lies in the street; it burns inside, floor by floor (the video: one block in three).
			Heap(FVector2D(X + Len * 0.5f, Side * (StreetHalfWidth + 200.f)), Len * 0.7f, Side, Rng, false);
			if (Rng.FRand() < 0.6f)
			{
				const float FX0 = X + Len * Rng.FRandRange(0.25f, 0.45f), FX1 = X + Len * Rng.FRandRange(0.55f, 0.75f);
				Fire(FVector(FX0, Side * (StreetHalfWidth + 700.f), 0.f), 1.4f, true, 8000.f);
				Fire(FVector(FX1, Side * (StreetHalfWidth + 500.f), 380.f), 1.1f, false, 0.f, TEXT("/Game/RealisticFireFX/FX/Structure/NS_FireWall_1.NS_FireWall_1"));
				if (Rng.FRand() < 0.5f)
				{
					Fire(FVector(FX0, Side * (StreetHalfWidth + 450.f), 760.f), 0.9f, false, 0.f, TEXT("/Game/RealisticFireFX/FX/Structure/NS_FireWindow_1.NS_FireWindow_1"));
				}
			}
			return Len;
		}
		Kind = 2;
	}
	// A heap where a house was: the lot open to the sky, the wall behind it, brick spilling into the street.
	const float Len = FMath::Min(Room, Rng.FRandRange(1800.f, 2500.f));
	Heap(FVector2D(X + Len * 0.5f, Side * (StreetHalfWidth + 700.f)), Len, Side, Rng, Kind == 2 && Rng.FRand() < 0.7f);
	HeapLots.Add(FVector(X + Len * 0.5f, Side, Len));
	return Len;
}

void AZSWarTown::Heap(const FVector2D& Centre, float Length, float Side, FRandomStream& Rng, bool bBurning)
{
	const float Debris = FMath::Clamp(CVarWarDebris.GetValueOnGameThread(), 0.f, 2.f);
	// One big heap in the lot's middle, smaller ones round it, the outer edge spilling out over the pavement.
	const FDebris& Big = GBigHeaps[Rng.RandRange(0, UE_ARRAY_COUNT(GBigHeaps) - 1)];
	const float BS = FMath::Clamp(Length / (Big.HX * 2.f), 0.7f, 1.6f);
	SmoothHeap(PlaceMesh(*KBDebris(Big.Piece), FVector(Centre.X, Centre.Y + Side * 250.f, Big.HZ * BS * 0.55f), FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), BS, true));
	const int32 Small = 2 + Rng.RandRange(0, 2);
	for (int32 i = 0; i < Small; ++i)
	{
		const FDebris& D = GSmallHeaps[Rng.RandRange(0, UE_ARRAY_COUNT(GSmallHeaps) - 1)];
		const float DS = Rng.FRandRange(0.8f, 1.3f);
		const float DX = Centre.X + Rng.FRandRange(-0.45f, 0.45f) * Length;
		const float DY = Centre.Y + Side * Rng.FRandRange(-650.f, 500.f);
		SmoothHeap(PlaceMesh(*KBDebris(D.Piece), FVector(DX, DY, D.HZ * DS * 0.5f), FRotator(Rng.FRandRange(-6.f, 6.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-6.f, 6.f)), DS, true));
	}
	// The pack's own rubble piles where the heap runs out into the street (cover, half way across the pavement).
	static const TCHAR* Piles[] = { TEXT("SM_rubble1"), TEXT("SM_rubble2"), TEXT("SM_rubble3"), TEXT("SM_rubble6") };
	const int32 Spill = FMath::RoundToInt32((1 + Rng.RandRange(0, 2)) * FMath::Max(Debris, 0.3f));
	for (int32 i = 0; i < Spill; ++i)
	{
		const float PX = Centre.X + Rng.FRandRange(-0.5f, 0.5f) * Length;
		// (Round 4, zs.War.OpenMap: no nearer the middle than 8.5 m - they reached into the tanks' lane. And a heap away from
		// the main street - the cross streets' ends, the outskirts, the back blocks - spills round itself: it used to drop its
		// piles at the main street's kerb, wherever its X fell - in the cross streets' mouths, on the road before the gate.)
		float PY = Side * Rng.FRandRange(StreetHalfWidth - (OpenMap() ? 300.f : 450.f), StreetHalfWidth + 250.f);
		if (OpenMap() && FMath::Abs(Centre.Y) > StreetHalfWidth + 1500.f)
		{
			PY = Centre.Y - Side * (FMath::Abs(PY) - StreetHalfWidth + 800.f);
		}
		SmoothHeap(PlaceMesh(*PAPath(TEXT("Rubble"), Piles[Rng.RandRange(0, 3)]), FVector(PX, PY, 0.f), FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Rng.FRandRange(0.8f, 1.15f), true));
	}
	// A broken wall or a pillar standing out of it; charred beams.
	static const TCHAR* Stand[] = { TEXT("SM_broken-pillar1"), TEXT("SM_broken-wall12"), TEXT("SM_pillars6") };
	PlaceMesh(*PAPath(TEXT("Rubble"), Stand[Rng.RandRange(0, 2)]), FVector(Centre.X + Rng.FRandRange(-0.3f, 0.3f) * Length, Centre.Y + Side * 600.f, 0.f),
		FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Rng.FRandRange(1.f, 1.4f), true);
	static const TCHAR* Beams[] = { TEXT("SM_debris1"), TEXT("SM_debris2") };
	PlaceMesh(*PAPath(TEXT("Rubble"), Beams[Rng.RandRange(0, 1)]), FVector(Centre.X + Rng.FRandRange(-0.3f, 0.3f) * Length, Centre.Y - Side * 100.f, 30.f),
		FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), 1.f, true);
	++Heaps;
	if (bBurning)
	{
		Fire(FVector(Centre.X, Centre.Y + Side * 200.f, 120.f), 1.8f, true, 11000.f);
	}
}

void AZSWarTown::SmoothHeap(UStaticMeshComponent* HeapMesh)
{
	// (Round 4: the probe found 411 of 1967 stopped sweeps at a heap's foot, and the test bot "stuck" on rubble 147 times
	// in one Berlin run: the bricks' own triangles catch a boot on every brick. Men meet a smooth cone instead - 80% of
	// the heap's spread, 85% of its height, sunk 10 cm - up which they walk where it is gentle (46 degrees and under)
	// and round which they slide where it is steep. Bullets, sight, the camera and the fallen still meet the bricks.)
	if (!HeapMesh || !HeapMesh->GetStaticMesh() || CVarWarSmoothHeaps.GetValueOnGameThread() == 0)
	{
		return;
	}
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cone)
	{
		return;
	}
	const FBox L = HeapMesh->GetStaticMesh()->GetBoundingBox();
	const FTransform T = HeapMesh->GetComponentTransform();
	const FVector S = T.GetScale3D().GetAbs();
	const FVector Mid = T.TransformPosition(L.GetCenter());
	const float G = AZSRaidTerrain::HeightAt(Mid.X, Mid.Y);
	const float Top = HeapMesh->Bounds.GetBox().Max.Z - G;
	HeapMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	HeapMesh->SetCanEverAffectNavigation(false);
	++SmoothedHeaps;
	if (Top < 40.f)
	{
		return;   // (low enough to wade through)
	}
	if (CVarWarSmoothHeaps.GetValueOnGameThread() >= 2 && FitHeap(HeapMesh))
	{
		return;
	}
	const FBox CB = Cone->GetBoundingBox();
	const FVector CS(L.GetExtent().X * S.X * 0.8f / FMath::Max(CB.GetExtent().X, 1.f), L.GetExtent().Y * S.Y * 0.8f / FMath::Max(CB.GetExtent().Y, 1.f),
		Top * 0.85f / FMath::Max(CB.GetSize().Z, 1.f));
	const FRotator Yaw(0.f, T.Rotator().Yaw, 0.f);
	const FVector Base = FVector(Mid.X, Mid.Y, G - 10.f) - Yaw.RotateVector(FVector(CB.GetCenter().X * CS.X, CB.GetCenter().Y * CS.Y, CB.Min.Z * CS.Z));
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Cone);
	C->SetMobility(EComponentMobility::Static);
	C->SetWorldTransform(FTransform(Yaw, Base, CS));
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCollisionResponseToAllChannels(ECR_Ignore);
	C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	C->SetHiddenInGame(true);
	C->SetCastShadow(false);
	C->SetCanEverAffectNavigation(true);
	C->SetupAttachment(GetRootComponent());
	C->RegisterComponent();
	EnsureSolid(C);
	Meshes.Add(C);
}

bool AZSWarTown::FitHeap(UStaticMeshComponent* HeapMesh)
{
	// (Round 6, main: the cone was fitted to the heap's box. Under a heap with one tall beam, or bricks only on one side,
	// it stood up to 2.3 m out in the open: an invisible wall, some twenty a map even drawn in. This follows the bricks:
	// their height read on a 25-30 cm grid, smoothed so that no single brick catches a boot.)
	const double T0 = FPlatformTime::Seconds();
	const FBox B = HeapMesh->Bounds.GetBox();
	const float Cell = FMath::Clamp(float(FMath::Max(B.GetSize().X, B.GetSize().Y)) / 96.f, 25.f, 30.f);
	const int32 NX = FMath::CeilToInt32(float(B.GetSize().X) / Cell) + 3, NY = FMath::CeilToInt32(float(B.GetSize().Y) / Cell) + 3;
	if (NX > 125 || NY > 125)
	{
		return false;
	}
	const FVector2D O(B.GetCenter().X - (NX - 1) * Cell * 0.5f, B.GetCenter().Y - (NY - 1) * Cell * 0.5f);   // (one clear node all round)
	const FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarHeap), true);
	auto Meets = [HeapMesh, &Q](const FVector& From, const FVector& To, float& Z)
	{
		FHitResult H;
		if (!HeapMesh->LineTraceComponent(H, From, To, Q))
		{
			return false;
		}
		Z = float(H.ImpactPoint.Z);
		return true;
	};
	const FCollisionShape Man = FCollisionShape::MakeCapsule(8.f, 58.f);
	TArray<float> G, H, Cover;   // (the ground; how high he meets it; the top seen from above where that is over open space)
	G.SetNumZeroed(NX * NY);
	Cover.SetNumZeroed(NX * NY);
	H.SetNumZeroed(NX * NY);
	int32 Met = 0;
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY; ++j)
		{
			const int32 N = i * NY + j;
			const float X = float(O.X) + i * Cell, Y = float(O.Y) + j * Cell;
			G[N] = AZSRaidTerrain::HeightAt(X, Y);
			if (i == 0 || j == 0 || i == NX - 1 || j == NY - 1)
			{
				continue;
			}
			// The middle one of five looks down: neither a lone brick's edge nor a gap between two decides it.
			static const float Off[5][2] = { { 0.f, 0.f }, { 0.3f, 0.3f }, { -0.3f, 0.3f }, { 0.3f, -0.3f }, { -0.3f, -0.3f } };
			float Tops[5];
			for (int32 k = 0; k < 5; ++k)
			{
				const float PX = X + Off[k][0] * Cell, PY = Y + Off[k][1] * Cell;
				float Z = G[N];
				Meets(FVector(PX, PY, B.Max.Z + 5.f), FVector(PX, PY, G[N] - 5.f), Z);
				Tops[k] = FMath::Max(Z - G[N], 0.f);
			}
			Algo::Sort(Tops);
			float Top = Tops[2];
			if (Top > 45.f)
			{
				// Higher than a step: only where a man really meets it - a beam or a slab over his head, or a thin sheet he
				// passes, is no hill. (A pole from the knee to the chin, put across the square both ways, against the triangles.)
				const FVector Mid(X, Y, G[N] + 103.f), AX(Cell * 0.5f - 8.f, 0.f, 0.f), AY(0.f, Cell * 0.5f - 8.f, 0.f);
				FHitResult Hit;
				if (!HeapMesh->SweepComponent(Hit, Mid - AX, Mid + AX, FQuat::Identity, Man, true) && !HeapMesh->SweepComponent(Hit, Mid - AY, Mid + AY, FQuat::Identity, Man, true))
				{
					float Z = 0.f;
					Cover[N] = Top;
					Top = Meets(FVector(X, Y, G[N] + 45.f), FVector(X, Y, G[N] - 5.f), Z) ? FMath::Max(Z - G[N], 0.f) : 0.f;
					++FitPassed;
				}
			}
			H[N] = Top;
			Met += Top > 10.f ? 1 : 0;
		}
	}
	if (Met < 3)
	{
		return false;   // (nothing to read: no triangles of its own)
	}
	// How high he must climb to get to each square from outside (the lowest way in).
	static const int32 Way[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	{
		TArray<float> In;
		In.Init(-1.f, NX * NY);
		TArray<TPair<float, int32>> Open;
		auto Lower = [](const TPair<float, int32>& A, const TPair<float, int32>& C) { return A.Key < C.Key; };
		for (int32 N = 0; N < NX * NY; ++N)
		{
			if (N / NY == 0 || N % NY == 0 || N / NY == NX - 1 || N % NY == NY - 1)
			{
				In[N] = H[N];
				Open.HeapPush(TPair<float, int32>(H[N], N), Lower);
			}
		}
		while (Open.Num() > 0)
		{
			TPair<float, int32> At;
			Open.HeapPop(At, Lower);
			for (const auto& W : Way)
			{
				const int32 I = At.Value / NY + W[0], J = At.Value % NY + W[1];
				if (I < 0 || J < 0 || I >= NX || J >= NY || In[I * NY + J] >= 0.f)
				{
					continue;
				}
				const int32 N = I * NY + J;
				In[N] = FMath::Max(H[N], At.Key);
				Open.HeapPush(TPair<float, int32>(In[N], N), Lower);
			}
		}
		for (int32 N = 0; N < NX * NY; ++N)
		{
			if (Cover[N] > 0.f && In[N] > 45.f)
			{
				H[N] = Cover[N];   // (covered, and no way in on foot: the inside of a lump, or under a slab shut all round - its top)
			}
			else
			{
				H[N] = FMath::Max(H[N], In[N] - 80.f);   // (an open hollow stays one, but never deeper than he can jump out of)
			}
		}
	}
	// Smoothed twice, never more than 6 cm over the bricks nor 35 cm into them.
	const TArray<float> Bricks = H;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const TArray<float> Was = H;
		for (int32 i = 1; i < NX - 1; ++i)
		{
			for (int32 j = 1; j < NY - 1; ++j)
			{
				const int32 N = i * NY + j;
				const float Mean = Was[N] * 0.4f + (Was[N - 1] + Was[N + 1] + Was[N - NY] + Was[N + NY]) * 0.15f;
				H[N] = FMath::Clamp(Mean, FMath::Max(Bricks[N] - 35.f, 0.f), Bricks[N] + 6.f);
			}
		}
	}
	TArray<FVector> Verts;
	TArray<int32> Tris;
	const FVector Base(B.GetCenter().X, B.GetCenter().Y, AZSRaidTerrain::HeightAt(B.GetCenter().X, B.GetCenter().Y));
	Verts.Reserve(NX * NY);
	float Highest = 0.f;
	for (int32 N = 0; N < NX * NY; ++N)
	{
		// The foot of a tall part drawn up to it: left on the grid, the slope between the two stood most of a square out in
		// the open, and a man brushing past was stopped by it well short of the bricks.
		FVector2D In(0.f, 0.f);
		const int32 I = N / NY, J = N % NY;
		if (I > 0 && J > 0 && I < NX - 1 && J < NY - 1 && H[N] <= 45.f)
		{
			for (const auto& W : Way)
			{
				In += H[(I + W[0]) * NY + J + W[1]] > 45.f ? FVector2D(W[0], W[1]) : FVector2D(0.f, 0.f);
			}
			for (int32 K = 0; In.IsNearlyZero() && K < 4; ++K)
			{
				const int32 DI = K < 2 ? 1 : -1, DJ = K % 2 ? 1 : -1;
				In = H[(I + DI) * NY + J + DJ] > 45.f ? FVector2D(DI, DJ) : In;
			}
			In = In.GetSafeNormal() * Cell * 0.6f;
		}
		Verts.Add(FVector(O.X + I * Cell + In.X, O.Y + J * Cell + In.Y, G[N] + H[N] - 8.f) - Base);
		Highest = FMath::Max(Highest, H[N]);
	}
	if (Highest < 40.f)
	{
		return true;   // (low enough to wade through)
	}
	auto Quad = [&Tris](int32 A, int32 AY, int32 AX, int32 AXY)
	{
		Tris.Append({ A, AY, AX, AX, AY, AXY });   // (facing up)
	};
	for (int32 i = 0; i < NX - 1; ++i)
	{
		for (int32 j = 0; j < NY - 1; ++j)
		{
			const int32 N = i * NY + j;
			const int32 C[4] = { N, N + 1, N + NY, N + NY + 1 };
			const float Most = FMath::Max(FMath::Max(H[C[0]], H[C[1]]), FMath::Max(H[C[2]], H[C[3]]));
			const float Least = FMath::Min(FMath::Min(H[C[0]], H[C[1]]), FMath::Min(H[C[2]], H[C[3]]));
			if (Most < 9.f)
			{
				continue;   // (under the ground)
			}
			Quad(C[0], C[1], C[2], C[3]);
			// It is a shell: shelves inside a tall one, so nothing is ever stood or led into the hollow.
			for (float Up = 90.f; Up < Least - 40.f; Up += 90.f)
			{
				const int32 V = Verts.Num();
				for (const int32 K : C)
				{
					Verts.Add(FVector(Verts[K].X, Verts[K].Y, G[K] + Up - Base.Z));
				}
				Quad(V, V + 1, V + 2, V + 3);
			}
		}
	}
	UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this);
	C->SetMobility(EComponentMobility::Static);
	C->bUseComplexAsSimpleCollision = true;
	C->bUseAsyncCooking = false;
	C->SetWorldTransform(FTransform(Base));
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCollisionResponseToAllChannels(ECR_Ignore);
	C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	C->SetHiddenInGame(true);
	C->SetCastShadow(false);
	C->SetCanEverAffectNavigation(true);
	C->SetupAttachment(GetRootComponent());
	C->CreateMeshSection(0, Verts, Tris, TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), true);
	C->RegisterComponent();
	++FittedHeaps;
	FitSeconds += FPlatformTime::Seconds() - T0;
	return true;
}

void AZSWarTown::OpenGateRoad(AActor* Gate)
{
	using namespace ZSWarLayout;
	// (Round 4: the kit's checkpoint stands shut - dragon's teeth across the road under its bridge, plank barricades, an AA
	// gun with its crates, mortars, rifles and sandbags in the way: our tank drove through them, men picked a way round,
	// and the probe's worst snags were here. Out of the road under the bridge (13 m wide, 28 m deep): the gate stands open.)
	static const TCHAR* const InTheWay[] = { TEXT("TankBrick"), TEXT("Barricade"), TEXT("AAgun"), TEXT("AACannon"), TEXT("Crate"), TEXT("Mortar"), TEXT("Rifle"),
		TEXT("SandBags"), TEXT("Barrel"), TEXT("Ammo") };
	const FBox2D Road(FVector2D(Checkpoint.X - 1700.f, -450.f), FVector2D(Checkpoint.X + 1100.f, 850.f));
	TArray<UStaticMeshComponent*> Comps;
	Gate->GetComponents(Comps);
	TArray<FString> Gone;
	for (UStaticMeshComponent* C : Comps)
	{
		const FString Name = C && C->GetStaticMesh() ? C->GetStaticMesh()->GetName() : FString();
		bool bInTheWay = false;
		for (const TCHAR* W : InTheWay)
		{
			bInTheWay |= Name.Contains(W);
		}
		if (!bInTheWay || !Road.IsInside(FVector2D(C->Bounds.Origin)))
		{
			continue;
		}
		C->SetHiddenInGame(true);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		Gone.Add(Name.Replace(TEXT("KB3D_WWT_BldgLgCheckpoint_A_"), TEXT("")));
	}
	// (Not swept clean: flat brick and plank spreads, walked and driven over, where the barricades stood.)
	FRandomStream Rng(19470421);
	static const TCHAR* const Spreads[] = { TEXT("DebrisK"), TEXT("DebrisF"), TEXT("DebrisL"), TEXT("DebrisD") };
	for (int32 i = 0; i < 5; ++i)
	{
		const float X = float(Checkpoint.X) - 1500.f + i * 600.f + Rng.FRandRange(-150.f, 150.f);
		// (On the checkpoint's paving, 10 m each side of the bridge and a hand high, or on the street beyond it.)
		PlaceMesh(*KBDebris(Spreads[i % UE_ARRAY_COUNT(Spreads)]), FVector(X, (i % 2) ? Rng.FRandRange(-380.f, -150.f) : Rng.FRandRange(550.f, 800.f), FMath::Abs(X - float(Checkpoint.X)) < 1000.f ? 10.f : -4.f),
			FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Rng.FRandRange(0.7f, 0.95f), false);
	}
	// The footbridge: its own collision is a hull round the whole span, pillars to deck, so it filled the road under it
	// (the reach probe found the road shut right under the bridge, open either side of it). Men and tanks pass under it
	// now and still walk its deck - a hidden slab at the deck's height; bullets, sight and the camera still meet the bridge.
	for (UStaticMeshComponent* Br : Comps)
	{
		if (!Br || !Br->GetStaticMesh() || !Br->GetStaticMesh()->GetName().EndsWith(TEXT("_Bridge")))
		{
			continue;
		}
		const FBox BB = Br->Bounds.GetBox();
		const FVector BMid = BB.GetCenter();
		const float BGround = AZSRaidTerrain::HeightAt(BMid.X, BMid.Y);
		FCollisionQueryParams Tri(SCENE_QUERY_STAT(ZSWarBridge), true);
		FHitResult Down, Up;
		const bool bDeck = Br->LineTraceComponent(Down, FVector(BMid.X, BMid.Y, BB.Max.Z + 50.f), FVector(BMid.X, BMid.Y, BGround), Tri);
		const bool bUnder = Br->LineTraceComponent(Up, FVector(BMid.X, BMid.Y, BGround + 20.f), FVector(BMid.X, BMid.Y, BB.Max.Z + 50.f), Tri);
		const float DeckZ = bDeck ? float(Down.ImpactPoint.Z) : float(BB.Max.Z) - 100.f;
		const float Clear = bUnder ? float(Up.ImpactPoint.Z) - BGround : -1.f;
		UBodySetup* BS = Br->GetBodySetup();
		const int32 Hulls = BS ? BS->AggGeom.GetElementCount() : 0;
		const bool bTriangles = BS && BS->CollisionTraceFlag == CTF_UseComplexAsSimple;
		bool bOpened = false;
		if (!bTriangles && Hulls > 0 && Clear > 230.f)
		{
			Br->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Br->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
			Br->SetCanEverAffectNavigation(false);
			if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				UStaticMeshComponent* Slab = NewObject<UStaticMeshComponent>(this);
				Slab->SetStaticMesh(Cube);
				Slab->SetMobility(EComponentMobility::Static);
				Slab->SetWorldTransform(FTransform(FRotator::ZeroRotator, FVector(BMid.X, BMid.Y, DeckZ - 15.f),
					FVector(FMath::Max(BB.GetExtent().X * 2.f - 80.f, 100.f) / 100.f, BB.GetExtent().Y * 2.f / 100.f, 0.3f)));
				Slab->SetCollisionProfileName(TEXT("BlockAll"));
				Slab->SetCollisionResponseToAllChannels(ECR_Ignore);
				Slab->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
				Slab->SetHiddenInGame(true);
				Slab->SetCastShadow(false);
				Slab->SetCanEverAffectNavigation(true);
				Slab->SetupAttachment(GetRootComponent());
				Slab->RegisterComponent();
				Meshes.Add(Slab);
			}
			bOpened = true;
		}
		UE_LOG(LogZS, Log, TEXT("War town: the gate's footbridge - %d hulls%s, deck %.0f cm and its underside %.0f cm over the road: %s."), Hulls,
			bTriangles ? TEXT(" (its triangles)") : TEXT(""), DeckZ - BGround, Clear, bOpened ? TEXT("men and tanks pass under it, a slab carries them over it") : TEXT("left as it was"));
	}
	UE_LOG(LogZS, Log, TEXT("War town: the gate's road opened - %d of the checkpoint's pieces out of it: %s."), Gone.Num(), *FString::Join(Gone, TEXT(", ")));
}

void AZSWarTown::QuietClutter()
{
	// (Round 4: the test bot stuck again and again on the kit houses' own yard clutter - a bicycle, a lantern, knee-high
	// debris, a plank - each with full collision. Men wade through it now: knee-high pieces (45-75 cm, too high to step,
	// too low to be cover) and small junk under 1.7 m. Bullets, sight and the camera still meet it; crates, barrels,
	// sandbags, walls, floors and the houses themselves are left as they were.)
	static const TCHAR* const Junk[] = { TEXT("Bike"), TEXT("Debris"), TEXT("Planks"), TEXT("Lantern"), TEXT("Bottle"), TEXT("Chain"), TEXT("Pedal"),
		TEXT("Wheel"), TEXT("Bucket"), TEXT("Paper"), TEXT("Can") };
	static const TCHAR* const Keep[] = { TEXT("Building"), TEXT("Wall"), TEXT("Floor"), TEXT("Roof"), TEXT("Stair"), TEXT("Stones"), TEXT("Bridge"),
		TEXT("SandBags"), TEXT("Crate"), TEXT("Barrel"), TEXT("Fence"), TEXT("Door"), TEXT("Window") };
	int32 Quiet = 0;
	TMap<FString, int32> Kinds;
	for (const TObjectPtr<AActor>& A : Parts)
	{
		if (!A || A->IsA<AZSLooseProp>())
		{
			continue;
		}
		FString N = A->GetClass()->GetName();
		N.RemoveFromStart(TEXT("KB3D_WWT_"));
		if (!N.StartsWith(TEXT("Bldg")))
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Comps;
		A->GetComponents(Comps);
		for (UStaticMeshComponent* P : Comps)
		{
			if (!P || !P->GetStaticMesh() || P->GetCollisionEnabled() == ECollisionEnabled::NoCollision || P->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
			{
				continue;
			}
			const FString Mesh = P->GetStaticMesh()->GetName();
			bool bKeep = false, bJunk = false;
			for (const TCHAR* K : Keep)
			{
				bKeep |= Mesh.Contains(K);
			}
			for (const TCHAR* J : Junk)
			{
				bJunk |= Mesh.Contains(J);
			}
			const FBox B = P->Bounds.GetBox();
			const float Ground = AZSRaidTerrain::HeightAt(B.GetCenter().X, B.GetCenter().Y);
			const float Top = float(B.Max.Z) - Ground, Low = float(B.Min.Z) - Ground;
			const float Span = float(FMath::Max(B.GetExtent().X, B.GetExtent().Y));
			const bool bKnee = Top >= 45.f && Top < 75.f && Low < 30.f && Span < 300.f;
			const bool bSmall = bJunk && Top < 170.f && Span < 90.f;
			if (bKeep || !(bKnee || bSmall))
			{
				continue;
			}
			P->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			P->SetCanEverAffectNavigation(false);
			++Quiet;
			FString Kind = Mesh;
			Kind.RemoveFromStart(TEXT("KB3D_WWT_"));
			Kind.RemoveFromStart(N + TEXT("_"));
			Kinds.FindOrAdd(Kind)++;
		}
	}
	FString List;
	for (const TPair<FString, int32>& K : Kinds)
	{
		List += FString::Printf(TEXT("%s%s x%d"), List.IsEmpty() ? TEXT("") : TEXT(", "), *K.Key, K.Value);
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d pieces of the houses' yard clutter men wade through now (no longer a snag): %s."), Quiet, *List);
}

void AZSWarTown::OpenWays()
{
	using namespace ZSWarLayout;
	// (Round 4: two more ways through the gate's line, south to north, either side of the gate. Whatever solid of the
	// town's stands in one is taken away - a shell's wall, a heap, sandbags, a bunker - and its edges are dressed with flat
	// rubble spreads and a broken wall or two, so it reads as a way the shelling broke through, not a cleared lane.)
	int32 Taken = 0, Dressed = 0;
	TArray<FString> What;
	for (const FVector2D& W : { WestCrossing, EastCrossing })
	{
		const FBox2D Way(FVector2D(W.X - CrossingHalfLength, W.Y - CrossingHalfWidth), FVector2D(W.X + CrossingHalfLength, W.Y + CrossingHalfWidth));
		auto InWay = [&Way](const FBox& B) { return B.IsValid && FBox2D(FVector2D(B.Min), FVector2D(B.Max)).Intersect(Way); };
		// (Its solid pieces, a heap's bricks with the cone men meet under them; the camera-only ones too, they stand in it.)
		for (UStaticMeshComponent* M : Meshes)
		{
			if (M && M->GetCollisionEnabled() != ECollisionEnabled::NoCollision && InWay(M->Bounds.GetBox()))
			{
				if (M->Bounds.BoxExtent.Z > 260.f || FMath::Max(M->Bounds.BoxExtent.X, M->Bounds.BoxExtent.Y) > 700.f)
				{
					// (A gutted shell or a wall: the town stays a town - it is logged, not taken.)
					UE_LOG(LogZS, Log, TEXT("War town: %s stands by the way through the gate's line at %s; left standing."), M->GetStaticMesh() ? *M->GetStaticMesh()->GetName() : *M->GetName(), *M->Bounds.Origin.ToCompactString());
					continue;
				}
				if (!M->bHiddenInGame)
				{
					What.Add(M->GetStaticMesh() ? M->GetStaticMesh()->GetName() : M->GetName());
				}
				M->SetHiddenInGame(true);
				M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				M->SetCanEverAffectNavigation(false);
				++Taken;
			}
		}
		// The kit's actors piece by piece (a stretch of the checkpoint's fence, sandbags); never a house - that is logged.
		for (TObjectPtr<AActor>& A : Parts)
		{
			if (!A || A->IsA<AZSLooseProp>() || !InWay(A->GetComponentsBoundingBox(true)))
			{
				continue;
			}
			FString N = A->GetClass()->GetName();
			N.RemoveFromStart(TEXT("KB3D_WWT_"));
			N.RemoveFromEnd(TEXT("_C"));
			if (N.StartsWith(TEXT("Bldg")) && !N.Contains(TEXT("Checkpoint")))
			{
				UE_LOG(LogZS, Warning, TEXT("War town: %s stands in the way through the gate's line at %s; left standing."), *N, *A->GetActorLocation().ToCompactString());
				continue;
			}
			TArray<UPrimitiveComponent*> Comps;
			A->GetComponents(Comps);
			for (UPrimitiveComponent* P : Comps)
			{
				if (P && P->GetCollisionEnabled() != ECollisionEnabled::NoCollision && InWay(P->Bounds.GetBox()))
				{
					What.Add(N + TEXT(".") + (Cast<UStaticMeshComponent>(P) && Cast<UStaticMeshComponent>(P)->GetStaticMesh() ? Cast<UStaticMeshComponent>(P)->GetStaticMesh()->GetName().Replace(*(TEXT("KB3D_WWT_") + N + TEXT("_")), TEXT("")) : P->GetName()));
					P->SetHiddenInGame(true);
					P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					P->SetCanEverAffectNavigation(false);
					++Taken;
				}
			}
		}
		// The edges: the church's flat brick spreads (walked over) and a broken wall standing at each mouth.
		FRandomStream Rng(int32(W.Y) + 1947);
		static const TCHAR* const Spreads[] = { TEXT("DebrisK"), TEXT("DebrisF"), TEXT("DebrisL"), TEXT("DebrisD"), TEXT("DebrisM"), TEXT("DebrisC") };
		for (const float Edge : { -1.f, 1.f })
		{
			for (float X = W.X - CrossingHalfLength + 300.f; X <= W.X + CrossingHalfLength - 300.f; X += Rng.FRandRange(1100.f, 1600.f))
			{
				PlaceMesh(*KBDebris(Spreads[Rng.RandRange(0, UE_ARRAY_COUNT(Spreads) - 1)]), FVector(X, W.Y + Edge * (CrossingHalfWidth + Rng.FRandRange(-100.f, 250.f)), -4.f),
					FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Rng.FRandRange(0.8f, 1.1f), false);
				++Dressed;
			}
			static const TCHAR* const Stand[] = { TEXT("SM_broken-wall12"), TEXT("SM_broken-pillar1") };
			for (const float End : { -1.f, 1.f })
			{
				PlaceMesh(*PAPath(TEXT("Rubble"), Stand[Rng.RandRange(0, 1)]), FVector(W.X + End * Rng.FRandRange(CrossingHalfLength - 500.f, CrossingHalfLength + 200.f), W.Y + Edge * (CrossingHalfWidth + 350.f), 0.f),
					FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Rng.FRandRange(1.f, 1.3f), true);
				++Dressed;
			}
		}
	}
	// (The briefing map's plan loses what was taken away.)
	GTownPrints.RemoveAll([](const FZSTownPrint& P)
	{
		for (const FVector2D& W : { WestCrossing, EastCrossing })
		{
			if (P.Box.Intersect(FBox2D(FVector2D(W.X - CrossingHalfLength, W.Y - CrossingHalfWidth), FVector2D(W.X + CrossingHalfLength, W.Y + CrossingHalfWidth))) && P.Name.IsEmpty())
			{
				return true;
			}
		}
		return false;
	});
	UE_LOG(LogZS, Log, TEXT("War town: two ways through the gate's line opened, at (%.0f, %.0f) and (%.0f, %.0f) m, %.0f m wide - %d pieces taken out of them (%s); %d pieces of rubble along their edges."),
		WestCrossing.X / 100.f, WestCrossing.Y / 100.f, EastCrossing.X / 100.f, EastCrossing.Y / 100.f, CrossingHalfWidth / 50.f, Taken, *FString::Join(What, TEXT(", ")), Dressed);
}

void AZSWarTown::BuildSquareAndPlaza()
{
	FRandomStream Rng(5051947);
	// ---- The market square: houses set back facing it on both sides, a tower on the east side (the town hall's).
	const float SqLen = SquareNorthX - SquareSouthX;
	for (const float Side : { -1.f, 1.f })
	{
		const float Yaw = Side < 0.f ? 0.f : 180.f;
		if (Side < 0.f)
		{
			const FHouse& H = GHouses[0];
			const float S = 1.3f;
			Place(H.Name, SquareSouthX + 200.f - H.MinX * S, -(SquareHalfY + H.MaxY * S), Yaw, 0.f, S);
			++Houses;
			Heap(FVector2D(SquareSouthX + 200.f + (H.MaxX - H.MinX) * S + 600.f, -(SquareHalfY + 600.f)), FMath::Max(800.f, SqLen - (H.MaxX - H.MinX) * S - 400.f), -1.f, Rng, true);
		}
		else
		{
			Place(TEXT("BldgLgSniperTower_A"), (SquareSouthX + SquareNorthX) * 0.5f, SquareHalfY + 1200.f, Yaw, 0.f, 1.15f);
			++Houses;
		}
	}
	// ---- The cathedral, broken, at the street's end, and the plaza before it.
	Place(TEXT("BldgLgBrokenChurch_A"), CathedralX, 0.f, 0.f, 0.f, CathedralScale);
	for (const float Side : { -1.f, 1.f })
	{
		const float Yaw = Side < 0.f ? 0.f : 180.f;
		const FHouse& H = GHouses[Side < 0.f ? 4 : 1];
		const float S = 1.22f;
		Place(H.Name, RowsNorth + 300.f - (Side < 0.f ? H.MinX : -H.MaxX) * S, Side * (PlazaHalfY + H.MaxY * S), Yaw, 0.f, S);
		++Houses;
		const FShell& Sh = GShells[Side < 0.f ? 1 : 0];
		PlaceMesh(*PAPath(TEXT("Buildings"), Sh.Mesh), FVector(RowsNorth + 300.f + (H.MaxX - H.MinX) * S + 400.f + (Side < 0.f ? -Sh.MinX : Sh.MaxX), Side * (PlazaHalfY + 300.f + Sh.MaxY), 0.f),
			FRotator(0.f, Yaw, 0.f), 1.f, true);
		++Shells;
	}
	// The cathedral burns inside: smoke out of its broken roof.
	Fire(FVector(CathedralX + 600.f, 300.f, 300.f), 2.2f, true, 14000.f);
}

void AZSWarTown::BuildCrossStreets()
{
	// Down each cross street, a house or a shell each side for a block, then a heap and a barricade closing it off.
	FRandomStream Rng(31121946);
	for (const float CX : { CrossSouthX, CrossNorthX })
	{
		for (const float Side : { -1.f, 1.f })
		{
			for (const float Bank : { -1.f, 1.f })   // (south and north side of the cross street)
			{
				const float Y0 = Side * (StreetHalfWidth + 2400.f);
				// Fronts to the cross street: yaw 90 faces -X... a house on the street's north bank faces south.
				const float Yaw = Bank > 0.f ? 90.f : 270.f;
				if (Rng.FRand() < 0.6f)
				{
					const FHouse& H = GHouses[Rng.RandRange(0, UE_ARRAY_COUNT(GHouses) - 1)];
					const float S = 1.15f;
					Place(H.Name, CX + Bank * (CrossHalfWidth + H.MaxY * S), Y0 + Side * 1500.f, Yaw, 0.f, S);
					++Houses;
				}
				else
				{
					const FShell& Sh = GShells[Rng.RandRange(0, 2)];
					PlaceMesh(*PAPath(TEXT("Buildings"), Sh.Mesh), FVector(CX + Bank * (CrossHalfWidth + 100.f + Sh.MaxY), Y0 + Side * 1800.f, 0.f), FRotator(0.f, Yaw, 0.f), 1.f, true);
					++Shells;
				}
			}
			// The end of the view down it: a heap across it and a burning wreck of a wagon.
			// (Round 4, zs.War.OpenMap: the heap thrown up on its north bank and the tank traps gone (moved aside they shut the
			// ground behind the rows, the probe showed), so the cross street runs on out of the town - a way round the back of the rows for men and tanks.)
			const bool bOpen = OpenMap();
			Heap(FVector2D(CX + (bOpen ? 1900.f : 0.f), Side * 8200.f), 1600.f, Side, Rng, Rng.FRand() < 0.6f);
			if (!bOpen)
			{
				Place(TEXT("PropBarricades_A"), CX, Side * 6900.f, 0.f);
			}
		}
	}
}

void AZSWarTown::BuildBackBlocks()
{
	// Behind each front row, the next block: gutted shells (the tallest of them), houses, a heap now and then, set
	// on the grid of the old blocks. Then a ring further out, mostly gutted. None in the cross streets (their houses
	// and the way their reinforcements come in), and nothing on the plaza.
	FRandomStream Rng(22061941 + Seed);
	auto ClearOfCross = [](float X, float Margin) { return FMath::Abs(X - CrossSouthX) > Margin && FMath::Abs(X - CrossNorthX) > Margin; };
	static const int32 TallShells[] = { 0, 1, 3, 0 };   // (building9-variation1 twice: five storeys of empty windows)
	for (const float Side : { -1.f, 1.f })
	{
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			const float Y0 = Ring == 0 ? 5300.f : 9300.f;
			const float XEnd = Ring == 0 ? RowsNorth : RowsNorth + 2500.f;
			for (float X = RowsSouth + Rng.FRandRange(0.f, 900.f); X < XEnd; X += Rng.FRandRange(3300.f, 4300.f))
			{
				if (!ClearOfCross(X, Ring == 0 ? 3000.f : 2200.f))
				{
					continue;
				}
				// (Not where the enemy's reinforcements come down.)
				if (FVector2D::Distance(FVector2D(X, Side * Y0), ReinforceNorth) < 3000.f || FVector2D::Distance(FVector2D(X, Side * Y0), ReinforceEast) < 3000.f)
				{
					continue;
				}
				const float Y = Side * (Y0 + Rng.FRandRange(-300.f, 500.f));
				const float Roll = Rng.FRand();
				const float Yaw = Side < 0.f ? 0.f : 180.f;
				if (Roll < (Ring == 0 ? 0.45f : 0.7f))
				{
					const FShell& Sh = GShells[TallShells[Rng.RandRange(0, UE_ARRAY_COUNT(TallShells) - 1)]];
					PlaceMesh(*PAPath(TEXT("Buildings"), Sh.Mesh), FVector(X, Y, 0.f), FRotator(0.f, Yaw + 90.f * Rng.RandRange(0, 3), 0.f), Ring == 0 ? 1.f : Rng.FRandRange(1.f, 1.25f), true);
					++Shells;
					if (Rng.FRand() < 0.35f)
					{
						Fire(FVector(X, Y, 0.f), 1.6f, true, 10000.f);
					}
				}
				else if (Roll < 0.9f)
				{
					const FHouse& H = GHouses[Rng.RandRange(0, UE_ARRAY_COUNT(GHouses) - 1)];
					Place(H.Name, X, Y, Yaw, 0.f, FMath::Clamp(CVarWarHouseScale.GetValueOnGameThread(), 0.8f, 1.6f) * Rng.FRandRange(0.95f, 1.1f));
					++Houses;
				}
				else
				{
					Heap(FVector2D(X, Y), 2200.f, Side, Rng, true);
				}
			}
		}
	}
}

void AZSWarTown::BuildOutskirts()
{
	// South of the gate: what the bombing left of the outer streets - gutted shells standing apart in a field of
	// rubble and shell holes. The squad comes down in the middle of it.
	FRandomStream Rng(8051945 + Seed);
	struct FSpot { float X, Y, Yaw; int32 Shell; };
	const FSpot Spots[] = {
		{ -12400.f, -5200.f, 10.f, 0 }, { -17600.f, -6400.f, 80.f, 1 }, { -21500.f, -3000.f, 0.f, 3 }, { -12900.f, 5400.f, 190.f, 1 },
		{ -18400.f, 6800.f, 260.f, 0 }, { -22600.f, 3600.f, 180.f, 2 }, { -9800.f, -7600.f, 0.f, 4 }, { -9600.f, 7700.f, 180.f, 2 },
		{ -26000.f, -8800.f, 30.f, 0 }, { -25600.f, 9400.f, 300.f, 3 },
	};
	for (const FSpot& S : Spots)
	{
		const FShell& Sh = GShells[S.Shell];
		PlaceMesh(*PAPath(TEXT("Buildings"), Sh.Mesh), FVector(S.X, S.Y, 0.f), FRotator(0.f, S.Yaw, 0.f), 1.f, true);
		++Shells;
	}
	// Ruined small houses and a pillbox among them (the kit's).
	Place(TEXT("BldgMdHideout_A"), -14200.f, 3300.f, 200.f);
	Place(TEXT("BldgSmHideout_A"), -11600.f, -3500.f, 20.f);
	Place(TEXT("BldgSmHideout_A"), -19800.f, 2800.f, 120.f);
	// Heaps across the field (cover on the way up to the gate), some burning.
	const FVector2D HeapAt[] = { FVector2D(-13600.f, -1700.f), FVector2D(-12100.f, 2300.f), FVector2D(-16900.f, -3200.f), FVector2D(-19400.f, 1000.f), FVector2D(-11000.f, -2800.f) };
	for (int32 i = 0; i < UE_ARRAY_COUNT(HeapAt); ++i)
	{
		Heap(HeapAt[i], 1400.f, HeapAt[i].Y < 0.f ? -1.f : 1.f, Rng, i % 2 == 0);
	}
	// Burnt-out tanks in the field and one at the gate.
	Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Sherman.SM_ZS_Sherman"), FVector2D(-14600.f, 1500.f), 35.f, 1.25f, true);
	// (Round 6: the one in front of the drop - "a red tank ... who doesn't fight" - knocked out and burning, unmistakably.)
	if (CVarWarKnockedOut.GetValueOnGameThread() != 0)
	{
		KnockedOutTank(FVector2D(-11300.f, 900.f), 160.f, 1.32f);
	}
	else
	{
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Tiger.SM_ZS_Tiger"), FVector2D(-11300.f, 900.f), 160.f, 1.32f, false);
	}
}

void AZSWarTown::BuildSkyline()
{
	// Beyond the roofs, half lost in the smoke: burnt-out blocks and roofless houses, the tower of a second church,
	// burning. (No high-rises: the pack's steel-frame towers, buildings 8 and 10, read as a modern city. The five-storey
	// blocks no bigger than 1.25: six storeys at most.)
	struct FFar { const TCHAR* Mesh; float X, Y, Yaw, Scale; };
	const FFar Far[] = {
		{ TEXT("SM_building9-variation1"), 31000.f, -12500.f, 20.f, 1.f },
		{ TEXT("SM_building9"), 28000.f, 14000.f, 200.f, 0.9f },
		{ TEXT("SM_building9"), 9000.f, 24000.f, 110.f, 0.85f },
		{ TEXT("SM_building2-variant2"), -4000.f, -25000.f, 290.f, 1.6f },
		{ TEXT("SM_building2-variant1"), 20000.f, -24000.f, 60.f, 1.6f },
		{ TEXT("SM_building9"), 24000.f, 3500.f, 0.f, 1.25f },
		{ TEXT("SM_building9-variation1"), 12000.f, -13500.f, 90.f, 1.25f },
		{ TEXT("SM_building9"), -1500.f, 13000.f, 270.f, 1.25f },
		{ TEXT("SM_building2-variant1"), 4000.f, -9500.f, 0.f, 1.5f },
		{ TEXT("SM_building9-variation1"), -7500.f, -12000.f, 180.f, 1.2f },
		// (The ring of ruins round the old town, so the view ends in buildings and smoke, never open ground.)
		{ TEXT("SM_building9"), 26000.f, -4000.f, 30.f, 1.25f }, { TEXT("SM_building2-variant1"), 25000.f, 9000.f, 200.f, 1.6f },
		{ TEXT("SM_building2-variant1"), 34000.f, 1000.f, 120.f, 1.6f }, { TEXT("SM_building9-variation1"), 16000.f, 14500.f, 250.f, 1.25f },
		{ TEXT("SM_building2-variant1"), 2000.f, 18000.f, 180.f, 1.5f }, { TEXT("SM_building9"), -9000.f, 16500.f, 90.f, 1.25f },
		{ TEXT("SM_building1-variant3"), -18000.f, 15500.f, 0.f, 1.7f }, { TEXT("SM_building9-variation1"), -26000.f, 12500.f, 300.f, 1.2f },
		{ TEXT("SM_building2-variant1"), 16500.f, -16500.f, 10.f, 1.5f }, { TEXT("SM_building9"), -1000.f, -17500.f, 160.f, 1.25f },
		{ TEXT("SM_building2-variant2"), -15000.f, -15500.f, 80.f, 1.7f }, { TEXT("SM_building9"), -24500.f, -13500.f, 40.f, 1.2f },
		{ TEXT("SM_building2-variant2"), -31000.f, -3000.f, 200.f, 1.6f }, { TEXT("SM_building9"), -32000.f, 7000.f, 110.f, 1.25f },
		{ TEXT("SM_building9-variation1"), 22000.f, 20000.f, 45.f, 1.25f }, { TEXT("SM_building2-variant1"), 23000.f, -15000.f, 290.f, 1.5f },
	};
	for (const FFar& F : Far)
	{
		PlaceMesh(*PAPath(TEXT("Buildings"), F.Mesh), FVector(F.X, F.Y, 0.f), FRotator(0.f, F.Yaw, 0.f), F.Scale, false);
	}
	// A second spire to the north-west, and the old farm tower east (the kit's), seen over the roofs.
	Place(TEXT("BldgLgFarmhouse_A"), 21000.f, -6500.f, 30.f, 0.f, 1.5f);
	// The big fires behind the rows: their smoke is what fills the sky.
	if (Smoke)
	{
		const FVector Columns[] = { FVector(26000.f, -9000.f, 0.f), FVector(15000.f, 12000.f, 0.f), FVector(4000.f, -14000.f, 0.f), FVector(-6000.f, 11000.f, 0.f),
			FVector(33000.f, 6000.f, 0.f), FVector(-17000.f, -11000.f, 0.f) };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Columns); ++i)
		{
			const FVector& C = Columns[i];
			Smoke->AddPlume(C + FVector(0.f, 0.f, AZSRaidTerrain::HeightAt(C.X, C.Y) + 400.f), 18000.f + 4000.f * (i % 3), 900.f + 250.f * (i % 2), 0.55f + 0.1f * (i % 3), true, 30);
		}
	}
}

void AZSWarTown::BuildFarRing()
{
	const float Amount = FMath::Clamp(CVarWarFarRing.GetValueOnGameThread(), 0.f, 2.f);
	if (Amount <= 0.f)
	{
		return;
	}
	// (Its own seed: the street's lots are as they were.)
	FRandomStream Rng(14071947 + Seed);
	auto Clear = [](const FBox2D& B)
	{
		for (const FZSTownPrint& P : GTownPrints)
		{
			if (P.Box.Intersect(B))
			{
				return false;
			}
		}
		return true;
	};
	static const int32 Tall[] = { 0, 1, 3, 4, 0 };
	int32 Backs = 0, Far = 0;

	// ---- Behind each heap: the next street's gutted block, standing over the brick (solid: it is in reach) ----
	for (const FVector& Lot : HeapLots)
	{
		const float Side = Lot.Y;
		const FShell& Sh = GShells[Tall[Rng.RandRange(0, UE_ARRAY_COUNT(Tall) - 1)]];
		const float S = Rng.FRandRange(1.f, 1.15f);
		const float Depth = (Sh.MaxY - Sh.MinY) * S;
		for (const float Back : { 2600.f, 3600.f, 4800.f })
		{
			const float CY = Side * (StreetHalfWidth + Back + Depth * 0.5f);
			const FBox2D Box(FVector2D(Lot.X - (Sh.MaxX - Sh.MinX) * S * 0.5f, CY - Depth * 0.5f), FVector2D(Lot.X + (Sh.MaxX - Sh.MinX) * S * 0.5f, CY + Depth * 0.5f));
			// (Not where the enemy's reinforcements come down, nor across a cross street.)
			const bool bInTheWay = FVector2D::Distance(FVector2D(Lot.X, CY), ReinforceNorth) < 3200.f || FVector2D::Distance(FVector2D(Lot.X, CY), ReinforceEast) < 3200.f
				|| FMath::Abs(Lot.X - CrossSouthX) < CrossHalfWidth + (Sh.MaxX - Sh.MinX) * S * 0.5f + 200.f
				|| FMath::Abs(Lot.X - CrossNorthX) < CrossHalfWidth + (Sh.MaxX - Sh.MinX) * S * 0.5f + 200.f;
			if (!bInTheWay && Clear(Box))
			{
				PlaceMesh(*PAPath(TEXT("Buildings"), Sh.Mesh), FVector(Lot.X, CY, 0.f), FRotator(0.f, Side < 0.f ? 0.f : 180.f, 0.f), S, true);
				++Backs;
				++Shells;
				break;
			}
		}
	}

	// ---- The ring: walls of ruins all round, past the back blocks, half lost in the smoke (to look at only) ----
	auto Ruin = [&](float X, float Y, float FaceYaw)
	{
		const FShell& Sh = GShells[Tall[Rng.RandRange(0, UE_ARRAY_COUNT(Tall) - 1)]];
		const float S = Rng.FRandRange(1.15f, 1.55f);
		// (Any side to the town, a little off square, some mirrored and some taller or lower: a review counted three
		// identical towers in a row to the south, all facing the same way.)
		const float Yaw = FaceYaw + 90.f * Rng.RandRange(0, 3) + Rng.FRandRange(-12.f, 12.f);
		if (UStaticMeshComponent* C = PlaceMesh(*PAPath(TEXT("Buildings"), Sh.Mesh), FVector(X, Y, 0.f), FRotator(0.f, Yaw, 0.f), S, false))
		{
			C->SetWorldScale3D(FVector(S * (Rng.FRand() < 0.5f ? -1.f : 1.f), S, S * Rng.FRandRange(0.8f, 1.2f)));
			C->SetCastShadow(false);   // (past the shadows' reach anyway)
			RingParts.Add(C);
			++Far;
		}
	};
	const float Step = 2900.f / Amount;
	for (const float Side : { -1.f, 1.f })
	{
		for (float X = -27500.f; X < 37000.f; X += Step * Rng.FRandRange(0.8f, 1.2f))
		{
			Ruin(X, Side * Rng.FRandRange(13200.f, 15200.f), Side < 0.f ? 0.f : 180.f);
		}
	}
	for (const float EndX : { -29500.f, 38500.f })
	{
		for (float Y = -12000.f; Y <= 12000.f; Y += Step * Rng.FRandRange(0.8f, 1.2f))
		{
			Ruin(EndX + Rng.FRandRange(-900.f, 900.f), Y, EndX < 0.f ? 90.f : 270.f);
		}
	}
	// And more smoke over the ring, so the ruins fade into it rather than end against the sky.
	if (Smoke)
	{
		const FVector Columns[] = { FVector(-20000.f, -14500.f, 0.f), FVector(8000.f, 15000.f, 0.f), FVector(30000.f, -14000.f, 0.f), FVector(-28000.f, 6000.f, 0.f),
			FVector(38000.f, -4000.f, 0.f) };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Columns); ++i)
		{
			const FVector& C = Columns[i];
			Smoke->AddPlume(C + FVector(0.f, 0.f, AZSRaidTerrain::HeightAt(C.X, C.Y) + 400.f), 15000.f + 3000.f * (i % 2), 1000.f, 0.5f, true, 26);
		}
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d gutted blocks behind the heaps, %d ruins in the ring round the town."), Backs, Far);
}

void AZSWarTown::ShowRing(bool bShow)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& C : RingParts)
	{
		if (C.IsValid())
		{
			C->SetVisibility(bShow);
		}
	}
}

void AZSWarTown::BuildDefences()
{
	using namespace ZSWarLayout;
	// ---- The gate: the kit's checkpoint across the street, its bridge over it; sandbags and wire before it.
	AActor* Gate = Place(TEXT("BldgLgCheckpoint_A"), Checkpoint.X, Checkpoint.Y, -90.f);
	if (Gate && OpenMap())
	{
		OpenGateRoad(Gate);
	}
	Place(TEXT("PropSandBags_C"), Checkpoint.X - 1300.f, -650.f, 90.f);
	Place(TEXT("PropSandBags_C"), Checkpoint.X - 1300.f, 900.f, 90.f);
	Place(TEXT("PropSandBags_E"), Checkpoint.X - 2200.f, -2300.f, 0.f);
	Place(TEXT("PropSandBags_E"), Checkpoint.X - 2100.f, 2400.f, 180.f);
	Place(TEXT("PropMachineGun_A"), Checkpoint.X - 1360.f, -650.f, 180.f, 118.f);
	// (Sandbags, not the kit's plank barricades: from the drop zone those read as big slabs leaning on nothing.)
	Place(TEXT("PropSandBags_E"), Checkpoint.X - 3400.f, -1400.f, 80.f);
	Place(TEXT("PropSandBags_E"), Checkpoint.X - 3600.f, 1500.f, 100.f);
	Place(TEXT("BldgSmBunker_A"), Checkpoint.X - 600.f, -3400.f, 0.f);
	Place(TEXT("BldgSmBunker_A"), Checkpoint.X - 500.f, 3300.f, 180.f);

	// ---- The flak guns on the square, in sandbag rings.
	Flak.Add(Place(TEXT("PropAACannon_A"), FlakA.X, FlakA.Y, 25.f));
	Flak.Add(Place(TEXT("PropAAGun_A"), FlakB.X, FlakB.Y, -60.f));
	Place(TEXT("PropSandBags_C"), FlakA.X - 650.f, FlakA.Y + 150.f, 90.f);
	Place(TEXT("PropSandBags_D"), FlakA.X + 650.f, FlakA.Y - 100.f, 95.f);
	Place(TEXT("PropSandBags_B"), FlakB.X - 420.f, FlakB.Y, 90.f);
	Place(TEXT("PropSandBags_B"), FlakB.X, FlakB.Y - 420.f, 0.f);

	// ---- Barricades and positions up the street: tank traps, sandbags, a gun at each cross street.
	// (Round 4, zs.War.OpenMap: the tank traps across the middle of the street were the cutoff - their tank and ours
	// could never meet, and men caught in the steel - now pushed to the kerb, and the guns' sandbags off the middle.)
	const bool bOpen = OpenMap();
	Place(TEXT("PropBarricades_A"), CrossSouthX - (bOpen ? 1100.f : 200.f), bOpen ? -880.f : -600.f, 0.f);
	Place(TEXT("PropSandBags_C"), CrossSouthX + 900.f, bOpen ? 820.f : 350.f, 0.f);
	Place(TEXT("PropMachineGun_A"), CrossSouthX + 950.f, bOpen ? 820.f : 350.f, 0.f, 118.f);
	Place(TEXT("PropBarricades_A"), CrossNorthX - (bOpen ? 1100.f : 300.f), bOpen ? 880.f : 500.f, 10.f);
	Place(TEXT("PropSandBags_E"), CrossNorthX + 1400.f, bOpen ? -880.f : -500.f, 90.f);
	Place(TEXT("PropSandBags_C"), RowsNorth - 600.f, bOpen ? -820.f : -300.f, 0.f);
	Place(TEXT("PropSandBags_A"), RowsNorth + 900.f, 1800.f, 20.f);
	Place(TEXT("PropSandBags_A"), RowsNorth + 2600.f, -2000.f, 160.f);

	// ---- Ammunition: at the gate, on the square, at the north cross street.
	const FVector2D Ammo[] = { FVector2D(Checkpoint.X + 900.f, -800.f), FVector2D(-300.f, 1500.f), FVector2D(CrossNorthX + (OpenMap() ? 900.f : 300.f), -900.f) };   // (round 4: the north one off the cross street's tank lane)
	for (const FVector2D& A : Ammo)
	{
		Place(TEXT("PropWoodenCrates_A"), A.X, A.Y, 90.f);
		Place(TEXT("PropAmmoBox_A"), A.X + 60.f, A.Y + 70.f, 15.f, 48.f);
		Place(TEXT("PropAmmoBox_A"), A.X - 40.f, A.Y + 90.f, -20.f, 48.f);
		Place(TEXT("PropAmmoBox_A"), A.X + 10.f, A.Y - 60.f, 80.f, 48.f);
		AmmoPoints.Add(FVector(A.X, A.Y, AZSRaidTerrain::HeightAt(A.X, A.Y) + 40.f));
	}
}

void AZSWarTown::BuildStreetLife()
{
	using namespace ZSWarLayout;
	// What a street fought over for a week has in it: burnt tanks, carts, lamp posts (some down), crates.
	// (Round 4, zs.War.OpenMap: the wrecks and carts that lay across the middle of the street - one Tiger square across
	// it - now pushed to the kerbs and lined up along it, so the middle 10 m is a lane the tanks can fight down.)
	if (OpenMap())
	{
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Tiger.SM_ZS_Tiger"), FVector2D(-2200.f, -770.f), 184.f, 1.32f, true);
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Sherman.SM_ZS_Sherman"), FVector2D(1600.f, -1500.f), 20.f, 1.25f, false);
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Tiger.SM_ZS_Tiger"), FVector2D(9300.f, -790.f), 178.f, 1.32f, true);
		Place(TEXT("PropBrokenwagon_A"), -6700.f, -890.f, 4.f);
		Place(TEXT("PropWagon_A"), 4300.f, 900.f, 5.f);
		Place(TEXT("PropBrokenwagon_A"), 10600.f, 900.f, 176.f);
	}
	else
	{
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Tiger.SM_ZS_Tiger"), FVector2D(-3200.f, 600.f), 98.f, 1.32f, true);
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Sherman.SM_ZS_Sherman"), FVector2D(2300.f, -900.f), 70.f, 1.25f, false);
		Wreck(TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_Tiger.SM_ZS_Tiger"), FVector2D(9300.f, -500.f), 262.f, 1.32f, true);
		Place(TEXT("PropBrokenwagon_A"), -6700.f, -700.f, 30.f);
		Place(TEXT("PropWagon_A"), 4300.f, 750.f, 5.f);
		Place(TEXT("PropBrokenwagon_A"), 10600.f, 800.f, 110.f);
	}
	Place(TEXT("PropStackedCrates_A"), -1100.f, -2200.f, 2.f);
	Place(TEXT("PropBarrels_A"), 2800.f, 2300.f, 0.f);
	Place(TEXT("PropWoodenCrates_B"), 7800.f, 800.f, 30.f);
	Place(TEXT("PropBike_A"), -2000.f, -900.f, 95.f);
	Place(TEXT("PropStretcher_A"), -400.f, 2600.f, 40.f);
	for (float X = RowsSouth + 900.f; X < RowsNorth; X += 2600.f)
	{
		if (FMath::Abs(X - CrossSouthX) < 1200.f || FMath::Abs(X - CrossNorthX) < 1200.f) { continue; }
		Place(TEXT("PropLampPost_A"), X, -(StreetHalfWidth - 160.f), 0.f);
		Place(TEXT("PropLampPost_A"), X + 1300.f, StreetHalfWidth - 160.f, 180.f);
	}
	// Small fires along the street: burning debris, a cart.
	const FVector Small[] = { FVector(-7200.f, 650.f, 0.f), FVector(-2100.f, -800.f, 0.f), FVector(3700.f, -650.f, 0.f), FVector(8100.f, 700.f, 0.f), FVector(12300.f, 1500.f, 0.f),
		FVector(-12900.f, -980.f, 0.f), FVector(-17200.f, 2400.f, 0.f), FVector(500.f, 3600.f, 0.f) };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Small); ++i)
	{
		Fire(Small[i], 0.6f + 0.15f * (i % 3), i % 2 == 0, 3500.f);
	}
}

static TAutoConsoleVariable<float> CVarWarStreetCover(TEXT("zs.War.StreetCover"), 1.f,
	TEXT("1947 town: staggered cover up the street, on the square and over the open ground from the drop - sandbag walls, tank traps, crates, carts - each side in turn, a lane down the middle kept for the tanks (0 = off; 0.5 = half as much). Read when the town is built."));

AActor* AZSWarTown::PlaceCover(const TCHAR* Name, float X, float Y, float Yaw, float LaneHalf)
{
	// Nothing already standing there (a heap, a house front, a car, the sandbags at the gate)...
	const float Z = AZSRaidTerrain::HeightAt(X, Y);
	for (const ZSWarLayout::FCrater& C : ZSWarLayout::Craters())
	{
		if (FVector2D::Distance(FVector2D(X, Y), FVector2D(C.X, C.Y)) < C.Radius * 0.8f)
		{
			return nullptr;
		}
	}
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarCover), false, this);
	// (A box held 60 cm off the ground: a sphere reaching below it met the ground itself, and every piece was refused.)
	if (GetWorld()->OverlapAnyTestByObjectType(FVector(X, Y, Z + 115.f), FQuat::Identity, Solid, FCollisionShape::MakeBox(FVector(110.f, 110.f, 50.f)), Q))
	{
		++CoverNoRoom;
		return nullptr;
	}
	AActor* A = Place(Name, X, Y, Yaw);
	if (!A)
	{
		return nullptr;
	}
	// ...and never into the tanks' lane down the middle of the street.
	const FBox B = A->GetComponentsBoundingBox(true);
	if (LaneHalf > 0.f && B.Min.Y < LaneHalf && B.Max.Y > -LaneHalf)
	{
		++CoverInLane;
		Parts.Remove(A);
		--Built;
		A->Destroy();
		return nullptr;
	}
	++CoverPieces;
	return A;
}

void AZSWarTown::BuildStreetCover()
{
	using namespace ZSWarLayout;
	const float Amount = FMath::Clamp(CVarWarStreetCover.GetValueOnGameThread(), 0.f, 2.f);
	if (Amount <= 0.f)
	{
		return;
	}
	// The owner, 20 Dec: the first map more strategic - more cover, less open ground. The street had a few sandbags at the
	// gate and a gun at each cross street, and long bare stretches between: now something to run to every ten metres or
	// so, a side at a time, so you leapfrog up it. Walls stand across the street (they stop fire coming down it from the
	// garrison); a lane of 4.4 m stays clear in the middle, where the tanks drive.
	FRandomStream Rng(1947);
	// (Round 4, zs.War.OpenMap: 5 m each side of the middle, not 2.2 - a tank is 3.6 m wide and the walls reached into its way.)
	const float Lane = OpenMap() ? 500.f : 220.f;
	const TCHAR* Walls[] = { TEXT("PropSandBags_A"), TEXT("PropSandBags_B"), TEXT("PropSandBags_C"), TEXT("PropSandBags_D"), TEXT("PropSandBags_B") };
	const TCHAR* Low[] = { TEXT("PropBarricades_A"), TEXT("PropStackedCrates_A"), TEXT("PropWoodenCrates_A"), TEXT("PropBrokenwagon_A"), TEXT("PropWoodenCrates_B"), TEXT("PropBarrels_A") };
	const float Step = 1000.f / Amount;
	int32 Side = 1;
	for (float X = Checkpoint.X + 1700.f; X < RowsNorth - 500.f; X += Step * Rng.FRandRange(0.85f, 1.15f))
	{
		const bool bSquare = X > -1600.f && X < 3000.f;
		const float Half = bSquare ? 2600.f : StreetHalfWidth;
		Side = -Side;
		// Two pieces on the square (it is wide), one in the street, each between the lane and the house fronts.
		for (int32 n = 0; n < (bSquare ? 2 : 1); ++n)
		{
			const float S = n == 0 ? Side : -Side;
			const float Y = S * Rng.FRandRange(Lane + 330.f, Half - 330.f);
			const bool bWall = Rng.FRand() < 0.6f;
			const TCHAR* Name = bWall ? Walls[Rng.RandRange(0, UE_ARRAY_COUNT(Walls) - 1)] : Low[Rng.RandRange(0, UE_ARRAY_COUNT(Low) - 1)];
			const float Yaw = bWall ? 90.f + Rng.FRandRange(-14.f, 14.f) : Rng.FRandRange(0.f, 360.f);
			if (!PlaceCover(Name, X + Rng.FRandRange(-150.f, 150.f), Y, Yaw, Lane))
			{
				// (Something there already, or it reached into the lane: a smaller piece a little further out.)
				PlaceCover(Low[Rng.RandRange(0, 2)], X + 220.f, S * FMath::Min(FMath::Abs(Y) + 250.f, Half - 250.f), Rng.FRandRange(0.f, 360.f), Lane);
			}
		}
	}
	// The open ground from the drop to the gate: shell holes, and a few walls and carts to cross it by.
	for (int32 i = 0; i < FMath::RoundToInt32(9 * Amount); ++i)
	{
		const float X = FMath::Lerp(DropZone.X + 900.f, Checkpoint.X - 1500.f, (i + Rng.FRandRange(0.2f, 0.8f)) / (9.f * Amount));
		const float Y = (i % 2 == 0 ? 1.f : -1.f) * Rng.FRandRange(500.f, 2600.f);
		const bool bWall = Rng.FRand() < 0.55f;
		PlaceCover(bWall ? Walls[Rng.RandRange(0, UE_ARRAY_COUNT(Walls) - 1)] : Low[Rng.RandRange(0, UE_ARRAY_COUNT(Low) - 1)], X, Y,
			bWall ? 90.f + Rng.FRandRange(-20.f, 20.f) : Rng.FRandRange(0.f, 360.f), 0.f);
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d pieces of cover up the street, on the square and across the open ground (%d spots taken already, %d reached into the tanks' lane)."), CoverPieces, CoverNoRoom, CoverInLane);
}

bool AZSWarTown::Car(const TCHAR* Name, const FVector2D& At, float Yaw, int32 State)
{
	// (The pack's cars stand on their wheels at 0, centred, their fronts toward -X: Tools/Import/import_bionic_cars.py.)
	const FString Path = FString::Printf(TEXT("/Game/ZS_Imported/Bionic47/Cars/%s/SM_B47_Car_%s.SM_B47_Car_%s"), Name, Name, Name);
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!SM)
	{
		return false;
	}
	const FVector E = SM->GetBoundingBox().GetExtent();
	for (const ZSWarLayout::FCrater& C : ZSWarLayout::Craters())
	{
		if (FVector2D::Distance(At, FVector2D(C.X, C.Y)) < C.Radius + E.X)
		{
			return false;
		}
	}
	// Not into a house front, a heap, the sandbags, a lamp post or another car (the box held 40 cm off the street).
	const float Z = AZSRaidTerrain::HeightAt(At.X, At.Y);
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	Solid.AddObjectTypesToQuery(ECC_PhysicsBody);
	if (GetWorld()->OverlapAnyTestByObjectType(FVector(At.X, At.Y, Z + 40.f + E.Z * 0.8f), FRotator(0.f, Yaw, 0.f).Quaternion(), Solid,
		FCollisionShape::MakeBox(FVector(E.X * 0.97f, E.Y * 0.97f, E.Z * 0.8f))))
	{
		return false;
	}
	// A burnt-out one sits lower on its rims, a little askew.
	const FRandomStream Rng(int32(At.X * 7.f + At.Y * 13.f));
	const FRotator Rot(State > 0 ? Rng.FRandRange(-1.5f, 1.5f) : 0.f, Yaw, State > 0 ? Rng.FRandRange(-2.f, 2.f) : 0.f);
	UStaticMeshComponent* C = PlaceMesh(*Path, FVector(At.X, At.Y, State > 0 ? -9.f : -2.f), Rot, 1.f, true);
	if (!C)
	{
		return false;
	}
	C->bCastDynamicShadow = true;
	if (State > 0)
	{
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance(i))
			{
				MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.27f, 0.25f, 0.23f, 1.f));
			}
		}
	}
	if (State == 2)
	{
		Fire(FVector(At.X, At.Y, Z + E.Z * 0.9f), 0.8f, true, 5000.f);
	}
	return true;
}

void AZSWarTown::Vehicles()
{
	using namespace ZSWarLayout;
	const float Amount = FMath::Clamp(CVarWarCars.GetValueOnGameThread(), 0.f, 3.f);
	if (Amount <= 0.f)
	{
		return;
	}
	int32 Made = 0, Tried = 0, Burning = 0;
	auto Put = [&](const TCHAR* Name, const FVector2D& At, float Yaw, int32 State)
	{
		++Tried;
		if (State == 2 && Burning >= 4)
		{
			State = 1;   // (a few fires among them: each is a light and a column of smoke)
		}
		if (Car(Name, At, Yaw, State))
		{
			++Made;
			Burning += State == 2 ? 1 : 0;
		}
	};
	// The military vehicles, where the fighting left them.
	// (Round 4, zs.War.OpenMap: the armoured car and the truck pulled in to the kerb, out of the cross streets' middles.)
	Put(TEXT("SixWheelArmouredCar"), FVector2D(CrossSouthX + (OpenMap() ? -430.f : 120.f), -2600.f), OpenMap() ? 92.f : 70.f, 2);
	Put(TEXT("HalftrackScout"), FVector2D(SquareSouthX + 600.f, -2700.f), 15.f, 1);
	Put(TEXT("CargoTruck"), FVector2D(CrossNorthX + (OpenMap() ? 460.f : 380.f), -3700.f), 92.f, 0);
	Put(TEXT("ArmouredStaffCar"), FVector2D(LandingZone.X + 900.f, -2500.f), 160.f, 0);
	Put(TEXT("AssaultJeep"), FVector2D(Checkpoint.X - 2700.f, 2100.f), 35.f, 1);
	// Civilian cars at the kerbs of the main street, parked on the right as they drive here (the east side facing
	// north, the west side south); more or less straight, the odd one slewed.
	static const TCHAR* const Civil[] = { TEXT("SedanFastback"), TEXT("CoupeClub"), TEXT("TaxiSaloon"), TEXT("PickupTruck"), TEXT("ConvertibleLimo") };
	FRandomStream Rng(19470520 + Seed);
	auto Pick = [&]() { return Civil[Rng.RandRange(0, UE_ARRAY_COUNT(Civil) - 1)]; };
	auto Roll = [&]() { const float R = Rng.FRand(); return R < 0.1f ? 2 : R < 0.38f ? 1 : 0; };
	for (float X = RowsSouth + 500.f; X < RowsNorth - 300.f; X += Rng.FRandRange(1100.f, 1900.f) / Amount)
	{
		if (FMath::Abs(X - CrossSouthX) < 1000.f || FMath::Abs(X - CrossNorthX) < 1000.f || (X > SquareSouthX - 300.f && X < SquareNorthX + 300.f))
		{
			continue;
		}
		for (const float Side : { -1.f, 1.f })
		{
			if (Rng.FRand() < 0.5f)
			{
				// (Kept out past 8.6 m: the tanks come up the middle of the street.)
				const float Y = Side * (StreetHalfWidth - Rng.FRandRange(270.f, 290.f));
				const float Slew = Rng.FRand() < 0.2f ? Rng.FRandRange(-12.f, 12.f) : Rng.FRandRange(-3.f, 3.f);
				Put(Pick(), FVector2D(X + Rng.FRandRange(-200.f, 200.f), Y), (Side > 0.f ? 180.f : 0.f) + Slew, Roll());
			}
		}
	}
	// Along the cross streets (heading east on the south side, west on the north), clear of their middles.
	for (const float CX : { CrossSouthX, CrossNorthX })
	{
		for (const float Side : { -1.f, 1.f })
		{
			for (float D = 1700.f; D < 5800.f; D += Rng.FRandRange(1200.f, 1700.f) / Amount)
			{
				if (Rng.FRand() < 0.5f)
				{
					const float Kerb = Rng.FRand() < 0.5f ? -1.f : 1.f;
					Put(Pick(), FVector2D(CX + Kerb * (CrossHalfWidth - 210.f), Side * D), (Kerb < 0.f ? -90.f : 90.f) + Rng.FRandRange(-4.f, 4.f), Roll());
				}
			}
		}
	}
	// Round the edges of the square, pushed out of the way.
	for (int32 i = 0; i < FMath::RoundToInt32(4.f * Amount); ++i)
	{
		const float Side = i % 2 ? 1.f : -1.f;
		Put(Pick(), FVector2D(Rng.FRandRange(SquareSouthX + 400.f, SquareNorthX - 400.f), Side * (SquareHalfY - Rng.FRandRange(250.f, 450.f))),
			Rng.FRandRange(0.f, 360.f), Roll());
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d cars and military vehicles (%d burning); %d places left empty (something already there)."), Made, Burning, Tried - Made);
}

void AZSWarTown::LooseProps()
{
	using namespace ZSWarLayout;
	const float Amount = FMath::Clamp(CVarWarLoose.GetValueOnGameThread(), 0.f, 3.f);
	if (Amount <= 0.f)
	{
		return;
	}
	struct FKind { const TCHAR* Piece; bool bWood; };
	static const FKind Kinds[] = {
		{ TEXT("BldgLgBrokenChurch_A_CratesA"), true }, { TEXT("BldgLgBrokenChurch_A_CratesB"), true }, { TEXT("BldgLgBrokenChurch_A_CratesC"), true },
		{ TEXT("BldgLgBrokenChurch_A_CratesD"), true }, { TEXT("BldgLgBrokenChurch_A_AmmoBoxA"), true }, { TEXT("BldgLgBrokenChurch_A_AmmoBoxB"), true },
		{ TEXT("BldgLgBrokenChurch_A_AmmoBoxC"), true }, { TEXT("BldgLgBrokenChurch_A_AmmoBoxE"), true },
		{ TEXT("BldgLgCheckpoint_A_BarrelA"), false }, { TEXT("BldgLgCheckpoint_A_BarrelB"), false },
	};
	TArray<TPair<UStaticMesh*, bool>> Loose;
	for (const FKind& K : Kinds)
	{
		const FString Path = FString::Printf(TEXT("/Game/worldwartwo/Geometries/KB3D_WWT_%s.KB3D_WWT_%s"), K.Piece, K.Piece);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (M && M->GetBoundingBox().GetSize().GetMax() < 190.f && M->GetBoundingBox().GetSize().Z > 12.f)
		{
			Loose.Add({ M, K.bWood });
		}
	}
	if (Loose.IsEmpty())
	{
		return;
	}
	FRandomStream Rng(19470915 + Seed);
	TArray<FVector2D> Spots;
	// Along the house fronts of the main street (not where their tank comes down the north cross street).
	for (float X = RowsSouth + 300.f; X < RowsNorth - 300.f; X += Rng.FRandRange(520.f, 1150.f) / Amount)
	{
		if (FMath::Abs(X - CrossNorthX) < 1100.f || FMath::Abs(X - CrossSouthX) < 800.f)
		{
			continue;
		}
		for (const float Side : { -1.f, 1.f })
		{
			if (Rng.FRand() < 0.45f)
			{
				Spots.Add(FVector2D(X + Rng.FRandRange(-150.f, 150.f), Side * (StreetHalfWidth - Rng.FRandRange(170.f, 380.f))));
			}
		}
	}
	// By the flak guns' emplacements, and outside the gate.
	for (const FVector2D& G : { FlakA, FlakB })
	{
		for (int32 i = 0; i < 4; ++i)
		{
			Spots.Add(G + FVector2D(Rng.FRandRange(-420.f, 420.f), Rng.FRandRange(-420.f, 420.f)).GetSafeNormal() * Rng.FRandRange(330.f, 520.f));
		}
	}
	for (int32 i = 0; i < 5; ++i)
	{
		Spots.Add(Checkpoint + FVector2D(Rng.FRandRange(-950.f, -450.f), (i % 2 ? 1.f : -1.f) * Rng.FRandRange(720.f, 980.f)));
	}
	int32 Made = 0, Skipped = 0;
	FActorSpawnParameters P;
	P.Owner = this;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	Solid.AddObjectTypesToQuery(ECC_PhysicsBody);
	for (const FVector2D& S : Spots)
	{
		const int32 Stack = Rng.FRand() < 0.22f ? 2 : 1;
		float Z = AZSRaidTerrain::HeightAt(S.X, S.Y);
		const float Yaw = Rng.FRandRange(0.f, 360.f);
		for (int32 k = 0; k < Stack; ++k)
		{
			const TPair<UStaticMesh*, bool>& M = Loose[Rng.RandRange(0, Loose.Num() - 1)];
			const FBox B = M.Key->GetBoundingBox();
			// (Not inside a heap of rubble, the sandbags or another crate: it would sit there asleep and be flung out
			// the moment a round woke it.)
			if (k == 0 && GetWorld()->OverlapAnyTestByObjectType(FVector(S.X, S.Y, Z + B.GetExtent().Z + 8.f), FRotator(0.f, Yaw, 0.f).Quaternion(), Solid,
				FCollisionShape::MakeBox(B.GetExtent() * 0.85f)))
			{
				++Skipped;
				break;
			}
			if (AZSLooseProp* Prop = GetWorld()->SpawnActor<AZSLooseProp>(AZSLooseProp::StaticClass(), FVector(S.X, S.Y, Z + B.GetExtent().Z + 2.f),
				FRotator(0.f, Yaw + Rng.FRandRange(-15.f, 15.f), 0.f), P))
			{
				Prop->Setup(M.Key, 1.f, M.Value);
				Parts.Add(Prop);
				++Made;
			}
			Z += B.GetSize().Z + 1.f;
		}
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d loose crates, boxes and barrels (rigid bodies); %d places left empty (something already there)."), Made, Skipped);
}

void AZSWarTown::Wires()
{
	using namespace ZSWarLayout;
	// Tram and telephone wire still slung across the street from the house fronts, sagging; some of it down.
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Cable.M_ZS_Cable"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cyl)
	{
		return;
	}
	UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	H->SetStaticMesh(Cyl);
	if (Mat) { H->SetMaterial(0, Mat); }
	H->SetMobility(EComponentMobility::Static);
	H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	H->SetCanEverAffectNavigation(false);
	H->SetCastShadow(true);
	H->SetupAttachment(GetRootComponent());
	H->RegisterComponent();
	Scattered.Add(TEXT("Wires"), H);
	auto Span = [&](const FVector& A, const FVector& B, float Sag)
	{
		const int32 Segs = 14;
		FVector Prev = A;
		for (int32 i = 1; i <= Segs; ++i)
		{
			const float T = float(i) / Segs;
			FVector P = FMath::Lerp(A, B, T);
			P.Z -= Sag * 4.f * T * (1.f - T);
			const FVector D = P - Prev;
			const float Len = D.Size();
			// (The engine cylinder is 100 tall along Z, 100 across.)
			H->AddInstance(FTransform(FRotationMatrix::MakeFromZ(D / Len).Rotator(), (P + Prev) * 0.5f, FVector(0.025f, 0.025f, Len / 100.f)), true);
			Prev = P;
		}
	};
	FRandomStream Rng(1201);
	for (float X = RowsSouth + 1200.f; X < RowsNorth; X += Rng.FRandRange(1300.f, 2600.f))
	{
		if (X > SquareSouthX - 300.f && X < SquareNorthX + 300.f) { continue; }
		const float Z1 = Rng.FRandRange(850.f, 1250.f), Z2 = Rng.FRandRange(850.f, 1250.f);
		const float Skew = Rng.FRandRange(-500.f, 500.f);
		if (Rng.FRand() < 0.78f)
		{
			Span(FVector(X, -StreetHalfWidth + 40.f, Z1), FVector(X + Skew, StreetHalfWidth - 40.f, Z2), Rng.FRandRange(120.f, 260.f));
		}
		else
		{
			// Down: hanging from a front to its foot, then lying out across the mud. (Strung straight from the
			// bracket to the middle of the street, a review read it as a black rod across the picture.)
			const float S = Rng.FRand() < 0.5f ? -1.f : 1.f;
			const FVector Top(X, S * (StreetHalfWidth - 40.f), Z1);
			const FVector Foot(X + Skew * 0.15f, S * (StreetHalfWidth - 160.f), 6.f);
			const FVector Bend(X + Skew * 0.6f, S * (StreetHalfWidth * 0.45f), 5.f);
			Span(Top, Foot, 0.f);
			Span(Foot, Bend, 0.f);
			Span(Bend, FVector(X + Skew, -S * 150.f, 5.f), 0.f);
		}
	}
}

void AZSWarTown::Water()
{
	// Still water in the deeper shell holes: a dark mirror at the bottom of the bowl.
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Water.M_ZS_Water"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (const FCrater& C : Craters())
	{
		if (C.Depth < 100.f)
		{
			continue;
		}
		// The bowl's depth at a radius R is Depth * (1 - (R/Radius)^2)^2: water filled to 40% of the depth.
		const float Level = AZSRaidTerrain::HeightAt(C.X, C.Y) + C.Depth * 0.4f;
		const float R = C.Radius * FMath::Sqrt(FMath::Max(0.f, 1.f - FMath::Sqrt(0.6f)));
		if (UStaticMeshComponent* W = PlaceMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), FVector(C.X, C.Y, Level), FRotator::ZeroRotator, 1.f, false, false))
		{
			W->SetWorldScale3D(FVector(R * 2.f / 100.f, R * 2.f / 100.f, 0.002f));
			W->SetCastShadow(false);
			if (Mat) { W->SetMaterial(0, Mat); }
		}
	}
}

void AZSWarTown::ScatterDebris()
{
	using namespace ZSWarLayout;
	const float Amount = FMath::Clamp(CVarWarDebris.GetValueOnGameThread(), 0.f, 3.f);
	if (Amount <= 0.f)
	{
		return;
	}
	// Loose brick and broken block thick along the house fronts and through the outskirts, thinning to the street's
	// middle (kept clear). No collision: they are what you walk over.
	FRandomStream Rng(77 + Seed);
	static const TCHAR* Small[] = { TEXT("SM_brick1"), TEXT("SM_broken-block1"), TEXT("SM_broken-block2"), TEXT("SM_broken-block3"), TEXT("SM_broken-block6"),
		TEXT("SM_broken-block7"), TEXT("SM_concrete-block"), TEXT("SM_concrete1") };
	static const TCHAR* Mid[] = { TEXT("SM_concrete-rock1"), TEXT("SM_concrete-rock3"), TEXT("SM_concrete-rock4"), TEXT("SM_concrete-rock5"), TEXT("SM_broken-wall3"),
		TEXT("SM_broken-wall6"), TEXT("SM_broken-wall8"), TEXT("SM_broken-wall10") };
	const int32 Count = FMath::RoundToInt32(5200 * Amount);
	for (int32 i = 0; i < Count; ++i)
	{
		float X, Y;
		if (Rng.FRand() < 0.6f)
		{
			// Along the fronts.
			X = Rng.FRandRange(RowsSouth - 2000.f, CathedralX - 1500.f);
			const float S = Rng.FRand() < 0.5f ? -1.f : 1.f;
			Y = S * (StreetHalfWidth - FMath::Pow(Rng.FRand(), 1.8f) * 900.f);
		}
		else
		{
			X = Rng.FRandRange(-24000.f, -8500.f);
			Y = Rng.FRandRange(-9000.f, 9000.f);
		}
		if (IsKeptClear(X, Y) || Rubble(X, Y) < 0.2f)
		{
			continue;
		}
		const bool bBig = Rng.FRand() < 0.12f;
		const TCHAR* Piece = bBig ? Mid[Rng.RandRange(0, UE_ARRAY_COUNT(Mid) - 1)] : Small[Rng.RandRange(0, UE_ARRAY_COUNT(Small) - 1)];
		Scatter(*PAPath(TEXT("Rubble"), Piece), FVector(X, Y, bBig ? -12.f : -3.f), FRotator(Rng.FRandRange(-25.f, 25.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-25.f, 25.f)),
			bBig ? Rng.FRandRange(0.5f, 1.f) : Rng.FRandRange(0.8f, 2.2f));
	}
}

static TAutoConsoleVariable<int32> CVarWarPlazaClutter(TEXT("zs.War.PlazaClutter"), 1,
	TEXT("1947: the open ground between the drop zone and the gate gets rubble spreads, wire, a wagon, barrels and crates (0 = bare, as it was). Read when the map is built."));

void AZSWarTown::PlazaClutter()
{
	if (CVarWarPlazaClutter.GetValueOnGameThread() == 0)
	{
		return;
	}
	// Placed by hand round what is already there (the two wrecks, the craters, the sandbags and barricades before the
	// gate), and off the way from the drop zone to the gate (Y about -700..300): the flat spreads and the wire have no
	// collision (walked over, as the loose brick is); the wagon, barrels and crates are solid, well off the way.
	struct FPiece { const TCHAR* Kit; const TCHAR* Folder; const TCHAR* Mesh; float X, Y, Yaw, Scale; bool bSolid; };
	static const FPiece Pieces[] = {
		{ TEXT("DebrisK"), nullptr, nullptr, -14700.f, -1700.f, 20.f, 1.f, false },
		{ TEXT("DebrisF"), nullptr, nullptr, -12700.f, 2300.f, 70.f, 1.f, false },
		{ TEXT("DebrisL"), nullptr, nullptr, -15300.f, 1000.f, 140.f, 1.f, false },
		{ TEXT("DebrisL"), nullptr, nullptr, -13600.f, -300.f, 75.f, 1.f, false },
		{ TEXT("DebrisD"), nullptr, nullptr, -12900.f, -2400.f, 200.f, 1.f, false },
		{ TEXT("DebrisM"), nullptr, nullptr, -12300.f, -1000.f, 95.f, 1.f, false },
		{ TEXT("DebrisC"), nullptr, nullptr, -15600.f, -2300.f, 30.f, 1.f, false },
		{ nullptr, TEXT("Rubble"), TEXT("SM_debris2"), -13000.f, -3200.f, 10.f, 1.f, false },
		{ nullptr, TEXT("Rubble"), TEXT("SM_rubble3"), -14000.f, 2700.f, 120.f, 1.f, false },
		{ TEXT("DebrisJ"), nullptr, nullptr, -14300.f, -1200.f, 35.f, 1.f, false },   // (the pack's steel beam stood on end, a black slab)
		{ nullptr, TEXT("Fence"), TEXT("SM_barbed-wire2"), -13000.f, -2000.f, 80.f, 1.f, false },
		{ nullptr, TEXT("Fence"), TEXT("SM_barbed-wire2"), -12900.f, 1900.f, 100.f, 1.f, false },
		{ nullptr, TEXT("Fence"), TEXT("SM_barbed-wire-demaged"), -14400.f, 2700.f, 10.f, 1.f, false },
	};
	int32 N = 0;
	for (const FPiece& P : Pieces)
	{
		const FString Path = P.Kit ? KBDebris(P.Kit) : PAPath(P.Folder, P.Mesh);
		N += PlaceMesh(*Path, FVector(P.X, P.Y, -4.f), FRotator(0.f, P.Yaw, 0.f), P.Scale, P.bSolid) ? 1 : 0;
	}
	N += Place(TEXT("PropBrokenwagon_A"), -15200.f, 2400.f, 60.f) ? 1 : 0;
	N += Place(TEXT("PropBarrels_A"), -15000.f, -2900.f, 25.f) ? 1 : 0;
	N += Place(TEXT("PropWoodenCrates_A"), -12500.f, -2750.f, 80.f) ? 1 : 0;
	UE_LOG(LogZS, Log, TEXT("War town: %d pieces on the open ground before the gate."), N);
}

static TAutoConsoleVariable<int32> CVarWarGroundScars(TEXT("zs.War.GroundScars"), 90,
	TEXT("1947, round 6: how many blast scorches are burnt into the main street, the square and the open ground before the gate when the town is built (dark decals, a flat spread of brick by some of the big ones; nothing to trip on). 0 = none, as before. Read when the map is built."));

void AZSWarTown::GroundScars()
{
	using namespace ZSWarLayout;
	const int32 Count = FMath::Clamp(CVarWarGroundScars.GetValueOnGameThread(), 0, 400);
	UMaterialInterface* Scorch = Count > 0 ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Scorch.M_ZS_Scorch"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (!Scorch)
	{
		return;
	}
	// (The street was swept-looking: a whole war fought over it and not a mark on the cobbles or the open ground. Shell
	// and grenade scorches, a few overlapping, most of them off the middle where the fighting hugged the kerbs.)
	FRandomStream Rng(4711 + Seed);
	static const TCHAR* const Spreads[] = { TEXT("DebrisK"), TEXT("DebrisF"), TEXT("DebrisL"), TEXT("DebrisD") };
	int32 N = 0, Spread = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		float X, Y;
		const float Where = Rng.FRand();
		if (Where < 0.3f)
		{
			X = Rng.FRandRange(-17500.f, -10800.f);   // the open ground between the drop zone and the gate
			Y = Rng.FRandRange(-4500.f, 4500.f);
		}
		else if (Where < 0.75f)
		{
			X = Rng.FRandRange(RowsSouth + 300.f, RowsNorth);   // the main street, kerb to kerb
			Y = (Rng.FRand() < 0.5f ? -1.f : 1.f) * (StreetHalfWidth - 150.f) * FMath::Sqrt(Rng.FRand());
		}
		else
		{
			X = Rng.FRandRange(SquareSouthX, SquareNorthX);   // the market square
			Y = Rng.FRandRange(-SquareHalfY + 300.f, SquareHalfY - 300.f);
		}
		const float R = Rng.FRandRange(110.f, 360.f);
		const float G = AZSRaidTerrain::HeightAt(X, Y);
		UDecalComponent* D = NewObject<UDecalComponent>(this);
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Scorch, D);
		MID->SetScalarParameterValue(TEXT("Darkness"), Rng.FRandRange(0.55f, 0.9f));
		MID->SetScalarParameterValue(TEXT("Opacity"), Rng.FRandRange(0.45f, 0.8f));
		D->SetDecalMaterial(MID);
		D->SetupAttachment(GetRootComponent());
		D->SetUsingAbsoluteScale(true);
		D->DecalSize = FVector(90.f, R, R * Rng.FRandRange(0.7f, 1.f));
		D->SetWorldLocationAndRotation(FVector(X, Y, G + 10.f), FRotator(-90.f, Rng.FRandRange(0.f, 360.f), 0.f));
		D->SetFadeScreenSize(0.001f);
		D->RegisterComponent();
		++N;
		// Some of the big ones with the brick and plaster it threw out lying flat round its edge (no collision).
		if (R > 250.f && Rng.FRand() < 0.35f && !IsKeptClear(X, Y))
		{
			const FVector2D Off = FVector2D(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f).Vector()) * R * 0.8f;
			if (PlaceMesh(*KBDebris(Spreads[Rng.RandRange(0, UE_ARRAY_COUNT(Spreads) - 1)]), FVector(X + Off.X, Y + Off.Y, -4.f), FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f),
				Rng.FRandRange(0.45f, 0.75f), false))
			{
				++Spread;
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d blast scorches on the streets, the square and the open ground (zs.War.GroundScars), %d with a spread of brick."), N, Spread);
}

void AZSWarTown::Air()
{
	using namespace ZSWarLayout;
	// Ash and dust hanging in the air down the whole street, catching the low sun; sparks lifting off the big fires.
	const TCHAR* Dust = TEXT("/Game/EasyAtmos/System/Presets/EasyAtmos_HangingDust.EasyAtmos_HangingDust");
	const TCHAR* Sparks = TEXT("/Game/EasyAtmos/System/Presets/EasyAtmos_Sparks.EasyAtmos_Sparks");
	int32 N = 0;
	for (float X = DropZone.X; X < CathedralX; X += 3200.f)
	{
		const FVector At(X, 0.f, AZSRaidTerrain::HeightAt(X, 0.f) + 250.f);
		N += AZSRaidCompound::SpawnEasyAtmos(GetWorld(), this, At, TEXT("Dust"), Dust,
			{ { TEXT("spawnRadius"), 1700.f }, { TEXT("spawnRadiusHeight"), 450.f }, { TEXT("spawnRate"), 60.f } }) ? 1 : 0;
	}
	for (int32 i = 0; i < FireLights.Num(); ++i)
	{
		if (FireLightBase[i] < 150.f || !FireLights[i])
		{
			continue;
		}
		N += AZSRaidCompound::SpawnEasyAtmos(GetWorld(), this, FireLights[i]->GetComponentLocation() + FVector(0.f, 0.f, 150.f), TEXT("Sparks"), Sparks,
			{ { TEXT("spawnRadius"), 220.f }, { TEXT("spawnRadiusHeight"), 120.f } }) ? 1 : 0;
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d pack effects in the air (ash, sparks)."), N);
}

void AZSWarTown::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Flicker += DeltaSeconds;
	// (At night the fires are what lights the street: 1.4 times as bright (1.8 lit the ground round a fire orange-white), or the street at your feet and the house
	// fronts were near black in a review's frames.)
	const float K = FMath::Clamp(CVarWarFireLight.GetValueOnGameThread(), 0.f, 4.f) * (AZSRaidTerrain::GetWarWeather() == 3 ? 1.4f : 1.f);
	for (int32 i = 0; i < FireLights.Num(); ++i)
	{
		if (UPointLightComponent* L = FireLights[i])
		{
			const float T = Flicker * 9.f + i * 1.7f;
			const float F = 0.78f + 0.13f * FMath::Sin(T) + 0.07f * FMath::Sin(T * 2.3f + 0.5f) + 0.05f * FMath::Sin(T * 5.1f + i);
			L->SetIntensity(FireLightBase[i] * F * K);
		}
	}
	TickFlyovers(DeltaSeconds);
	TickDistantGuns(DeltaSeconds);
	TickFarTracers(DeltaSeconds);
	TickSearchlights(DeltaSeconds);
	if (FlagsLateIn > 0.f && (FlagsLateIn -= DeltaSeconds) <= 0.f)
	{
		CleanFlags();
	}
	if (GhostsIn > 0.f && (GhostsIn -= DeltaSeconds) <= 0.f)
	{
		FixGhosts();
	}
	TickBoxedIn(DeltaSeconds);
}

/** No way out of 1.3 m round a man at C (the capsule's middle): not on foot in any of 16 directions, not by a step, not by a
 *  jump. Men and the ground's own rise do not count. */
static bool IsBoxedIn(UWorld* World, const FVector& C, float R, float HH, const FCollisionQueryParams& Q, const FCollisionResponseParams& RP)
{
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(R - 2.f, HH - 2.f);
	FHitResult H;
	for (const float Up : { 8.f, 45.f, 95.f })
	{
		const FVector A = C + FVector(0.f, 0.f, Up);
		if (World->SweepSingleByChannel(H, C + FVector(0.f, 0.f, 4.f), A, FQuat::Identity, ECC_Pawn, Shape, Q, RP))
		{
			return true;   // (his head against something: no higher step, no jump)
		}
		for (int32 i = 0; i < 16; ++i)
		{
			if (!World->SweepSingleByChannel(H, A, A + FRotator(0.f, i * 22.5f, 0.f).Vector() * 130.f, FQuat::Identity, ECC_Pawn, Shape, Q, RP))
			{
				return false;
			}
		}
	}
	return true;
}

/** Tests (zs.War.BoxMe): seconds left of pushing forward for him. */
static float GBoxMePush = 0.f;

void AZSWarTown::TickBoxedIn(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	ACharacter* Me = World ? Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	const UCharacterMovementComponent* Move = Me ? Me->GetCharacterMovement() : nullptr;
	UCapsuleComponent* Cap = Me ? Me->GetCapsuleComponent() : nullptr;
	if (CVarWarLetOut.GetValueOnGameThread() == 0 || !Move || !Cap || !(Move->IsMovingOnGround() || Move->IsFalling()) || Cap->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
	{
		BoxedPush = 0.f;
		return;
	}
	const FVector P = Me->GetActorLocation();
	if (Move->IsMovingOnGround() && (Trail.Num() == 0 || FVector::DistSquared(Trail.Last(), P) > FMath::Square(100.f)))
	{
		if (Trail.Num() >= 12) { Trail.RemoveAt(0); }
		Trail.Add(P);
	}
	if (FVector::DistSquared2D(P, BoxedAt) > FMath::Square(120.f))
	{
		BoxedAt = P;
		BoxedPush = 0.f;
		return;
	}
	if (GBoxMePush > 0.f)
	{
		GBoxMePush -= DeltaSeconds;
		Me->AddMovementInput(Me->GetActorForwardVector(), 1.f);
	}
	BoxedPush += GBoxMePush > 0.f || Me->GetLastMovementInputVector().SizeSquared2D() > 0.1f ? DeltaSeconds : 0.f;
	if (BoxedPush < 4.f)
	{
		return;
	}
	BoxedPush = 3.f;   // (looked at again in a second)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarBoxedIn), false, Me);
	FCollisionResponseParams RP;
	Cap->InitSweepCollisionParams(Q, RP);
	RP.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	const float R = Cap->GetScaledCapsuleRadius(), HH = Cap->GetScaledCapsuleHalfHeight();
	if (!IsBoxedIn(World, P, R, HH, Q, RP))
	{
		return;
	}
	auto Clear = [&](const FVector& At)
	{
		return FVector::DistSquared2D(At, P) > FMath::Square(130.f) && !World->OverlapBlockingTestByChannel(At + FVector(0.f, 0.f, 4.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R, HH), Q, RP)
			&& !IsBoxedIn(World, At, R, HH, Q, RP);
	};
	FVector To = FVector::ZeroVector;
	bool bFound = false;
	for (int32 i = Trail.Num() - 1; i >= 0 && !bFound; --i)
	{
		bFound = Clear(Trail[i]);
		To = Trail[i];
	}
	for (float Out = 150.f; Out <= 600.f && !bFound; Out += 75.f)
	{
		for (int32 i = 0; i < 16 && !bFound; ++i)
		{
			const FVector D = FRotator(0.f, i * 22.5f, 0.f).Vector() * Out;
			To = FVector(P.X + D.X, P.Y + D.Y, AZSRaidTerrain::HeightAt(P.X + D.X, P.Y + D.Y) + HH + 6.f);
			bFound = Clear(To);
		}
	}
	UE_LOG(LogZS, Log, TEXT("War town: the player boxed in at (%.1f, %.1f) m - %s (zs.War.LetOut)."), P.X / 100.f, P.Y / 100.f,
		bFound ? *FString::Printf(TEXT("let out to (%.1f, %.1f) m"), To.X / 100.f, To.Y / 100.f) : TEXT("no clear ground within 6 m"));
	if (bFound)
	{
		Me->TeleportTo(To + FVector(0.f, 0.f, 4.f), Me->GetActorRotation(), false, true);
		Trail.Reset();
	}
	BoxedPush = 0.f;
}

// ---- The flyovers -------------------------------------------------------------------------------------------------

void AZSWarTown::FlyoverNow(float LeadCm)
{
	if (!PlaneMesh)
	{
		PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_PlaneUS.SM_ZS_PlaneUS"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlaneMesh || !Me)
	{
		return;
	}
	// Mostly north, over the enemy's lines; now and then one coming home the other way. Low enough to read - 100 to
	// 150 m up, about 400 km/h - and passing a little to one side of him, not straight over his head every time.
	const FVector Eye = Me->GetActorLocation();
	const float Heading = FMath::FRandRange(-14.f, 14.f) + (FMath::FRand() < 0.25f ? 180.f : 0.f);
	const FVector Dir = FRotator(0.f, Heading, 0.f).Vector();
	const FVector Side = FRotator(0.f, Heading + 90.f, 0.f).Vector();
	const float Speed = 11000.f, Lead = FMath::Max(LeadCm, 20000.f);
	const float Pass = FMath::FRandRange(-4000.f, 4000.f);
	const float Alt = FMath::FRandRange(10000.f, 15000.f);   // (a strafing pass's height: higher, the haze swallowed them at 500 m)
	const float Bank = FMath::FRandRange(-7.f, 7.f);
	const int32 N = FMath::RandRange(2, 3);
	for (int32 k = 0; k < N; ++k)
	{
		// (The echelon: each wingman a plane-length back, out to alternate sides and a touch higher.)
		const float Back = 1600.f * k, Out = k == 0 ? 0.f : (k % 2 ? 1.f : -1.f) * 1900.f;
		const FVector Start = Eye - Dir * (Lead + Back) + Side * (Pass + Out) + FVector(0.f, 0.f, Alt + 250.f * k);
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetStaticMesh(PlaneMesh);
		M->SetMobility(EComponentMobility::Movable);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCanEverAffectNavigation(false);
		M->bCastDynamicShadow = true;
		// (Its nose is along +Y: Tools/Blender/prep_meshy_gun.py. A bank is a turn about that axis - FRotator's pitch.)
		M->SetWorldTransform(FTransform(FRotator(Bank + FMath::FRandRange(-2.f, 2.f), Heading - 90.f, 0.f), Start));
		// (Darker than the model's own paint: against the bright haze a review saw only fog-coloured specks.)
		if (UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M->GetMaterial(0), M))
		{
			D->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.45f, 0.46f, 0.5f));
			M->SetMaterial(0, D);
		}
		M->RegisterComponent();
		FPlane P;
		P.Mesh = M;
		P.Velocity = Dir * Speed;
		P.Life = (2.f * Lead + Back) / Speed + 1.f;
		P.RoarIn = FMath::Max(0.f, (Lead + Back) / Speed - 2.2f);
		P.Loud = k == 0 ? 1.f : 0.7f;
		Planes.Add(P);
	}
	SetActorTickInterval(0.f);   // (every frame while they fly: at 20 a second a fighter jumps 5 m at a time)
	UE_LOG(LogZS, Log, TEXT("War town: a flight of %d fighters over the town (heading %.0f, %.0f m up, passing %.0f m off)."), N, Heading, Alt / 100.f, Pass / 100.f);
}

static TAutoConsoleVariable<float> CVarWarSearchlights(TEXT("zs.War.Searchlights"), 1.f,
	TEXT("1947: how bright the searchlights hunting the sky beyond the roofs are (1 = as made; bright at night, faint at dusk and in rain, none at dawn; 0 = none). Live."));

static TAutoConsoleVariable<float> CVarWarSirens(TEXT("zs.War.Sirens"), 1.f,
	TEXT("1947: how loud the civil-defence siren that winds across the city every minute or two at dusk and at night is (0 = none). Live."));

void AZSWarTown::BuildSearchlights()
{
	// Around the town, 250 to 450 m out, each aimed up over the town from its own side so the beams cross above the
	// roofs. (The engine's cone, its point at the lamp; the beam's own material fades it along its length.)
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Beam.M_ZS_Beam"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cone || !Mat)
	{
		UE_LOG(LogZS, Warning, TEXT("War town: no searchlights (%s missing)."), Cone ? TEXT("M_ZS_Beam") : TEXT("the engine's cone"));
		return;
	}
	FRandomStream Rng(19440606 + Seed);
	const FVector2D Middle(-10000.f, 2000.f);
	const int32 N = 7;
	for (int32 i = 0; i < N; ++i)
	{
		const float Bearing = 360.f * i / N + Rng.FRandRange(-20.f, 20.f);
		const FVector2D P = Middle + FVector2D(FRotator(0.f, Bearing, 0.f).Vector()) * Rng.FRandRange(25000.f, 45000.f);
		FLamp L;
		L.At = FVector(P.X, P.Y, AZSRaidTerrain::HeightAt(P.X, P.Y) + 600.f);
		L.Yaw0 = FMath::RadiansToDegrees(FMath::Atan2(Middle.Y - P.Y, Middle.X - P.X)) + Rng.FRandRange(-25.f, 25.f);
		L.Pitch0 = Rng.FRandRange(52.f, 70.f);
		L.Phase = Rng.FRandRange(0.f, 2.f * PI);
		L.Rate = Rng.FRandRange(0.07f, 0.16f);
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetMobility(EComponentMobility::Movable);
		M->SetStaticMesh(Cone);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->bAffectDynamicIndirectLighting = false;
		M->bAffectDistanceFieldLighting = false;
		M->SetGenerateOverlapEvents(false);
		M->SetupAttachment(GetRootComponent());
		M->RegisterComponent();
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetScalarParameterValue(TEXT("SourceZ"), 50.f);
		MID->SetScalarParameterValue(TEXT("FarZ"), -50.f);
		M->SetMaterial(0, MID);
		LampBeams.Add(M);
		LampMIDs.Add(MID);
		Lamps.Add(L);
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d searchlights round the town."), Lamps.Num());
	for (const TCHAR* Path : { TEXT("/Game/ZS/Audio/Distant/dist_siren_1.dist_siren_1"), TEXT("/Game/ZS/Audio/Distant/dist_siren_2.dist_siren_2") })
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Sirens.Add(S);
		}
	}
	NextSiren = Rng.FRandRange(12.f, 30.f);
}

void AZSWarTown::CleanFlags()
{
	// The kit's flags and banners carry a cross pattee (the Iron Cross's shape), spread eagles, and a red flag with a
	// black-and-white cross like the old war ensign. The pack is never changed: its two flag materials are copied with
	// textures that have them taken off (Tools/Blender/clean_kb_flags.py, Tools/Import/import_kb_flags.py), and every mesh
	// in the world that uses one gets the copy.
	if (FlagTo.Num() == 0)
	{
		const TCHAR* const Swaps[][2] = {
			{ TEXT("/Game/worldwartwo/Materials/KB3D_WWT_AtlasFlags.KB3D_WWT_AtlasFlags"), TEXT("/Game/ZS_Imported/KB3D/T_ZS_KB3D_AtlasFlags_Clean.T_ZS_KB3D_AtlasFlags_Clean") },
			{ TEXT("/Game/worldwartwo/Materials/KB3D_WWT_UniqueFlagsSniper.KB3D_WWT_UniqueFlagsSniper"), TEXT("/Game/ZS_Imported/KB3D/T_ZS_KB3D_UniqueFlagsSniper_Clean.T_ZS_KB3D_UniqueFlagsSniper_Clean") },
		};
		for (const auto& S : Swaps)
		{
			UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, S[0], nullptr, LOAD_NoWarn | LOAD_Quiet);
			UTexture* T = LoadObject<UTexture>(nullptr, S[1], nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!M || !T)
			{
				UE_LOG(LogZS, Warning, TEXT("War town: the clean flags are missing (%s) - run Tools/Import/import_kb_flags.py."), M ? S[1] : S[0]);
				continue;
			}
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, this);
			MID->SetTextureParameterValue(TEXT("base_color"), T);
			FlagFrom.Add(M);
			FlagTo.Add(MID);
		}
	}
	if (FlagTo.Num() == 0 || !GetWorld())
	{
		return;
	}
	int32 N = 0;
	TArray<UMeshComponent*> Found;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		Found.Reset();
		It->GetComponents(Found);
		for (UMeshComponent* C : Found)
		{
			for (int32 i = 0; i < C->GetNumMaterials(); ++i)
			{
				const int32 k = FlagFrom.IndexOfByKey(C->GetMaterial(i));
				if (k != INDEX_NONE)
				{
					C->SetMaterial(i, FlagTo[k]);
					++N;
				}
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d flags and banners given the clean cloth (no German emblems)."), N);
}

void AZSWarTown::TickSearchlights(float DeltaSeconds)
{
	if (Lamps.Num() == 0)
	{
		return;
	}
	const int32 Weather = AZSRaidTerrain::GetWarWeather();
	const float ByWeather = Weather == 3 ? 1.f : (Weather == 0 ? 0.3f : (Weather == 1 ? 0.22f : 0.f));
	const float Want = ByWeather * FMath::Clamp(CVarWarSearchlights.GetValueOnGameThread(), 0.f, 4.f);
	// The siren: at dusk and at night, every minute or two, from somewhere across the city.
	if (const float SirenVol = FMath::Clamp(CVarWarSirens.GetValueOnGameThread(), 0.f, 3.f); SirenVol > 0.f && Sirens.Num() > 0 && (Weather == 3 || Weather == 0))
	{
		NextSiren -= DeltaSeconds;
		if (NextSiren <= 0.f)
		{
			NextSiren = FMath::FRandRange(70.f, 140.f);
			UGameplayStatics::PlaySound2D(this, Sirens[FMath::RandRange(0, Sirens.Num() - 1)], (Weather == 3 ? 0.24f : 0.16f) * SirenVol, FMath::FRandRange(0.94f, 1.04f));
			UE_LOG(LogZS, Log, TEXT("War town: a siren across the city."));
		}
	}
	LampBright = FMath::FInterpTo(LampBright, Want, DeltaSeconds, 2.f);
	const double Now = GetWorld()->GetTimeSeconds();
	const float Length = 65000.f, FarRadius = 1500.f;   // (about 1.3 degrees of spread, and gone before the cloud base)
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		UStaticMeshComponent* M = LampBeams.IsValidIndex(i) ? LampBeams[i].Get() : nullptr;
		if (!M)
		{
			continue;
		}
		const bool bOn = LampBright > 0.01f;
		M->SetVisibility(bOn);
		if (!bOn)
		{
			continue;
		}
		const FLamp& L = Lamps[i];
		const float T = static_cast<float>(Now) * L.Rate + L.Phase;
		const float Yaw = L.Yaw0 + 28.f * FMath::Sin(T) + 6.f * FMath::Sin(T * 2.7f + 1.f);
		const float Pitch = L.Pitch0 + 9.f * FMath::Sin(T * 0.73f + L.Phase * 1.3f);
		const FVector Dir = FRotator(Pitch, Yaw, 0.f).Vector();
		// (The cone's point is its +Z end: +Z back toward the lamp, the wide end out along the beam.)
		M->SetWorldLocationAndRotation(L.At + Dir * (Length * 0.5f), FRotationMatrix::MakeFromZ(-Dir).Rotator());
		M->SetWorldScale3D(FVector(FarRadius * 2.f / 100.f, FarRadius * 2.f / 100.f, Length / 100.f));
		if (UMaterialInstanceDynamic* MID = LampMIDs.IsValidIndex(i) ? LampMIDs[i].Get() : nullptr)
		{
			// (A slight flicker of brightness: the arc lamp and the haze it passes through.)
			MID->SetScalarParameterValue(TEXT("Intensity"), 0.36f * LampBright * (0.93f + 0.07f * FMath::Sin(T * 13.f)));
		}
	}
}

static TAutoConsoleVariable<float> CVarWarFarTracers(TEXT("zs.War.FarTracers"), 4.f,
	TEXT("1947: about how often (seconds) a stream of anti-aircraft tracer climbs into the sky beyond the roofs, 200 to 450 m off (0 = never). Live."));

void AZSWarTown::TickFarTracers(float DeltaSeconds)
{
	// The war going on past the town: a gun crew somewhere beyond the roofs firing up at aircraft - a stream of orange
	// rounds climbing steeply, walked across the sky a little as it fires. The town's own tracer pool draws them, made
	// thick enough to see at that range (their usual 5 cm is a tenth of a pixel at 300 m).
	const float Every = CVarWarFarTracers.GetValueOnGameThread();
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	UZSTracerSubsystem* Tracers = GetWorld() ? GetWorld()->GetSubsystem<UZSTracerSubsystem>() : nullptr;
	if (!Tracers)
	{
		return;
	}
	if (Every > 0.f && Me)
	{
		NextFarBurst -= DeltaSeconds;
		if (NextFarBurst <= 0.f)
		{
			const bool bNight = AZSRaidTerrain::GetWarWeather() == 3;
			NextFarBurst = Every * FMath::FRandRange(0.5f, 1.6f) * (bNight ? 0.55f : 1.f);   // (the sky at night: busier)
			const FVector Eye = Me->GetActorLocation();
			const float Bearing = FMath::FRandRange(0.f, 360.f);
			const float Dist = FMath::FRandRange(20000.f, 45000.f);
			const FVector2D At2 = FVector2D(Eye) + FVector2D(FRotator(0.f, Bearing, 0.f).Vector()) * Dist;
			// (From behind the roofs: the stream comes up over the skyline.)
			const FVector Gun(At2.X, At2.Y, AZSRaidTerrain::HeightAt(At2.X, At2.Y) + FMath::FRandRange(1200.f, 2600.f));
			float Az = FMath::FRandRange(0.f, 360.f);
			float El = FMath::FRandRange(42.f, 72.f);
			const float Sweep = FMath::FRandRange(-1.2f, 1.2f);
			const int32 N = FMath::RandRange(8, 18);
			float T = 0.f;
			for (int32 k = 0; k < N; ++k)
			{
				FFarRound R;
				R.In = T;
				R.From = Gun;
				const FVector Dir = FRotator(El + FMath::FRandRange(-1.2f, 1.2f), Az + FMath::FRandRange(-1.2f, 1.2f), 0.f).Vector();
				R.To = Gun + Dir * FMath::FRandRange(70000.f, 110000.f);
				R.Thick = FMath::Clamp(Dist * 0.0009f, 14.f, 45.f);
				FarRounds.Add(R);
				// (Some rounds burst where their fuse runs out, high over the town: a flash and a puff of black smoke.
				// The salvo bursts' own effect, small - a review saw the tracers but no flak.)
				if (SalvoFX && FMath::FRand() < (bNight ? 0.3f : 0.18f))
				{
					FBurst B;
					B.In = T + FMath::FRandRange(1.6f, 2.6f);
					B.At = FMath::Lerp(R.From, R.To, FMath::FRandRange(0.45f, 0.7f));
					B.Scale = FMath::Clamp(FVector::Dist(Eye, B.At) / 16000.f, 2.5f, 5.5f);   // (4 to 9 read as fuel fireballs: a sharp flash)
					Bursts.Add(B);
				}
				Az += Sweep;
				El += FMath::FRandRange(-0.6f, 0.6f);
				T += FMath::FRandRange(0.07f, 0.13f);   // (a quick-firing flak gun: about eight rounds a second)
			}
		}
	}
	for (int32 i = FarRounds.Num() - 1; i >= 0; --i)
	{
		FarRounds[i].In -= DeltaSeconds;
		if (FarRounds[i].In <= 0.f)
		{
			// (Red-orange: the warm tracer read near-white against the evening sky.)
			Tracers->Fire(FarRounds[i].From, FarRounds[i].To, false, 70000.f, 2200.f, FLinearColor(1.f, 0.3f, 0.06f, 1.f), FarRounds[i].Thick);
			FarRounds.RemoveAtSwap(i);
		}
	}
}

void AZSWarTown::TickDistantGuns(float DeltaSeconds)
{
	// The war beyond the town: now and then a salvo bursts over the skyline past the ruins - mostly to the north, over
	// their lines - 400 to 800 m off and high enough to show over the roofs, and its thunder comes when sound would
	// have crossed the distance. (The look only: nothing is hit, nothing is left burning.)
	const float Every = CVarWarDistantGuns.GetValueOnGameThread();
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Every > 0.f && Me)
	{
		NextSalvo -= DeltaSeconds;
		if (NextSalvo <= 0.f)
		{
			NextSalvo = Every * FMath::FRandRange(0.5f, 1.5f);
			const FVector Eye = Me->GetActorLocation();
			float Bearing = FMath::FRand() < 0.65f ? FMath::FRandRange(-60.f, 60.f) : FMath::FRandRange(0.f, 360.f);
			if (!AZSRaidTerrain::ToSunDir.IsNearlyZero())
			{
				// (Not in the sun's glare: a review found one burst in thirteen frames looking up the street, and another
				// lost in the flare beside the sun.)
				const float SunBearing = AZSRaidTerrain::ToSunDir.Rotation().Yaw;
				const float Off = FMath::FindDeltaAngleDegrees(SunBearing, Bearing);
				if (FMath::Abs(Off) < 25.f)
				{
					Bearing = SunBearing + (Off >= 0.f ? 1.f : -1.f) * FMath::FRandRange(25.f, 45.f);
				}
			}
			const float Dist = FMath::FRandRange(40000.f, 80000.f);
			const FVector Centre = Eye + FRotator(0.f, Bearing, 0.f).Vector() * Dist;
			const int32 N = FMath::RandRange(1, 4);
			float T = 0.f;
			for (int32 k = 0; k < N; ++k)
			{
				FBurst B;
				B.In = T;
				// (Airbursts, 70 to 140 m up: lower, the roofs along the street hid every one of them.)
				B.At = FVector(Centre.X + FMath::FRandRange(-3000.f, 3000.f), Centre.Y + FMath::FRandRange(-3000.f, 3000.f), FMath::FRandRange(7000.f, 14000.f));
				// (At night about half: with the night's bloom a full one filled a review's frame with a yellow blob.)
				B.Scale = FMath::FRandRange(9.f, 13.f) * (AZSRaidTerrain::GetWarWeather() == 3 ? 0.55f : 1.f);   // (6 to 9 read as a speck over the roofs)
				Bursts.Add(B);
				FRumble R;
				R.In = T + FVector::Dist(Eye, B.At) / 34300.f;   // (sound: 343 m a second)
				R.Volume = FMath::GetMappedRangeValueClamped(FVector2D(40000.f, 80000.f), FVector2D(0.5f, 0.25f), Dist) * FMath::FRandRange(0.8f, 1.1f);
				R.Pitch = FMath::FRandRange(0.42f, 0.55f);   // (far off: only the low thud carries)
				Rumbles.Add(R);
				T += FMath::FRandRange(0.25f, 0.9f);
			}
			UE_LOG(LogZS, Log, TEXT("War town: distant guns, %d bursts at bearing %.0f, %.0f m off."), N, Bearing, Dist / 100.f);
		}
	}
	for (int32 i = Bursts.Num() - 1; i >= 0; --i)
	{
		Bursts[i].In -= DeltaSeconds;
		if (Bursts[i].In <= 0.f)
		{
			if (SalvoFX)
			{
				if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SalvoFX, Bursts[i].At, FRotator::ZeroRotator, FVector(Bursts[i].Scale), true, false, ENCPoolMethod::AutoRelease))
				{
					C->SetAllowScalability(false);   // (its effect type culls it by distance: at 500 m nothing was drawn)
					C->Activate(true);
				}
			}
			Bursts.RemoveAtSwap(i);
		}
	}
	for (int32 i = Rumbles.Num() - 1; i >= 0; --i)
	{
		Rumbles[i].In -= DeltaSeconds;
		if (Rumbles[i].In <= 0.f)
		{
			if (RumbleSound)
			{
				UGameplayStatics::PlaySound2D(this, RumbleSound, Rumbles[i].Volume, Rumbles[i].Pitch);
			}
			Rumbles.RemoveAtSwap(i);
		}
	}
}

void AZSWarTown::TickFlyovers(float DeltaSeconds)
{
	const float Every = CVarWarFlyovers.GetValueOnGameThread();
	if (Every > 0.f)
	{
		NextFlight -= DeltaSeconds;
		if (NextFlight <= 0.f)
		{
			NextFlight = Every * FMath::FRandRange(0.7f, 1.3f);
			FlyoverNow();
		}
	}
	for (int32 i = Planes.Num() - 1; i >= 0; --i)
	{
		FPlane& P = Planes[i];
		UStaticMeshComponent* M = P.Mesh.Get();
		P.Life -= DeltaSeconds;
		if (!M || P.Life <= 0.f)
		{
			if (M)
			{
				M->DestroyComponent();
			}
			Planes.RemoveAt(i);
			if (Planes.IsEmpty())
			{
				SetActorTickInterval(0.05f);
			}
			continue;
		}
		M->SetWorldLocation(M->GetComponentLocation() + P.Velocity * DeltaSeconds);
		if (P.RoarIn >= 0.f)
		{
			P.RoarIn -= DeltaSeconds;
			if (P.RoarIn < 0.f)
			{
				// The roar: the pack's missile fly-by played low and slow (there is no aircraft engine among the sounds),
				// carried by the plane and heard out to 450 m.
				static const TCHAR* Roar = TEXT("/Game/RealWeaponSoundFX/WeaponMissileLauncher001/Combined_Cues/Cue_WpnMissileLauncherMissile_flyby.Cue_WpnMissileLauncherMissile_flyby");
				if (USoundBase* S = LoadObject<USoundBase>(nullptr, Roar, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					UAudioComponent* AC = NewObject<UAudioComponent>(this);
					AC->SetSound(S);
					AC->bAutoDestroy = true;
					AC->bOverrideAttenuation = true;
					FSoundAttenuationSettings& Att = AC->AttenuationOverrides;
					Att.bAttenuate = true;
					Att.bSpatialize = true;
					Att.AttenuationShape = EAttenuationShape::Sphere;
					Att.AttenuationShapeExtents = FVector(9000.f, 0.f, 0.f);
					Att.FalloffDistance = 36000.f;
					AC->SetVolumeMultiplier(1.6f * P.Loud);
					AC->SetPitchMultiplier(FMath::FRandRange(0.48f, 0.56f));
					AC->SetupAttachment(M);
					AC->RegisterComponent();
					AC->Play();
				}
			}
		}
	}
}

// ---- Dev: the map probe and the map camera (round 4: where a man gets caught) --------------------------------------

namespace
{
	/** What a sweep stopped on, by name: the kit actor's class and mesh (PropSandBags_C/...) or the town's own mesh. */
	FString ProbeName(const UPrimitiveComponent* C)
	{
		if (!C)
		{
			return TEXT("?");
		}
		const AActor* O = C->GetOwner();
		const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C);
		const FString Mesh = S && S->GetStaticMesh() ? S->GetStaticMesh()->GetName() : C->GetClass()->GetName();
		if (O && !O->IsA<AZSWarTown>())
		{
			FString N = O->GetClass()->GetName();
			N.RemoveFromEnd(TEXT("_C"));
			N.RemoveFromStart(TEXT("KB3D_WWT_"));
			return N + TEXT("/") + Mesh;
		}
		return Mesh;
	}

	/** Everything the probe and the lane check look past: the ground (its own slopes), every man and every tank. */
	void ProbeIgnores(UWorld* World, FCollisionQueryParams& Q)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->IsA<AZSRaidTerrain>() || It->IsA<APawn>() || It->IsA<AZSWarTank>())
			{
				Q.AddIgnoredActor(*It);
			}
		}
	}

	/** The player's own capsule, collision and step height, for the probes (a soldier's size without him). */
	struct FProbeBody
	{
		FCollisionQueryParams Q{ SCENE_QUERY_STAT(ZSWarProbe), false };
		FCollisionResponseParams RP;
		float R = 34.f, HH = 90.f, StepH = 45.f;
		FCollisionShape Shape;
		UWorld* W = nullptr;
		explicit FProbeBody(UWorld* World)
		{
			W = World;
			if (ACharacter* Me = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(World, 0)))
			{
				if (UCapsuleComponent* Cap = Me->GetCapsuleComponent())
				{
					R = Cap->GetScaledCapsuleRadius();
					HH = Cap->GetScaledCapsuleHalfHeight();
					Cap->InitSweepCollisionParams(Q, RP);
				}
				if (Me->GetCharacterMovement())
				{
					StepH = Me->GetCharacterMovement()->MaxStepHeight;
				}
			}
			Q.bTraceComplex = false;
			ProbeIgnores(World, Q);
			Shape = FCollisionShape::MakeCapsule(R, HH);
		}
		/** Where a man stands at X, Y: on the ground, or on a floor a step above it (the checkpoint's paving, a slab). */
		FVector At(float X, float Y) const
		{
			float Z = AZSRaidTerrain::HeightAt(X, Y);
			FHitResult H;
			if (W && W->LineTraceSingleByChannel(H, FVector(X, Y, Z + StepH + 2.f), FVector(X, Y, Z - 5.f), ECC_Pawn, Q, RP) && !H.bStartPenetrating && H.ImpactNormal.Z > 0.7f)
			{
				Z = FMath::Max(Z, float(H.ImpactPoint.Z));
			}
			return FVector(X, Y, Z + HH + 4.f);
		}
		bool Inside(UWorld* World, const FVector& C) const { return World->OverlapBlockingTestByChannel(C, FQuat::Identity, ECC_Pawn, Shape, Q, RP); }
		/** From A to B on foot: the sweep gets there, or the same a step higher does. */
		bool Walk(UWorld* World, const FVector& A, const FVector& B) const
		{
			FHitResult H;
			if (!World->SweepSingleByChannel(H, A, B, FQuat::Identity, ECC_Pawn, Shape, Q, RP))
			{
				return true;
			}
			const FVector Up(0.f, 0.f, StepH);
			return !World->SweepSingleByChannel(H, A + Up, B + Up, FQuat::Identity, ECC_Pawn, Shape, Q, RP);
		}
	};
}

/**
 * zs.War.Reach [Cell cm = 200] [Draw s = 0]: where a man can walk from the drop zone - a flood over a grid of the town,
 * from each square to its 8 neighbours wherever the player's capsule gets across (or a step higher does). Logs how much
 * is reached, how much stands clear but cut off, and along the lines that matter the open stretches: the gate's line
 * (X -106, -99 and -92 m), across the town, behind the rows. With Draw: reached squares green, cut-off ones blue.
 */
static void ZSWarReach(const TArray<FString>& Args, UWorld* World)
{
	using namespace ZSWarLayout;
	if (!World)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	const float Cell = FMath::Clamp(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 200.f, 100.f, 1000.f);
	const float DrawFor = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
	const FProbeBody Body(World);
	const float X0 = -22000.f, X1 = 17000.f, Y0 = -10500.f, Y1 = 10500.f;
	const int32 NX = FMath::FloorToInt32((X1 - X0) / Cell) + 1, NY = FMath::FloorToInt32((Y1 - Y0) / Cell) + 1;
	// 0 not looked at, 1 clear, 2 inside something, 3 reached.
	TArray<uint8> State;
	State.SetNumZeroed(NX * NY);
	auto Centre = [&](int32 i, int32 j) { return Body.At(X0 + i * Cell, Y0 + j * Cell); };
	auto Clear = [&](int32 i, int32 j)
	{
		uint8& S = State[i * NY + j];
		if (S == 0)
		{
			S = Body.Inside(World, Centre(i, j)) ? 2 : 1;
		}
		return S != 2;
	};
	// From the drop zone (the nearest clear square to it).
	int32 SI = FMath::RoundToInt32((DropZone.X - X0) / Cell), SJ = FMath::RoundToInt32((DropZone.Y - Y0) / Cell);
	for (int32 r = 0; r < 6 && !Clear(SI, SJ); ++r) { ++SJ; }
	TArray<FIntPoint> Queue;
	Queue.Add(FIntPoint(SI, SJ));
	State[SI * NY + SJ] = 3;
	int32 Reached = 1;
	for (int32 q = 0; q < Queue.Num(); ++q)
	{
		const FIntPoint P = Queue[q];
		const FVector A = Centre(P.X, P.Y);
		for (int32 di = -1; di <= 1; ++di)
		{
			for (int32 dj = -1; dj <= 1; ++dj)
			{
				const int32 i = P.X + di, j = P.Y + dj;
				if ((di == 0 && dj == 0) || i < 0 || j < 0 || i >= NX || j >= NY || State[i * NY + j] == 3 || !Clear(i, j))
				{
					continue;
				}
				if (Body.Walk(World, A, Centre(i, j)))
				{
					State[i * NY + j] = 3;
					++Reached;
					Queue.Add(FIntPoint(i, j));
				}
			}
		}
	}
	int32 ClearCut = 0, Inside = 0;
	for (int32 i = 0; i < NX; ++i)
	{
		for (int32 j = 0; j < NY; ++j)
		{
			Clear(i, j);
			const uint8 S = State[i * NY + j];
			ClearCut += S == 1 ? 1 : 0;
			Inside += S == 2 ? 1 : 0;
			if (DrawFor > 0.f && (S == 3 || S == 1))
			{
				DrawDebugPoint(World, Centre(i, j) - FVector(0.f, 0.f, Body.HH - 20.f), S == 3 ? 7.f : 10.f, S == 3 ? FColor(40, 220, 60) : FColor(40, 90, 255), false, DrawFor);
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("Map reach: from the drop zone a man walks to %d of %d squares of %.0f cm (%.0f%%); %d clear but cut off; %d inside something. %.1f s."),
		Reached, NX * NY, Cell, 100.f * Reached / FMath::Max(1, NX * NY), ClearCut, Inside, FPlatformTime::Seconds() - T0);
	// The open stretches along a line across the map (X fixed: east-west; Y fixed: south-north).
	auto Runs = [&](bool bAlongY, float Fixed, const TCHAR* Name)
	{
		TArray<FString> Out;
		int32 Open = 0;
		const int32 N = bAlongY ? NY : NX;
		const int32 k = FMath::RoundToInt32((Fixed - (bAlongY ? X0 : Y0)) / Cell);
		int32 Start = -1;
		for (int32 m = 0; m <= N; ++m)
		{
			const bool bIn = m < N && State[bAlongY ? (k * NY + m) : (m * NY + k)] == 3;
			if (bIn && Start < 0) { Start = m; }
			if (!bIn && Start >= 0)
			{
				const float From = (bAlongY ? Y0 : X0) + Start * Cell, To = (bAlongY ? Y0 : X0) + (m - 1) * Cell;
				Out.Add(FString::Printf(TEXT("%.0f..%.0f (%.0f m)"), From / 100.f, To / 100.f, (To - From + Cell) / 100.f));
				Open += m - Start;
				Start = -1;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Map reach:   %s: %.0f m open in %d stretches: %s"), Name, Open * Cell / 100.f, Out.Num(), *FString::Join(Out, TEXT(", ")));
	};
	Runs(true, -10600.f, TEXT("across the gate's line, X -106 m (Y in m)"));
	Runs(true, -9900.f, TEXT("across the gate's line, X -99 m"));
	Runs(true, -9200.f, TEXT("across the gate's line, X -92 m"));
	Runs(true, -6000.f, TEXT("across the town, X -60 m"));
	Runs(true, -1000.f, TEXT("across the square, X -10 m"));
	Runs(true, 9000.f, TEXT("across the town, X 90 m"));
	Runs(false, -2600.f, TEXT("behind the west row, Y -26 m (X in m)"));
	Runs(false, 2600.f, TEXT("behind the east row, Y 26 m"));
	Runs(false, -7000.f, TEXT("the west back street, Y -70 m"));
	Runs(false, 7000.f, TEXT("the east back street, Y 70 m"));
}

/** zs.War.Parts X Y R (m): every solid part standing within R of X, Y - its name, middle, half size, and how it meets a man. */
static void ZSWarParts(const TArray<FString>& Args, UWorld* World)
{
	if (!World || Args.Num() < 3)
	{
		return;
	}
	const FVector2D At(FCString::Atof(*Args[0]) * 100.f, FCString::Atof(*Args[1]) * 100.f);
	const float R = FCString::Atof(*Args[2]) * 100.f;
	int32 N = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA<AZSRaidTerrain>() || It->IsA<APawn>())
		{
			continue;
		}
		TArray<UPrimitiveComponent*> Comps;
		It->GetComponents(Comps);
		for (const UPrimitiveComponent* P : Comps)
		{
			if (!P || P->GetCollisionEnabled() == ECollisionEnabled::NoCollision || FVector2D::Distance(FVector2D(P->Bounds.Origin), At) > R)
			{
				continue;
			}
			const float G = AZSRaidTerrain::HeightAt(P->Bounds.Origin.X, P->Bounds.Origin.Y);
			UE_LOG(LogZS, Log, TEXT("Map parts: %s at (%.0f, %.0f) half (%.0f, %.0f, %.0f), %.0f..%.0f cm over the ground, pawn %d, visible %d"), *ProbeName(P),
				P->Bounds.Origin.X, P->Bounds.Origin.Y, P->Bounds.BoxExtent.X, P->Bounds.BoxExtent.Y, P->Bounds.BoxExtent.Z,
				P->Bounds.Origin.Z - P->Bounds.BoxExtent.Z - G, P->Bounds.Origin.Z + P->Bounds.BoxExtent.Z - G, int32(P->GetCollisionResponseToChannel(ECC_Pawn)), P->IsVisible() ? 1 : 0);
			++N;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Map parts: %d solid parts within %.0f m of (%.0f, %.0f) m."), N, R / 100.f, At.X / 100.f, At.Y / 100.f);
}
static FAutoConsoleCommandWithWorldAndArgs GZSWarReachCmd(TEXT("zs.War.Reach"),
	TEXT("Tests: zs.War.Reach [Cell cm = 200] [Draw s = 0] - flood the town from the drop zone with the player's capsule: how much a man can walk to, and the open stretches across the gate's line and the town."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ZSWarReach));
static FAutoConsoleCommandWithWorldAndArgs GZSWarPartsCmd(TEXT("zs.War.Parts"),
	TEXT("Tests: zs.War.Parts X Y R (m) - log every solid part within R of X, Y."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ZSWarParts));

// ---- Round 6: invisible walls (the owner: "I still keep getting hit by invisible barriers") ---------------------------

namespace
{
	/** A piece a man cannot see: a shape (box, capsule), hidden in the game, or not drawn (a loose crate's own box is its body). */
	bool IsUnseenPart(const UPrimitiveComponent* P)
	{
		return P && !(P->GetOwner() && P->GetOwner()->IsA<AZSLooseProp>()) && (P->IsA<UShapeComponent>() || !P->IsVisible() || P->bHiddenInGame);
	}

	/** What the invisible-wall sweep found against one piece. */
	struct FGhostTally
	{
		int32 Hits = 0;
		float WorstGap = 0.f;
		FVector At = FVector::ZeroVector;
		bool bOwnTriangles = false;   // (its own triangles were met further along the same sweep: it has some to collide with)
	};
	struct FGhostSweep
	{
		int32 Points = 0, Free = 0, Sweeps = 0, Blocked = 0, Ghosts = 0, Hidden = 0;
		TMap<TWeakObjectPtr<UPrimitiveComponent>, FGhostTally> ByPart;
		TMap<FIntPoint, int32> ByCell;
		double Seconds = 0.0;
	};

	/** How far along A -> B the capsule gets before it meets something a man can SEE: the triangles of anything a query
	 *  meets (the houses, the heaps' bricks, camera-only props), looking through hidden blockers and shapes. */
	float SeenAlong(UWorld* W, const FVector& A, const FVector& B, const FCollisionShape& Shape, FCollisionQueryParams Q, const UPrimitiveComponent*& Seen)
	{
		Q.bTraceComplex = true;
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
		Obj.AddObjectTypesToQuery(ECC_PhysicsBody);
		Obj.AddObjectTypesToQuery(ECC_Destructible);
		Seen = nullptr;
		for (int32 i = 0; i < 6; ++i)
		{
			FHitResult H;
			if (!W->SweepSingleByObjectType(H, A, B, FQuat::Identity, Obj, Shape, Q))
			{
				return float(FVector::Dist(A, B));
			}
			if (IsUnseenPart(H.GetComponent()))
			{
				Q.AddIgnoredComponent(H.GetComponent());
				continue;
			}
			Seen = H.GetComponent();
			return H.bStartPenetrating ? 0.f : float(H.Distance);
		}
		return 0.f;
	}

	/** The player's capsule swept 1.5 m 8 ways from every point of a grid (on the ground, or a floor a step up): where a
	 *  sweep is stopped (and a step higher gets no further) at least Gap cm short of anything he can see. */
	FGhostSweep GhostSweep(UWorld* World, float Cell, const FBox2D& Area, float Gap, float DrawFor)
	{
		FGhostSweep S;
		if (!World)
		{
			return S;
		}
		const double T0 = FPlatformTime::Seconds();
		const FProbeBody Body(World);
		const float Reach = 150.f;
		FVector Dirs[8];
		for (int32 k = 0; k < 8; ++k)
		{
			Dirs[k] = FRotator(0.f, 45.f * k, 0.f).Vector();
		}
		// (A row of the grid a task: the looks only read the scene, and one core took 1.3 s of the mission's first frames
		// over them. The rows are put together in order, so the answer is the same as one core's. Drawing stays on one.)
		const int32 Rows = FMath::FloorToInt32((Area.Max.X - Area.Min.X) / Cell) + 1;
		TArray<FGhostSweep> ByRow;
		ByRow.SetNum(Rows);
		ParallelFor(Rows, [&](int32 Row)
		{
			FGhostSweep& S = ByRow[Row];
			const float X = float(Area.Min.X) + Cell * Row;
			for (float Y = Area.Min.Y; Y <= Area.Max.Y; Y += Cell)
			{
				++S.Points;
				const FVector C = Body.At(X, Y);
				if (Body.Inside(World, C))
				{
					continue;
				}
				++S.Free;
				// (Nothing within reach of him at all - most of the street: none of the 8 sweeps can be stopped.)
				if (!World->OverlapBlockingTestByChannel(C, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeBox(FVector(Body.R + Reach, Body.R + Reach, Body.HH)), Body.Q, Body.RP))
				{
					S.Sweeps += 8;
					continue;
				}
				for (const FVector& D : Dirs)
				{
					++S.Sweeps;
					FHitResult H;
					if (!World->SweepSingleByChannel(H, C, C + D * Reach, FQuat::Identity, ECC_Pawn, Body.Shape, Body.Q, Body.RP) || H.bStartPenetrating)
					{
						continue;
					}
					FHitResult Up;
					const FVector CU = C + FVector(0.f, 0.f, Body.StepH);
					if (!World->SweepSingleByChannel(Up, CU, CU + D * Reach, FQuat::Identity, ECC_Pawn, Body.Shape, Body.Q, Body.RP) || (!Up.bStartPenetrating && Up.Distance > H.Distance + 30.f))
					{
						continue;   // (a step he takes by himself)
					}
					++S.Blocked;
					UPrimitiveComponent* P = H.GetComponent();
					if (!P)
					{
						continue;
					}
					const UPrimitiveComponent* Seen = nullptr;
					const float SeenAt = SeenAlong(World, C, C + D * (Reach + Gap + 60.f), Body.Shape, Body.Q, Seen);
					const float Short = SeenAt - float(H.Distance);
					if (Short < Gap)
					{
						continue;
					}
					++S.Ghosts;
					const bool bHidden = IsUnseenPart(P);
					S.Hidden += bHidden ? 1 : 0;
					FGhostTally& T = S.ByPart.FindOrAdd(TWeakObjectPtr<UPrimitiveComponent>(P));
					++T.Hits;
					T.bOwnTriangles |= Seen == P;
					if (Short > T.WorstGap)
					{
						T.WorstGap = Short;
						T.At = H.ImpactPoint;
					}
					S.ByCell.FindOrAdd(FIntPoint(FMath::FloorToInt32(X / 1000.f), FMath::FloorToInt32(Y / 1000.f)))++;
					if (DrawFor > 0.f)
					{
						DrawDebugPoint(World, H.ImpactPoint + FVector(0.f, 0.f, 30.f), 14.f, bHidden ? FColor::Magenta : FColor::Cyan, false, DrawFor);
						DrawDebugLine(World, H.ImpactPoint, C + D * FMath::Min(SeenAt, Reach + Gap + 60.f), FColor::Cyan, false, DrawFor, 0, 3.f);
					}
				}
			}
		}, DrawFor > 0.f ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
		for (const FGhostSweep& Part : ByRow)
		{
			S.Points += Part.Points;
			S.Free += Part.Free;
			S.Sweeps += Part.Sweeps;
			S.Blocked += Part.Blocked;
			S.Ghosts += Part.Ghosts;
			S.Hidden += Part.Hidden;
			for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FGhostTally>& It : Part.ByPart)
			{
				FGhostTally& T = S.ByPart.FindOrAdd(It.Key);
				T.Hits += It.Value.Hits;
				T.bOwnTriangles |= It.Value.bOwnTriangles;
				if (It.Value.WorstGap > T.WorstGap)
				{
					T.WorstGap = It.Value.WorstGap;
					T.At = It.Value.At;
				}
			}
			for (const TPair<FIntPoint, int32>& It : Part.ByCell)
			{
				S.ByCell.FindOrAdd(It.Key) += It.Value;
			}
		}
		S.Seconds = FPlatformTime::Seconds() - T0;
		return S;
	}

	FString GhostLine(const UPrimitiveComponent* P, const FGhostTally& T)
	{
		const FBox B = P->Bounds.GetBox();
		const float G = AZSRaidTerrain::HeightAt(B.GetCenter().X, B.GetCenter().Y);
		return FString::Printf(TEXT("%4d  %s%s at (%.1f, %.1f) m, up to %.0f cm short of anything seen; the piece %.0f x %.0f m, %.0f cm high, pawn %d%s"), T.Hits,
			IsUnseenPart(P) ? TEXT("[hidden] ") : TEXT(""), *ProbeName(P), T.At.X / 100.f, T.At.Y / 100.f, T.WorstGap, B.GetSize().X / 100.f, B.GetSize().Y / 100.f,
			float(B.Max.Z) - G, int32(P->GetCollisionResponseToChannel(ECC_Pawn)), T.bOwnTriangles ? TEXT(", its triangles further on") : TEXT(""));
	}

	void LogGhosts(const FGhostSweep& S, const TCHAR* What, int32 Rows)
	{
		UE_LOG(LogZS, Log, TEXT("Map ghosts (%s): %d points (%d clear to stand on) x 8 ways = %d sweeps of 150 cm: %d stopped, %d of them short of anything a man can see (INVISIBLE WALLS %d, %d by hidden pieces) against %d pieces. %.2f s."),
			What, S.Points, S.Free, S.Sweeps, S.Blocked, S.Ghosts, S.Ghosts, S.Hidden, S.ByPart.Num(), S.Seconds);
		TArray<TPair<TWeakObjectPtr<UPrimitiveComponent>, FGhostTally>> Sorted;
		for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FGhostTally>& It : S.ByPart)
		{
			Sorted.Add(It);
		}
		Sorted.Sort([](const auto& A, const auto& B) { return A.Value.Hits > B.Value.Hits; });
		for (int32 i = 0; i < FMath::Min(Rows, Sorted.Num()); ++i)
		{
			if (const UPrimitiveComponent* P = Sorted[i].Key.Get())
			{
				UE_LOG(LogZS, Log, TEXT("Map ghosts:   %s"), *GhostLine(P, Sorted[i].Value));
			}
		}
		TArray<TPair<FIntPoint, int32>> Cells = S.ByCell.Array();
		Cells.Sort([](const TPair<FIntPoint, int32>& A, const TPair<FIntPoint, int32>& B) { return A.Value > B.Value; });
		FString List;
		for (int32 i = 0; i < FMath::Min(12, Cells.Num()); ++i)
		{
			List += FString::Printf(TEXT("%s(%d..%d, %d..%d) %d"), i ? TEXT("; ") : TEXT(""), Cells[i].Key.X * 10, Cells[i].Key.X * 10 + 10, Cells[i].Key.Y * 10, Cells[i].Key.Y * 10 + 10, Cells[i].Value);
		}
		if (!List.IsEmpty())
		{
			UE_LOG(LogZS, Log, TEXT("Map ghosts:   worst 10 m squares (X.., Y.. m): %s"), *List);
		}
	}

	/** The playable town: the drop zone's rubble field to the cathedral, back street to back street. */
	const FBox2D GGhostArea(FVector2D(-22000.f, -10500.f), FVector2D(17000.f, 10500.f));

	/** A mesh's collision made of its own triangles (in memory; the asset on disk is not touched). False if it has none. */
	bool ToOwnTriangles(UStaticMesh* SM)
	{
		UBodySetup* Body = SM ? SM->GetBodySetup() : nullptr;
		if (!Body || Body->CollisionTraceFlag == CTF_UseComplexAsSimple || Body->CollisionTraceFlag == CTF_UseSimpleAsComplex)
		{
			return false;
		}
		const TEnumAsByte<ECollisionTraceFlag> Was = Body->CollisionTraceFlag;
		Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
		// (The rebuild only where the collision can be cooked on the spot - the editor. A packaged game cannot cook it
		// at run time, and invalidating there would lose the mesh's cooked collision altogether - round 6 review.)
		if (Body->TriMeshGeometries.Num() == 0)
		{
#if WITH_EDITOR
			Body->InvalidatePhysicsData();
			Body->CreatePhysicsMeshes();
#endif
		}
		if (Body->TriMeshGeometries.Num() == 0)
		{
			Body->CollisionTraceFlag = Was;   // (nothing to stand on: left as it was)
#if WITH_EDITOR
			Body->InvalidatePhysicsData();
			Body->CreatePhysicsMeshes();
#endif
			return false;
		}
		return true;
	}
}

void AZSWarTown::FixGhosts()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Gap = FMath::Max(10.f, CVarWarGhostGap.GetValueOnGameThread());
	const float Cell = FMath::Clamp(CVarWarGhostCell.GetValueOnGameThread(), 75.f, 1000.f);
	UStaticMesh* const ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	TSet<UStaticMesh*> Done;
	TArray<FString> Through, Left;
	TMap<FString, int32> TriNames;
	int32 Remade = 0, Shrunk = 0;
	FGhostSweep First;
	double Seconds = 0.0;
	TMap<UStaticMeshComponent*, float> ConeDrawn;
	// (The kit's damage and grime cards - meshes named .._Decal.., flat on the walls - let men through everywhere, not
	// only where a look met one: B2 still found three bullet-hole cards the first two looks had not reached. The wall
	// behind each still stops him; rounds and the camera still meet the card.)
	int32 Cards = 0;
	for (TObjectIterator<UStaticMeshComponent> CardIt; CardIt; ++CardIt)
	{
		UStaticMeshComponent* Card = *CardIt;
		const UStaticMesh* CardMesh = Card ? Card->GetStaticMesh() : nullptr;
		if (CardMesh && Card->GetWorld() == World && Card->IsRegistered() && Card->GetCollisionEnabled() != ECollisionEnabled::NoCollision
			&& Card->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block && CardMesh->GetName().Contains(TEXT("_Decal")))
		{
			Card->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Card->SetCanEverAffectNavigation(false);
			++Cards;
		}
	}
	UE_LOG(LogZS, Log, TEXT("War town: %d of the kit's wall cards (.._Decal..) let men through before the look for invisible walls."), Cards);
	// (A piece fixed in one look can uncover another's box behind it - the checkpoint's platforms hid its house's - so it
	// looks again until a look changes nothing. Two looks at most until 22 Dec, when one still cost 0.65 s; 0.1 s now.)
	const int32 MaxLooks = 5;
	for (int32 Pass = 0; Pass < MaxLooks; ++Pass)
	{
		const FGhostSweep Found = GhostSweep(World, Cell, GGhostArea, Gap, 0.f);
		Seconds += Found.Seconds;
		if (Pass == 0)
		{
			First = Found;
			LogGhosts(Found, TEXT("found when the town was built"), 30);
		}
		else
		{
			LogGhosts(Found, *FString::Printf(TEXT("look %d"), Pass + 1), Pass == 1 ? 15 : 6);
		}
		TSet<UStaticMesh*> Tri;
		int32 Changed = 0;
		Left.Reset();
		for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, FGhostTally>& It : Found.ByPart)
		{
			UPrimitiveComponent* P = It.Key.Get();
			if (!P)
			{
				continue;
			}
			UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(P);
			UStaticMesh* SM = SMC ? SMC->GetStaticMesh() : nullptr;
			const FBox B = P->Bounds.GetBox();
			const float Top = float(B.Max.Z) - AZSRaidTerrain::HeightAt(B.GetCenter().X, B.GetCenter().Y);
			const float Span = float(FMath::Max(B.GetExtent().X, B.GetExtent().Y));
			if (IsUnseenPart(P))
			{
				if (SMC && SM == ConeMesh && P->GetOwner() == this && It.Value.WorstGap >= Gap)
				{
					// A heap's smooth cone standing out past its bricks: drawn in by three quarters of how far short of the
					// bricks it stopped him, 10 to 40% a look and to no less than 55% in all (its height kept), so a man
					// meets the bricks, or near enough, before the cone. (B2's flat 15% left cones up to 2 m out.)
					const float Radius = FMath::Max(Span, 50.f);
					const float* WasDrawn = ConeDrawn.Find(SMC);
					const float Was = WasDrawn ? *WasDrawn : 1.f;
					const float Want = FMath::Max(0.55f, Was * FMath::Clamp(1.f - 0.75f * It.Value.WorstGap / Radius, 0.6f, 0.9f));
					if (Want < Was - 0.001f)   // (as small as they go already: nothing changed, and no further look for it)
					{
						ConeDrawn.Add(SMC, Want);
						SMC->SetWorldScale3D(SMC->GetComponentScale() * FVector(Want / Was, Want / Was, 1.f));
						SMC->RecreatePhysicsState();
						FNavigationSystem::UpdateComponentData(*SMC);
						++Shrunk;
						++Changed;
					}
				}
				Left.Add(GhostLine(P, It.Value));   // (the bridge's slab, and the cones even drawn in: logged)
			}
			else if (SM && SM->GetName().Contains(TEXT("Decal")))
			{
				// The kit's damage and grime cards on the walls (meshes, not decals) had a box out from the wall: men pass
				// them now (the wall behind still stops them).
				P->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
				P->SetCanEverAffectNavigation(false);
				Through.Add(ProbeName(P));
				++Changed;
			}
			else if (SM && (It.Value.bOwnTriangles || (Top > 120.f || Span > 150.f)))
			{
				if (!Done.Contains(SM))
				{
					Tri.Add(SM);
				}
				else
				{
					Left.Add(GhostLine(P, It.Value));   // (already its own triangles: a ledge or an overhang he cannot pass)
				}
			}
			else if (Top < 120.f && Span < 150.f)
			{
				// A small piece with no triangles of its own where it stopped him: men pass through it now (rounds, sight and
				// the camera still meet it).
				P->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
				P->SetCanEverAffectNavigation(false);
				Through.Add(ProbeName(P));
				++Changed;
			}
			else
			{
				Left.Add(GhostLine(P, It.Value));
			}
		}
		TSet<UStaticMesh*> Now;
		for (UStaticMesh* SM : Tri)
		{
			if (ToOwnTriangles(SM))
			{
				Now.Add(SM);
				Done.Add(SM);
			}
		}
		if (Now.Num() > 0)
		{
			for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
			{
				UStaticMeshComponent* C = *It;
				if (C && C->GetWorld() == World && C->IsRegistered() && C->IsPhysicsStateCreated() && Now.Contains(C->GetStaticMesh()))
				{
					C->RecreatePhysicsState();
					FNavigationSystem::UpdateComponentData(*C);
					TriNames.FindOrAdd(ProbeName(C))++;
					++Remade;
				}
			}
		}
		Changed += Now.Num();
		if (Changed == 0)
		{
			break;
		}
	}
	// (Measured again only for tests - zs.War.GhostFix 2: the sweep costs a moment at the start; zs.War.Ghosts measures any time.)
	const bool bAgain = CVarWarGhostFix.GetValueOnGameThread() >= 2;
	const FGhostSweep After = bAgain ? GhostSweep(World, Cell, GGhostArea, Gap, 0.f) : FGhostSweep();
	FString Names;
	for (const TPair<FString, int32>& N : TriNames)
	{
		Names += FString::Printf(TEXT("%s%s x%d"), Names.IsEmpty() ? TEXT("") : TEXT(", "), *N.Key, N.Value);
	}
	UE_LOG(LogZS, Log, TEXT("War town: invisible walls (zs.War.GhostFix, %.0f cm grid, %.0f cm short) - %d sweeps stopped short of anything you can see, by %d pieces; %d meshes now collide with their own triangles (%d pieces in the world: %s); %d small pieces and wall cards let men through (%s); %d heap cones drawn in; after: %s. %.2f + %.2f s."),
		Cell, Gap, First.Ghosts, First.ByPart.Num(), Done.Num(), Remade, *Names, Through.Num(), *FString::Join(Through, TEXT(", ")), Shrunk,
		bAgain ? *FString::Printf(TEXT("%d (%d by hidden pieces)"), After.Ghosts, After.Hidden) : TEXT("not measured (zs.War.GhostFix 2)"), Seconds, After.Seconds);
	for (const FString& L : Left)
	{
		UE_LOG(LogZS, Log, TEXT("War town: invisible walls, left as it was: %s"), *L);
	}
	if (bAgain)
	{
		LogGhosts(After, TEXT("after the fix"), 15);
	}
}

/** zs.War.Ghosts [Cell cm = 150] [Draw s = 0] [X0 X1 Y0 Y1 m]: the invisible-wall sweep (as zs.War.GhostFix runs it), logged:
 *  how many sweeps stop short of anything a man can see, the pieces that do it (name, where, how far short), the worst
 *  10 m squares; with Draw, cyan marks (magenta for hidden pieces) and a line to what he would have expected to meet. */
static void ZSWarGhosts(const TArray<FString>& Args, UWorld* World)
{
	const float Cell = FMath::Clamp(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 150.f, 50.f, 2000.f);
	const float DrawFor = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
	FBox2D Area = GGhostArea;
	if (Args.Num() > 5)
	{
		Area = FBox2D(FVector2D(FCString::Atof(*Args[2]) * 100.f, FCString::Atof(*Args[4]) * 100.f), FVector2D(FCString::Atof(*Args[3]) * 100.f, FCString::Atof(*Args[5]) * 100.f));
	}
	LogGhosts(GhostSweep(World, Cell, Area, FMath::Max(10.f, CVarWarGhostGap.GetValueOnGameThread()), DrawFor), TEXT("probe"), 40);
}
static FAutoConsoleCommandWithWorldAndArgs GZSWarGhostsCmd(TEXT("zs.War.Ghosts"),
	TEXT("Tests: zs.War.Ghosts [Cell cm = 150] [Draw s = 0] [X0 X1 Y0 Y1 m] - sweep the player's capsule over the town and log every place he is stopped short of anything he can see (invisible walls): the pieces, where, how far short."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ZSWarGhosts));

void AZSWarTown::ExplainStuck(ACharacter* Who, const FVector& Dir)
{
	UWorld* World = Who ? Who->GetWorld() : nullptr;
	UCapsuleComponent* Cap = Who ? Who->GetCapsuleComponent() : nullptr;
	const FVector D = Dir.GetSafeNormal2D();
	if (!World || !Cap || D.IsNearlyZero())
	{
		return;
	}
	// His own capsule a hand off the floor (a floor he stands on is not what stops him), 80 cm on the way he wants to go.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarStuck), false, Who);
	FCollisionResponseParams RP;
	Cap->InitSweepCollisionParams(Q, RP);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(), Cap->GetScaledCapsuleHalfHeight());
	const FVector A = Who->GetActorLocation() + FVector(0.f, 0.f, 6.f);
	FHitResult H;
	if (!World->SweepSingleByChannel(H, A, A + D * 80.f, FQuat::Identity, ECC_Pawn, Shape, Q, RP))
	{
		UE_LOG(LogZS, Log, TEXT("Raid bot:   stuck against nothing within 80 cm (held up, or turning)."));
		return;
	}
	const AActor* O = H.GetActor();
	FString Kind = TEXT("a thing he can see");
	if (O && O->IsA<APawn>())
	{
		Kind = TEXT("A MAN");
	}
	else if (O && O->IsA<AZSWarTank>())
	{
		Kind = TEXT("A TANK");
	}
	else if (O && O->IsA<AZSRaidTerrain>())
	{
		Kind = TEXT("THE GROUND (a slope or a lip)");
	}
	else
	{
		const UPrimitiveComponent* Seen = nullptr;
		const float SeenAt = SeenAlong(World, A, A + D * 230.f, Shape, Q, Seen);
		const float Short = SeenAt - float(H.Distance);
		if (Short >= FMath::Max(10.f, CVarWarGhostGap.GetValueOnGameThread()))
		{
			Kind = FString::Printf(TEXT("AN INVISIBLE WALL (nothing seen for %.0f cm more)"), Short);
		}
		else if (IsUnseenPart(H.GetComponent()))
		{
			Kind = TEXT("a heap of brick he can see (its smooth shape)");
		}
	}
	UE_LOG(LogZS, Log, TEXT("Raid bot:   stuck against %s - %s, %.0f cm ahead%s, at (%.1f, %.1f) m."), *ProbeName(H.GetComponent()), *Kind, H.Distance,
		H.bStartPenetrating ? TEXT(" (already touching)") : TEXT(""), H.ImpactPoint.X / 100.f, H.ImpactPoint.Y / 100.f);
}

/**
 * zs.War.Probe [Cell cm = 300] [Draw s = 0] [X0 X1 Y0 Y1 m]: sweeps the player's own capsule (his collision, his step
 * height) 1.5 m in each of 8 directions from every point of a grid over the playable town, and counts where he is
 * stopped: by a step he cannot take (the same sweep a step higher gets no further), by what (snags: things lower than
 * 90 cm or thin, that a man expects to step over or slide past; unseen collision; brick heaps; the rest - walls, cover),
 * and the pockets (6 or more of the 8 ways shut). Logs the totals, the 30 worst offenders by name and the 15 worst 10 m
 * cells; with Draw, marks them in the world for that long (red snags, magenta unseen, yellow heaps, orange pockets).
 * Then the tank lanes: what stands in each (zs.War.LaneCheck alone does only that).
 */
static void ZSWarLaneCheck(UWorld* World);
static void ZSWarProbe(const TArray<FString>& Args, UWorld* World)
{
	if (!World)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	const float Cell = FMath::Clamp(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 300.f, 100.f, 2000.f);
	const float DrawFor = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
	float X0 = -22000.f, X1 = 17000.f, Y0 = -10500.f, Y1 = 10500.f;
	if (Args.Num() > 5)
	{
		X0 = FCString::Atof(*Args[2]) * 100.f; X1 = FCString::Atof(*Args[3]) * 100.f;
		Y0 = FCString::Atof(*Args[4]) * 100.f; Y1 = FCString::Atof(*Args[5]) * 100.f;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarProbe), false);
	FCollisionResponseParams RP;
	float R = 40.f, HH = 92.f, StepH = 45.f;
	if (ACharacter* Me = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(World, 0)))
	{
		if (UCapsuleComponent* Cap = Me->GetCapsuleComponent())
		{
			R = Cap->GetScaledCapsuleRadius();
			HH = Cap->GetScaledCapsuleHalfHeight();
			Cap->InitSweepCollisionParams(Q, RP);
		}
		if (Me->GetCharacterMovement())
		{
			StepH = Me->GetCharacterMovement()->MaxStepHeight;
		}
	}
	Q.bTraceComplex = false;
	ProbeIgnores(World, Q);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(R, HH);
	FVector Dirs[8];
	for (int32 k = 0; k < 8; ++k)
	{
		Dirs[k] = FRotator(0.f, 45.f * k, 0.f).Vector();
	}
	const float Reach = 150.f;
	int32 Points = 0, Free = 0, Sweeps = 0, Blocked = 0, Snags = 0, Unseen = 0, HeapHits = 0, Pockets = 0;
	TMap<FString, int32> ByName;
	TMap<FIntPoint, int32> ByCell;
	for (float X = X0; X <= X1; X += Cell)
	{
		for (float Y = Y0; Y <= Y1; Y += Cell)
		{
			++Points;
			const float G = AZSRaidTerrain::HeightAt(X, Y);
			const FVector C(X, Y, G + HH + 4.f);
			if (World->OverlapBlockingTestByChannel(C, FQuat::Identity, ECC_Pawn, Shape, Q, RP))
			{
				continue;   // (inside something: a house, a heap)
			}
			++Free;
			int32 Shut = 0;
			for (const FVector& D : Dirs)
			{
				++Sweeps;
				FHitResult H;
				if (!World->SweepSingleByChannel(H, C, C + D * Reach, FQuat::Identity, ECC_Pawn, Shape, Q, RP) || H.bStartPenetrating)
				{
					continue;
				}
				// (A step he takes by himself: the same sweep a step higher gets past it.)
				FHitResult Up;
				const FVector CU = C + FVector(0.f, 0.f, StepH);
				if (!World->SweepSingleByChannel(Up, CU, CU + D * Reach, FQuat::Identity, ECC_Pawn, Shape, Q, RP) || (!Up.bStartPenetrating && Up.Distance > H.Distance + 30.f))
				{
					continue;
				}
				++Shut;
				++Blocked;
				const UPrimitiveComponent* P = H.GetComponent();
				const FBox B = P ? P->Bounds.GetBox() : FBox(ForceInit);
				const float Top = B.IsValid ? B.Max.Z - AZSRaidTerrain::HeightAt(H.ImpactPoint.X, H.ImpactPoint.Y) : 0.f;
				const float Wide = B.IsValid ? FMath::Max(B.GetExtent().X, B.GetExtent().Y) : 0.f;
				const FString Name = ProbeName(P);
				const bool bUnseen = P && !(P->GetOwner() && P->GetOwner()->IsA<AZSLooseProp>()) && Name != TEXT("Cone") && Name != TEXT("ProceduralMeshComponent") && (P->IsA<UShapeComponent>() || !P->IsVisible() || P->bHiddenInGame);   // (a loose crate's own box is its body)
				const bool bSnag = !bUnseen && (Top < 90.f || (Wide < 60.f && Top < 200.f));
				const bool bHeap = !bUnseen && !bSnag && (Name == TEXT("Cone") || Name == TEXT("ProceduralMeshComponent") || Name.Contains(TEXT("Debris")) || Name.Contains(TEXT("rubble")) || Name.Contains(TEXT("broken")) || Name.Contains(TEXT("concrete")));
				Unseen += bUnseen ? 1 : 0;
				Snags += bSnag ? 1 : 0;
				HeapHits += bHeap ? 1 : 0;
				ByName.FindOrAdd(FString::Printf(TEXT("%s%s"), bUnseen ? TEXT("[unseen] ") : bSnag ? TEXT("[snag] ") : bHeap ? TEXT("[heap] ") : TEXT(""), *Name))++;
				if (bUnseen || bSnag)
				{
					ByCell.FindOrAdd(FIntPoint(FMath::FloorToInt32(X / 1000.f), FMath::FloorToInt32(Y / 1000.f)))++;
				}
				if (DrawFor > 0.f && (bUnseen || bSnag || bHeap))
				{
					DrawDebugPoint(World, H.ImpactPoint + FVector(0.f, 0.f, 30.f), 12.f, bUnseen ? FColor::Magenta : bSnag ? FColor::Red : FColor::Yellow, false, DrawFor);
				}
			}
			if (Shut >= 6)
			{
				++Pockets;
				ByCell.FindOrAdd(FIntPoint(FMath::FloorToInt32(X / 1000.f), FMath::FloorToInt32(Y / 1000.f))) += 4;
				if (DrawFor > 0.f)
				{
					DrawDebugPoint(World, C, 26.f, FColor::Orange, false, DrawFor);
				}
			}
		}
	}
	UE_LOG(LogZS, Log, TEXT("Map probe: %d points every %.0f cm (%d clear to stand on) x 8 ways = %d sweeps of %.0f cm (capsule %.0f x %.0f, step %.0f): %d blocked - %d by snags (low or thin), %d by unseen collision, %d by brick heaps, the rest walls and cover; %d pockets (6+ of 8 ways shut). SNAGS+UNSEEN %d. %.1f s."),
		Points, Cell, Free, Sweeps, Reach, R, HH, StepH, Blocked, Snags, Unseen, HeapHits, Pockets, Snags + Unseen, FPlatformTime::Seconds() - T0);
	ByName.ValueSort([](int32 A, int32 B) { return A > B; });
	int32 n = 0;
	for (const TPair<FString, int32>& It : ByName)
	{
		if (n++ >= 30) { break; }
		UE_LOG(LogZS, Log, TEXT("Map probe:   %5d  %s"), It.Value, *It.Key);
	}
	ByCell.ValueSort([](int32 A, int32 B) { return A > B; });
	n = 0;
	for (const TPair<FIntPoint, int32>& It : ByCell)
	{
		if (n++ >= 15) { break; }
		UE_LOG(LogZS, Log, TEXT("Map probe:   cell X %d..%d m, Y %d..%d m: %d (snags and unseen; a pocket counts 4)"), It.Key.X * 10, It.Key.X * 10 + 10, It.Key.Y * 10, It.Key.Y * 10 + 10, It.Value);
	}
	ZSWarLaneCheck(World);
}

/** zs.War.LaneCheck: what stands in the tanks' lanes and the crossings (anything solid but men, tanks and the ground). */
static void ZSWarLaneCheck(UWorld* World)
{
	using namespace ZSWarLayout;
	if (!World)
	{
		return;
	}
	struct FLane { const TCHAR* Name; FVector2D A, B; float Half; };
	const FLane Lanes[] = {
		{ TEXT("main street (Y -500..500, gate to plaza)"), FVector2D(Checkpoint.X + 900.f, 0.f), FVector2D(13000.f, 0.f), 500.f },
		{ TEXT("south cross street"), FVector2D(CrossSouthX, -5500.f), FVector2D(CrossSouthX, 5500.f), 400.f },
		{ TEXT("north cross street"), FVector2D(CrossNorthX, -5500.f), FVector2D(CrossNorthX, 5500.f), 400.f },
		{ TEXT("the gate's way through"), FVector2D(Checkpoint.X - 1500.f, 200.f), FVector2D(Checkpoint.X + 900.f, 200.f), 300.f },
		{ TEXT("west crossing"), FVector2D(WestCrossing.X - 2500.f, WestCrossing.Y), FVector2D(WestCrossing.X + 2500.f, WestCrossing.Y), CrossingHalfWidth - 100.f },
		{ TEXT("east crossing"), FVector2D(EastCrossing.X - 2500.f, EastCrossing.Y), FVector2D(EastCrossing.X + 2500.f, EastCrossing.Y), CrossingHalfWidth - 100.f },
	};
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWarLanes), false);
	ProbeIgnores(World, Q);
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	Solid.AddObjectTypesToQuery(ECC_PhysicsBody);
	for (const FLane& L : Lanes)
	{
		const FVector2D Mid = (L.A + L.B) * 0.5f;
		const float Len = FVector2D::Distance(L.A, L.B);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(L.B.Y - L.A.Y, L.B.X - L.A.X));
		TArray<FOverlapResult> Hits;
		World->OverlapMultiByObjectType(Hits, FVector(Mid.X, Mid.Y, AZSRaidTerrain::HeightAt(Mid.X, Mid.Y) + 260.f), FRotator(0.f, Yaw, 0.f).Quaternion(), Solid,
			FCollisionShape::MakeBox(FVector(Len * 0.5f, L.Half, 240.f)), Q);
		TArray<FString> Names;
		for (const FOverlapResult& O : Hits)
		{
			if (const UPrimitiveComponent* P = O.GetComponent())
			{
				Names.AddUnique(FString::Printf(TEXT("%s (%.0f, %.0f)"), *ProbeName(P), P->Bounds.Origin.X, P->Bounds.Origin.Y));
			}
		}
		UE_LOG(LogZS, Log, TEXT("Map lanes: %s, %.0f m: %d things in it%s%s"), L.Name, Len / 100.f, Names.Num(), Names.Num() ? TEXT(": ") : TEXT("."), *FString::Join(Names, TEXT("; ")));
	}
}

/** Tests: eight walls round the player, 3 m high (gone after 20 s), and he pushes forward - zs.War.LetOut must let him out. */
static void ZSWarBoxMe(const TArray<FString>&, UWorld* World)
{
	const APawn* Me = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Me || !Cube)
	{
		return;
	}
	for (int32 i = 0; i < 8; ++i)
	{
		const FRotator Rot(0.f, i * 45.f, 0.f);
		if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Me->GetActorLocation() + Rot.Vector() * 95.f + FVector(0.f, 0.f, 60.f), Rot))
		{
			A->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(Cube);
			A->SetActorScale3D(FVector(0.2f, 0.9f, 3.f));
			A->SetLifeSpan(20.f);
		}
	}
	GBoxMePush = 8.f;
	UE_LOG(LogZS, Log, TEXT("War town: the player walled in for a test (zs.War.BoxMe) at (%.1f, %.1f) m."), Me->GetActorLocation().X / 100.f, Me->GetActorLocation().Y / 100.f);
}
static FAutoConsoleCommandWithWorldAndArgs GZSWarBoxMeCmd(TEXT("zs.War.BoxMe"),
	TEXT("Tests: zs.War.BoxMe - eight walls round the player for 20 s; zs.War.LetOut must let him out."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ZSWarBoxMe));

static FAutoConsoleCommandWithWorldAndArgs GZSWarProbeCmd(TEXT("zs.War.Probe"),
	TEXT("Tests: zs.War.Probe [Cell cm = 300] [Draw s = 0] [X0 X1 Y0 Y1 m] - sweep the player's capsule 8 ways over a grid of the town and log where he is stopped by snags, unseen collision, heaps, and the pockets; then the tank lanes."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ZSWarProbe));
static FAutoConsoleCommandWithWorldAndArgs GZSWarLaneCmd(TEXT("zs.War.LaneCheck"),
	TEXT("Tests: zs.War.LaneCheck - log what stands in the tanks' lanes and the crossings."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World) { ZSWarLaneCheck(World); }));

/**
 * zs.War.MapCam X Y Z [Yaw = 0] [Pitch = -90] [FOV = 70]: the view from a fixed camera at X, Y (m), Z m over the ground
 * there, the HUD hidden (pictures of the map: the crossings, the town from above). zs.War.MapCam off: back to the player.
 */
static TWeakObjectPtr<ACameraActor> GZSMapCam;
static void ZSWarMapCam(const TArray<FString>& Args, UWorld* World)
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	if (Args.Num() < 3)
	{
		if (PC->GetPawn())
		{
			PC->SetViewTarget(PC->GetPawn());
		}
		if (PC->MyHUD)
		{
			PC->MyHUD->bShowHUD = true;
		}
		if (GZSMapCam.IsValid())
		{
			GZSMapCam->Destroy();
		}
		return;
	}
	const float X = FCString::Atof(*Args[0]) * 100.f, Y = FCString::Atof(*Args[1]) * 100.f;
	const float Z = FCString::Atof(*Args[2]) * 100.f + AZSRaidTerrain::HeightAt(X, Y);
	const float Yaw = Args.Num() > 3 ? FCString::Atof(*Args[3]) : 0.f;
	const float Pitch = Args.Num() > 4 ? FCString::Atof(*Args[4]) : -90.f;
	const float FOV = Args.Num() > 5 ? FCString::Atof(*Args[5]) : 70.f;
	if (!GZSMapCam.IsValid())
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GZSMapCam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector(X, Y, Z), FRotator(Pitch, Yaw, 0.f), P);
	}
	if (ACameraActor* Cam = GZSMapCam.Get())
	{
		Cam->SetActorLocationAndRotation(FVector(X, Y, Z), FRotator(Pitch, Yaw, 0.f));
		if (UCameraComponent* CC = Cam->GetCameraComponent())
		{
			CC->SetFieldOfView(FMath::Clamp(FOV, 10.f, 140.f));
			CC->SetConstraintAspectRatio(false);
		}
		PC->SetViewTarget(Cam);
		if (PC->MyHUD)
		{
			PC->MyHUD->bShowHUD = false;
		}
		UE_LOG(LogZS, Log, TEXT("Map camera: at %s, yaw %.0f, pitch %.0f, FOV %.0f."), *Cam->GetActorLocation().ToCompactString(), Yaw, Pitch, FOV);
	}
}
static FAutoConsoleCommandWithWorldAndArgs GZSWarMapCamCmd(TEXT("zs.War.MapCam"),
	TEXT("Tests: zs.War.MapCam X Y Z [Yaw = 0] [Pitch = -90] [FOV = 70] - view the map from a fixed camera (m; Z over the ground there), the HUD hidden; zs.War.MapCam off - back to the player."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ZSWarMapCam));
