#include "World/ZSExfilTower.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Zombieshooter.h"

namespace
{
	// Kit measurements (import_industrial_kit.py): a wall is 2 m wide, 3 m tall, its face at +3 cm on its local +Y and
	// 25 cm deep behind it; a concrete floor tile is 2 x 2 m with its top at +3 cm; a tread plate's top is at +1 cm.
	constexpr float TowerWallBack = 25.f;
	constexpr float TowerWallDepth = 28.f;
	constexpr float TowerParapet = 100.f;
	constexpr float TowerLaneWidth = 200.f;
	const TCHAR* PostApoModels = TEXT("/Game/PostApocalypticPack/Models/");
}

AZSExfilTower::AZSExfilTower()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

FVector AZSExfilTower::W(float LocalX, float LocalY, float Z) const
{
	FVector P = GetActorTransform().TransformPosition(FVector(LocalX, LocalY, 0.f));
	P.Z = Z;
	return P;
}

FVector AZSExfilTower::RoofPoint(float LocalX, float LocalY) const
{
	return W(LocalX, LocalY, RoofZ);
}

FVector AZSExfilTower::RampFoot(int32 Side) const
{
	return W(Half + TowerLaneWidth, (Side < 0 ? -1.f : 1.f) * (Half + TowerWallDepth + TowerLaneWidth * 0.5f), RampFootZ[Side < 0 ? 0 : 1]);
}

bool AZSExfilTower::IsInHoldZone(const FVector& PawnLocation) const
{
	if (!bBuilt)
	{
		return false;
	}
	const FVector L = GetActorTransform().InverseTransformPosition(PawnLocation);
	// The roof, its parapet, and the ramps' top landings (feet within a metre of the roof).
	return FMath::Abs(L.X) <= Half + 60.f && FMath::Abs(L.Y) <= Half + TowerWallDepth + TowerLaneWidth + 20.f && PawnLocation.Z >= RoofZ - 10.f;
}

float AZSExfilTower::GroundAt(float LocalX, float LocalY) const
{
	const FVector P = W(LocalX, LocalY, GetActorLocation().Z);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSTowerGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 1500.f), P - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return GetActorLocation().Z;
}

bool AZSExfilTower::SiteIsClear(UWorld* World, const FVector& Location, float Yaw, float& OutGroundZ)
{
	const FTransform T(FRotator(0.f, Yaw, 0.f), Location);
	float Lo = TNumericLimits<float>::Max(), Hi = -TNumericLimits<float>::Max();
	const float Ext = Half + TowerWallDepth + TowerLaneWidth;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSTowerSite), false);
	for (float X : { -Half, 0.f, Half + TowerLaneWidth })
	{
		for (float Y : { -Ext, 0.f, Ext })
		{
			const FVector P = T.TransformPosition(FVector(X, Y, 0.f));
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 1500.f), P - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
			{
				return false;
			}
			Lo = FMath::Min(Lo, Hit.ImpactPoint.Z);
			Hi = FMath::Max(Hi, Hit.ImpactPoint.Z);
		}
	}
	if (Hi - Lo > 150.f)
	{
		return false;   // a slope, a ditch, or something standing there
	}
	OutGroundZ = Lo;
	// Nothing in the way between knee and roof height (a wreck, a wall, a lamp post).
	const FVector Box(Half + TowerLaneWidth * 0.5f + 60.f, Ext + 60.f, 280.f);
	const FVector Centre = T.TransformPosition(FVector(TowerLaneWidth * 0.5f, 0.f, 0.f)) + FVector(0.f, 0.f, Hi - Location.Z + 340.f);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	return !World->OverlapAnyTestByObjectType(FVector(Centre.X, Centre.Y, Hi + 340.f), FRotator(0.f, Yaw, 0.f).Quaternion(), Objects, FCollisionShape::MakeBox(Box), Params);
}

