#include "Seal/ZSSealMap.h"
#include "Raid/ZSRaidTerrain.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarSealRoomFill(TEXT("zs.Seal.RoomFill"), 0.6f, TEXT("SEAL raid: the daylight in the rooms (as a lamp of so many candela would give at one metre; read when the level starts)."));
static TAutoConsoleVariable<float> CVarSealLamps(TEXT("zs.Seal.Lamps"), 1.4f, TEXT("SEAL raid: how bright the lanterns and bulbs in the village burn (read when the level starts)."));

namespace
{
	/** valley.hgt: the near grid at 1 m, the far one at 24 m, both rows going north and columns going east. */
	struct FGrid
	{
		TArray<float> H;
		int32 N = 0;
		float Half = 0.f, Cell = 100.f;
		bool Get(float X, float Y, float& Out) const
		{
			const float A = (X + Half) / Cell, B = (Y + Half) / Cell;
			if (N < 2 || A < 0.f || B < 0.f || A > N - 1 || B > N - 1)
			{
				return false;
			}
			const int32 I = FMath::Min(int32(A), N - 2), J = FMath::Min(int32(B), N - 2);
			const float U = A - I, V = B - J;
			const float* R0 = &H[I * N + J];
			const float* R1 = R0 + N;
			// (The drawn ground's own two triangles per square would differ by a centimetre or two: not worth the test.)
			Out = FMath::Lerp(FMath::Lerp(R0[0], R0[1], V), FMath::Lerp(R1[0], R1[1], V), U);
			return true;
		}
	};
	FGrid GNear, GFar;
	/** Whose heights are in there (-1: nobody's). */
	int32 GHeightsOf = -1;
	FZSSealLayout GLayouts[AZSSealMap::Places];
	bool GLayoutTried[AZSSealMap::Places] = {};
	const TCHAR* const GPlaceFile[AZSSealMap::Places] = { TEXT("valley.json"), TEXT("city.json"), TEXT("roof.json"), TEXT("lake.json"), TEXT("hosp.json") };

	FString SealFile(const TCHAR* Name) { return FPaths::ProjectContentDir() / TEXT("ZS/Seal") / Name; }

	TArray<double> Numbers(const TArray<TSharedPtr<FJsonValue>>& In)
	{
		TArray<double> Out;
		Out.Reserve(In.Num());
		for (const TSharedPtr<FJsonValue>& V : In) { Out.Add(V->AsNumber()); }
		return Out;
	}
	FVector Vec(const TArray<double>& N) { return FVector(N.Num() > 0 ? N[0] : 0.0, N.Num() > 1 ? N[1] : 0.0, N.Num() > 2 ? N[2] : 0.0); }
}

int32 AZSSealMap::Place = 0;

FVector FZSSealLayout::Point(const TCHAR* Name) const
{
	const TArray<double>* P = Points.Find(Name);
	return P ? Vec(*P) : FVector::ZeroVector;
}

float FZSSealLayout::PointYaw(const TCHAR* Name) const
{
	const TArray<double>* P = Points.Find(Name);
	return P && P->Num() > 3 ? float((*P)[3]) : 0.f;
}

AZSSealMap::AZSSealMap()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);
}

FBox AZSSealMap::PlayArea()
{
	if (const FBox2D A = Layout().Area; Place != 0 && A.bIsValid) { return FBox(FVector(A.Min, -300.0), FVector(A.Max, 1900.0)); }
	return FBox(FVector(-25500.f, -11500.f, -2500.f), FVector(17500.f, 23500.f, 5500.f));
}

