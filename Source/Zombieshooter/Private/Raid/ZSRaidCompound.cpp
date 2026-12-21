#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Zombieshooter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarRaidDressing(TEXT("zs.Raid.Dressing"), 1,
	TEXT("Raid: 1 = the buildings get their trim (lintels, sills, window bars, shutters, awnings, air conditioners, lamps, meter boxes), the power line and the washing line; 0 = bare boxes. Read when the compound is built."));
static TAutoConsoleVariable<float> CVarRaidLampLevel(TEXT("zs.Raid.LampLevel"), 0.4f,
	TEXT("Raid: the compound's lamps, against their first brightness (1 burnt out the wall round each one). Read when the compound is built."));
static TAutoConsoleVariable<float> CVarRaidLampHaze(TEXT("zs.Raid.LampHaze"), 1.2f,
	TEXT("Raid: how much the compound's lamps light the haze around them (with zs.Raid.VolumetricFog 1; 1 = the engine's own, 0 = none). Read when the compound is built."));
static TAutoConsoleVariable<float> CVarRaidScatter(TEXT("zs.Raid.Scatter"), 1.f,
	TEXT("Raid: how much lies about the desert - stones, rocks you can take cover behind, dead branches, a few dry poplars by the village (FC_CS_Nature). 0 = bare sand, 2 = twice as much. Read when the compound is built."));
static TAutoConsoleVariable<int32> CVarRaidVillageLife(TEXT("zs.Raid.VillageLife"), 1,
	TEXT("Raid: cooking smoke rising off two of the village's roofs and insects round its fire (the owner's EasyAtmos pack). 0 = none. Read when the compound is built."));
static TAutoConsoleVariable<int32> CVarRaidDust(TEXT("zs.Raid.Dust"), 1,
	TEXT("Raid: dust hanging in the air in the main house's rooms, the outbuildings and over the yard (the owner's EasyAtmos pack), catching the lamp light. 0 = none. Read when the compound is built."));
static TAutoConsoleVariable<float> CVarRaidDustRate(TEXT("zs.Raid.DustRate"), 160.f,   // (280 still read as sparks drifting through the rooms like rain)
	TEXT("Raid: motes a second in each hanging-dust volume (the pack's own 1000 read as gold glitter in the lamplight). Read when the compound is built."));
static TAutoConsoleVariable<int32> CVarRaidPackDump(TEXT("zs.Raid.PackDump"), 0,
	TEXT("Dev: log every setting of the pack actors (EasyAtmos) the compound spawns."));
static TAutoConsoleVariable<int32> CVarRaidFurnish(TEXT("zs.Raid.Furnish"), 1,
	TEXT("Raid: 1 = the main house and the outbuildings are furnished (rugs, mattresses, a low table, ammunition crates, racks, the Broker's desk and files); 0 = empty rooms. Read when the compound is built."));
static TAutoConsoleVariable<float> CVarRaidPoleArm(TEXT("zs.Raid.PoleArm"), 0.93f,
	TEXT("Raid: height of a power pole's cross-arm, as a share of the pole's height (where the wires hang from). Read when the compound is built."));
static TAutoConsoleVariable<float> CVarRaidCampfire(TEXT("zs.Raid.Campfire"), 0.6f,
	TEXT("Raid: size of the village's fire (the pack's own is a bonfire, which bloomed white at dusk). Read when the compound is built."));

namespace
{
	// ---- The main house (the Broker's), in one place so the walls, the stair and the posts agree ----
	const float HouseX0 = 1050.f, HouseX1 = 2750.f, HouseY0 = -150.f, HouseY1 = 1150.f;
	const float HouseMidX = 1900.f;          // south of this: roof terrace; north: the upper room
	const float GroundH = 330.f;             // ground-floor ceiling
	const float UpperZ = 355.f;              // terrace / upper floor level
	const float UpperH = 290.f;
	const float TowerZ = 440.f;              // a watchtower's deck

	UInstancedStaticMeshComponent* MakeBoxes(AActor* Owner, const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* C = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetMobility(EComponentMobility::Static);
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionObjectType(ECC_WorldStatic);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		C->SetCanEverAffectNavigation(true);
		C->SetCastShadow(true);
		return C;
	}
}

AZSRaidCompound::AZSRaidCompound()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);
	Mud = MakeBoxes(this, TEXT("Mud"));
	Mud->SetupAttachment(Root);
	Pale = MakeBoxes(this, TEXT("Pale"));
	Pale->SetupAttachment(Root);
	Dark = MakeBoxes(this, TEXT("Dark"));
	Dark->SetupAttachment(Root);
	Grime = MakeBoxes(this, TEXT("Grime"));
	Grime->SetupAttachment(Root);
	ClothA = MakeBoxes(this, TEXT("ClothA"));
	ClothB = MakeBoxes(this, TEXT("ClothB"));
	ClothC = MakeBoxes(this, TEXT("ClothC"));
	for (UInstancedStaticMeshComponent* C : { ClothA.Get(), ClothB.Get(), ClothC.Get() })
	{
		C->SetupAttachment(Root);
		C->SetCanEverAffectNavigation(false);
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);   // (washing and awnings: rounds stop, people duck through)
	}
	Cable = MakeBoxes(this, TEXT("Cable"));
	Cable->SetupAttachment(Root);
	Wash = MakeBoxes(this, TEXT("Wash"));
	Wash->SetupAttachment(Root);
	Wash->SetCanEverAffectNavigation(false);
	Band = MakeBoxes(this, TEXT("Band"));
	Band->SetupAttachment(Root);
	Band->SetCanEverAffectNavigation(false);
	Cable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cable->SetCanEverAffectNavigation(false);
	Cable->SetCastShadow(false);
}

// ---- Primitives -------------------------------------------------------------------------------------------------

void AZSRaidCompound::Box(UInstancedStaticMeshComponent* Into, const FVector& Min, const FVector& Max)
{
	const FVector Size = Max - Min;
	if (Size.X < 0.5f || Size.Y < 0.5f || Size.Z < 0.5f)
	{
		return;
	}
	Into->AddInstance(FTransform(FQuat::Identity, (Min + Max) * 0.5f, Size / 100.f), true);
}

void AZSRaidCompound::BoxTurned(UInstancedStaticMeshComponent* Into, const FVector& Centre, const FVector& Size, const FRotator& Rot)
{
	Into->AddInstance(FTransform(Rot.Quaternion(), Centre, Size / 100.f), true);
}

void AZSRaidCompound::Wall(UInstancedStaticMeshComponent* Into, const FVector2D& A, const FVector2D& B, float Z0, float Z1, float Thick, TArrayView<const FZSRaidGap> Gaps)
{
	const bool bAlongX = FMath::Abs(B.X - A.X) >= FMath::Abs(B.Y - A.Y);
	const float Len = bAlongX ? FMath::Abs(B.X - A.X) : FMath::Abs(B.Y - A.Y);
	const float Sign = bAlongX ? FMath::Sign(B.X - A.X) : FMath::Sign(B.Y - A.Y);
	const float Half = Thick * 0.5f;
	auto Span = [&](float S0, float S1, float Za, float Zb)
	{
		if (S1 - S0 < 1.f || Zb - Za < 1.f)
		{
			return;
		}
		FVector Min, Max;
		if (bAlongX)
		{
			const float X0 = A.X + Sign * S0, X1 = A.X + Sign * S1;
			Min = FVector(FMath::Min(X0, X1), A.Y - Half, Za);
			Max = FVector(FMath::Max(X0, X1), A.Y + Half, Zb);
		}
		else
		{
			const float Y0 = A.Y + Sign * S0, Y1 = A.Y + Sign * S1;
			Min = FVector(A.X - Half, FMath::Min(Y0, Y1), Za);
			Max = FVector(A.X + Half, FMath::Max(Y0, Y1), Zb);
		}
		Box(Into, Min, Max);
	};
	TArray<FZSRaidGap> Sorted(Gaps.GetData(), Gaps.Num());
	Sorted.Sort([](const FZSRaidGap& L, const FZSRaidGap& R) { return L.From < R.From; });
	float Cursor = 0.f;
	for (const FZSRaidGap& G : Sorted)
	{
		const float From = FMath::Clamp(G.From, Cursor, Len), To = FMath::Clamp(G.To, From, Len);
		Span(Cursor, From, Z0, Z1);
		Span(From, To, Z0, FMath::Min(Z0 + G.Sill, Z1));   // (a low band - the plinth - stays low under a window)
		Span(From, To, Z0 + G.Head, Z1);
		Cursor = To;
	}
	Span(Cursor, Len, Z0, Z1);
}

void AZSRaidCompound::Building(const FVector2D& Centre, float SizeX, float SizeY, float Z0, float Height, TArrayView<const FZSRaidOpening> Openings, bool bParapet)
{
	const float T = 40.f;
	const float X0 = Centre.X - SizeX * 0.5f, X1 = Centre.X + SizeX * 0.5f, Y0 = Centre.Y - SizeY * 0.5f, Y1 = Centre.Y + SizeY * 0.5f;
	TArray<FZSRaidGap> Gaps[4];
	for (const FZSRaidOpening& O : Openings)
	{
		const float Len = O.Side < 2 ? SizeY : SizeX;
		FZSRaidGap G;
		G.From = Len * 0.5f + O.At - O.Width * 0.5f;
		G.To = G.From + O.Width;
		G.Sill = O.Sill;
		G.Head = O.Head;
		Gaps[FMath::Clamp(O.Side, 0, 3)].Add(G);
	}
	// (Outer faces on the footprint. South and north walls run west to east, west and east walls south to north.)
	Wall(Mud, FVector2D(X0 + T * 0.5f, Y0), FVector2D(X0 + T * 0.5f, Y1), Z0, Z0 + Height, T, Gaps[0]);
	Wall(Mud, FVector2D(X1 - T * 0.5f, Y0), FVector2D(X1 - T * 0.5f, Y1), Z0, Z0 + Height, T, Gaps[1]);
	Wall(Mud, FVector2D(X0, Y0 + T * 0.5f), FVector2D(X1, Y0 + T * 0.5f), Z0, Z0 + Height, T, Gaps[2]);
	Wall(Mud, FVector2D(X0, Y1 - T * 0.5f), FVector2D(X1, Y1 - T * 0.5f), Z0, Z0 + Height, T, Gaps[3]);
	// The foot of every wall a hand proud of it and darker: the mud splashed up off the ground.
	Wall(Grime, FVector2D(X0 + T * 0.5f, Y0), FVector2D(X0 + T * 0.5f, Y1), Z0 - 15.f, Z0 + 42.f, T + 10.f, Gaps[0]);
	Wall(Grime, FVector2D(X1 - T * 0.5f, Y0), FVector2D(X1 - T * 0.5f, Y1), Z0 - 15.f, Z0 + 42.f, T + 10.f, Gaps[1]);
	Wall(Grime, FVector2D(X0, Y0 + T * 0.5f), FVector2D(X1, Y0 + T * 0.5f), Z0 - 15.f, Z0 + 42.f, T + 10.f, Gaps[2]);
	Wall(Grime, FVector2D(X0, Y1 - T * 0.5f), FVector2D(X1, Y1 - T * 0.5f), Z0 - 15.f, Z0 + 42.f, T + 10.f, Gaps[3]);
	DressBuilding(Centre, SizeX, SizeY, Z0, Height, Openings);
	// The roof, and the ends of its poles poking out under it.
	const float RoofZ = Z0 + Height;
	Box(Mud, FVector(X0 - 8.f, Y0 - 8.f, RoofZ), FVector(X1 + 8.f, Y1 + 8.f, RoofZ + 25.f));
	for (float Y = Y0 + 90.f; Y < Y1 - 40.f; Y += 170.f)
	{
		Box(Dark, FVector(X0 - 30.f, Y - 7.f, RoofZ - 34.f), FVector(X0 + 4.f, Y + 7.f, RoofZ - 20.f));
		Box(Dark, FVector(X1 - 4.f, Y - 7.f, RoofZ - 34.f), FVector(X1 + 30.f, Y + 7.f, RoofZ - 20.f));
	}
	if (bParapet)
	{
		const float P0 = RoofZ + 25.f, P1 = RoofZ + 25.f + 75.f, PT = 25.f;
		Wall(Mud, FVector2D(X0 + PT * 0.5f, Y0), FVector2D(X0 + PT * 0.5f, Y1), P0, P1, PT);
		Wall(Mud, FVector2D(X1 - PT * 0.5f, Y0), FVector2D(X1 - PT * 0.5f, Y1), P0, P1, PT);
		Wall(Mud, FVector2D(X0, Y0 + PT * 0.5f), FVector2D(X1, Y0 + PT * 0.5f), P0, P1, PT);
		Wall(Mud, FVector2D(X0, Y1 - PT * 0.5f), FVector2D(X1, Y1 - PT * 0.5f), P0, P1, PT);
	}
}

