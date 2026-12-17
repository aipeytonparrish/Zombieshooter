#include "Raid/ZSRaidCompound.h"
#include "Raid/ZSRaidLayout.h"
#include "Raid/ZSRaidTerrain.h"
#include "Zombieshooter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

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
		Span(From, To, Z0, Z0 + G.Sill);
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

void AZSRaidCompound::Lamp(const FVector& Where, float Candelas, float Radius)
{
	// Local lights cast no shadows in this project (the owner's GPU hung on them): small pools that do not reach far.
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candelas);
	L->SetLightColor(FLinearColor(1.f, 0.66f, 0.36f));
	L->SetAttenuationRadius(Radius);
	L->SetSourceRadius(6.f);
	L->SetCastShadows(false);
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
	UMaterialInterface* MudMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_RaidMud.M_ZS_RaidMud"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Cube || !MudMat)
	{
		UE_LOG(LogZS, Warning, TEXT("Raid compound: %s missing; the compound will not look right."), !Cube ? TEXT("the engine's cube mesh is") : TEXT("M_ZS_RaidMud is"));
	}
	struct FTint { UInstancedStaticMeshComponent* Into; FLinearColor Colour; float Rough; };
	for (const FTint& T : { FTint{ Mud, FLinearColor(1.f, 0.95f, 0.88f), 0.92f }, FTint{ Pale, FLinearColor(1.22f, 1.17f, 1.08f), 0.88f }, FTint{ Dark, FLinearColor(0.3f, 0.23f, 0.17f), 0.8f } })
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
		for (float Y = HouseY0 + 90.f; Y < HouseY1 - 40.f; Y += 170.f)
		{
			Box(Dark, FVector(HouseX0 - 30.f, Y - 7.f, GroundH - 34.f), FVector(HouseX0 + 4.f, Y + 7.f, GroundH - 20.f));
			Box(Dark, FVector(HouseMidX - 30.f, Y - 7.f, UpperZ + UpperH - 34.f), FVector(HouseMidX + 4.f, Y + 7.f, UpperZ + UpperH - 20.f));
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

		Lamp(FVector(1450.f, 500.f, 270.f), 15.f, 1000.f);
		Lamp(FVector(2350.f, 500.f, 270.f), 14.f, 900.f);
		Lamp(FVector(2330.f, 500.f, UpperZ + 230.f), 18.f, 1000.f);
		Lamp(FVector(HouseX0 - 60.f, 500.f, 270.f), 14.f, 1100.f);   // over the front door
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
		for (const FVector& A : AmmoPoints())
		{
			BoxTurned(Pale, A + FVector(-12.f, 8.f, 13.f), FVector(58.f, 30.f, 26.f), FRotator(0.f, 24.f, 0.f));
			BoxTurned(Pale, A + FVector(22.f, -20.f, 10.f), FVector(40.f, 24.f, 20.f), FRotator(0.f, -38.f, 0.f));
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

	// ---- Dressing from the packs (each skipped quietly if its pack is missing) ----
	{
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup_Rust.SM_Car_Pickup_Rust"), FVector2D(-1850.f, 1250.f), 20.f, 0.78f);
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup.SM_Car_Pickup"), FVector2D(-1500.f, 2200.f), 90.f, 0.78f);
		Prop(TEXT("/Game/ZS_Imported/Props/Cars/SM_Car_Pickup_Util.SM_Car_Pickup_Util"), FVector2D(-2800.f, -2000.f), -35.f, 0.78f);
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
