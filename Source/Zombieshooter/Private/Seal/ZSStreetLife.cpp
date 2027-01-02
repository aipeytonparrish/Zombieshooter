#include "Seal/ZSStreetLife.h"
#include "Core/ZSCost.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Animation/AnimSequenceTransformProviderData.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Algo/BinarySearch.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "Dom/JsonObject.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Raid/ZSVoices.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealMap.h"
#include "Sound/SoundBase.h"
#include "Zombieshooter.h"

static TAutoConsoleVariable<float> CVarCityCullPeople(TEXT("zs.City.PeopleFar"), 26000.f, TEXT("The cities: how far off the street's people are still drawn, cm (read when the level starts)."));
static TAutoConsoleVariable<int32> CVarCityPeopleShadow(TEXT("zs.City.PeopleShadow"), 1, TEXT("The cities: 1 = the street's people throw shadows (read when the level starts)."));
static TAutoConsoleVariable<float> CVarCitySound(TEXT("zs.City.Sound"), 1.f, TEXT("The cities: how loud the street is (0 = silent)."));
static TAutoConsoleVariable<float> CVarCityGather(TEXT("zs.City.Gather"), 9000.f, TEXT("The cities: walkers further off than this, and out of sight, turn up again round a corner nearer by, cm (0 = they stay where they are)."));
static TAutoConsoleVariable<int32> CVarCityShelter(TEXT("zs.City.Shelter"), 80, TEXT("Kuwait, in a fight: so many people lie low along the walls near by, and half as many run across further off (0 = the streets empty)."));
static TAutoConsoleVariable<int32> CVarCityFreeze(TEXT("zs.City.Freeze"), 0, TEXT("The cities, tests: 1 = nobody and nothing moves."));

namespace
{
	// The clips, in the order Tools/City/import_city.py puts them into every body's provider, with the pace each was made at (cm/s; Tools/Body/clip_pace.py measures it).
	enum EClip : int32 { Idle, IdleB, WalkClip, RunClip, FleeClip, CowerClip, Talk, Stall, Tea, Elder, Clips };
	constexpr float ClipPace[Clips] = { 0.f, 0.f, 174.f, 386.f, 261.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	constexpr int32 People = 5, Shades = AZSRaidCivilian::Shades;      // (five bodies, each in three shades of cloth: no twins side by side. Round 10.)
	#define ZS_CROWD_PROVIDER TEXT("/Game/ZS_Imported/City/Crowd/TP_%s_%d.TP_%s_%d")
	/** The desert city has people of its own. */
	bool Gulf() { return AZSRaidTerrain::SealPlace == 4; }
	constexpr float Cycle = 30.f, GreenFor = 12.5f;      // (seconds: a street's green, a breath, the other's)
	TWeakObjectPtr<AZSStreetLife> GLife;


	TArray<double> Numbers(const TSharedPtr<FJsonValue>& V)
	{
		TArray<double> N;
		for (const TSharedPtr<FJsonValue>& X : V->AsArray()) { N.Add(X->AsNumber()); }
		return N;
	}
	USkeletalMesh* BodyOf(int32 i)
	{
		if (Gulf()) { return ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::GulfBody + i % ZSCharacterCatalog::GulfBodies); }
		static const int32 Who[] = { ZSCharacterCatalog::VillagerBody, ZSCharacterCatalog::VillagerBody + 1, ZSCharacterCatalog::VillagerMoreBody, ZSCharacterCatalog::VillagerMoreBody + 1, ZSCharacterCatalog::VillagerMoreBody + 2 };
		return ZSCharacterCatalog::LoadBody(Who[i % UE_ARRAY_COUNT(Who)]);
	}
}

AZSStreetLife::AZSStreetLife()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

AZSStreetLife* AZSStreetLife::Get(const UWorld* World)
{
	return GLife.IsValid() && GLife->GetWorld() == World ? GLife.Get() : nullptr;
}

void AZSStreetLife::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GLife.Get() == this) { GLife.Reset(); }
	Super::EndPlay(Reason);
}

// ---- Signals ------------------------------------------------------------------------------------------------------

bool AZSStreetLife::Green(int32 Sig, float Left) const
{
	if (Sig < 0) { return true; }
	// (The team's taxi does not wait at the lights.)
	if (GreenSig >= 0 && (Sig | 1) == (GreenSig | 1)) { return Sig == GreenSig; }
	const int32 Node = Sig / 2, Axis = Sig % 2;
	const float T = FMath::Fmod(float(GetWorld()->GetTimeSeconds()) + Node * 7.3f + (Axis ? Cycle * 0.5f : 0.f), Cycle);
	return T < GreenFor - Left;
}

bool AZSStreetLife::MayWalk(int32 Sig) const
{
	if (Sig < 0) { return true; }
	// (Over this street while the cars of the other one have their green, and only with time left to get over.)
	return !Green(Sig) && Green(Sig ^ 1, 7.f);
}

bool AZSStreetLife::MayCross(int32 A, int32 B) const
{
	if (Out.IsValidIndex(A)) { for (const int32 E : Out[A]) { if (Edges[E].A == B || Edges[E].B == B) { return MayWalk(Edges[E].Sig); } } }
	return true;
}

// ---- The plan, and everybody on it --------------------------------------------------------------------------------