void AZSSealMap::LoadHeights()
{
	if (GHeightsOf == Place)
	{
		return;
	}
	GHeightsOf = Place;
	const TCHAR* const File = Place == 3 ? TEXT("lake.hgt") : TEXT("valley.hgt");
	GNear = FGrid();
	GFar = FGrid();
	TArray<uint8> Raw;
	if (!FFileHelper::LoadFileToArray(Raw, *SealFile(File)))
	{
		UE_LOG(LogZS, Error, TEXT("Seal map: Content/ZS/Seal/%s is missing (Tools/Seal/make_valley.py, Tools/World/lake.py)."), File);
		return;
	}
	int64 At = 0;
	auto Int = [&]() { int32 V = 0; if (At + 4 <= Raw.Num()) { FMemory::Memcpy(&V, Raw.GetData() + At, 4); } At += 4; return V; };
	auto Read = [&](FGrid& G, int32 HalfM, int32 N)
	{
		const int64 Bytes = int64(N) * N * 4;
		if (N < 2 || At + Bytes > Raw.Num())
		{
			return false;
		}
		G.H.SetNumUninitialized(N * N);
		FMemory::Memcpy(G.H.GetData(), Raw.GetData() + At, Bytes);
		At += Bytes;
		G.N = N;
		G.Half = HalfM * 100.f;
		G.Cell = 2.f * G.Half / (N - 1);
		return true;
	};
	const int32 I = Int(), N = Int();
	bool bOk = Read(GNear, I, N);
	const int32 S = Int();
	Int();   // (the far grid's own size before it was thinned: what is there is what is left)
	const int32 M = FMath::RoundToInt32(FMath::Sqrt(double(Raw.Num() - At) / 4.0));
	bOk = bOk && Read(GFar, S, M);
	UE_LOG(LogZS, Log, TEXT("Seal map: heights %s (near %d at %.0f cm, far %d at %.0f cm)."), bOk ? TEXT("read") : TEXT("BROKEN"), GNear.N, GNear.Cell, GFar.N, GFar.Cell);
}

float AZSSealMap::HeightAt(float X, float Y)
{
	if (Place != 0 && Layout().Slabs.Num() > 0)
	{
		for (const TArray<double>& S : Layout().Slabs) { if (X > S[0] && X < S[2] && Y > S[1] && Y < S[3]) { return float(S[4]); } }
	}
	if (Place != 0 && Place != 3) { return 0.f; }
	LoadHeights();
	float H = 0.f;
	if (!GNear.Get(X, Y, H))
	{
		GFar.Get(X, Y, H);
	}
	return H;
}

int32 AZSSealMap::GetPlaceNow() { return Place; }

void AZSSealMap::SetPlace(int32 Which)
{
	Place = FMath::Clamp(Which, 0, Places - 1);
	AZSRaidTerrain::SealPlace = Place;
}

