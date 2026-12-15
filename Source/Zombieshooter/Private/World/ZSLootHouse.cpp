#include "World/ZSLootHouse.h"
#include "World/ZSLootCrate.h"
#include "World/ZSLootItem.h"
#include "Core/ZSValuableCatalog.h"
#include "Rounds/ZSRoundManagerComponent.h"
#include "Zombies/ZSZombieBase.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "Rounds/ZSGameState_Survival.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeProxy.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "AI/Navigation/NavigationTypes.h"
#include "NavigationPath.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Player/ZSPlayerCharacter.h"
#include "UI/ZSHUD.h"
#include "Zombieshooter.h"

namespace
{
	// Kit measurements (import_industrial_kit.py): a wall is 2 m wide and 3 m tall, its face at +3 cm on its local +Y
	// and 25 cm deep behind it; a floor tile is 2 x 2 m with its top at +3 cm. Walls here are two pieces back to back.
	constexpr float HouseWallBack = 25.f;
	constexpr float HouseWallHalf = 28.f;
	constexpr float HouseStoreyHeight = 300.f;
	const TCHAR* HousePostApo = TEXT("/Game/PostApocalypticPack/Models/");
}

AZSLootHouse::AZSLootHouse()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

FVector AZSLootHouse::W(float LocalX, float LocalY, float Z) const
{
	FVector P = GetActorTransform().TransformPosition(FVector(LocalX, LocalY, 0.f));
	P.Z = Z;
	return P;
}

float AZSLootHouse::GroundAt(float LocalX, float LocalY) const
{
	const FVector P = W(LocalX, LocalY, GetActorLocation().Z);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSHouseGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 1500.f), P - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return GetActorLocation().Z;
}

bool AZSLootHouse::SiteIsClear(UWorld* World, const FVector& Location, float Yaw)
{
	const FTransform T(FRotator(0.f, Yaw, 0.f), Location);
	float Lo = TNumericLimits<float>::Max(), Hi = -TNumericLimits<float>::Max();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSHouseSite), false);
	// The footprint and the porch in front of the door: flat street (a step of at most 25 cm, so the door is walkable).
	for (float X : { -HalfX, 0.f, HalfX, HalfX + 250.f })
	{
		for (float Y : { -HalfY, -HalfY * 0.5f, 0.f, HalfY * 0.5f, HalfY })
		{
			const FVector P = T.TransformPosition(FVector(X, Y, 0.f));
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 1500.f), P - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params)
				|| Hit.ImpactNormal.Z < 0.95f)
			{
				return false;
			}
			Lo = FMath::Min(Lo, Hit.ImpactPoint.Z);
			Hi = FMath::Max(Hi, Hit.ImpactPoint.Z);
		}
	}
	if (Hi - Lo > 25.f)
	{
		return false;
	}
	// Nothing standing there between knee and roof height (the city's buildings, wrecks, lamp posts, trees), with a
	// metre to spare all round and three in front of the door.
	const FVector Box(HalfX + 100.f + 150.f, HalfY + 100.f, 140.f);
	const FVector Centre = T.TransformPosition(FVector(150.f, 0.f, 0.f));
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	return !World->OverlapAnyTestByObjectType(FVector(Centre.X, Centre.Y, Hi + 190.f), FRotator(0.f, Yaw, 0.f).Quaternion(), Objects, FCollisionShape::MakeBox(Box), Params);
}