void AZSStreetLife::Begin(int32 HowMany, int32 HowManyCars)
{
	const TSharedPtr<FJsonObject> J = AZSSealMap::Layout().Json;
	const TSharedPtr<FJsonObject>* Life = nullptr;
	if (!J || !J->TryGetObjectField(TEXT("life"), Life)) { UE_LOG(LogZS, Error, TEXT("City: the plan has no life in it.")); return; }
	GLife = this;
	const double Began = FPlatformTime::Seconds();
	for (const TSharedPtr<FJsonValue>& V : (*Life)->GetArrayField(TEXT("nodes"))) { const TArray<double> N = Numbers(V); Nodes.Add(FVector(N[0], N[1], N[2])); }
	Out.SetNum(Nodes.Num());
	for (const TSharedPtr<FJsonValue>& V : (*Life)->GetArrayField(TEXT("edges")))
	{
		const TArray<double> N = Numbers(V);
		const int32 E = Edges.Add({ int32(N[0]), int32(N[1]), int32(N[2]) });
		Out[Edges[E].A].Add(E);
		Out[Edges[E].B].Add(E);
	}
	for (const TSharedPtr<FJsonValue>& V : (*Life)->GetArrayField(TEXT("loops")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FLoop& L = Loops.AddDefaulted_GetRef();
		for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("pts"))) { const TArray<double> N = Numbers(P); L.P.Add(FVector2D(N[0], N[1])); }
		for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("stops"))) { const TArray<double> N = Numbers(P); L.Stops.Emplace(float(N[0]), int32(N[1])); }
		for (int32 i = 0; i < L.P.Num(); ++i) { L.At.Add(L.Len); L.Len += float(FVector2D::Distance(L.P[i], L.P[(i + 1) % L.P.Num()])); }
		L.Pace = O->GetNumberField(TEXT("kph")) / 0.036f;
	}

	// ---- The bodies: one component for each of the five, the same clips for all ----
	for (int32 i = 0; i < People * Shades; ++i)
	{
		USkeletalMesh* Mesh = BodyOf(i % People);
		UAnimSequenceTransformProviderData* Data = LoadObject<UAnimSequenceTransformProviderData>(nullptr, *FString::Printf(ZS_CROWD_PROVIDER, Gulf() ? TEXT("Gulf") : TEXT("Civ"), i % People, Gulf() ? TEXT("Gulf") : TEXT("Civ"), i % People), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UInstancedSkinnedMeshComponent* C = nullptr;
		UAnimSequenceTransformProviderDataInstance* M = nullptr;
		if (Mesh && Data)
		{
			C = NewObject<UInstancedSkinnedMeshComponent>(this);
			C->SetupAttachment(Root);
			C->SetMobility(EComponentMobility::Movable);
			ZSBodyProportions::Keep(Mesh->GetSkeleton());      // (before the card is told how to read the clips)
			C->SetSkinnedAssetAndUpdate(Mesh);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCanEverAffectNavigation(false);
			C->SetCastShadow(CVarCityPeopleShadow.GetValueOnGameThread() != 0);
			const int32 Far = FMath::RoundToInt32(CVarCityCullPeople.GetValueOnGameThread());
			C->SetCullDistances(Far - 2000, Far);
			C->SetHasPerInstancePrevTransforms(true);
			C->RegisterComponent();
			if (i >= People) { AZSRaidCivilian::Tint(C, AZSRaidCivilian::ShadeOf(i / People)); }
			M = UAnimSequenceTransformProviderDataInstance::CreateAnimSequenceTransformProviderDataInstance(Data, C);
			C->SetTransformProvider(M);
		}
		else { UE_LOG(LogZS, Error, TEXT("City: no crowd body %d (%s, %s): Tools/City/import_city.sh."), i, Mesh ? TEXT("mesh") : TEXT("NO MESH"), Data ? TEXT("clips") : TEXT("NO CLIPS")); }
		Bodies.Add(C);
		Movers.Add(M);
	}
	FRandomStream R(FMath::Rand());
	auto Join = [this, &R](FZSPasser& P)
	{
		// (Men more than women and the old: as on such a street. The two youngest bodies and the man most of all.)
		static const uint8 Draw[] = { 0, 0, 0, 1, 2, 3, 4, 4, 4, 0 }, DrawGulf[] = { 0, 0, 0, 1, 1, 1, 2, 2, 3, 4 };
		P.Body = (Gulf() ? DrawGulf : Draw)[R.RandHelper(UE_ARRAY_COUNT(Draw))];
		for (int32 k = 0; k < People && !Bodies[P.Body]; ++k) { P.Body = (P.Body + 1) % People; }
		P.Body += People * R.RandHelper(Shades);
		if (!Bodies[P.Body]) { return; }
		P.Z = AZSSealMap::HeightAt(P.At.X, P.At.Y);
		P.Track = Movers[P.Body]->AllocateTrack();
		P.Id = Bodies[P.Body]->AddInstance(FTransform(FRotator(0.f, P.Yaw - 90.f, 0.f), FVector(P.At, P.Z), FVector(R.FRandRange(0.95f, 1.04f))), P.Track, true);
	};
	const TArray<TSharedPtr<FJsonValue>>& Stand = (*Life)->GetArrayField(TEXT("stand"));
	for (const TSharedPtr<FJsonValue>& V : Stand)
	{
		if (Passers.Num() >= HowMany * 2 / 5) { break; }
		if (R.FRand() > float(HowMany) * 0.4f / FMath::Max(1, Stand.Num())) { continue; }
		const TArray<double> N = Numbers(V);
		FZSPasser& P = Passers.AddDefaulted_GetRef();
		P.At = FVector2D(N[0], N[1]);
		P.Yaw = P.HomeYaw = float(N[2]);
		P.Job = uint8(N[3]);
		P.State = EZSStreet::Stand;
		Join(P);
	}
	// The walkers, where the pavement is widest and the street busiest: by the length of each stretch.
	TArray<float> Share;
	float Sum = 0.f;
	const FVector2D Heart = bMiddle ? Middle : FVector2D(AZSSealMap::Layout().Point(TEXT("start")));
	const double Round = CVarCityGather.GetValueOnGameThread();
	for (const FEdge& E : Edges) { Sum += (Round > 0.0 && FVector2D::Distance(FVector2D(Nodes[E.A]), Heart) > Round ? 0.15f : 1.f) * (E.Sig >= 0 ? 0.f : float(FVector::Dist2D(Nodes[E.A], Nodes[E.B])) * float(FMath::Min(Nodes[E.A].Z, Nodes[E.B].Z))) * (E.Sig == -2 ? 1.6f : 1.f); Share.Add(Sum); }
	while (Passers.Num() < HowMany && Sum > 0.f)
	{
		const int32 E = FMath::Min(Algo::LowerBound(Share, R.FRand() * Sum), Edges.Num() - 1);
		FZSPasser& P = Passers.AddDefaulted_GetRef();
		P.Pace = R.FRandRange(105.f, 160.f);
		Place(P, E, R.FRand());
		Join(P);
	}
	for (FZSPasser& P : Passers) { Play(P, P.State == EZSStreet::Stand ? (P.Job == 2 ? Talk : P.Job == 4 ? Stall : P.Job == 1 ? Tea : (R.FRand() < 0.5f ? Idle : IdleB)) : WalkClip, P.State == EZSStreet::Stand ? R.FRandRange(0.9f, 1.1f) : P.Pace / ClipPace[WalkClip], 0.f); }

	// ---- The cars ----
	TArray<UStaticMesh*> Kinds;
	for (const TCHAR* K : { TEXT("corolla"), TEXT("corolla_w"), TEXT("taxi"), TEXT("hatch"), TEXT("van"), TEXT("pickup"), TEXT("bus") })
	{
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/ZS_Imported/City/Cars/SM_car_%s.SM_car_%s"), K, K), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Kinds.Add(M); }
	}
	UStaticMesh* Cube = Kinds.Num() == 0 ? LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")) : nullptr;
	float Road = 0.f;
	for (const FLoop& L : Loops) { Road += L.Len; }
	for (int32 i = 0; i < HowManyCars && Road > 0.f; ++i)
	{
		FZSStreetCar& C = Cars.AddDefaulted_GetRef();
		float S = Road * (i + R.FRandRange(0.1f, 0.9f)) / HowManyCars;
		while (S > Loops[C.Loop].Len && C.Loop < Loops.Num() - 1) { S -= Loops[C.Loop].Len; ++C.Loop; }
		C.S = FMath::Min(S, Loops[C.Loop].Len - 1.f);
		C.Want = Loops[C.Loop].Pace * R.FRandRange(0.82f, 1.1f);
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetupAttachment(Root);
		M->SetMobility(EComponentMobility::Movable);
		M->SetCanEverAffectNavigation(false);
		M->SetStaticMesh(Cube ? Cube : Kinds[R.RandHelper(Kinds.Num())]);
		if (Cube) { M->SetWorldScale3D(FVector(4.4f, 1.75f, 1.35f)); }
		else { C.Half = float(M->GetStaticMesh()->GetBounds().BoxExtent.X); }
		M->SetCollisionProfileName(TEXT("BlockAll"));
		M->RegisterComponent();
		CarMesh.Add(M);
	}
	// (Those along the kerbs, in groups of a kind: solid, and something to be behind.)
	TArray<TArray<FTransform>> Kerb;
	Kerb.SetNum(FMath::Max(1, Kinds.Num()));
	for (const TSharedPtr<FJsonValue>& V : (*Life)->GetArrayField(TEXT("parked")))
	{
		const TArray<double> N = Numbers(V);
		const int32 K = int32(N[3]) % Kerb.Num();
		if (Cube) { Kerb[K].Emplace(FRotator(0.f, N[2], 0.f), FVector(N[0], N[1], 72.0), FVector(4.4, 1.75, 1.35)); }
		else if (!Kinds[K]->GetName().Contains(TEXT("bus"))) { Kerb[K].Emplace(FRotator(0.f, N[2], 0.f), FVector(N[0], N[1], 0.0)); }
	}
	for (int32 k = 0; k < Kerb.Num(); ++k)
	{
		if (Kerb[k].Num() == 0) { continue; }
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetupAttachment(Root);
		I->SetMobility(EComponentMobility::Movable);
		I->SetStaticMesh(Cube ? Cube : Kinds[k]);
		I->SetCollisionProfileName(TEXT("BlockAll"));
		I->CanCharacterStepUpOn = ECB_No;
		I->AddInstances(Kerb[k], false, true);
		I->RegisterComponent();
		Parked.Add(I);
	}
	for (int32 i = 0; i < 20; ++i)
	{
		UCapsuleComponent* C = NewObject<UCapsuleComponent>(this);
		C->SetupAttachment(Root);
		C->InitCapsuleSize(24.f, 88.f);
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionObjectType(ECC_WorldDynamic);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		C->SetCanEverAffectNavigation(false);
		C->CanCharacterStepUpOn = ECB_No;
		C->RegisterComponent();
		C->SetWorldLocation(FVector(0.f, 0.f, -5000.f - 300.f * i));
		Solid.Add(C);
	}
	UE_LOG(LogZS, Log, TEXT("City: %d people and %d cars on %d pavements and %d loops, ready in %.2f s."), Passers.Num(), Cars.Num(), Edges.Num(), Loops.Num(), FPlatformTime::Seconds() - Began);
}

void AZSStreetLife::Place(FZSPasser& P, int32 EdgeIndex, float T)
{
	const FEdge& E = Edges[EdgeIndex];
	const bool bBack = FMath::RandBool();
	P.Edge = EdgeIndex;
	P.From = bBack ? E.B : E.A;
	P.To = bBack ? E.A : E.B;
	const FVector2D A = FVector2D(Nodes[P.From]) + FMath::RandPointInCircle(Nodes[P.From].Z), B = FVector2D(Nodes[P.To]) + FMath::RandPointInCircle(Nodes[P.To].Z);
	P.At = FMath::Lerp(A, B, double(T));
	P.Goal = B;
	P.Yaw = FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X));
	P.State = EZSStreet::Walk;
	P.bDash = false;
}

void AZSStreetLife::Choose(FZSPasser& P, const FVector2D* Away)
{
	// He has come to a corner: on to the next one. Running, to whichever takes him furthest from the noise.
	const int32 Here = P.To;
	int32 Best = INDEX_NONE;
	double BestD = -1.e18;
	for (const int32 E : Out[Here])
	{
		const int32 Next = Edges[E].A == Here ? Edges[E].B : Edges[E].A;
		double D = Away ? FVector2D::Distance(FVector2D(Nodes[Next]), *Away) : (Next == P.From ? -1.0 : FMath::FRand() * (Edges[E].Sig >= 0 ? 0.55 : 1.0));
		// (Since the first shot nobody walks along the street that is being fought over, if there is any other way.)
		if (bFought && Edges[E].Sig == -2) { D -= 1.e9; }
		if (D > BestD) { BestD = D; Best = E; }
	}
	if (Best == INDEX_NONE) { P.Until = 1.e9; P.State = EZSStreet::Stand; return; }
	P.From = Here;
	P.Edge = Best;
	P.To = Edges[Best].A == Here ? Edges[Best].B : Edges[Best].A;
	P.Goal = FVector2D(Nodes[P.To]) + FMath::RandPointInCircle(Nodes[P.To].Z);
}

int32 AZSStreetLife::NearestNode(const FVector& P) const
{
	int32 Best = 0;
	double D = 1.e18;
	for (int32 i = 0; i < Nodes.Num(); ++i) { if (const double X = FVector::DistSquared2D(Nodes[i], P); X < D) { D = X; Best = i; } }
	return Best;
}

int32 AZSStreetLife::NearestOpenNode(const FVector& Feet) const
{
	TArray<TPair<double, int32>> Near;
	for (int32 i = 0; i < Nodes.Num(); ++i) { if (const double X = FVector::DistSquared2D(Nodes[i], Feet); X < FMath::Square(3500.0)) { Near.Emplace(X, i); } }
	Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSStreetWayOut), false);
	for (int32 k = 0; k < FMath::Min(5, Near.Num()); ++k)
	{
		const FVector To(Nodes[Near[k].Value].X, Nodes[Near[k].Value].Y, Feet.Z + 90.0);
		FHitResult Wall;
		if (!GetWorld()->LineTraceSingleByChannel(Wall, Feet + FVector(0.0, 0.0, 90.0), To, ECC_WorldStatic, Q) || Cast<APawn>(Wall.GetActor())) { return Near[k].Value; }
	}
	return INDEX_NONE;
}

int32 AZSStreetLife::NextNode(int32 Node, int32 Before, const FVector* Away) const
{
	if (!Out.IsValidIndex(Node)) { return Node; }
	int32 Best = Node;
	double BestD = -1.e18;
	for (const int32 E : Out[Node])
	{
		const int32 Next = Edges[E].A == Node ? Edges[E].B : Edges[E].A;
		const double D = Away ? FVector::Dist2D(Nodes[Next], *Away) : (Next == Before ? -1.0 : FMath::FRand());
		if (D > BestD) { BestD = D; Best = Next; }
	}
	return Best;
}

FVector AZSStreetLife::NodeAt(int32 Node) const
{
	if (!Nodes.IsValidIndex(Node)) { return FVector::ZeroVector; }
	const FVector2D P = FVector2D(Nodes[Node]) + FMath::RandPointInCircle(Nodes[Node].Z);
	return FVector(P, AZSSealMap::HeightAt(P.X, P.Y));
}

bool AZSStreetLife::RandomSpot(FVector& Out_, float& OutYaw, const FVector& Away, float Min, float Max) const
{
	for (int32 k = 0; k < 300; ++k)
	{
		const FEdge& E = Edges[FMath::RandHelper(Edges.Num())];
		if (E.Sig >= 0) { continue; }
		const FVector2D A(Nodes[E.A]), B(Nodes[E.B]), P = FMath::Lerp(A, B, FMath::FRandRange(0.1, 0.9));
		const double D = FVector2D::Distance(P, FVector2D(Away));
		if (D < Min || D > Max) { continue; }
		Out_ = FVector(P, AZSSealMap::HeightAt(P.X, P.Y));
		OutYaw = FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X)) + (FMath::RandBool() ? 180.f : 0.f);
		return true;
	}
	return false;
}