void AZSRaidCompound::Tower(const FVector2D& C)
{
	const float Deck = TowerZ - 20.f;
	// Four legs up to a roof, a deck, a plank wall round it, a ladder up one side.
	for (int32 i = 0; i < 4; ++i)
	{
		const float SX = (i & 1) ? 1.f : -1.f, SY = (i & 2) ? 1.f : -1.f;
		Box(Dark, FVector(C.X + SX * 140.f - 11.f, C.Y + SY * 140.f - 11.f, 0.f), FVector(C.X + SX * 140.f + 11.f, C.Y + SY * 140.f + 11.f, TowerZ + 230.f));
	}
	Box(Dark, FVector(C.X - 170.f, C.Y - 170.f, Deck), FVector(C.X + 170.f, C.Y + 170.f, TowerZ));
	Wall(Dark, FVector2D(C.X - 165.f, C.Y - 170.f), FVector2D(C.X - 165.f, C.Y + 170.f), TowerZ, TowerZ + 100.f, 8.f);
	Wall(Dark, FVector2D(C.X + 165.f, C.Y - 170.f), FVector2D(C.X + 165.f, C.Y + 170.f), TowerZ, TowerZ + 100.f, 8.f);
	Wall(Dark, FVector2D(C.X - 170.f, C.Y - 165.f), FVector2D(C.X + 170.f, C.Y - 165.f), TowerZ, TowerZ + 100.f, 8.f);
	Wall(Dark, FVector2D(C.X - 170.f, C.Y + 165.f), FVector2D(C.X + 170.f, C.Y + 165.f), TowerZ, TowerZ + 100.f, 8.f);
	Box(Dark, FVector(C.X - 200.f, C.Y - 200.f, TowerZ + 230.f), FVector(C.X + 200.f, C.Y + 200.f, TowerZ + 242.f));
	for (float Z = 35.f; Z < Deck; Z += 38.f)
	{
		Box(Dark, FVector(C.X - 30.f, C.Y + 176.f, Z), FVector(C.X + 30.f, C.Y + 182.f, Z + 5.f));
	}
	Box(Dark, FVector(C.X - 34.f, C.Y + 175.f, 0.f), FVector(C.X - 28.f, C.Y + 183.f, TowerZ + 60.f));
	Box(Dark, FVector(C.X + 28.f, C.Y + 175.f, 0.f), FVector(C.X + 34.f, C.Y + 183.f, TowerZ + 60.f));
}

void AZSRaidCompound::Prop(const TCHAR* MeshPath, const FVector2D& Where, float Yaw, float Scale, float Lift)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return;   // that pack is not on this PC
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Static);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	C->SetCollisionObjectType(ECC_WorldStatic);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	// Sat on the ground by the bottom of its bounds, wherever the pack put its pivot.
	const FBoxSphereBounds B = Mesh->GetBounds();
	const float Ground = AZSRaidTerrain::HeightAt(Where.X, Where.Y);
	C->SetWorldTransform(FTransform(FRotator(0.f, Yaw, 0.f), FVector(Where.X, Where.Y, Ground - (B.Origin.Z - B.BoxExtent.Z) * Scale + Lift), FVector(Scale)));
	C->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
	C->RegisterComponent();
}

FVector AZSRaidCompound::PropAt(const TCHAR* MeshPath, const FVector& Where, float Yaw, float Scale, bool bCollide)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return FVector::ZeroVector;   // that pack is not on this PC
	}
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Static);
	C->SetStaticMesh(Mesh);
	if (bCollide)
	{
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionObjectType(ECC_WorldStatic);
		C->SetCollisionResponseToAllChannels(ECR_Block);
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
	}
	// The middle of its bounds' bottom on Where, wherever the pack put its pivot.
	const FBoxSphereBounds B = Mesh->GetBounds();
	const FRotator R(0.f, Yaw, 0.f);
	const FVector Off = R.RotateVector(FVector(B.Origin.X, B.Origin.Y, B.Origin.Z - B.BoxExtent.Z) * Scale);
	C->SetWorldTransform(FTransform(R, Where - Off, FVector(Scale)));
	C->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
	C->RegisterComponent();
	return B.BoxExtent * 2.f * Scale;
}

void AZSRaidCompound::WallProp(const TCHAR* MeshPath, const FVector2D& Centre, float SizeX, float SizeY, int32 Side, float At, float Z, float Scale)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return;
	}
	// (The pack's wall pieces are thin in their own Y and face -Y: that side is turned out, away from the wall.)
	const FVector2D N = Side == 0 ? FVector2D(-1.f, 0.f) : (Side == 1 ? FVector2D(1.f, 0.f) : (Side == 2 ? FVector2D(0.f, -1.f) : FVector2D(0.f, 1.f)));
	const float Yaw = Side == 0 ? -90.f : (Side == 1 ? 90.f : (Side == 2 ? 0.f : 180.f));
	const FVector2D Along = Side < 2 ? FVector2D(0.f, 1.f) : FVector2D(1.f, 0.f);
	const FVector2D Face = Centre + N * (Side < 2 ? SizeX * 0.5f : SizeY * 0.5f);
	const FVector2D P = Face + N * (Mesh->GetBounds().BoxExtent.Y * Scale + 1.f) + Along * At;
	PropAt(MeshPath, FVector(P, Z), Yaw, Scale, false);
}

void AZSRaidCompound::Sag(UInstancedStaticMeshComponent* Into, const FVector& A, const FVector& B, float Drop, float Thick)
{
	const int32 N = 8;
	FVector Prev = A;
	for (int32 i = 1; i <= N; ++i)
	{
		const float T = float(i) / N;
		const FVector P = FMath::Lerp(A, B, T) - FVector(0.f, 0.f, Drop * 4.f * T * (1.f - T));
		const FVector D = P - Prev;
		const float L = D.Size();
		if (L > 1.f)
		{
			BoxTurned(Into, (P + Prev) * 0.5f, FVector(L + 1.f, Thick, Thick), D.Rotation());
		}
		Prev = P;
	}
}

void AZSRaidCompound::PowerPole(const FVector2D& Where, float Yaw)
{
	const float Base = AZSRaidTerrain::HeightAt(Where.X, Where.Y) - 30.f;
	const FVector Size = PropAt(TEXT("/Game/PostApocalypticPack/Models/Props/SM_eletrical-post1.SM_eletrical-post1"), FVector(Where, Base), Yaw);
	if (Size.IsNearlyZero())
	{
		return;
	}
	// Three wires off the cross-arm, which runs along the pack's own Y near the top: across the line.
	const FRotator R(0.f, Yaw, 0.f);
	const float ArmZ = Base + Size.Z * CVarRaidPoleArm.GetValueOnGameThread();
	const float Half = Size.Y * 0.5f - 18.f;
	TArray<FVector> Wires;
	for (const float Y : { -Half, 0.f, Half })
	{
		Wires.Add(FVector(Where, ArmZ + (Y == 0.f ? 28.f : 0.f)) + R.RotateVector(FVector(0.f, Y, 0.f)));
	}
	if (LastPoleWires.Num() == Wires.Num())
	{
		for (int32 i = 0; i < Wires.Num(); ++i)
		{
			Sag(Cable, LastPoleWires[i], Wires[i], 85.f, 2.2f);
		}
	}
	LastPoleWires = Wires;
}

void AZSRaidCompound::DressBuilding(const FVector2D& Centre, float SizeX, float SizeY, float Z0, float Height, TArrayView<const FZSRaidOpening> Openings)
{
	if (CVarRaidDressing.GetValueOnGameThread() == 0)
	{
		return;
	}
	const float T = 40.f;
	const float X0 = Centre.X - SizeX * 0.5f, X1 = Centre.X + SizeX * 0.5f, Y0 = Centre.Y - SizeY * 0.5f, Y1 = Centre.Y + SizeY * 0.5f;
	const uint32 Hash = uint32(FMath::Abs(Centre.X * 7.f + Centre.Y * 13.f)) / 10u + uint32(++Detailed);
	// A box measured off a wall's outer face: along it A0..A1, out from it Out0..Out1 (negative = into the wall).
	auto Trim = [&](UInstancedStaticMeshComponent* Into, int32 Side, float A0, float A1, float Out0, float Out1, float Za, float Zb)
	{
		const float Face = Side == 0 ? X0 : (Side == 1 ? X1 : (Side == 2 ? Y0 : Y1));
		const float S = (Side == 0 || Side == 2) ? -1.f : 1.f;
		const float P0 = Face + S * Out0, P1 = Face + S * Out1;
		if (Side < 2)
		{
			Box(Into, FVector(FMath::Min(P0, P1), A0, Za), FVector(FMath::Max(P0, P1), A1, Zb));
		}
		else
		{
			Box(Into, FVector(A0, FMath::Min(P0, P1), Za), FVector(A1, FMath::Max(P0, P1), Zb));
		}
	};
	UInstancedStaticMeshComponent* Clothes[] = { ClothA, ClothB, ClothC };
	for (int32 k = 0; k < Openings.Num(); ++k)
	{
		const FZSRaidOpening& O = Openings[k];
		const int32 Side = FMath::Clamp(O.Side, 0, 3);
		const float Mid = (Side < 2 ? Centre.Y : Centre.X) + O.At;
		const float HalfW = O.Width * 0.5f;
		const float HeadZ = FMath::Min(Z0 + O.Head, Z0 + Height - 18.f);
		// A wooden lintel over every opening, through the wall and a little proud of both faces.
		Trim(Dark, Side, Mid - HalfW - 16.f, Mid + HalfW + 16.f, -(T + 4.f), 5.f, HeadZ, HeadZ + 15.f);
		if (O.Sill > 0.f)
		{
			// A window: a sill, bars across the small ones, now and then a shutter folded back against the wall.
			const float SillZ = Z0 + O.Sill;
			Trim(Pale, Side, Mid - HalfW - 8.f, Mid + HalfW + 8.f, -2.f, 8.f, SillZ - 6.f, SillZ + 1.f);
			if (O.Width <= 125.f)
			{
				for (const float F : { -0.25f, 0.f, 0.25f })
				{
					const float At = Mid + F * O.Width;
					Trim(Dark, Side, At - 1.5f, At + 1.5f, -(T * 0.5f + 1.5f), -(T * 0.5f - 1.5f), SillZ, HeadZ);
				}
			}
			if (((Hash >> k) & 1u) != 0u)
			{
				Trim(Dark, Side, Mid + HalfW + 5.f, Mid + HalfW + 5.f + HalfW, 1.f, 5.f, SillZ - 4.f, HeadZ - 4.f);
			}
		}
		else if (((Hash >> k) & 3u) != 0u && O.Width < 300.f)
		{
			// A door: a cloth awning on two poles over most of them.
			const FVector2D N = Side == 0 ? FVector2D(-1.f, 0.f) : (Side == 1 ? FVector2D(1.f, 0.f) : (Side == 2 ? FVector2D(0.f, -1.f) : FVector2D(0.f, 1.f)));
			const FVector2D Along = Side < 2 ? FVector2D(0.f, 1.f) : FVector2D(1.f, 0.f);
			const float Face = Side == 0 ? X0 : (Side == 1 ? X1 : (Side == 2 ? Y0 : Y1));
			const FVector2D FacePt = Side < 2 ? FVector2D(Face, Mid) : FVector2D(Mid, Face);
			const float Reach = 125.f, Wide = O.Width + 90.f, Up = HeadZ + 40.f, Down = HeadZ + 6.f;
			const FVector In(FacePt, Up), Out(FacePt + N * Reach, Down);
			const FVector Dir = Out - In;
			BoxTurned(Clothes[(Hash + uint32(k)) % 3u], (In + Out) * 0.5f, FVector(Dir.Size(), Wide, 3.f),
				FRotator(Dir.Rotation().Pitch, FMath::RadiansToDegrees(FMath::Atan2(N.Y, N.X)), 0.f));
			for (const float Sgn : { -1.f, 1.f })
			{
				const FVector2D Foot = FacePt + N * (Reach - 6.f) + Along * Sgn * (Wide * 0.5f - 6.f);
				Box(Dark, FVector(Foot.X - 3.f, Foot.Y - 3.f, Z0 - 10.f), FVector(Foot.X + 3.f, Foot.Y + 3.f, Down + 2.f));
			}
		}
	}
	// On the walls: an air conditioner where there is room for one, a lamp over the first door, a meter box beside it.
	auto Clear = [&](int32 Side, float At, float Half)
	{
		for (const FZSRaidOpening& O : Openings)
		{
			if (FMath::Clamp(O.Side, 0, 3) == Side && FMath::Abs(O.At - At) < O.Width * 0.5f + Half + 25.f)
			{
				return false;
			}
		}
		return FMath::Abs(At) + Half < (Side < 2 ? SizeY : SizeX) * 0.5f - 45.f;
	};
	for (int32 Try = 0; Try < 8; ++Try)
	{
		const int32 Side = int32((Hash + uint32(Try)) % 4u);
		const float At = ((Try & 1) ? 0.27f : -0.27f) * (Side < 2 ? SizeY : SizeX);
		if (Clear(Side, At, 40.f))
		{
			WallProp(TEXT("/Game/PostApocalypticPack/Models/Props/SM_ac-4.SM_ac-4"), Centre, SizeX, SizeY, Side, At, Z0 + 150.f + float(Hash % 40u));
			break;
		}
	}
	for (const FZSRaidOpening& O : Openings)
	{
		if (O.Sill <= 0.f && O.Width < 300.f)
		{
			const int32 Side = FMath::Clamp(O.Side, 0, 3);
			WallProp(TEXT("/Game/PostApocalypticPack/Models/Props/SM_light.SM_light"), Centre, SizeX, SizeY, Side, O.At, Z0 + FMath::Min(O.Head + 50.f, Height - 30.f), 0.8f);
			const float PanelAt = O.At + O.Width * 0.5f + 90.f;
			if ((Hash & 1u) != 0u && Clear(Side, PanelAt, 45.f))
			{
				WallProp(TEXT("/Game/PostApocalypticPack/Models/Props/SM_eletric-panel1.SM_eletric-panel1"), Centre, SizeX, SizeY, Side, PanelAt, Z0 + 95.f, 0.7f);
			}
			break;
		}
	}
}