void AZSLootHouse::Add(const FString& Piece, const FVector& WorldPos, const FRotator& Rot, const FVector& Scale, bool bShadow, bool bCollide)
{
	TObjectPtr<UInstancedStaticMeshComponent>* Found = Meshes.Find(Piece);
	UInstancedStaticMeshComponent* C = Found ? Found->Get() : nullptr;
	if (!C)
	{
		if (Found)
		{
			return;   // tried before, missing
		}
		const FString Path = Piece.StartsWith(TEXT("/")) ? Piece : FString::Printf(TEXT("/Game/IndustrialKit/%s/StaticMeshes/%s_LOD0.%s_LOD0"), *Piece, *Piece, *Piece);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			UE_LOG(LogZS, Warning, TEXT("Stash house: no mesh %s"), *Path);
			Meshes.Add(Piece, nullptr);
			return;
		}
		C = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		C->SetupAttachment(RootComponent);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetCastShadow(bShadow);
		// The kit's rusty-orange stud material reads as junk across a floor: worn steel instead.
		static const TCHAR* SteelPath = TEXT("/Game/IndustrialKit/SM_Floor_Concrete_2x2/Materials/M_Steel_Worn.M_Steel_Worn");
		if (UMaterialInterface* Steel = Piece.Contains(TEXT("Floor")) ? LoadObject<UMaterialInterface>(nullptr, SteelPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr)
		{
			const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
			for (int32 i = 0; i < Slots.Num(); ++i)
			{
				if (Slots[i].MaterialInterface && Slots[i].MaterialInterface->GetName() == TEXT("M_Rust_Heavy"))
				{
					C->SetMaterial(i, Steel);
				}
			}
		}
		if (bCollide)
		{
			C->SetCollisionProfileName(TEXT("BlockAll"));
		}
		else
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
		}
		C->RegisterComponent();
		Meshes.Add(Piece, C);
	}
	C->AddInstance(FTransform(Rot, WorldPos, Scale), true);
}

void AZSLootHouse::WallRun(float NormalYaw, const FVector2D& Normal, const FVector2D& Tangent, float Offset, int32 Tiles, int32 Opening, const TCHAR* OpenPiece, bool bTwoSided)
{
	const float Yaw = GetActorRotation().Yaw;
	const FRotator Out(0.f, Yaw + NormalYaw - 90.f, 0.f);
	const FRotator In(0.f, Out.Yaw + 180.f, 0.f);
	const float Top = FloorZ + HouseStoreyHeight;
	for (int32 i = 0; i < Tiles; ++i)
	{
		const float Along = -Tiles * 100.f + 100.f + 200.f * i;
		const FVector2D P = Normal * (Offset + HouseWallBack) + Tangent * Along;
		const FVector2D Q = Normal * (Offset - HouseWallBack) + Tangent * Along;
		if (i == Opening && !OpenPiece)
		{
			// A doorway: open to 2.2 m (the kit's door piece has a fixed, half-open leaf that blocks the way), a lintel
			// above on both faces, and concrete jambs closing the wall's ends.
			const float LintelZ = FloorZ + 220.f;
			const float LintelScale = (Top - LintelZ) / 300.f;
			Add(TEXT("SM_Wall_Concrete_2x3"), W(P.X, P.Y, LintelZ), Out, FVector(1.f, 1.f, LintelScale));
			if (bTwoSided)
			{
				Add(TEXT("SM_Wall_Concrete_2x3"), W(Q.X, Q.Y, LintelZ), In, FVector(1.f, 1.f, LintelScale));
			}
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const FVector2D J = Normal * Offset + Tangent * (Along + Side * 92.f);
				Add(TEXT("SM_Pillar_Concrete_3m"), W(J.X, J.Y, BaseZ), FRotator(0.f, Yaw + NormalYaw, 0.f), FVector(2.f, 0.55f, WallScale));
			}
			continue;
		}
		const TCHAR* Piece = (i == Opening && OpenPiece) ? OpenPiece : TEXT("SM_Wall_Concrete_2x3");
		Add(Piece, W(P.X, P.Y, BaseZ), Out, FVector(1.f, 1.f, WallScale));
		if (bTwoSided)
		{
			Add(Piece, W(Q.X, Q.Y, BaseZ), In, FVector(1.f, 1.f, WallScale));
		}
	}
}

bool AZSLootHouse::IsInside(const FVector& Point) const
{
	if (!bBuilt)
	{
		return false;
	}
	const FVector L = GetActorTransform().InverseTransformPosition(Point);
	return FMath::Abs(L.X) < HalfX && FMath::Abs(L.Y) < HalfY && Point.Z > FloorZ - 50.f && Point.Z < FloorZ + HouseStoreyHeight + 50.f;
}