void AZSStreetLife::Play(FZSPasser& P, int32 Clip, float Rate, float Blend)
{
	UAnimSequenceTransformProviderDataInstance* M = Movers.IsValidIndex(P.Body) ? Movers[P.Body].Get() : nullptr;
	if (!M || P.Track < 0) { return; }
	if (P.Clip == Clip)
	{
		if (FMath::Abs(P.Rate - Rate) > 0.04f) { P.Rate = Rate; M->SetPlayRate(P.Track, 0, Rate); }
		return;
	}
	P.Clip = Clip;
	P.Rate = Rate;
	FAnimSequenceTrackAutoPlayData D;
	D.SequenceIndex = Clip;
	D.Position = FMath::FRand() * M->GetSequencePlayLength(Clip);
	D.PlayRate = Rate;
	D.BlendTime = Blend;
	D.LoopMode = EAnimSequenceTrackLoopMode::Loop;
	M->SetAutoPlayData(P.Track, 0, D);
}

void AZSStreetLife::Send(FZSPasser& P, float DeltaSeconds)
{
	UInstancedSkinnedMeshComponent* C = Bodies.IsValidIndex(P.Body) ? Bodies[P.Body].Get() : nullptr;
	if (!C || P.Track < 0) { return; }
	FTransform Was;
	C->GetInstanceTransform(P.Id, Was, true);
	const FTransform Now(FRotator(0.f, P.Yaw - 90.f, 0.f), FVector(P.At, P.Z), Was.GetScale3D());
	C->SetInstanceTransforms(P.Id, Now, Was, true);
}

// ---- The people ---------------------------------------------------------------------------------------------------

void AZSStreetLife::TickPeople(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bLanes)
	{
		// (Across his sights, or a gunman's: down they go, as anybody does when rounds crack past. Where he will be in a third of a second counts as well.)
		bLanes = false;
		for (int32 i = 0; Lanes.Num() > 0 && i < Passers.Num(); ++i)
		{
			const FZSPasser& P = Passers[i];
			if (P.State == EZSStreet::Gone || P.Track < 0) { continue; }
			const double Yaw = FMath::DegreesToRadians(double(P.Yaw));
			if (InLane(P.At, 190.f) || (P.Speed > 60.f && InLane(P.At + FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)) * P.Speed * 0.4, 130.f))) { GetLow(i, FMath::FRandRange(4.f, 7.f)); }
		}
	}
	// (Round his team and the gunmen as well, not only round him.)
	TArray<FVector2D, TInlineAllocator<48>> Others;
	const APawn* Him = UGameplayStatics::GetPlayerPawn(this, 0);
	for (const APawn* One : TActorRange<APawn>(GetWorld())) { if (!One->IsHidden() && One != Him) { Others.Add(FVector2D(One->GetActorLocation())); } }
	Grid.Reset();
	for (int32 i = 0; i < Passers.Num(); ++i) { if (Passers[i].State != EZSStreet::Gone) { Grid.Add(CellOf(Passers[i].At), i); } }
	for (int32 i = 0; i < Passers.Num(); ++i)
	{
		FZSPasser& P = Passers[i];
		if (P.State == EZSStreet::Gone || P.Track < 0) { continue; }
		if (P.State == EZSStreet::Cower)
		{
			if (Now > P.Until) { P.State = P.To >= 0 ? EZSStreet::Flee : EZSStreet::Stand; P.Until = Now + 12.0; P.Clip = -1; }
			continue;
		}
		if (P.State == EZSStreet::Stand)
		{
			if (P.Clip < 0) { Play(P, Idle, 1.f); }
			continue;
		}
		if (P.State == EZSStreet::Flee && Now > P.Until) { P.State = EZSStreet::Walk; }
		const bool bRun = P.State == EZSStreet::Flee;
		FVector2D To = P.Goal - P.At;
		double D = To.Size();
		if (D < 55.0 && P.bDash)
		{
			// (Across the open and down again behind the next thing that stands there.)
			P.bDash = false;
			P.State = EZSStreet::Cower;
			P.Speed = 0.f;
			P.Until = Now + FMath::FRandRange(25.0, 70.0);
			if (P.To >= 0) { P.Goal = FVector2D(Nodes[P.To]) + FMath::RandPointInCircle(Nodes[P.To].Z); }
			Play(P, CowerClip, FMath::FRandRange(0.9f, 1.15f), 0.3f);
			continue;
		}
		if (D < 55.0)
		{
			const FVector2D Noise(0.0, 0.0);
			const FVector Shot = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() ? GetWorld()->GetAuthGameMode<AZSGameMode_Raid>()->LastShotFrom : FVector::ZeroVector;
			const FVector2D From(Shot);
			Choose(P, bRun ? &From : nullptr);
			To = P.Goal - P.At;
			D = To.Size();
		}
		float Want = bRun ? P.Pace * 2.7f : P.Pace;
		// (At the kerb: not before the cars have stopped. Running, he looks at nothing.)
		if (!bRun && Edges.IsValidIndex(P.Edge) && Edges[P.Edge].Sig >= 0 && FVector2D::DistSquared(P.At, FVector2D(Nodes[P.From])) < FMath::Square(Nodes[P.From].Z + 60.0) && !MayWalk(Edges[P.Edge].Sig)) { Want = 0.f; }
		FVector2D Dir = D > 1.0 ? To / D : FVector2D(1.0, 0.0);
		// Round whoever is in the way: a step to the side, and slower behind somebody slower.
		FVector2D Push(0.0, 0.0);
		auto Avoid = [&](const FVector2D& Other, double Room)
		{
			const FVector2D Off = P.At - Other;
			const double R2 = Off.SizeSquared();
			if (R2 > Room * Room || R2 < 0.01) { return; }
			const double R = FMath::Sqrt(R2), K = 1.0 - R / Room;
			Push += Off / R * K * 1.3;
			if (const double Ahead = -(Off | Dir) / R; Ahead > 0.5) { const FVector2D Side(-Dir.Y, Dir.X); Push += Side * (K * 0.9); }
		};
		const FIntPoint Cell = CellOf(P.At);
		for (int32 a = -1; a <= 1; ++a)
		{
			for (int32 b = -1; b <= 1; ++b)
			{
				for (auto It = Grid.CreateConstKeyIterator(Cell + FIntPoint(a, b)); It; ++It) { if (It.Value() != i) { Avoid(Passers[It.Value()].At, 85.0); } }
			}
		}
		for (const FVector2D& One : Others)
		{
			Avoid(One, 110.0);
			// (Round one of the team in good time as well: they brushed through a man on one knee in a doorway.)
			const FVector2D Off = P.At - One;
			if (const double R = Off.Size(); R > 0.1 && R < 220.0)
			{
				const FVector2D Side(-Dir.Y, Dir.X);
				const double Wide = Off | Side;
				if (-(Off | Dir) / R > 0.3 && FMath::Abs(Wide) < 80.0) { Push += Side * (Wide >= 0.0 ? 1.0 : -1.0) * (0.4 + (1.0 - R / 220.0) * 0.9); }
			}
		}
		// (A man with a rifle gets more room, and early: they walked up to his very face before they stepped aside. On the side they are on already.)
		if (Him)
		{
			const FVector2D Off = P.At - FVector2D(Him->GetActorLocation());
			if (const double R = Off.Size(); R > 0.1 && R < 300.0)
			{
				const double K = 1.0 - R / 300.0;
				Push += Off / R * (R < 130.0 ? 1.4 : 0.0);
				const FVector2D Side(-Dir.Y, Dir.X);
				const double Wide = Off | Side;
				if (-(Off | Dir) / R > 0.3 && FMath::Abs(Wide) < 95.0) { Push += Side * (Wide >= 0.0 ? 1.0 : -1.0) * (0.45 + K * 1.1); }
			}
		}
		FVector2D Step = Dir * Want + Push * 120.0;
		const double Most = FMath::Max(Want, 90.f);
		if (Step.SizeSquared() > Most * Most) { Step = Step.GetSafeNormal() * Most; }
		P.Speed = FMath::FInterpTo(P.Speed, float(Step.Size()), Dt, 6.f);
		const bool bMoves = P.Speed > 12.f;
		if (bMoves)
		{
			const FVector2D Go = Step.GetSafeNormal();
			P.At += Go * (P.Speed * Dt);
			P.Yaw = FMath::FixedTurn(P.Yaw, FMath::RadiansToDegrees(FMath::Atan2(Go.Y, Go.X)), Dt * (bRun ? 420.f : 240.f));
			P.Z = FMath::FInterpTo(P.Z, AZSSealMap::HeightAt(P.At.X, P.At.Y), Dt, 9.f);
			const int32 Clip = P.Speed > 230.f ? (i % 3 == 0 ? RunClip : FleeClip) : WalkClip;
			Play(P, Clip, FMath::Clamp(P.Speed / ClipPace[Clip], 0.5f, 1.7f));
		}
		else { Play(P, Idle, 1.f); }
		if (bMoves || !P.bStill) { Send(P, Dt); P.bStill = !bMoves; }
	}
}

int32 AZSStreetLife::CountNear(const FVector& Of, float Far) const
{
	int32 N = 0;
	for (const FZSPasser& P : Passers) { if (P.State != EZSStreet::Gone && FVector2D::DistSquared(P.At, FVector2D(Of)) < FMath::Square(double(Far))) { ++N; } }
	return N;
}

int32 AZSStreetLife::CountOpen(const FVector& Eye, float Far) const
{
	int32 N = 0;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCityOpen), false, UGameplayStatics::GetPlayerPawn(this, 0));
	for (const FZSPasser& P : Passers)
	{
		FHitResult Hit;
		if (P.State != EZSStreet::Gone && FVector2D::DistSquared(P.At, FVector2D(Eye)) < FMath::Square(double(Far)) && !GetWorld()->LineTraceSingleByChannel(Hit, Eye, FVector(P.At, P.Z + 110.0), ECC_Visibility, Q)) { ++N; }
	}
	return N;
}