void AZSRaidCompound::Lamp(const FVector& Where, float Candelas, float Radius, bool bShaded)
{
	// Local lights cast no shadows in this project (the owner's GPU hung on them): small pools that do not reach far.
	// (Shaded, indoors: a bare bulb a metre under the ceiling lit the lime-wash between the beams brighter than anything
	// else in the room. Under a shade the light goes down to the floor and the ceiling gets only what bounces.)
	UPointLightComponent* L = bShaded ? NewObject<USpotLightComponent>(this) : NewObject<UPointLightComponent>(this);
	if (USpotLightComponent* Spot = Cast<USpotLightComponent>(L))
	{
		Spot->SetInnerConeAngle(45.f);
		Spot->SetOuterConeAngle(78.f);
		Spot->SetWorldRotation(FRotator(-90.f, 0.f, 0.f));
	}
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensityUnits(ELightUnits::Candelas);
	// (A review of the frames: the door lamps burnt out the wall round them. A bare bulb on a mud wall at dusk, a third of
	// what they were.)
	L->SetIntensity(Candelas * FMath::Clamp(CVarRaidLampLevel.GetValueOnGameThread(), 0.f, 3.f));
	L->SetLightColor(FLinearColor(1.f, 0.66f, 0.36f));
	L->SetAttenuationRadius(Radius);
	L->SetSourceRadius(6.f);
	L->SetCastShadows(false);
	L->SetVolumetricScatteringIntensity(FMath::Max(0.f, CVarRaidLampHaze.GetValueOnGameThread()));
	L->bCastVolumetricShadow = false;
	L->SetWorldLocation(Where);
	L->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
	L->RegisterComponent();
}

// ---- The compound -----------------------------------------------------------------------------------------------