const FZSSealLayout& AZSSealMap::Layout()
{
	FZSSealLayout& GLayout = GLayouts[Place];
	if (GLayoutTried[Place])
	{
		return GLayout;
	}
	GLayoutTried[Place] = true;
	FString Text;
	TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(Text, *SealFile(GPlaceFile[Place])) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J)
	{
		UE_LOG(LogZS, Error, TEXT("Seal map: Content/ZS/Seal/%s is missing or broken (Tools/Seal/layout.py, Tools/City/plan.py)."), GPlaceFile[Place]);
		return GLayout;
	}
	GLayout.Json = J;
	const TArray<TSharedPtr<FJsonValue>>* Extra = nullptr;
	for (const TCHAR* Of : { TEXT("slabs"), TEXT("decks") }) if (J->TryGetArrayField(Of, Extra)) { for (const TSharedPtr<FJsonValue>& V : *Extra) { if (TArray<double> N = Numbers(V->AsArray()); N.Num() >= 5) { GLayout.Slabs.Add(MoveTemp(N)); } } }
	if (J->TryGetArrayField(TEXT("area"), Extra)) { if (const TArray<double> N = Numbers(*Extra); N.Num() >= 4) { GLayout.Area = FBox2D(FVector2D(N[0], N[1]), FVector2D(N[2], N[3])); } }
	for (const auto& P : J->GetObjectField(TEXT("points"))->Values)
	{
		GLayout.Points.Add(FString(*P.Key), Numbers(P.Value->AsArray()));
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("posts")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FZSSealPost& P = GLayout.Posts.AddDefaulted_GetRef();
		P.At = Vec(Numbers(O->GetArrayField(TEXT("p"))));
		P.Yaw = O->GetNumberField(TEXT("yaw"));
		P.Kind = O->GetStringField(TEXT("kind"));
		P.Gun = O->GetStringField(TEXT("gun"));
		P.Body = O->GetIntegerField(TEXT("body"));
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("patrols")))
	{
		FZSSealPatrol& P = GLayout.Patrols.AddDefaulted_GetRef();
		P.Men = V->AsObject()->GetIntegerField(TEXT("men"));
		for (const TSharedPtr<FJsonValue>& Q : V->AsObject()->GetArrayField(TEXT("pts"))) { P.Points.Add(Vec(Numbers(Q->AsArray()))); }
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("civs")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FZSSealCivilian& C = GLayout.Civilians.AddDefaulted_GetRef();
		C.Home = FVector2D(Vec(Numbers(O->GetArrayField(TEXT("home")))));
		C.Shelter = FVector2D(Vec(Numbers(O->GetArrayField(TEXT("shelter")))));
		C.Yaw = O->GetNumberField(TEXT("yaw"));
		C.bStays = O->GetIntegerField(TEXT("stay")) != 0;
		C.Look = O->GetIntegerField(TEXT("look"));
	}
	const TArray<TSharedPtr<FJsonValue>>* Beasts = nullptr;
	if (J->TryGetArrayField(TEXT("animals"), Beasts))
	{
		for (const TSharedPtr<FJsonValue>& V : *Beasts)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FZSSealBeast& B = GLayout.Animals.AddDefaulted_GetRef();
			B.Kind = O->GetStringField(TEXT("kind"));
			B.At = Vec(Numbers(O->GetArrayField(TEXT("p"))));
			B.Yaw = O->GetNumberField(TEXT("yaw"));
			B.Size = O->GetNumberField(TEXT("s"));
			B.Stray = O->GetNumberField(TEXT("r"));
			B.Place = FVector2D(Vec(Numbers(O->GetArrayField(TEXT("at")))));
		}
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("ammo"))) { GLayout.Ammo.Add(Vec(Numbers(V->AsArray()))); }
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("loot")))
	{
		GLayout.Loot.Add({ Vec(Numbers(V->AsObject()->GetArrayField(TEXT("p")))), V->AsObject()->GetStringField(TEXT("kind")) });
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("waves")))
	{
		GLayout.Waves.Add({ Vec(Numbers(V->AsObject()->GetArrayField(TEXT("p")))), V->AsObject()->GetIntegerField(TEXT("n")) });
	}
	return GLayout;
}

TArray<FTransform> AZSSealMap::TakeOut(const TCHAR* MeshName, const FVector& Near, float Within, UStaticMesh** OutMesh)
{
	TArray<FTransform> Out;
	for (UInstancedStaticMeshComponent* C : Groups)
	{
		if (!C || !C->GetStaticMesh() || C->GetStaticMesh()->GetName() != MeshName) { continue; }
		for (int32 i = C->GetInstanceCount() - 1; i >= 0; --i)
		{
			FTransform T;
			if (!C->GetInstanceTransform(i, T, true) || FVector::DistSquared2D(T.GetLocation(), Near) > FMath::Square(Within)) { continue; }
			Out.Add(T);
			C->RemoveInstance(i);
			if (OutMesh) { *OutMesh = C->GetStaticMesh(); }
		}
	}
	return Out;
}