void AZSStreetLife::Gather()
{
	// Four hundred people over sixteen streets is an empty street: those he cannot see, far off, walk into it again where he cannot see that either.
	const double Round = CVarCityGather.GetValueOnGameThread();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (Round <= 0.0 || Passers.Num() == 0 || !PC || !PC->PlayerCameraManager) { return; }
	const bool bAfraid = GetWorld()->GetTimeSeconds() - LastScare < 25.0;
	if (bAfraid && !Gulf()) { return; }
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(), LookDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	const FVector2D Heart = bMiddle ? Middle : FVector2D(Eye);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCityGather), false, PC->GetPawn());
	auto Seen = [&](const FVector2D& At, float Z)
	{
		const FVector Head(At, Z + 165.0), To = Head - Eye;
		if ((To.GetSafeNormal() | LookDir) < 0.5 && To.SizeSquared() > FMath::Square(3000.0)) { return false; }      // (behind him)
		FHitResult Hit;
		return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Head, ECC_Visibility, Q);
	};
	for (int32 k = 0; k < 6; ++k)
	{
		GatherAt = (GatherAt + 1) % Passers.Num();
		FZSPasser& P = Passers[GatherAt];
		if (P.State != EZSStreet::Walk || P.Track < 0 || FVector2D::Distance(P.At, Heart) < Round || Seen(P.At, P.Z)) { continue; }
		const int32 E = Edges.Num() > 0 ? FMath::RandHelper(Edges.Num()) : INDEX_NONE;
		if (E < 0 || Edges[E].Sig >= 0 || (bFought && Edges[E].Sig == -2)) { continue; }
		const double D = FVector2D::Distance((FVector2D(Nodes[Edges[E].A]) + FVector2D(Nodes[Edges[E].B])) * 0.5, Heart);
		if (D < 2500.0 || D > Round * 0.85) { continue; }
		if (bAfraid && FVector2D::Distance((FVector2D(Nodes[Edges[E].A]) + FVector2D(Nodes[Edges[E].B])) * 0.5, LastScareAt) < LastReach + 1000.0) { continue; }
		if (EmptyPeople > 0.f && FVector2D::Distance((FVector2D(Nodes[Edges[E].A]) + FVector2D(Nodes[Edges[E].B])) * 0.5, EmptyAt) < EmptyPeople + 3000.0) { continue; }
		const FZSPasser Was = P;
		Place(P, E, FMath::FRandRange(0.1f, 0.9f));
		P.Z = AZSSealMap::HeightAt(P.At.X, P.At.Y);
		if (Seen(P.At, P.Z)) { P = Was; continue; }
		if (UInstancedSkinnedMeshComponent* C = Bodies.IsValidIndex(P.Body) ? Bodies[P.Body].Get() : nullptr)
		{
			FTransform T;
			C->GetInstanceTransform(P.Id, T, true);
			const FTransform Now(FRotator(0.f, P.Yaw - 90.f, 0.f), FVector(P.At, P.Z), T.GetScale3D());
			C->SetInstanceTransforms(P.Id, Now, Now, true);
		}
		break;
	}
}

void AZSStreetLife::Shelter()
{
	// Kuwait: a hundred thousand people do not vanish when the shooting starts. They ran out of every street he fought in and a minute later
	// he had the city to himself. Those who have got away, or were never near, turn up where he is not looking: pressed down along a wall,
	// out of the line of fire, or running across the far end of a street. (The owner, 1 Jan 2027: a lot of people, a populated area.)
	const double Now = GetWorld()->GetTimeSeconds();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const int32 Most = CVarCityShelter.GetValueOnGameThread();
	if (!Gulf() || Most <= 0 || Now - LastScare > 25.0 || Passers.Num() == 0 || Edges.Num() == 0 || !PC || !PC->PlayerCameraManager) { return; }
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector2D Me(Eye);
	if (Now > ShelterCount)
	{
		ShelterCount = Now + 0.5;
		Down = Running = 0;
		for (const FZSPasser& P : Passers)
		{
			const double D = FVector2D::DistSquared(P.At, Me);
			Down += P.State == EZSStreet::Cower && D < FMath::Square(13000.0) ? 1 : 0;
			Running += P.State == EZSStreet::Flee && D < FMath::Square(13000.0) ? 1 : 0;
		}
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCityShelter), false, PC->GetPawn());
	// (Down the street he is fighting in, not only in the ones round the corner: counted there were forty near him, and he saw two. Seventy metres
	// off and more, somebody more against a wall is not seen to arrive - but through a glass he is.)
	const bool bGlass = PC->PlayerCameraManager->GetFOVAngle() < 60.f;
	for (int32 k = 0; k < 8; ++k)
	{
		const bool bDown = Down < Most;
		if (!bDown && Running >= Most / 2) { return; }
		// Somebody he will not miss: far off, and out of his sight.
		GatherAt = (GatherAt + 1) % Passers.Num();
		FZSPasser& P = Passers[GatherAt];
		if (P.State == EZSStreet::Gone || P.State == EZSStreet::Stand || P.Track < 0 || P.To < 0) { continue; }
		if (FVector2D::DistSquared(P.At, Me) < FMath::Square(P.State == EZSStreet::Cower ? 14500.0 : 13500.0) || SeenByHim(P.At, P.Z, 30000.f)) { continue; }
		const int32 E = FMath::RandHelper(Edges.Num());
		const FVector2D A(Nodes[Edges[E].A]), B(Nodes[Edges[E].B]), Mid = FMath::Lerp(A, B, FMath::FRandRange(0.1, 0.9));
		const double D = FVector2D::Distance(Mid, Me);
		if (Edges[E].Sig >= 0 || D < 1200.0 || D > 12500.0) { continue; }
		if (EmptyPeople > 0.f && FVector2D::Distance(Mid, EmptyAt) < EmptyPeople + 500.0) { continue; }
		if (bDown)
		{
			// (Against a wall, a hand's breadth off it, and looking along it.)
			const FVector2D Along = (B - A).GetSafeNormal(), Side = FVector2D(-Along.Y, Along.X) * (FMath::RandBool() ? 1.0 : -1.0);
			const FVector Chest(Mid, AZSSealMap::HeightAt(Mid.X, Mid.Y) + 80.0);
			FHitResult Wall;
			if (!GetWorld()->LineTraceSingleByChannel(Wall, Chest, Chest + FVector(Side * 900.0, 0.0), ECC_WorldStatic, Q) || Wall.bStartPenetrating || FMath::Abs(Wall.ImpactNormal.Z) > 0.3) { continue; }
			// (A wall, not the sandbags or a car somebody may have to shoot over: it goes on above a man's head.)
			if (const FVector Up(0.0, 0.0, 130.0), On = FVector(Side * 70.0, 0.0); !GetWorld()->LineTraceTestByChannel(Wall.ImpactPoint + Up - On, Wall.ImpactPoint + Up + On, ECC_WorldStatic, Q)) { continue; }
			const FVector2D At = FVector2D(Wall.ImpactPoint) + FVector2D(Wall.ImpactNormal).GetSafeNormal() * FMath::FRandRange(48.0, 75.0);
			const float Z = AZSSealMap::HeightAt(At.X, At.Y);
			if (InLane(At, 420.f)) { continue; }
			bool bFree = !SeenByHim(At, Z, bGlass ? 30000.f : 7000.f);
			if (FHitResult Between; bFree && k % 4 != 0 && GetWorld()->LineTraceSingleByChannel(Between, Eye, FVector(At, Z + 120.0), ECC_Visibility, Q)) { continue; }      // (three in four where he can see them, when he looks)
			for (const FZSPasser& O : Passers) { if (O.State != EZSStreet::Gone && FVector2D::DistSquared(O.At, At) < FMath::Square(70.0)) { bFree = false; break; } }
			// (Not beside a man with a rifle: whoever shoots at him would hit them.)
			for (const AZSRaidSoldier* One : TActorRange<AZSRaidSoldier>(GetWorld())) { if (bFree && One->IsFit() && FVector2D::DistSquared(FVector2D(One->GetActorLocation()), At) < FMath::Square(1400.0)) { bFree = false; } }
			if (!bFree) { continue; }
			P.bDash = false;
			P.Edge = E;
			P.From = Edges[E].A;
			P.To = Edges[E].B;
			P.Goal = B + FMath::RandPointInCircle(Nodes[P.To].Z);
			P.At = At;
			P.Z = Z;
			P.Yaw = float(FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X))) + (FMath::RandBool() ? 180.f : 0.f) + FMath::FRandRange(-35.f, 35.f);
			P.State = EZSStreet::Cower;
			P.Speed = 0.f;
			P.Until = Now + FMath::FRandRange(40.0, 90.0);
			P.Clip = -1;
			Play(P, CowerClip, FMath::FRandRange(0.9f, 1.15f), 0.f);
			++Down;
		}
		else
		{
			if (Edges[E].Sig == -2) { continue; }
			const FZSPasser Was = P;
			Place(P, E, FMath::FRandRange(0.1f, 0.9f));
			P.Z = AZSSealMap::HeightAt(P.At.X, P.At.Y);
			if (SeenByHim(P.At, P.Z, 30000.f)) { P = Was; continue; }
			P.State = EZSStreet::Flee;
			P.Until = Now + FMath::FRandRange(18.0, 34.0);
			P.Speed = P.Pace * 2.5f;
			++Running;
		}
		if (UInstancedSkinnedMeshComponent* C = Bodies.IsValidIndex(P.Body) ? Bodies[P.Body].Get() : nullptr)
		{
			FTransform T;
			C->GetInstanceTransform(P.Id, T, true);
			const FTransform There(FRotator(0.f, P.Yaw - 90.f, 0.f), FVector(P.At, P.Z), T.GetScale3D());
			C->SetInstanceTransforms(P.Id, There, There, true);
		}
		return;
	}
}