FVector AZSLootHouse::GetDoor() const
{
	return W(HalfX + 150.f, -HalfY + 100.f + 200.f * DoorTile, FloorZ);
}

bool AZSLootHouse::Build(FRandomStream& Rand, float Deep)
{
	// The voices the house uses later, loaded now (at map start) rather than mid-fight.
	if (Groans.Num() == 0)
	{
		for (int32 N = 1; N <= 6; ++N)
		{
			if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/ZS/Audio/ZombieVoices/ZV_Groan_%d.ZV_Groan_%d"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Groans.Add(S); }
		}
		for (int32 N = 1; N <= 3; ++N)
		{
			if (USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/ZS/Audio/ZombieVoices/ZV_Scream_%d.ZV_Scream_%d"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Screams.Add(S); }
		}
	}
	if (bBuilt)
	{
		return true;
	}
	if (!LoadObject<UStaticMesh>(nullptr, TEXT("/Game/IndustrialKit/SM_Wall_Concrete_2x3/StaticMeshes/SM_Wall_Concrete_2x3_LOD0.SM_Wall_Concrete_2x3_LOD0"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		return false;
	}
	const float Yaw = GetActorRotation().Yaw;
	float Lo = TNumericLimits<float>::Max(), Hi = -TNumericLimits<float>::Max();
	for (float X : { -HalfX, 0.f, HalfX })
	{
		for (float Y : { -HalfY, 0.f, HalfY })
		{
			const float G = GroundAt(X, Y);
			Lo = FMath::Min(Lo, G);
			Hi = FMath::Max(Hi, G);
		}
	}
	FloorZ = Hi + 5.f;
	BaseZ = Lo - 30.f;   // into the ground a little (no gaps under the walls)
	WallScale = (FloorZ + HouseStoreyHeight - BaseZ) / 300.f;
	DoorTile = Rand.RandRange(1, 4);
	InnerDoorTile = DoorTile <= 2 ? Rand.RandRange(3, 4) : Rand.RandRange(1, 2);   // not in line with the front door

	// Outer walls: the door at the front, a window each side, two-sided (a face outside and one inside).
	WallRun(0.f, FVector2D(1, 0), FVector2D(0, 1), HalfX, 6, DoorTile, nullptr);
	WallRun(180.f, FVector2D(-1, 0), FVector2D(0, 1), HalfX, 6, -1, TEXT("SM_Wall_Concrete_2x3"));
	WallRun(90.f, FVector2D(0, 1), FVector2D(1, 0), HalfY, 4, 2, TEXT("SM_Wall_Window_2x3"));
	WallRun(-90.f, FVector2D(0, -1), FVector2D(1, 0), HalfY, 4, 1, TEXT("SM_Wall_Window_2x3"));
	// The inner wall between the rooms (at X = 0), with its own doorway.
	WallRun(0.f, FVector2D(1, 0), FVector2D(0, 1), 0.f, 6, InnerDoorTile, nullptr);
	// Corner pillars hide the seams.
	for (int32 Cx = -1; Cx <= 1; Cx += 2)
	{
		for (int32 Cy = -1; Cy <= 1; Cy += 2)
		{
			Add(TEXT("SM_Pillar_Concrete_3m"), W(Cx * (HalfX + 14.f), Cy * (HalfY + 14.f), BaseZ), FRotator(0.f, Yaw, 0.f), FVector(1.f, 1.f, WallScale + 0.08f));
		}
	}
	// Floor (tiles, with a drain here and there), a slab porch in front of the door, and a flat roof.
	for (int32 ix = 0; ix < 4; ++ix)
	{
		for (int32 iy = 0; iy < 6; ++iy)
		{
			const float X = -HalfX + 100.f + 200.f * ix, Y = -HalfY + 100.f + 200.f * iy;
			const int32 h = (ix * 7 + iy * 13 + DoorTile) % 9;
			Add(h == 4 ? TEXT("SM_Floor_Drain_2x2") : TEXT("SM_Floor_Tile_2x2"), W(X, Y, FloorZ - 3.f), FRotator(0.f, Yaw, 0.f), FVector::OneVector, false);
			Add(TEXT("SM_Floor_Concrete_2x2"), W(X, Y, FloorZ + HouseStoreyHeight - 3.f), FRotator(0.f, Yaw, 0.f), FVector(1.f, 1.f, 1.f), true);
		}
	}
	const float DoorY = -HalfY + 100.f + 200.f * DoorTile;
	Add(TEXT("SM_Floor_Concrete_2x2"), W(HalfX + 100.f, DoorY, FloorZ - 3.f), FRotator(0.f, Yaw, 0.f), FVector::OneVector, false);
	// Lights: a caged bulb in the front room, a red emergency lamp in the back (both flicker; no shadows).
	const float LightZ = FloorZ + HouseStoreyHeight - 30.f;
	Add(TEXT("SM_Light_Caged_Bulb"), W(HalfX * 0.5f, 0.f, LightZ), FRotator(0.f, Yaw, 0.f), FVector::OneVector, false, false);
	Add(TEXT("SM_Light_Emergency_Red"), W(-HalfX * 0.5f, 0.f, LightZ), FRotator(0.f, Yaw, 0.f), FVector::OneVector, false, false);
	for (int32 i = 0; i < 2; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);   // local lights stay shadowless
		L->bUseInverseSquaredFalloff = false;
		L->SetLightFalloffExponent(2.f);
		L->SetLightColor(i == 0 ? FLinearColor(1.f, 0.78f, 0.5f) : FLinearColor(1.f, 0.12f, 0.08f));
		L->SetIntensity(i == 0 ? 2.2f : 1.6f);
		L->SetAttenuationRadius(i == 0 ? 700.f : 650.f);
		L->SetVolumetricScatteringIntensity(0.6f);
		L->SetWorldLocation(W((i == 0 ? 0.5f : -0.5f) * HalfX, 0.f, LightZ - 25.f));
		L->RegisterComponent();
		Lights.Add(L);
	}

	// The loot: a military crate in the front room, a locker against the back wall, and two good finds in the back
	// room (tier 1, a fair chance of a rare one deeper in).
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UWorld* World = GetWorld();
	const FVector Fwd = GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = GetActorRightVector().GetSafeNormal2D();
	{
		const float Side = DoorTile <= 2 ? 1.f : -1.f;   // the far side of the front room from the door
		const FVector At = W(HalfX * 0.5f, Side * (HalfY - HouseWallHalf - 55.f), FloorZ);
		if (AZSLootCrate* Crate = World->SpawnActor<AZSLootCrate>(AZSLootCrate::StaticClass(), At, FRotator::ZeroRotator, SP))
		{
			Crate->Setup(1, Deep, Right * Side);
			LootActors.Add(Crate);
		}
	}
	{
		const float LockerY = (InnerDoorTile <= 2 ? 1.f : -1.f) * HalfY * 0.45f;
		const FVector At = W(-HalfX + HouseWallHalf + 55.f, LockerY, FloorZ);
		if (AZSLootCrate* Crate = World->SpawnActor<AZSLootCrate>(AZSLootCrate::StaticClass(), At, FRotator::ZeroRotator, SP))
		{
			Crate->Setup(2, FMath::Min(1.f, Deep + 0.3f), -Fwd);
			LootActors.Add(Crate);
		}
	}
	for (int32 k = 0; k < 2; ++k)
	{
		const uint8 Tier = Rand.FRand() < 0.15f + 0.25f * Deep ? 2 : 1;
		const AZSGameState_Survival* LootGS = GetWorld() ? GetWorld()->GetGameState<AZSGameState_Survival>() : nullptr;
		const FZSValuable V = ZSValuableCatalog::Roll(ZSValuableCatalog::Pick(Tier, Rand, LootGS ? LootGS->LootRegion : NAME_None), Rand, LootGS ? LootGS->LootScale : 1.f);
		const FVector At = W(-HalfX * 0.5f + Rand.FRandRange(-80.f, 80.f), (k == 0 ? -1.f : 1.f) * HalfY * Rand.FRandRange(0.25f, 0.6f), FloorZ + 21.f);
		if (AZSLootItem* Item = World->SpawnActor<AZSLootItem>(AZSLootItem::StaticClass(), At, FRotator(0.f, Rand.FRandRange(0.f, 360.f), 0.f), SP))
		{
			Item->Setup(V);
			LootActors.Add(Item);
		}
	}

	// The landscape's grass would grow up through the floor: none under the house or its porch.
	{
		const FVector C = W(75.f, 0.f, FloorZ);
		const float R = FMath::Max(HalfX + 300.f, HalfY + 60.f);
		ALandscapeProxy::AddExclusionBox(FWeakObjectPtr(this), FBox(C - FVector(R, R, 400.f), C + FVector(R, R, 400.f)));
		// ...and the map's painted foliage (grass tufts, weeds) inside the walls goes too.
		FBox InsideWorld(ForceInit);
		for (const FVector2D Corner : { FVector2D(-HalfX, -HalfY), FVector2D(HalfX, -HalfY), FVector2D(HalfX, HalfY), FVector2D(-HalfX, HalfY) })
		{
			InsideWorld += W(Corner.X, Corner.Y, FloorZ - 60.f);
			InsideWorld += W(Corner.X, Corner.Y, FloorZ + 200.f);
		}
		int32 Weeds = 0;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (!It->GetClass()->GetName().Contains(TEXT("InstancedFoliageActor"))) { continue; }
			TInlineComponentArray<UInstancedStaticMeshComponent*> Ism(*It);
			for (UInstancedStaticMeshComponent* Comp : Ism)
			{
				TArray<int32> Hit = Comp->GetInstancesOverlappingBox(InsideWorld, true);
				if (Hit.Num() > 0) { Weeds += Hit.Num(); Comp->RemoveInstances(Hit); }
			}
		}
		if (Weeds > 0) { UE_LOG(LogZS, Verbose, TEXT("Stash house %s: cleared %d foliage instances"), *GetName(), Weeds); }
	}

	bBuilt = true;
	int32 Instances = 0;
	for (const TPair<FString, TObjectPtr<UInstancedStaticMeshComponent>>& M : Meshes)
	{
		Instances += M.Value ? M.Value->GetInstanceCount() : 0;
	}
	UE_LOG(LogZS, Log, TEXT("Stash house at %s yaw %.0f: floor %.0f, door tile %d, %d pieces"), *GetActorLocation().ToCompactString(), Yaw, FloorZ, DoorTile, Instances);
	return true;
}

void AZSLootHouse::EndPlay(const EEndPlayReason::Type Reason)
{
	ALandscapeProxy::RemoveExclusionBox(FWeakObjectPtr(this));
	Super::EndPlay(Reason);
}

bool AZSLootHouse::CheckReachable(const APawn* Player)
{
	if (bReachable)
	{
		return true;
	}
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	FNavLocation Door;
	if (!NavData || !Nav->ProjectPointToNavigation(GetDoor(), Door, FVector(120.f, 120.f, 200.f)))
	{
		return false;   // no NavMesh at the door yet (it builds round the player): ask again shortly, count nothing
	}
	auto Walkable = [this, Nav, NavData, &Door](const FVector& From)
	{
		FPathFindingQuery Query(this, *NavData, From, Door.Location);
		Query.SetAllowPartialPaths(false);
		return Nav->TestPathSync(Query);
	};
	// The street in front of the door (15 m out), then wherever the player stands: either path in means it stays.
	FNavLocation Street, Me;
	if (Nav->ProjectPointToNavigation(W(HalfX + 1500.f, -HalfY + 100.f + 200.f * DoorTile, FloorZ), Street, FVector(300.f, 300.f, 300.f)) && Walkable(Street.Location))
	{
		bReachable = true;
	}
	else if (Nav->ProjectPointToNavigation(Player->GetActorLocation() - FVector(0.f, 0.f, 90.f), Me, FVector(80.f, 80.f, 150.f)) && Walkable(Me.Location))
	{
		bReachable = true;
	}
	if (bReachable)
	{
		UnreachableChecks = 0;
		return true;
	}
	// Only failures from different places count (a player standing on a slab of rubble for a while proves nothing).
	if (FVector::Dist2D(Player->GetActorLocation(), LastFailFrom) > 800.f)
	{
		LastFailFrom = Player->GetActorLocation();
		if (++UnreachableChecks >= 6)
		{
			bAbandonPending = true;
		}
	}
	return false;
}

void AZSLootHouse::Abandon()
{
	UE_LOG(LogZS, Log, TEXT("Stash house %s: no way in from the street, removed with its %d loot actors"), *GetName(), LootActors.Num());
	for (const TWeakObjectPtr<AActor>& A : LootActors)
	{
		if (A.IsValid()) { A->Destroy(); }
	}
	LootActors.Reset();
	bBuilt = false;
	Destroy();
}

void AZSLootHouse::Populate()
{
	AGameModeBase* GM = GetWorld()->GetAuthGameMode();
	UZSRoundManagerComponent* Rounds = GM ? GM->FindComponentByClass<UZSRoundManagerComponent>() : nullptr;
	if (!Rounds)
	{
		bPopulated = true;
		return;
	}
	// Four to six standing about until they notice: one special at the heart of the back room (a Brute, an Exploder or a
	// Screamer), the rest round both rooms. Placed one a frame from Tick.
	const EZSZombieType Specials[] = { EZSZombieType::Exploder, EZSZombieType::Screamer, EZSZombieType::Brute };
	SpecialType = static_cast<int32>(Specials[FMath::RandRange(0, UE_ARRAY_COUNT(Specials) - 1)]);
	PopulateCount = FMath::RandRange(4, 6);
	PopulateIndex = 0;
	PopulateSpawned = 0;
}

void AZSLootHouse::SpawnNextLurker()
{
	AGameModeBase* GM = GetWorld()->GetAuthGameMode();
	UZSRoundManagerComponent* Rounds = GM ? GM->FindComponentByClass<UZSRoundManagerComponent>() : nullptr;
	if (Rounds && PopulateIndex < PopulateCount)
	{
		const float CrateSide = DoorTile <= 2 ? 1.f : -1.f;
		const FVector2D Spots[] = { { -HalfX * 0.6f, 0.f }, { -HalfX * 0.55f, -HalfY * 0.6f }, { -HalfX * 0.5f, HalfY * 0.55f },
			{ HalfX * 0.3f, -CrateSide * HalfY * 0.5f }, { -HalfX * 0.3f, -HalfY * 0.25f }, { HalfX * 0.55f, -CrateSide * HalfY * 0.15f } };
		const int32 i = PopulateIndex;
		const FVector At = W(Spots[i].X, Spots[i].Y, FloorZ + 95.f);
		if (AZSZombieBase* Z = Rounds->SpawnLurkerAt(At, FMath::FRandRange(0.f, 360.f), i == 0 ? SpecialType : -1))
		{
			Lurkers.Add(Z);
			++PopulateSpawned;
		}
	}
	if (!Rounds || ++PopulateIndex >= PopulateCount)
	{
		// None placed (the NavMesh round the house not built yet): try again shortly, a few times.
		PopulateCount = 0;
		bPopulated = !Rounds || PopulateSpawned > 0 || ++PopulateTries >= 8;
		UE_LOG(LogZS, Log, TEXT("Stash house %s: %d infected inside"), *GetName(), PopulateSpawned);
	}
}

void AZSLootHouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBuilt)
	{
		return;
	}
	// The bulbs flicker (the red lamp pulses slowly) while the player is near enough to see it.
	FlickerTime += DeltaSeconds;
	if (bNear && Lights.Num() == 2)
	{
		const float Bulb = 0.85f + 0.08f * FMath::Sin(FlickerTime * 9.f) + (FMath::FRand() < 0.02f ? -0.6f : 0.f);
		if (Lights[0]) { Lights[0]->SetIntensity(2.2f * FMath::Max(0.2f, Bulb)); }
		if (Lights[1]) { Lights[1]->SetIntensity(1.6f * (0.6f + 0.4f * FMath::Abs(FMath::Sin(FlickerTime * 1.6f)))); }
	}
	const APawn* Viewer = UGameplayStatics::GetPlayerPawn(this, 0);
	if (bAbandonPending && !WasRecentlyRendered(0.25f) && (!Viewer || FVector::Dist2D(Viewer->GetActorLocation(), GetActorLocation()) > 3000.f))
	{
		Abandon();
		return;
	}
	if (PopulateCount > 0)
	{
		SpawnNextLurker();
	}
	CheckTimer -= DeltaSeconds;
	if (CheckTimer > 0.f)
	{
		return;
	}
	CheckTimer = 0.5f;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const float Dist = FVector::Dist2D(Player->GetActorLocation(), GetActorLocation());
	bNear = Dist < 6000.f;
	// They're there before the player can see in: spawned once the player is within 45 m - if the player can walk in at
	// all (a house that landed on a raised slab goes, loot and all).
	// Proved reachable (or not) from 70 m, still in the haze; filled at 45 m.
	if (!bReachable && !bAbandonPending && Dist < 7000.f)
	{
		CheckReachable(Player);
	}
	if (!bPopulated && PopulateCount == 0 && bReachable && Dist < 4500.f)
	{
		Populate();
	}
	// Sound before sight: while anything is still standing in there, groans come through the walls (muffled) as the
	// player nears; stepping over the threshold, one of them screams.
	const bool bOccupied = Lurkers.ContainsByPredicate([](const TWeakObjectPtr<AZSZombieBase>& Z) { return Z.IsValid() && !Z->IsDead(); });
	if (bPopulated && bOccupied && !bVisited && Dist < 2200.f)
	{
		GroanTimer -= 0.5f;
		if (GroanTimer <= 0.f)
		{
			GroanTimer = FMath::FRandRange(3.5f, 7.f);
			if (!Muffle)
			{
				Muffle = NewObject<USoundAttenuation>(this);
				Muffle->Attenuation.bAttenuate = true;
				Muffle->Attenuation.bSpatialize = true;
				Muffle->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
				Muffle->Attenuation.AttenuationShapeExtents = FVector(300.f);
				Muffle->Attenuation.FalloffDistance = 1900.f;
				Muffle->Attenuation.bAttenuateWithLPF = true;
				Muffle->Attenuation.LPFRadiusMin = 0.f;
				Muffle->Attenuation.LPFRadiusMax = 600.f;
				Muffle->Attenuation.LPFFrequencyAtMin = 900.f;
				Muffle->Attenuation.LPFFrequencyAtMax = 600.f;
			}
			if (USoundBase* S = Groans.Num() ? Groans[FMath::RandRange(0, Groans.Num() - 1)].Get() : nullptr)
			{
				UGameplayStatics::PlaySoundAtLocation(this, S, W(-HalfX * 0.3f, 0.f, FloorZ + 130.f), 1.1f, FMath::FRandRange(0.78f, 0.92f), 0.f, Muffle);
			}
		}
	}
	if (!bVisited && IsInside(Player->GetActorLocation()))
	{
		bVisited = true;
		if (const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(Player); Char && !Char->IsFlashlightOn())
		{
			AZSHUD::Toast(Char, NSLOCTEXT("ZS", "FlashlightHint", "DARK IN HERE  -  [L / D-PAD DOWN] FLASHLIGHT"));
		}
		if (bOccupied)
		{
			if (USoundBase* S = Screams.Num() ? Screams[FMath::RandRange(0, Screams.Num() - 1)].Get() : nullptr)
			{
				UGameplayStatics::PlaySoundAtLocation(this, S, W(-HalfX * 0.5f, 0.f, FloorZ + 140.f), 1.f, 0.9f);
			}
		}
	}
}