UInstancedStaticMeshComponent* AZSSealMap::AddGroup(UStaticMesh* Mesh, bool bSolid, bool bShadow, int32 Cull)
{
	// (Nanite draws its own instances as they need; what is not Nanite - the grass - wants the tree of clusters.)
	const bool bNanite = Mesh->HasValidNaniteData();
	UInstancedStaticMeshComponent* C = bNanite ? NewObject<UInstancedStaticMeshComponent>(this) : NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Static);
	C->SetStaticMesh(Mesh);
	C->SetupAttachment(Root);
	C->SetCastShadow(bShadow);
	C->SetCanEverAffectNavigation(bSolid);
	C->bFillCollisionUnderneathForNavmesh = false;
	if (bSolid)
	{
		C->SetCollisionProfileName(TEXT("BlockAll"));
		// (Things in a room are not its floor: men walked up onto the tea table and stood in the pots - 31 Dec, the body check.)
		static const TSet<FString> Loose = { TEXT("SM_table_low"), TEXT("SM_pots"), TEXT("SM_sacks"), TEXT("SM_firewood"), TEXT("SM_jerrycans"), TEXT("SM_satdish"), TEXT("SM_weapon_rack"), TEXT("SM_motorbike"), TEXT("SM_generator"), TEXT("SM_oven"), TEXT("SM_pump"), TEXT("SM_cart"), TEXT("SM_radio_desk"),
			TEXT("SM_lk_desk"), TEXT("SM_lk_bunk"), TEXT("SM_lk_locker"), TEXT("SM_lk_maptable"), TEXT("SM_lk_messtable"), TEXT("SM_lk_radioset"), TEXT("SM_lk_stove"), TEXT("SM_lk_crates"), TEXT("SM_lk_firebarrel") };
		if (Loose.Contains(Mesh->GetName()))
		{
			C->CanCharacterStepUpOn = ECB_No;
			C->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.f));
		}
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (Cull > 0)
	{
		C->SetCullDistances(int32(Cull * 0.7f), Cull);
	}
	if (Mesh->GetName().EndsWith(TEXT("_l")))
	{
		C->SetWorldPositionOffsetDisableDistance(7000);   // (leaves stir near by; seventy metres off nobody sees it, and it costs)
	}
	return C;
}