void AZSStreetLife::Line()
{
	// (The ways the people walk go round the blocks and never along the avenue itself: counted there were sixty in plain sight of him, every one
	// in the square behind his back, and nobody on the pavements he fought along.)
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const int32 Most = CVarCityShelter.GetValueOnGameThread(), Runs = Most / 14;
	if (Most <= 0 || LineFrom == LineTo || Passers.Num() == 0 || !PC || !PC->PlayerCameraManager) { return; }
	const double Now = GetWorld()->GetTimeSeconds(), Long = FVector2D::Distance(LineFrom, LineTo);
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector2D Me(Eye), Fwd = (LineTo - LineFrom) / Long, Across(-Fwd.Y, Fwd.X);
	const double Mine = bLineFill ? 0.0 : (Me - LineFrom) | Fwd;
	if (!bLineFill && (FMath::Abs((Me - LineFrom) | Across) > 6000.0 || Mine > Long + 3000.0)) { return; }
	auto OnLine = [&](const FZSPasser& P)
	{
		const double Along = (P.At - LineFrom) | Fwd;
		return (P.State == EZSStreet::Cower || P.bDash) && FMath::Abs((P.At - LineFrom) | Across) < 2600.0 && Along > Mine - 4000.0 && Along < Mine + 13000.0;
	};
	if (Now > LineNext)
	{
		LineNext = Now + 0.5;
		LineAt = LineRuns = 0;
		for (const FZSPasser& P : Passers) { if (OnLine(P)) { ++LineAt; LineRuns += P.bDash ? 1 : 0; } }
	}
	const bool bGlass = PC->PlayerCameraManager->GetFOVAngle() < 60.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCityLine), false, PC->GetPawn());
	const bool bFill = bLineFill;
	if (bFill && (LineAt >= Most || ++LineTries > 40)) { bLineFill = false; UE_LOG(LogZS, Log, TEXT("Street: %d people along the avenue before he comes."), LineAt); }      // (the walls are not there yet in the first frame)
	for (int32 k = 0; k < (bFill ? 150 : 6) && LineAt < Most; ++k)
	{
		GatherAt = (GatherAt + 1) % Passers.Num();
		FZSPasser& P = Passers[GatherAt];
		if (P.State == EZSStreet::Gone || P.State == EZSStreet::Stand || P.Track < 0 || P.To < 0 || OnLine(P)) { continue; }
		if (!bFill && (FVector2D::DistSquared(P.At, Me) < FMath::Square(7000.0) || SeenByHim(P.At, P.Z, 30000.f))) { continue; }
		const double Along = FMath::FRandRange(FMath::Max(0.0, Mine - 3000.0), FMath::Min(Long, Mine + 12500.0));
		const FVector2D Mid = LineFrom + Fwd * Along, Side = Across * (FMath::RandBool() ? 1.0 : -1.0);
		const FVector Chest(Mid, AZSSealMap::HeightAt(Mid.X, Mid.Y) + 75.0);
		FHitResult Wall;
		if (!GetWorld()->LineTraceSingleByChannel(Wall, Chest, Chest + FVector(Side * 3200.0, 0.0), ECC_WorldStatic, Q) || Wall.bStartPenetrating || FMath::Abs(Wall.ImpactNormal.Z) > 0.3) { continue; }
		if (Cast<APawn>(Wall.GetActor())) { continue; }
		if (const FVector Up(0.0, 0.0, 130.0), On = FVector(Side * 70.0, 0.0); !GetWorld()->LineTraceTestByChannel(Wall.ImpactPoint + Up - On, Wall.ImpactPoint + Up + On, ECC_WorldStatic, Q)) { continue; }
		const FVector2D At = FVector2D(Wall.ImpactPoint) + FVector2D(Wall.ImpactNormal).GetSafeNormal() * FMath::FRandRange(50.0, 80.0);
		const float Z = AZSSealMap::HeightAt(At.X, At.Y);
		// (What stands in the road is for whoever has to fight there: nearly all of them keep to the shop fronts.)
		if (FMath::Abs((At - LineFrom) | Across) < 750.0) { continue; }
		if (!bFill && SeenByHim(At, Z, bGlass ? 30000.f : 5500.f)) { continue; }
		bool bFree = true;
		for (const FZSPasser& O : Passers) { if (O.State != EZSStreet::Gone && FVector2D::DistSquared(O.At, At) < FMath::Square(85.0)) { bFree = false; break; } }
		for (const AZSRaidSoldier* One : TActorRange<AZSRaidSoldier>(GetWorld())) { if (bFree && One->IsFit() && FVector2D::DistSquared(FVector2D(One->GetActorLocation()), At) < FMath::Square(1400.0)) { bFree = false; } }
		if (!bFree || InLane(At, 420.f)) { continue; }
		const int32 Node = NearestOpenNode(FVector(At, Z));
		if (Node < 0) { continue; }
		// (One in four runs for it, away from him along the pavement, if nothing stands in the way of it.)
		FVector2D Dash = FVector2D::ZeroVector;
		bool bDash = false;
		if (!bFill && LineRuns < Runs && Along > Mine + 800.0)
		{
			Dash = At + FVector2D(Wall.ImpactNormal).GetSafeNormal() * 110.0 + Fwd * FMath::FRandRange(2600.0, 5200.0);
			const FVector A0(At + FVector2D(Wall.ImpactNormal).GetSafeNormal() * 60.0, Z + 60.0), B0(Dash, AZSSealMap::HeightAt(Dash.X, Dash.Y) + 60.0);
			FHitResult Way;
			bDash = !GetWorld()->SweepSingleByChannel(Way, A0, B0, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(32.f), Q);
		}
		P.From = P.To = Node;
		P.Goal = bDash ? Dash : FVector2D(Nodes[Node]) + FMath::RandPointInCircle(Nodes[Node].Z);
		P.bDash = bDash;
		P.At = At;
		P.Z = Z;
		P.Yaw = float(FMath::RadiansToDegrees(FMath::Atan2(Fwd.Y, Fwd.X))) + (FMath::RandBool() ? 180.f : 0.f) + FMath::FRandRange(-40.f, 40.f);
		P.State = bDash ? EZSStreet::Flee : EZSStreet::Cower;
		P.Speed = bDash ? P.Pace * 2.5f : 0.f;
		P.Until = Now + (bDash ? 30.0 : FMath::FRandRange(60.0, 160.0));
		P.Clip = -1;
		if (bDash) { ++LineRuns; } else { Play(P, CowerClip, FMath::FRandRange(0.85f, 1.2f), 0.f); }
		++LineAt;
		if (UInstancedSkinnedMeshComponent* C = Bodies.IsValidIndex(P.Body) ? Bodies[P.Body].Get() : nullptr)
		{
			FTransform T;
			C->GetInstanceTransform(P.Id, T, true);
			const FTransform There(FRotator(0.f, P.Yaw - 90.f, 0.f), FVector(P.At, P.Z), T.GetScale3D());
			C->SetInstanceTransforms(P.Id, There, There, true);
		}
		if (!bFill) { return; }
	}
}

bool AZSStreetLife::SeenByHim(const FVector2D& At, float Z, float Far) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) { return false; }
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(), Head(At, Z + 150.0), To = Head - Eye;
	if (To.SizeSquared() > FMath::Square(double(Far))) { return false; }
	if ((To.GetSafeNormal() | PC->PlayerCameraManager->GetCameraRotation().Vector()) < 0.45 && To.SizeSquared() > FMath::Square(1500.0)) { return false; }
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSCityEmpty), false, PC->GetPawn());
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Head, ECC_Visibility, Q);
}

void AZSStreetLife::Empty(const FVector& Round, float ClearOfPeople, float Traffic)
{
	EmptyAt = FVector2D(Round);
	EmptyPeople = ClearOfPeople;
	EmptyCars = Traffic;
	EmptyNext = 0;
}

int32 AZSStreetLife::CountInside() const
{
	int32 N = 0;
	for (const FZSPasser& P : Passers) { N += P.State != EZSStreet::Gone && FVector2D::DistSquared(P.At, EmptyAt) < FMath::Square(double(EmptyPeople)) ? 1 : 0; }
	return N;
}