void AZSRaidCompound::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* MudMat = AZSRaidTerrain::LoadSurface(true);
	if (!Cube || !MudMat)
	{
		UE_LOG(LogZS, Warning, TEXT("Raid compound: %s missing; the compound will not look right."), !Cube ? TEXT("the engine's cube mesh is") : TEXT("M_ZS_RaidMud is"));
	}
	struct FTint { UInstancedStaticMeshComponent* Into; FLinearColor Colour; float Rough; };
	// (A review of the frames: in the low sun the walls read brick-red, like Mars. The tint takes a little of the red
	// and orange out, toward sun-baked khaki mud.)
	// (Band: the faded blue-green that the lower walls of a house there are painted, worn down to the plaster.)
	for (const FTint& T : { FTint{ Mud, FLinearColor(0.94f, 0.95f, 0.91f), 0.92f }, FTint{ Pale, FLinearColor(1.15f, 1.15f, 1.1f), 0.88f }, FTint{ Dark, FLinearColor(0.3f, 0.23f, 0.17f), 0.8f },
		FTint{ Grime, FLinearColor(0.6f, 0.52f, 0.43f), 0.96f }, FTint{ Band, FLinearColor(0.5f, 0.78f, 0.76f), 0.8f }, FTint{ Wash, FLinearColor(1.3f, 1.3f, 1.27f), 0.97f } })
	{
		T.Into->SetStaticMesh(Cube);
		if (MudMat)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(MudMat, this);
			MID->SetVectorParameterValue(TEXT("Tint"), T.Colour);
			MID->SetScalarParameterValue(TEXT("Roughness"), T.Rough);
			T.Into->SetMaterial(0, MID);
		}
	}

	// Cloth (sun-faded madder, indigo and olive) and cable: the plain paint material, one colour each.
	if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		struct FPaint { UInstancedStaticMeshComponent* Into; FLinearColor Colour; };
		for (const FPaint& P : { FPaint{ ClothA, FLinearColor(0.3f, 0.085f, 0.06f) }, FPaint{ ClothB, FLinearColor(0.075f, 0.1f, 0.19f) },
			FPaint{ ClothC, FLinearColor(0.15f, 0.16f, 0.08f) }, FPaint{ Cable, FLinearColor(0.015f, 0.015f, 0.014f) } })
		{
			P.Into->SetStaticMesh(Cube);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, this);
			MID->SetVectorParameterValue(TEXT("Color"), P.Colour);
			P.Into->SetMaterial(0, MID);
		}
	}
	else
	{
		for (UInstancedStaticMeshComponent* C : { ClothA.Get(), ClothB.Get(), ClothC.Get(), Cable.Get() })
		{
			C->SetStaticMesh(Cube);
			C->SetMaterial(0, Dark->GetMaterial(0));
		}
	}

	const float HX = ZSRaidLayout::CompoundHalfX, HY = ZSRaidLayout::CompoundHalfY;
	const float WallH = 320.f, WallT = 60.f;

	// ---- The outer wall: a gate in the south, a back door in the north, a collapsed stretch in the west ----
	{
		const FZSRaidGap Gate[] = { { HY - 260.f, HY + 260.f, 0.f, 100000.f } };
		const FZSRaidGap BackDoor[] = { { HY + 1490.f, HY + 1660.f, 0.f, 225.f } };
		const FZSRaidGap Breach[] = { { HX - 1500.f, HX - 1180.f, 0.f, 100000.f } };
		Wall(Mud, FVector2D(-HX, -HY), FVector2D(-HX, HY), 0.f, WallH, WallT, Gate);
		Wall(Mud, FVector2D(HX, -HY), FVector2D(HX, HY), 0.f, WallH, WallT, BackDoor);
		Wall(Mud, FVector2D(-HX, -HY), FVector2D(HX, -HY), 0.f, WallH, WallT, Breach);
		Wall(Mud, FVector2D(-HX, HY), FVector2D(HX, HY), 0.f, WallH, WallT);
		// Gate posts, and the two leaves standing open into the yard.
		Box(Mud, FVector(-HX - 55.f, -330.f, 0.f), FVector(-HX + 55.f, -260.f, WallH + 60.f));
		Box(Mud, FVector(-HX - 55.f, 260.f, 0.f), FVector(-HX + 55.f, 330.f, WallH + 60.f));
		BoxTurned(Dark, FVector(-HX + 125.f, -300.f, 150.f), FVector(250.f, 10.f, 280.f), FRotator(0.f, -12.f, 0.f));
		BoxTurned(Dark, FVector(-HX + 125.f, 300.f, 150.f), FVector(250.f, 10.f, 280.f), FRotator(0.f, 12.f, 0.f));
		// The fallen stretch: what is left of it, and the spill of rubble.
		Box(Mud, FVector(-1500.f, -HY - 30.f, 0.f), FVector(-1420.f, -HY + 30.f, 150.f));
		Box(Mud, FVector(-1240.f, -HY - 30.f, 0.f), FVector(-1180.f, -HY + 30.f, 210.f));
		BoxTurned(Mud, FVector(-1600.f, -HY + 110.f, 22.f), FVector(150.f, 110.f, 50.f), FRotator(8.f, 25.f, 6.f));
		BoxTurned(Mud, FVector(-1110.f, -HY - 120.f, 18.f), FVector(120.f, 90.f, 42.f), FRotator(-6.f, -40.f, 9.f));
		BoxTurned(Mud, FVector(-1570.f, -HY - 110.f, 14.f), FVector(90.f, 70.f, 34.f), FRotator(5.f, 70.f, -8.f));
	}

	// ---- The gatehouse (just inside the gate, west of it) ----
	{
		const FZSRaidOpening O[] = { { 1, 0.f, 150.f, 0.f, 215.f }, { 3, 0.f, 120.f, 100.f, 200.f }, { 1, -200.f, 90.f, 105.f, 195.f } };
		Building(FVector2D(-2950.f, -700.f), 700.f, 600.f, 0.f, 290.f, O);
		Lamp(FVector(-2950.f, -700.f, 230.f), 12.f, 800.f);
	}
	// ---- The barracks (along the west wall): three rooms in a row ----
	{
		const FZSRaidOpening O[] = { { 3, -600.f, 150.f, 0.f, 215.f }, { 3, 600.f, 150.f, 0.f, 215.f }, { 3, -250.f, 110.f, 105.f, 200.f }, { 3, 250.f, 110.f, 105.f, 200.f },
			{ 3, -850.f, 100.f, 105.f, 200.f }, { 3, 850.f, 100.f, 105.f, 200.f }, { 0, 0.f, 100.f, 105.f, 200.f }, { 1, 0.f, 100.f, 105.f, 200.f } };
		Building(FVector2D(200.f, -2250.f), 2000.f, 700.f, 0.f, 300.f, O);
		const FZSRaidGap Inner[] = { { 260.f, 410.f, 0.f, 215.f } };
		Wall(Mud, FVector2D(-520.f, -2580.f), FVector2D(-520.f, -1920.f), 0.f, 300.f, 30.f, Inner);
		Wall(Mud, FVector2D(920.f, -2580.f), FVector2D(920.f, -1920.f), 0.f, 300.f, 30.f, Inner);
		Lamp(FVector(-150.f, -2250.f, 240.f), 12.f, 900.f);
		Lamp(FVector(550.f, -2250.f, 240.f), 12.f, 900.f);
	}
	// ---- The garage / store (south-east): one wide door to the yard ----
	{
		const FZSRaidOpening O[] = { { 2, 0.f, 520.f, 0.f, 285.f }, { 1, 0.f, 110.f, 105.f, 200.f } };
		Building(FVector2D(-1700.f, 2150.f), 1300.f, 900.f, 0.f, 340.f, O);
		Lamp(FVector(-1700.f, 2150.f, 280.f), 14.f, 1000.f);
	}
	// ---- The kitchen and the north store ----
	{
		const FZSRaidOpening K[] = { { 2, 0.f, 150.f, 0.f, 215.f }, { 0, 0.f, 100.f, 105.f, 200.f }, { 1, 0.f, 100.f, 105.f, 200.f } };
		Building(FVector2D(-500.f, 900.f), 650.f, 550.f, 0.f, 280.f, K);
		Lamp(FVector(-500.f, 900.f, 220.f), 10.f, 800.f);
		const FZSRaidOpening S[] = { { 0, 0.f, 150.f, 0.f, 215.f }, { 3, 0.f, 100.f, 105.f, 200.f } };
		Building(FVector2D(2600.f, -1900.f), 650.f, 650.f, 0.f, 280.f, S);
	}

	// ---- The main house: two rooms below, a roof terrace and the Broker's room above, an outside stair ----
	{
		const float T = 40.f, SX = HouseX1 - HouseX0, SY = HouseY1 - HouseY0;
		const FVector2D C((HouseX0 + HouseX1) * 0.5f, (HouseY0 + HouseY1) * 0.5f);
		// Ground floor: front door south, a side door east (north end), windows.
		const FZSRaidGap GapsS[] = { { SY * 0.5f - 85.f, SY * 0.5f + 85.f, 0.f, 230.f }, { SY * 0.5f - 455.f, SY * 0.5f - 345.f, 100.f, 205.f }, { SY * 0.5f + 345.f, SY * 0.5f + 455.f, 100.f, 205.f } };
		const FZSRaidGap GapsN[] = { { SY * 0.5f - 55.f, SY * 0.5f + 55.f, 105.f, 205.f } };
		const FZSRaidGap GapsW[] = { { SX - 420.f, SX - 310.f, 105.f, 205.f } };
		const FZSRaidGap GapsE[] = { { SX - 420.f, SX - 270.f, 0.f, 215.f }, { 300.f, 410.f, 105.f, 205.f } };
		Wall(Pale, FVector2D(HouseX0 + T * 0.5f, HouseY0), FVector2D(HouseX0 + T * 0.5f, HouseY1), 0.f, GroundH, T, GapsS);
		Wall(Pale, FVector2D(HouseX1 - T * 0.5f, HouseY0), FVector2D(HouseX1 - T * 0.5f, HouseY1), 0.f, GroundH, T, GapsN);
		Wall(Pale, FVector2D(HouseX0, HouseY0 + T * 0.5f), FVector2D(HouseX1, HouseY0 + T * 0.5f), 0.f, GroundH, T, GapsW);
		Wall(Pale, FVector2D(HouseX0, HouseY1 - T * 0.5f), FVector2D(HouseX1, HouseY1 - T * 0.5f), 0.f, GroundH, T, GapsE);
		// The wall between the two ground-floor rooms.
		const FZSRaidGap Mid[] = { { 530.f, 690.f, 0.f, 215.f } };
		Wall(Pale, FVector2D(HouseMidX, HouseY0), FVector2D(HouseMidX, HouseY1), 0.f, GroundH, 30.f, Mid);
		// Its roof: the terrace and the upper room's floor.
		Box(Pale, FVector(HouseX0 - 8.f, HouseY0 - 8.f, GroundH), FVector(HouseX1 + 8.f, HouseY1 + 8.f, UpperZ));
		// The terrace's parapet (south, east, west) with the stair's opening in the west side.
		Wall(Pale, FVector2D(HouseX0 + 12.f, HouseY0), FVector2D(HouseX0 + 12.f, HouseY1), UpperZ, UpperZ + 85.f, 25.f);
		Wall(Pale, FVector2D(HouseX0, HouseY1 - 12.f), FVector2D(HouseMidX, HouseY1 - 12.f), UpperZ, UpperZ + 85.f, 25.f);
		const FZSRaidGap StairGap[] = { { 590.f, 780.f, 0.f, 100000.f } };
		Wall(Pale, FVector2D(HouseX0, HouseY0 + 12.f), FVector2D(HouseMidX, HouseY0 + 12.f), UpperZ, UpperZ + 85.f, 25.f, StairGap);
		// The upper room (north half): a door and two windows on to the terrace, a window north.
		const float USY = SY;
		const FZSRaidGap UGapsS[] = { { USY * 0.5f - 80.f, USY * 0.5f + 80.f, 0.f, 215.f }, { USY * 0.5f - 430.f, USY * 0.5f - 320.f, 100.f, 200.f }, { USY * 0.5f + 320.f, USY * 0.5f + 430.f, 100.f, 200.f } };
		const FZSRaidGap UGapsN[] = { { USY * 0.5f - 55.f, USY * 0.5f + 55.f, 105.f, 200.f } };
		Wall(Pale, FVector2D(HouseMidX + T * 0.5f, HouseY0), FVector2D(HouseMidX + T * 0.5f, HouseY1), UpperZ, UpperZ + UpperH, T, UGapsS);
		Wall(Pale, FVector2D(HouseX1 - T * 0.5f, HouseY0), FVector2D(HouseX1 - T * 0.5f, HouseY1), UpperZ, UpperZ + UpperH, T, UGapsN);
		Wall(Pale, FVector2D(HouseMidX, HouseY0 + T * 0.5f), FVector2D(HouseX1, HouseY0 + T * 0.5f), UpperZ, UpperZ + UpperH, T);
		Wall(Pale, FVector2D(HouseMidX, HouseY1 - T * 0.5f), FVector2D(HouseX1, HouseY1 - T * 0.5f), UpperZ, UpperZ + UpperH, T);
		Box(Pale, FVector(HouseMidX - 8.f, HouseY0 - 8.f, UpperZ + UpperH), FVector(HouseX1 + 8.f, HouseY1 + 8.f, UpperZ + UpperH + 25.f));
		// (The beams' ends through the front walls: the same beams as inside, at the same spacing and height.)
		for (float Y = HouseY0 + T + 55.f; Y < HouseY1 - T - 30.f; Y += 75.f)
		{
			Box(Dark, FVector(HouseX0 - 30.f, Y - 8.f, GroundH - 28.f), FVector(HouseX0 + T, Y + 8.f, GroundH - 12.f));
			Box(Dark, FVector(HouseMidX - 30.f, Y - 8.f, UpperZ + UpperH - 28.f), FVector(HouseMidX + T, Y + 8.f, UpperZ + UpperH - 12.f));
		}
		// The outside stair along the west wall: a ramp (so the NavMesh takes it) up to a landing by the terrace.
		const float StairY0 = HouseY0 - 190.f, StairY1 = HouseY0;
		const float BottomX = HouseX0 - 10.f, TopX = HouseX0 + 590.f;
		const float Run = TopX - BottomX;
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(UpperZ, Run));
		const float Len = FMath::Sqrt(Run * Run + UpperZ * UpperZ);
		const float Thick = 26.f;
		// (The slab's top face runs from the ground at BottomX to the landing at TopX.)
		const FVector Up = FRotator(Pitch, 0.f, 0.f).Quaternion().GetUpVector();
		BoxTurned(Pale, FVector((BottomX + TopX) * 0.5f, (StairY0 + StairY1) * 0.5f, UpperZ * 0.5f) - Up * Thick * 0.5f, FVector(Len, StairY1 - StairY0, Thick), FRotator(Pitch, 0.f, 0.f));
		Box(Pale, FVector(TopX, StairY0, 0.f), FVector(TopX + 200.f, StairY1, UpperZ));
		// Solid under the upper half of the flight, and a low wall on its open side.
		Box(Pale, FVector(BottomX + Run * 0.5f, StairY0, 0.f), FVector(TopX, StairY1, UpperZ * 0.42f));
		Box(Pale, FVector(BottomX + Run * 0.78f, StairY0, 0.f), FVector(TopX, StairY1, UpperZ * 0.7f));
		// (A kerb down the flight's open side, and a wall round the landing.)
		BoxTurned(Pale, FVector((BottomX + TopX) * 0.5f, StairY0 + 8.f, UpperZ * 0.5f) + Up * 28.f, FVector(Len, 16.f, 56.f), FRotator(Pitch, 0.f, 0.f));
		Box(Pale, FVector(TopX, StairY0, UpperZ), FVector(TopX + 200.f, StairY0 + 20.f, UpperZ + 85.f));
		Box(Pale, FVector(TopX + 180.f, StairY0, UpperZ), FVector(TopX + 200.f, StairY1, UpperZ + 85.f));

		// Inside: a painted band round the lower walls, a lime-washed ceiling and the timber beams that carry the roof.
		// (Every room had been one rock-like plaster on walls, ceiling and floor alike: it read as a cave.)
		{
			const float BandH = 95.f, In = T * 0.5f + 1.5f;
			auto Banded = [&](const FVector2D& A, const FVector2D& B, float Z0, TArrayView<const FZSRaidGap> Gaps) { Wall(Band, A, B, Z0, Z0 + BandH, 3.f, Gaps); };
			Banded(FVector2D(HouseX0 + T * 0.5f + In, HouseY0), FVector2D(HouseX0 + T * 0.5f + In, HouseY1), 0.f, GapsS);
			Banded(FVector2D(HouseX1 - T * 0.5f - In, HouseY0), FVector2D(HouseX1 - T * 0.5f - In, HouseY1), 0.f, GapsN);
			Banded(FVector2D(HouseX0, HouseY0 + T * 0.5f + In), FVector2D(HouseX1, HouseY0 + T * 0.5f + In), 0.f, GapsW);
			Banded(FVector2D(HouseX0, HouseY1 - T * 0.5f - In), FVector2D(HouseX1, HouseY1 - T * 0.5f - In), 0.f, GapsE);
			Banded(FVector2D(HouseMidX - 16.5f, HouseY0), FVector2D(HouseMidX - 16.5f, HouseY1), 0.f, Mid);
			Banded(FVector2D(HouseMidX + 16.5f, HouseY0), FVector2D(HouseMidX + 16.5f, HouseY1), 0.f, Mid);
			Banded(FVector2D(HouseMidX + T * 0.5f + In, HouseY0), FVector2D(HouseMidX + T * 0.5f + In, HouseY1), UpperZ, UGapsS);
			Banded(FVector2D(HouseX1 - T * 0.5f - In, HouseY0), FVector2D(HouseX1 - T * 0.5f - In, HouseY1), UpperZ, UGapsN);
			Banded(FVector2D(HouseMidX, HouseY0 + T * 0.5f + In), FVector2D(HouseX1, HouseY0 + T * 0.5f + In), UpperZ, {});
			Banded(FVector2D(HouseMidX, HouseY1 - T * 0.5f - In), FVector2D(HouseX1, HouseY1 - T * 0.5f - In), UpperZ, {});
			// (The ceilings: a thin lime-wash under each, then the beams across the short way, a pace apart.)
			struct FRoom { float X0, X1, Ceil; };
			for (const FRoom& R : { FRoom{ HouseX0 + T, HouseMidX - 15.f, GroundH }, FRoom{ HouseMidX + 15.f, HouseX1 - T, GroundH }, FRoom{ HouseMidX + T, HouseX1 - T, UpperZ + UpperH } })
			{
				// (The walls' own plaster, a shade paler: in the plain paint the sky light leaked on to the strips between the
				// beams - they glowed flat white whatever the lamps did, and went dark only with the sky light off.)
				Box(Wash, FVector(R.X0, HouseY0 + T, R.Ceil - 12.f), FVector(R.X1, HouseY1 - T, R.Ceil));
				for (float Y = HouseY0 + T + 55.f; Y < HouseY1 - T - 30.f; Y += 75.f)
				{
					Box(Dark, FVector(R.X0, Y - 8.f, R.Ceil - 28.f), FVector(R.X1, Y + 8.f, R.Ceil - 12.f));
				}
			}
		}

		// (Hung lower and the Broker's dimmer: a bulb a hand under the ceiling blew the ceiling out white over the confirm,
		// and the room read as a cave lit from above.)
		Lamp(FVector(1450.f, 500.f, 240.f), 15.f, 1000.f, true);
		Lamp(FVector(2350.f, 500.f, 240.f), 14.f, 900.f, true);
		// (The Broker's a bare bulb - shaded, the only lamp in the room left his walls black - at the far end from where
		// he falls: two metres off, it burnt One's grey cloth white over the confirm.)
		// (12 turned the wall beside it near-white - 230 against 95 across the room - over the ledger: 7.)
		Lamp(FVector(2150.f, 800.f, UpperZ + 190.f), 7.f, 1100.f);
		// Over the front door. (60 cm off the wall it burnt a white blot into the plaster over the door, 249 of 255 in the
		// dusk light: further out and dimmer, it lights the doorway rather than the wall.)
		Lamp(FVector(HouseX0 - 130.f, 500.f, 265.f), 9.f, 1100.f);
	}

	// ---- Watchtowers (south-east and north-west corners) ----
	Tower(FVector2D(-3150.f, 2650.f));
	Tower(FVector2D(3150.f, -2650.f));

	// ---- The yard: low walls, crates, a well - things to fight from ----
	{
		const float LH = 115.f, LT = 40.f;
		Wall(Mud, FVector2D(-1900.f, 250.f), FVector2D(-1900.f, 900.f), 0.f, LH, LT);
		Wall(Mud, FVector2D(-1250.f, -1350.f), FVector2D(-650.f, -1350.f), 0.f, LH, LT);
		Wall(Mud, FVector2D(350.f, -650.f), FVector2D(950.f, -650.f), 0.f, LH, LT);
		Wall(Mud, FVector2D(500.f, 1550.f), FVector2D(500.f, 2250.f), 0.f, LH, LT);
		Wall(Mud, FVector2D(-250.f, -150.f), FVector2D(-250.f, 350.f), 0.f, LH, LT);
		Wall(Mud, FVector2D(2000.f, 1900.f), FVector2D(2700.f, 1900.f), 0.f, LH, LT);
		Wall(Mud, FVector2D(2300.f, -900.f), FVector2D(2300.f, -350.f), 0.f, LH, LT);
		// The well.
		Wall(Mud, FVector2D(-1000.f, -420.f), FVector2D(-1000.f, -200.f), 0.f, 85.f, 30.f);
		Wall(Mud, FVector2D(-780.f, -420.f), FVector2D(-780.f, -200.f), 0.f, 85.f, 30.f);
		Wall(Mud, FVector2D(-1000.f, -420.f), FVector2D(-780.f, -420.f), 0.f, 85.f, 30.f);
		Wall(Mud, FVector2D(-1000.f, -200.f), FVector2D(-780.f, -200.f), 0.f, 85.f, 30.f);
		// Crates: stacks of dark boxes.
		struct FCrate { float X, Y, Size, Yaw; int32 High; };
		const FCrate Crates[] = { { -2350.f, 1250.f, 110.f, 12.f, 2 }, { -2230.f, 1280.f, 100.f, -8.f, 1 }, { -1150.f, 1450.f, 120.f, 30.f, 1 }, { -1030.f, 1520.f, 100.f, 5.f, 2 },
			{ 150.f, 700.f, 110.f, 45.f, 1 }, { 260.f, 640.f, 100.f, 20.f, 2 }, { 1300.f, -1300.f, 120.f, 0.f, 2 }, { 1420.f, -1280.f, 100.f, 15.f, 1 },
			{ -2000.f, -1900.f, 110.f, -20.f, 2 }, { -1880.f, -1960.f, 100.f, 10.f, 1 }, { 1500.f, 2500.f, 120.f, 25.f, 2 }, { 3000.f, 600.f, 110.f, -5.f, 1 },
			{ 700.f, 400.f, 100.f, 60.f, 1 }, { -2700.f, 300.f, 110.f, 0.f, 1 }, { 2950.f, -1000.f, 110.f, 35.f, 2 } };
		for (const FCrate& K : Crates)
		{
			for (int32 i = 0; i < K.High; ++i)
			{
				BoxTurned(Dark, FVector(K.X, K.Y, K.Size * (0.5f + i * 0.96f)), FVector(K.Size * (i ? 0.92f : 1.f)), FRotator(0.f, K.Yaw + i * 17.f, 0.f));
			}
		}
		// The garrison's ammunition: a pair of pale tins on a crate, in two places (where the team can fill up).
		// (Real ammunition cans now, the owner's; plain tins if that pack is not on this PC.)
		for (const FVector& A : AmmoPoints())
		{
			const FVector Can1 = PropAt(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_556_NATO_Closed.SM_Ammobox_556_NATO_Closed"), A + FVector(-12.f, 8.f, 0.f), 24.f, 1.25f, false);
			const FVector Can2 = PropAt(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_762_NATO_Closed.SM_Ammobox_762_NATO_Closed"), A + FVector(22.f, -20.f, 0.f), -38.f, 1.25f, false);
			PropAt(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_9mm_Closed.SM_Ammobox_9mm_Closed"), A + FVector(-30.f, -26.f, 0.f), 70.f, 1.25f, false);
			if (Can1.IsZero())
			{
				BoxTurned(Pale, A + FVector(-12.f, 8.f, 13.f), FVector(58.f, 30.f, 26.f), FRotator(0.f, 24.f, 0.f));
			}
			if (Can2.IsZero())
			{
				BoxTurned(Pale, A + FVector(22.f, -20.f, 10.f), FVector(40.f, 24.f, 20.f), FRotator(0.f, -38.f, 0.f));
			}
			UE_LOG(LogZS, Log, TEXT("Raid ammunition cans: %.0f x %.0f x %.0f cm."), Can1.X, Can1.Y, Can1.Z);
		}
		Lamp(FVector(-900.f, -300.f, 260.f), 14.f, 1400.f);
		Lamp(FVector(-HX + 200.f, 0.f, 300.f), 15.f, 1500.f);
		Lamp(FVector(400.f, 1700.f, 250.f), 12.f, 1300.f);
	}

	// ---- Outside: broken walls on the way in from the ridge, a sandbagged post each side of the gate ----
	{
		struct FRuin { float X0, Y0, X1, Y1, H; };
		const FRuin Ruins[] = { { -6900.f, -1100.f, -6900.f, -500.f, 170.f }, { -6900.f, -1100.f, -6400.f, -1100.f, 120.f }, { -5500.f, 900.f, -5500.f, 1500.f, 150.f },
			{ -5500.f, 1500.f, -5100.f, 1500.f, 210.f }, { -4700.f, -1700.f, -4200.f, -1700.f, 140.f }, { -8300.f, 300.f, -8300.f, 800.f, 130.f },
			{ -4600.f, 2300.f, -4600.f, 2800.f, 160.f }, { -5900.f, -2600.f, -5400.f, -2600.f, 150.f } };
		for (const FRuin& R : Ruins)
		{
			const float Ground = FMath::Min(AZSRaidTerrain::HeightAt(R.X0, R.Y0), AZSRaidTerrain::HeightAt(R.X1, R.Y1)) - 40.f;
			Wall(Mud, FVector2D(R.X0, R.Y0), FVector2D(R.X1, R.Y1), Ground, FMath::Max(AZSRaidTerrain::HeightAt(R.X0, R.Y0), AZSRaidTerrain::HeightAt(R.X1, R.Y1)) + R.H, 55.f);
		}
	}

	// ---- The village outside the south-west corner ----
	BuildHamlet();
	Furnish();
	HangDust();
	LiveVillage();
	ScatterDesert();

	// ---- The power line: wooden poles down the west side of the compound, on to the village ----
	if (CVarRaidDressing.GetValueOnGameThread() != 0)
	{
		const FVector2D Line[] = { { -9600.f, -4400.f }, { -7000.f, -3900.f }, { -4400.f, -3700.f }, { -1600.f, -3650.f }, { 1200.f, -3650.f }, { 4000.f, -3700.f } };
		LastPoleWires.Reset();
		FVector FeedFrom = FVector::ZeroVector;
		const int32 N = UE_ARRAY_COUNT(Line);
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D Dir = (i + 1 < N ? Line[i + 1] - Line[i] : Line[i] - Line[i - 1]).GetSafeNormal();
			PowerPole(Line[i], FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)));
			if (i == 4 && LastPoleWires.Num() == 3)
			{
				FeedFrom = LastPoleWires[1];   // (the pole by the house: the feed hangs off its middle wire)
			}
		}
		// The main house's own feed: a drop from the line over the west wall to its roof.
		if (!FeedFrom.IsZero())
		{
			Sag(Cable, FeedFrom - FVector(0.f, 0.f, 30.f), FVector(HouseX0 + 60.f, HouseY0 + 40.f, GroundH + 120.f), 160.f, 2.f);
		}
	}

	// ---- Dressing from the packs (each skipped quietly if its pack is missing) ----
	{
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup_Rust.SM_Car_Pickup_Rust"), FVector2D(-1850.f, 1250.f), 20.f, 0.78f);
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup.SM_Car_Pickup"), FVector2D(-1500.f, 2200.f), 90.f, 0.78f);
		// (Not the white utility pickup: its red and blue livery read as a police truck in a militia yard.)
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup_Rust.SM_Car_Pickup_Rust"), FVector2D(-2800.f, -2000.f), -35.f, 0.78f);
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_CAR_Van_Rust.SM_CAR_Van_Rust"), FVector2D(1700.f, -1500.f), 80.f, 0.78f);
		Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrels.SM_barrels"), FVector2D(-930.f, 1850.f), 0.f);
		Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrels.SM_barrels"), FVector2D(1150.f, -1750.f), 70.f);
		Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrel1.SM_barrel1"), FVector2D(-2650.f, -1100.f), 0.f);
		Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrel2.SM_barrel2"), FVector2D(2850.f, 250.f), 0.f);
		Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_tire_pile.SM_tire_pile"), FVector2D(-2180.f, 2450.f), 0.f);
		Prop(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_762_NATO_Closed.SM_Ammobox_762_NATO_Closed"), FVector2D(-1750.f, 2380.f), 15.f);
		Prop(TEXT("/Game/ZS_Imported/Props/AmmoBoxes/SM_Ammobox_50_Closed.SM_Ammobox_50_Closed"), FVector2D(-1650.f, 2420.f), -30.f);
	}

	UE_LOG(LogZS, Log, TEXT("Raid compound: %d wall pieces, %d of the main house, %d of wood; %d guard posts, %d patrol routes."), Mud->GetInstanceCount(), Pale->GetInstanceCount(),
		Dark->GetInstanceCount(), GuardPosts().Num(), PatrolRoutes().Num());
}