void AZSExfilTower::Add(const FString& Piece, const FVector& WorldPos, const FRotator& Rot, const FVector& Scale, bool bShadow, bool bCollide)
{
	TObjectPtr<UInstancedStaticMeshComponent>* Found = Meshes.Find(Piece);
	UInstancedStaticMeshComponent* C = Found ? Found->Get() : nullptr;
	if (!C)
	{
		const FString Path = Piece.StartsWith(TEXT("/")) ? Piece : FString::Printf(TEXT("/Game/IndustrialKit/%s/StaticMeshes/%s_LOD0.%s_LOD0"), *Piece, *Piece, *Piece);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			UE_LOG(LogZS, Warning, TEXT("Exfil tower: no mesh %s"), *Path);
			Meshes.Add(Piece, nullptr);
			return;
		}
		C = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		C->SetupAttachment(RootComponent);
		C->SetMobility(EComponentMobility::Movable);   // built at runtime (see AZSKitInstances)
		C->SetStaticMesh(Mesh);
		C->SetCastShadow(bShadow);
		// The kit's rusty-orange stud material reads as junk across a whole floor: worn steel instead.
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

bool AZSExfilTower::PlaceRuin(const FString& Path, float LocalX, float LocalY, float YawOffset)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return false;
	}
	const FBox B = Mesh->GetBoundingBox();
	const float Yaw = GetActorRotation().Yaw + YawOffset;
	const FTransform T(FRotator(0.f, Yaw, 0.f), W(LocalX, LocalY, GetActorLocation().Z));
	// Flat enough under its corners, and nothing standing there already (the city's own buildings, wrecks).
	float Lo = TNumericLimits<float>::Max(), Hi = -TNumericLimits<float>::Max();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSRuinSite), false, this);
	for (const FVector2D& C : { FVector2D(B.Min.X, B.Min.Y), FVector2D(B.Max.X, B.Min.Y), FVector2D(B.Min.X, B.Max.Y), FVector2D(B.Max.X, B.Max.Y), FVector2D(B.GetCenter()) })
	{
		const FVector P = T.TransformPosition(FVector(C.X, C.Y, 0.f));
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 1500.f), P - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
		{
			return false;
		}
		Lo = FMath::Min(Lo, Hit.ImpactPoint.Z);
		Hi = FMath::Max(Hi, Hit.ImpactPoint.Z);
	}
	if (Hi - Lo > 120.f)
	{
		return false;
	}
	const FVector Ext(B.GetExtent().X + 40.f, B.GetExtent().Y + 40.f, 160.f);
	const FVector Centre = T.TransformPosition(FVector(B.GetCenter().X, B.GetCenter().Y, 0.f));
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (GetWorld()->OverlapAnyTestByObjectType(FVector(Centre.X, Centre.Y, Hi + 230.f), T.GetRotation(), Objects, FCollisionShape::MakeBox(Ext), Params))
	{
		return false;
	}
	Add(Path, FVector(T.GetLocation().X, T.GetLocation().Y, Lo - 15.f), FRotator(0.f, Yaw, 0.f), FVector::OneVector);
	return true;
}

void AZSExfilTower::BuildSurroundings()
{
	// Not in the middle of nowhere: the ruins of a checkpoint round it - burnt-out huts and sheds to the sides and
	// behind (the city side stays open: that's where they come from), wrecks, barriers and dead lamp posts.
	struct FRuin { const TCHAR* Mesh; float X, Y, Yaw; };
	const FRuin Ruins[] = {
		{ TEXT("Buildings/SM_building3.SM_building3"), -2300.f, -1000.f, 90.f },
		{ TEXT("Buildings/SM_slum1.SM_slum1"), -2000.f, 1500.f, 180.f },
		{ TEXT("Buildings/SM_building4.SM_building4"), 300.f, -2300.f, 0.f },
		{ TEXT("Buildings/SM_slum2.SM_slum2"), 200.f, 2350.f, 180.f },
		{ TEXT("Buildings/SM_slum1.SM_slum1"), -900.f, -2500.f, -90.f },
		{ TEXT("Buildings/SM_slum3.SM_slum3"), -1000.f, 2600.f, 90.f },
		{ TEXT("Cars/SM_destroyed-car1.SM_destroyed-car1"), 1750.f, -1450.f, 35.f },
		{ TEXT("Cars/SM_destroyed-car3.SM_destroyed-car3"), 1500.f, 1700.f, -60.f },
		{ TEXT("Cars/SM_destroyed-car1.SM_destroyed-car1"), -1500.f, -200.f, 100.f },
		{ TEXT("GatesWallsBarriers/SM_concrete-barrier1.SM_concrete-barrier1"), 1500.f, -250.f, 80.f },
		{ TEXT("GatesWallsBarriers/SM_concrete-barrier2.SM_concrete-barrier2"), 1450.f, 300.f, 105.f },
		{ TEXT("GatesWallsBarriers/SM_concrete-barrier3.SM_concrete-barrier3"), 1100.f, -1300.f, 20.f },
		{ TEXT("GatesWallsBarriers/SM_concrete-barrier1.SM_concrete-barrier1"), 1050.f, 1350.f, -25.f },
		{ TEXT("GatesWallsBarriers/SM_concrete-wall1.SM_concrete-wall1"), -1250.f, -1250.f, 45.f },
		{ TEXT("GatesWallsBarriers/SM_concrete-wall1.SM_concrete-wall1"), -1250.f, 1250.f, -45.f },
		{ TEXT("Props/SM_lamp-post.SM_lamp-post"), 1100.f, -900.f, 180.f },
		{ TEXT("Props/SM_lamp-post.SM_lamp-post"), 1100.f, 900.f, 0.f },
		{ TEXT("Props/SM_barrels.SM_barrels"), -1100.f, 0.f, 0.f },
		{ TEXT("Props/SM_tire_pile.SM_tire_pile"), 900.f, -1500.f, 30.f },
	};
	int32 Placed = 0;
	for (const FRuin& R : Ruins)
	{
		Placed += PlaceRuin(FString(PostApoModels) + R.Mesh, R.X, R.Y, R.Yaw) ? 1 : 0;
	}
	UE_LOG(LogZS, Log, TEXT("Exfil tower: %d of %d surrounding pieces placed"), Placed, (int32)UE_ARRAY_COUNT(Ruins));
}