void AZSStreetLife::TickEmpty()
{
	if (EmptyPeople <= 0.f && EmptyCars <= 0.f) { return; }
	// (Forty a frame: one line of sight each at the most, and only for those inside it.)
	const int32 All = Passers.Num() + Cars.Num();
	for (int32 k = 0; k < FMath::Min(40, All); ++k)
	{
		EmptyNext = (EmptyNext + 1) % All;
		if (EmptyNext < Passers.Num())
		{
			FZSPasser& P = Passers[EmptyNext];
			if (P.State == EZSStreet::Gone || FVector2D::DistSquared(P.At, EmptyAt) > FMath::Square(double(EmptyPeople)) || SeenByHim(P.At, P.Z, 15000.f)) { continue; }
			P.State = EZSStreet::Gone;
			if (Bodies.IsValidIndex(P.Body) && Bodies[P.Body]) { Bodies[P.Body]->SetInstanceTransform(P.Id, FTransform(FVector(P.At, -9000.0)), true); }
			continue;
		}
		const int32 i = EmptyNext - Passers.Num();
		FZSStreetCar& C = Cars[i];
		if (C.bGone || FVector2D::DistSquared(C.At, EmptyAt) > FMath::Square(double(EmptyCars)) || SeenByHim(C.At, 0.f, 20000.f)) { continue; }
		C.bGone = true;
		C.V = 0.f;
		C.At = FVector2D(1.e6, 1.e6 + i * 1000.0);
		if (CarMesh.IsValidIndex(i) && CarMesh[i]) { CarMesh[i]->SetVisibility(false); CarMesh[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	}
}

void AZSStreetLife::TickBodies()
{
	// The twenty nearest have something to bump into.
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Me) { return; }
	const FVector2D My(Me->GetActorLocation());
	TArray<TPair<double, int32>, TInlineAllocator<64>> Near;
	for (int32 i = 0; i < Passers.Num(); ++i)
	{
		const double D = FVector2D::DistSquared(Passers[i].At, My);
		if (Passers[i].State != EZSStreet::Gone && D < FMath::Square(600.0) && D > FMath::Square(46.0)) { Near.Emplace(D, i); }
	}
	Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	// (Round 11: a frightened man on his knees was an invisible wall. Lean on him and he shuffles aside; if he has nowhere to go, you get by.)
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector2D Want = FVector2D(Me->GetLastMovementInputVector());
	int32 Leans = INDEX_NONE;
	if (Near.Num() > 0 && Near[0].Key < FMath::Square(84.0) && Want.SizeSquared() > 0.04 && (Want.GetSafeNormal() | (Passers[Near[0].Value].At - My).GetSafeNormal()) > 0.35) { Leans = Near[0].Value; }
	if (Leans != LeanOn) { LeanOn = Leans; LeanSince = Now; }
	else if (Leans != INDEX_NONE && Now - LeanSince > 0.2)
	{
		const FVector2D Dir = Want.GetSafeNormal(), Side(-Dir.Y, Dir.X), To = Passers[Leans].At - My;
		const FVector2D Step = Side * ((To | Side) >= 0.0 ? 5.0 : -5.0);
		FHitResult Wall;
		const FVector At(Passers[Leans].At, Passers[Leans].Z + 89.0);
		if (!GetWorld()->SweepSingleByObjectType(Wall, At, At + FVector(Step * 4.0, 0.0), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(24.f))) { Passers[Leans].At += Step; }
		if (Now - LeanSince > 0.8) { PastMan = Leans; PastUntil = Now + 1.6; }
	}
	if (Now < PastUntil) { Near.RemoveAll([this](const TPair<double, int32>& N) { return N.Value == PastMan; }); }
	// (His own men and theirs steer round the crowd by themselves: they never run on the spot against it.)
	if (Now > FreeIn)
	{
		FreeIn = Now + 1.0;
		for (TActorIterator<AZSRaidSoldier> It(GetWorld()); It; ++It)
		{
			if (Freed.Contains(*It) || !It->GetCapsuleComponent()) { continue; }
			Freed.Add(*It);
			for (UCapsuleComponent* C : Solid) { It->GetCapsuleComponent()->IgnoreComponentWhenMoving(C, true); }
		}
	}
	for (int32 k = 0; k < Solid.Num(); ++k)
	{
		const FVector At = Near.IsValidIndex(k) ? FVector(Passers[Near[k].Value].At, Passers[Near[k].Value].Z + 89.0) : FVector(0.f, 0.f, -5000.f - 300.f * k);
		Solid[k]->SetWorldLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AZSStreetLife::Scare(const FVector& From, float Reach)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Reach < 2500.f)
	{
		// (A quiet one, heard by those beside it only: it does not stand for the fight that empties a quarter.)
		if (Now - LastQuiet < 0.4) { return; }
		LastQuiet = Now;
	}
	else
	{
		if (Now - LastScare < 0.4) { return; }
		LastScare = Now;
		LastScareAt = FVector2D(From);
		LastReach = Reach;
		bFought = true;
	}
	const FVector2D F(From);
	for (int32 i = 0; i < Passers.Num(); ++i)
	{
		FZSPasser& P = Passers[i];
		const double D = FVector2D::Distance(P.At, F);
		if (P.State == EZSStreet::Gone || D > Reach || (Reach < 2500.f && FMath::Abs(P.Z - From.Z) > 700.0)) { continue; }      // (a quiet gun up on a roof is not heard in the street)
		const bool bNew = P.State != EZSStreet::Flee && P.State != EZSStreet::Cower;
		if (P.State == EZSStreet::Cower) { P.Until = FMath::Max(P.Until, Now + 8.0); continue; }
		P.Until = Now + 22.0 + 14.0 * (i % 7) / 7.0;
		if (!bNew) { continue; }
		// (Three in ten go down where they are; whoever stood at a stall or a door has no way mapped out for him but the nearest.)
		const bool bInTheWay = P.From >= 0 && P.To >= 0 && Out.IsValidIndex(P.From) && Out[P.From].ContainsByPredicate([&](int32 E) { return Edges[E].Sig == -2 && (Edges[E].A == P.To || Edges[E].B == P.To); });
		if (!bInTheWay && (i * 7 + int32(Now)) % 10 < 3)
		{
			P.State = EZSStreet::Cower;
			P.Speed = 0.f;
			Play(P, CowerClip, FMath::FRandRange(0.9f, 1.15f), 0.3f);
			continue;
		}
		if (P.To < 0)
		{
			// (The nearest he can get to: straight for the nearest one, half the market ran through its own walls.)
			P.To = NearestOpenNode(FVector(P.At, P.Z));
			if (P.To < 0)
			{
				P.State = EZSStreet::Cower;
				P.Speed = 0.f;
				Play(P, CowerClip, FMath::FRandRange(0.9f, 1.15f), 0.3f);
				continue;
			}
			P.From = P.To;
			P.Goal = FVector2D(Nodes[P.To]) + FMath::RandPointInCircle(Nodes[P.To].Z);
		}
		else if (P.From >= 0 && FVector2D::Distance(FVector2D(Nodes[P.To]), F) < FVector2D::Distance(FVector2D(Nodes[P.From]), F))
		{
			Swap(P.From, P.To);      // (not toward it: back the way he came)
			P.Goal = FVector2D(Nodes[P.To]) + FMath::RandPointInCircle(Nodes[P.To].Z);
		}
		P.State = EZSStreet::Flee;
	}
	for (FZSStreetCar& C : Cars) { if (FVector2D::Distance(C.At, F) < Reach * 0.5) { C.ScaredUntil = Now + 9.0; } }
}

// ---- Rounds -------------------------------------------------------------------------------------------------------

bool AZSStreetLife::TraceBody(const FVector& From, const FVector& Direction, float Distance, FHitResult& OutHit, int32& OutWho, const TArray<int32>* Skip) const
{
	double Best = Distance;
	OutWho = INDEX_NONE;
	for (int32 i = 0; i < Passers.Num(); ++i)
	{
		const FZSPasser& P = Passers[i];
		if (P.State == EZSStreet::Gone || P.Track < 0 || (Skip && Skip->Contains(i))) { continue; }
		const FVector Mid(P.At, P.Z + 85.0);
		const double Along = (Mid - From) | Direction;
		if (Along < 0.0 || Along > Best + 100.0 || FVector::DistSquared(From + Direction * Along, Mid) > FMath::Square(105.0)) { continue; }
		// (A body from the knee to the neck, and a head.)
		const bool bLow = P.State == EZSStreet::Cower;
		const FVector Foot(P.At, P.Z + 20.0), Top(P.At, P.Z + (bLow ? 70.0 : 138.0));
		FVector On, Off;
		FMath::SegmentDistToSegmentSafe(From, From + Direction * Best, Foot, Top, On, Off);
		const FVector Head(P.At, P.Z + (bLow ? 88.0 : 162.0));
		const FVector ToHead = FMath::ClosestPointOnSegment(Head, From, From + Direction * Best);
		const bool bBody = FVector::DistSquared(On, Off) < FMath::Square(17.0), bHead = FVector::DistSquared(ToHead, Head) < FMath::Square(10.0);
		if (!bBody && !bHead) { continue; }
		const double D = FVector::Dist(From, bBody ? On : ToHead);
		if (D < Best) { Best = D; OutWho = i; }
	}
	if (OutWho == INDEX_NONE) { return false; }
	OutHit = FHitResult();
	OutHit.bBlockingHit = true;
	OutHit.Distance = float(Best);
	OutHit.Location = OutHit.ImpactPoint = From + Direction * Best;
	OutHit.Normal = OutHit.ImpactNormal = -Direction;
	OutHit.TraceStart = From;
	OutHit.TraceEnd = From + Direction * Distance;
	return true;
}

void AZSStreetLife::GetLow(int32 Who, float Seconds)
{
	if (!Passers.IsValidIndex(Who)) { return; }
	FZSPasser& P = Passers[Who];
	if (P.State == EZSStreet::Gone || P.Track < 0) { return; }
	P.Until = FMath::Max(P.State == EZSStreet::Cower ? P.Until : 0.0, GetWorld()->GetTimeSeconds() + Seconds);
	if (P.State == EZSStreet::Cower) { return; }
	P.State = EZSStreet::Cower;
	P.bDash = false;
	P.Speed = 0.f;
	Play(P, CowerClip, FMath::FRandRange(0.95f, 1.15f), 0.18f);
}

bool AZSStreetLife::InLane(const FVector2D& P, float Margin) const
{
	for (const FLane& L : Lanes)
	{
		const FVector2D AB = L.B - L.A;
		const double T = FMath::Clamp(((P - L.A) | AB) / FMath::Max(1.0, AB.SizeSquared()), 0.0, 1.0);
		if (FVector2D::DistSquared(P, L.A + AB * T) < FMath::Square(double(Margin))) { return true; }
	}
	return false;
}

bool AZSStreetLife::InLine(const FVector& From, const FVector& To, float Margin) const
{
	for (const FZSPasser& P : Passers)
	{
		if (P.State == EZSStreet::Gone) { continue; }
		const FVector Chest(P.At, P.Z + 115.0);
		if (FMath::PointDistToSegmentSquared(Chest, From, To) < FMath::Square(Margin)) { return true; }
	}
	return false;
}

void AZSStreetLife::Strike(int32 Who, const FVector& Direction, AController* By, AActor* With)      // (500: he falls - unless it is a stray of the leader's, which TakeDamage makes a wound)
{
	if (!Passers.IsValidIndex(Who) || Passers[Who].State == EZSStreet::Gone) { return; }
	FZSPasser& P = Passers[Who];
	P.State = EZSStreet::Gone;
	if (Bodies[P.Body]) { Bodies[P.Body]->SetInstanceTransform(P.Id, FTransform(FVector(P.At, -9000.0)), true); }
	const FTransform At(FRotator(0.f, P.Yaw, 0.f), FVector(P.At, P.Z + 92.0));
	AZSRaidCivilian* C = GetWorld()->SpawnActorDeferred<AZSRaidCivilian>(AZSRaidCivilian::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!C) { return; }
	C->Home = FVector(P.At, P.Z);
	C->HomeYaw = P.Yaw;
	C->Look = P.Body % People + (Gulf() ? 200 : 0);
	C->Cloth = AZSRaidCivilian::ShadeOf(P.Body / People);
	C->bStays = true;
	C->FinishSpawning(At);
	FPointDamageEvent E;
	E.Damage = 500.f;
	E.ShotDirection = Direction;
	E.HitInfo.ImpactPoint = At.GetLocation() + FVector(0.0, 0.0, 30.0);
	C->TakeDamage(500.f, E, By, With);
}

bool AZSStreetLife::Someone(const FVector& From, int32 K, FVector& At, float& Yaw) const
{
	TArray<TPair<double, int32>> By;
	for (int32 i = 0; i < Passers.Num(); ++i) { if (Passers[i].State == EZSStreet::Walk) { By.Emplace(FVector2D::DistSquared(Passers[i].At, FVector2D(From)), i); } }
	By.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	if (!By.IsValidIndex(K)) { return false; }
	const auto& P = Passers[By[K].Value];
	At = FVector(P.At, P.Z);
	Yaw = P.Yaw;
	FTransform Now;
	if (Bodies[P.Body]) { Bodies[P.Body]->GetInstanceTransform(P.Id, Now, true); }
	UE_LOG(LogZS, Log, TEXT("Street: person %d, body %d: stands at %.1f, the ground there %.1f, drawn at %.1f; %.0f cm a second, clip track %d at rate %.2f."), By[K].Value, P.Body, P.Z, AZSSealMap::HeightAt(P.At.X, P.At.Y), Now.GetLocation().Z, P.Speed, P.Track, P.Rate);
	return true;
}

void AZSStreetLife::Burst(const FVector& At, float Radius, AController* By, AActor* With)
{
	// (Half the radius: a passer-by falls or he does not. And a dozen at the most, each is a body to make.)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSStreetBurst), false, With);
	int32 Hurt = 0;
	for (int32 i = 0; i < Passers.Num() && Hurt < 12; ++i)
	{
		const FZSPasser& P = Passers[i];
		const FVector Chest(P.At, P.Z + 110.0);
		if (P.State == EZSStreet::Gone || P.Track < 0 || FVector::Dist(At, Chest) > Radius * 0.55f) { continue; }
		FHitResult Wall;
		if (GetWorld()->LineTraceSingleByChannel(Wall, At + FVector(0.0, 0.0, 20.0), Chest, ECC_WorldStatic, Q) && !Cast<APawn>(Wall.GetActor())) { continue; }
		++Hurt;
		Strike(i, (Chest - At).GetSafeNormal(), By, With);
	}
	Scare(At, 9000.f);
}

// ---- The cars -----------------------------------------------------------------------------------------------------

void AZSStreetLife::Where(const FLoop& L, float S, FVector2D& Out_, FVector2D& Fwd) const
{
	S = FMath::Fmod(S + L.Len, L.Len);
	const int32 i = FMath::Clamp(Algo::UpperBound(L.At, S) - 1, 0, L.P.Num() - 1);
	const FVector2D A = L.P[i], B = L.P[(i + 1) % L.P.Num()];
	Fwd = (B - A).GetSafeNormal();
	Out_ = A + Fwd * (S - L.At[i]);
}

bool AZSStreetLife::InRoad(const FVector& P, float Margin) const
{
	const FVector2D Q(P);
	const double Far = FMath::Square(150.0 + Margin);
	for (const FLoop& L : Loops)
	{
		for (int32 i = 0; i < L.P.Num(); ++i)
		{
			const FVector2D A = L.P[i], AB = L.P[(i + 1) % L.P.Num()] - A;
			const double T = FMath::Clamp(((Q - A) | AB) / FMath::Max(1.0, AB.SizeSquared()), 0.0, 1.0);
			if (FVector2D::DistSquared(Q, A + AB * T) < Far) { return true; }
		}
	}
	return false;
}

void AZSStreetLife::TickCars(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	TArray<FVector2D, TInlineAllocator<16>> Feet;      // (the player and his men, whom they do not run over)
	for (const APawn* P : TActorRange<APawn>(GetWorld())) { if (P->GetActorLocation().Z > -200.f && !P->GetAttachParentActor()) { Feet.Add(FVector2D(P->GetActorLocation())); } }
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		FZSStreetCar& C = Cars[i];
		if (C.bGone) { continue; }
		const FLoop& L = Loops[C.Loop];
		// What is ahead, looked at seven times a second by each in turn.
		if ((GFrameCounter + i) % 8 == 0 || C.At.IsZero())
		{
			C.Gap = 1.e6f;
			const FVector2D Side(-C.Fwd.Y, C.Fwd.X);
			auto See = [&](const FVector2D& P, float Wide, float Their)
			{
				const FVector2D O = P - C.At;
				const float F = float(O | C.Fwd), R = float(FMath::Abs(O | Side));
				if (F > 0.f && R < Wide) { C.Gap = FMath::Min(C.Gap, F - C.Half - Their); }
			};
			if (Now > C.PushUntil) { for (int32 k = 0; k < Cars.Num(); ++k) { if (k != i) { See(Cars[k].At, 165.f, FVector2D::DotProduct(Cars[k].Fwd, C.Fwd) > 0.7 ? Cars[k].Half : 110.f); } } }
			// (Pulling in, his nose points at the pavement: only those who are truly in the road before him.)
			const bool bIn = i == Hired && HiredStop >= 0.f && HiredLeft() < 1500.f;
			for (const FVector2D& P : Feet) { if (i != Hired || HiredStop < 0.f) { See(P, 170.f, 120.f); } }      // (the man who waits unseen where the ride will end is no reason to brake)
			for (int32 a = -4; a <= 4; ++a)
			{
				for (int32 b = -4; b <= 4; ++b) { for (auto It = Grid.CreateConstKeyIterator(CellOf(C.At) + FIntPoint(a, b)); It; ++It) { if (!bIn || FVector2D::DistSquared(Passers[It.Value()].At, C.At) < FMath::Square(C.Half + 190.f)) { See(Passers[It.Value()].At, bIn ? 92.f : 130.f, bIn ? 20.f : 100.f); } } }
			}
			if (i == Hired) { GreenSig = -1; }
			for (const TPair<float, int32>& St : L.Stops)
			{
				const float To = FMath::Fmod(St.Key - C.Half - C.S + 2.f * L.Len, L.Len);
				if (To < 3000.f && !Green(St.Value, 1.5f)) { C.Gap = FMath::Min(C.Gap, To + 150.f); }
				if (i == Hired && (To < 5500.f || To > L.Len - 1600.f)) { if (To < 5500.f || GreenSig < 0) { GreenSig = St.Value; } }
			}
		}
		else { C.Gap -= C.V * Dt; }
		float Want = C.Want;
		if (i == Hired && HiredStop >= 0.f) { Want = FMath::Min(Want, FMath::Sqrt(FMath::Max(0.f, 2.f * 210.f * (HiredLeft() - 2.f)))); }
		// (Round a corner at a walking pace; as much as he can stop from.)
		FVector2D Ahead, AheadFwd;
		Where(L, C.S + 500.f, Ahead, AheadFwd);
		if ((AheadFwd | C.Fwd) < 0.97) { Want = FMath::Min(Want, 340.f); }
		Want = FMath::Min(Want, FMath::Sqrt(FMath::Max(0.f, 2.f * 260.f * (C.Gap - 160.f))));
		if (Now < C.ScaredUntil) { Want = 0.f; }
		C.V = Want > C.V ? FMath::Min(Want, C.V + 190.f * Dt) : FMath::Max(Want, C.V - 620.f * Dt);
		if (C.V > 20.f) { C.StoppedSince = Now; }
		else if (Now - C.StoppedSince > Cycle + 8.0) { C.PushUntil = Now + 4.0; C.StoppedSince = Now; }      // (two who wait for each other)
		if (C.V < 1.f && !C.At.IsZero()) { continue; }
		C.S = FMath::Fmod(C.S + C.V * Dt, L.Len);
		// (Carried by both its axles: the middle of two points on the line.)
		FVector2D A, B, F;
		Where(L, C.S + C.Half * 0.62f, A, F);
		Where(L, C.S - C.Half * 0.62f, B, F);
		C.At = (A + B) * 0.5;
		C.Fwd = (A - B).GetSafeNormal();
		if (i == Hired) { PullIn(C, L); }
		ShowCar(i);
	}
}