// ---- The layout, for the mission --------------------------------------------------------------------------------

const TArray<FVector>& AZSRaidCompound::AmmoPoints()
{
	// (Each on top of a single crate of the stacks built above: keep in step with them.)
	static const TArray<FVector> Points = { FVector(-2230.f, 1280.f, 100.f), FVector(700.f, 400.f, 100.f) };
	return Points;
}

FVector AZSRaidCompound::BrokerSpot()
{
	return FVector(2520.f, 250.f, UpperZ);
}

const TArray<FZSRaidPost>& AZSRaidCompound::GuardPosts()
{
	static TArray<FZSRaidPost> Posts;
	if (Posts.Num() == 0)
	{
		auto Add = [](float X, float Y, float Z, float Yaw, bool bHigh = false, bool bInner = false)
		{
			FZSRaidPost P;
			P.Where = FVector(X, Y, Z);
			P.Yaw = Yaw;
			P.bHigh = bHigh;
			P.bInner = bInner;
			Posts.Add(P);
		};
		// The gate and the towers.
		Add(-3680.f, -400.f, 0.f, 180.f);
		Add(-3680.f, 400.f, 0.f, 180.f);
		Add(-3150.f, 2650.f, TowerZ, 160.f, true);
		Add(3150.f, -2650.f, TowerZ, -40.f, true);
		Add(-2950.f, -760.f, 0.f, 0.f);
		Add(-2950.f, -700.f, 315.f, 180.f, true);
		// The yard.
		Add(-2300.f, 600.f, 0.f, 180.f);
		Add(-1700.f, -900.f, 0.f, 200.f);
		Add(-1700.f, 1500.f, 0.f, -90.f);
		Add(-1900.f, 2250.f, 0.f, -90.f);
		Add(-880.f, -80.f, 0.f, 180.f);
		Add(-500.f, 500.f, 0.f, -90.f);
		Add(-500.f, 900.f, 0.f, -90.f);
		Add(-400.f, -1780.f, 0.f, 90.f);
		Add(-600.f, -2250.f, 0.f, 90.f);
		Add(200.f, -2250.f, 0.f, 90.f);
		Add(1000.f, -2250.f, 0.f, 90.f);
		Add(200.f, -1990.f, 325.f, 90.f, true);
		Add(600.f, -1100.f, 0.f, 180.f);
		Add(300.f, 1900.f, 0.f, 180.f);
		Add(1500.f, 2300.f, 0.f, 180.f);
		Add(3300.f, 1575.f, 0.f, 0.f);
		Add(2150.f, -1900.f, 0.f, 180.f);
		Add(2600.f, -1900.f, 0.f, 180.f);
		Add(-1340.f, -2780.f, 0.f, -90.f);
		// The main house: the Broker's own men.
		Add(900.f, 250.f, 0.f, 180.f, false, true);
		Add(900.f, 780.f, 0.f, 180.f, false, true);
		Add(1450.f, 200.f, 0.f, 180.f, false, true);
		Add(1500.f, 900.f, 0.f, 180.f, false, true);
		Add(2350.f, 500.f, 0.f, 180.f, false, true);
		Add(980.f, -330.f, 0.f, 180.f, false, true);
		Add(1300.f, 300.f, UpperZ, 180.f, false, true);
		Add(1500.f, 950.f, UpperZ, 180.f, false, true);
		Add(2100.f, 500.f, UpperZ, 180.f, false, true);
		Add(2500.f, 900.f, UpperZ, 180.f, false, true);
		// Who does what (by place in the list above: keep the two together).
		Posts[0].bGate = Posts[1].bGate = true;
		Posts[2].bTower = Posts[3].bTower = true;
		for (const int32 i : { 13, 14, 15, 16 }) { Posts[i].bReserve = true; }   // the barracks
		Posts[6].Route = 0;  Posts[6].RouteStart = 0;    // a pair round the south yard
		Posts[7].Route = 0;  Posts[7].RouteStart = 2;
		Posts[18].Route = 1; Posts[18].RouteStart = 0;   // a pair round the north yard
		Posts[19].Route = 1; Posts[19].RouteStart = 2;
		Posts[10].Route = 2; Posts[10].RouteStart = 0;   // one man outside the wall to the west
		Posts[11].Route = 3; Posts[11].RouteStart = 0;   // and one to the east
	}
	return Posts;
}