bool AZSExfilTower::Build()
{
	if (bBuilt)
	{
		return true;
	}
	if (!LoadObject<UStaticMesh>(nullptr, TEXT("/Game/IndustrialKit/SM_Wall_Concrete_2x3/StaticMeshes/SM_Wall_Concrete_2x3_LOD0.SM_Wall_Concrete_2x3_LOD0"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UE_LOG(LogZS, Warning, TEXT("Exfil tower: the industrial kit isn't in the project; no tower"));
		return false;
	}
	const float Yaw = GetActorRotation().Yaw;
	float Lo = TNumericLimits<float>::Max(), Hi = -TNumericLimits<float>::Max();
	for (float X : { -Half, 0.f, Half })
	{
		for (float Y : { -Half, 0.f, Half })
		{
			const float G = GroundAt(X, Y);
			Lo = FMath::Min(Lo, G);
			Hi = FMath::Max(Hi, G);
		}
	}
	BaseZ = Lo - 60.f;          // the walls go into the ground a little (no gaps on uneven ground)
	RoofZ = Hi + 620.f;
	const float WallScale = (RoofZ - BaseZ) / 600.f;   // two rows of 3 m walls, stretched to fit

	// The four walls: 6 x 2 m pieces a side, two rows, looking out. A pipe run here and there on the lower row.
	struct FSide { float NormalYaw; FVector2D N; FVector2D T; };
	const FSide Sides[4] = { { 0.f, { 1, 0 }, { 0, 1 } }, { 180.f, { -1, 0 }, { 0, 1 } }, { 90.f, { 0, 1 }, { 1, 0 } }, { -90.f, { 0, -1 }, { 1, 0 } } };
	for (int32 S = 0; S < 4; ++S)
	{
		const FSide& Sd = Sides[S];
		for (int32 i = 0; i < 6; ++i)
		{
			const float Along = -Half + 100.f + 200.f * i;
			const FVector2D P = Sd.N * (Half + TowerWallBack) + Sd.T * Along;
			const FRotator R(0.f, Yaw + Sd.NormalYaw - 90.f, 0.f);
			for (int32 Row = 0; Row < 2; ++Row)
			{
				const bool bPipes = Row == 0 && (i == 1 || i == 4) && S < 2;
				Add(bPipes ? TEXT("SM_Wall_Pipes_2x3") : TEXT("SM_Wall_Concrete_2x3"), W(P.X, P.Y, BaseZ + Row * 300.f * WallScale), R, FVector(1.f, 1.f, WallScale));
			}
			// The parapet: a face each side and a concrete cap on top. Open where the ramps arrive (the back tile of
			// the left and right walls).
			const bool bGap = S >= 2 && i == 0;
			if (!bGap)
			{
				Add(TEXT("SM_Wall_Concrete_2x3"), W(P.X, P.Y, RoofZ), R, FVector(1.f, 1.f, TowerParapet / 300.f));
				const FVector2D In = Sd.N * (Half - TowerWallBack) + Sd.T * Along;
				Add(TEXT("SM_Wall_Concrete_2x3"), W(In.X, In.Y, RoofZ), FRotator(0.f, R.Yaw + 180.f, 0.f), FVector(1.f, 1.f, TowerParapet / 300.f));
				const FVector2D Cap = Sd.N * Half + Sd.T * Along;
				Add(TEXT("SM_Floor_Concrete_2x2"), W(Cap.X, Cap.Y, RoofZ + TowerParapet - 3.f), FRotator(0.f, Yaw + Sd.NormalYaw, 0.f), FVector(TowerWallDepth * 2.f / 200.f + 0.04f, 1.f, 1.f), true);
			}
		}
		// Corner pillars (hide the wall seams), stacked to the roof.
	}
	for (int32 Cx = -1; Cx <= 1; Cx += 2)
	{
		for (int32 Cy = -1; Cy <= 1; Cy += 2)
		{
			const int32 N = FMath::CeilToInt((RoofZ + TowerParapet - BaseZ) / 300.f);
			const float H = (RoofZ + TowerParapet - BaseZ) / N;
			for (int32 k = 0; k < N; ++k)
			{
				Add(TEXT("SM_Pillar_Concrete_3m"), W(Cx * (Half + 14.f), Cy * (Half + 14.f), BaseZ + k * H), FRotator(0.f, Yaw, 0.f), FVector(1.f, 1.f, H / 300.f));
			}
		}
	}
	// The roof: 6 x 6 tiles, a drain or a tread-plate hatch here and there.
	for (int32 ix = 0; ix < 6; ++ix)
	{
		for (int32 iy = 0; iy < 6; ++iy)
		{
			const int32 h = (ix * 7 + iy * 13) % 11;
			const TCHAR* Tile = h == 3 ? TEXT("SM_Floor_Drain_2x2") : TEXT("SM_Floor_Concrete_2x2");
			Add(Tile, W(-Half + 100.f + 200.f * ix, -Half + 100.f + 200.f * iy, RoofZ - 3.f), FRotator(0.f, Yaw, 0.f), FVector::OneVector, false);
		}
	}

	// The ramps: a steel lane up each side wall, from the front corner (toward the city) to a landing at the back,
	// on concrete posts, with a rail on the open side.
	for (int32 SideIdx = 0; SideIdx < 2; ++SideIdx)
	{
		const float S = SideIdx == 0 ? -1.f : 1.f;
		const float LaneY = S * (Half + TowerWallDepth + TowerLaneWidth * 0.5f);
		const float OuterY = S * (Half + TowerWallDepth + TowerLaneWidth - 10.f);
		const float FootX = Half + TowerLaneWidth;
		const float TopX = -Half + TowerLaneWidth;
		const float Foot = GroundAt(FootX, LaneY);
		RampFootZ[SideIdx] = Foot;
		const float Rise = RoofZ - Foot;
		const float Run = FootX - TopX;
		const float Angle = FMath::Atan2(Rise, Run);
		const float Pitch = -FMath::RadiansToDegrees(Angle);
		const int32 Tiles = FMath::RoundToInt(Run / 200.f);
		auto SurfaceZ = [&](float X) { return Foot + Rise * (FootX - X) / Run; };
		for (int32 k = 0; k < Tiles; ++k)
		{
			const float X = FootX - 200.f * (k + 0.5f);
			Add(TEXT("SM_Floor_TreadPlate_2x2"), W(X, LaneY, SurfaceZ(X) - 1.f), FRotator(Pitch, Yaw, 0.f), FVector(1.f / FMath::Cos(Angle) + 0.01f, 1.f, 1.f));
		}
		// The landing beside the parapet gap, level with the roof.
		Add(TEXT("SM_Floor_TreadPlate_2x2"), W(-Half + 100.f, LaneY, RoofZ - 1.f), FRotator(0.f, Yaw, 0.f), FVector::OneVector);
		// Posts under the open edge.
		for (float X : { FootX - 400.f, FootX - 800.f, TopX, -Half + 40.f })
		{
			const float G = GroundAt(X, OuterY - S * 30.f);
			const float Top = (X <= TopX ? RoofZ : SurfaceZ(X)) - 10.f;
			if (Top - G > 80.f)
			{
				Add(TEXT("SM_Pillar_Concrete_3m"), W(X, OuterY - S * 30.f, G - 20.f), FRotator(0.f, Yaw, 0.f), FVector(0.6f, 0.6f, (Top - G + 20.f) / 300.f));
			}
		}
		// The rail: steel posts every 2 m and a beam along their tops (it follows the slope, then runs level along
		// the landing).
		const FString Bar = FString(PostApoModels) + TEXT("Other/SM_metal-bar1.SM_metal-bar1");
		const FString Beam = FString(PostApoModels) + TEXT("Other/SM_steel-beam1.SM_steel-beam1");
		for (int32 k = 0; k <= Tiles; ++k)
		{
			const float X = FootX - 200.f * k;
			Add(Bar, W(X, OuterY, SurfaceZ(X)), FRotator(0.f, Yaw, 0.f), FVector(1.f, 1.f, 1.05f * 100.f / 300.f));
		}
		Add(Bar, W(-Half, OuterY, RoofZ), FRotator(0.f, Yaw, 0.f), FVector(1.f, 1.f, 105.f / 300.f));
		const FQuat Slope = FRotator(0.f, Yaw, 0.f).Quaternion() * FRotator(Pitch, 0.f, 0.f).Quaternion() * FRotator(0.f, 90.f, 0.f).Quaternion();
		const float SlopeLen = Run / FMath::Cos(Angle);
		const float MidX = (FootX + TopX) * 0.5f;
		Add(Beam, W(MidX, OuterY, SurfaceZ(MidX) + 102.f), Slope.Rotator(), FVector(1.f, SlopeLen / 307.f, 1.f));
		Add(Beam, W(-Half + 100.f, OuterY, RoofZ + 102.f), FRotator(0.f, Yaw + 90.f, 0.f), FVector(1.f, 200.f / 307.f, 1.f));
	}

	// Cover on the roof: concrete barriers at the front corners (looking over the city) and two short walls in front
	// of the ramp tops (the choke points).
	const FString Barrier = FString(PostApoModels) + TEXT("GatesWallsBarriers/SM_concrete-barrier1.SM_concrete-barrier1");
	const FString Barrier2 = FString(PostApoModels) + TEXT("GatesWallsBarriers/SM_concrete-barrier3.SM_concrete-barrier3");
	Add(Barrier, RoofPoint(Half - 170.f, -(Half - 170.f)), FRotator(0.f, Yaw + 45.f, 0.f), FVector::OneVector);
	Add(Barrier, RoofPoint(Half - 170.f, Half - 170.f), FRotator(0.f, Yaw - 45.f, 0.f), FVector::OneVector);
	Add(Barrier2, RoofPoint(-230.f, -(Half - 210.f)), FRotator(0.f, Yaw, 0.f), FVector::OneVector);
	Add(Barrier2, RoofPoint(-230.f, Half - 210.f), FRotator(0.f, Yaw, 0.f), FVector::OneVector);
	const FString Barrel = FString(PostApoModels) + TEXT("Props/SM_barrel1.SM_barrel1");
	Add(Barrel, RoofPoint(-Half + 75.f, -250.f), FRotator(0.f, Yaw + 20.f, 0.f), FVector::OneVector);
	Add(Barrel, RoofPoint(-Half + 80.f, -160.f), FRotator(0.f, Yaw - 40.f, 0.f), FVector::OneVector);
	Add(FString(PostApoModels) + TEXT("Props/SM_tire_pile.SM_tire_pile"), RoofPoint(-Half + 85.f, 240.f), FRotator(0.f, Yaw + 90.f, 0.f), FVector::OneVector);
	// A dead floodlight mast at the back corner (the skyline marker you find the LZ by).
	Add(FString(PostApoModels) + TEXT("Props/SM_light-post.SM_light-post"), RoofPoint(Half - 90.f, -(Half - 90.f)), FRotator(0.f, Yaw - 45.f, 0.f), FVector(1.2f, 1.2f, 1.6f));

	bBuilt = true;
	BuildSurroundings();
	int32 Instances = 0;
	for (const TPair<FString, TObjectPtr<UInstancedStaticMeshComponent>>& M : Meshes)
	{
		Instances += M.Value ? M.Value->GetInstanceCount() : 0;
	}
	UE_LOG(LogZS, Log, TEXT("Exfil tower at %s yaw %.0f: roof %.0f (ground %.0f..%.0f), %d pieces in %d meshes"),
		*GetActorLocation().ToCompactString(), Yaw, RoofZ, Lo, Hi, Instances, Meshes.Num());
	return true;
}