void AZSStreetLife::ShowCar(int32 i)
{
	const FZSStreetCar& C = Cars[i];
	const FRotator Turn(0.f, FMath::RadiansToDegrees(FMath::Atan2(C.Fwd.Y, C.Fwd.X)), 0.f);
	if (i == Hired)
	{
		if (AActor* A = HiredCar.Get()) { A->SetActorLocationAndRotation(FVector(C.At, 0.0), Turn); }
		return;
	}
	if (!CarMesh[i]) { return; }
	const bool bCube = CarMesh[i]->GetComponentScale().X > 2.f;
	CarMesh[i]->SetWorldLocationAndRotation(FVector(C.At, bCube ? 72.0 : 0.0), Turn);
}

namespace
{
	// The kerb is two metres to the right of where they drive, and he takes ten to get there; the same out again.
	constexpr float KerbOff = 205.f, PullLong = 1000.f, PullFlat = 130.f;
	float PullAt(float Along) { return KerbOff * FMath::SmoothStep(0.f, 1.f, 1.f - FMath::Clamp((FMath::Abs(Along) - PullFlat) / PullLong, 0.f, 1.f)); }
}

// ---- The team's taxi ----------------------------------------------------------------------------------------------

bool AZSStreetLife::Hire(AActor* Car, float Half, const FVector& Near, float RunUp, float Pace, FVector& OutStop, float& OutYaw)
{
	// The kerb nearest to there, on the cars' right, on a straight and with nobody parked at it.
	TArray<FVector2D> Kerb;
	for (const UInstancedStaticMeshComponent* I : Parked)
	{
		for (int32 k = 0; I && k < I->GetInstanceCount(); ++k) { FTransform T; I->GetInstanceTransform(k, T, true); Kerb.Add(FVector2D(T.GetLocation())); }
	}
	int32 Best = INDEX_NONE;
	float BestS = 0.f;
	double BestD = 1.e18;
	for (int32 l = 0; l < Loops.Num(); ++l)
	{
		const FLoop& L = Loops[l];
		if (L.Len < RunUp + 2000.f) { continue; }
		for (float S = 0.f; S < L.Len; S += 50.f)
		{
			FVector2D P, F, A, B, FA, FB;
			Where(L, S, P, F);
			const FVector2D Right(-F.Y, F.X), O = FVector2D(Near) - P;
			if ((O | Right) < 150.0 || O.SizeSquared() > FMath::Square(4000.0)) { continue; }
			Where(L, S - 1150.f, A, FA);
			Where(L, S + 900.f, B, FB);
			double D = O.Size() + ((FA | F) < 0.999 || (FB | F) < 0.999 ? 6000.0 : 0.0);
			for (const FVector2D& K : Kerb) { const FVector2D Q = K - P; if (FMath::Abs(Q | F) < 950.0 && (Q | Right) > 0.0 && (Q | Right) < 480.0) { D += 3000.0; } }
			// (Nor on a crossing, nor where a red light would hold him a length short of it.)
			for (const TPair<float, int32>& St : L.Stops) { const float Past = FMath::Fmod(S - St.Key + 700.f + 2.f * L.Len, L.Len) - 700.f; if (Past < 1900.f) { D += 9000.0; } }
			if (D < BestD) { BestD = D; Best = l; BestS = S; }
		}
	}
	if (Best == INDEX_NONE) { return false; }
	const FLoop& L = Loops[Best];
	float From = FMath::Fmod(BestS - RunUp + 2.f * L.Len, L.Len);
	for (int32 Try = 0; Try < 12; ++Try)
	{
		FVector2D P, F;
		Where(L, From, P, F);
		if (!Cars.ContainsByPredicate([&](const FZSStreetCar& C) { return !C.bGone && FVector2D::DistSquared(C.At, P) < FMath::Square(1000.0); })) { break; }
		From = FMath::Fmod(From + 400.f, L.Len);
	}
	Hired = Cars.Num();
	FZSStreetCar& C = Cars.AddDefaulted_GetRef();
	CarMesh.Add(nullptr);
	C.Loop = Best;
	C.S = From;
	C.Want = Pace;
	C.V = Pace * 0.8f;
	C.Half = Half;
	C.StoppedSince = GetWorld()->GetTimeSeconds();
	HiredStop = BestS;
	HiredCar = Car;
	FVector2D P, F;
	Where(L, BestS, P, F);
	OutStop = FVector(P + FVector2D(-F.Y, F.X) * KerbOff, 0.0);
	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(F.Y, F.X));
	UE_LOG(LogZS, Log, TEXT("City: the taxi drives round %d, %.0f m to the kerb at %s."), Best, HiredLeft() / 100.f, *OutStop.ToCompactString());
	return true;
}