const TArray<TArray<FVector>>& AZSRaidCompound::PatrolRoutes()
{
	static TArray<TArray<FVector>> Routes;
	if (Routes.Num() == 0)
	{
		// The south yard, the north yard, and a pair of walks outside the wall.
		Routes.Add({ FVector(-2450.f, -1500.f, 0.f), FVector(-2450.f, 1700.f, 0.f), FVector(-1100.f, 1250.f, 0.f), FVector(-1250.f, -1000.f, 0.f) });
		Routes.Add({ FVector(300.f, -1300.f, 0.f), FVector(750.f, 1350.f, 0.f), FVector(2300.f, 2350.f, 0.f), FVector(3050.f, -300.f, 0.f), FVector(1900.f, -1150.f, 0.f) });
		Routes.Add({ FVector(-3950.f, -900.f, 0.f), FVector(-3950.f, -3450.f, 0.f), FVector(-500.f, -3450.f, 0.f), FVector(-3950.f, -3450.f, 0.f) });
		Routes.Add({ FVector(-3950.f, 900.f, 0.f), FVector(-3950.f, 3450.f, 0.f), FVector(600.f, 3450.f, 0.f), FVector(-3950.f, 3450.f, 0.f) });
	}
	return Routes;
}

const TArray<TPair<FString, FVector>>& AZSRaidCompound::NavProbes()
{
	static TArray<TPair<FString, FVector>> Probes;
	if (Probes.Num() == 0)
	{
		Probes.Emplace(TEXT("gate"), FVector(-3300.f, 0.f, 0.f));
		Probes.Emplace(TEXT("yard"), FVector(-1500.f, 0.f, 0.f));
		Probes.Emplace(TEXT("gatehouse"), FVector(-2950.f, -700.f, 0.f));
		Probes.Emplace(TEXT("barracks south room"), FVector(-600.f, -2250.f, 0.f));
		Probes.Emplace(TEXT("barracks middle room"), FVector(200.f, -2250.f, 0.f));
		Probes.Emplace(TEXT("garage"), FVector(-1900.f, 2250.f, 0.f));
		Probes.Emplace(TEXT("kitchen"), FVector(-500.f, 900.f, 0.f));
		Probes.Emplace(TEXT("north store"), FVector(2600.f, -1900.f, 0.f));
		Probes.Emplace(TEXT("house south room"), FVector(1450.f, 500.f, 0.f));
		Probes.Emplace(TEXT("house north room"), FVector(2350.f, 500.f, 0.f));
		Probes.Emplace(TEXT("stair foot"), FVector(1000.f, -250.f, 0.f));
		Probes.Emplace(TEXT("terrace"), FVector(1400.f, 500.f, UpperZ));
		Probes.Emplace(TEXT("Broker's room"), BrokerSpot());
		Probes.Emplace(TEXT("back door (outside)"), FVector(3700.f, 1575.f, 0.f));
		Probes.Emplace(TEXT("breach (outside)"), FVector(-1340.f, -3300.f, 0.f));
		Probes.Emplace(TEXT("drop-off"), FVector(ZSRaidLayout::DropOff.X, ZSRaidLayout::DropOff.Y, AZSRaidTerrain::HeightAt(ZSRaidLayout::DropOff.X, ZSRaidLayout::DropOff.Y)));
		Probes.Emplace(TEXT("extraction"), FVector(ZSRaidLayout::Extraction.X, ZSRaidLayout::Extraction.Y, AZSRaidTerrain::HeightAt(ZSRaidLayout::Extraction.X, ZSRaidLayout::Extraction.Y)));
	}
	return Probes;
}

const TArray<FZSRaidHouse>& AZSRaidCompound::HamletHouses()
{
	// (Round the yard: each door faces it. Side as FZSRaidOpening: 0 south, 1 north, 2 west, 3 east.)
	struct FPlan { float CX, CY, SX, SY; int32 Side; };
	static const FPlan Plans[] = { { 950.f, -300.f, 650.f, 550.f, 0 }, { -950.f, 250.f, 600.f, 600.f, 1 }, { -100.f, -1050.f, 550.f, 700.f, 3 },
		{ 150.f, 1050.f, 600.f, 500.f, 2 }, { 1100.f, 1150.f, 450.f, 450.f, 0 } };
	static TArray<FZSRaidHouse> Houses;
	if (Houses.IsEmpty())
	{
		for (const FPlan& P : Plans)
		{
			FZSRaidHouse H;
			H.Centre = ZSRaidLayout::Hamlet + FVector2D(P.CX, P.CY);
			H.Size = FVector2D(P.SX, P.SY);
			const FVector2D Out = P.Side == 0 ? FVector2D(-P.SX * 0.5f - 90.f, 0.f) : (P.Side == 1 ? FVector2D(P.SX * 0.5f + 90.f, 0.f)
				: (P.Side == 2 ? FVector2D(0.f, -P.SY * 0.5f - 90.f) : FVector2D(0.f, P.SY * 0.5f + 90.f)));
			H.Door = H.Centre + Out;
			Houses.Add(H);
		}
	}
	return Houses;
}

void AZSRaidCompound::Furnish()
{
	if (CVarRaidFurnish.GetValueOnGameThread() == 0)
	{
		return;
	}
	// (x, y, floor z, yaw, scale, solid). Solid pieces stop rounds and people and are cut out of the navmesh; the small
	// things on them do not. Every walkway between the doors is left clear.
	auto P = [this](const TCHAR* Name, float X, float Y, float Z, float Yaw, float Scale = 1.f, bool bSolid = true)
	{
		return PropAt(*FString::Printf(TEXT("/Game/UndergroundBunker/Meshes/%s.%s"), Name, Name), FVector(X, Y, Z), Yaw, Scale, bSolid);
	};
	const float G = 0.f, U = UpperZ;

	// ---- Ground floor, south room: the guards' room. A rug and a low table by the east wall with tea things on it,
	//      cushions round it; two mattresses along the west wall; ammunition boxes and a radio by the east wall. ----
	P(TEXT("SM_Carpet"), 1450.f, 860.f, G + 0.5f, 0.f, 0.52f, false);
	P(TEXT("SM_CoffeeTable"), 1450.f, 860.f, G, 0.f, 1.f, true);
	P(TEXT("SM_Plate"), 1445.f, 820.f, G + 55.f, 0.f, 1.f, false);
	P(TEXT("SM_Cup"), 1462.f, 880.f, G + 55.f, 40.f, 1.f, false);
	P(TEXT("SM_Cup"), 1436.f, 905.f, G + 55.f, 160.f, 1.f, false);
	P(TEXT("SM_Tincan"), 1458.f, 940.f, G + 55.f, 0.f, 1.f, false);
	for (const FVector2D& C : { FVector2D(1360.f, 820.f), FVector2D(1360.f, 930.f), FVector2D(1545.f, 800.f), FVector2D(1545.f, 920.f) })
	{
		P(TEXT("SM_Pillow2"), C.X, C.Y, G + 2.f, C.X < 1450.f ? 90.f : -90.f, 1.15f, false);
	}
	P(TEXT("SM_Mattress"), 1250.f, -50.f, G + 1.f, 90.f, 1.f, false);
	P(TEXT("SM_Pillow2"), 1170.f, -50.f, G + 12.f, 90.f, 1.f, false);
	P(TEXT("SM_Mattress"), 1560.f, -50.f, G + 1.f, 90.f, 1.f, false);
	P(TEXT("SM_Pillow2"), 1480.f, -50.f, G + 12.f, 90.f, 1.f, false);
	P(TEXT("SM_WeaponBox"), 1700.f, 1075.f, G, 0.f, 1.f, true);
	P(TEXT("SM_WeaponBox"), 1700.f, 1075.f, G + 35.f, 4.f, 1.f, true);
	P(TEXT("SM_Crate"), 1820.f, 1080.f, G, 10.f, 1.f, true);
	P(TEXT("SM_Radio2"), 1815.f, 1078.f, G + 17.f, -20.f, 1.f, false);
	P(TEXT("SM_TrashBin"), 1125.f, 1075.f, G, 0.f, 1.f, true);
	P(TEXT("SM_Bottle"), 1140.f, 1030.f, G, 0.f, 1.f, false);

	// ---- Ground floor, north room: the store. A rack of boxes and fuel along the west wall, more ammunition by the
	//      north wall, a table with a radio set and a laptop by the east wall (west of the side door). ----
	P(TEXT("SM_MetalRack"), 2150.f, -65.f, G, 0.f, 1.f, true);
	P(TEXT("SM_EvidenceBox"), 2110.f, -65.f, G + 95.f, 5.f, 1.f, false);
	P(TEXT("SM_Food_box"), 2190.f, -60.f, G + 95.f, -10.f, 1.4f, false);
	P(TEXT("SM_Barrel"), 2560.f, -60.f, G, 0.f, 1.f, true);
	P(TEXT("SM_Barrel"), 2625.f, -55.f, G, 30.f, 1.f, true);
	P(TEXT("SM_GasTank"), 2660.f, 20.f, G, 0.f, 1.f, true);
	P(TEXT("SM_WeaponBox"), 2670.f, 820.f, G, 90.f, 1.f, true);
	P(TEXT("SM_WeaponBox"), 2670.f, 820.f, G + 35.f, 86.f, 1.f, true);
	P(TEXT("SM_Crate"), 2665.f, 960.f, G, 80.f, 1.f, true);
	P(TEXT("SM_Crate"), 2665.f, 965.f, G + 17.f, 95.f, 1.f, true);
	P(TEXT("SM_Table_2"), 2110.f, 1055.f, G, 0.f, 1.f, true);
	P(TEXT("SM_Radio"), 2060.f, 1060.f, G + 91.f, 0.f, 1.f, false);
	P(TEXT("SM_Comp"), 2170.f, 1050.f, G + 91.f, 170.f, 1.f, false);
	P(TEXT("SM_Cup"), 2215.f, 1035.f, G + 91.f, 0.f, 1.f, false);
	P(TEXT("SM_Chair"), 2110.f, 960.f, G, 0.f, 1.f, true);   // (the pack's chair faces -Y at yaw 180: 0 faces the table)

	// ---- Upper floor: the Broker's room. A rug, his mattress by the north wall, a desk by the east wall with his
	//      laptop, phone and papers, files and a sofa along the west wall, a plant in the corner. ----
	P(TEXT("SM_Carpet"), 2300.f, 520.f, U + 0.5f, 0.f, 0.6f, false);
	P(TEXT("SM_Mattress"), 2640.f, 880.f, U + 1.f, 0.f, 1.f, false);
	P(TEXT("SM_Pillow2"), 2640.f, 960.f, U + 12.f, 0.f, 1.f, false);
	P(TEXT("SM_Table_2"), 2300.f, 1055.f, U, 0.f, 1.f, true);
	P(TEXT("SM_Comp"), 2280.f, 1050.f, U + 91.f, 180.f, 1.f, false);
	P(TEXT("SM_Phone"), 2360.f, 1045.f, U + 91.f, 20.f, 1.f, false);
	P(TEXT("SM_Paper02"), 2220.f, 1040.f, U + 91.f, 15.f, 1.f, false);
	P(TEXT("SM_Paper05"), 2238.f, 1070.f, U + 91.5f, -30.f, 1.f, false);
	P(TEXT("SM_Chair"), 2300.f, 960.f, U, 0.f, 1.f, true);
	P(TEXT("SM_FileCabinet"), 2040.f, -75.f, U, 0.f, 1.f, true);
	P(TEXT("SM_Sofa"), 2330.f, -60.f, U, 0.f, 1.f, true);
	P(TEXT("SM_Plant"), 2665.f, -55.f, U, 0.f, 0.85f, true);
	P(TEXT("SM_EvidenceBox"), 2050.f, 40.f, U, 20.f, 1.f, true);

	// ---- The outbuildings: the kitchen by the gate (a table and pots) and the store across the yard (ammunition). ----
	P(TEXT("SM_Table_2"), -500.f, 1080.f, 0.f, 0.f, 1.f, true);
	P(TEXT("SM_Plate"), -540.f, 1075.f, 91.f, 0.f, 1.f, false);
	P(TEXT("SM_Tincan"), -470.f, 1085.f, 91.f, 0.f, 1.f, false);
	P(TEXT("SM_Bottle"), -430.f, 1070.f, 91.f, 0.f, 1.f, false);
	P(TEXT("SM_Barrel"), -760.f, 1080.f, 0.f, 0.f, 1.f, true);
	P(TEXT("SM_WeaponBox"), 2600.f, -1660.f, 0.f, 0.f, 1.f, true);
	P(TEXT("SM_WeaponBox"), 2600.f, -1660.f, 35.f, -5.f, 1.f, true);
	P(TEXT("SM_Crate"), 2760.f, -1650.f, 0.f, 20.f, 1.f, true);
	P(TEXT("SM_Barrel"), 2420.f, -2150.f, 0.f, 0.f, 1.f, true);
	P(TEXT("SM_Barrel"), 2480.f, -2160.f, 0.f, 0.f, 1.f, true);
	UE_LOG(LogZS, Log, TEXT("Raid compound: furnished the main house and the outbuildings."));
}