void AZSSealMap::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	const double Began = FPlatformTime::Seconds();
	const TSharedPtr<FJsonObject> GLayoutJson = Layout().Json;
	// ---- The ground: 36 pieces of the valley, 24 of the ranges round it ----
	int32 Tiles = 0;
	UMaterialInterface* GroundMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS_Imported/Seal/Tiles/MI_Ground.MI_Ground"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (int32 k = 0; k < 2 && Place == 0; ++k)
	{
		const int32 N = k == 0 ? 6 : 5;
		for (int32 a = 0; a < N; ++a)
		{
			for (int32 b = 0; b < N; ++b)
			{
				const FString Name = FString::Printf(TEXT("SM_%s_%d_%d"), k == 0 ? TEXT("Near") : TEXT("Far"), a, b);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/Seal/Valley/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Mesh)
				{
					++Missing;
					continue;
				}
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
				C->SetMobility(EComponentMobility::Static);
				C->SetStaticMesh(Mesh);
				C->SetupAttachment(Root);
				C->SetCollisionProfileName(TEXT("BlockAll"));
				C->SetCanEverAffectNavigation(k == 0);
				C->bCastFarShadow = true;
				if (GroundMat) { C->SetMaterial(0, GroundMat); }
				C->RegisterComponent();
				++Tiles;
			}
		}
	}
	// ---- ...or the pieces the layout names, and its water ----
	if (const TSharedPtr<FJsonObject>* G = nullptr; GLayoutJson && GLayoutJson->TryGetObjectField(TEXT("ground"), G))
	{
		const FString MatPath = (*G)->GetStringField(TEXT("mat"));
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *(MatPath + TEXT(".") + FPaths::GetBaseFilename(MatPath)), nullptr, LOAD_NoWarn | LOAD_Quiet);
		for (const TSharedPtr<FJsonValue>& V : (*G)->GetArrayField(TEXT("tiles")))
		{
			const FString Path = V->AsObject()->GetStringField(TEXT("m"));
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Mesh) { ++Missing; continue; }
			const bool bSolid = V->AsObject()->GetIntegerField(TEXT("c")) != 0;
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetMobility(EComponentMobility::Static);
			C->SetStaticMesh(Mesh);
			C->SetupAttachment(Root);
			if (bSolid) { C->SetCollisionProfileName(TEXT("BlockAll")); } else { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			C->SetCanEverAffectNavigation(bSolid);
			if (Mat) { C->SetMaterial(0, Mat); }
			C->RegisterComponent();
			++Tiles;
		}
	}
	if (const TSharedPtr<FJsonObject>* Wt = nullptr; GLayoutJson && GLayoutJson->TryGetObjectField(TEXT("water"), Wt))
	{
		const FString MatPath = (*Wt)->GetStringField(TEXT("mat"));
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Static);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		C->SetupAttachment(Root);
		C->SetRelativeLocation(FVector(0.0, 0.0, (*Wt)->GetNumberField(TEXT("z"))));
		C->SetRelativeScale3D(FVector((*Wt)->GetNumberField(TEXT("half")) / 50.0, (*Wt)->GetNumberField(TEXT("half")) / 50.0, 1.0));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *(MatPath + TEXT(".") + FPaths::GetBaseFilename(MatPath)), nullptr, LOAD_NoWarn | LOAD_Quiet)) { C->SetMaterial(0, Mat); } else { ++Missing; }
		C->RegisterComponent();
	}
	// ---- Everything on it ----
	int32 Pieces = 0, Filled = 0;
	TSet<FString> Gone;
	if (GLayoutJson)
	{
		for (const TSharedPtr<FJsonValue>& V : GLayoutJson->GetArrayField(TEXT("inst")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			const FString Path = O->GetStringField(TEXT("m"));
			const FString Name = FPaths::GetBaseFilename(Path);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
			// (A piece of a city nobody has made yet stands there as a plain box of its size.)
			TArray<double> Box;
			const TArray<TSharedPtr<FJsonValue>>* BoxOf = nullptr;
			if (!Mesh)
			{
				if (!Gone.Contains(Name)) { Gone.Add(Name); ++Missing; }
				if (O->TryGetArrayField(TEXT("box"), BoxOf)) { Box = Numbers(*BoxOf); Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"), nullptr, LOAD_NoWarn | LOAD_Quiet); }
				if (!Mesh || Box.Num() < 3) { continue; }
			}
			UInstancedStaticMeshComponent* C = AddGroup(Mesh, O->GetIntegerField(TEXT("c")) != 0, O->GetIntegerField(TEXT("sh")) != 0, O->GetIntegerField(TEXT("cull")));
			for (const auto& M : O->GetObjectField(TEXT("mats"))->Values)
			{
				const FString MatPath = M.Value->AsString();
				UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *(MatPath + TEXT(".") + FPaths::GetBaseFilename(MatPath)), nullptr, LOAD_NoWarn | LOAD_Quiet);
				const int32 Slot = FString(*M.Key) == TEXT("0") ? 0 : Mesh->GetMaterialIndex(FName(*M.Key));
				if (Mat && Slot != INDEX_NONE) { C->SetMaterial(Slot, Mat); }
			}
			TArray<FTransform> Xf;
			for (const TSharedPtr<FJsonValue>& T : O->GetArrayField(TEXT("t")))
			{
				const TArray<double> N = Numbers(T->AsArray());
				if (N.Num() >= 9)
				{
					if (Box.Num() >= 3) { Xf.Emplace(FRotator(N[4], N[3], N[5]), FVector(N[0], N[1], N[2] + Box[2] * N[8] * 0.5), FVector(N[6] * Box[0], N[7] * Box[1], N[8] * Box[2]) / 100.0); }
					else { Xf.Emplace(FRotator(N[4], N[3], N[5]), FVector(N[0], N[1], N[2]), FVector(N[6], N[7], N[8])); }
				}
			}
			C->AddInstances(Xf, false);
			C->RegisterComponent();
			// (A city's houses are shells. Behind the shop fronts - three metres of them, on two sides at a corner - each is filled, for bodies and the walking map:
			// a man got in through one on 1 January and stood in an empty house looking out through its walls.)
			if (Path.Contains(TEXT("/City/Blocks/SM_")) && O->TryGetArrayField(TEXT("box"), BoxOf) && Box.Num() < 3)
			{
				const TArray<double> Size = Numbers(*BoxOf);
				if (Size.Num() >= 3 && Size[0] > 650.0 && Size[1] > 400.0 && Size[2] > 600.0)
				{
					const bool bCorner = Name.StartsWith(TEXT("SM_k")) || Name.StartsWith(TEXT("SM_gk"));
					const FVector Low(-Size[0] * 0.5 + 25.0, -Size[1] * 0.5 + (bCorner ? 305.0 : 25.0), 0.0), High(Size[0] * 0.5 - 305.0, Size[1] * 0.5 - 25.0, Size[2] - 40.0);
					for (const FTransform& X : Xf)
					{
						UBoxComponent* Full = NewObject<UBoxComponent>(this);
						Full->SetMobility(EComponentMobility::Movable);
						Full->SetupAttachment(Root);
						Full->SetBoxExtent((High - Low) * 0.5 * X.GetScale3D());
						Full->SetRelativeLocationAndRotation(X.TransformPosition((High + Low) * 0.5), X.GetRotation());
						Full->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
						Full->SetCollisionObjectType(ECC_WorldStatic);
						Full->SetCollisionResponseToAllChannels(ECR_Ignore);
						Full->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
						Full->SetCanEverAffectNavigation(true);
						Full->RegisterComponent();
						++Filled;
					}
				}
			}
			Pieces += Xf.Num();
			Groups.Add(C);
		}
		// ---- A smooth way up every stair: men's bodies and the NavMesh go by it (the steps themselves are too steep for the
		// NavMesh's cells); shots and eyes go through to the steps ----
		const TArray<TSharedPtr<FJsonValue>>* Ramps = nullptr;
		if (GLayoutJson->TryGetArrayField(TEXT("ramps"), Ramps))
		{
			for (const TSharedPtr<FJsonValue>& V : *Ramps)
			{
				const TArray<double> N = Numbers(V->AsArray());
				if (N.Num() < 7) { continue; }
				const FVector P0(N[0], N[1], N[2]), P1(N[3], N[4], N[5]);
				const FRotator Rot = (P1 - P0).Rotation();
				UBoxComponent* Ramp = NewObject<UBoxComponent>(this);
				Ramp->SetMobility(EComponentMobility::Movable);
				Ramp->SetupAttachment(Root);
				Ramp->SetBoxExtent(FVector((P1 - P0).Size() * 0.5, N[6] * 0.5, 8.0));
				Ramp->SetRelativeLocationAndRotation((P0 + P1) * 0.5 - Rot.RotateVector(FVector::UpVector) * 7.0, Rot);
				Ramp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Ramp->SetCollisionObjectType(ECC_WorldStatic);
				Ramp->SetCollisionResponseToAllChannels(ECR_Ignore);
				Ramp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
				Ramp->SetCanEverAffectNavigation(true);
				Ramp->RegisterComponent();
			}
		}
		// ---- Daylight in the rooms ----
		// (What comes in at a small window and off the walls: the computed bounce did not reach the far corners, and a room
		// without a lantern was a black hole with a man in it nobody could see. No shadows, no highlights: next to free.)
		if (const float Fill = CVarSealRoomFill.GetValueOnGameThread(); Fill > 0.f && Place != 3)      // (by the lake it is night)
		{
			const TArray<TSharedPtr<FJsonValue>>* Rooms = nullptr;
			if (GLayoutJson->TryGetArrayField(TEXT("rooms"), Rooms))
			{
				for (const TSharedPtr<FJsonValue>& V : *Rooms)
				{
					const TArray<TSharedPtr<FJsonValue>>& R = V->AsArray();
					if (R.Num() < 7) { continue; }
					const float Long = float(FMath::Max(R[5]->AsNumber(), R[6]->AsNumber())) * 100.f, Short = float(FMath::Min(R[5]->AsNumber(), R[6]->AsNumber())) * 100.f;
					UPointLightComponent* L = NewObject<UPointLightComponent>(this);
					L->SetMobility(EComponentMobility::Movable);
					L->SetupAttachment(Root);
					L->SetRelativeLocation(FVector(R[2]->AsNumber() * 100.0, R[3]->AsNumber() * 100.0, R[4]->AsNumber() * 100.0 + 150.0));
					// (Even from wall to wall: falling off with the square of the distance it burnt a gun held near the middle white.)
					L->SetUseInverseSquaredFalloff(false);
					L->SetLightFalloffExponent(1.2f);
					L->IntensityUnits = ELightUnits::Unitless;
					L->SetIntensity(Fill * FMath::Clamp(Short / 400.f, 0.7f, 1.4f));
					L->SetAttenuationRadius(Long * 0.62f + 130.f);
					L->SetSourceRadius(60.f);
					L->SetSpecularScale(0.f);
					L->SetLightColor(FLinearColor(1.f, 0.90f, 0.76f));
					L->SetCastShadows(false);
					L->MaxDrawDistance = 4000.f;
					L->MaxDistanceFadeRange = 1200.f;
					L->RegisterComponent();
				}
			}
		}
		// ---- The lanterns and bulbs ----
		const float LampsUp = FMath::Max(0.f, CVarSealLamps.GetValueOnGameThread());
		for (const TSharedPtr<FJsonValue>& V : GLayoutJson->GetArrayField(TEXT("lights")))
		{
			const TArray<double> N = Numbers(V->AsArray());
			if (N.Num() < 8 || LampsUp <= 0.f)
			{
				continue;
			}
			// (A lantern on a wall throws its light into the room: one shadow map, where a light that shines every way needs six -
			// eleven of those had the big house at 30 frames a second. The wall behind it gets a small glow with no shadow.)
			auto Make = [&](ULocalLightComponent* L, const FVector& At, float Radius, float Power, bool bShadow)
			{
				L->SetMobility(EComponentMobility::Movable);
				L->SetupAttachment(Root);
				L->SetRelativeLocation(At);
				L->SetIntensity(0.f);
				L->SetAttenuationRadius(Radius);
				L->SetLightColor(FLinearColor(N[5], N[6], N[7]));
				L->SetCastShadows(bShadow);
				L->SetVisibility(false);
				L->MaxDrawDistance = 4200.f;
				L->MaxDistanceFadeRange = 900.f;
				Lamps.Add(L);
				LampPower.Add(Power);
				LampNow.Add(0.f);
			};
			if (N.Num() >= 9)
			{
				USpotLightComponent* L = NewObject<USpotLightComponent>(this);
				L->IntensityUnits = ELightUnits::Candelas;
				L->SetOuterConeAngle(80.f);
				L->SetInnerConeAngle(52.f);
				L->SetSourceRadius(7.f);
				Make(L, Vec(N), N[3], N[4] * LampsUp, true);
				L->SetRelativeRotation(FRotator(-14.f, N[8], 0.f));
				L->RegisterComponent();
				UPointLightComponent* G = NewObject<UPointLightComponent>(this);
				G->IntensityUnits = ELightUnits::Candelas;
				G->SetSourceRadius(7.f);
				Make(G, Vec(N) + FRotator(0.f, N[8], 0.f).Vector() * 24.f, 150.f, N[4] * LampsUp * 0.035f, false);
				G->RegisterComponent();
			}
			else
			{
				UPointLightComponent* L = NewObject<UPointLightComponent>(this);
				L->IntensityUnits = ELightUnits::Candelas;
				L->SetSourceRadius(9.f);
				Make(L, Vec(N), N[3], N[4] * LampsUp, true);
				L->RegisterComponent();
			}
		}
	}
	if (Place != 0) { Fence(); }
	FString What;
	for (const FString& G : Gone) { What += G + TEXT(" "); }
	UE_LOG(LogZS, Log, TEXT("Seal map: %d ground pieces, %d things in %d groups, %d shut houses filled, built in %.1f s; %d missing %s"), Tiles, Pieces, Groups.Num(), Filled, FPlatformTime::Seconds() - Began, Missing, *What);
}