void AZSStreetLife::PullIn(FZSStreetCar& C, const FLoop& L) const
{
	if (HiredStop < 0.f) { return; }
	float D = FMath::Fmod(C.S - HiredStop + 2.f * L.Len, L.Len);
	D = D > L.Len * 0.5f ? D - L.Len : D;
	const float A = PullAt(D), Slope = (PullAt(D + 20.f) - PullAt(D - 20.f)) / 40.f;
	const FVector2D Right(-C.Fwd.Y, C.Fwd.X);
	C.At += Right * A;
	C.Fwd = (C.Fwd + Right * Slope).GetSafeNormal();
}

float AZSStreetLife::HiredLeft() const
{
	if (!Cars.IsValidIndex(Hired) || HiredStop < 0.f) { return 0.f; }
	const float Len = Loops[Cars[Hired].Loop].Len, D = FMath::Fmod(HiredStop - Cars[Hired].S + 2.f * Len, Len);
	return D > Len - 400.f ? 0.f : D;      // (a hand's breadth over is there, not all the way round)
}

void AZSStreetLife::HiredJump()
{
	if (!Cars.IsValidIndex(Hired) || HiredStop < 0.f) { return; }
	FZSStreetCar& C = Cars[Hired];
	const FLoop& L = Loops[C.Loop];
	C.S = HiredStop;
	C.V = 0.f;
	FVector2D A, B, F;
	Where(L, C.S + C.Half * 0.62f, A, F);
	Where(L, C.S - C.Half * 0.62f, B, F);
	C.At = (A + B) * 0.5;
	C.Fwd = (A - B).GetSafeNormal();
	PullIn(C, L);
	ShowCar(Hired);
}

bool AZSStreetLife::HiredRoad(float Before, FVector& OutAt, FVector& OutFwd) const
{
	if (!Cars.IsValidIndex(Hired) || HiredStop < 0.f) { return false; }
	FVector2D P, F;
	Where(Loops[Cars[Hired].Loop], HiredStop - Before, P, F);
	OutAt = FVector(P, 0.0);
	OutFwd = FVector(F, 0.0);
	return true;
}

UAudioComponent* AZSStreetLife::Voice(USoundBase* Sound, bool bPlaced, float Near, float Far)
{
	if (!Sound) { return nullptr; }
	UAudioComponent* C = NewObject<UAudioComponent>(this);
	C->SetupAttachment(Root);
	C->SetUsingAbsoluteLocation(true);
	C->bAutoActivate = false;
	C->bAllowSpatialization = bPlaced;
	C->SetSound(Sound);
	if (bPlaced)
	{
		C->bOverrideAttenuation = true;
		FSoundAttenuationSettings& A = C->AttenuationOverrides;
		A.bAttenuate = A.bSpatialize = true;
		A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		A.dBAttenuationAtMax = -44.f;
		A.AttenuationShapeExtents = FVector(Near);
		A.FalloffDistance = Far;
		A.bAttenuateWithLPF = true;
		A.LPFRadiusMin = Near * 3.f;
		A.LPFRadiusMax = Far;
		A.LPFFrequencyAtMin = 16000.f;
		A.LPFFrequencyAtMax = 1100.f;
	}
	C->RegisterComponent();
	C->SetVolumeMultiplier(0.001f);
	return C;
}

void AZSStreetLife::TickSound(float Dt)
{
	const float Loud = CVarCitySound.GetValueOnGameThread() * UZSVoices::Ambience();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager || (Loud <= 0.f && !Beyond)) { return; }
	auto Get = [](const TCHAR* Name) { return UZSVoices::Sound(*FString::Printf(TEXT("ZS_City%s"), Name), TEXT("/Game/ZS/Audio/Expedition")); };
	if (!Beyond)
	{
		Beyond = Voice(Get(TEXT("FarLoop")), false, 0.f, 0.f);
		if (!Beyond) { SoundIn = 1.e6f; return; }
		Murmur = Voice(Get(TEXT("MurmurLoop")), false, 0.f, 0.f);
		Panic = Voice(Get(TEXT("PanicLoop")), true, 900.f, 16000.f);
		for (int32 i = 0; i < 6; ++i) { Engines.Add(Voice(Get(TEXT("CarEngine")), true, 260.f, 7000.f)); EngineOf.Add(-1); }
		for (int32 i = 0; i < 3; ++i) { if (USoundBase* H = Get(*FString::Printf(TEXT("Horn_%d"), i))) { Horns.Add(H); } }
		if (Horns.Num() > 0) { Horn = Voice(Horns[0], true, 500.f, 12000.f); }
		for (UAudioComponent* C : { Beyond.Get(), Murmur.Get(), Panic.Get() }) { if (C) { C->Play(FMath::FRandRange(0.f, 12.f)); } }
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Ear = PC->PlayerCameraManager->GetCameraLocation();
	// ---- The crowd: each voice by how near he is; those who run cry out from where they are ----
	float Chat = 0.f, Cry = 0.f;
	FVector CryAt = FVector::ZeroVector;
	for (const FZSPasser& P : Passers)
	{
		if (P.State == EZSStreet::Gone) { continue; }
		const FVector At(P.At, P.Z + 150.0);
		const float W = 1.f / (1.f + float(FVector::DistSquared(At, Ear)) / FMath::Square(1100.f));
		if (P.State == EZSStreet::Flee) { Cry += W; CryAt += At * W; }
		else if (P.State != EZSStreet::Cower) { Chat += P.State == EZSStreet::Stand ? 1.4f * W : 0.8f * W; }
	}
	const float K = 1.f - FMath::Exp(-Dt * 1.6f);
	MurmurAt += (FMath::Clamp(Chat / 9.f, 0.f, 1.f) - MurmurAt) * K;
	PanicAt += (FMath::Clamp(Cry / 3.f, 0.f, 1.f) - PanicAt) * (Cry / 3.f > PanicAt ? FMath::Min(1.f, K * 3.f) : K);
	Beyond->SetVolumeMultiplier(FMath::Max(0.001f, 0.16f * Loud));
	if (Murmur) { Murmur->SetVolumeMultiplier(FMath::Max(0.001f, 0.34f * Loud * FMath::Sqrt(MurmurAt))); }
	if (Panic)
	{
		if (Cry > 0.01f) { Panic->SetWorldLocation(CryAt / Cry); }
		Panic->SetVolumeMultiplier(FMath::Max(0.001f, 0.75f * Loud * FMath::Sqrt(PanicAt)));
	}
	// ---- The nearest cars: each keeps the voice it has for as long as it is among them ----
	TArray<TPair<float, int32>> Near;
	for (int32 i = 0; i < Cars.Num(); ++i) { const float D = float(FVector::Dist(FVector(Cars[i].At, 60.0), Ear)); if (D < 6500.f) { Near.Emplace(D, i); } }
	Near.Sort();
	if (Near.Num() > Engines.Num()) { Near.SetNum(Engines.Num()); }
	for (int32 e = 0; e < Engines.Num(); ++e)
	{
		if (EngineOf[e] >= 0 && !Near.ContainsByPredicate([&](const TPair<float, int32>& N) { return N.Value == EngineOf[e]; })) { EngineOf[e] = -1; if (Engines[e]) { Engines[e]->FadeOut(0.25f, 0.f); } }
	}
	for (const TPair<float, int32>& N : Near)
	{
		if (EngineOf.Contains(N.Value)) { continue; }
		const int32 e = EngineOf.Find(-1);
		if (e == INDEX_NONE || !Engines[e]) { continue; }
		EngineOf[e] = N.Value;
		Engines[e]->SetWorldLocation(FVector(Cars[N.Value].At, 60.0));
		Engines[e]->FadeIn(0.35f, 1.f, FMath::FRandRange(0.f, 4.f));
	}
	for (int32 e = 0; e < Engines.Num(); ++e)
	{
		if (EngineOf[e] < 0 || !Engines[e]) { continue; }
		const FZSStreetCar& C = Cars[EngineOf[e]];
		const float V = FMath::Clamp(C.V / 800.f, 0.f, 1.f);
		Engines[e]->SetWorldLocation(FVector(C.At, 60.0));
		Engines[e]->SetPitchMultiplier((0.74f + 0.62f * V) * (0.92f + 0.03f * float(EngineOf[e] % 6)));
		Engines[e]->SetVolumeMultiplier(Loud * FMath::Lerp(0.16f, 0.44f, V));
	}
	// ---- Horns: somebody near who has stood behind somebody else for too long ----
	if (Now > NextHorn && Horn)
	{
		NextHorn = Now + 0.8;
		for (const TPair<float, int32>& N : Near)
		{
			const FZSStreetCar& C = Cars[N.Value];
			if (C.V > 5.f || Now - C.StoppedSince < 3.5 || FMath::FRand() > 0.3f) { continue; }
			Horn->Stop();
			Horn->SetSound(Horns[N.Value % Horns.Num()]);
			Horn->SetWorldLocation(FVector(C.At, 80.0));
			Horn->SetPitchMultiplier(FMath::FRandRange(0.96f, 1.04f));
			Horn->SetVolumeMultiplier(0.5f * Loud);
			Horn->Play();
			NextHorn = Now + FMath::FRandRange(5.0, 15.0);
			break;
		}
	}
}

void AZSStreetLife::Tick(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("street"));
	Super::Tick(DeltaSeconds);
	if (Nodes.Num() == 0 || CVarCityFreeze.GetValueOnGameThread() != 0) { return; }
	const double T = FPlatformTime::Seconds();
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	TickPeople(Dt);
	Gather();
	Shelter();
	Line();
	TickEmpty();
	TickCars(Dt);
	SolidIn -= Dt;
	if (SolidIn <= 0.f) { SolidIn = 0.05f; TickBodies(); }
	SoundIn -= Dt;
	if (SoundIn <= 0.f) { SoundIn = 0.06f; TickSound(0.06f); }
	CostMs = FMath::Lerp(CostMs, (FPlatformTime::Seconds() - T) * 1000.0, 0.05);
}