AActor* AZSRaidCompound::SpawnAtmos(const FVector& Where, const TCHAR* Type, const TCHAR* Preset, std::initializer_list<TPair<const TCHAR*, float>> Overrides)
{
	return SpawnEasyAtmos(GetWorld(), this, Where, Type, Preset, Overrides);
}

AActor* AZSRaidCompound::SpawnEasyAtmos(UWorld* World, AActor* Owner, const FVector& Where, const TCHAR* Type, const TCHAR* Preset, std::initializer_list<TPair<const TCHAR*, float>> Overrides)
{
	if (!World)
	{
		return nullptr;
	}
	UClass* C = LoadClass<AActor>(nullptr, TEXT("/Game/EasyAtmos/Blueprints/BP_EasyAtmos.BP_EasyAtmos_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!C)
	{
		return nullptr;   // (that pack is not on this PC)
	}
	const FTransform At(Where);
	AActor* A = World->SpawnActorDeferred<AActor>(C, At, Owner, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!A)
	{
		return nullptr;
	}
	UObject* PresetAsset = Preset ? LoadObject<UObject>(nullptr, Preset, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	const bool bDump = CVarRaidPackDump.GetValueOnGameThread() != 0;
	// Its settings are Blueprint variables: set the type (an enum, by its shown name) and the preset by reflection,
	// before its construction script reads them.
	for (TFieldIterator<FProperty> It(C, EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		FProperty* P = *It;
		void* V = P->ContainerPtrToValuePtr<void>(A);
		const FString Name = P->GetName().Replace(TEXT(" "), TEXT(""));
		UEnum* E = nullptr;
		if (const FByteProperty* B = CastField<FByteProperty>(P)) { E = B->Enum; }
		else if (const FEnumProperty* EP = CastField<FEnumProperty>(P)) { E = EP->GetEnum(); }
		if (E && Type && Name.Contains(TEXT("AtmosType")))
		{
			for (int32 i = 0; i < E->NumEnums() - 1; ++i)
			{
				if (E->GetDisplayNameTextByIndex(i).ToString().Replace(TEXT(" "), TEXT("")).Equals(FString(Type).Replace(TEXT(" "), TEXT("")), ESearchCase::IgnoreCase))
				{
					if (const FByteProperty* B = CastField<FByteProperty>(P)) { B->SetPropertyValue(V, uint8(E->GetValueByIndex(i))); }
					else if (const FEnumProperty* EP = CastField<FEnumProperty>(P)) { EP->GetUnderlyingProperty()->SetIntPropertyValue(V, E->GetValueByIndex(i)); }
				}
			}
		}
		else if (const FObjectPropertyBase* O = CastField<FObjectPropertyBase>(P); O && PresetAsset && Name.Contains(TEXT("Preset")) && PresetAsset->IsA(O->PropertyClass))
		{
			O->SetObjectPropertyValue(V, PresetAsset);
		}
		else if (const FBoolProperty* Bo = CastField<FBoolProperty>(P); Bo && Overrides.size() > 0 && Name.Contains(TEXT("OverridePreset")))
		{
			Bo->SetPropertyValue(V, true);   // (its own numbers below, not the preset's)
		}
		else if (Overrides.size() > 0)
		{
			for (const TPair<const TCHAR*, float>& Ov : Overrides)
			{
				if (!Name.Equals(Ov.Key, ESearchCase::IgnoreCase))
				{
					continue;
				}
				if (const FFloatProperty* F = CastField<FFloatProperty>(P)) { F->SetPropertyValue(V, Ov.Value); }
				else if (const FDoubleProperty* D = CastField<FDoubleProperty>(P)) { D->SetPropertyValue(V, double(Ov.Value)); }
				else if (const FIntProperty* I = CastField<FIntProperty>(P)) { I->SetPropertyValue(V, FMath::RoundToInt(Ov.Value)); }
			}
		}
		if (bDump)
		{
			FString S;
			P->ExportTextItem_Direct(S, V, nullptr, A, PPF_None);
			UE_LOG(LogZS, Log, TEXT("Pack actor %s: %s (%s) = %s"), *C->GetName(), *P->GetName(), *P->GetClass()->GetName(), *S.Left(160));
		}
	}
	A->FinishSpawning(At);
	return A;
}

void AZSRaidCompound::LiveVillage()
{
	using namespace ZSRaidLayout;
	if (CVarRaidVillageLife.GetValueOnGameThread() == 0)
	{
		return;
	}
	const TCHAR* Smoke = TEXT("/Game/EasyAtmos/System/Presets/EasyAtmos_Smoke.EasyAtmos_Smoke");
	const TCHAR* Bugs = TEXT("/Game/EasyAtmos/System/Presets/EasyAtmos_BugSwarm.EasyAtmos_BugSwarm");
	const TArray<FZSRaidHouse>& Houses = HamletHouses();
	int32 N = 0;
	// Supper cooking: a thin plume off two roofs (a hole over the hearth), not a fire.
	for (const int32 i : { 0, 3 })
	{
		if (Houses.IsValidIndex(i))
		{
			const float Top = HamletZ + 255.f + 15.f * (i % 3) + 30.f;
			N += SpawnAtmos(FVector(Houses[i].Centre, Top), TEXT("Smoke"), Smoke,
				{ { TEXT("spawnRadius"), 60.f }, { TEXT("spawnRadiusHeight"), 40.f }, { TEXT("spawnRate"), 14.f } }) ? 1 : 0;
		}
	}
	// Insects in the firelight at dusk.
	N += SpawnAtmos(FVector(Hamlet, HamletZ + 140.f), TEXT("Bug Swarm"), Bugs,
		{ { TEXT("spawnRadius"), 220.f }, { TEXT("spawnRadiusHeight"), 120.f } }) ? 1 : 0;
	UE_LOG(LogZS, Log, TEXT("Raid village: %d pack effects (smoke, insects)."), N);
}

void AZSRaidCompound::ScatterDesert()
{
	using namespace ZSRaidLayout;
	const float Amount = FMath::Clamp(CVarRaidScatter.GetValueOnGameThread(), 0.f, 4.f);
	if (Amount <= 0.f)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	FRandomStream Rand(0x5EA1);   // (the same desert every time: a checkpoint's rock is still there)
	struct FKind
	{
		const TCHAR* Path;
		int32 Count;        // over the whole area, at zs.Raid.Scatter 1
		float MinScale, MaxScale;
		bool bCollide;      // big enough to stop a man, and so to hide behind
		float CullAt;       // cm; 0 = always drawn
		float Sink;         // of its height, into the sand
		float Tilt;         // degrees either way
	};
	const FKind Kinds[] = {
		// (Sizes measured: the Stones are patches 2-4 m across and up to 90 cm high, mostly sunk so a boot goes over them;
		// "Rock_02_Small" is an 18 x 10 x 3 m outcrop, here a third of that, waist-high cover; Rock_04 a 6 m flat shelf.
		// The pack's 46 m Rock_02_lp_flatten is a hillside, not a rock: left out.)
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Stones_1.SM_Stones_1"), 220, 0.45f, 0.8f, false, 9000.f, 0.45f, 4.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Stones_2.SM_Stones_2"), 220, 0.45f, 0.8f, false, 9000.f, 0.45f, 4.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Stones_3.SM_Stones_3"), 200, 0.5f, 0.9f, false, 9000.f, 0.4f, 4.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Stones_4.SM_Stones_4"), 200, 0.5f, 0.9f, false, 9000.f, 0.4f, 4.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Stones_5.SM_Stones_5"), 200, 0.6f, 1.1f, false, 9000.f, 0.3f, 4.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Rock_02_Small.SM_Rock_02_Small"), 45, 0.22f, 0.38f, true, 0.f, 0.15f, 4.f },
		// (A low shelf: the NavMesh calls it walkable but a man's capsule catches on its edges, so it does not collide.)
		{ TEXT("/Game/FC_CS_Nature/Models/Cliffs_Rocks/Meshes/SM_Rock_04_Ground.SM_Rock_04_Ground"), 50, 0.45f, 0.9f, false, 0.f, 0.35f, 3.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Scatters/Meshes/SM_DryBranch_1.SM_DryBranch_1"), 70, 0.8f, 1.3f, false, 7000.f, 0.f, 8.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Scatters/Meshes/SM_DryBranch_2.SM_DryBranch_2"), 70, 0.8f, 1.3f, false, 7000.f, 0.f, 8.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Scatters/Meshes/SM_FallenBranch_1.SM_FallenBranch_1"), 40, 0.8f, 1.2f, false, 9000.f, 0.f, 4.f },
		{ TEXT("/Game/FC_CS_Nature/Models/Scatters/Meshes/SM_FallenBranch_2.SM_FallenBranch_2"), 40, 0.8f, 1.2f, false, 9000.f, 0.f, 4.f },
	};
	// Where things may lie: round the approach, the compound and the village, not on the track or in a building.
	const FBox2D Area(FVector2D(-30000.f, -15000.f), FVector2D(9000.f, 24000.f));
	const TArray<FZSRaidHouse>& Houses = HamletHouses();
	// The ways out to the landing zone: from the gate, and from the compound's north side, round either end of it.
	const FVector2D Routes[][2] = {
		{ Gate, Extraction },
		{ FVector2D(0.f, CompoundHalfY), Extraction },
		{ FVector2D(-CompoundHalfX, CompoundHalfY), Extraction },
		{ FVector2D(CompoundHalfX, CompoundHalfY), Extraction },
	};
	auto Clear = [&](const FVector2D& P, float Margin)
	{
		for (const auto& R : Routes)
		{
			if (FMath::PointDistToSegment(FVector(P, 0.f), FVector(R[0], 0.f), FVector(R[1], 0.f)) < 1200.f + Margin)
			{
				return false;
			}
		}
		if (AZSRaidTerrain::TrackDistance(P.X, P.Y) < 700.f + Margin
			|| (FMath::Abs(P.X) < CompoundHalfX + 400.f + Margin && FMath::Abs(P.Y) < CompoundHalfY + 400.f + Margin)
			|| FVector2D::Distance(P, Extraction) < 2500.f + Margin
			|| FVector2D::Distance(P, DropOff) < 900.f + Margin)
		{
			return false;
		}
		for (const FZSRaidHouse& H : Houses)
		{
			if (FVector2D::Distance(P, H.Centre) < 900.f + Margin)
			{
				return false;
			}
		}
		return FVector2D::Distance(P, Hamlet) > 700.f + Margin;   // (the fire, and room round it)
	};
	int32 Placed = 0, Kinds_ = 0;
	auto MakeSet = [&](UStaticMesh* Mesh, bool bCollide, float CullAt)
	{
		UHierarchicalInstancedStaticMeshComponent* Set = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Set->SetStaticMesh(Mesh);
		Set->SetMobility(EComponentMobility::Static);
		if (bCollide)
		{
			Set->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Set->SetCollisionObjectType(ECC_WorldStatic);
			Set->SetCollisionResponseToAllChannels(ECR_Block);
		}
		else
		{
			Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Set->SetCanEverAffectNavigation(false);
		}
		if (CullAt > 0.f)
		{
			Set->SetCullDistances(int32(CullAt * 0.8f), int32(CullAt));
		}
		Set->bCastDynamicShadow = CullAt <= 0.f || CullAt > 10000.f;   // (pebbles' shadows are a cost nobody sees)
		Set->SetupAttachment(Root);
		Set->RegisterComponent();
		return Set;
	};
	for (const FKind& K : Kinds)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, K.Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			UE_LOG(LogZS, Log, TEXT("Raid scatter: no %s (that pack is not on this PC)."), K.Path);
			continue;
		}
		UHierarchicalInstancedStaticMeshComponent* Set = MakeSet(Mesh, K.bCollide, K.CullAt);
		const FBoxSphereBounds B = Mesh->GetBounds();
		const int32 Want = FMath::RoundToInt32(K.Count * Amount);
		int32 Got = 0;
		for (int32 Try = 0; Try < Want * 4 && Got < Want; ++Try)
		{
			// (Thicker toward the track and the compound, where the eye is; thin far out.)
			FVector2D P(Rand.FRandRange(Area.Min.X, Area.Max.X), Rand.FRandRange(Area.Min.Y, Area.Max.Y));
			if (Rand.FRand() < 0.55f)
			{
				const float Along = Rand.FRandRange(-24000.f, 2000.f);
				P = FVector2D(Along, Rand.FRandRange(-5000.f, 5000.f) * (Along < -16000.f ? 1.6f : 1.f));
			}
			const float Scale = Rand.FRandRange(K.MinScale, K.MaxScale);
			if (!Area.IsInside(P) || !Clear(P, K.bCollide ? B.SphereRadius * Scale + 150.f : 0.f))
			{
				continue;
			}
			const float Ground = AZSRaidTerrain::HeightAt(P.X, P.Y);
			const FRotator R(Rand.FRandRange(-K.Tilt, K.Tilt), Rand.FRandRange(0.f, 360.f), Rand.FRandRange(-K.Tilt, K.Tilt));
			const float Bottom = (B.Origin.Z - B.BoxExtent.Z) * Scale;
			const float Height = B.BoxExtent.Z * 2.f * Scale;
			Set->AddInstance(FTransform(R, FVector(P.X, P.Y, Ground - Bottom - Height * K.Sink), FVector(Scale)), true);
			++Got;
		}
		Placed += Got;
		++Kinds_;
		UE_LOG(LogZS, Log, TEXT("Raid scatter: %d x %s (%.0f x %.0f x %.0f cm)."), Got, *Mesh->GetName(), B.BoxExtent.X * 2.f, B.BoxExtent.Y * 2.f, B.BoxExtent.Z * 2.f);
	}
	// A few dry poplars: by the village's houses, as villages plant them for shade and timber, and two out on their own.
	const TCHAR* Poplars[] = {
		TEXT("/Game/FC_CS_Nature/Models/Trees/Poplar/PoplarTree_03_Dry/SM_PoplarTree_03_Dry.SM_PoplarTree_03_Dry"),
		TEXT("/Game/FC_CS_Nature/Models/Trees/Poplar/PoplarTree_04_Dry/SM_PoplarTree_04_Dry.SM_PoplarTree_04_Dry"),
		TEXT("/Game/FC_CS_Nature/Models/Trees/Poplar/PoplarTree_05_Dry/SM_PoplarTree_05_Dry.SM_PoplarTree_05_Dry"),
		TEXT("/Game/FC_CS_Nature/Models/Trees/Poplar/PoplarTree_06_Dry/SM_PoplarTree_06_Dry.SM_PoplarTree_06_Dry"),
	};
	int32 Trees = 0;
	for (int32 i = 0; i < 9; ++i)
	{
		FVector2D P;
		if (i < 7 && Houses.Num() > 0)
		{
			const FZSRaidHouse& H = Houses[i % Houses.Num()];
			P = H.Centre + FVector2D(FRotator(0.f, Rand.FRandRange(0.f, 360.f), 0.f).Vector()) * Rand.FRandRange(1000.f, 1500.f);
		}
		else
		{
			P = FVector2D(Rand.FRandRange(-22000.f, -9000.f), Rand.FRandRange(4000.f, 9000.f) * (i % 2 ? 1.f : -1.f));
		}
		if (!Clear(P, 200.f))
		{
			continue;
		}
		const FVector Ground(P.X, P.Y, AZSRaidTerrain::HeightAt(P.X, P.Y) - 20.f);
		if (!PropAt(Poplars[i % UE_ARRAY_COUNT(Poplars)], Ground, Rand.FRandRange(0.f, 360.f), Rand.FRandRange(0.85f, 1.15f), true).IsZero())
		{
			++Trees;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Raid scatter: %d stones, rocks and branches of %d kinds, %d dry poplars, in %.2f s."), Placed, Kinds_, Trees, FPlatformTime::Seconds() - T0);
}

void AZSRaidCompound::HangDust()
{
	if (CVarRaidDust.GetValueOnGameThread() == 0)
	{
		return;
	}
	const TCHAR* Hanging = TEXT("/Game/EasyAtmos/System/Presets/EasyAtmos_HangingDust.EasyAtmos_HangingDust");
	int32 N = 0;
	// The rooms: each lit by its one lamp, the dust drifting through the light. (A review of the frames: at the pack's
	// 1,000 a second the motes in the lamplight read as gold glitter over the Broker's body - under a third of that.)
	const float Rate = FMath::Max(0.f, CVarRaidDustRate.GetValueOnGameThread());
	for (const FVector& P : { FVector(1475.f, 500.f, 0.f), FVector(2325.f, 500.f, 0.f), FVector(2335.f, 500.f, UpperZ) })
	{
		N += SpawnAtmos(P, TEXT("Dust"), Hanging, { { TEXT("spawnRate"), Rate } }) ? 1 : 0;
	}
	// The outbuildings, and the yard by the gate and the main house's door.
	for (const FVector& P : { FVector(-500.f, 900.f, 0.f), FVector(2600.f, -1900.f, 0.f), FVector(600.f, 500.f, 0.f), FVector(-900.f, -300.f, 0.f) })
	{
		N += SpawnAtmos(P, TEXT("Dust"), Hanging, { { TEXT("spawnRate"), Rate } }) ? 1 : 0;
	}
	UE_LOG(LogZS, Log, TEXT("Raid compound: %d dust volumes hung."), N);
}

void AZSRaidCompound::BuildHamlet()
{
	using namespace ZSRaidLayout;
	// Five flat-roofed houses round a yard, a door each on to it, windows on the other sides.
	static const int32 DoorSide[] = { 0, 1, 3, 2, 0 };
	const TArray<FZSRaidHouse>& Houses = HamletHouses();
	for (int32 i = 0; i < Houses.Num(); ++i)
	{
		const int32 D = DoorSide[i];
		const int32 Back = D == 0 ? 1 : (D == 1 ? 0 : (D == 2 ? 3 : 2));
		const int32 SideA = D < 2 ? 2 : 0;
		const FZSRaidOpening O[] = { { D, i == 3 ? 60.f : 0.f, 120.f, 0.f, 205.f }, { Back, 0.f, 90.f, 105.f, 190.f }, { SideA, 0.f, 80.f, 110.f, 185.f } };
		Building(Houses[i].Centre, Houses[i].Size.X, Houses[i].Size.Y, HamletZ, 255.f + 15.f * (i % 3), O);
		if (i != 2)
		{
			Lamp(FVector(Houses[i].Centre, HamletZ + 200.f), 7.f, 600.f);   // (a lamp lit inside: the windows glow)
		}
	}
	// The fire in the yard: what they sit round at dusk.
	if (UNiagaraSystem* Fire = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/RealisticFireFX/FX/Campfire/NS_CampFire_02.NS_CampFire_02"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UNiagaraComponent* N = NewObject<UNiagaraComponent>(this);
		N->SetAsset(Fire);
		N->SetWorldLocation(FVector(Hamlet, HamletZ));
		N->SetWorldScale3D(FVector(FMath::Clamp(CVarRaidCampfire.GetValueOnGameThread(), 0.1f, 2.f)));
		N->AttachToComponent(Root, FAttachmentTransformRules::KeepWorldTransform);
		N->RegisterComponent();
		N->Activate(true);
	}
	Lamp(FVector(Hamlet, HamletZ + 70.f), 34.f * FMath::Clamp(CVarRaidCampfire.GetValueOnGameThread(), 0.1f, 2.f), 1300.f);
	if (CVarRaidDressing.GetValueOnGameThread() != 0)
	{
		// Water drums on the roofs, behind the parapets.
		for (int32 i = 0; i < Houses.Num(); ++i)
		{
			const FZSRaidHouse& H = Houses[i];
			const float Top = HamletZ + 255.f + 15.f * (i % 3) + 25.f;
			const FVector2D Corner(H.Size.X * ((i & 1) ? 0.27f : -0.27f), H.Size.Y * ((i & 2) ? 0.25f : -0.25f));
			PropAt(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrel2.SM_barrel2"), FVector(H.Centre + Corner, Top), float(i * 37), 0.85f);
		}
		// A washing line between the two western houses, the day's washing pegged out on it.
		const FVector2D L0 = Hamlet + FVector2D(-1300.f, -350.f), L1 = Hamlet + FVector2D(-700.f, -450.f);
		for (const FVector2D& P : { L0, L1 })
		{
			Box(Dark, FVector(P.X - 4.f, P.Y - 4.f, HamletZ - 30.f), FVector(P.X + 4.f, P.Y + 4.f, HamletZ + 205.f));
		}
		const FVector A(L0, HamletZ + 200.f), B(L1, HamletZ + 200.f);
		Sag(Cable, A, B, 22.f, 1.4f);
		UInstancedStaticMeshComponent* Clothes[] = { ClothA, ClothB, ClothC };
		const float LineYaw = (B - A).Rotation().Yaw;
		for (int32 i = 0; i < 5; ++i)
		{
			const float T = 0.14f + 0.18f * i;
			const FVector P = FMath::Lerp(A, B, T) - FVector(0.f, 0.f, 22.f * 4.f * T * (1.f - T));
			const float W = 45.f + 18.f * (i % 2), Hh = 55.f + 22.f * ((i + 1) % 3);
			BoxTurned(Clothes[(i + 1) % 3], P - FVector(0.f, 0.f, Hh * 0.5f), FVector(W, 1.5f, Hh), FRotator(0.f, LineYaw, 0.f));
		}
	}
	Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup_Rust.SM_Car_Pickup_Rust"), Hamlet + FVector2D(-350.f, 2050.f), 72.f, 0.78f);
	Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrels.SM_barrels"), Hamlet + FVector2D(1350.f, -750.f), 20.f);
	Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_barrel1.SM_barrel1"), Hamlet + FVector2D(420.f, -560.f), 0.f);
	Prop(TEXT("/Game/PostApocalypticPack/Models/Props/SM_tire_pile.SM_tire_pile"), Hamlet + FVector2D(-900.f, -850.f), 0.f);
	// A low wall round the goats' pen on the far side.
	const FVector2D Pen = Hamlet + FVector2D(-300.f, -2300.f);
	Wall(Mud, Pen + FVector2D(-350.f, -400.f), Pen + FVector2D(350.f, -400.f), HamletZ - 30.f, HamletZ + 95.f, 35.f);
	Wall(Mud, Pen + FVector2D(-350.f, -400.f), Pen + FVector2D(-350.f, 400.f), HamletZ - 30.f, HamletZ + 95.f, 35.f);
	Wall(Mud, Pen + FVector2D(350.f, -400.f), Pen + FVector2D(350.f, 150.f), HamletZ - 30.f, HamletZ + 95.f, 35.f);
}

const TArray<FZSRaidMapShape>& AZSRaidCompound::MapShapes()
{
	// (The same numbers as the Building() and Tower() calls in BuildCompound: change both together.)
	auto Shape = [](float CX, float CY, float SizeX, float SizeY, int32 Kind, const TCHAR* Label)
	{
		FZSRaidMapShape S;
		S.Min = FVector2D(CX - SizeX * 0.5f, CY - SizeY * 0.5f);
		S.Max = FVector2D(CX + SizeX * 0.5f, CY + SizeY * 0.5f);
		S.Kind = Kind;
		S.Label = Label;
		return S;
	};
	static const TArray<FZSRaidMapShape> Shapes = {
		Shape(-2950.f, -700.f, 700.f, 600.f, 1, TEXT("GATEHOUSE")),
		Shape(200.f, -2250.f, 2000.f, 700.f, 1, TEXT("BARRACKS")),
		Shape(-1700.f, 2150.f, 1300.f, 900.f, 1, TEXT("GARAGE")),
		Shape(-500.f, 900.f, 650.f, 550.f, 1, TEXT("KITCHEN")),
		Shape(2600.f, -1900.f, 650.f, 650.f, 1, TEXT("STORE")),
		Shape(1900.f, 500.f, 1700.f, 1300.f, 2, TEXT("MAIN HOUSE")),
		Shape(-3150.f, 2650.f, 340.f, 340.f, 3, TEXT("")),
		Shape(3150.f, -2650.f, 340.f, 340.f, 3, TEXT("")) };
	return Shapes;
}