void AZSSealMap::Fence()
{
	auto Box = [this](const FVector& Mid, const FVector& Half, bool bAll)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this);
		B->SetMobility(EComponentMobility::Movable);
		B->SetupAttachment(Root);
		B->SetBoxExtent(Half);
		B->SetRelativeLocation(Mid);
		B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		B->SetCollisionObjectType(ECC_WorldStatic);
		B->SetCollisionResponseToAllChannels(bAll ? ECR_Block : ECR_Ignore);
		B->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		B->SetCanEverAffectNavigation(bAll);
		B->RegisterComponent();
	};
	// (The street under everything: one block, its top at 0. What is drawn on it is the plan's.)
	if (Place != 3) { Box(FVector(0.0, 0.0, -50.0), FVector(60000.0, 60000.0, 50.0), true); }
	const FBox2D A = Layout().Area;
	if (!A.bIsValid) { return; }
	const FVector2D M = A.GetCenter(), H = A.GetExtent();
	Box(FVector(M.X, A.Min.Y - 50.0, 1000.0), FVector(H.X + 100.0, 50.0, 1500.0), false);
	Box(FVector(M.X, A.Max.Y + 50.0, 1000.0), FVector(H.X + 100.0, 50.0, 1500.0), false);
	Box(FVector(A.Min.X - 50.0, M.Y, 1000.0), FVector(50.0, H.Y + 100.0, 1500.0), false);
	Box(FVector(A.Max.X + 50.0, M.Y, 1000.0), FVector(50.0, H.Y + 100.0, 1500.0), false);
}

static TAutoConsoleVariable<int32> CVarSealLampsLit(TEXT("zs.Seal.LampsLit"), 5,
	TEXT("SEAL raid: how many lanterns burn at once, the nearest ones. (Each one throws shadows every way: with every lamp of the big house lit it ran at 30 frames a second.)"));

static TAutoConsoleVariable<float> CVarSealLampShadows(TEXT("zs.Seal.LampShadows"), 950.f,
	TEXT("SEAL raid: a lantern throws shadows while he is this near to it, cm. (Out in the sun nobody sees them, and they were drawn again every frame: 3 ms in the middle of the village.)"));

void AZSSealMap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Cam || Lamps.Num() == 0) { return; }
	LampCheckIn -= DeltaSeconds;
	if (LampCheckIn <= 0.f)
	{
		LampCheckIn = 0.2f;
		const FVector Eye = Cam->GetCameraLocation(), Fwd = Cam->GetCameraRotation().Vector();
		TArray<TPair<float, int32>> Near;
		for (int32 i = 0; i < Lamps.Num(); ++i)
		{
			const FVector To = Lamps[i] ? Lamps[i]->GetComponentLocation() - Eye : FVector(1.e6f);
			// (A lamp on another floor counts as further off; so does one behind him, once it is out of the room.)
			float D = To.Size2D() + 2.5f * FMath::Max(0.f, FMath::Abs(To.Z) - 180.f);
			if (D > 450.f && FVector::DotProduct(To, Fwd) < 0.f) { D *= 1.6f; }
			if (LampsOn.Contains(i)) { D *= 0.85f; }   // (no flicker between two as far off)
			if (D < 3200.f) { Near.Emplace(D, i); }
		}
		Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
		LampsOn.Reset();
		// (A glow without a shadow costs next to nothing: it goes with its lantern, the next one in the list.)
		int32 Lit = 0;
		auto IsLantern = [this](int32 i) { return Lamps.IsValidIndex(i) && Lamps[i] && Lamps[i]->AttenuationRadius > 200.f; };
		for (const TPair<float, int32>& L : Near)
		{
			if (!IsLantern(L.Value)) { continue; }
			if (++Lit > CVarSealLampsLit.GetValueOnGameThread()) { break; }
			LampsOn.Add(L.Value);
			if (Lamps.IsValidIndex(L.Value + 1) && Lamps[L.Value + 1] && !IsLantern(L.Value + 1)) { LampsOn.Add(L.Value + 1); }
			const float From = float((Lamps[L.Value]->GetComponentLocation() - Eye).Size2D());
			const bool bShadow = From < CVarSealLampShadows.GetValueOnGameThread() * (Lamps[L.Value]->CastShadows ? 1.12f : 1.f);
			if (bool(Lamps[L.Value]->CastShadows) != bShadow) { Lamps[L.Value]->SetCastShadows(bShadow); }
		}
	}
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		const float Want = LampsOn.Contains(i) ? 1.f : 0.f;
		if (LampNow[i] == Want || !Lamps[i]) { continue; }
		LampNow[i] = FMath::FInterpConstantTo(LampNow[i], Want, DeltaSeconds, 2.5f);
		Lamps[i]->SetIntensity(LampPower[i] * LampNow[i]);
		Lamps[i]->SetVisibility(LampNow[i] > 0.f);
	}
}
